/* Execute the production PWM and flash guards with the shipped HAL state machines.
 * The timer registers are RAM-backed and no flash write or real PWM is performed. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

enum {
    RESET = 0, TIM_CCER_CC1E = 1, TIM_CCER_CC1NE = 4, TIM_CCER_CC2E = 16, TIM_CCER_CC2NE = 64,
    TIM_CCx_ENABLE = TIM_CCER_CC1E, TIM_CCx_DISABLE = 0, TIM_CCxN_ENABLE = TIM_CCER_CC1NE, TIM_CCxN_DISABLE = 0,
    TIM_BDTR_MOE = 0x8000, TIM_CR1_CEN = 1, TIM_EGR_UG = 1, TIM_SMCR_SMS = 7,
    B6NEO_BOOST_PWM_CHANNEL = 0, B6NEO_BUCK_PWM_CHANNEL = 4,
    HAL_TIM_CHANNEL_STATE_READY = 1, HAL_TIM_CHANNEL_STATE_BUSY = 2,
    ENABLED_CHANNELS = TIM_CCER_CC1E | TIM_CCER_CC1NE | TIM_CCER_CC2E | TIM_CCER_CC2NE,
};
typedef enum { HAL_OK, HAL_ERROR } HAL_StatusTypeDef;
typedef struct { uint32_t CR1, SMCR, EGR, CCER, BDTR; } TIM_TypeDef;
typedef struct { TIM_TypeDef *Instance; unsigned ChannelState[2], ChannelNState[2]; } TIM_HandleTypeDef;
static TIM_TypeDef tim1;
static TIM_HandleTypeDef output_pwm_timer = {.Instance = &tim1};
static bool flash_write_in_progress, charger_fault, outputs_idle, pb5;
static uint32_t irq_mask;

#define assert_param(value) ((void)0)
#define SET_BIT(reg, mask) ((reg) |= (mask))
#define IS_TIM_BREAK_INSTANCE(instance) ((instance) == &tim1)
#define IS_TIM_SLAVE_INSTANCE(instance) ((instance) == &tim1)
#define IS_TIM_SLAVEMODE_TRIGGER_ENABLED(mode) ((mode) == 6)
#define TIM_CHANNEL_STATE_GET(handle, channel) ((handle)->ChannelState[(channel) / 4])
#define TIM_CHANNEL_N_STATE_GET(handle, channel) ((handle)->ChannelNState[(channel) / 4])
#define TIM_CHANNEL_STATE_SET(handle, channel, state) ((handle)->ChannelState[(channel) / 4] = (state))
#define TIM_CHANNEL_N_STATE_SET(handle, channel, state) ((handle)->ChannelNState[(channel) / 4] = (state))
#define __HAL_TIM_MOE_ENABLE(handle) ((handle)->Instance->BDTR |= TIM_BDTR_MOE)
#define __HAL_TIM_MOE_DISABLE_UNCONDITIONALLY(handle) ((handle)->Instance->BDTR &= ~(uint32_t)TIM_BDTR_MOE)
#define __HAL_TIM_MOE_DISABLE(handle) \
    do { if (!((handle)->Instance->CCER & ENABLED_CHANNELS)) __HAL_TIM_MOE_DISABLE_UNCONDITIONALLY(handle); } while (0)
#define __HAL_TIM_ENABLE(handle) ((handle)->Instance->CR1 |= TIM_CR1_CEN)
#define __HAL_TIM_DISABLE(handle) \
    do { if (!((handle)->Instance->CCER & ENABLED_CHANNELS)) (handle)->Instance->CR1 &= ~(uint32_t)TIM_CR1_CEN; } while (0)

static uint32_t __get_PRIMASK(void) { return irq_mask; }
static void __disable_irq(void) { irq_mask = 1; }
static void __set_PRIMASK(uint32_t saved) { irq_mask = saved; }
static bool adc_acquisition_fault_latched(void) { return false; }
static bool charger_fault_is_active(void) { return charger_fault; }
static bool internal_flash_write_in_progress(void) { return flash_write_in_progress; }
static bool board_outputs_are_simulated(void) { return false; }
static bool simulate_power_pwm_enable(bool enable) { (void)enable; return false; }
static bool charger_outputs_are_idle(void) { return outputs_idle && !pb5; }
static void set_balance_discharge_mask(uint8_t mask) { assert(mask == 0); }
static void stop_output_pwm_channels(void);

#include "production.h"

static bool timer_can_drive(void)
{
    return (tim1.BDTR & TIM_BDTR_MOE) && (tim1.CR1 & TIM_CR1_CEN) && (tim1.CCER & ENABLED_CHANNELS) == ENABLED_CHANNELS;
}

int main(void)
{
    bool was_enabled = false;
    outputs_idle = true;
    for (unsigned i = 0; i < 2; ++i) {
        output_pwm_timer.ChannelState[i] = HAL_TIM_CHANNEL_STATE_READY;
        output_pwm_timer.ChannelNState[i] = HAL_TIM_CHANNEL_STATE_READY;
    }
    start_output_pwm_channels();
    assert(timer_can_drive());
    pb5 = true;
    assert(!begin_flash_write(&was_enabled));
    assert(timer_can_drive());
    pb5 = false;
    assert(begin_flash_write(&was_enabled) && was_enabled && !timer_can_drive());
    start_output_pwm_channels();
    assert(!timer_can_drive()); /* Flash is still in progress. */
    end_flash_write(was_enabled);
    assert(timer_can_drive() && !pb5);
    puts("PASS idle flash guard restores TIM1 MOE and refuses PWM start during flash");

    /* Reproduce the stuck state after a write that could not restore MOE.
     * Both main and complementary HAL channels still report BUSY. */
    assert(begin_flash_write(&was_enabled));
    charger_fault = true;
    end_flash_write(was_enabled);
    assert(!timer_can_drive() && (tim1.CCER & ENABLED_CHANNELS) == ENABLED_CHANNELS);
    assert(HAL_TIM_PWM_Start(&output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL) == HAL_ERROR);
    assert(HAL_TIMEx_PWMN_Start(&output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL) == HAL_ERROR);
    start_output_pwm_channels();
    assert(!timer_can_drive());
    charger_fault = false;
    start_output_pwm_channels();
    assert(timer_can_drive() && (tim1.EGR & TIM_EGR_UG) && !pb5);
    puts("PASS real PWM and HAL restart paths recover MOE, CEN, and all four channel enables");
    return 0;
}
