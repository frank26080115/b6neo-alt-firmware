/*
 * Firmware entry point and top-level application loop.
 *
 * Plan to hand off board bring-up to init.c, then
 * schedule control, input and display updates, and USB
 * service work. Define when each service runs so UI and
 * diagnostics cannot stall the charger control loop.
 *
 * The initial bring-up sends a periodic greeting over USB
 * CDC.
 */

#include "main.h"

#include "b6neo_globals.h"
#include "b6neo_hardware.h"
#include "calibration.h"
#include "charge_mgnt.h"
#include "init.h"
#include "lvgl.h"
#include "middle/i2c.h"
#include "middle/lcd.h"
#include "middle/lv_extras.h"
#include "middle/usb_cdc.h"
#include "misc_io.h"
#include "misc_utils.h"
#include "nvm_config.h"
#include "platform/system_clock.h"
#include "screens.h"
#include "stm32f1xx_hal.h"
#include "ui_handle.h"
#include "usb_pd.h"

/* Stock RW fields. The foreground loop and charger services share these. */
main_fault_overlay_state_t main_fault_overlay;           /* Stock 0x20002B28/29, 0x20002D88/98. */
uint8_t                    charger_second_pending;       /* Stock 0x20000088. */
uint16_t                   active_session_systick_count; /* Stock 0x2000008A. */
uint16_t                   input_supply_baseline_mv;     /* Stock 0x20000030. */
static uint16_t            housekeeping_systick_count;   /* Stock 0x20000096. */
static uint8_t             input_drift_second_count;     /* Stock 0x200000A0. */
static uint32_t            last_usb_pd_poll_tick_ms;     /* Stock 0x20000188. */

enum
{
    USB_PD_POLL_INTERVAL_MS = 300
};

static void firmware_main_loop(void);

int main(void)
{
    static const char greeting[]           = "hello world\r\n";
    const uint32_t    greeting_interval_ms = 1000U;

    if (HAL_Init() == HAL_OK && system_clock_configure_usb() && usb_cdc_init())
    {
        uint32_t last_greeting_ms = HAL_GetTick() - greeting_interval_ms;
        for (;;)
        {
            uint32_t now_ms = HAL_GetTick();
            if (now_ms - last_greeting_ms >= greeting_interval_ms &&
                usb_cdc_write(greeting, sizeof(greeting) - 1U) == sizeof(greeting) - 1U)
            {
                last_greeting_ms = now_ms;
            }
            __WFI();
        }
    }

    for (;;)
    {
        __WFI();
    }
}

void SysTick_Handler(void)
{
    HAL_IncTick();
}

/* Stock v2.17 routine retained for porting review. */

bool lv_keypad_read_callback(lv_indev_drv_t* driver, lv_indev_data_t* key_data)

{
    (void)driver;
    (void)key_data;
    poll_keypad_action_and_beep();
    switch (active_screen_id)
    {
    case B6NEO_SCREEN_MAIN_CHARGER:
        handle_main_charger_screen_input(keypad_action);
        break;
    case B6NEO_SCREEN_CELL_MONITOR:
        handle_cell_monitor_input(keypad_action);
        break;
    case B6NEO_SCREEN_CHARGE_SETTING:
        handle_charge_setting_keypad();
        break;
    case B6NEO_SCREEN_SYSTEM_SETTING:
        handle_system_settings_menu_input();
        break;
    case B6NEO_SCREEN_SYSTEM_SETTINGS:
        handle_preference_menu_input();
        break;
    case B6NEO_SCREEN_SYSTEM_INFO:
        handle_system_info_input();
        break;
    case B6NEO_SCREEN_TASK_PARAMETERS:
        handle_task_parameters_input();
        break;
    case B6NEO_SCREEN_FACTORY_SETTINGS:
        handle_factory_settings_input();
        break;
    case B6NEO_SCREEN_CALIBRATE:
        handle_calibration_and_output_debug_input();
        break;
    case B6NEO_SCREEN_VOLTAGE_CALIBRATION:
        handle_voltage_calibration_keys();
        break;
    case B6NEO_SCREEN_DC_POWER:
        handle_dc_power_menu_input();
        break;
    case B6NEO_SCREEN_BATTERY_METER:
        handle_battery_meter_input();
        break;
    case B6NEO_SCREEN_SYSTEM_UPGRADE:
        handle_system_upgrade_input();
        break;
    case B6NEO_SCREEN_REGULATORY:
        handle_regulatory_input();
        break;
    case B6NEO_SCREEN_DC_INPUT_SOURCE:
        handle_dc_input_source_menu_input();
        break;
    default:
        break;
    }
    return 0;
}

