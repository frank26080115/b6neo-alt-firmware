/*
 * Board and application initialization.
 *
 * Coordinate bring-up after the C runtime and core clock are ready. Establish the output-disabled state
 * first, then sequence board peripherals, settings and calibration loading, and application services. Use
 * board mappings from b6neo_hardware.h and keep peripheral setup with its owning module.
 *
 * Review hardware revision detection and how startup should report failures before charging can be enabled.
 */

#include "init.h"

#include "b6neo_hardware.h"
#include "calibration.h"
#include "middle/adc.h"
#include "middle/lcd.h"
#include "middle/lv_extras.h"
#include "middle/pwm.h"
#include "misc_io.h"
#include "nvm_config.h"
#include "screens.h"
#include "usb_pd.h"

/* Stock v2.17 routines retained for porting review. */
#if 0

/* Stock application bring-up after the initial board peripheral setup. */
void initialize_application(void)

{
  undefined1 uVar1;
  
  initialize_keypad_timing();
  board_init_fan_gpio();
  board_configure_power_stage_pwm();
  calibrate_adcs_and_start_adc1_dma();
  HAL_ADC_Start(DAT_08018784);
  *(undefined4 *)(*DAT_08018788 + 0x38) = 0;
  *(undefined4 *)(*DAT_08018788 + 0x34) = 0;
  start_output_pwm_channels();
  *(undefined4 *)(*DAT_0801878c + 0x2c) = 199;
  DAT_0801878c[3] = 199;
  *(undefined4 *)(*DAT_0801878c + 0x34) = 0;
  HAL_TIM_Base_Start_IT(DAT_08018790);
  initialize_input_sense_state_links();
  load_calibration_table(0xe);
  load_and_validate_settings();
  uVar1 = configure_usb_pd_input_controller();
  *usb_pd_setup_result_ptr_08018794 = uVar1;
  *(undefined2 *)(DAT_08018798 + 0x1a) = 0;
  HAL_Delay(300);
  lcd_reset_and_init();
  initialize_lvgl_and_drivers();
  initialize_and_register_screens();
  board_init_iwdg();
  *DAT_0801879c = 1;
  return;
}

/* Initialize LVGL, then register the display and keypad port drivers. */
void initialize_lvgl_and_drivers(void)

{
  lv_init();
  lv_port_disp_init();
  lv_port_indev_init(0);
  return;
}

/* Establish the stock GPIO startup levels. See the button, LCD, balance
 * discharge, mux and auxiliary output mappings in b6neo_hardware.h. */
void board_init_gpio(void)

