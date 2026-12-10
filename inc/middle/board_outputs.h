#ifndef B6NEO_MIDDLE_BOARD_OUTPUTS_H
#define B6NEO_MIDDLE_BOARD_OUTPUTS_H

#include <stdbool.h>

#include "stm32f1xx_hal.h"

#if B6NEO_DEBUG
void enable_simulated_outputs(void);
bool board_outputs_are_simulated(void);
bool board_simulated_pwm_is_enabled(void);
bool simulate_power_pwm_enable(bool enabled);

void     board_write_output_pin(GPIO_TypeDef* port, uint16_t pins, GPIO_PinState state);
uint16_t board_read_output_latch(const GPIO_TypeDef* port);
uint16_t board_read_output_levels(const GPIO_TypeDef* port, uint16_t levels);

void     board_write_pwm_compare(TIM_HandleTypeDef* timer, uint32_t channel, uint16_t compare);
uint16_t board_read_pwm_compare(const TIM_HandleTypeDef* timer, uint32_t channel);
void     board_write_pwm_period(TIM_HandleTypeDef* timer, uint16_t period);
uint16_t board_read_pwm_period(const TIM_HandleTypeDef* timer);
void     board_set_aux_pwm_enabled(TIM_HandleTypeDef* timer, uint32_t channel, bool enabled);
#else
#define board_outputs_are_simulated()                    false
#define simulate_power_pwm_enable(enabled)               false
#define board_write_output_pin(port, pins, state)        HAL_GPIO_WritePin(port, pins, state)
#define board_read_output_latch(port)                    ((port)->ODR)
#define board_read_output_levels(port, levels)           (levels)
#define board_write_pwm_compare(timer, channel, compare) __HAL_TIM_SET_COMPARE(timer, channel, compare)
#define board_read_pwm_compare(timer, channel)           __HAL_TIM_GET_COMPARE(timer, channel)
#define board_write_pwm_period(timer, period)            __HAL_TIM_SET_AUTORELOAD(timer, period)
#define board_read_pwm_period(timer)                     __HAL_TIM_GET_AUTORELOAD(timer)

static inline void board_set_aux_pwm_enabled(TIM_HandleTypeDef* timer, uint32_t channel, bool enabled)
{
    if (enabled)
    {
        HAL_TIM_PWM_Start(timer, channel);
    }
    else
    {
        HAL_TIM_PWM_Stop(timer, channel);
    }
}
#endif

static inline bool board_output_pin_is_high(const GPIO_TypeDef* port, uint16_t pin)
{
    return (board_read_output_latch(port) & pin) != 0u;
}

#endif /* B6NEO_MIDDLE_BOARD_OUTPUTS_H */