/* 0x0802A0B8 - Create the main dashboard fault overlay when a new fault is latched. */
void show_main_screen_fault_overlay_if_pending(lv_obj_t* parent)
{
    const uint32_t fault_accent_rgb565 = 0x1187u; /* Stock 0x080586B8. */

    if (HAL_GetTick() <= 2000)
    {
        return;
    }

    /* Input faults take priority. Open the overlay only on a rising edge. */
    if (charger_input_state.fault_code != 0)
    {
        main_fault_overlay.fault_code = charger_input_state.fault_code;
        main_fault_overlay.active     = 1;
    }
    else if (charger_control_state.fault_code != 0)
    {
        main_fault_overlay.fault_code = charger_control_state.fault_code;
        main_fault_overlay.active     = 1;
    }
    else
    {
        main_fault_overlay.active = 0;
    }

    if (main_fault_overlay.active && !main_fault_overlay.was_active && main_fault_overlay.widget == NULL)
    {
        main_fault_overlay.widget =
            build_main_screen_fault_overlay(parent, fault_accent_rgb565, main_fault_overlay.fault_code);
        request_repeating_buzzer_alert();
    }
    main_fault_overlay.was_active = main_fault_overlay.active;
}

/* 0x08027670 - Every 1001 SysTicks, update temperature and fan control, set the second flag and increment the seconds
 * field. */
void service_one_second_housekeeping(void)

{
    housekeeping_systick_count += 1;
    if (1000 < housekeeping_systick_count)
    {
        update_temperature_and_fan_control();
        /* State machines consume this shared flag at 0x20000088.
     * It is a single pending flag, so events can
         * coalesce. */
        charger_second_pending = 1;
        charger_runtime_state.housekeeping_seconds += 1;
        housekeeping_systick_count = 0;
    }
    return;
}

/* 0x08022FCC - Every 1000 active SysTicks, update power and session totals. Check input voltage drift every 20 such
 * updates. */
void service_active_task_one_second_checks(void)

{
    if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode != BATTERY_TASK_INACTIVE)
    {
        active_session_systick_count += 1;
        if (active_session_systick_count >= 1000)
        {
            adjust_task_power_limit(&charger_runtime_state);
            accumulate_session_time_and_capacity(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
            input_drift_second_count += 1;
            /* Check input drift every 20 active one-second passes.
       * The comparisons below use the stored input
             * voltage baseline. */
            if (input_drift_second_count >= 20)
            {
                const uint16_t input_voltage_mv = charger_input_state.input_voltage_mv;
                const int32_t  drift_mv         = (int32_t)input_voltage_mv - input_supply_baseline_mv;
                if (drift_mv >= -1000 && drift_mv <= 1000)
                {
                    input_supply_baseline_mv = input_voltage_mv;
                }
                else if (drift_mv >= -4000 && drift_mv <= 4000)
                {
                    stop_charger_output_and_clear_mode();
                    charger_input_state.fault_code = CHARGER_FAULT_INPUT_VOLTAGE_DRIFT;
                }
                input_drift_second_count = 0;
            }
            active_session_systick_count = 0;
        }
    }
    return;
}

/* 0x08017BDC - Direct call from SysTick_Handler at 0x08026412. */
void charger_systick_callback(void)

{
    service_charger_systick();
    return;
}

/* Stock handler also calls the charger service on each HAL tick. */
/* 0x0802640C - Recovered from Thumb disassembly. The SysTick vector at
 * 0x0800C03C contains 0x0802640D (bit zero
 * selects Thumb state).
 * HAL_InitTick configures a nominal 1 ms hardware period in this image.
 * Direct calls at
 * 0x0802640E and 0x08026412, in execution order.
 */
void stock_systick_handler(void)

{
    HAL_IncTick();
    charger_systick_callback();
    return;
}

void firmware_main(void)

{
    /* Switch the Cortex-M exception table to the application at 0x0800C000. */
    SCB->VTOR = 0x0800C000u;
    HAL_Init();
    initialize_stock_hal_msp();
    SystemClock_Config();
    board_init_gpio();
    board_init_dma_irq();
    board_init_adc1();
    board_init_tim2_buzzer_pwm();
    board_init_tim3();
    board_init_tim1();
    board_init_tim4();
    board_init_i2c1();
    board_init_adc2();
    initialize_application();
    firmware_main_loop();
    do
    {
        // WARNING: Do nothing block with infinite loop
    } while (true);
}

static void firmware_main_loop(void)
{
    /* Stock startup asserts PA15 before the first USB-PD poll. */
    HAL_GPIO_WritePin(B6NEO_AUX_OUTPUT_PA15_PORT, B6NEO_AUX_OUTPUT_PA15_PIN, GPIO_PIN_SET);

    for (;;)
    {
        const int32_t poll_elapsed_ms = elapsed_hal_ticks(last_usb_pd_poll_tick_ms);
        if (poll_elapsed_ms >= USB_PD_POLL_INTERVAL_MS)
        {
            if (usb_pd_setup_result == HAL_OK)
            {
                usb_pd_poll_result = (uint8_t)poll_usb_pd_input_status();
            }
            else
            {
                HAL_I2C_DeInit(&usb_pd_i2c_handle);
                reinitialize_usb_pd_i2c();
                usb_pd_setup_result = (uint8_t)configure_usb_pd_input_controller();
            }
            last_usb_pd_poll_tick_ms = HAL_GetTick();
        }

        service_pending_calibration_save();
        service_pending_settings();
        lcd_service_backlight(&lcd_backlight_state);
        HAL_IWDG_Refresh(&board_watchdog);
        /* Run due LVGL callbacks in the foreground. Their clock is fed by SysTick. */
        lv_task_handler();
        service_screen_manager();
    }
}
