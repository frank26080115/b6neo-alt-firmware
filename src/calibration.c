/*
 * Calibration data and workflows.
 *
 * Plan to load and validate the factory and active records, then apply the selected coefficients to raw
 * voltage and current readings. Keep the procedure for collecting and validating new coefficients here,
 * expose its status to screens and diagnostics, and delegate page access to middle/flash_nvm.c.
 *
 * The factory and active records share an erase page. See docs/flash-memory-map.md for their stock layout
 * and the fallback behavior.
 */

#include "calibration.h"

#include "charge_mgnt.h"
#include "middle/adc.h"
#include "middle/flash_nvm.h"
#include "middle/pwm.h"
#include "screens.h"

/* Stock v2.17 decompilation copied here for porting review.
 * Resolve the ADC inputs, output controls, and float comparisons when porting
 * the calibration flow. Both records occupy one erase page, and the stock
 * factory writer passes 120 bytes for a record whose reader uses 60.
 */
#if 0

/* 0x0800F3C4 - Every five HAL ticks, advance the selected calibration state machine if one is active. */
void service_calibration_5ms(void)

{
  int iVar1;
  undefined4 uVar2;

  iVar1 = elapsed_hal_ticks(*last_calibration_tick_ptr_0800f3f8);
  if (4 < iVar1) {
    if (*calibration_mode_ptr_0800f3fc == '\x01') {
      step_factory_calibration();
    }
    else if (*calibration_mode_ptr_0800f3fc == '\x02') {
      step_voltage_calibration();
    }
    uVar2 = HAL_GetTick();
    *last_calibration_tick_ptr_0800f3f8 = uVar2;
  }
  return;
}

/* 0x0800EA6C - Advance the multi-stage ADC and output calibration sequence. */
void step_factory_calibration(void)

