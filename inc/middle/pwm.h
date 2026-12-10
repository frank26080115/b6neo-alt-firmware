#ifndef B6NEO_MIDDLE_PWM_H
#define B6NEO_MIDDLE_PWM_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32f1xx_hal_dma.h"
#include "stm32f1xx_hal_tim.h"

/*
 * Board PWM setup, duty, and output-disable interfaces.
 */

extern TIM_HandleTypeDef output_pwm_timer;
typedef struct
{
    uint16_t last_ccr2;
    uint16_t last_ccr1;
    uint16_t period_ticks;
    uint16_t compare_limit_ticks;
} output_pwm_state_t;

extern output_pwm_state_t output_pwm_state;

enum
{
    OUTPUT_PWM_ARR_200_KHZ = 359,
    OUTPUT_PWM_ARR_50_KHZ  = 1439,
    OUTPUT_PWM_ARR_10_KHZ  = 7199,
};

typedef enum
{
    OUTPUT_PWM_PROFILE_50_KHZ  = 0,
    OUTPUT_PWM_PROFILE_10_KHZ  = 1,
    OUTPUT_PWM_PROFILE_200_KHZ = 2,
} output_pwm_profile_t;

typedef enum
{
    OUTPUT_PWM_BUCK           = 0,
    OUTPUT_PWM_BOOST          = 1,
    OUTPUT_PWM_DIRECT_COMPARE = 2,
} output_pwm_mode_t;

void set_output_pwm_period_profile(output_pwm_profile_t profile);
void write_output_pwm_compares(output_pwm_mode_t mode, uint32_t buck_command, uint32_t boost_or_direct_command);
#if B6NEO_DEBUG
bool start_hardware_test_pwm(uint16_t ccr1, uint16_t ccr2, uint16_t arr);
#endif
uint16_t set_smoke_stopper_static_pwm(void);
uint8_t  seed_output_pwm_from_voltage_ratio(uint32_t             requested_output_mv,
                                            uint16_t*            initial_compare,
                                            output_pwm_profile_t profile);
void     start_output_pwm_channels(void);
void     stop_output_pwm_channels(void);
bool     enable_output_power_stage(void);
void     disable_pb5_and_clear_output_pwm(void);
void     clear_output_pwm_compares(void);

#endif /* B6NEO_MIDDLE_PWM_H */