{
  int iVar1;
  undefined4 in_r3;
  undefined4 local_14;
  undefined4 local_10;
  undefined4 local_c;
  undefined4 local_8;
  
  iVar1 = DAT_0801c808;
  local_14 = 0;
  local_10 = 0;
  local_c = 0;
  local_8 = 0;
  *(uint *)(DAT_0801c808 + 0x18) = *(uint *)(DAT_0801c808 + 0x18) | 0x10;
  *(uint *)(iVar1 + 0x18) = *(uint *)(iVar1 + 0x18) | 0x20;
  *(uint *)(iVar1 + 0x18) = *(uint *)(iVar1 + 0x18) | 4;
  *(uint *)(iVar1 + 0x18) = *(uint *)(iVar1 + 0x18) | 8;
  HAL_GPIO_WritePin(DAT_0801c80c,0x3ffc,0,in_r3,*(uint *)(iVar1 + 0x18) & 8);
  HAL_GPIO_WritePin(DAT_0801c810,39999,0);
  HAL_GPIO_WritePin(DAT_0801c814,0x8000,0);
  HAL_GPIO_WritePin(DAT_0801c818,4,0);
  local_14 = 0x3ff0;
  local_10 = 1;
  local_c = 1;
  local_8 = 3;
  HAL_GPIO_Init(DAT_0801c80c,&local_14);
  local_14 = 0xc;
  local_10 = 1;
  local_c = 1;
  local_8 = 3;
  HAL_GPIO_Init(DAT_0801c80c,&local_14);
  local_14 = 0xc000;
  local_10 = 0;
  local_c = 1;
  HAL_GPIO_Init(DAT_0801c80c,&local_14);
  local_14 = 0x9c0f;
  local_10 = 1;
  local_c = 1;
  local_8 = 3;
  HAL_GPIO_Init(DAT_0801c810,&local_14);
  local_14 = 0x400;
  local_10 = 0;
  local_c = 1;
  HAL_GPIO_Init(DAT_0801c814,&local_14);
  local_14 = 0x8000;
  local_10 = 1;
  local_c = 1;
  local_8 = 2;
  HAL_GPIO_Init(DAT_0801c814,&local_14);
  local_14 = 4;
  local_10 = 1;
  local_c = 1;
  local_8 = 3;
  HAL_GPIO_Init(DAT_0801c818,&local_14);
  local_14 = 0x30;
  local_10 = 1;
  local_c = 2;
  local_8 = 1;
  HAL_GPIO_Init(DAT_0801c810,&local_14);
  HAL_GPIO_WritePin(DAT_0801c814,0x1800,1);
  local_14 = 0x1800;
  local_10 = 1;
  local_c = 1;
  local_8 = 3;
  HAL_GPIO_Init(DAT_0801c814,&local_14);
  return;
}

/* Enable the DMA1 clock and IRQ used by B6NEO_SCAN_ADC_DMA_CHANNEL. */
void board_init_dma_irq(void)

{
  int iVar1;
  undefined4 in_r3;
  
  iVar1 = DAT_0801c67c;
  *(uint *)(DAT_0801c67c + 0x14) = *(uint *)(DAT_0801c67c + 0x14) | 1;
  HAL_NVIC_SetPriority(0xb,1,1,in_r3,*(uint *)(iVar1 + 0x14) & 1);
  HAL_NVIC_EnableIRQ(0xb);
  return;
}

/* Configure B6NEO_SCAN_ADC. The application bring-up starts ADC1 DMA later. */
void board_init_adc1(void)

{
  undefined4 *puVar1;
  int iVar2;
  undefined4 local_10;
  undefined4 local_c;
  undefined4 local_8;
  
  local_10 = 0;
  local_c = 0;
  local_8 = 0;
  *DAT_0801c5ec = DAT_0801c5e8;
  puVar1 = DAT_0801c5ec;
  DAT_0801c5ec[2] = 0;
  *(undefined1 *)(puVar1 + 3) = 1;
  *(undefined1 *)(puVar1 + 5) = 0;
  puVar1[7] = 0xe0000;
  DAT_0801c5ec[1] = 0;
  DAT_0801c5ec[4] = 1;
  iVar2 = HAL_ADC_Init();
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_10 = 1;
  local_c = 1;
  local_8 = 7;
  iVar2 = HAL_ADC_ConfigChannel(DAT_0801c5ec,&local_10);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  return;
}

/* 0x0801C94C - Initialize TIM2 channel 1 for buzzer PWM. */
void board_init_tim2_buzzer_pwm(void)

