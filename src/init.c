/*
 * Board and application initialization.
 *
 * Coordinate bring-up after the C runtime and core clock are ready.
 * Establish the output-disabled state first, then
 * sequence board peripherals, settings and calibration loading, and
 * application services. Use board mappings from
 * b6neo_hardware.h and keep peripheral setup with its owning module.
 * Review hardware revision detection and how
 * startup should report failures before charging can be enabled.
 */

#include "init.h"

#include <stdlib.h>

#include "b6neo_hardware.h"
#include "calibration.h"
#include "charge_mgnt.h"
#include "middle/adc.h"
#include "middle/board_outputs.h"
#include "middle/flash_nvm.h"
#include "middle/i2c.h"
#include "middle/lcd.h"
#include "middle/lv_extras.h"
#include "lvgl.h"
#include "middle/pwm.h"
#include "misc_io.h"
#include "nvm_config.h"
#include "screens.h"
#include "usb_pd.h"

/* Zero-initialized handles and ready flag from the stock startup path. */
TIM_HandleTypeDef  board_service_timer;     /* Stock 0x20002F64. */
TIM_HandleTypeDef  buzzer_pwm_timer;        /* Stock 0x20002F1C. */
TIM_HandleTypeDef  lcd_backlight_pwm_timer; /* Stock 0x20002FAC. */
IWDG_HandleTypeDef board_watchdog;          /* Stock 0x20003608. */
volatile uint8_t   board_application_ready; /* Stock 0x20000168. */

static uint32_t balance_bleed_stopped_ms[B6NEO_MAX_BALANCE_CELLS];
static uint8_t  balance_bleed_active_mask;
static uint8_t  balance_bleed_stopped_mask;

static void
configure_board_adc(ADC_HandleTypeDef* adc, ADC_TypeDef* peripheral, uint32_t first_channel, uint32_t sample_time);
static void board_init_iwdg(void);
static void board_configure_power_stage_pwm(void);
static void initialize_power_stage_pwm_timer(void);
static void board_init_fan_gpio(void);
static void initialize_lvgl_and_drivers(void);
void        HAL_TIM_MspPostInit(TIM_HandleTypeDef* timer_handle);

/* Stock v2.17 routines retained for porting review. */

/* Stock application bring-up after the initial board peripheral setup. */
void initialize_application(void)

{
    initialize_keypad_timing();
    board_init_fan_gpio();
    board_configure_power_stage_pwm();
    calibrate_and_start_board_adcs();
    __HAL_TIM_SET_COMPARE(&output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL, 0);
    __HAL_TIM_SET_COMPARE(&output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL, 0);
    start_output_pwm_channels();
    __HAL_TIM_SET_AUTORELOAD(&lcd_backlight_pwm_timer, 199);
    __HAL_TIM_SET_COMPARE(&lcd_backlight_pwm_timer, B6NEO_LCD_BACKLIGHT_CHANNEL, 0);
    HAL_TIM_Base_Start_IT(&board_service_timer);
    load_calibration_table(ADC_CALIBRATION_COEFFICIENT_COUNT);
    load_and_validate_settings();
    initialize_usb_pd_input();
    STOCK_SECONDARY_SETTINGS.fields.input_source_status = INPUT_SOURCE_DC_OR_UNDETECTED;
    /* The initial ADC round robin runs during the LCD power-up delay. */
    HAL_Delay(100);
    if (adc_scan_is_ready())
    {
        srand(adc_get_startup_seed());
    }
    lcd_reset_and_init();
    initialize_lvgl_and_drivers();
    initialize_and_register_screens();
    board_init_iwdg();
    /* Timer services can read the application state once setup is complete. */
    board_application_ready = 1;
    return;
}

void TIM3_IRQHandler(void)
{
    HAL_TIM_IRQHandler(&board_service_timer);
}

/* Establish the stock GPIO startup levels. See the button, LCD, balance discharge, mux and auxiliary output mappings
 *
 * in b6neo_hardware.h. */