{
  byte *pbVar1;
  byte bVar2;
  int iVar3;
  undefined4 uVar4;
  undefined4 uVar5;
  uint uVar6;
  char cVar7;
  char cVar8;
  undefined8 uVar9;
  undefined4 local_58 [15];

  switch(*calibration_step_ptr_0800ee5c) {
  case 0:
    *gpiob_brr_addr_0800ee60 = 0x20;
    iVar3 = qualify_calibration_voltage_inputs(1);
    if (iVar3 == 1) {
      *DAT_0800ee64 = 0;
      for (uVar6 = 0; uVar6 < 10; uVar6 = uVar6 + 1 & 0xff) {
        *(undefined4 *)(DAT_0800ee68 + uVar6 * 4) = 0;
      }
      *calibration_step_ptr_0800ee5c = 1;
    }
    stop_charger_output_and_clear_mode();
  default:
    break;
  case 1:
    gpiob_brr_addr_0800ee60[-1] = 0x20;
    for (uVar6 = 0; uVar6 < 9; uVar6 = uVar6 + 1 & 0xff) {
      *(int *)(DAT_0800ee68 + uVar6 * 4) =
           *(int *)(DAT_0800ee68 + uVar6 * 4) + *(int *)(DAT_0800ee6c + uVar6 * 4);
    }
    *(int *)(DAT_0800ee68 + 0x24) = *(int *)(DAT_0800ee68 + 0x24) + *(int *)(DAT_0800ee6c + 0x24);
    pbVar1 = DAT_0800ee64;
    *DAT_0800ee64 = *DAT_0800ee64 + 1;
    if (199 < *pbVar1) {
      uVar5 = uint32_to_float32(*(uint *)(DAT_0800ee68 + 0x1c) / 200);
      uVar5 = soft_float32_divide(DAT_0800ee70,uVar5);
      *(undefined4 *)(DAT_0800ee74 + 0x1c) = uVar5;
      uVar5 = uint32_to_float32(*(uint *)(DAT_0800ee68 + 0x24) / 200);
      *(undefined4 *)(DAT_0800ee74 + 0x30) = uVar5;
      uVar5 = uint32_to_float32(*(uint *)(DAT_0800ee68 + 0x18) / 200);
      uVar5 = soft_float32_divide(DAT_0800ee78,uVar5);
      *(undefined4 *)(DAT_0800ee74 + 0x18) = uVar5;
      for (uVar6 = 0; uVar6 < 6; uVar6 = uVar6 + 1 & 0xff) {
        uVar5 = uint32_to_float32(*(uint *)(DAT_0800ee68 + uVar6 * 4) / 200);
        uVar5 = soft_float32_divide(DAT_0800ee7c,uVar5);
        *(undefined4 *)(DAT_0800ee74 + uVar6 * 4) = uVar5;
      }
      *calibration_status_code_ptr_0800ee80 = 1;
      *calibration_step_ptr_0800ee5c = 2;
      *DAT_0800ee64 = 0;
    }
    break;
  case 2:
    if ((*(ushort *)(DAT_0800ee84 + 0x30) < 0x1389) && (*DAT_0800ee88 == '\x06')) {
      *calibration_status_code_ptr_0800ee80 = 2;
      *calibration_step_ptr_0800ee5c = 3;
      seed_output_pwm_from_voltage_ratio(8000,DAT_0800ee84 + 0x54,0);
      start_output_pwm_channels();
      *gpiob_brr_addr_0800ee60 = 0x20;
      uVar5 = HAL_GetTick();
      *DAT_0800ee8c = uVar5;
      *(undefined4 *)(DAT_0800ee68 + 0x18) = 0;
    }
    break;
  case 3:
    iVar3 = elapsed_hal_ticks(*DAT_0800ee8c);
    if (((99 < iVar3) && (6000 < *(ushort *)(DAT_0800ee84 + 0x30))) &&
       (*(ushort *)(DAT_0800ee84 + 0x30) < 10000)) {
      uVar5 = uint32_to_float32(*(undefined4 *)(DAT_0800ee6c + 0x1c));
      uVar5 = soft_float32_multiply(uVar5,*(undefined4 *)(DAT_0800ee74 + 0x1c));
      uVar4 = uint32_to_float32(*(undefined4 *)(DAT_0800ee68 + 0x18));
      soft_float32_add(uVar4,uVar5);
      uVar5 = float32_to_uint32();
      *(undefined4 *)(DAT_0800ee68 + 0x18) = uVar5;
      *DAT_0800ee64 = *DAT_0800ee64 + 1;
    }
    iVar3 = elapsed_hal_ticks(*DAT_0800ee8c);
    if (999 < iVar3) {
      if (*DAT_0800ee64 < 0x15) {
        *calibration_status_code_ptr_0800ee80 = 0xf;
        *calibration_step_ptr_0800ee5c = 0xf;
      }
      else {
        *DAT_0800ee90 = (short)(*(uint *)(DAT_0800ee68 + 0x18) / (uint)*DAT_0800ee64);
        *(undefined4 *)(DAT_0800ee68 + 0x18) = 0;
        *calibration_status_code_ptr_0800ee80 = 3;
        *calibration_step_ptr_0800ee5c = 4;
        seed_output_pwm_from_voltage_ratio(16000,DAT_0800ee84 + 0x54,0);
        start_output_pwm_channels();
        uVar5 = HAL_GetTick();
        *DAT_0800ee8c = uVar5;
      }
      *DAT_0800ee64 = 0;
    }
    break;
  case 4:
    iVar3 = elapsed_hal_ticks(*DAT_0800ee8c);
    if (((99 < iVar3) && (14000 < *(ushort *)(DAT_0800ee84 + 0x30))) &&
       (*(ushort *)(DAT_0800ee84 + 0x30) < 18000)) {
      uVar5 = uint32_to_float32(*(undefined4 *)(DAT_0800ee6c + 0x1c));
      uVar5 = soft_float32_multiply(uVar5,*(undefined4 *)(DAT_0800ee74 + 0x1c));
      uVar4 = uint32_to_float32(*(undefined4 *)(DAT_0800ee68 + 0x18));
      soft_float32_add(uVar4,uVar5);
      uVar5 = float32_to_uint32();
      *(undefined4 *)(DAT_0800ee68 + 0x18) = uVar5;
      *DAT_0800ee64 = *DAT_0800ee64 + 1;
    }
    iVar3 = elapsed_hal_ticks(*DAT_0800ee8c);
    if (999 < iVar3) {
      if (*DAT_0800ee64 < 0x15) {
        *calibration_status_code_ptr_0800ee80 = 0x10;
        *calibration_step_ptr_0800ee5c = 0xf;
      }
      else {
        *DAT_0800ee94 = (short)(*(uint *)(DAT_0800ee68 + 0x18) / (uint)*DAT_0800ee64);
        *(undefined4 *)(DAT_0800ee68 + 0x18) = 0;
        *calibration_status_code_ptr_0800ee80 = 3;
        *calibration_step_ptr_0800ee5c = 5;
        seed_output_pwm_from_voltage_ratio(24000,DAT_0800ee84 + 0x54,0);
        start_output_pwm_channels();
        uVar5 = HAL_GetTick();
        *DAT_0800ee8c = uVar5;
      }
      *DAT_0800ee64 = 0;
    }
    break;
  case 5:
    iVar3 = elapsed_hal_ticks(*DAT_0800ee8c);
    if (((99 < iVar3) && (22000 < *(ushort *)(DAT_0800ee84 + 0x30))) &&
       (*(ushort *)(DAT_0800ee84 + 0x30) < 26000)) {
      uVar5 = uint32_to_float32(*(undefined4 *)(DAT_0800ee6c + 0x1c));
      uVar5 = soft_float32_multiply(uVar5,*(undefined4 *)(DAT_0800ee74 + 0x1c));
      uVar4 = uint32_to_float32(*(undefined4 *)(DAT_0800ee68 + 0x18));
      soft_float32_add(uVar4,uVar5);
      uVar5 = float32_to_uint32();
      *(undefined4 *)(DAT_0800ee68 + 0x18) = uVar5;
      *DAT_0800ee64 = *DAT_0800ee64 + 1;
    }
    iVar3 = elapsed_hal_ticks(*DAT_0800ee8c);
    if (999 < iVar3) {
      if (*DAT_0800ee64 < 0x15) {
        *calibration_status_code_ptr_0800ee80 = 0xf;
        *calibration_step_ptr_0800ee5c = 0xf;
      }
      else {
        *DAT_0800ee98 = (short)(*(uint *)(DAT_0800ee68 + 0x18) / (uint)*DAT_0800ee64);
        *(undefined4 *)(DAT_0800ee68 + 0x18) = 0;
        *calibration_status_code_ptr_0800ee80 = 3;
        *calibration_step_ptr_0800ee5c = 6;
        seed_output_pwm_from_voltage_ratio(27000,DAT_0800ee84 + 0x54,0);
        start_output_pwm_channels();
        uVar5 = HAL_GetTick();
        *DAT_0800ee8c = uVar5;
      }
      *DAT_0800ee64 = 0;
    }
    break;
  case 6:
    iVar3 = elapsed_hal_ticks(*DAT_0800f1b0);
    if (((99 < iVar3) && (25000 < *(ushort *)(DAT_0800f1b4 + 0x30))) &&
       (*(ushort *)(DAT_0800f1b4 + 0x30) < 29000)) {
      uVar5 = uint32_to_float32(*(undefined4 *)(DAT_0800f1b8 + 0x1c));
      uVar5 = soft_float32_multiply(uVar5,*(undefined4 *)(DAT_0800f1bc + 0x1c));
      uVar4 = uint32_to_float32(DAT_0800f1c0[6]);
      soft_float32_add(uVar4,uVar5);
      uVar6 = float32_to_uint32();
      DAT_0800f1c0[6] = uVar6;
      *DAT_0800f1c4 = *DAT_0800f1c4 + 1;
    }
    iVar3 = elapsed_hal_ticks(*DAT_0800f1b0);
    if (999 < iVar3) {
      if (*DAT_0800f1c4 < 0x15) {
        *calibration_status_code_ptr_0800f1e0 = 0x10;
        *calibration_step_ptr_0800f1e4 = 0xf;
      }
      else {
        *DAT_0800f1c8 = (ushort)(DAT_0800f1c0[6] / (uint)*DAT_0800f1c4);
        DAT_0800f1c0[6] = 0;
        uVar5 = int32_to_float32((uint)*DAT_0800f1cc - (uint)*DAT_0800f1d0);
        uVar5 = soft_float32_divide(uVar5,DAT_0800f1d4);
        *(undefined4 *)(DAT_0800f1bc + 0x28) = uVar5;
        cVar8 = (uint)*DAT_0800f1d8 <= (uint)*DAT_0800f1c8;
        uVar5 = int32_to_float32((uint)*DAT_0800f1c8 - (uint)*DAT_0800f1d8);
        uVar5 = soft_float32_divide(uVar5,DAT_0800f1dc);
        iVar3 = DAT_0800f1bc;
        *(undefined4 *)(DAT_0800f1bc + 0x2c) = uVar5;
        compare_float32_reversed_flags(*(undefined4 *)(iVar3 + 0x28),0x3f800000);
        if (cVar8 == '\0') {
          uVar5 = soft_float32_subtract(0x40000000,*(undefined4 *)(DAT_0800f1bc + 0x28));
          *(undefined4 *)(DAT_0800f1bc + 0x28) = uVar5;
        }
        compare_float32_reversed_flags(*(undefined4 *)(DAT_0800f1bc + 0x2c),0x3f800000);
        if (cVar8 == '\0') {
          uVar5 = soft_float32_subtract(0x40000000,*(undefined4 *)(DAT_0800f1bc + 0x2c));
          *(undefined4 *)(DAT_0800f1bc + 0x2c) = uVar5;
        }
        *calibration_status_code_ptr_0800f1e0 = 3;
        *calibration_step_ptr_0800f1e4 = 7;
        *gpiob_bsrr_addr_0800f1e8 = 0x20;
      }
      *DAT_0800f1c4 = 0;
    }
    break;
  case 7:
    if (*DAT_0800f1ec == '\x06') {
      *calibration_status_code_ptr_0800f1e0 = 5;
      *calibration_step_ptr_0800f1e4 = 8;
      *DAT_0800f1c4 = 0;
      *DAT_0800f1c0 = 0;
      *DAT_0800f1ec = '\0';
    }
    break;
  case 8:
    uVar5 = uint32_to_float32(*(undefined4 *)(DAT_0800f1b8 + 0x24));
    uVar5 = soft_float32_subtract(uVar5,*(undefined4 *)(DAT_0800f1bc + 0x30));
    uVar4 = uint32_to_float32(*DAT_0800f1c0);
    soft_float32_add(uVar4,uVar5);
    uVar6 = float32_to_uint32();
    *DAT_0800f1c0 = uVar6;
    bVar2 = *DAT_0800f1c4 + 1;
    *DAT_0800f1c4 = bVar2;
    cVar8 = 199 < bVar2;
    if (199 < bVar2) {
      uVar5 = uint32_to_float32(*DAT_0800f1c0 / 200);
      uVar5 = soft_float32_multiply(uVar5,*(undefined4 *)(DAT_0800f1f0 + 0x24));
      compare_float32_flags(uVar5,DAT_0800f1f4);
      if (cVar8 == '\0') {
        uVar5 = uint32_to_float32(*DAT_0800f1c0 / 200);
        uVar5 = soft_float32_multiply(uVar5,*(undefined4 *)(DAT_0800f1f0 + 0x24));
        compare_float32_reversed_flags(uVar5,DAT_0800f1f8);
        if (cVar8 == '\0') {
          uVar5 = uint32_to_float32(*DAT_0800f1c0 / 200);
          uVar5 = soft_float32_divide(DAT_0800f1fc,uVar5);
          *(undefined4 *)(DAT_0800f1bc + 0x24) = uVar5;
          *calibration_status_code_ptr_0800f1e0 = 6;
          *calibration_step_ptr_0800f1e4 = 0xe;
          *DAT_0800f1c4 = 0;
          stop_charger_output_and_clear_mode();
          return;
        }
      }
      *calibration_status_code_ptr_0800f1e0 = 0x12;
      *calibration_step_ptr_0800f1e4 = 0x12;
      *DAT_0800f1c4 = 0;
      stop_charger_output_and_clear_mode();
    }
    break;
  case 0xe:
    *(undefined4 *)(DAT_0800f1bc + 0x38) = 0;
    for (uVar6 = 0; uVar6 < 0xe; uVar6 = uVar6 + 1 & 0xff) {
      uVar5 = soft_float32_add(*(undefined4 *)(DAT_0800f1bc + 0x38),
                           *(undefined4 *)(DAT_0800f1bc + uVar6 * 4));
      *(undefined4 *)(DAT_0800f1bc + 0x38) = uVar5;
    }
    uVar9 = float32_to_float64(*(undefined4 *)(DAT_0800f1bc + 0x38));
    soft_float64_add((int)uVar9,(int)((ulonglong)uVar9 >> 0x20),DAT_0800f200,DAT_0800f204);
    uVar5 = float64_to_float32();
    iVar3 = DAT_0800f1bc;
    *(undefined4 *)(DAT_0800f1bc + 0x38) = uVar5;
    copy_memory_bytes(local_58,iVar3,0x38);
    write_factory_calibration_record();
    load_factory_calibration_table(0xe);
    cVar8 = '\0';
    for (uVar6 = 0; cVar7 = uVar6 == 0xe, uVar6 < 0xe; uVar6 = uVar6 + 1 & 0xff) {
      compare_float32_reversed_flags(local_58[uVar6],*(undefined4 *)(DAT_0800f1bc + uVar6 * 4));
      if (cVar7 == '\0') {
        cVar8 = cVar8 + '\x01';
      }
    }
    if (cVar8 == '\0') {
      write_active_calibration_record();
      load_calibration_table(0xe);
      cVar8 = '\0';
      for (uVar6 = 0; cVar7 = uVar6 == 0xe, uVar6 < 0xe; uVar6 = uVar6 + 1 & 0xff) {
        compare_float32_reversed_flags(local_58[uVar6],*(undefined4 *)(DAT_0800f1bc + uVar6 * 4));
        if (cVar7 == '\0') {
          cVar8 = cVar8 + '\x01';
        }
      }
    }
    if (cVar8 == '\0') {
      *calibration_step_ptr_0800f1e4 = 0xf;
      *calibration_status_code_ptr_0800f1e0 = 8;
    }
    else {
      *calibration_step_ptr_0800f1e4 = 0xf;
      *calibration_status_code_ptr_0800f1e0 = 0x11;
      *calibration_save_verify_failed_flag_ptr_0800f208 = '\x01';
    }
    break;
  case 0xf:
    *calibration_mode_ptr_0800f20c = 0;
    stop_charger_output_and_clear_mode();
    if (*calibration_save_verify_failed_flag_ptr_0800f208 != '\0') {
      *calibration_save_verify_failed_flag_ptr_0800f208 = '\0';
    }
  }
  return;
}