{
  undefined4 *puVar1;
  int iVar2;
  undefined4 local_38;
  undefined4 local_34;
  undefined4 local_30;
  undefined4 local_28;
  undefined4 local_1c;
  undefined4 local_18;
  undefined4 local_14;
  undefined4 local_10;
  undefined4 local_c;
  undefined4 local_8;
  
  local_14 = 0;
  local_10 = 0;
  local_c = 0;
  local_8 = 0;
  local_1c = 0;
  local_18 = 0;
  zero_memory_bytes(&local_38,0x1c);
  puVar1 = DAT_0801c9e8;
  *DAT_0801c9e8 = 0x40000000;
  puVar1[1] = 0x47;
  puVar1 = DAT_0801c9e8;
  DAT_0801c9e8[2] = 0;
  puVar1[3] = 0x17f;
  puVar1[4] = 0;
  puVar1[6] = 0;
  iVar2 = HAL_TIM_Base_Init();
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_14 = 0x1000;
  iVar2 = HAL_TIM_ConfigClockSource(DAT_0801c9e8,&local_14);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  iVar2 = HAL_TIM_PWM_Init(DAT_0801c9e8);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_1c = 0;
  local_18 = 0;
  iVar2 = HAL_TIMEx_MasterConfigSynchronization(DAT_0801c9e8,&local_1c);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_38 = 0x60;
  local_34 = 0;
  local_30 = 0;
  local_28 = 0;
  iVar2 = HAL_TIM_PWM_ConfigChannel(DAT_0801c9e8,&local_38,0);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  HAL_TIM_MspPostInit(DAT_0801c9e8);
  return;
}

/* Configure B6NEO_BOARD_SERVICE_TIMER for periodic service. */
void board_init_tim3(void)

{
  undefined4 *puVar1;
  int iVar2;
  undefined4 local_1c;
  undefined4 local_18;
  undefined4 local_14;
  undefined4 local_10;
  undefined4 local_c;
  undefined4 local_8;
  
  puVar1 = DAT_0801ca54;
  local_14 = 0;
  local_10 = 0;
  local_c = 0;
  local_8 = 0;
  local_1c = 0;
  local_18 = 0;
  *DAT_0801ca54 = DAT_0801ca50;
  puVar1[1] = 0x47;
  puVar1 = DAT_0801ca54;
  DAT_0801ca54[2] = 0;
  puVar1[3] = 999;
  puVar1[4] = 0;
  puVar1[6] = 0;
  iVar2 = HAL_TIM_Base_Init();
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_14 = 0x1000;
  iVar2 = HAL_TIM_ConfigClockSource(DAT_0801ca54,&local_14);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_1c = 0;
  local_18 = 0;
  iVar2 = HAL_TIMEx_MasterConfigSynchronization(DAT_0801ca54,&local_1c);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  return;
}

/* Set up B6NEO_POWER_STAGE_PWM_TIMER before the application reconfigures it. */
void board_init_tim1(void)

{
  undefined4 *puVar1;
  int iVar2;
  undefined4 local_58;
  undefined4 local_54;
  undefined4 local_50;
  undefined4 local_4c;
  undefined4 local_48;
  undefined4 local_44;
  undefined4 local_3c;
  undefined4 local_38;
  undefined4 local_34;
  undefined4 local_30;
  undefined4 local_2c;
  undefined4 local_28;
  undefined4 local_24;
  undefined4 local_20;
  undefined4 local_1c;
  undefined4 local_18;
  undefined4 local_14;
  undefined4 local_10;
  undefined4 local_c;
  undefined4 local_8;
  
  local_14 = 0;
  local_10 = 0;
  local_c = 0;
  local_8 = 0;
  local_1c = 0;
  local_18 = 0;
  zero_memory_bytes(&local_38,0x1c);
  zero_memory_bytes(&local_58,0x20);
  puVar1 = DAT_0801c948;
  *DAT_0801c948 = DAT_0801c944;
  puVar1[1] = 0;
  puVar1 = DAT_0801c948;
  DAT_0801c948[2] = 0;
  puVar1[3] = 0x167;
  puVar1[4] = 0;
  puVar1[5] = 0;
  puVar1[6] = 0x80;
  iVar2 = HAL_TIM_Base_Init();
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_14 = 0x1000;
  iVar2 = HAL_TIM_ConfigClockSource(DAT_0801c948,&local_14);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  iVar2 = HAL_TIM_PWM_Init(DAT_0801c948);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_1c = 0;
  local_18 = 0;
  iVar2 = HAL_TIMEx_MasterConfigSynchronization(DAT_0801c948,&local_1c);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_38 = 0x60;
  local_34 = 10;
  local_30 = 0;
  local_2c = 0;
  local_28 = 4;
  local_24 = 0;
  local_20 = 0;
  iVar2 = HAL_TIM_PWM_ConfigChannel(DAT_0801c948,&local_38,0);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_34 = 0xf;
  iVar2 = HAL_TIM_PWM_ConfigChannel(DAT_0801c948,&local_38,4);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_58 = 0;
  local_54 = 0;
  local_50 = 0;
  local_4c = 0x14;
  local_48 = 0;
  local_44 = 0;
  local_3c = 0;
  iVar2 = HAL_TIMEx_ConfigBreakDeadTime(DAT_0801c948,&local_58);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  HAL_TIM_MspPostInit(DAT_0801c948);
  return;
}

