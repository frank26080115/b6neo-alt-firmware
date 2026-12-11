/*
 * Shared fan, buzzer, and button services.
 *
 * Own the temperature-based fan policy, audible feedback, and keypad debounce and hold handling. Board GPIO and timer
 * setup stay in the hardware layer. The LVGL callback routes actions to the screens.
 */

#include "misc_io.h"
#include "debug_fault_log.h"
#include "stm32f1xx_hal_gpio.h"
#include "b6neo_hardware.h"

#if defined(B6NEO_STANDALONE_GAME)
void set_charger_output_enable(output_enable_command_t command)
{
    /* This build only parks PB5, before C storage initialization. */
    (void)command;
    B6NEO_OUTPUT_ENABLE_PORT->BRR = B6NEO_OUTPUT_ENABLE_PIN;
}
#else

#include <stddef.h>

#include "charge_mgnt.h"
#include "hw_self_test.h"
#include "init.h"
#include "middle/adc.h"
#include "middle/board_outputs.h"
#include "middle/flash_nvm.h"
#include "middle/pwm.h"
#include "misc_utils.h"
#include "nvm_config.h"
#include "screens.h"
#include "b6neo_types.h"

/* Stock 0x20003614: track one press from the first active sample to release or hold detection. Timing values are set
 * during application startup. */
typedef struct
{
    uint8_t  tracking_press;
    uint32_t press_started_ms;
    uint16_t debounce_ms;
    uint16_t hold_threshold_ms;
} keypad_timing_t;

typedef struct
{
    uint8_t request;
    uint8_t step;
} buzzer_sequence_t;

_Static_assert(offsetof(keypad_timing_t, press_started_ms) == 4, "keypad tick offset");

b6neo_keypad_action_t        keypad_action = B6NEO_KEY_NONE; /* Stock action at 0x2000019C. */
uint8_t                      keypad_hold_rearm_request;      /* Stock 0x20000194. */
static keypad_timing_t       keypad_timing;
static uint8_t               keypad_hold_armed       = 1;              /* Stock 0x2000019E. */
static b6neo_keypad_action_t keypad_candidate_action = B6NEO_KEY_NONE; /* Stock candidate at 0x2000019D. */

static buzzer_sequence_t repeating_alert     = {.step = 0x10}; /* Stock 0x200001FC and 0x20000202. */
static buzzer_sequence_t three_tone_sequence = {.step = 4};    /* Stock 0x200001FD and 0x20000201. */
static buzzer_sequence_t completion_sequence = {.step = 0x0B}; /* Stock 0x200001FE and 0x200001FF. */
static uint8_t           buzzer_duty_percent = 10;             /* Stock 0x20000200. */
static uint32_t          completion_repeat_ticks;              /* Stock 0x20000204. */
static uint32_t          last_buzzer_sequence_tick_ms;         /* Stock 0x20000098. */

static volatile bool output_enable_frequency;
#if B6NEO_DEBUG
static volatile uint16_t hardware_output_test_ticks;
static uint16_t          hardware_output_test_duration_ms;
static uint32_t          hardware_output_test_started_ms;
static volatile uint32_t hardware_bleed_test_remaining_s;
static uint32_t          hardware_bleed_test_last_second_ms;
#endif

enum
{
    BUZZER_TIMER_HZ          = 1000000,
    KEYPAD_MIN_INPUT_MV      = 7500,
    KEYPAD_ACTION_QUEUE_SIZE = 8,
};

/* The USB CLI and keypad poller both run in the foreground. */
static uint8_t queued_keypad_actions[KEYPAD_ACTION_QUEUE_SIZE];
static uint8_t keypad_queue_head;
static uint8_t keypad_queue_count;

