#ifndef B6NEO_MIDDLE_PWM_H
#define B6NEO_MIDDLE_PWM_H

#include <stdint.h>

#include "stm32f1xx_hal_tim.h"

/*
 * Board PWM setup, duty, and output-disable interfaces.
 */

extern TIM_HandleTypeDef *const stock_output_pwm_timer;
extern uint16_t *const stock_output_pwm_period_ticks;
extern uint16_t *const stock_output_pwm_compare_limit;
extern uint16_t *const stock_output_pwm_ccr1;
extern uint16_t *const stock_output_pwm_ccr2;

void start_output_pwm_channels(void);
void stop_output_pwm_channels(void);
void disable_pb5_and_clear_output_pwm(void);
void clear_output_pwm_compares(void);

#endif /* B6NEO_MIDDLE_PWM_H */