/* Set up the backlight timer. The app later reclaims PB7 as the fan GPIO. */
void board_init_tim4(void)

{
  undefined4 *puVar1;
  int iVar2;
  undefined4 local_38;
  undefined4 local_34;
  undefined4 local_30;
  undefined4 local_28;
  undefined4 local_1c;
  undefined4 local_18;
  undefined4 local_14;
  undefined4 local_10;
  undefined4 local_c;
  undefined4 local_8;
  
  local_14 = 0;
  local_10 = 0;
  local_c = 0;
  local_8 = 0;
  local_1c = 0;
  local_18 = 0;
  zero_memory_bytes(&local_38,0x1c);
  puVar1 = DAT_0801cb04;
  *DAT_0801cb04 = DAT_0801cb00;
  puVar1[1] = 0x47;
  puVar1 = DAT_0801cb04;
  DAT_0801cb04[2] = 0;
  puVar1[3] = 100;
  puVar1[4] = 0;
  puVar1[6] = 0;
  iVar2 = HAL_TIM_Base_Init();
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_14 = 0x1000;
  iVar2 = HAL_TIM_ConfigClockSource(DAT_0801cb04,&local_14);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  iVar2 = HAL_TIM_PWM_Init(DAT_0801cb04);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_1c = 0;
  local_18 = 0;
  iVar2 = HAL_TIMEx_MasterConfigSynchronization(DAT_0801cb04,&local_1c);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_38 = 0x60;
  local_34 = 0;
  local_30 = 0;
  local_28 = 0;
  iVar2 = HAL_TIM_PWM_ConfigChannel(DAT_0801cb04,&local_38,0);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  iVar2 = HAL_TIM_PWM_ConfigChannel(DAT_0801cb04,&local_38,4);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  HAL_TIM_MspPostInit(DAT_0801cb04);
  return;
}

/* Initial setup of B6NEO_USB_PD_I2C. The recovery path in middle/i2c.c
 * restores this configuration after the foreground loop deinitializes it. */
void board_init_i2c1(void)

{
  undefined4 *puVar1;
  int iVar2;
  
  puVar1 = DAT_0801c854;
  *DAT_0801c854 = DAT_0801c850;
  puVar1[1] = DAT_0801c858;
  puVar1 = DAT_0801c854;
  DAT_0801c854[2] = 0;
  puVar1[3] = 0;
  puVar1[4] = 0x4000;
  puVar1[5] = 0;
  puVar1[6] = 0;
  puVar1[7] = 0;
  puVar1[8] = 0x80;
  iVar2 = HAL_I2C_Init();
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  return;
}

/* Configure B6NEO_FAST_OUTPUT_VOLTAGE_ADC on the PA7 sense channel. */
void board_init_adc2(void)