void board_init_gpio(void)
{
    /* These masks group pins that share a physical port at startup. */
    const uint16_t lcd_data_and_balance_pins =
        B6NEO_LCD_DATA_MASK | B6NEO_BALANCE_CELL_1_PIN | B6NEO_BALANCE_CELL_2_PIN;
    const uint16_t mux_pins = B6NEO_CELL_MUX_SELECT_0_PIN | B6NEO_CELL_MUX_SELECT_1_PIN;
    const uint16_t lcd_control_and_balance_pins =
        B6NEO_LCD_REGISTER_SELECT_PIN | B6NEO_LCD_CHIP_SELECT_PIN | B6NEO_LCD_RESET_PIN | B6NEO_LCD_READ_STROBE_PIN |
        B6NEO_BALANCE_CELL_3_PIN | B6NEO_BALANCE_CELL_4_PIN | B6NEO_BALANCE_CELL_5_PIN | B6NEO_BALANCE_CELL_6_PIN;
    const uint16_t power_control_pins = B6NEO_INPUT_PATH_CONTROL_PIN | B6NEO_OUTPUT_ENABLE_PIN;
    const uint16_t usb_data_pins      = B6NEO_USB_DM_PIN | B6NEO_USB_DP_PIN;

    GPIO_InitTypeDef pins = {
        .Mode  = GPIO_MODE_OUTPUT_PP,
        .Pull  = GPIO_PULLUP,
        .Speed = GPIO_SPEED_FREQ_HIGH,
    };

    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* Preload the stock latches before changing pin modes. */
    HAL_GPIO_WritePin(B6NEO_LCD_DATA_PORT, lcd_data_and_balance_pins | mux_pins, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT,
                      lcd_control_and_balance_pins | B6NEO_INPUT_PATH_CONTROL_PIN,
                      GPIO_PIN_RESET);
    set_charger_output_enable(OUTPUT_ENABLE_OFF);
    /* Keep the MCU off the USB bus until the CDC stack is ready to enumerate. */
    HAL_GPIO_WritePin(B6NEO_USB_ROUTE_SELECT_PORT, B6NEO_USB_ROUTE_SELECT_PIN, B6NEO_USB_ROUTE_DISCONNECT);
    HAL_GPIO_WritePin(B6NEO_LCD_WRITE_STROBE_PORT, B6NEO_LCD_WRITE_STROBE_PIN, GPIO_PIN_RESET);

    pins.Pin = lcd_data_and_balance_pins;
    HAL_GPIO_Init(B6NEO_LCD_DATA_PORT, &pins);
    pins.Pin = mux_pins;
    HAL_GPIO_Init(B6NEO_CELL_MUX_SELECT_PORT, &pins);
    pins.Pin  = B6NEO_BUTTON_DOWN_PIN | B6NEO_BUTTON_CONFIRM_PIN;
    pins.Mode = GPIO_MODE_INPUT;
    HAL_GPIO_Init(B6NEO_BUTTON_DOWN_PORT, &pins);

    pins.Pin  = lcd_control_and_balance_pins;
    pins.Mode = GPIO_MODE_OUTPUT_PP;
    HAL_GPIO_Init(B6NEO_LCD_REGISTER_SELECT_PORT, &pins);

    pins.Pin  = B6NEO_BUTTON_UP_PIN;
    pins.Mode = GPIO_MODE_INPUT;
    HAL_GPIO_Init(B6NEO_BUTTON_UP_PORT, &pins);
    pins.Pin   = B6NEO_USB_ROUTE_SELECT_PIN;
    pins.Mode  = GPIO_MODE_OUTPUT_PP;
    pins.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(B6NEO_USB_ROUTE_SELECT_PORT, &pins);

    pins.Pin   = B6NEO_LCD_WRITE_STROBE_PIN;
    pins.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(B6NEO_LCD_WRITE_STROBE_PORT, &pins);

    pins.Pin   = power_control_pins;
    pins.Pull  = GPIO_PULLDOWN;
    pins.Speed = GPIO_SPEED_FREQ_MEDIUM;
    HAL_GPIO_Init(B6NEO_OUTPUT_ENABLE_PORT, &pins);

    /* Leave the data pair floating until the USB peripheral connects it. */
    pins.Pin  = usb_data_pins;
    pins.Mode = GPIO_MODE_INPUT;
    pins.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(B6NEO_USB_DM_PORT, &pins);
}