/* Stock 0x0804071A: descending ADC thresholds for 0.0 through 110.0 degrees. */
static const uint16_t ntc_adc_thresholds[] = {
    784, 775, 766, 757, 747, 738, 728, 717, 707, 696, 685, 674, 662, 651, 639, 627, 616, 604, 593, 581, 569, 558, 546,
    535, 523, 512, 501, 490, 479, 469, 459, 448, 438, 427, 416, 406, 395, 385, 375, 364, 354, 345, 335, 326, 318, 310,
    302, 294, 286, 278, 270, 263, 256, 248, 241, 234, 228, 221, 215, 209, 203, 197, 191, 186, 180, 175, 169, 164, 159,
    154, 150, 145, 141, 137, 133, 129, 126, 123, 119, 116, 113, 110, 107, 104, 101, 99,  96,  93,  90,  88,  85,  83,
    81,  79,  77,  75,  73,  70,  68,  66,  64,  62,  60,  59,  57,  55,  54,  53,  51,  50,  49,
};

static b6neo_keypad_action_t scan_debounced_keypad_action(int rearm_hold);
static int                   temperature_from_adc_lookup(int adc_sample);
static uint32_t              step_three_tone_sequence(uint32_t request);
static void                  step_repeating_buzzer_alert(uint32_t request);
static void                  step_completion_buzzer_sequence(uint32_t request);
#if B6NEO_DEBUG
static bool hardware_test_has_live_adc(void);
#endif

/* Stock v2.17 routines retained for review while their dependencies are ported. */

/* TIM3 calls this every millisecond. Toggling on each call produces a 500 Hz square wave. */
void set_charger_output_enable(output_enable_command_t command)
{
    if (command == OUTPUT_ENABLE_FREQUENCY_TICK && !output_enable_frequency)
    {
        return;
    }

    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    if (command != OUTPUT_ENABLE_FREQUENCY_TICK || output_enable_frequency)
    {
        const bool toggle =
            command == OUTPUT_ENABLE_FREQUENCY_TICK || (command == OUTPUT_ENABLE_TOGGLE && !output_enable_frequency);
        const bool enabled = toggle ? !board_output_pin_is_high(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN)
                                    : command == OUTPUT_ENABLE_ON;
        if (command != OUTPUT_ENABLE_FREQUENCY_TICK)
        {
            output_enable_frequency = command == OUTPUT_ENABLE_FREQUENCY;
        }
#if B6NEO_DEBUG
        const bool changed = enabled != board_output_pin_is_high(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN);
#endif
        board_write_output_pin(B6NEO_OUTPUT_ENABLE_PORT,
                               B6NEO_OUTPUT_ENABLE_PIN,
                               enabled ? B6NEO_OUTPUT_ENABLE_STATE : B6NEO_OUTPUT_DISABLE_STATE);
#if B6NEO_DEBUG
        if (changed)
        {
            debug_trace_event(DEBUG_TRACE_PB5, enabled);
        }
#endif
    }
    __set_PRIMASK(irq_mask);
}

#if B6NEO_DEBUG
bool start_hardware_output_test(
    uint16_t ccr1, uint16_t ccr2, output_enable_command_t command, uint16_t duration_ms, uint16_t arr)
{
    if (duration_ms == 0 || duration_ms > HARDWARE_OUTPUT_TEST_MAX_MS ||
        (command != OUTPUT_ENABLE_OFF && command != OUTPUT_ENABLE_ON && command != OUTPUT_ENABLE_FREQUENCY))
    {
        return false;
    }

    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    const bool can_start = charger_outputs_are_idle() && charger_startup_checks_allow_output() &&
                           hardware_test_has_live_adc() && !charger_fault_is_active() &&
                           !internal_flash_write_in_progress() &&
                           charger_input_state.input_voltage_mv >= B6NEO_INPUT_PRESENT_THRESHOLD_MV &&
                           charger_input_state.input_voltage_mv <= B6NEO_DC_INPUT_MAXIMUM_MV;
    const bool started   = can_start && start_hardware_test_pwm(ccr1, ccr2, arr);
    if (started)
    {
        hardware_output_test_started_ms  = HAL_GetTick();
        hardware_output_test_duration_ms = duration_ms;
        hardware_output_test_ticks       = duration_ms;
        set_charger_output_enable(command);
    }
    __set_PRIMASK(irq_mask);
    return started;
}

