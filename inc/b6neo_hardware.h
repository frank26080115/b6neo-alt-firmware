#ifndef B6NEO_HARDWARE_H
#define B6NEO_HARDWARE_H

/*
 * SkyRC B6neo board mappings recovered from the v2.17 image. The teardown
 * identifies the MCU as CKS32F103RET6.

 * *
 * See docs/reverse-engineering-notes.md.
 *
 * The GPIO ports, pin masks, ADC channels, and timers use STM32F1
 *

 * * CMSIS/HAL
 * names. Include the appropriate driver headers where those names are used.
 * The STM32F103xE
 *
 *
 * compatibility definitions come from the ST headers.
 * Board wiring and revision differences still need
 * confirmation

 * * on hardware.
 */

/* Board version displayed by the stock System Info screen. */
#define B6NEO_HARDWARE_VERSION "1.00"

/*
 * The front-panel Plus (+) button is Up on PA10.
 * The front-panel Minus (-) button is Down on PC14.
 * The center
 * Confirm button is on PC15.
 * All three inputs are active-low with pull-ups. Plus increases numeric
 * settings and
 * Minus decreases them. On menu lists they move Up and Down.
 */
#define B6NEO_BUTTON_UP_PORT       GPIOA
#define B6NEO_BUTTON_UP_PIN        GPIO_PIN_10
#define B6NEO_BUTTON_DOWN_PORT     GPIOC
#define B6NEO_BUTTON_DOWN_PIN      GPIO_PIN_14
#define B6NEO_BUTTON_CONFIRM_PORT  GPIOC
#define B6NEO_BUTTON_CONFIRM_PIN   GPIO_PIN_15
#define B6NEO_BUTTON_PRESSED_STATE GPIO_PIN_RESET

/*
 * Fan, buzzer, and LCD backlight. HAL_TIM_MspPostInit sets PB6/PB7 to TIM4
 * alternate function initially.
 *
 *
 * board_init_fan_gpio (FUN_0802321c) changes
 * PB7 back to a GPIO output held low.
 *
 * update_temperature_and_fan_control

 * * drives the fan via DAT_08013bb8.
 * set_buzzer_tone uses TIM2 CCR1.
 *
 * lcd_set_backlight_duty_percent and
 * lcd_service_backlight use TIM4 CCR1
 * via DAT_0800d110 and DAT_0801e04c.
 */
#define B6NEO_FAN_PORT              GPIOB
#define B6NEO_FAN_PIN               GPIO_PIN_7
#define B6NEO_FAN_ON_STATE          GPIO_PIN_SET
#define B6NEO_BUZZER_PORT           GPIOA
#define B6NEO_BUZZER_PIN            GPIO_PIN_0
#define B6NEO_BUZZER_TIMER          TIM2
#define B6NEO_BUZZER_TIMER_CHANNEL  TIM_CHANNEL_1
#define B6NEO_LCD_BACKLIGHT_PORT    GPIOB
#define B6NEO_LCD_BACKLIGHT_PIN     GPIO_PIN_6
#define B6NEO_LCD_BACKLIGHT_TIMER   TIM4
#define B6NEO_LCD_BACKLIGHT_CHANNEL TIM_CHANNEL_1

/*
 * LCD 8080-style, 8-bit parallel bus. D0 through D7 are PC6 through PC13
 * in order. lcd_set_bus_input and
 *
 *
 * lcd_set_bus_output use mask 0x3FC0.
 * lcd_write_data8 and lcd_write_command set PB3 high for data and low for
 *
 *

 * * commands, assert PB11 low, and pulse PD2 low. lcd_read_data8 pulses PB15
 * low and puts PD2 high.
 *
 * lcd_reset_and_init
 * pulses PB12 low.
 * Old GPIO references include DAT_080194c8, gpiob_bsrr_addr_080194c4,
 *
 *
 * gpiod_brr_addr_080194cc,
 * gpiob_bsrr_addr_08019388, DAT_08019428,
 * and DAT_08019474.
 */