/* Enable the DMA1 clock and IRQ used by B6NEO_SCAN_ADC_DMA_CHANNEL. */
void board_init_dma_irq(void)
{
    __HAL_RCC_DMA1_CLK_ENABLE();
    HAL_NVIC_SetPriority(DMA1_Channel1_IRQn, 1, 1);
    HAL_NVIC_EnableIRQ(DMA1_Channel1_IRQn);
}

/* Configure B6NEO_SCAN_ADC. The application bring-up starts ADC1 DMA later. */
void board_init_adc1(void)
{
    configure_board_adc(&scan_adc, B6NEO_SCAN_ADC, B6NEO_CELL_2_SENSE_CHANNEL, ADC_SAMPLETIME_239CYCLES_5);
}

/* 0x0801C94C - Initialize TIM2 channel 1 for buzzer PWM. */

void board_init_tim2_buzzer_pwm(void)
{
    TIM_ClockConfigTypeDef  timer_clock = {.ClockSource = TIM_CLOCKSOURCE_INTERNAL};
    TIM_MasterConfigTypeDef timer_sync  = {
        .MasterOutputTrigger = TIM_TRGO_RESET,
        .MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE,
    };
    TIM_OC_InitTypeDef pwm_channel = {
        .OCMode     = TIM_OCMODE_PWM1,
        .Pulse      = 0,
        .OCPolarity = TIM_OCPOLARITY_HIGH,
        .OCFastMode = TIM_OCFAST_DISABLE,
    };

    buzzer_pwm_timer.Instance               = B6NEO_BUZZER_TIMER;
    buzzer_pwm_timer.Init.Prescaler         = 71;
    buzzer_pwm_timer.Init.CounterMode       = TIM_COUNTERMODE_UP;
    buzzer_pwm_timer.Init.Period            = 0x17F;
    buzzer_pwm_timer.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    buzzer_pwm_timer.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&buzzer_pwm_timer) != HAL_OK)
    {
        fatal_error_handler();
    }
    if (HAL_TIM_ConfigClockSource(&buzzer_pwm_timer, &timer_clock) != HAL_OK)
    {
        fatal_error_handler();
    }
    if (HAL_TIM_PWM_Init(&buzzer_pwm_timer) != HAL_OK)
    {
        fatal_error_handler();
    }
    if (HAL_TIMEx_MasterConfigSynchronization(&buzzer_pwm_timer, &timer_sync) != HAL_OK)
    {
        fatal_error_handler();
    }
    if (HAL_TIM_PWM_ConfigChannel(&buzzer_pwm_timer, &pwm_channel, B6NEO_BUZZER_TIMER_CHANNEL) != HAL_OK)
    {
        fatal_error_handler();
    }
    HAL_TIM_MspPostInit(&buzzer_pwm_timer);
}

/* Configure B6NEO_BOARD_SERVICE_TIMER for periodic service. */
void board_init_tim3(void)
{
    TIM_ClockConfigTypeDef  timer_clock = {.ClockSource = TIM_CLOCKSOURCE_INTERNAL};
    TIM_MasterConfigTypeDef timer_sync  = {
        .MasterOutputTrigger = TIM_TRGO_RESET,
        .MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE,
    };

    board_service_timer.Instance               = B6NEO_BOARD_SERVICE_TIMER;
    board_service_timer.Init.Prescaler         = 71;
    board_service_timer.Init.CounterMode       = TIM_COUNTERMODE_UP;
    board_service_timer.Init.Period            = 999;
    board_service_timer.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    board_service_timer.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&board_service_timer) != HAL_OK)
    {
        fatal_error_handler();
    }
    if (HAL_TIM_ConfigClockSource(&board_service_timer, &timer_clock) != HAL_OK)
    {
        fatal_error_handler();
    }
    if (HAL_TIMEx_MasterConfigSynchronization(&board_service_timer, &timer_sync) != HAL_OK)
    {
        fatal_error_handler();
    }
}