bool stop_hardware_output_test(void)
{
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    const bool was_active = hardware_output_test_is_active();
    if (was_active)
    {
        set_charger_output_enable(OUTPUT_ENABLE_OFF);
        stop_output_pwm_channels();
        clear_output_pwm_compares();
        hardware_output_test_ticks = 0;
    }
    __set_PRIMASK(irq_mask);
    return was_active;
}

bool hardware_output_test_is_active(void)
{
    return hardware_output_test_ticks != 0;
}

void service_hardware_output_test_tick(void)
{
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    if (hardware_output_test_ticks == 1)
    {
        stop_hardware_output_test();
    }
    else if (hardware_output_test_ticks > 1)
    {
        --hardware_output_test_ticks;
    }
    __set_PRIMASK(irq_mask);
}

void service_hardware_output_test_deadline(void)
{
    if (hardware_output_test_is_active() &&
        (HAL_GetTick() - hardware_output_test_started_ms >= hardware_output_test_duration_ms ||
         charger_input_state.input_voltage_mv < B6NEO_INPUT_PRESENT_THRESHOLD_MV ||
         charger_input_state.input_voltage_mv > B6NEO_DC_INPUT_MAXIMUM_MV))
    {
        stop_hardware_output_test();
    }
}

bool start_hardware_bleed_test(uint8_t mask, uint32_t duration_s)
{
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    const bool can_start = duration_s != 0 && charger_outputs_are_idle() && charger_startup_checks_allow_output() &&
                           hardware_test_has_live_adc() && !charger_fault_is_active() &&
                           !internal_flash_write_in_progress();
    if (can_start)
    {
        hardware_bleed_test_last_second_ms = HAL_GetTick();
        hardware_bleed_test_remaining_s    = duration_s;
        set_balance_discharge_mask(mask);
    }
    __set_PRIMASK(irq_mask);
    return can_start;
}

bool stop_hardware_bleed_test(void)
{
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    const bool was_active = hardware_bleed_test_is_active();
    if (was_active)
    {
        set_balance_discharge_mask(0);
        hardware_bleed_test_remaining_s = 0;
    }
    __set_PRIMASK(irq_mask);
    return was_active;
}

bool hardware_bleed_test_is_active(void)
{
    return hardware_bleed_test_remaining_s != 0;
}

void service_hardware_bleed_test(void)
{
    if (!hardware_bleed_test_is_active())
    {
        return;
    }
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    const uint32_t elapsed_s = (HAL_GetTick() - hardware_bleed_test_last_second_ms) / 1000u;
    if (elapsed_s >= hardware_bleed_test_remaining_s || charger_fault_is_active())
    {
        stop_hardware_bleed_test();
    }
    else if (elapsed_s != 0)
    {
        hardware_bleed_test_remaining_s -= elapsed_s;
        hardware_bleed_test_last_second_ms += elapsed_s * 1000u;
    }
    __set_PRIMASK(irq_mask);
}

static bool hardware_test_has_live_adc(void)
{
    if (!adc_scan_is_ready())
    {
        return false;
    }
    if (!board_outputs_are_simulated())
    {
        /* Keep protection readings live whenever the test drives physical outputs. */
        for (unsigned slot = 0; slot < ADC_SIMULATED_RESULT_COUNT; ++slot)
        {
            if (adc_simulated_readings[slot] >= 0)
            {
                return false;
            }
        }
    }
    return true;
}
#endif

/* 0x0804024C - Advance the PWM tone countdown every SysTick, then check the tone sequences every 200 HAL ticks. */
void service_buzzer(void)

