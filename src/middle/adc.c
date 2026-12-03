/*
 * Board ADC acquisition on top of the STM32 HAL.
 *
 * Own board channel selection, sampling or DMA coordination, and delivery of coherent raw readings with
 * status. Use b6neo_hardware.h for channel mappings. Keep calibrated engineering units and charger policy in
 * their application modules.
 */

#include "middle/adc.h"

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

#endif
