/* Board PWM outputs on top of the STM32 HAL. Own timer and channel mapping, enable and disable sequencing, duty range
 * checks, and output polarity. Expose a deterministic shutdown path and confirm safe pin and timer states during
 * bring-up. Charge management owns control decisions and protection policy. */

#include "middle/pwm.h"

#include "stm32f1xx_hal.h"
#include "stm32f1xx_hal_tim.h"

#include "b6neo_hardware.h"
#include "calibration.h"
#include "charge_mgnt.h"
#include "hw_self_test.h"
#include "middle/adc.h"
#include "middle/board_outputs.h"
#include "middle/flash_nvm.h"
#include "misc_io.h"

enum
{
    OUTPUT_PWM_COMPARE_HEADROOM_TICKS = 30,
};

/* Stock v2.17 routines retained for porting review. */

/* The stock RW image initializes both ARR-related fields to 1439 and both compare shadows to zero. Charge feedback and
 * calibration read the same RAM. */
output_pwm_state_t output_pwm_state = {
    .period_ticks        = 1439,
    .compare_limit_ticks = 1439,
};

/* TIM1's stock handle is shared with the board initializer. */
TIM_HandleTypeDef output_pwm_timer; /* Stock 0x20002ED4. */

static void write_raw_output_pwm_compares(uint16_t ccr1, uint16_t ccr2);

/* 0x0803F830 - Start TIM1 channels 1 and 2 and their complementary outputs. */
void start_output_pwm_channels(void)
{
    /* Serialize hardware enables with fault shutdown and flash writes. */
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    if (!adc_acquisition_fault_latched() && !charger_fault_is_active() && !internal_flash_write_in_progress() &&
        !simulate_power_pwm_enable(true))
    {
        /* Flash writes can leave MOE clear while the HAL channels are still marked busy. In that state the HAL
         * start calls reject the request, even though CCR writes still succeed. Re-arm from stopped channels. */
        const uint32_t enabled_channels = TIM_CCER_CC1E | TIM_CCER_CC1NE | TIM_CCER_CC2E | TIM_CCER_CC2NE;
        if ((output_pwm_timer.Instance->BDTR & TIM_BDTR_MOE) == 0 &&
            (output_pwm_timer.Instance->CCER & enabled_channels) != 0)
        {
            stop_output_pwm_channels();
            SET_BIT(output_pwm_timer.Instance->EGR, TIM_EGR_UG);
        }
        HAL_TIMEx_PWMN_Start(&output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL);
        HAL_TIM_PWM_Start(&output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL);
        HAL_TIM_PWM_Start(&output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL);
        HAL_TIMEx_PWMN_Start(&output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL);
    }
    __set_PRIMASK(interrupt_mask);
}

bool enable_output_power_stage(void)
{
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    const bool can_enable = charger_startup_checks_allow_output() && adc_scan_is_ready() &&
                            !charger_fault_is_active() && !internal_flash_write_in_progress() &&
                            (calibration_data_is_usable() || calibration_workflow.mode == CALIBRATION_MODE_FACTORY ||
                             !charger_boot_self_tests_passed());
    if (can_enable)
    {
        set_charger_output_enable(OUTPUT_ENABLE_ON);
    }
    __set_PRIMASK(interrupt_mask);
    return can_enable;
}

/* 0x0803F81C - Drive PB5 low, zero TIM1 CCR1 and CCR2 and force a timer update. */
void disable_pb5_and_clear_output_pwm(void)

{
    set_charger_output_enable(OUTPUT_ENABLE_OFF);
    clear_output_pwm_compares();
    return;
}

