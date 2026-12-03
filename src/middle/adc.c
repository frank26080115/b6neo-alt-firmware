/*
 * Board ADC acquisition on top of the STM32 HAL.
 *
 * Own board channel selection, sampling or DMA coordination, and delivery of coherent raw readings with
 * status. Use b6neo_hardware.h for channel mappings. Keep calibrated engineering units and charger policy in
 * their application modules.
 */

#include "middle/adc.h"

#include "b6neo_hardware.h"
#include "charge_mgnt.h"

#if 0

/* 0x0800CB48 - Disable both ADCs, calibrate ADC1 twice, start ADC1 DMA,
 * then calibrate ADC2 twice. The caller starts ADC2 separately. */
void calibrate_adcs_and_start_adc1_dma(void)

{
  int iVar1;

  *(uint *)(*DAT_0800cba8 + 8) = *(uint *)(*DAT_0800cba8 + 8) & 0xfffffffe;
  *(uint *)(*DAT_0800cbac + 8) = *(uint *)(*DAT_0800cbac + 8) & 0xfffffffe;
  iVar1 = HAL_ADCEx_Calibration_Start(DAT_0800cba8);
  if (iVar1 != 0) {
    fatal_error_handler();
  }
  iVar1 = HAL_ADCEx_Calibration_Start(DAT_0800cba8);
  if (iVar1 != 0) {
    fatal_error_handler();
  }
  HAL_ADC_Start_DMA(DAT_0800cba8,DAT_0800cbb0,0x24);
  iVar1 = HAL_ADCEx_Calibration_Start(DAT_0800cbac);
  if (iVar1 != 0) {
    fatal_error_handler();
  }
  iVar1 = HAL_ADCEx_Calibration_Start(DAT_0800cbac);
  if (iVar1 != 0) {
    fatal_error_handler();
  }
  return;
}

/* Enable the ADC clocks and analog GPIO, link the ADC1 DMA channel and configure the shared ADC IRQ. */
void HAL_ADC_MspInit(int *param_1)

{
  undefined4 *puVar1;
  int iVar2;
  undefined4 local_18;
  undefined4 local_14;
  undefined4 local_10;
  undefined4 local_c;
  
  iVar2 = DAT_08014cd0;
  local_10 = 0;
  local_c = 0;
  if (*param_1 == DAT_08014ccc) {
    *(uint *)(DAT_08014cd0 + 0x18) = *(uint *)(DAT_08014cd0 + 0x18) | 0x200;
    *(uint *)(iVar2 + 0x18) = *(uint *)(iVar2 + 0x18) | 0x10;
    *(uint *)(iVar2 + 0x18) = *(uint *)(iVar2 + 0x18) | 4;
    local_18 = 3;
    local_14 = 3;
    HAL_GPIO_Init(DAT_08014cd4,&local_18);
    local_18 = 0xfe;
    local_14 = 3;
    HAL_GPIO_Init(DAT_08014cd8,&local_18);
    puVar1 = DAT_08014ce0;
    *DAT_08014ce0 = DAT_08014cdc;
    puVar1[1] = 0;
    puVar1 = DAT_08014ce0;
    DAT_08014ce0[2] = 0;
    puVar1[3] = 0x80;
    puVar1[4] = 0x100;
    puVar1[5] = 0x400;
    puVar1[6] = 0;
    puVar1[7] = 0x2000;
    iVar2 = HAL_DMA_Init();
    if (iVar2 != 0) {
      fatal_error_handler();
    }
    puVar1 = DAT_08014ce0;
    param_1[8] = (int)DAT_08014ce0;
    puVar1[9] = param_1;
    HAL_NVIC_SetPriority(0x12,1);
    HAL_NVIC_EnableIRQ(0x12);
  }
  else if (*param_1 == DAT_08014ce4) {
    *(uint *)(DAT_08014cd0 + 0x18) = *(uint *)(DAT_08014cd0 + 0x18) | 0x400;
    *(uint *)(iVar2 + 0x18) = *(uint *)(iVar2 + 0x18) | 4;
    local_18 = 0xc0;
    local_14 = 3;
    HAL_GPIO_Init(DAT_08014cd8,&local_18);
    HAL_NVIC_SetPriority(0x12,1);
    HAL_NVIC_EnableIRQ(0x12);
  }
  return;
}

