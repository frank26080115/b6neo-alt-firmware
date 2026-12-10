#ifndef B6NEO_MISC_IO_H
#define B6NEO_MISC_IO_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    OUTPUT_ENABLE_OFF,
    OUTPUT_ENABLE_ON,
    OUTPUT_ENABLE_TOGGLE,
    OUTPUT_ENABLE_FREQUENCY,
    OUTPUT_ENABLE_FREQUENCY_TICK, /* Called by TIM3. */
} output_enable_command_t;

void set_charger_output_enable(output_enable_command_t command);

#if B6NEO_DEBUG
#define HARDWARE_OUTPUT_TEST_MAX_MS         2000u
#define HARDWARE_OUTPUT_TEST_MAX_CURRENT_MA 500.0f
bool start_hardware_output_test(
    uint16_t ccr1, uint16_t ccr2, output_enable_command_t command, uint16_t duration_ms, uint16_t arr);
bool stop_hardware_output_test(void);
bool hardware_output_test_is_active(void);
void service_hardware_output_test_tick(void);
void service_hardware_output_test_deadline(void);
bool start_hardware_bleed_test(uint8_t mask, uint32_t duration_s);
bool stop_hardware_bleed_test(void);
bool hardware_bleed_test_is_active(void);
void service_hardware_bleed_test(void);
#endif

/* Stock keypad action codes published by the scanner and consumed by the handlers. */
typedef enum
{
    B6NEO_KEY_NONE           = 0,
    B6NEO_KEY_PC14_TAP       = 2,
    B6NEO_KEY_PA10_TAP       = 3,
    B6NEO_KEY_PC15_TAP       = 4,
    B6NEO_KEY_PC14_HOLD      = 5,
    B6NEO_KEY_PA10_HOLD      = 6,
    B6NEO_KEY_PC15_HOLD      = 7,
    B6NEO_KEY_ALL_THREE_HOLD = 8,
    B6NEO_KEY_PC15_PA10_HOLD = 9,
    B6NEO_KEY_PC15_PC14_HOLD = 10,
} b6neo_keypad_action_t;

extern b6neo_keypad_action_t keypad_action;
extern uint8_t               keypad_hold_rearm_request;

/* Shared service entry points from the stock firmware. */
void                  service_buzzer(void);
void                  update_temperature_and_fan_control(void);
b6neo_keypad_action_t poll_keypad_action_and_beep(void);
/* Queue one synthetic keypad action for the foreground UI poller. */
bool queue_keypad_action(b6neo_keypad_action_t action);
void clear_queued_keypad_actions(void);
void initialize_keypad_timing(void);
void set_buzzer_tone(int frequency_hz, int duration_ticks, int enabled);
void request_repeating_buzzer_alert(void);
void request_three_tone_sequence(void);
void request_completion_buzzer_sequence(void);
void silence_completion_buzzer_sequence(void);

#endif /* B6NEO_MISC_IO_H */