{

    if (charger_input_state.tone_ticks_remaining == 0)
    {
        board_set_aux_pwm_enabled(&buzzer_pwm_timer, B6NEO_BUZZER_TIMER_CHANNEL, false);
    }
    else
    {
        --charger_input_state.tone_ticks_remaining;
        board_set_aux_pwm_enabled(&buzzer_pwm_timer, B6NEO_BUZZER_TIMER_CHANNEL, true);
    }
    const int32_t sequence_elapsed_ms = elapsed_hal_ticks(last_buzzer_sequence_tick_ms);
    /* Tone durations count SysTicks. Sequence decisions use HAL_GetTick. */
    if (sequence_elapsed_ms >= 200)
    {
        step_three_tone_sequence(0);
        step_repeating_buzzer_alert(0);
        step_completion_buzzer_sequence(0);
        if (charger_runtime_state.task_status >= CHARGER_TASK_STATUS_STOPPED)
        {
            if (((uint32_t)charger_runtime_state.output_voltage_mv <
                 ((uint32_t)charger_runtime_state.terminal_pack_voltage_mv * 5) / 10) &&
                (completion_sequence.step < 0xb))
            {
                completion_sequence.step = 0xb;
            }
        }
        last_buzzer_sequence_tick_ms = HAL_GetTick();
    }
    return;
}

/* 0x08013B34 - Convert the sampled temperature and drive PB7 using startup and temperature hysteresis. */
void update_temperature_and_fan_control(void)

{
    uint16_t temperature_tenths;
    uint32_t now_ms;
    uint16_t idle_threshold_offset;

    temperature_tenths = temperature_from_adc_lookup((adc1_get_scaled_result(ADC1_RESULT_THERMISTOR) & 0xfffff) >> 4);
    charger_control_state.board_temperature_tenths_c = temperature_tenths;
    if (8000 < charger_input_state.input_voltage_mv)
    {
        if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_INACTIVE)
        {
            idle_threshold_offset = 150;
        }
        else
        {
            idle_threshold_offset = 0;
        }
        now_ms = HAL_GetTick();
        if (now_ms < 3000)
        {
            board_write_output_pin(B6NEO_FAN_PORT, B6NEO_FAN_PIN, B6NEO_FAN_ON_STATE);
        }
        else if (charger_control_state.board_temperature_tenths_c > (uint16_t)(idle_threshold_offset + 410U))
        {
            board_write_output_pin(B6NEO_FAN_PORT, B6NEO_FAN_PIN, B6NEO_FAN_ON_STATE);
        }
        else if (charger_control_state.board_temperature_tenths_c < (uint16_t)(idle_threshold_offset + 370U))
        {
            board_write_output_pin(B6NEO_FAN_PORT, B6NEO_FAN_PIN, GPIO_PIN_RESET);
        }
    }
    return;
}

/* 0x08019208 - Sample the keypad if input is at least 7.5 V. Publish the action, request a 2700 Hz key tone and
 * timestamp the event. */
b6neo_keypad_action_t poll_keypad_action_and_beep(void)

{
    if (charger_input_state.input_voltage_mv < KEYPAD_MIN_INPUT_MV)
    {
        keypad_queue_count = 0;
        keypad_action      = B6NEO_KEY_NONE;
        return B6NEO_KEY_NONE;
    }
    keypad_action = scan_debounced_keypad_action(keypad_hold_rearm_request);
    if (keypad_action == B6NEO_KEY_NONE && !keypad_timing.tracking_press && keypad_queue_count != 0)
    {
        keypad_action     = (b6neo_keypad_action_t)queued_keypad_actions[keypad_queue_head];
        keypad_queue_head = (keypad_queue_head + 1u) % KEYPAD_ACTION_QUEUE_SIZE;
        --keypad_queue_count;
    }
    if (keypad_action != B6NEO_KEY_NONE)
    {
        set_buzzer_tone(2700, 50, 1);
    }
    return keypad_action;
}

bool queue_keypad_action(b6neo_keypad_action_t action)
{
    /* The debug calibration command queues the same three-button chord as the keypad. */
    const bool supported_action =
        (action >= B6NEO_KEY_PC14_TAP && action <= B6NEO_KEY_PC15_HOLD) || action == B6NEO_KEY_ALL_THREE_HOLD;
    if (!supported_action || charger_input_state.input_voltage_mv < KEYPAD_MIN_INPUT_MV ||
        keypad_queue_count == KEYPAD_ACTION_QUEUE_SIZE)
    {
        return false;
    }

    const unsigned tail         = (keypad_queue_head + keypad_queue_count) % KEYPAD_ACTION_QUEUE_SIZE;
    queued_keypad_actions[tail] = (uint8_t)action;
    ++keypad_queue_count;
    return true;
}