/* 0x08029B78 - Accumulate ADC samples and persist the selected voltage calibration. */
void step_voltage_calibration(void)

{
  byte *pbVar1;
  char cVar2;
  int iVar3;
  undefined4 uVar4;
  undefined4 uVar5;
  uint uVar6;
  char cVar7;
  undefined8 uVar8;
  undefined4 local_58 [15];

  cVar2 = *calibration_step_ptr_08029d58;
  if (cVar2 == '\0') {
    *gpiob_brr_addr_08029d5c = 0x20;
    iVar3 = qualify_calibration_voltage_inputs(0);
    if (iVar3 == 1) {
      *DAT_08029d60 = 0;
      for (uVar6 = 0; uVar6 < 10; uVar6 = uVar6 + 1 & 0xff) {
        *(undefined4 *)(DAT_08029d64 + uVar6 * 4) = 0;
      }
      *calibration_step_ptr_08029d58 = '\x01';
    }
    stop_charger_output_and_clear_mode();
  }
  else if (cVar2 == '\x01') {
    gpiob_brr_addr_08029d5c[-1] = 0x20;
    for (uVar6 = 0; uVar6 < 9; uVar6 = uVar6 + 1 & 0xff) {
      *(int *)(DAT_08029d64 + uVar6 * 4) =
           *(int *)(DAT_08029d64 + uVar6 * 4) + *(int *)(DAT_08029d68 + uVar6 * 4);
    }
    *(int *)(DAT_08029d64 + 0x24) = *(int *)(DAT_08029d64 + 0x24) + *(int *)(DAT_08029d68 + 0x24);
    pbVar1 = DAT_08029d60;
    *DAT_08029d60 = *DAT_08029d60 + 1;
    if (199 < *pbVar1) {
      if (*(char *)(DAT_08029d6c + 0xa7) == '\0') {
        for (uVar6 = 0; uVar6 < 6; uVar6 = uVar6 + 1 & 0xff) {
          uVar5 = uint32_to_float32(*(uint *)(DAT_08029d64 + uVar6 * 4) / 200);
          uVar4 = uint32_to_float32(*(undefined2 *)(DAT_08029d70 + uVar6 * 2));
          uVar5 = soft_float32_divide(uVar4,uVar5);
          *(undefined4 *)(DAT_08029d74 + uVar6 * 4) = uVar5;
        }
      }
      else {
        uVar5 = uint32_to_float32(*(uint *)(DAT_08029d64 + 0x1c) / 200);
        uVar4 = uint32_to_float32(*(undefined2 *)(DAT_08029d70 + 0xc));
        uVar5 = soft_float32_divide(uVar4,uVar5);
        *(undefined4 *)(DAT_08029d74 + 0x1c) = uVar5;
      }
      *calibration_status_code_ptr_08029d78 = 1;
      *calibration_step_ptr_08029d58 = '\x0e';
      *DAT_08029d60 = 0;
    }
  }
  else if (cVar2 == '\x0e') {
    *(undefined4 *)(DAT_08029d74 + 0x38) = 0;
    for (uVar6 = 0; uVar6 < 0xe; uVar6 = uVar6 + 1 & 0xff) {
      uVar5 = soft_float32_add(*(undefined4 *)(DAT_08029d74 + 0x38),
                           *(undefined4 *)(DAT_08029d74 + uVar6 * 4));
      *(undefined4 *)(DAT_08029d74 + 0x38) = uVar5;
    }
    uVar8 = float32_to_float64(*(undefined4 *)(DAT_08029d74 + 0x38));
    soft_float64_add((int)uVar8,(int)((ulonglong)uVar8 >> 0x20),DAT_08029d7c,DAT_08029d80);
    uVar5 = float64_to_float32();
    iVar3 = DAT_08029d74;
    *(undefined4 *)(DAT_08029d74 + 0x38) = uVar5;
    copy_memory_bytes(local_58,iVar3,0x38);
    write_active_calibration_record();
    load_calibration_table(0xe);
    cVar2 = '\0';
    for (uVar6 = 0; cVar7 = uVar6 == 0xe, uVar6 < 0xe; uVar6 = uVar6 + 1 & 0xff) {
      compare_float32_reversed_flags(local_58[uVar6],*(undefined4 *)(DAT_08029d74 + uVar6 * 4));
      if (cVar7 == '\0') {
        cVar2 = cVar2 + '\x01';
      }
    }
    if (cVar2 == '\0') {
      *calibration_step_ptr_08029d58 = '\x0f';
      *calibration_status_code_ptr_08029d78 = 8;
    }
    else {
      *calibration_step_ptr_08029d58 = '\x0f';
      *calibration_status_code_ptr_08029d78 = 0x11;
      *calibration_save_verify_failed_flag_ptr_08029d84 = '\x01';
    }
  }
  else if (cVar2 == '\x0f') {
    *calibration_mode_ptr_08029d88 = 0;
    stop_charger_output_and_clear_mode();
    if (*calibration_save_verify_failed_flag_ptr_08029d84 != '\0') {
      *calibration_save_verify_failed_flag_ptr_08029d84 = '\0';
    }
  }
  return;
}