uint average_middle_half_adc_samples(int param_1,uint param_2)

{
  uint uVar1;
  uint uVar2;

  uVar2 = 0;
  sort_u16_descending(param_1,param_2 & 0xff);
  for (uVar1 = (param_2 + ((uint)((int)param_2 >> 0x1f) >> 0x1e) & 0x3ff) >> 2;
      (int)uVar1 < (int)(param_2 * 3 + ((uint)((int)(param_2 * 3) >> 0x1f) >> 0x1e)) >> 2;
      uVar1 = uVar1 + 1 & 0xff) {
    uVar2 = uVar2 + *(ushort *)(param_1 + uVar1 * 2);
  }
  return uVar2 / (uint)((int)param_2 / 2) & 0xffff;
}

void DMA1_Channel1_IRQHandler(void)

{
  HAL_DMA_IRQHandler(DAT_08012ad4);
  return;
}

void wait_for_adc_mux_settling(int param_1)

{
  bool bVar1;
  int local_8;

  while (bVar1 = param_1 != 0, param_1 = param_1 + -1, bVar1) {
    local_8 = 8;
    do {
      bVar1 = local_8 != 0;
      local_8 = local_8 + -1;
    } while (bVar1);
  }
  return;
}

/* The stock callback ignores the ADC handle supplied by HAL_ADC_IRQHandler. */
void HAL_ADC_ConvCpltCallback(void)

{
  process_adc1_scan_and_update_measurements();
  return;
}

void select_cell_voltage_mux_channel(int param_1)

{
  int iVar1;

  iVar1 = DAT_08023188;
  if (param_1 == 0) {
    *(undefined4 *)(DAT_08023188 + 0x14) = 8;
    *(undefined4 *)(iVar1 + 0x14) = 4;
  }
  else if (param_1 == 1) {
    *(undefined4 *)(DAT_08023188 + 0x14) = 8;
    *(undefined4 *)(iVar1 + 0x10) = 4;
  }
  else if (param_1 == 2) {
    *(undefined4 *)(DAT_08023188 + 0x10) = 8;
    *(undefined4 *)(iVar1 + 0x14) = 4;
  }
  else if (param_1 == 3) {
    *(undefined4 *)(DAT_08023188 + 0x10) = 8;
    *(undefined4 *)(iVar1 + 0x10) = 4;
  }
  return;
}

void configure_and_start_next_adc_sample(int param_1,byte *param_2,undefined4 param_3)

{
  const adc_scan_entry_t *scan_table = (const adc_scan_entry_t *)(uintptr_t)DAT_08025734;
  uint local_20 [3];

  local_20[0] = 0;
  local_20[1] = 0;
  local_20[2] = 0;
  param_2[1] = scan_table[*param_2].result_slot;
  param_2[4] = 0;
  param_2[5] = 0;
  param_2[6] = 0;
  param_2[7] = 0;
  param_2[8] = 0;
  param_2[9] = 0;
  param_2[10] = scan_table[*param_2].adc_channel;
  if (((param_1 == DAT_08025738) &&
      (select_cell_voltage_mux_channel(scan_table[*param_2].mux_select), 2 < param_2[1])) &&
     (*param_2 < 0xc)) {
    wait_for_adc_mux_settling(100);
  }
  local_20[0] = scan_table[*param_2].adc_channel;
  local_20[1] = 1;
  if (*DAT_0802573c < 0xc) {
    param_3 = 7;
  }
  local_20[2] = param_3;
  HAL_ADC_ConfigChannel(param_1,local_20);
  if (param_1 == DAT_08025738) {
    HAL_ADC_Start_DMA(DAT_08025738,DAT_08025740,0x24);
  }
  else {
    HAL_ADC_Start_IT(param_1);
  }
  return;
}

#endif