void clear_queued_keypad_actions(void)
{
    keypad_queue_count = 0;
}

/* 0x080191F4 - Initialize debounce and default hold timing. */
void initialize_keypad_timing(void)

{
    keypad_timing.debounce_ms       = 5;
    keypad_timing.hold_threshold_ms = 1000;
    return;
}

/* 0x08021E54 - Set the TIM2 CH1 period, PWM duty and tone duration. */
void set_buzzer_tone(int frequency_hz, int duration_ticks, int enabled)

{
    uint32_t timer_period;

    timer_period                             = BUZZER_TIMER_HZ / frequency_hz & 0xffff;
    charger_input_state.tone_ticks_remaining = (uint16_t)duration_ticks;
    if (STOCK_SECONDARY_SETTINGS.fields.buzzer_volume == 0)
    {
        buzzer_duty_percent = 0;
    }
    else if (STOCK_SECONDARY_SETTINGS.fields.buzzer_volume == 1)
    {
        buzzer_duty_percent = 2;
        charger_input_state.tone_ticks_remaining =
            (uint16_t)(((duration_ticks - (duration_ticks >> 0x1f)) & 0x1ffffU) >> 1);
    }
    else if (STOCK_SECONDARY_SETTINGS.fields.buzzer_volume == 2)
    {
        buzzer_duty_percent = 5;
    }
    else if (STOCK_SECONDARY_SETTINGS.fields.buzzer_volume == 3)
    {
        buzzer_duty_percent = 10;
    }
    if (buzzer_duty_percent == 0)
    {
        charger_input_state.tone_ticks_remaining = 0;
    }
    else
    {
        board_write_pwm_period(&buzzer_pwm_timer, timer_period);
        if (enabled == 0)
        {
            charger_input_state.tone_compare = 0;
        }
        else
        {
            charger_input_state.tone_compare = (uint16_t)((timer_period * buzzer_duty_percent) / 100);
        }
        board_write_pwm_compare(&buzzer_pwm_timer, B6NEO_BUZZER_TIMER_CHANNEL, charger_input_state.tone_compare);
    }
    return;
}

/* 0x08018F98 - Poll three active-low inputs. Qualify a tap on release after 5 ms. Recognize holds and PC15 key
 * combinations at the hold threshold. Menus generally use PC14 for down, PA10 for up and PC15 for confirm. */
static b6neo_keypad_action_t scan_debounced_keypad_action(int rearm_hold)