/* 0x0800E0E4 - Clear shared calibration state and stop the output stage.
 * Mode selects idle (0), factory calibration (1) or voltage calibration (2).
 * The status code is displayed to the user. The step selects the next state.
 * The save-verification flag is set on coefficient readback mismatch and
 * cleared by terminal cleanup or when leaving calibration. */
void reset_calibration_state_and_stop_output(void)

{
  *calibration_mode_ptr_0800e100 = 0;
  *calibration_status_code_ptr_0800e104 = 0;
  *calibration_step_ptr_0800e108 = 0;
  *calibration_save_verify_failed_flag_ptr_0800e10c = 0;
  stop_charger_output_and_clear_mode();
  return;
}

/* 0x0801BE14 - Load and validate the factory record from 0x0807F800 into the live table.
 * Read 60 bytes. Validate the stored check value (float sum of 14 coefficients
 * plus 8.888888, rounded to float) and an erased-byte heuristic. On failure,
 * copy the 14 built-in coefficients from 0x08040818.
 * The Thumb comparison uses condition flags, which Ghidra renders as stale cVar5. */
void load_factory_calibration_table(uint param_1)

{
  int iVar1;
  uint uVar2;
  undefined4 uVar3;
  uint uVar4;
  char cVar5;
  undefined8 uVar6;

  iVar1 = adc_calibration_table_addr_0801be9c;
  uVar3 = 0;
  uVar4 = 0;
  copy_flash_halfwords(adc_calibration_table_addr_0801be9c,factory_calibration_flash_addr_0801bea0,0x3c);
  for (uVar2 = 0; cVar5 = uVar2 == param_1, (int)uVar2 < (int)param_1; uVar2 = uVar2 + 1 & 0xff) {
    uVar3 = soft_float32_add(uVar3,*(undefined4 *)(adc_calibration_table_addr_0801be9c + uVar2 * 4));
    if (*(char *)(iVar1 + uVar2) == -1) {
      uVar4 = uVar4 + 1 & 0xff;
    }
  }
  uVar6 = float32_to_float64(uVar3);
  soft_float64_add((int)uVar6,(int)((ulonglong)uVar6 >> 0x20),DAT_0801bea4,DAT_0801bea8);
  uVar3 = float64_to_float32();
  compare_float32_reversed_flags(*(undefined4 *)(adc_calibration_table_addr_0801be9c + param_1 * 4),uVar3);
  if ((cVar5 == '\0') || ((int)param_1 / 2 <= (int)uVar4)) {
    copy_memory_bytes(adc_calibration_table_addr_0801be9c,built_in_adc_calibration_defaults_addr_0801beac,param_1 << 2);
  }
  return;
}

/* Load and validate the active record at 0x0807FC00 into the live table.
 * Uses the same 60-byte record and fallback checks as the factory reader. */
void load_calibration_table(uint param_1)