{
  undefined4 *puVar1;
  int iVar2;
  undefined4 local_10;
  undefined4 local_c;
  undefined4 local_8;
  
  local_10 = 0;
  local_c = 0;
  local_8 = 0;
  *DAT_0801c648 = DAT_0801c644;
  puVar1 = DAT_0801c648;
  DAT_0801c648[2] = 0;
  *(undefined1 *)(puVar1 + 3) = 1;
  *(undefined1 *)(puVar1 + 5) = 0;
  puVar1[7] = 0xe0000;
  DAT_0801c648[1] = 0;
  DAT_0801c648[4] = 1;
  iVar2 = HAL_ADC_Init();
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_10 = 7;
  local_c = 1;
  local_8 = 1;
  iVar2 = HAL_ADC_ConfigChannel(DAT_0801c648,&local_10);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  return;
}

/* Enable AFIO and PWR, set NVIC priority grouping and keep SWD enabled while freeing the JTAG pins. */
void HAL_MspInit(void)

{
  int iVar1;
  
  iVar1 = DAT_08016518;
  *(uint *)(DAT_08016518 + 0x18) = *(uint *)(DAT_08016518 + 0x18) | 1;
  *(uint *)(iVar1 + 0x1c) = *(uint *)(iVar1 + 0x1c) | 0x10000000;
  HAL_NVIC_SetPriorityGrouping(5);
  *(uint *)(DAT_0801651c + 4) = *(uint *)(DAT_0801651c + 4) & 0xf8ffffff | 0x2000000;
  return;
}

/* Enable the TIM1-TIM4 peripheral clocks and configure the TIM3 service interrupt. */
void HAL_TIM_Base_MspInit(int *param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  int iVar1;
  
  iVar1 = DAT_08017f70;
  if (*param_1 == DAT_08017f6c) {
    *(uint *)(DAT_08017f70 + 0x18) = *(uint *)(DAT_08017f70 + 0x18) | 0x800;
  }
  else if (*param_1 == 0x40000000) {
    *(uint *)(DAT_08017f70 + 0x1c) = *(uint *)(DAT_08017f70 + 0x1c) | 1;
  }
  else if (*param_1 == DAT_08017f74) {
    *(uint *)(DAT_08017f70 + 0x1c) = *(uint *)(DAT_08017f70 + 0x1c) | 2;
    HAL_NVIC_SetPriority(0x1d,2,2,param_4,*(uint *)(iVar1 + 0x1c) & 2);
    HAL_NVIC_EnableIRQ(0x1d);
  }
  else if (*param_1 == DAT_08017f78) {
    *(uint *)(DAT_08017f70 + 0x1c) = *(uint *)(DAT_08017f70 + 0x1c) | 4;
  }
  return;
}

/* Board-specific PWM pin setup. Configure the TIM1 power stage, TIM2 buzzer
 * and TIM4 backlight/fan pins described in b6neo_hardware.h. */
void HAL_TIM_MspPostInit(int *param_1)

{
  int iVar1;
  undefined4 local_18;
  undefined4 local_14;
  undefined4 local_10;
  undefined4 local_c;
  
  iVar1 = DAT_080183a4;
  local_10 = 0;
  if (*param_1 == DAT_080183a0) {
    *(uint *)(DAT_080183a4 + 0x18) = *(uint *)(DAT_080183a4 + 0x18) | 8;
    *(uint *)(iVar1 + 0x18) = *(uint *)(iVar1 + 0x18) | 4;
    local_18 = 0x6000;
    local_14 = 2;
    local_c = 3;
    HAL_GPIO_Init(DAT_080183a8,&local_18);
    local_18 = 0x300;
    local_14 = 2;
    local_c = 3;
    HAL_GPIO_Init(DAT_080183ac,&local_18);
  }
  else if (*param_1 == 0x40000000) {
    *(uint *)(DAT_080183a4 + 0x18) = *(uint *)(DAT_080183a4 + 0x18) | 4;
    local_18 = 1;
    local_14 = 2;
    local_c = 3;
    HAL_GPIO_Init(DAT_080183ac,&local_18);
  }
  else if (*param_1 == DAT_080183b0) {
    *(uint *)(DAT_080183a4 + 0x18) = *(uint *)(DAT_080183a4 + 0x18) | 8;
    local_18 = 0xc0;
    local_14 = 2;
    local_c = 3;
    HAL_GPIO_Init(DAT_080183a8,&local_18);
  }
  return;
}

