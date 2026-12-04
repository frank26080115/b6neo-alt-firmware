/*
 * Board PWM outputs on top of the STM32 HAL.
 *
 * Own timer and channel mapping, enable and disable sequencing, duty range checks, and output polarity.
 * Expose a deterministic shutdown path and confirm safe pin and timer states during bring-up. Charge
 * management owns control decisions and protection policy.
 */

#include "middle/pwm.h"

#include "stm32f1xx_hal.h"
#include "stm32f1xx_hal_tim.h"

#include "b6neo_hardware.h"
#include "charge_mgnt.h"

/* Stock v2.17 routines retained for porting review. */

/* The stock RW image initializes both ARR-related fields to 1439 and both
 * compare shadows to zero. Charge feedback and calibration read the same RAM. */
uint16_t *const stock_output_pwm_ccr2 = (uint16_t *)(uintptr_t)0x20000016;
uint16_t *const stock_output_pwm_ccr1 = (uint16_t *)(uintptr_t)0x20000018;
uint16_t *const stock_output_pwm_period_ticks = (uint16_t *)(uintptr_t)0x2000002C;
uint16_t *const stock_output_pwm_compare_limit = (uint16_t *)(uintptr_t)0x2000002E;

/* TIM1's stock handle is shared with the board initializer. */
TIM_HandleTypeDef *const stock_output_pwm_timer = (TIM_HandleTypeDef *)(uintptr_t)0x20002ED4;
static uint16_t startup_pwm_transition_voltage_mv = 0; /* Stock 0x2000012C. */

enum
{
  OUTPUT_PWM_TIMER_CLOCK_HZ = 72000000,
  OUTPUT_PWM_COMPARE_HEADROOM_TICKS = 30,
};

/* 0x0803F830 - Start TIM1 channels 1 and 2 and their complementary outputs. */
void start_output_pwm_channels(void)

{
  HAL_TIMEx_PWMN_Start(stock_output_pwm_timer,B6NEO_BOOST_PWM_CHANNEL);
  HAL_TIM_PWM_Start(stock_output_pwm_timer,B6NEO_BOOST_PWM_CHANNEL);
  HAL_TIM_PWM_Start(stock_output_pwm_timer,B6NEO_BUCK_PWM_CHANNEL);
  HAL_TIMEx_PWMN_Start(stock_output_pwm_timer,B6NEO_BUCK_PWM_CHANNEL);
  return;
}

/* 0x0803F81C - Drive PB5 low, zero TIM1 CCR1 and CCR2 and force a timer update. */
void disable_pb5_and_clear_output_pwm(void)

{
  HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_DISABLE_STATE);
  clear_output_pwm_compares();
  return;
}

/* 0x0803FE88 - Set TIM1 ARR and its software compare limits. Profiles 0, 1 and 2 select 50, 10 and 200 kHz. */
void set_output_pwm_period_profile(int profile)

{
  uint32_t auto_reload;

  if (profile == 0) {
    auto_reload = OUTPUT_PWM_TIMER_CLOCK_HZ / 50000 - 1;
  }
  else if (profile == 1) {
    auto_reload = 0x1c1f;
  }
  else if (profile == 2) {
    auto_reload = 0x167;
  }
  else {
    return;
  }
  __HAL_TIM_SET_AUTORELOAD(stock_output_pwm_timer, auto_reload);
  *stock_output_pwm_compare_limit = (uint16_t)(auto_reload - OUTPUT_PWM_COMPARE_HEADROOM_TICKS);
  *stock_output_pwm_period_ticks = (uint16_t)auto_reload;
}

/* 0x0803FE14 - Write TIM1 CCR1 and CCR2 and save software copies of the compares. */
void write_output_pwm_compares(uint mode,uint mode_0_command,uint mode_1_or_2_command)

{
  uint32_t ccr1 = mode_0_command;
  uint32_t ccr2 = mode;
  uint32_t compare_limit = *stock_output_pwm_compare_limit;

  if (mode == 0) {
    ccr2 = mode_0_command;
    if ((int)compare_limit < (int)mode_0_command) {
      ccr2 = compare_limit;
    }
    ccr1 = compare_limit;
  }
  else if (mode == 1) {
    if ((int)compare_limit < (int)mode_1_or_2_command) {
      mode_1_or_2_command = compare_limit;
    }
    ccr2 = compare_limit;
    ccr1 = (*stock_output_pwm_period_ticks - mode_1_or_2_command) & 0xffff;
  }
  else if (mode == 2) {
    ccr2 = 0;
    ccr1 = mode_1_or_2_command;
  }

  __HAL_TIM_SET_COMPARE(stock_output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL, ccr1);
  __HAL_TIM_SET_COMPARE(stock_output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL, ccr2);
  *stock_output_pwm_ccr2 = (uint16_t)ccr2;
  *stock_output_pwm_ccr1 = (uint16_t)ccr1;
}