/* 0x080119E4 - Seed PWM from the requested output and live input voltage. */
uint8_t seed_output_pwm_from_voltage_ratio(uint32_t             requested_output_mv,
                                           uint16_t*            initial_compare,
                                           output_pwm_profile_t profile)
{
    enum
    {
        BUCK_BOOST_MARGIN_MV   = 50,
        BOOST_START_OFFSET_MV  = 100,
        MIN_BUCK_COMPARE_TICKS = 30
    };
    set_output_pwm_period_profile(profile);
    const uint16_t period_ticks          = output_pwm_state.period_ticks;
    const uint16_t compare_limit_ticks   = output_pwm_state.compare_limit_ticks;
    const uint16_t input_voltage_mv      = charger_input_state.input_voltage_mv;
    const uint16_t transition_voltage_mv = (uint16_t)((float)compare_limit_ticks / period_ticks * input_voltage_mv);

    if ((int32_t)requested_output_mv < transition_voltage_mv)
    {
        const float usable_fraction = 1.0f - (float)(period_ticks - compare_limit_ticks) / period_ticks;
        /* Stock truncates the scaled millivolts before converting to timer ticks. */
        const uint16_t scaled_request_mv = (uint16_t)(uint32_t)(usable_fraction * requested_output_mv);
        const uint16_t live_input_mv     = charger_input_state.input_voltage_mv;
        uint16_t       buck_compare_ticks =
            live_input_mv == 0 ? 0 : (uint16_t)((float)scaled_request_mv / live_input_mv * period_ticks);
        if (buck_compare_ticks < MIN_BUCK_COMPARE_TICKS)
        {
            buck_compare_ticks = MIN_BUCK_COMPARE_TICKS;
        }
        else if (buck_compare_ticks > compare_limit_ticks)
        {
            buck_compare_ticks = compare_limit_ticks;
        }
        *initial_compare = buck_compare_ticks;
        write_output_pwm_compares(OUTPUT_PWM_BUCK, buck_compare_ticks, 0);
        return OUTPUT_PWM_BUCK;
    }

    if ((int32_t)requested_output_mv <= transition_voltage_mv + BUCK_BOOST_MARGIN_MV)
    {
        requested_output_mv = (uint16_t)(transition_voltage_mv + BOOST_START_OFFSET_MV);
    }
    const float    input_to_output_ratio = (float)transition_voltage_mv / (float)requested_output_mv;
    const uint16_t boost_compare_ticks   = (uint16_t)((1.0f - input_to_output_ratio) * period_ticks);
    *initial_compare                     = boost_compare_ticks;
    /* Stock sends the unclamped boost seed to the caller. The PWM writer applies its limit. */
    write_output_pwm_compares(OUTPUT_PWM_BOOST, 0, boost_compare_ticks);
    return OUTPUT_PWM_BOOST;
}

// -----------------------------------------------------------------------------
// Timer Configuration and Compare Writes
// -----------------------------------------------------------------------------

/* 0x0803FE88 - Set TIM1 ARR and its software compare limits. Profiles 0, 1 and 2 select 50, 10 and 200 kHz. */
void set_output_pwm_period_profile(output_pwm_profile_t profile)

{
    uint32_t auto_reload;

    if (profile == OUTPUT_PWM_PROFILE_50_KHZ)
    {
        auto_reload = OUTPUT_PWM_ARR_50_KHZ;
    }
    else if (profile == OUTPUT_PWM_PROFILE_10_KHZ)
    {
        auto_reload = OUTPUT_PWM_ARR_10_KHZ;
    }
    else if (profile == OUTPUT_PWM_PROFILE_200_KHZ)
    {
        auto_reload = OUTPUT_PWM_ARR_200_KHZ;
    }
    else
    {
        return;
    }
    board_write_pwm_period(&output_pwm_timer, auto_reload);
    output_pwm_state.compare_limit_ticks = (uint16_t)(auto_reload - OUTPUT_PWM_COMPARE_HEADROOM_TICKS);
    output_pwm_state.period_ticks        = (uint16_t)auto_reload;
}

/* 0x0803FE14 - Write TIM1 CCR1 and CCR2 and save software copies of the compares. */
void write_output_pwm_compares(output_pwm_mode_t mode, uint32_t buck_command, uint32_t boost_or_direct_command)