{
  int iVar1;
  uint uVar2;
  undefined4 uVar3;
  uint uVar4;
  char cVar5;
  undefined8 uVar6;

  iVar1 = adc_calibration_table_addr_0801c0c8;
  uVar3 = 0;
  uVar4 = 0;
  copy_flash_halfwords(adc_calibration_table_addr_0801c0c8,active_calibration_flash_addr_0801c0cc,0x3c);
  for (uVar2 = 0; cVar5 = uVar2 == param_1, (int)uVar2 < (int)param_1; uVar2 = uVar2 + 1 & 0xff) {
    uVar3 = soft_float32_add(uVar3,*(undefined4 *)(adc_calibration_table_addr_0801c0c8 + uVar2 * 4));
    if (*(char *)(iVar1 + uVar2) == -1) {
      uVar4 = uVar4 + 1 & 0xff;
    }
  }
  uVar6 = float32_to_float64(uVar3);
  soft_float64_add((int)uVar6,(int)((ulonglong)uVar6 >> 0x20),DAT_0801c0d0,DAT_0801c0d4);
  uVar3 = float64_to_float32();
  compare_float32_reversed_flags(*(undefined4 *)(adc_calibration_table_addr_0801c0c8 + param_1 * 4),uVar3);
  if ((cVar5 == '\0') || ((int)param_1 / 2 <= (int)uVar4)) {
    copy_memory_bytes(adc_calibration_table_addr_0801c0c8,built_in_adc_calibration_defaults_addr_0801c0d8,param_1 << 2);
  }
  return;
}

/* 0x080238BC - Write the factory calibration record at 0x0807F800.
 * The write count is 0x3C halfwords (120 bytes), twice the size of the
 * 60-byte coefficient record read back by load_factory_calibration_table. */
void write_factory_calibration_record(void)

{
  undefined1 uVar1;

  uVar1 = write_internal_flash_halfwords(adc_calibration_table_addr_080238d4,factory_calibration_flash_addr_080238d0,0x3c);
  *calibration_flash_write_status_ptr_080238d8 = uVar1;
  return;
}

/* 0x08023994 - Save the live calibration table to the active record at 0x0807FC00.
 * Write 30 halfwords (60 bytes): 14 floats and their check value. */
void write_active_calibration_record(void)

{
  undefined1 uVar1;

  uVar1 = write_internal_flash_halfwords(adc_calibration_table_addr_080239ac,active_calibration_flash_addr_080239a8,0x1e);
  *calibration_flash_write_status_ptr_080239b0 = uVar1;
  return;
}

/* 0x0801C0DC - Qualify calibration voltages before collecting reference samples.
 * Require 101 consecutive passes. Track cell, output and input range failures
 * separately. At 100 failures of one type, publish calibration code 10, 11 or
 * 12 respectively, clear the active calibration mode and reset the counters. */
bool qualify_calibration_voltage_inputs(undefined4 param_1)

{
  byte bVar1;
  int iVar2;

  iVar2 = check_calibration_voltage_ranges(param_1);
  if (iVar2 == 1) {
    *DAT_0801c1b4 = *DAT_0801c1b4 + 1;
  }
  else if (iVar2 == 2) {
    *DAT_0801c1b8 = *DAT_0801c1b8 + 1;
  }
  else if (iVar2 == 3) {
    *DAT_0801c1bc = *DAT_0801c1bc + 1;
  }
  if (iVar2 == 0) {
    *calibration_consecutive_pass_count_ptr_0801c1c0 = *calibration_consecutive_pass_count_ptr_0801c1c0 + 1;
  }
  else {
    *calibration_consecutive_pass_count_ptr_0801c1c0 = 0;
    if (*DAT_0801c1b4 < 100) {
      if (*DAT_0801c1b8 < 100) {
        if (99 < *DAT_0801c1bc) {
          *calibration_status_code_ptr_0801c1c4 = 0xc;
          *calibration_mode_ptr_0801c1c8 = 0;
          *DAT_0801c1b4 = 0;
          *DAT_0801c1b8 = 0;
          *DAT_0801c1bc = 0;
        }
      }
      else {
        *calibration_status_code_ptr_0801c1c4 = 0xb;
        *calibration_mode_ptr_0801c1c8 = 0;
        *DAT_0801c1b4 = 0;
        *DAT_0801c1b8 = 0;
        *DAT_0801c1bc = 0;
      }
    }
    else {
      *calibration_status_code_ptr_0801c1c4 = 10;
      *calibration_mode_ptr_0801c1c8 = 0;
      *DAT_0801c1b4 = 0;
      *DAT_0801c1b8 = 0;
      *DAT_0801c1bc = 0;
    }
  }
  bVar1 = *calibration_consecutive_pass_count_ptr_0801c1c0;
  if (100 < bVar1) {
    *DAT_0801c1b4 = 0;
    *DAT_0801c1b8 = 0;
    *DAT_0801c1bc = 0;
  }
  return 100 < bVar1;
}

/* 0x0800E7E4 - Check calibration voltage ranges using scaled ADC readings.
 * Factory mode checks input (18-22 V, code 3) and output (20-27.2 V, code 2).
 * Voltage calibration in pack mode checks output against the wider 2-27.2 V range.
 * Cell mode checks all six cell readings (3.2-5.2 V, code 1). Return 0 on pass.
 * The Thumb float compares set flags used by the following branches. Ghidra
 * expresses several of those branches using stale cVar3 assignments. */
undefined4 check_calibration_voltage_ranges(int param_1)