/* Set up B6NEO_POWER_STAGE_PWM_TIMER before the application reconfigures it. */
void board_init_tim1(void)
{
    TIM_OC_InitTypeDef pwm_channel = {
        .OCMode       = TIM_OCMODE_PWM1,
        .Pulse        = 10,
        .OCPolarity   = TIM_OCPOLARITY_HIGH,
        .OCNPolarity  = TIM_OCNPOLARITY_HIGH,
        .OCFastMode   = TIM_OCFAST_ENABLE,
        .OCIdleState  = TIM_OCIDLESTATE_RESET,
        .OCNIdleState = TIM_OCNIDLESTATE_RESET,
    };
    const TIM_BreakDeadTimeConfigTypeDef dead_time = {
        .OffStateRunMode  = TIM_OSSR_DISABLE,
        .OffStateIDLEMode = TIM_OSSI_DISABLE,
        .LockLevel        = TIM_LOCKLEVEL_OFF,
        .DeadTime         = 20,
        .BreakState       = TIM_BREAK_DISABLE,
        .BreakPolarity    = TIM_BREAKPOLARITY_LOW,
        .AutomaticOutput  = TIM_AUTOMATICOUTPUT_DISABLE,
    };

    initialize_power_stage_pwm_timer();
    if (HAL_TIM_PWM_ConfigChannel(&output_pwm_timer, &pwm_channel, B6NEO_BOOST_PWM_CHANNEL) != HAL_OK)
    {
        fatal_error_handler();
    }
    pwm_channel.Pulse = 15;
    if (HAL_TIM_PWM_ConfigChannel(&output_pwm_timer, &pwm_channel, B6NEO_BUCK_PWM_CHANNEL) != HAL_OK ||
        HAL_TIMEx_ConfigBreakDeadTime(&output_pwm_timer, &dead_time) != HAL_OK)
    {
        fatal_error_handler();
    }
    HAL_TIM_MspPostInit(&output_pwm_timer);
}

/* Set up the backlight timer. The app later reclaims PB7 as the fan GPIO. */

void board_init_tim4(void)
{
    TIM_ClockConfigTypeDef  timer_clock = {.ClockSource = TIM_CLOCKSOURCE_INTERNAL};
    TIM_MasterConfigTypeDef timer_sync  = {
        .MasterOutputTrigger = TIM_TRGO_RESET,
        .MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE,
    };
    TIM_OC_InitTypeDef pwm_channel = {
        .OCMode     = TIM_OCMODE_PWM1,
        .Pulse      = 0,
        .OCPolarity = TIM_OCPOLARITY_HIGH,
        .OCFastMode = TIM_OCFAST_DISABLE,
    };

    lcd_backlight_pwm_timer.Instance               = B6NEO_LCD_BACKLIGHT_TIMER;
    lcd_backlight_pwm_timer.Init.Prescaler         = 71;
    lcd_backlight_pwm_timer.Init.CounterMode       = TIM_COUNTERMODE_UP;
    lcd_backlight_pwm_timer.Init.Period            = 100;
    lcd_backlight_pwm_timer.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    lcd_backlight_pwm_timer.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&lcd_backlight_pwm_timer) != HAL_OK)
    {
        fatal_error_handler();
    }
    if (HAL_TIM_ConfigClockSource(&lcd_backlight_pwm_timer, &timer_clock) != HAL_OK)
    {
        fatal_error_handler();
    }
    if (HAL_TIM_PWM_Init(&lcd_backlight_pwm_timer) != HAL_OK)
    {
        fatal_error_handler();
    }
    if (HAL_TIMEx_MasterConfigSynchronization(&lcd_backlight_pwm_timer, &timer_sync) != HAL_OK)
    {
        fatal_error_handler();
    }
    if (HAL_TIM_PWM_ConfigChannel(&lcd_backlight_pwm_timer, &pwm_channel, B6NEO_LCD_BACKLIGHT_CHANNEL) != HAL_OK)
    {
        fatal_error_handler();
    }
    if (HAL_TIM_PWM_ConfigChannel(&lcd_backlight_pwm_timer, &pwm_channel, TIM_CHANNEL_2) != HAL_OK)
    {
        fatal_error_handler();
    }
    HAL_TIM_MspPostInit(&lcd_backlight_pwm_timer);
}

