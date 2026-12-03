/*
 * Board I2C transactions on top of the STM32 HAL.
 *
 * Manage shared-bus transfers, address representation, timeouts, and error propagation. Define recovery
 * behavior for busy or failed transfers. Clients such as usb_pd.c own their device-specific register layouts
 * and retry policies.
 */

#include "middle/i2c.h"
#include "b6neo_hardware.h"

/* Stock v2.17 routines retained for porting review. */
#if 0

/* Restore the stock I2C1 setup after the foreground loop deinitializes
 * the bus. The USB-PD client retries controller setup afterward. */
void reinitialize_usb_pd_i2c(void)

{
  undefined4 *puVar1;
  int iVar2;
  
  puVar1 = DAT_080232ac;
  *DAT_080232ac = (uintptr_t)B6NEO_USB_PD_I2C;
  puVar1[1] = B6NEO_USB_PD_I2C_CLOCK_HZ;
  puVar1 = DAT_080232ac;
  DAT_080232ac[2] = 0;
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

/* Configure the remapped USB-PD I2C1 pins, then enable and reset the peripheral. */
void HAL_I2C_MspInit(int *i2c_handle)

{
  undefined4 local_18;
  undefined4 local_14;
  undefined4 local_10;
  undefined4 local_c;
  
  local_10 = 0;
  if (*i2c_handle == DAT_080163bc) {
    *(uint *)(DAT_080163c0 + 0x18) = *(uint *)(DAT_080163c0 + 0x18) | 8;
    local_18 = 0x300;
    local_14 = 0x12;
    local_c = 3;
    HAL_GPIO_Init(DAT_080163c4,&local_18);
    *(uint *)(DAT_080163c8 + 4) = *(uint *)(DAT_080163c8 + 4) | 0x7000002;
    *(uint *)(DAT_080163c0 + 0x1c) = *(uint *)(DAT_080163c0 + 0x1c) | 0x200000;
    *(uint *)*i2c_handle = *(uint *)*i2c_handle | 0x8000;
    *(uint *)*i2c_handle = *(uint *)*i2c_handle & 0xffff7fff;
  }
  return;
}

void HAL_I2C_MspDeInit(int *i2c_handle)

{
  int iVar1;

  iVar1 = DAT_08016320;
  if (*i2c_handle == DAT_0801631c) {
    *(uint *)(DAT_08016320 + 0x1c) = *(uint *)(DAT_08016320 + 0x1c) & 0xffdfffff;
    HAL_GPIO_DeInit(DAT_08016324,iVar1 >> 0x16);
    HAL_GPIO_DeInit(DAT_08016324,0x200);
  }
  return;
}

#endif