#define B6NEO_LCD_DATA_PORT            GPIOC
#define B6NEO_LCD_DATA_SHIFT           6u
#define B6NEO_LCD_DATA_MASK            (0xFFu << B6NEO_LCD_DATA_SHIFT)
#define B6NEO_LCD_REGISTER_SELECT_PORT GPIOB
#define B6NEO_LCD_REGISTER_SELECT_PIN  GPIO_PIN_3
#define B6NEO_LCD_CHIP_SELECT_PORT     GPIOB
#define B6NEO_LCD_CHIP_SELECT_PIN      GPIO_PIN_11
#define B6NEO_LCD_RESET_PORT           GPIOB
#define B6NEO_LCD_RESET_PIN            GPIO_PIN_12
#define B6NEO_LCD_READ_STROBE_PORT     GPIOB
#define B6NEO_LCD_READ_STROBE_PIN      GPIO_PIN_15
#define B6NEO_LCD_WRITE_STROBE_PORT    GPIOD
#define B6NEO_LCD_WRITE_STROBE_PIN     GPIO_PIN_2
#define B6NEO_LCD_WIDTH_PIXELS         160u
#define B6NEO_LCD_HEIGHT_PIXELS        128u

/*
 * USB-PD controller bus. The teardown suggests Southchip SC2021A.
 * HAL_I2C_MspInit selects I2C1 remap and
 *
 *
 * alternate
 * function open-drain on DAT_080163c4. board_init_i2c1 and
 * reinitialize_usb_pd_i2c (FUN_08023274) set


 * * * 100 kHz.
 * usb_pd_i2c_shifted_address_ptr_08014674 stores 0x42 for HAL.
 */
#define B6NEO_USB_PD_I2C              I2C1
#define B6NEO_USB_PD_I2C_SCL_PORT     GPIOB
#define B6NEO_USB_PD_I2C_SCL_PIN      GPIO_PIN_8
#define B6NEO_USB_PD_I2C_SDA_PORT     GPIOB
#define B6NEO_USB_PD_I2C_SDA_PIN      GPIO_PIN_9
#define B6NEO_USB_PD_I2C_CLOCK_HZ     100000u
#define B6NEO_USB_PD_I2C_ADDRESS_7BIT 0x21u

/*
 * Output stage. board_init_tim1 and HAL_TIM_MspPostInit configure both
 * normal and complementary outputs.
 *
 *
 * board_configure_power_stage_pwm
 * (FUN_08023304) reconfigures the same TIM1 handle during application startup.
 *

 * *
 * The stock Debug screen's Bo and Bu compare values are TIM1 CCR1 and CCR2.
 * Rel_en drives PB5 high to enable
 * the
 *
 * output. See start_output_pwm_channels,
 * disable_pb5_and_clear_output_pwm (gpiob_brr_addr_0803f82c), and

 * *
 *
 * stop_charger_output_and_clear_mode (gpiob_brr_addr_08025a04).
 */
#define B6NEO_POWER_STAGE_PWM_TIMER     TIM1
#define B6NEO_BOOST_PWM_CHANNEL         TIM_CHANNEL_1
#define B6NEO_BOOST_PWM_PORT            GPIOA
#define B6NEO_BOOST_PWM_PIN             GPIO_PIN_8
#define B6NEO_BOOST_PWM_COMPLEMENT_PORT GPIOB
#define B6NEO_BOOST_PWM_COMPLEMENT_PIN  GPIO_PIN_13
#define B6NEO_BUCK_PWM_CHANNEL          TIM_CHANNEL_2
#define B6NEO_BUCK_PWM_PORT             GPIOA
#define B6NEO_BUCK_PWM_PIN              GPIO_PIN_9
#define B6NEO_BUCK_PWM_COMPLEMENT_PORT  GPIOB
#define B6NEO_BUCK_PWM_COMPLEMENT_PIN   GPIO_PIN_14
#define B6NEO_OUTPUT_ENABLE_PORT        GPIOB
#define B6NEO_OUTPUT_ENABLE_PIN         GPIO_PIN_5
#define B6NEO_OUTPUT_ENABLE_STATE       GPIO_PIN_SET
#define B6NEO_OUTPUT_DISABLE_STATE      GPIO_PIN_RESET

/*
 * PB4 is set when the USB-PD input is accepted and is also driven by the
 * input overvoltage path. The circuit it


 * * * controls is unverified.
 * See refresh_input_source_and_voltage_status and
 *
 *
 *
 * process_adc1_scan_and_update_measurements (DAT_08018dcc and DAT_08021508).
 */
