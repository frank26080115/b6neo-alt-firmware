/*
 * USB-C Power Delivery input policy.
 *
 * Own the external PD controller's register protocol, capability negotiation, and input status and fault
 * reporting. Use middle/i2c.c for bus transactions. Publish the available input budget for charge management
 * and review behavior when the source disconnects or renegotiates.
 */

#include "usb_pd.h"
#include "b6neo_types.h"

/*
 * Stock v2.17 decompilation for porting review. The teardown suggests a
 * Southchip SC2021A. The register behavior below comes from the stock image.
 * See docs/reverse-engineering-notes.md.
 *
 * Read 33 bytes from register 0x00 at I2C address 0x21 (HAL address 0x42).
 * Both writes and the read use 8-bit register addresses and a 1000 ms timeout.
 * After the 12-byte setup write succeeds, update cached raw_status[0x20] in
 * place and write that byte to register 0x20. Keep the three bit updates in
 * order and retain the other bits from the cache.
 *
 * The foreground loop polls every 300 HAL ticks when setup has succeeded.
 * When setup has failed it deinitializes I2C1, calls reinitialize_usb_pd_i2c to reinitialize
 * the bus at 100 kHz, then retries setup. A poll failure is stored separately and leaves
 * the decoded status alone. The 100-tick power and protection service updates
 * source state using both status bytes and the measured input voltage.
 *
 * The Thumb code returns the HAL result in r0 for both I2C routines. Ghidra's
 * undefined8 and CONCAT44 expressions are kept below as part of the snapshot.
 */
#if 0

/* Exact setup payload at stock address 0x08040904. */
static const uint8_t usb_pd_setup_bytes_08018f48[12] =
{
    0x7F, 0x3C, 0x3C, 0x3C, 0x3C, 0x3C, 0xC8, 0x32, 0x64, 0xC8, 0x32, 0x64
};

/* 0x08018ED0 - Write the USB-C input controller setup block and control byte. */
undefined8 configure_usb_pd_input_controller(void)

{
  int raw_status;
  int i2c_result;
  int write_data_addr;

  write_data_addr = usb_pd_setup_bytes_08018f48;
  i2c_result = HAL_I2C_Mem_Write(DAT_08018f54,*usb_pd_i2c_shifted_address_ptr_08018f50,*usb_pd_status_start_register_ptr_08018f4c,1,usb_pd_setup_bytes_08018f48,0xc,1000);
  raw_status = usb_pd_status_read_buffer_ptr_08018f58;
  if (i2c_result == 0) {
    *(byte *)(usb_pd_status_read_buffer_ptr_08018f58 + 0x20) = *(byte *)(usb_pd_status_read_buffer_ptr_08018f58 + 0x20) | 1;
    *(byte *)(raw_status + 0x20) = *(byte *)(raw_status + 0x20) & 0xf7;
    *(byte *)(raw_status + 0x20) = *(byte *)(raw_status + 0x20) | 0x80;
    write_data_addr = usb_pd_status_read_buffer_ptr_08018f58 + 0x20;
    i2c_result = HAL_I2C_Mem_Write(DAT_08018f54,*usb_pd_i2c_shifted_address_ptr_08018f50,0x20,1,write_data_addr,1,1000);
  }
  return CONCAT44(write_data_addr,i2c_result);
}

/* 0x080144E8 - Poll 33 bytes at register 0x00, I2C target 0x21.
 * The controller part is unresolved. The contract voltage and current
 * are confirmed by their use in the display and output power budget. */
undefined8 poll_usb_pd_input_status(void)

