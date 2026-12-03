#ifndef B6NEO_MISC_IO_H
#define B6NEO_MISC_IO_H

/* Shared service entry points from the stock firmware. */
void service_buzzer(void);
void update_temperature_and_fan_control(void);
char poll_keypad_action_and_beep(void);
void initialize_keypad_timing(void);
void set_buzzer_tone(int frequency_hz, int duration_ticks, int enabled);

#endif /* B6NEO_MISC_IO_H */