/* Initial setup of B6NEO_USB_PD_I2C. The recovery path in middle/i2c.c restores this configuration after the
 *
 * foreground loop deinitializes it. */
void board_init_i2c1(void)
{
    reinitialize_usb_pd_i2c();
}

/* Configure B6NEO_FAST_OUTPUT_VOLTAGE_ADC on the PA7 sense channel. */
void board_init_adc2(void)
{
    configure_board_adc(&fast_output_voltage_adc,
                        B6NEO_FAST_OUTPUT_VOLTAGE_ADC,
                        B6NEO_OUTPUT_VOLTAGE_CHANNEL,
                        ADC_SAMPLETIME_7CYCLES_5);
}

/* Enable AFIO and PWR, set NVIC priority grouping and keep SWD enabled while freeing the JTAG pins. */
void initialize_stock_hal_msp(void)
{
    /* The stock application keeps SWD available and frees the JTAG pins. */
    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_2);
    __HAL_AFIO_REMAP_SWJ_NOJTAG();
}

/* Enable the TIM1-TIM4 peripheral clocks and configure the TIM3 service interrupt. */
void HAL_TIM_Base_MspInit(TIM_HandleTypeDef* timer_handle)
{
    if (timer_handle->Instance == B6NEO_POWER_STAGE_PWM_TIMER)
    {
        __HAL_RCC_TIM1_CLK_ENABLE();
    }
    else if (timer_handle->Instance == B6NEO_BUZZER_TIMER)
    {
        __HAL_RCC_TIM2_CLK_ENABLE();
    }
    else if (timer_handle->Instance == B6NEO_BOARD_SERVICE_TIMER)
    {
        __HAL_RCC_TIM3_CLK_ENABLE();
        HAL_NVIC_SetPriority(TIM3_IRQn, 2, 2);
        HAL_NVIC_EnableIRQ(TIM3_IRQn);
    }
    else if (timer_handle->Instance == B6NEO_LCD_BACKLIGHT_TIMER)
    {
        __HAL_RCC_TIM4_CLK_ENABLE();
    }
}

/* Board-specific PWM pin setup. Configure the TIM1 power stage, TIM2 buzzer and TIM4 backlight/fan pins described in
 *
 * b6neo_hardware.h. */
void HAL_TIM_MspPostInit(TIM_HandleTypeDef* timer_handle)
{
    GPIO_InitTypeDef pwm_pins = {
        .Mode  = GPIO_MODE_AF_PP,
        .Pull  = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_HIGH,
    };

    if (timer_handle->Instance == B6NEO_POWER_STAGE_PWM_TIMER)
    {
        __HAL_RCC_GPIOB_CLK_ENABLE();
        __HAL_RCC_GPIOA_CLK_ENABLE();
        pwm_pins.Pin = B6NEO_BOOST_PWM_COMPLEMENT_PIN | B6NEO_BUCK_PWM_COMPLEMENT_PIN;
        HAL_GPIO_Init(B6NEO_BOOST_PWM_COMPLEMENT_PORT, &pwm_pins);
        pwm_pins.Pin = B6NEO_BOOST_PWM_PIN | B6NEO_BUCK_PWM_PIN;
        HAL_GPIO_Init(B6NEO_BOOST_PWM_PORT, &pwm_pins);
    }
    else if (timer_handle->Instance == B6NEO_BUZZER_TIMER)
    {
        __HAL_RCC_GPIOA_CLK_ENABLE();
        pwm_pins.Pin = B6NEO_BUZZER_PIN;
        HAL_GPIO_Init(B6NEO_BUZZER_PORT, &pwm_pins);
    }
    else if (timer_handle->Instance == B6NEO_LCD_BACKLIGHT_TIMER)
    {
        __HAL_RCC_GPIOB_CLK_ENABLE();
        pwm_pins.Pin = B6NEO_LCD_BACKLIGHT_PIN | B6NEO_FAN_PIN;
        HAL_GPIO_Init(B6NEO_LCD_BACKLIGHT_PORT, &pwm_pins);
    }
}

