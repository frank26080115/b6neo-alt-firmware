/* Firmware entry point and top-level application loop. Bring up the board, then run charger, display and USB console
 * services. */

#include "main.h"
#include "debug_fault_log.h"

#include "b6neo_globals.h"
#include "b6neo_hardware.h"
#include "calibration.h"
#include "charge_mgnt.h"
#include "factory_calibration.h"
#include "hw_self_test.h"
#include "game.h"
#include "init.h"
#include "lvgl.h"
#include "middle/lcd.h"
#include "middle/lv_extras.h"
#include "middle/usb_cdc.h"
#include "misc_io.h"
#include "misc_utils.h"
#include "nvm_config.h"
#include "platform/system_clock.h"
#include "screens.h"
#include "stm32f1xx_hal.h"
#include "b6neo_config.h"
#include "ui_color.h"
#include "ui_demo.h"
#include "ui_handle.h"
#include "usb_cli.h"
#include "usb_pd.h"

enum
{
    USB_BOOT_RECOVERY_WAIT_MS = 1000,
};

/* Stock RW fields. The foreground loop and charger services share these. */
main_fault_overlay_state_t main_fault_overlay;           /* Stock 0x20002B28/29, 0x20002D88/98. */
uint8_t                    charger_second_pending;       /* Stock 0x20000088. */
uint16_t                   active_session_systick_count; /* Stock 0x2000008A. */
uint16_t                   input_supply_baseline_mv;     /* Stock 0x20000030. */
static uint16_t            housekeeping_systick_count;   /* Stock 0x20000096. */
static uint8_t             input_drift_second_count;     /* Stock 0x200000A0. */

static void firmware_main_loop(void);

int main(void)
{
#if defined(__ARMCC_VERSION)
    /* The Arm runtime has initialized data and BSS with interrupts still masked. */
    SystemInit();
    __enable_fault_irq();
    __enable_irq();
#endif
    if (HAL_Init() != HAL_OK)
    {
        fatal_error_handler();
    }

    initialize_stock_hal_msp();
    usb_cdc_init_pins();
    SystemClock_Config();
    usb_cli_init();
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
    return 0;
}

static void firmware_main_loop(void)
{
    boot_calibration_result_t calibration_recovery       = BOOT_CALIBRATION_PENDING;
    uint32_t                  usb_attach_wait_started_ms = 0;
    bool                      restore_notice_visible     = false;
    uint32_t                  restore_notice_ms          = 0;
    for (;;)
    {
        if (calibration_recovery == BOOT_CALIBRATION_PENDING)
        {
            calibration_recovery = service_boot_calibration_recovery();
            if (calibration_recovery == BOOT_CALIBRATION_RESTORED)
            {
                restore_notice_ms = HAL_GetTick();
            }
        }
        if (calibration_recovery == BOOT_CALIBRATION_RESTORED)
        {
            HAL_IWDG_Refresh(&board_watchdog);
            lcd_service_backlight(&lcd_backlight_state);
            if (!restore_notice_visible && show_calibration_restored_dialog())
            {
                lv_refr_now(NULL);
                restore_notice_visible = true;
                restore_notice_ms      = HAL_GetTick();
            }
            if (HAL_GetTick() - restore_notice_ms >= 3000u)
            {
                usb_cdc_disconnect_for_reset();
                NVIC_SystemReset();
            }
            continue;
        }
        service_usb_pd_input();

        service_pending_calibration_save();
        service_pending_settings();
        lcd_service_backlight(&lcd_backlight_state);
        HAL_IWDG_Refresh(&board_watchdog);
        /* Run due LVGL callbacks in the foreground. Their clock is fed by SysTick. */
        lv_task_handler();
        service_screen_manager();
        service_cell_count_confirmation();
        const charger_fault_code_t fatal_fault = charger_fatal_fault();
        if (fatal_fault != CHARGER_FAULT_NONE)
        {
            show_fatal_fault_dialog(fatal_fault);
        }
        if (!startup_splash_is_active() && !startup_warning_active)
        {
            if (calibration_recovery == BOOT_CALIBRATION_PENDING)
            {
                const uint32_t now_ms = HAL_GetTick();
                if (usb_attach_wait_started_ms == 0)
                {
                    usb_attach_wait_started_ms = now_ms;
                }
                if (now_ms - usb_attach_wait_started_ms < USB_BOOT_RECOVERY_WAIT_MS)
                {
                    continue;
                }
                /* Leave a late recovery for the next boot once the host can see USB. */
                calibration_recovery = BOOT_CALIBRATION_FINISHED;
            }
            usb_cdc_start();
            usb_cli_service();
        }
    }
}