{
  undefined4 uVar1;
  uint uVar2;
  char cVar3;

  cVar3 = param_1 != 0;
  if (param_1 == 1) {
    uVar1 = uint32_to_float32(*(undefined4 *)(scaled_adc1_samples_addr_0800e920 + 0x18));
    uVar1 = soft_float32_multiply(uVar1,*(undefined4 *)(factory_adc_scale_table_addr_0800e924 + 0x18));
    compare_float32_flags(uVar1,DAT_0800e928);
    if (cVar3 == '\0') {
      return 3;
    }
    uVar1 = uint32_to_float32(*(undefined4 *)(scaled_adc1_samples_addr_0800e920 + 0x18));
    uVar1 = soft_float32_multiply(uVar1,*(undefined4 *)(factory_adc_scale_table_addr_0800e924 + 0x18));
    compare_float32_reversed_flags(uVar1,DAT_0800e92c);
    if (cVar3 == '\0') {
      return 3;
    }
  }
  cVar3 = param_1 != 0;
  if (param_1 == 1) {
    uVar1 = uint32_to_float32(*(undefined4 *)(scaled_adc1_samples_addr_0800e920 + 0x1c));
    uVar1 = soft_float32_multiply(uVar1,*(undefined4 *)(factory_adc_scale_table_addr_0800e924 + 0x1c));
    compare_float32_flags(uVar1,DAT_0800e930);
    if (cVar3 == '\0') {
      return 2;
    }
    uVar1 = uint32_to_float32(*(undefined4 *)(scaled_adc1_samples_addr_0800e920 + 0x1c));
    uVar1 = soft_float32_multiply(uVar1,*(undefined4 *)(factory_adc_scale_table_addr_0800e924 + 0x1c));
    compare_float32_reversed_flags(uVar1,DAT_0800e934);
    if (cVar3 == '\0') {
      return 2;
    }
  }
  if ((param_1 == 0) &&
     (cVar3 = *(char *)(DAT_0800e938 + 0xa7) != '\0', *(char *)(DAT_0800e938 + 0xa7) == '\x01')) {
    uVar1 = uint32_to_float32(*(undefined4 *)(scaled_adc1_samples_addr_0800e920 + 0x1c));
    uVar1 = soft_float32_multiply(uVar1,*(undefined4 *)(factory_adc_scale_table_addr_0800e924 + 0x1c));
    compare_float32_flags(uVar1,DAT_0800e930);
    if (cVar3 != '\0') {
      uVar1 = uint32_to_float32(*(undefined4 *)(scaled_adc1_samples_addr_0800e920 + 0x1c));
      uVar1 = soft_float32_multiply(uVar1,*(undefined4 *)(factory_adc_scale_table_addr_0800e924 + 0x1c));
      compare_float32_reversed_flags(uVar1,DAT_0800e93c);
      if (cVar3 != '\0') goto LAB_0800e8c0;
    }
    uVar1 = 2;
  }
  else {
LAB_0800e8c0:
    if (*(char *)(DAT_0800e938 + 0xa7) == '\0') {
      for (uVar2 = 0; cVar3 = 5 < uVar2, uVar2 < 6; uVar2 = uVar2 + 1 & 0xff) {
        uVar1 = uint32_to_float32(*(undefined4 *)(scaled_adc1_samples_addr_0800e920 + uVar2 * 4));
        uVar1 = soft_float32_multiply(uVar1,*(undefined4 *)(factory_adc_scale_table_addr_0800e924 + uVar2 * 4));
        compare_float32_flags(uVar1,DAT_0800e940);
        if (cVar3 == '\0') {
          return 1;
        }
        uVar1 = uint32_to_float32(*(undefined4 *)(scaled_adc1_samples_addr_0800e920 + uVar2 * 4));
        uVar1 = soft_float32_multiply(uVar1,*(undefined4 *)(factory_adc_scale_table_addr_0800e924 + uVar2 * 4));
        compare_float32_reversed_flags(uVar1,DAT_0800e944);
        if (cVar3 == '\0') {
          return 1;
        }
      }
    }
    uVar1 = 0;
  }
  return uVar1;
}

/* 0x08025A0C - Handle reference edits and the footer actions on voltage Calibration screen 10. */
undefined4 handle_voltage_calibration_keys(void)

{
  byte *pbVar1;
  int iVar2;
  undefined4 uVar3;
  
  iVar2 = DAT_08025d74;
  pbVar1 = DAT_08025d70;
  if ((*DAT_08025d60 == '\n') && (*DAT_08025d64 != '\0')) {
    if (*(char *)(DAT_08025d68 + 0xa7) == '\0') {
      switch(*DAT_08025d64) {
      case '\x02':
        if ((*calibration_edit_active_ptr_08025d6c == '\x01') && (*DAT_08025d70 < 6)) {
          if (*(short *)(DAT_08025d74 + (uint)*DAT_08025d70 * 2) == 0) {
            *(undefined2 *)(DAT_08025d74 + (uint)*DAT_08025d70 * 2) = 0x10cc;
          }
          else {
            *(short *)(DAT_08025d74 + (uint)*DAT_08025d70 * 2) =
                 *(short *)(DAT_08025d74 + (uint)*DAT_08025d70 * 2) + -1;
          }
        }
        break;
      case '\x03':
        if (*calibration_edit_active_ptr_08025d6c == '\0') {
          *DAT_08025d70 = *DAT_08025d70 + 1;
          if (7 < *pbVar1) {
            *pbVar1 = 0;
          }
        }
        else if ((*DAT_08025d70 < 6) &&
                (*(short *)(DAT_08025d74 + (uint)*DAT_08025d70 * 2) =
                      *(short *)(DAT_08025d74 + (uint)*DAT_08025d70 * 2) + 1,
                0x10cc < *(ushort *)(iVar2 + (uint)*DAT_08025d70 * 2))) {
          *(undefined2 *)(DAT_08025d74 + (uint)*DAT_08025d70 * 2) = 0;
        }
        break;
      case '\x04':
        if (*DAT_08025d70 < 6) {
          *calibration_edit_active_ptr_08025d6c = *calibration_edit_active_ptr_08025d6c == '\0';
        }
        else if (*DAT_08025d70 == 7) {
          (**(code **)(DAT_08025d7c + 0x1c))();
          *DAT_08025d60 = '\x02';
          if (*(char *)(DAT_08025d7c + 0xb) != '\x02') {
            *(undefined1 *)(DAT_08025d7c + 0xb) = 2;
          }
          reset_calibration_state_and_stop_output();
        }
        break;
      case '\x05':
        if ((*calibration_edit_active_ptr_08025d6c == '\x01') && (*DAT_08025d70 < 6)) {
          if (*(short *)(DAT_08025d74 + (uint)*DAT_08025d70 * 2) == 0) {
            *(undefined2 *)(DAT_08025d74 + (uint)*DAT_08025d70 * 2) = 0x10cc;
          }
          else {
            *(short *)(DAT_08025d74 + (uint)*DAT_08025d70 * 2) =
                 *(short *)(DAT_08025d74 + (uint)*DAT_08025d70 * 2) + -1;
          }
          *keypad_hold_rearm_request_ptr_08025d78 = 1;
        }
        break;
      case '\x06':
        if ((*calibration_edit_active_ptr_08025d6c == '\x01') && (*DAT_08025d70 < 6)) {
          *(short *)(DAT_08025d74 + (uint)*DAT_08025d70 * 2) =
               *(short *)(DAT_08025d74 + (uint)*DAT_08025d70 * 2) + 1;
          if (0x10cc < *(ushort *)(iVar2 + (uint)*DAT_08025d70 * 2)) {
            *(undefined2 *)(DAT_08025d74 + (uint)*DAT_08025d70 * 2) = 0;
          }
          *keypad_hold_rearm_request_ptr_08025d78 = 1;
        }
        break;
      case '\a':
        if (*DAT_08025d70 == 6) {
          *calibration_edit_active_ptr_08025d6c = *calibration_edit_active_ptr_08025d6c == '\0';
          *calibration_mode_ptr_08025d80 = 2;
          *calibration_status_code_ptr_08025d84 = 9;
          *calibration_step_ptr_08025d88 = 0;
          stop_charger_output_and_clear_mode();
        }
      }
    }
    else if (*(char *)(DAT_08025d68 + 0xa7) == '\x01') {
      switch(*DAT_08025d64) {
      case '\x02':
        if ((*calibration_edit_active_ptr_08025d6c == '\x01') && (*DAT_08025d70 == 0)) {
          if (*(short *)(DAT_08025d74 + 0xc) == 0) {
            *(undefined2 *)(DAT_08025d74 + 0xc) = 0x64c8;
          }
          else {
            *(short *)(DAT_08025d74 + 0xc) = *(short *)(DAT_08025d74 + 0xc) + -1;
          }
        }
        break;
      case '\x03':
        if (*calibration_edit_active_ptr_08025d6c == '\0') {
          *DAT_08025d70 = *DAT_08025d70 + 1;
          if (2 < *pbVar1) {
            *pbVar1 = 0;
          }
        }
        else if ((*DAT_08025d70 == 0) &&
                (*(short *)(DAT_08025d74 + 0xc) = *(short *)(DAT_08025d74 + 0xc) + 1,
                0x64c8 < *(ushort *)(iVar2 + 0xc))) {
          *(undefined2 *)(DAT_08025d74 + 0xc) = 0;
        }
        break;
      case '\x04':
        if (*DAT_08025d70 == 0) {
          *calibration_edit_active_ptr_08025d6c = *calibration_edit_active_ptr_08025d6c == '\0';
        }
        else if (*DAT_08025d70 == 2) {
          (**(code **)(DAT_08025d7c + 0x1c))();
          *DAT_08025d60 = '\x02';
          if (*(char *)(DAT_08025d7c + 0xb) != '\x02') {
            *(undefined1 *)(DAT_08025d7c + 0xb) = 2;
          }
          reset_calibration_state_and_stop_output();
        }
        break;
      case '\x05':
        if ((*calibration_edit_active_ptr_08025d6c == '\x01') && (*DAT_08025d70 == 0)) {
          if (*(short *)(DAT_08025d74 + 0xc) == 0) {
            *(undefined2 *)(DAT_08025d74 + 0xc) = 0x64c8;
          }
          else {
            *(short *)(DAT_08025d74 + 0xc) = *(short *)(DAT_08025d74 + 0xc) + -2;
          }
          *keypad_hold_rearm_request_ptr_08025d78 = 1;
        }
        break;
      case '\x06':
        if ((*calibration_edit_active_ptr_08025d6c == '\x01') && (*DAT_08025d70 == 0)) {
          *(short *)(DAT_08025d74 + 0xc) = *(short *)(DAT_08025d74 + 0xc) + 2;
          if (0x64c8 < *(ushort *)(iVar2 + 0xc)) {
            *(undefined2 *)(DAT_08025d74 + 0xc) = 0;
          }
          *keypad_hold_rearm_request_ptr_08025d78 = 1;
        }
        break;
      case '\a':
        if (*DAT_08025d70 == 1) {
          *calibration_edit_active_ptr_08025d6c = *calibration_edit_active_ptr_08025d6c == '\0';
          *calibration_mode_ptr_08025d80 = 2;
          *calibration_status_code_ptr_08025d84 = 9;
          *calibration_step_ptr_08025d88 = 0;
          stop_charger_output_and_clear_mode();
        }
      }
    }
    uVar3 = 1;
  }
  else {
    uVar3 = 0;
  }
  return uVar3;
}