/* Reconfigure the TIM1 handle already initialized by board_init_tim1. The stock app uses PWM mode 2 on buck CH2 and
 * boost CH1, in that order, with a dead-time setting of 5. Startup clears the compares before start_output_pwm_channels
 * enables the outputs. */
static void board_configure_power_stage_pwm(void)
{
    TIM_OC_InitTypeDef pwm_channel = {
        .OCMode       = TIM_OCMODE_PWM2,
        .Pulse        = 10,
        .OCPolarity   = TIM_OCPOLARITY_HIGH,
        .OCNPolarity  = TIM_OCNPOLARITY_HIGH,
        .OCFastMode   = TIM_OCFAST_ENABLE,
        .OCIdleState  = TIM_OCIDLESTATE_SET,
        .OCNIdleState = TIM_OCNIDLESTATE_RESET,
    };
    const TIM_BreakDeadTimeConfigTypeDef dead_time = {
        .OffStateRunMode  = TIM_OSSR_DISABLE,
        .OffStateIDLEMode = TIM_OSSI_DISABLE,
        .LockLevel        = TIM_LOCKLEVEL_OFF,
        .DeadTime         = 5,
        .BreakState       = TIM_BREAK_DISABLE,
        .BreakPolarity    = TIM_BREAKPOLARITY_HIGH,
        .AutomaticOutput  = TIM_AUTOMATICOUTPUT_DISABLE,
    };

    initialize_power_stage_pwm_timer();
    if (HAL_TIM_PWM_ConfigChannel(&output_pwm_timer, &pwm_channel, B6NEO_BUCK_PWM_CHANNEL) != HAL_OK)
    {
        fatal_error_handler();
    }
    pwm_channel.Pulse = 15;
    if (HAL_TIM_PWM_ConfigChannel(&output_pwm_timer, &pwm_channel, B6NEO_BOOST_PWM_CHANNEL) != HAL_OK ||
        HAL_TIMEx_ConfigBreakDeadTime(&output_pwm_timer, &dead_time) != HAL_OK)
    {
        fatal_error_handler();
    }
    HAL_TIM_MspPostInit(&output_pwm_timer);
}

static void initialize_power_stage_pwm_timer(void)
{
    TIM_ClockConfigTypeDef timer_clock = {
        .ClockSource = TIM_CLOCKSOURCE_INTERNAL,
    };
    TIM_MasterConfigTypeDef timer_sync = {
        .MasterOutputTrigger = TIM_TRGO_RESET,
        .MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE,
    };

    output_pwm_timer.Instance = B6NEO_POWER_STAGE_PWM_TIMER;
    output_pwm_timer.Init     = (TIM_Base_InitTypeDef){
        .Prescaler         = 0,
        .CounterMode       = TIM_COUNTERMODE_UP,
        .Period            = OUTPUT_PWM_ARR_200_KHZ,
        .ClockDivision     = TIM_CLOCKDIVISION_DIV1,
        .RepetitionCounter = 0,
        .AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE,
    };
    if (HAL_TIM_Base_Init(&output_pwm_timer) != HAL_OK ||
        HAL_TIM_ConfigClockSource(&output_pwm_timer, &timer_clock) != HAL_OK ||
        HAL_TIM_PWM_Init(&output_pwm_timer) != HAL_OK ||
        HAL_TIMEx_MasterConfigSynchronization(&output_pwm_timer, &timer_sync) != HAL_OK)
    {
        fatal_error_handler();
    }
}