#define B6NEO_INPUT_PATH_CONTROL_PORT GPIOB
#define B6NEO_INPUT_PATH_CONTROL_PIN  GPIO_PIN_4

/*
 * Balance discharge controls. Mask bits 0 through 5 correspond to
 * cells 1 through 6 and drive the selected
 *
 *
 * outputs high.
 * set_balance_discharge_mask (FUN_0802318c) writes DAT_08023214 (GPIOC)
 * and
 *
 *
 * gpiob_bsrr_addr_08023218.
 */
#define B6NEO_BALANCE_CELL_1_PORT     GPIOC
#define B6NEO_BALANCE_CELL_1_PIN      GPIO_PIN_4
#define B6NEO_BALANCE_CELL_2_PORT     GPIOC
#define B6NEO_BALANCE_CELL_2_PIN      GPIO_PIN_5
#define B6NEO_BALANCE_CELL_3_PORT     GPIOB
#define B6NEO_BALANCE_CELL_3_PIN      GPIO_PIN_0
#define B6NEO_BALANCE_CELL_4_PORT     GPIOB
#define B6NEO_BALANCE_CELL_4_PIN      GPIO_PIN_1
#define B6NEO_BALANCE_CELL_5_PORT     GPIOB
#define B6NEO_BALANCE_CELL_5_PIN      GPIO_PIN_2
#define B6NEO_BALANCE_CELL_6_PORT     GPIOB
#define B6NEO_BALANCE_CELL_6_PIN      GPIO_PIN_10
#define B6NEO_BALANCE_DISCHARGE_STATE GPIO_PIN_SET

/*
 * Cell voltage mux. select_cell_voltage_mux_channel writes select bit 0 to PC2 and bit 1 to PC3
 * via
 *
 * DAT_08023188.
 * The scan table at 0x0804065C (DAT_08025734) routes
 * cells 3 through 6 to ADC1 IN2 with the select

 * * values below.
 */
#define B6NEO_CELL_MUX_SELECT_PORT  GPIOC
#define B6NEO_CELL_MUX_SELECT_0_PIN GPIO_PIN_2
#define B6NEO_CELL_MUX_SELECT_1_PIN GPIO_PIN_3
#define B6NEO_CELL_3_MUX_SELECT     0u
#define B6NEO_CELL_4_MUX_SELECT     2u
#define B6NEO_CELL_5_MUX_SELECT     3u
#define B6NEO_CELL_6_MUX_SELECT     1u

/*
 * ADC1 reprograms regular rank 1 in configure_and_start_next_adc_sample using the stock scan table
 * at
 *
 * 0x0804065C.
 * The decoded slots below index DAT_080214ec. They differ
 * from the scan index because some channels

 * * are sampled
 * multiple times.
 * HAL_ADC_MspInit binds DMA1 channel 1 (DAT_08014cdc) to ADC1.
 *
 *
 * calibrate_adcs_and_start_adc1_dma
 * (FUN_0800cb48) starts a 36-sample DMA
 * transfer. ADC2 independently reads PA7

 * * for the fast overvoltage check.
 */
#define B6NEO_SCAN_ADC                  ADC1
#define B6NEO_SCAN_ADC_DMA_CHANNEL      DMA1_Channel1
#define B6NEO_SCAN_ADC_DMA_SAMPLE_COUNT 36u

/* ADC1 decoded slots 0 and 1 are direct cell-voltage inputs. */
#define B6NEO_CELL_1_SENSE_PORT    GPIOA
#define B6NEO_CELL_1_SENSE_PIN     GPIO_PIN_3
#define B6NEO_CELL_1_SENSE_CHANNEL ADC_CHANNEL_3
#define B6NEO_CELL_2_SENSE_PORT    GPIOA
#define B6NEO_CELL_2_SENSE_PIN     GPIO_PIN_1
#define B6NEO_CELL_2_SENSE_CHANNEL ADC_CHANNEL_1

/* ADC1 decoded slots 2 through 5 are cell voltages from the analog mux. */
#define B6NEO_CELL_MUX_SENSE_PORT    GPIOA
#define B6NEO_CELL_MUX_SENSE_PIN     GPIO_PIN_2
#define B6NEO_CELL_MUX_SENSE_CHANNEL ADC_CHANNEL_2

