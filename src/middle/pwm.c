/*
 * Board PWM outputs on top of the STM32 HAL.
 *
 * Own timer and channel mapping, enable and disable sequencing, duty range checks, and output polarity.
 * Expose a deterministic shutdown path and confirm safe pin and timer states during bring-up. Charge
 * management owns control decisions and protection policy.
 */

#include "middle/pwm.h"

/* Stock v2.17 routines retained for porting review. */
#if 0

/* 0x0803F830 - Start TIM1 channels 1 and 2 and their complementary outputs. */
void start_output_pwm_channels(void)

{
  HAL_TIMEx_PWMN_Start(DAT_0803f854,0);
  HAL_TIM_PWM_Start(DAT_0803f854,0);
  HAL_TIM_PWM_Start(DAT_0803f854,4);
  HAL_TIMEx_PWMN_Start(DAT_0803f854,4);
  return;
}

/* 0x0803F81C - Drive PB5 low, zero TIM1 CCR1 and CCR2 and force a timer update. */
void disable_pb5_and_clear_output_pwm(void)

{
  *gpiob_brr_addr_0803f82c = 0x20;
  clear_output_pwm_compares();
  return;
}

/* 0x0803FE88 - Set TIM1 ARR and its software compare limits. Profiles 0, 1 and 2 select 50, 10 and 200 kHz. */
void set_output_pwm_period_profile(int profile)

{
  if (profile == 0) {
    *(uint *)(*DAT_0803ff28 + 0x2c) = DAT_0803ff24 / 50000 - 1;
    DAT_0803ff28[3] = DAT_0803ff24 / 50000 - 1;
    *DAT_0803ff2c = (short)(DAT_0803ff24 / 50000) + -0x1f;
    *DAT_0803ff30 = (short)(DAT_0803ff24 / 50000) + -1;
  }
  else if (profile == 1) {
    *(undefined4 *)(*DAT_0803ff28 + 0x2c) = 0x1c1f;
    DAT_0803ff28[3] = 0x1c1f;
    *DAT_0803ff2c = 0x1c01;
    *DAT_0803ff30 = 0x1c1f;
  }
  else if (profile == 2) {
    *(undefined4 *)(*DAT_0803ff28 + 0x2c) = 0x167;
    DAT_0803ff28[3] = 0x167;
    *DAT_0803ff2c = 0x149;
    *DAT_0803ff30 = 0x167;
  }
  return;
}

/* 0x0803FE14 - Write TIM1 CCR1 and CCR2 and save software copies of the compares. */
void write_output_pwm_compares(uint param_1,uint param_2,uint param_3)

{
  if (param_1 == 0) {
    param_1 = param_2;
    if ((int)(uint)*DAT_0803fe74 < (int)param_2) {
      param_1 = (uint)*DAT_0803fe74;
    }
    param_2 = (uint)*DAT_0803fe74;
  }
  else if (param_1 == 1) {
    if ((int)(uint)*DAT_0803fe74 < (int)param_3) {
      param_3 = (uint)*DAT_0803fe74;
    }
    param_1 = (uint)*DAT_0803fe74;
    param_2 = *DAT_0803fe78 - param_3 & 0xffff;
  }
  else if (param_1 == 2) {
    param_1 = 0;
    param_2 = param_3;
  }
  *(uint *)(*DAT_0803fe7c + 0x34) = param_2;
  *(uint *)(*DAT_0803fe7c + 0x38) = param_1;
  *DAT_0803fe80 = (short)param_1;
  *DAT_0803fe84 = (short)param_2;
  return;
}

/* 0x0803F7F8 - Zero TIM1 CCR1 and CCR2, then generate an update with TIM1_EGR.UG. */
void clear_output_pwm_compares(void)

{
  *(undefined4 *)(*DAT_0803f818 + 0x34) = 0;
  *(undefined4 *)(*DAT_0803f818 + 0x38) = 0;
  *(uint *)(*DAT_0803f818 + 0x14) = *(uint *)(*DAT_0803f818 + 0x14) | 1;
  return;
}

/* 0x0801E644 - Stop TIM1 channels 1 and 2 and their complementary outputs. */
void stop_output_pwm_channels(void)

{
  HAL_TIM_PWM_Stop(DAT_0801e668,4);
  HAL_TIMEx_PWMN_Stop(DAT_0801e668,4);
  HAL_TIM_PWM_Stop(DAT_0801e668,0);
  HAL_TIMEx_PWMN_Stop(DAT_0801e668,0);
  return;
}

#endif