/* Enable LSI, start the independent watchdog with /256 and reload 512, then refresh it once. The stock
 *
 * foreground
 * loop refreshes it later. */

static void board_init_iwdg(void)
{
    RCC_OscInitTypeDef lsi_config = {
        .OscillatorType = RCC_OSCILLATORTYPE_LSI,
        .LSIState       = RCC_LSI_ON,
    };

    if (HAL_RCC_OscConfig(&lsi_config) != HAL_OK)
    {
        fatal_error_handler();
    }

    board_watchdog.Instance       = B6NEO_WATCHDOG_INSTANCE;
    board_watchdog.Init.Prescaler = IWDG_PRESCALER_256;
    board_watchdog.Init.Reload    = 0x200;

    if (HAL_IWDG_Init(&board_watchdog) != HAL_OK)
    {
        fatal_error_handler();
    }
    HAL_IWDG_Refresh(&board_watchdog);
}

/* Reclaim PB7 from TIM4 and preload the GPIO output low. */
static void board_init_fan_gpio(void)

{
    GPIO_InitTypeDef fan_gpio = {
        .Pin   = B6NEO_FAN_PIN,
        .Mode  = GPIO_MODE_OUTPUT_PP,
        .Pull  = GPIO_PULLUP,
        .Speed = GPIO_SPEED_FREQ_LOW,
    };

    __HAL_RCC_GPIOB_CLK_ENABLE();
    HAL_GPIO_WritePin(B6NEO_FAN_PORT, B6NEO_FAN_PIN, GPIO_PIN_RESET);
    HAL_GPIO_Init(B6NEO_FAN_PORT, &fan_gpio);
    return;
}

/* Write the six active-high discharge outputs in cell order. DAT_08023214 and gpiob_bsrr_addr_08023218 are GPIOC and
 *
 * GPIOB aliases. */
void set_balance_discharge_mask(uint32_t cell_mask)
{
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    if (cell_mask != 0 &&
        (adc_acquisition_fault_latched() || charger_fault_is_active() || internal_flash_write_in_progress()))
    {
        cell_mask = 0;
    }
    board_write_output_pin(B6NEO_BALANCE_CELL_1_PORT,
                           B6NEO_BALANCE_CELL_1_PIN,
                           (cell_mask & (1u << 0)) ? B6NEO_BALANCE_DISCHARGE_STATE : GPIO_PIN_RESET);
    board_write_output_pin(B6NEO_BALANCE_CELL_2_PORT,
                           B6NEO_BALANCE_CELL_2_PIN,
                           (cell_mask & (1u << 1)) ? B6NEO_BALANCE_DISCHARGE_STATE : GPIO_PIN_RESET);
    board_write_output_pin(B6NEO_BALANCE_CELL_3_PORT,
                           B6NEO_BALANCE_CELL_3_PIN,
                           (cell_mask & (1u << 2)) ? B6NEO_BALANCE_DISCHARGE_STATE : GPIO_PIN_RESET);
    board_write_output_pin(B6NEO_BALANCE_CELL_4_PORT,
                           B6NEO_BALANCE_CELL_4_PIN,
                           (cell_mask & (1u << 3)) ? B6NEO_BALANCE_DISCHARGE_STATE : GPIO_PIN_RESET);
    board_write_output_pin(B6NEO_BALANCE_CELL_5_PORT,
                           B6NEO_BALANCE_CELL_5_PIN,
                           (cell_mask & (1u << 4)) ? B6NEO_BALANCE_DISCHARGE_STATE : GPIO_PIN_RESET);
    board_write_output_pin(B6NEO_BALANCE_CELL_6_PORT,
                           B6NEO_BALANCE_CELL_6_PIN,
                           (cell_mask & (1u << 5)) ? B6NEO_BALANCE_DISCHARGE_STATE : GPIO_PIN_RESET);
    const uint8_t stopped = balance_bleed_active_mask & (uint8_t)~cell_mask;
    if (stopped != 0)
    {
        const uint32_t now_ms = HAL_GetTick();
        for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
        {
            if ((stopped & (1u << cell)) != 0)
            {
                balance_bleed_stopped_ms[cell] = now_ms;
            }
        }
        balance_bleed_stopped_mask |= stopped;
    }
    balance_bleed_active_mask = (uint8_t)cell_mask;
    __set_PRIMASK(interrupt_mask);
}