/* 0x0803F7F8 - Zero TIM1 CCR1 and CCR2, then generate an update with TIM1_EGR.UG. */
void clear_output_pwm_compares(void)

{
  __HAL_TIM_SET_COMPARE(stock_output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL, 0);
  __HAL_TIM_SET_COMPARE(stock_output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL, 0);
  SET_BIT(stock_output_pwm_timer->Instance->EGR, TIM_EGR_UG);
  return;
}

/* 0x0801E644 - Stop TIM1 channels 1 and 2 and their complementary outputs. */
void stop_output_pwm_channels(void)

{
  HAL_TIM_PWM_Stop(stock_output_pwm_timer,B6NEO_BUCK_PWM_CHANNEL);
  HAL_TIMEx_PWMN_Stop(stock_output_pwm_timer,B6NEO_BUCK_PWM_CHANNEL);
  HAL_TIM_PWM_Stop(stock_output_pwm_timer,B6NEO_BOOST_PWM_CHANNEL);
  HAL_TIMEx_PWMN_Stop(stock_output_pwm_timer,B6NEO_BOOST_PWM_CHANNEL);
  return;
}

/* 0x080119E4 - Calculate initial PWM compares from requested output mV and measured input mV. */
undefined4 seed_output_pwm_from_voltage_ratio(uint requested_output_mv,ushort *initial_compare,undefined4 profile)

{
  ushort transition_voltage_mv;
  ushort mode_0_command;
  ushort mode_1_command;
  undefined4 uVar5;
  undefined4 uVar6;
  undefined4 uVar7;
  undefined4 uVar8;

  mode_0_command = 0;
  mode_1_command = 0;
  set_output_pwm_period_profile(profile);
  uVar5 = uint32_to_float32(stock_charger_input_status->input_voltage_mv);
  uVar6 = uint32_to_float32(*stock_output_pwm_period_ticks);
  uVar7 = uint32_to_float32(*stock_output_pwm_compare_limit);
  uVar6 = soft_float32_divide(uVar7,uVar6);
  soft_float32_multiply(uVar6,uVar5);
  transition_voltage_mv = float32_to_uint32();
  startup_pwm_transition_voltage_mv = transition_voltage_mv;
  if ((int)requested_output_mv < (int)(uint)startup_pwm_transition_voltage_mv) {
    uVar5 = 0;
    uVar6 = uint32_to_float32(requested_output_mv);
    uVar7 = uint32_to_float32(*stock_output_pwm_period_ticks);
    uVar8 = int32_to_float32((uint)*stock_output_pwm_period_ticks - (uint)*stock_output_pwm_compare_limit);
    uVar7 = soft_float32_divide(uVar8,uVar7);
    uVar7 = soft_float32_reverse_subtract(uVar7,0x3f800000);
    soft_float32_multiply(uVar7,uVar6);
    mode_0_command = float32_to_uint32();
    startup_pwm_transition_voltage_mv = mode_0_command;
    uVar6 = uint32_to_float32(*stock_output_pwm_period_ticks);
    uVar7 = uint32_to_float32(stock_charger_input_status->input_voltage_mv);
    uVar8 = uint32_to_float32(startup_pwm_transition_voltage_mv);
    uVar7 = soft_float32_divide(uVar8,uVar7);
    soft_float32_multiply(uVar7,uVar6);
    mode_0_command = float32_to_uint32();
    if (mode_0_command < 30) {
      mode_0_command = 30;
    }
    else if (*stock_output_pwm_compare_limit < mode_0_command) {
      mode_0_command = *stock_output_pwm_compare_limit;
    }
    *initial_compare = mode_0_command;
  }
  else {
    uVar5 = 1;
    if (((int)(startup_pwm_transition_voltage_mv - 50) <= (int)requested_output_mv) &&
       ((int)requested_output_mv <= (int)(startup_pwm_transition_voltage_mv + 50))) {
      requested_output_mv = (uint)(ushort)(startup_pwm_transition_voltage_mv + 100);
    }
    uVar6 = uint32_to_float32(*stock_output_pwm_period_ticks);
    uVar7 = uint32_to_float32(requested_output_mv);
    uVar8 = uint32_to_float32(startup_pwm_transition_voltage_mv);
    uVar7 = soft_float32_divide(uVar8,uVar7);
    uVar7 = soft_float32_reverse_subtract(uVar7,0x3f800000);
    soft_float32_multiply(uVar7,uVar6);
    mode_1_command = float32_to_uint32();
    if (mode_1_command < 30) {
      mode_0_command = 30;
    }
    else if (*stock_output_pwm_compare_limit < mode_1_command) {
      mode_0_command = *stock_output_pwm_compare_limit;
    }
    *initial_compare = mode_1_command;
  }
  write_output_pwm_compares(uVar5,mode_0_command,mode_1_command);
  return uVar5;
}