{
    GPIO_PinState pin_state;
    uint32_t      now_ms;

    /* The screen handler can rearm an ongoing hold for repeat input. */
    if (rearm_hold != 0)
    {
        keypad_hold_armed = 1;
    }
    if ((keypad_hold_armed != 0) &&
        (((((pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_DOWN_PORT, B6NEO_BUTTON_DOWN_PIN),
             pin_state == GPIO_PIN_RESET || (pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_UP_PORT, B6NEO_BUTTON_UP_PIN),
                                             pin_state == GPIO_PIN_RESET)) ||
            (pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_CONFIRM_PORT, B6NEO_BUTTON_CONFIRM_PIN),
             pin_state == GPIO_PIN_RESET)) ||
           ((pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_CONFIRM_PORT, B6NEO_BUTTON_CONFIRM_PIN),
             pin_state == GPIO_PIN_RESET && (pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_UP_PORT, B6NEO_BUTTON_UP_PIN),
                                             pin_state == GPIO_PIN_RESET)))) &&
          (keypad_timing.tracking_press == 0))))
    {
        /* Start timing on the first active-low sample. */
        keypad_timing.tracking_press   = 1;
        keypad_timing.press_started_ms = HAL_GetTick();
    }
    now_ms = HAL_GetTick();
    if (((keypad_hold_armed != 0) &&
         ((uint32_t)keypad_timing.debounce_ms <= (uint32_t)(now_ms - keypad_timing.press_started_ms))) &&
        (keypad_timing.tracking_press == 1))
    {
        pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_DOWN_PORT, B6NEO_BUTTON_DOWN_PIN);
        if (pin_state == GPIO_PIN_RESET)
        {
            keypad_candidate_action = B6NEO_KEY_PC14_TAP;
        }
        else
        {
            pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_UP_PORT, B6NEO_BUTTON_UP_PIN);
            if (pin_state == GPIO_PIN_RESET)
            {
                keypad_candidate_action = B6NEO_KEY_PA10_TAP;
            }
            else
            {
                pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_CONFIRM_PORT, B6NEO_BUTTON_CONFIRM_PIN);
                if (pin_state == GPIO_PIN_RESET)
                {
                    keypad_candidate_action = B6NEO_KEY_PC15_TAP;
                }
            }
        }
        if ((((active_screen_id == B6NEO_SCREEN_MAIN_CHARGER) &&
              (pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_CONFIRM_PORT, B6NEO_BUTTON_CONFIRM_PIN),
               pin_state == GPIO_PIN_RESET)) &&
             (pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_UP_PORT, B6NEO_BUTTON_UP_PIN), pin_state != GPIO_PIN_RESET)) &&
            (pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_DOWN_PORT, B6NEO_BUTTON_DOWN_PIN), pin_state != GPIO_PIN_RESET))
        {
            /* Main screen with PC15 alone uses a 2.5-second hold. */
            keypad_timing.hold_threshold_ms = 2500;
        }
        else
        {
            if (keypad_candidate_action == B6NEO_KEY_PC15_TAP)
            {
                keypad_timing.hold_threshold_ms = 2000;
            }
            else
            {
                keypad_timing.hold_threshold_ms = 1000;
            }
        }
        now_ms = HAL_GetTick();
        if ((uint32_t)keypad_timing.hold_threshold_ms <= (uint32_t)(now_ms - keypad_timing.press_started_ms))
        {
            keypad_hold_armed = 0;
            pin_state         = HAL_GPIO_ReadPin(B6NEO_BUTTON_CONFIRM_PORT, B6NEO_BUTTON_CONFIRM_PIN);
            if (((pin_state == GPIO_PIN_RESET) &&
                 (pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_UP_PORT, B6NEO_BUTTON_UP_PIN),
                  pin_state == GPIO_PIN_RESET)) &&
                (pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_DOWN_PORT, B6NEO_BUTTON_DOWN_PIN),
                 pin_state == GPIO_PIN_RESET))
            {
                return B6NEO_KEY_ALL_THREE_HOLD;
            }
            pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_CONFIRM_PORT, B6NEO_BUTTON_CONFIRM_PIN);
            if (((pin_state == GPIO_PIN_RESET) &&
                 (pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_UP_PORT, B6NEO_BUTTON_UP_PIN),
                  pin_state == GPIO_PIN_RESET)) &&
                (pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_DOWN_PORT, B6NEO_BUTTON_DOWN_PIN),
                 pin_state != GPIO_PIN_RESET))
            {
                return B6NEO_KEY_PC15_PA10_HOLD;
            }
            pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_CONFIRM_PORT, B6NEO_BUTTON_CONFIRM_PIN);
            if (((pin_state == GPIO_PIN_RESET) &&
                 (pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_UP_PORT, B6NEO_BUTTON_UP_PIN),
                  pin_state != GPIO_PIN_RESET)) &&
                (pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_DOWN_PORT, B6NEO_BUTTON_DOWN_PIN),
                 pin_state == GPIO_PIN_RESET))
            {
                return B6NEO_KEY_PC15_PC14_HOLD;
            }
            pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_DOWN_PORT, B6NEO_BUTTON_DOWN_PIN);
            if (pin_state == GPIO_PIN_RESET)
            {
                return B6NEO_KEY_PC14_HOLD;
            }
            pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_UP_PORT, B6NEO_BUTTON_UP_PIN);
            if (pin_state == GPIO_PIN_RESET)
            {
                return B6NEO_KEY_PA10_HOLD;
            }
            pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_CONFIRM_PORT, B6NEO_BUTTON_CONFIRM_PIN);
            if (pin_state == GPIO_PIN_RESET)
            {
                return B6NEO_KEY_PC15_HOLD;
            }
        }
    }
    pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_DOWN_PORT, B6NEO_BUTTON_DOWN_PIN);
    if (((pin_state == GPIO_PIN_SET) &&
         (pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_UP_PORT, B6NEO_BUTTON_UP_PIN), pin_state == GPIO_PIN_SET)) &&
        (pin_state = HAL_GPIO_ReadPin(B6NEO_BUTTON_CONFIRM_PORT, B6NEO_BUTTON_CONFIRM_PIN), pin_state == GPIO_PIN_SET))
    {
        now_ms = HAL_GetTick();
        if ((((uint32_t)keypad_timing.debounce_ms <= (uint32_t)(now_ms - keypad_timing.press_started_ms)) &&
             (now_ms = HAL_GetTick(),
              (uint32_t)(now_ms - keypad_timing.press_started_ms) <= (uint32_t)keypad_timing.hold_threshold_ms)) &&
            (keypad_timing.tracking_press != 0))
        {
            keypad_timing.tracking_press = 0;
            return keypad_candidate_action;
        }
        keypad_hold_armed            = 1;
        keypad_timing.tracking_press = 0;
        keypad_hold_rearm_request    = 0;
    }
    return B6NEO_KEY_NONE;
}