{
    uint32_t ccr1          = buck_command;
    uint32_t ccr2          = mode;
    uint32_t compare_limit = output_pwm_state.compare_limit_ticks;

    if (mode == OUTPUT_PWM_BUCK)
    {
        ccr2 = buck_command;
        if ((int)compare_limit < (int)buck_command)
        {
            ccr2 = compare_limit;
        }
        ccr1 = compare_limit;
    }
    else if (mode == OUTPUT_PWM_BOOST)
    {
        if ((int)compare_limit < (int)boost_or_direct_command)
        {
            boost_or_direct_command = compare_limit;
        }
        ccr2 = compare_limit;
        ccr1 = (output_pwm_state.period_ticks - boost_or_direct_command) & 0xffff;
    }
    else if (mode == OUTPUT_PWM_DIRECT_COMPARE)
    {
        ccr2 = 0;
        ccr1 = boost_or_direct_command;
    }

    write_raw_output_pwm_compares((uint16_t)ccr1, (uint16_t)ccr2);
}

#if B6NEO_DEBUG
bool start_hardware_test_pwm(uint16_t ccr1, uint16_t ccr2, uint16_t arr)
{
    /* Validate before touching TIM1. Its outputs stay disabled during profile and compare changes. */
    output_pwm_profile_t profile = OUTPUT_PWM_PROFILE_200_KHZ;
    switch (arr)
    {
    case 0:
    case OUTPUT_PWM_ARR_200_KHZ:
        break;
    case OUTPUT_PWM_ARR_50_KHZ:
        profile = OUTPUT_PWM_PROFILE_50_KHZ;
        break;
    case OUTPUT_PWM_ARR_10_KHZ:
        profile = OUTPUT_PWM_PROFILE_10_KHZ;
        break;
    default:
        return false;
    }

    stop_output_pwm_channels();
    if (arr != 0)
    {
        set_output_pwm_period_profile(profile);
    }
    write_raw_output_pwm_compares(ccr1, ccr2);
    /* Latch the period and compares before enabling the timer outputs. */
    if (!board_outputs_are_simulated())
    {
        SET_BIT(output_pwm_timer.Instance->EGR, TIM_EGR_UG);
    }
    start_output_pwm_channels();
    return true;
}
#endif

static void write_raw_output_pwm_compares(uint16_t ccr1, uint16_t ccr2)
{
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    /* Transfer both preloads at the same timer update, including changes from buck to discharge. */
    const bool defer_update = !board_outputs_are_simulated() && (output_pwm_timer.Instance->CR1 & TIM_CR1_UDIS) == 0;
    if (defer_update)
    {
        SET_BIT(output_pwm_timer.Instance->CR1, TIM_CR1_UDIS);
    }
    board_write_pwm_compare(&output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL, ccr1);
    board_write_pwm_compare(&output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL, ccr2);
    if (defer_update)
    {
        CLEAR_BIT(output_pwm_timer.Instance->CR1, TIM_CR1_UDIS);
    }
    output_pwm_state.last_ccr2 = ccr2;
    output_pwm_state.last_ccr1 = ccr1;
    __set_PRIMASK(irq_mask);
}

uint16_t set_smoke_stopper_static_pwm(void)
{
    /* With PWM mode 2, CCR above ARR holds the main pins low and the complements high. */
    const uint16_t compare_ticks = output_pwm_state.period_ticks + 1u;
    write_raw_output_pwm_compares(compare_ticks, compare_ticks);
    return compare_ticks;
}

/* 0x0803F7F8 - Zero TIM1 CCR1 and CCR2, then generate an update with TIM1_EGR.UG. */
void clear_output_pwm_compares(void)

{
    write_raw_output_pwm_compares(0, 0);
    if (!board_outputs_are_simulated())
    {
        SET_BIT(output_pwm_timer.Instance->EGR, TIM_EGR_UG);
    }
    return;
}

/* 0x0801E644 - Stop TIM1 channels 1 and 2 and their complementary outputs. */
void stop_output_pwm_channels(void)

{
    if (simulate_power_pwm_enable(false))
    {
        return;
    }
    __HAL_TIM_MOE_DISABLE_UNCONDITIONALLY(&output_pwm_timer);
    HAL_TIM_PWM_Stop(&output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL);
    HAL_TIMEx_PWMN_Stop(&output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL);
    HAL_TIM_PWM_Stop(&output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL);
    HAL_TIMEx_PWMN_Stop(&output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL);
    return;
}