/* 0x08024D4C - Show six cell readings, input/output voltage, output current and calibration status. */
undefined8 refresh_calibration_measurements(undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  uint uVar1;
  uint uVar2;
  
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_08024ef8),s_S_02d_C_02d_08024eec,*calibration_step_ptr_08024ee8,*calibration_status_code_ptr_08024ee4,param_1,param_2,
               param_3,param_4);
  uVar1 = (uint)*(ushort *)(DAT_08024efc + 0xe);
  uVar2 = (uint)*(ushort *)(DAT_08024efc + 0xc);
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_08024f00),DAT_08024f04,*(undefined2 *)(DAT_08024efc + 8),
               *(undefined2 *)(DAT_08024efc + 10),uVar2,uVar1,*(undefined2 *)(DAT_08024efc + 0x10),
               *(undefined2 *)(DAT_08024efc + 0x12));
  lv_label_set_text_fmt((lv_obj_t *)(DAT_08024f00[1]),s_Vi__05dmV_Vo__05dmV_08024f0c,**(undefined2 **)(DAT_08024f08 + 8),
               *(undefined2 *)(DAT_08024efc + 0x30));
  lv_label_set_text_fmt((lv_obj_t *)(DAT_08024f00[2]),s_Co__dmA_midC__dmA_08024f24,*(undefined2 *)(DAT_08024efc + 0x3a),
               *(undefined2 *)(DAT_08024efc + 0x34));
  if (((*DAT_08024f38 != *calibration_step_ptr_08024ee8) || (*DAT_08024f3c != *calibration_status_code_ptr_08024ee4)) ||
     (*DAT_08024f40 != *calibration_mode_ptr_08024f44)) {
    if (*calibration_status_code_ptr_08024ee4 < 10) {
      if (*calibration_status_code_ptr_08024ee4 == 8) {
        *(short *)(DAT_08024f4c + 0x20) = (short)DAT_08024f48[1];
        lv_obj_refresh_style((lv_obj_t *)(*_DAT_08024f50));
        lv_label_set_text((lv_obj_t *)(*_DAT_08024f50),str_success_08024f68);
      }
      else if (*calibration_status_code_ptr_08024ee4 == 0x11) {
        *(short *)(DAT_08024f4c + 0x20) = (short)DAT_08024f48[2];
        lv_obj_refresh_style((lv_obj_t *)(*_DAT_08024f50));
        lv_label_set_text((lv_obj_t *)(*_DAT_08024f50),str_fail_08024f74);
      }
      else if (*calibration_mode_ptr_08024f44 == '\x01') {
        *(short *)(DAT_08024f4c + 0x20) = (short)DAT_08024f48[3];
        lv_obj_refresh_style((lv_obj_t *)(*_DAT_08024f50));
        lv_label_set_text((lv_obj_t *)(*_DAT_08024f50),str_calibrating_08024f80);
        lv_label_set_anim_speed((lv_obj_t *)(*_DAT_08024f50),0x32);
      }
      else if (*calibration_mode_ptr_08024f44 == '\0') {
        *(short *)(DAT_08024f4c + 0x20) = (short)DAT_08024f48[4];
        lv_obj_refresh_style((lv_obj_t *)(*_DAT_08024f50));
        lv_label_set_text((lv_obj_t *)(*_DAT_08024f50),str_stop_08024f9c);
      }
    }
    else {
      *(short *)(DAT_08024f4c + 0x20) = (short)*DAT_08024f48;
      lv_obj_refresh_style((lv_obj_t *)(*_DAT_08024f50));
      lv_label_set_text_fmt((lv_obj_t *)(*_DAT_08024f50),s_<ERROR_Code:_C_02d>_08024f53 + 1,*calibration_status_code_ptr_08024ee4);
      lv_label_set_anim_speed((lv_obj_t *)(*_DAT_08024f50),0x32);
    }
    *DAT_08024f3c = *calibration_status_code_ptr_08024ee4;
    *DAT_08024f40 = *calibration_mode_ptr_08024f44;
  }
  *DAT_08024f38 = *calibration_step_ptr_08024ee8;
  return CONCAT44(uVar1,uVar2);
}