{
  undefined1 *decoded_bytes;
  int i2c_result;
  undefined1 *raw_status;
  usb_pd_input_status_t *status;

  raw_status = usb_pd_status_read_buffer_ptr_0801466c;
  status = usb_pd_decoded_status_ptr_0801467c;
  decoded_bytes = (byte *)status;
  i2c_result = HAL_I2C_Mem_Read(DAT_08014678,*usb_pd_i2c_shifted_address_ptr_08014674,
                               *usb_pd_status_start_register_ptr_08014670,1,raw_status,*usb_pd_status_read_length_ptr_08014668,1000);
  if (i2c_result == 0) {
    *decoded_bytes = *raw_status;
    *(ushort *)(decoded_bytes + 2) = (ushort)(byte)raw_status[1] * 0x32;
    *(ushort *)(decoded_bytes + 4) = (ushort)(byte)raw_status[2] * 0x32;
    *(ushort *)(decoded_bytes + 6) = (ushort)(byte)raw_status[3] * 0x32;
    *(ushort *)(decoded_bytes + 8) = (ushort)(byte)raw_status[4] * 0x32;
    *(ushort *)(decoded_bytes + 10) = (ushort)(byte)raw_status[5] * 0x32;
    *(ushort *)(decoded_bytes + 0xc) = (ushort)(byte)raw_status[6] * 100;
    *(ushort *)(decoded_bytes + 0xe) = (ushort)(byte)raw_status[7] * 100;
    *(ushort *)(decoded_bytes + 0x10) = (ushort)(byte)raw_status[8] * 0x32;
    *(ushort *)(decoded_bytes + 0x12) = (ushort)(byte)raw_status[9] * 100;
    *(ushort *)(decoded_bytes + 0x14) = (ushort)(byte)raw_status[10] * 100;
    *(ushort *)(decoded_bytes + 0x16) = (ushort)(byte)raw_status[0xb] * 0x32;
    *(ushort *)(decoded_bytes + 0x18) = (ushort)(byte)raw_status[0xc] * 100;
    decoded_bytes[0x1a] = raw_status[0xd];
    decoded_bytes[0x1c] = raw_status[0xf];
    status->status_reg_10 = raw_status[0x10];
    status->status_reg_11 = raw_status[0x11];
    /* A zero report leaves the last decoded value in place. */
    if (raw_status[USB_PD_STATUS_VOLTAGE_REG] != '\0') {
      status->contract_voltage_mv = (ushort)(byte)raw_status[USB_PD_STATUS_VOLTAGE_REG] * 100;
    }
    if (raw_status[USB_PD_STATUS_CURRENT_REG] != '\0') {
      status->contract_current_ma = (ushort)(byte)raw_status[USB_PD_STATUS_CURRENT_REG] * 50;
    }
    *(ushort *)(decoded_bytes + 0x24) = (ushort)(byte)raw_status[0x15] * 100;
    *(ushort *)(decoded_bytes + 0x26) = (ushort)(byte)raw_status[0x16] * 100;
    *(ushort *)(decoded_bytes + 0x28) = (ushort)(byte)raw_status[0x17] * 0x32;
    *(ushort *)(decoded_bytes + 0x2a) = (ushort)(byte)raw_status[0x18] * 100;
    *(ushort *)(decoded_bytes + 0x2c) = (ushort)(byte)raw_status[0x19] * 0x32;
    *(ushort *)(decoded_bytes + 0x2e) = (ushort)(byte)raw_status[0x1a] * 0x32;
    decoded_bytes[0x30] = raw_status[0x1b];
    *(ushort *)(decoded_bytes + 0x32) =
         (ushort)(byte)raw_status[0x1c] | (ushort)(byte)raw_status[0x1d] << 2;
    decoded_bytes[0x34] = raw_status[0x1e];
    decoded_bytes[0x35] = raw_status[0x1f];
    decoded_bytes[0x36] = raw_status[0x20];
  }
  return CONCAT44(raw_status,i2c_result);
}

/* 0x08018CA4 - Use cached USB-PD status and measured input voltage to update source and input faults. */
void refresh_input_source_and_voltage_status(char *param_1,int param_2)

{
  byte bVar1;
  usb_pd_input_status_t *status;
  byte *pbVar3;
  uint uVar4;

  if (((usb_pd_decoded_status_ptr_08018dbc->status_reg_10 & 1) == 0) || ((usb_pd_decoded_status_ptr_08018dbc->status_reg_11 & 1) == 0)) {
    if ((*(short *)(DAT_08018dc8 + 0x1a) != 2) &&
       ((uVar4 = HAL_GetTick(), 2000 < uVar4 && (*DAT_08018dd0 == '\0')))) {
      *(undefined2 *)(DAT_08018dc8 + 0x1a) = 0;
      pbVar3 = DAT_08018dd4;
      if ((*(ushort *)(param_1 + 8) < 0x6d61) &&
         (*(uint *)(param_2 + 0x14) <= (uint)*(ushort *)(param_1 + 8))) {
        if (*DAT_08018dd4 == 0) {
          if ((*param_1 == '\x02') || (*param_1 == '\x01')) {
            *param_1 = '\0';
          }
        }
        else {
          *DAT_08018dd4 = *DAT_08018dd4 - 1;
        }
      }
      else {
        bVar1 = *DAT_08018dd4;
        *DAT_08018dd4 = bVar1 + 1;
        if (10 < (byte)(bVar1 + 1)) {
          *pbVar3 = 5;
          if (*(ushort *)(param_1 + 8) < 0x6d61) {
            if ((uint)*(ushort *)(param_1 + 8) < *(uint *)(param_2 + 0x14)) {
              *param_1 = '\x17';
            }
            else if (((uint)*(ushort *)(param_1 + 8) < *(int *)(param_2 + 0x14) - 2000U) &&
                    (*DAT_08018dc4 == '\x01')) {
              *param_1 = '\x01';
            }
          }
          else {
            *param_1 = '\x18';
          }
        }
      }
    }
  }
  else {
    *DAT_08018dc0 = 1;
    DAT_08018dc4[0x7c] = '\x01';
    *(undefined2 *)(DAT_08018dc8 + 0x1a) = 2;
    HAL_GPIO_WritePin(DAT_08018dcc,0x10,1);
  }
  if ((8000 < *(ushort *)(DAT_08018dd8 + 8)) && (*DAT_08018dd0 != '\0')) {
    *DAT_08018dd0 = *DAT_08018dd0 + -1;
  }
  status = usb_pd_decoded_status_ptr_08018dbc;
  if (*(ushort *)(DAT_08018dd8 + 8) < 0x1d4c) {
    usb_pd_decoded_status_ptr_08018dbc->status_reg_10 = 0;
    status->status_reg_11 = 0;
    status->contract_voltage_mv = 0;
    status->contract_current_ma = 0;
    *(undefined2 *)(DAT_08018dc8 + 0x1a) = 0;
    DAT_08018dc4[0x7c] = '\0';
    *DAT_08018dc0 = 0;
  }
  return;
}

#endif