/* A request is consumed when service_buzzer next processes the pattern. */
void request_repeating_buzzer_alert(void)
{
    repeating_alert.request = 1;
}

void request_three_tone_sequence(void)
{
    three_tone_sequence.request = 1;
}

void request_completion_buzzer_sequence(void)
{
    completion_sequence.request = 1;
}

void silence_completion_buzzer_sequence(void)
{
    if (completion_sequence.step < 0x0B)
    {
        completion_sequence.step = 0x0B;
    }
}

/* 0x08022110 - Advance the three-tone pattern when the previous tone has ended. */
static uint32_t step_three_tone_sequence(uint32_t request)

{
    uint8_t  step;
    uint32_t sequence_done;

    if (three_tone_sequence.request == request)
    {
        if (STOCK_SECONDARY_SETTINGS.fields.buzzer_volume == 0)
        {
            sequence_done = 1;
        }
        else if (charger_input_state.tone_ticks_remaining == 0)
        {
            step = three_tone_sequence.step;
            if (step == 0)
            {
                set_buzzer_tone(2700, 700, 1);
                ++three_tone_sequence.step;
            }
            else if (step == 1)
            {
                set_buzzer_tone(2800, 600, 1);
                ++three_tone_sequence.step;
            }
            else if (step == 2)
            {
                set_buzzer_tone(2900, 500, 1);
                ++three_tone_sequence.step;
            }
            else
            {
                if (step != 3)
                {
                    return 1;
                }
                three_tone_sequence.step = UINT8_MAX;
            }
            sequence_done = 0;
        }
        else
        {
            sequence_done = 0;
        }
    }
    else
    {
        three_tone_sequence.request = (uint8_t)request;
        sequence_done               = 0;
        three_tone_sequence.step    = 0;
    }
    return sequence_done;
}

/* 0x08022090 - Advance the alternating tone and silence pattern. */
static void step_repeating_buzzer_alert(uint32_t request)

{
    uint8_t previous_step;
    if (repeating_alert.request == request)
    {
        if ((STOCK_SECONDARY_SETTINGS.fields.buzzer_volume != 0) && (charger_input_state.tone_ticks_remaining == 0))
        {
            previous_step = repeating_alert.step;
            ++repeating_alert.step;
            if (previous_step < 0x10)
            {
                if ((uint32_t)repeating_alert.step + ((int)(uint32_t)repeating_alert.step >> 1) * -2 == 1)
                {
                    set_buzzer_tone(2700, 200, 1);
                }
                else
                {
                    set_buzzer_tone(2700, 100, 0);
                }
            }
            else
            {
                repeating_alert.step = 0x10;
            }
        }
    }
    else
    {
        repeating_alert.request = (uint8_t)request;
        repeating_alert.step    = 0;
    }
    return;
}