/* ADC1 slot 6 is the charger input voltage (Vi). Slot 7 is the output voltage (Vo). */
#define B6NEO_INPUT_VOLTAGE_SENSE_PORT  GPIOA
#define B6NEO_INPUT_VOLTAGE_SENSE_PIN   GPIO_PIN_5
#define B6NEO_INPUT_VOLTAGE_CHANNEL     ADC_CHANNEL_5
#define B6NEO_OUTPUT_VOLTAGE_SENSE_PORT GPIOA
#define B6NEO_OUTPUT_VOLTAGE_SENSE_PIN  GPIO_PIN_7
#define B6NEO_OUTPUT_VOLTAGE_CHANNEL    ADC_CHANNEL_7
#define B6NEO_FAST_OUTPUT_VOLTAGE_ADC   ADC2

/* ADC1 slot 8 is sampled on PA6. The attached circuit's function is unverified. */
#define B6NEO_AUX_ANALOG_SENSE_PORT GPIOA
#define B6NEO_AUX_ANALOG_SENSE_PIN  GPIO_PIN_6
#define B6NEO_AUX_ANALOG_CHANNEL    ADC_CHANNEL_6

/* ADC1 slot 9 feeds calibrate_output_current_and_dispatch_feedback (Co). */
#define B6NEO_OUTPUT_CURRENT_SENSE_PORT GPIOA
#define B6NEO_OUTPUT_CURRENT_SENSE_PIN  GPIO_PIN_4
#define B6NEO_OUTPUT_CURRENT_CHANNEL    ADC_CHANNEL_4

/* ADC1 slot 10 feeds temperature_from_adc_lookup via DAT_08013bac + 0x28. */
#define B6NEO_TEMPERATURE_SENSE_PORT GPIOC
#define B6NEO_TEMPERATURE_SENSE_PIN  GPIO_PIN_1
#define B6NEO_TEMPERATURE_CHANNEL    ADC_CHANNEL_11

/* ADC1 slot 13 feeds the reverse-polarity check. The PC0 analog circuit is unverified. */
#define B6NEO_POLARITY_SENSE_PORT    GPIOC
#define B6NEO_POLARITY_SENSE_PIN     GPIO_PIN_0
#define B6NEO_POLARITY_SENSE_CHANNEL ADC_CHANNEL_10

/*
 * Other MCU connections. TIM3 runs the board's periodic service without a
 * pin output (board_init_tim3 and
 *
 *
 * HAL_TIM_PeriodElapsedCallback). PA11/PA12 are the MCU's USB
 * data pins. Stock board_init_gpio drives both high at


 * * * startup. The RS2228
 * observed in the teardown can switch a USB pair. Its connections to this
 * pair and the

 * *
 * connector, control wiring, and D+ pull-up location need tracing.
 */
#define B6NEO_BOARD_SERVICE_TIMER TIM3
#define B6NEO_USB_DM_PORT         GPIOA
#define B6NEO_USB_DM_PIN          GPIO_PIN_11
#define B6NEO_USB_DP_PORT         GPIOA
#define B6NEO_USB_DP_PIN          GPIO_PIN_12

/* board_init_iwdg starts the independent watchdog using LSI (DAT_080232fc). */
#define B6NEO_WATCHDOG_INSTANCE IWDG

/* HAL_MspInit requests SWD-only mode via DAT_0801651c, freeing the JTAG pins. */
#define B6NEO_SWDIO_PORT GPIOA
#define B6NEO_SWDIO_PIN  GPIO_PIN_13
#define B6NEO_SWCLK_PORT GPIOA
#define B6NEO_SWCLK_PIN  GPIO_PIN_14

/* PA15 low routes connector USB data to the MCU on the tested board. */
#define B6NEO_USB_ROUTE_SELECT_PORT GPIOA
#define B6NEO_USB_ROUTE_SELECT_PIN  GPIO_PIN_15
#define B6NEO_USB_ROUTE_MCU         GPIO_PIN_RESET
#define B6NEO_USB_ROUTE_DISCONNECT  GPIO_PIN_SET

#endif /* B6NEO_HARDWARE_H */