uint8_t get_balance_discharge_mask(void)
{
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    const uint8_t cell_mask = (board_output_pin_is_high(B6NEO_BALANCE_CELL_1_PORT, B6NEO_BALANCE_CELL_1_PIN) << 0) |
                              (board_output_pin_is_high(B6NEO_BALANCE_CELL_2_PORT, B6NEO_BALANCE_CELL_2_PIN) << 1) |
                              (board_output_pin_is_high(B6NEO_BALANCE_CELL_3_PORT, B6NEO_BALANCE_CELL_3_PIN) << 2) |
                              (board_output_pin_is_high(B6NEO_BALANCE_CELL_4_PORT, B6NEO_BALANCE_CELL_4_PIN) << 3) |
                              (board_output_pin_is_high(B6NEO_BALANCE_CELL_5_PORT, B6NEO_BALANCE_CELL_5_PIN) << 4) |
                              (board_output_pin_is_high(B6NEO_BALANCE_CELL_6_PORT, B6NEO_BALANCE_CELL_6_PIN) << 5);
    __set_PRIMASK(interrupt_mask);
    return cell_mask;
}

uint8_t get_recent_balance_discharge_mask(uint32_t hold_ms)
{
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    const uint32_t now_ms = HAL_GetTick();
    for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
    {
        const uint8_t bit = (uint8_t)(1u << cell);
        if ((balance_bleed_stopped_mask & bit) != 0 && now_ms - balance_bleed_stopped_ms[cell] >= hold_ms)
        {
            balance_bleed_stopped_mask &= (uint8_t)~bit;
        }
    }
    const uint8_t mask = balance_bleed_active_mask | balance_bleed_stopped_mask;
    __set_PRIMASK(interrupt_mask);
    return mask;
}

void fatal_error_handler(void)

{
    __disable_irq();
    do
    {
        // WARNING: Do nothing block with infinite loop
    } while (true);
}

// -----------------------------------------------------------------------------
// Peripheral Setup Helpers
// -----------------------------------------------------------------------------

/* Initialize LVGL, then register the display and keypad port drivers. */
static void initialize_lvgl_and_drivers(void)

{
    lv_init();
    lv_port_disp_init();
    lv_port_indev_init(NULL);
    return;
}

/* The stock ADCs start in continuous mode with one software-triggered rank. */
static void
configure_board_adc(ADC_HandleTypeDef* adc, ADC_TypeDef* peripheral, uint32_t first_channel, uint32_t sample_time)
{
    ADC_ChannelConfTypeDef initial_channel = {
        .Channel      = first_channel,
        .Rank         = ADC_REGULAR_RANK_1,
        .SamplingTime = sample_time,
    };

    adc->Instance                   = peripheral;
    adc->Init.DataAlign             = ADC_DATAALIGN_RIGHT;
    adc->Init.ScanConvMode          = ADC_SCAN_DISABLE;
    adc->Init.ContinuousConvMode    = ENABLE;
    adc->Init.NbrOfConversion       = 1;
    adc->Init.DiscontinuousConvMode = DISABLE;
    adc->Init.ExternalTrigConv      = ADC_SOFTWARE_START;
    if (HAL_ADC_Init(adc) != HAL_OK)
    {
        fatal_error_handler();
    }
    if (HAL_ADC_ConfigChannel(adc, &initial_channel) != HAL_OK)
    {
        fatal_error_handler();
    }
}