/* 0x08021F08 - Advance the multi-tone completion pattern. Preference settings control repeat behavior. */
static void step_completion_buzzer_sequence(uint32_t request)

{
    if (completion_sequence.request == request)
    {
        if ((STOCK_SECONDARY_SETTINGS.fields.buzzer_volume != 0) && (charger_input_state.tone_ticks_remaining == 0))
        {
            switch (completion_sequence.step)
            {
            case 0:
                completion_repeat_ticks = 0;
                set_buzzer_tone(2950, 250, 1);
                ++completion_sequence.step;
                break;
            case 1:
                set_buzzer_tone(2850, 250, 1);
                ++completion_sequence.step;
                break;
            case 2:
                set_buzzer_tone(2750, 250, 1);
                ++completion_sequence.step;
                break;
            case 3:
                set_buzzer_tone(2950, 250, 1);
                ++completion_sequence.step;
                break;
            case 4:
                set_buzzer_tone(2850, 600, 1);
                ++completion_sequence.step;
                break;
            case 5:
                set_buzzer_tone(2950, 250, 1);
                ++completion_sequence.step;
                break;
            case 6:
                set_buzzer_tone(2850, 250, 1);
                ++completion_sequence.step;
                break;
            case 7:
                set_buzzer_tone(2750, 250, 1);
                ++completion_sequence.step;
                break;
            case 8:
                set_buzzer_tone(2950, 250, 1);
                ++completion_sequence.step;
                break;
            case 9:
                set_buzzer_tone(2850, 600, 1);
                ++completion_sequence.step;
                break;
            case 10:
                if (STOCK_SECONDARY_SETTINGS.fields.repeat_completion_buzzer == 1)
                {
                    completion_repeat_ticks = completion_repeat_ticks + 1;
                    if (completion_repeat_ticks >= 9000)
                    {
                        completion_sequence.step = 0;
                    }
                }
                else
                {
                    completion_sequence.step = UINT8_MAX;
                }
            }
        }
    }
    else
    {
        completion_sequence.request = (uint8_t)request;
        completion_sequence.step    = 0;
    }
    return;
}

/* 0x0800E778 - Interpolate the temperature lookup table. */
static int temperature_from_adc_lookup(int adc_sample)

{
    const size_t threshold_count = sizeof(ntc_adc_thresholds) / sizeof(ntc_adc_thresholds[0]);
    uint32_t     previous_threshold;
    int          temperature_tenths;
    uint32_t     threshold_index;

    threshold_index = 0;
    while (threshold_index < threshold_count && adc_sample <= (int)((uint32_t)ntc_adc_thresholds[threshold_index] * 4))
    {
        threshold_index = (threshold_index + 1) & 0xff;
    }
    if (threshold_index == 0)
    {
        /* The stock NTC table starts at 0 C, the B6neo's rated minimum operating
         * ambient temperature.
         * Plausible colder readings display 0 C because
         * we have no subzero calibration. Counts above 4090
         * trip the charger
         * separately before the temperature lookup can treat them as cold. */
        temperature_tenths = 0;
    }
    else
    {
        if (threshold_index == threshold_count)
        {
            threshold_index = threshold_count - 1;
        }
        previous_threshold = ntc_adc_thresholds[threshold_index - 1] & 0x3fff;
        temperature_tenths = ((threshold_index - 1) & 0xff) * 10 +
                             ((int)((adc_sample + previous_threshold * -4) * 10) /
                                  (int)((ntc_adc_thresholds[threshold_index] & 0x3fff) * 4 + previous_threshold * -4) &
                              0xffU);
    }
    return temperature_tenths;
}
#endif /* B6NEO_STANDALONE_GAME */