// -----------------------------------------------------------------------------
// Interrupts and UI Callbacks
// -----------------------------------------------------------------------------

void SysTick_Handler(void)
{
    HAL_IncTick();
    if (board_application_ready != 0U)
    {
        service_charger_systick();
    }
}

/* Stock v2.17 routine retained for porting review. */

bool lv_keypad_read_callback(lv_indev_drv_t* driver, lv_indev_data_t* key_data)

{
    (void)driver;
    (void)key_data;
    if (charger_fatal_fault() != CHARGER_FAULT_NONE || !charger_startup_checks_allow_output())
    {
        return false;
    }
#if B6NEO_DEBUG
    if (hardware_output_test_is_active() || hardware_bleed_test_is_active())
    {
        return false;
    }
#endif
    const b6neo_keypad_action_t action = poll_keypad_action_and_beep();
    if (handle_cell_count_confirmation_input(action))
    {
        return false;
    }
#if B6NEO_DEMO
    if (handle_demo_preview_key(action))
    {
        return false;
    }
#endif
#if B6NEO_GAME
    if (game_check_entry_gesture(
            action,
            active_screen_id == B6NEO_SCREEN_MAIN_CHARGER && !startup_splash_is_active() && !startup_warning_active))
    {
        show_game_screen();
        return false;
    }
#endif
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
#ifdef B6NEO_USE_OLD_FACTORY_CALIBRATION
        handle_calibration_and_output_debug_input();
#else
        handle_factory_calibration_key(action);
#endif
        break;
    case B6NEO_SCREEN_VOLTAGE_CALIBRATION:
        handle_voltage_calibration_keys();
        break;
    case B6NEO_SCREEN_DC_POWER:
    case B6NEO_SCREEN_SMOKE_STOPPER:
        handle_dc_power_menu_input();
        break;
    case B6NEO_SCREEN_BATTERY_METER:
        handle_battery_meter_input();
        break;
    case B6NEO_SCREEN_SYSTEM_UPGRADE:
        handle_system_upgrade_input();
        break;
#if B6NEO_ENABLE_REGULATORY
    case B6NEO_SCREEN_REGULATORY:
        handle_regulatory_input();
        break;
#endif
    case B6NEO_SCREEN_DC_INPUT_SOURCE:
        handle_dc_input_source_menu_input();
        break;
#if B6NEO_DEMO
    case B6NEO_SCREEN_DEMO:
        handle_demo_menu_key(action);
        break;
#endif
#if B6NEO_GAME
    case B6NEO_SCREEN_GAME:
        game_handle_key(action);
        break;
#endif
    default:
        break;
    }
    return 0;
}

/* 0x0802A0B8 - Create the main dashboard fault overlay when a new fault is latched. */
void show_main_screen_fault_overlay_if_pending(lv_obj_t* parent)
{
    const lv_color_t fault_accent = LV_COLOR_FROM16(B6NEO_UI_BASE_RGB565); /* Stock 0x080586B8. */

    if (HAL_GetTick() <= 2000 || charger_fatal_fault() != CHARGER_FAULT_NONE)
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
            build_main_screen_fault_overlay(parent, fault_accent, main_fault_overlay.fault_code);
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
        /* State machines consume this shared flag at 0x20000088. It is a single pending flag, so events can coalesce.
         * */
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
            /* Check input drift every 20 active one-second passes. The comparisons below use the stored input voltage
             * baseline. */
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
                    set_charger_fault(&charger_input_state.fault_code, CHARGER_FAULT_INPUT_VOLTAGE_DRIFT);
                }
                input_drift_second_count = 0;
            }
            active_session_systick_count = 0;
        }
    }
    return;
}