/* Reconfigure the TIM1 handle already initialized by board_init_tim1.
 * The stock app uses PWM mode 2 on buck CH2 and boost CH1, in that
 * order, with a dead-time setting of 5. Startup clears the compares
 * before start_output_pwm_channels enables the outputs. */
void board_configure_power_stage_pwm(void)

{
  undefined4 *puVar1;
  int iVar2;
  undefined4 local_3c;
  undefined4 local_38;
  undefined4 local_34;
  undefined4 local_30;
  undefined4 local_2c;
  undefined4 local_28;
  undefined4 local_20;
  undefined4 local_1c;
  undefined4 local_18;
  undefined4 local_14;
  undefined4 local_10;
  undefined4 local_c;
  undefined4 local_8;
  
  local_14 = 0;
  local_10 = 0;
  local_c = 0;
  local_8 = 0;
  local_1c = 0;
  local_18 = 0;
  zero_memory_bytes(&local_3c,0x20);
  puVar1 = DAT_08023408;
  *DAT_08023408 = (uintptr_t)B6NEO_POWER_STAGE_PWM_TIMER;
  puVar1[1] = 0;
  puVar1 = DAT_08023408;
  DAT_08023408[2] = 0;
  puVar1[3] = 0x167;
  puVar1[4] = 0;
  puVar1[5] = 0;
  puVar1[6] = 0x80;
  iVar2 = HAL_TIM_Base_Init();
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_14 = 0x1000;
  iVar2 = HAL_TIM_ConfigClockSource(DAT_08023408,&local_14);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  iVar2 = HAL_TIM_PWM_Init(DAT_08023408);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_1c = 0;
  local_18 = 0;
  iVar2 = HAL_TIMEx_MasterConfigSynchronization(DAT_08023408,&local_1c);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  puVar1 = DAT_0802340c;
  *DAT_0802340c = 0x70;
  puVar1[1] = 10;
  puVar1[2] = 0;
  puVar1[3] = 0;
  puVar1[4] = 4;
  puVar1[5] = 0x100;
  puVar1[6] = 0;
  iVar2 = HAL_TIM_PWM_ConfigChannel(DAT_08023408,puVar1,B6NEO_BUCK_PWM_CHANNEL);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  puVar1 = DAT_08023410;
  *DAT_08023410 = 0x70;
  puVar1[1] = 0xf;
  puVar1[2] = 0;
  puVar1[3] = 0;
  puVar1[4] = 4;
  puVar1[5] = 0x100;
  puVar1[6] = 0;
  iVar2 = HAL_TIM_PWM_ConfigChannel(DAT_08023408,puVar1,B6NEO_BOOST_PWM_CHANNEL);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  local_3c = 0;
  local_38 = 0;
  local_34 = 0;
  local_30 = 5;
  local_2c = 0;
  local_28 = 0x2000;
  local_20 = 0;
  iVar2 = HAL_TIMEx_ConfigBreakDeadTime(DAT_08023408,&local_3c);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  HAL_TIM_MspPostInit(DAT_08023408);
  return;
}

/* Enable LSI, start the independent watchdog with /256 and reload 512,
 * then refresh it once. The stock foreground loop refreshes it later. */
void board_init_iwdg(void)

{
  undefined4 *puVar1;
  int iVar2;
  undefined4 local_2c [6];
  undefined4 local_14;
  
  zero_memory_bytes(local_2c,0x28);
  local_2c[0] = 8;
  local_14 = 1;
  iVar2 = HAL_RCC_OscConfig(local_2c);
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  puVar1 = DAT_08023300;
  *DAT_08023300 = (uintptr_t)B6NEO_WATCHDOG_INSTANCE;
  puVar1[1] = 6;
  DAT_08023300[2] = 0x200;
  iVar2 = HAL_IWDG_Init();
  if (iVar2 != 0) {
    fatal_error_handler();
  }
  HAL_IWDG_Refresh(DAT_08023300);
  return;
}