/* 0x0800E948 - Handle screen 9 keys. The GPIO keypad reader generates action 10 for the two-button chord that toggles Debug mode. */
void handle_calibration_and_output_debug_input(void)

{
  char *pcVar1;
  byte *pbVar2;

  pbVar2 = output_debug_selected_control_ptr_0800ea50;
  pcVar1 = output_debug_mode_ptr_0800ea44;
  if (*DAT_0800ea3c == '\t') {
    switch(*DAT_0800ea40) {
    case 2:
    case 5:
      if (*output_debug_mode_ptr_0800ea44 == '\x01') {
        decrease_output_debug_setting();
      }
      break;
    case 3:
    case 6:
      if (*output_debug_mode_ptr_0800ea44 == '\x01') {
        increase_output_debug_setting();
      }
      break;
    case 4:
      if (*output_debug_mode_ptr_0800ea44 == '\x01') {
        if ((*DAT_0800ea48 == '\0') && (*DAT_0800ea4c == '\0')) {
          *output_debug_selected_control_ptr_0800ea50 = *output_debug_selected_control_ptr_0800ea50 + 1;
          if (4 < *pbVar2) {
            *pbVar2 = 0;
          }
        }
        else {
          *DAT_0800ea48 = '\0';
          *DAT_0800ea4c = '\0';
        }
      }
      else {
        *calibration_mode_ptr_0800ea54 = 1;
        *calibration_status_code_ptr_0800ea58 = 9;
        *calibration_step_ptr_0800ea5c = 0;
        stop_charger_output_and_clear_mode();
      }
      break;
    case 7:
      (**(code **)(DAT_0800ea60 + 0x1c))();
      *DAT_0800ea3c = '\x01';
      if (*(char *)(DAT_0800ea60 + 0xb) != '\x01') {
        *(undefined1 *)(DAT_0800ea60 + 0xb) = 1;
      }
      reset_calibration_state_and_stop_output();
      break;
    /* Switch Calibrate/Debug. Entering Debug clears PWM and the PB5 enable. */
    case 10:
      *output_debug_mode_ptr_0800ea44 = *output_debug_mode_ptr_0800ea44 == '\0';
      if (*pcVar1 == '\x01') {
        set_output_pwm_period_profile(0);
        stop_charger_output_and_clear_mode();
        *debug_pwm_enabled_flag_ptr_0800ea64 = 0;
        *debug_relay_enabled_flag_ptr_0800ea68 = 0;
      }
    }
  }
  return;
}

/* 0x080132FC - Edit the selected Debug control. Bu writes TIM1 CCR2 and Bo writes TIM1 CCR1. */
void decrease_output_debug_setting(void)

{
  switch(*output_debug_selected_control_ptr_080133a0) {
  case 0:
    if (10 < *debug_bu_ccr2_value_ptr_080133a4) {
      *debug_bu_ccr2_value_ptr_080133a4 = *debug_bu_ccr2_value_ptr_080133a4 - 1;
    }
    *(uint *)(*output_tim1_handle_ptr_080133a8 + 0x38) = (uint)*debug_bu_ccr2_value_ptr_080133a4;
    break;
  case 1:
    if (10 < *debug_bo_ccr1_value_ptr_080133ac) {
      *debug_bo_ccr1_value_ptr_080133ac = *debug_bo_ccr1_value_ptr_080133ac - 1;
    }
    *(uint *)(*output_tim1_handle_ptr_080133a8 + 0x34) = (uint)*debug_bo_ccr1_value_ptr_080133ac;
    break;
  case 2:
    if (3000 < *debug_voltage_setpoint_mv_ptr_080133b0) {
      *debug_voltage_setpoint_mv_ptr_080133b0 = *debug_voltage_setpoint_mv_ptr_080133b0 - 500;
    }
    seed_output_pwm_from_voltage_ratio(*debug_voltage_setpoint_mv_ptr_080133b0,DAT_080133b4,0);
    *debug_bu_ccr2_value_ptr_080133a4 = *output_last_seeded_ccr2_ptr_080133b8;
    *debug_bo_ccr1_value_ptr_080133ac = *output_last_seeded_ccr1_ptr_080133bc;
    break;
  case 3:
    *debug_pwm_enabled_flag_ptr_080133c0 = 0;
    stop_output_pwm_channels();
    break;
  case 4:
    *debug_relay_enabled_flag_ptr_080133c4 = 0;
    *gpiob_brr_addr_080133c8 = 0x20;
  }
  return;
}

/* 0x080133CC - Edit the selected Debug control. PWM starts both complementary pairs and Rel enables PB5. */
void increase_output_debug_setting(void)

{
  switch(*output_debug_selected_control_ptr_08013488) {
  case 0:
    if (*debug_bu_ccr2_value_ptr_0801348c < *DAT_08013490) {
      *debug_bu_ccr2_value_ptr_0801348c = *debug_bu_ccr2_value_ptr_0801348c + 1;
    }
    *(uint *)(*output_tim1_handle_ptr_08013494 + 0x38) = (uint)*debug_bu_ccr2_value_ptr_0801348c;
    break;
  case 1:
    if (*debug_bo_ccr1_value_ptr_08013498 < *DAT_08013490) {
      *debug_bo_ccr1_value_ptr_08013498 = *debug_bo_ccr1_value_ptr_08013498 + 1;
    }
    *(uint *)(*output_tim1_handle_ptr_08013494 + 0x34) = (uint)*debug_bo_ccr1_value_ptr_08013498;
    break;
  case 2:
    if ((*debug_voltage_setpoint_mv_ptr_0801349c < 30000) && (*(ushort *)(DAT_080134a0 + 0x30) < 0x733c)) {
      *debug_voltage_setpoint_mv_ptr_0801349c = *debug_voltage_setpoint_mv_ptr_0801349c + 500;
    }
    seed_output_pwm_from_voltage_ratio(*debug_voltage_setpoint_mv_ptr_0801349c,DAT_080134a0 + 0x54,0);
    *debug_bu_ccr2_value_ptr_0801348c = *output_last_seeded_ccr2_ptr_080134a4;
    *debug_bo_ccr1_value_ptr_08013498 = *output_last_seeded_ccr1_ptr_080134a8;
    break;
  case 3:
    *debug_pwm_enabled_flag_ptr_080134ac = 1;
    start_output_pwm_channels();
    break;
  case 4:
    *debug_relay_enabled_flag_ptr_080134b0 = 1;
    *gpiob_bsrr_addr_080134b4 = 0x20;
  }
  return;
}

#endif