/* Reclaim PB7 from TIM4 and preload the GPIO output low. */
void board_init_fan_gpio(void)

{
  GPIO_InitTypeDef fan_gpio = {
    .Pin = B6NEO_FAN_PIN,
    .Mode = GPIO_MODE_OUTPUT_PP,
    .Pull = GPIO_PULLUP,
    .Speed = GPIO_SPEED_FREQ_LOW,
  };

  __HAL_RCC_GPIOB_CLK_ENABLE();
  HAL_GPIO_WritePin(B6NEO_FAN_PORT,B6NEO_FAN_PIN,GPIO_PIN_RESET);
  HAL_GPIO_Init(B6NEO_FAN_PORT,&fan_gpio);
  return;
}

/* Write the six active-high discharge outputs in cell order.
 * DAT_08023214 and gpiob_bsrr_addr_08023218 are GPIOC and GPIOB aliases. */
void set_balance_discharge_mask(uint cell_mask)

{
  if ((cell_mask & 1) == 0) {
    B6NEO_BALANCE_CELL_1_PORT->BRR = B6NEO_BALANCE_CELL_1_PIN;
  }
  else {
    B6NEO_BALANCE_CELL_1_PORT->BSRR = B6NEO_BALANCE_CELL_1_PIN;
  }
  if ((cell_mask & 2) == 0) {
    B6NEO_BALANCE_CELL_2_PORT->BRR = B6NEO_BALANCE_CELL_2_PIN;
  }
  else {
    B6NEO_BALANCE_CELL_2_PORT->BSRR = B6NEO_BALANCE_CELL_2_PIN;
  }
  if ((cell_mask & 4) == 0) {
    B6NEO_BALANCE_CELL_3_PORT->BRR = B6NEO_BALANCE_CELL_3_PIN;
  }
  else {
    B6NEO_BALANCE_CELL_3_PORT->BSRR = B6NEO_BALANCE_CELL_3_PIN;
  }
  if ((cell_mask & 8) == 0) {
    B6NEO_BALANCE_CELL_4_PORT->BRR = B6NEO_BALANCE_CELL_4_PIN;
  }
  else {
    B6NEO_BALANCE_CELL_4_PORT->BSRR = B6NEO_BALANCE_CELL_4_PIN;
  }
  if ((cell_mask & 0x10) == 0) {
    B6NEO_BALANCE_CELL_5_PORT->BRR = B6NEO_BALANCE_CELL_5_PIN;
  }
  else {
    B6NEO_BALANCE_CELL_5_PORT->BSRR = B6NEO_BALANCE_CELL_5_PIN;
  }
  if ((cell_mask & 0x20) == 0) {
    B6NEO_BALANCE_CELL_6_PORT->BRR = B6NEO_BALANCE_CELL_6_PIN;
  }
  else {
    B6NEO_BALANCE_CELL_6_PORT->BSRR = B6NEO_BALANCE_CELL_6_PIN;
  }
  return;
}

void fatal_error_handler(void)

{
  disableIRQinterrupts();
  do {
                    // WARNING: Do nothing block with infinite loop
  } while( true );
}

/* Wire the stock input status record to its sensed voltage and settings. */
void initialize_input_sense_state_links(void)

{
  int iVar1;
  int iVar2;

  iVar2 = DAT_08025f8c;
  *(int *)(DAT_08025f8c + 8) = DAT_08025f88;
  iVar1 = DAT_08025f88;
  *(int *)(DAT_08025f88 + -4) = iVar2 + 4;
  *(int *)(iVar1 + 8) = iVar2 + 0xc;
  *(int *)(iVar1 + 0xc) = iVar2 + 0xe;
  *DAT_08025f94 = DAT_08025f90;
  return;
}

#endif
