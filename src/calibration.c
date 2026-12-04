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

#include <string.h>

#include "b6neo_hardware.h"
#include "charge_mgnt.h"
#include "middle/adc.h"
#include "middle/flash_nvm.h"
#include "middle/pwm.h"
#include "misc_io.h"
#include "misc_utils.h"
#include "screens.h"
#include "stm32f1xx_hal_gpio.h"

#define STOCK_FACTORY_CALIBRATION_ADDRESS 0x0807F800u
#define STOCK_ACTIVE_CALIBRATION_ADDRESS 0x0807FC00u

/* Stock RW initializer at 0x200001A0. The 14 coefficients match the fallback at 0x08040818. */
#define STOCK_ADC_COEFFICIENT_BITS \
  { 0x3DD2BD3Cu, 0x3DD2BD3Cu, 0x3DD49518u, 0x3DD49518u, \
    0x3DD182AAu, 0x3DCCCCCDu, 0x3F167A10u, 0x3F0F1412u, \
    0x3DD53261u, 0x3EF9641Fu, 0x3F800000u, 0x3F800000u, \
    0x47000000u, 0x3F800000u }

adc_calibration_record_t adc_calibration_table = {
  .coefficient_bits = STOCK_ADC_COEFFICIENT_BITS,
  .check_bits = 0,
};

/* Recovered RW block at 0x20002D70. The editor refreshes its references on entry. */
voltage_calibration_editor_t voltage_calibration_editor = {
  .reference_mv = {4200, 4200, 4200, 4200, 4200, 4200, 25200},
};

_Static_assert(sizeof(adc_calibration_record_t) == 0x3C, "Stock calibration record size");
_Static_assert(sizeof(float) == sizeof(uint32_t), "Calibration checks require binary32");
_Static_assert(sizeof(voltage_calibration_editor_t) == 16, "Stock calibration editor size");

/* The qualifying check and both sampling flows reuse the count at 0x200001E4.
 * The three range counters occupy 0x200001E5-0x200001E7 in stock RAM. */
typedef struct {
  uint8_t sample_count;
  uint8_t output_range_failure_count;
  uint8_t input_range_failure_count;
  uint8_t cell_range_failure_count;
  uint32_t capture_started_ms; /* 0x200001E8 */
  uint16_t measured_at_8v_mv;    /* 0x200001EC */
  uint16_t measured_at_16v_mv;   /* 0x200001EE */
  uint16_t measured_at_24v_mv;   /* 0x200001F0 */
  uint16_t measured_at_27v_mv;   /* 0x200001F2 */
} calibration_capture_t;

static calibration_capture_t calibration_capture;
static uint32_t last_calibration_service_ms; /* 0x200001F4 */
/* Zero-initialized ADC accumulation buffer at 0x20003620. */
static uint32_t calibration_sample_sums[10];

/* Stock v2.17 decompilation copied here for porting review.
 * Resolve the ADC inputs, output controls, and float comparisons when porting
 * the calibration flow. Both records occupy one erase page, and the stock
 * factory writer passes 120 bytes for a record whose reader uses 60.
 */

/* 0x0800F3C4 - Every five HAL ticks, advance the selected calibration state machine if one is active. */
void service_calibration_5ms(void)

{
  const int32_t elapsed_ms = elapsed_hal_ticks(last_calibration_service_ms);
  if (elapsed_ms >= 5) {
    if (*calibration_mode_ptr_0800f3fc == '\x01') {
      step_factory_calibration();
    }
    else if (*calibration_mode_ptr_0800f3fc == '\x02') {
      step_voltage_calibration();
    }
    last_calibration_service_ms = HAL_GetTick();
  }
  return;
}

/* 0x0800EA6C - Advance the multi-stage ADC and output calibration sequence. */
void step_factory_calibration(void)

{
  byte bVar2;
  int calibration_input_status;
  int32_t capture_elapsed_ms;
  undefined4 uVar4;
  undefined4 uVar5;
  uint uVar6;
  char cVar7;
  char cVar8;
  undefined8 uVar9;
  undefined4 expected_coefficient_bits [ADC_CALIBRATION_COEFFICIENT_COUNT];

  switch(*calibration_step_ptr_0800ee5c) {
  /* Qualify the fixture readings before accumulating the baseline. */
  case 0:
    HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_DISABLE_STATE);
    calibration_input_status = qualify_calibration_voltage_inputs(1);
    if (calibration_input_status == 1) {
      calibration_capture.sample_count = 0;
      for (uVar6 = 0; uVar6 < 10; uVar6 = uVar6 + 1 & 0xff) {
        calibration_sample_sums[uVar6] = 0;
      }
      *calibration_step_ptr_0800ee5c = 1;
    }
    stop_charger_output_and_clear_mode();
  default:
    break;
  case 1:
    HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
    for (uVar6 = 0; uVar6 < 9; uVar6 = uVar6 + 1 & 0xff) {
      calibration_sample_sums[uVar6] =
           calibration_sample_sums[uVar6] + *(int *)(DAT_0800ee6c + uVar6 * 4);
    }
    calibration_sample_sums[9] = calibration_sample_sums[9] + *(int *)(DAT_0800ee6c + 0x24);
    ++calibration_capture.sample_count;
    if (calibration_capture.sample_count >= 200) {
      uVar5 = uint32_to_float32(calibration_sample_sums[7] / 200);
      uVar5 = soft_float32_divide(DAT_0800ee70,uVar5);
      adc_calibration_table.coefficient_bits[ADC_CAL_OUTPUT_VOLTAGE_GAIN] = uVar5;
      uVar5 = uint32_to_float32(calibration_sample_sums[9] / 200);
      adc_calibration_table.coefficient_bits[ADC_CAL_OUTPUT_CURRENT_ZERO] = uVar5;
      uVar5 = uint32_to_float32(calibration_sample_sums[6] / 200);
      uVar5 = soft_float32_divide(DAT_0800ee78,uVar5);
      adc_calibration_table.coefficient_bits[ADC_CAL_INPUT_VOLTAGE_GAIN] = uVar5;
      for (uVar6 = 0; uVar6 < 6; uVar6 = uVar6 + 1 & 0xff) {
        uVar5 = uint32_to_float32(calibration_sample_sums[uVar6] / 200);
        uVar5 = soft_float32_divide(DAT_0800ee7c,uVar5);
        adc_calibration_table.coefficient_bits[uVar6] = uVar5;
      }
      *calibration_status_code_ptr_0800ee80 = 1;
      *calibration_step_ptr_0800ee5c = 2;
      calibration_capture.sample_count = 0;
    }
    break;
  case 2:
    if ((*(ushort *)(DAT_0800ee84 + 0x30) <= 5000) && (keypad_action == B6NEO_KEY_PA10_HOLD)) {
      *calibration_status_code_ptr_0800ee80 = 2;
      *calibration_step_ptr_0800ee5c = 3;
      seed_output_pwm_from_voltage_ratio(8000,DAT_0800ee84 + 0x54,0);
      start_output_pwm_channels();
      HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_DISABLE_STATE);
      calibration_capture.capture_started_ms = HAL_GetTick();
      calibration_sample_sums[6] = 0;
    }
    break;
  /* Measure the settled output at successive PWM voltage targets. */
  case 3:
    capture_elapsed_ms = elapsed_hal_ticks(calibration_capture.capture_started_ms);
    if (((capture_elapsed_ms >= 100) && (6000 < *(ushort *)(DAT_0800ee84 + 0x30))) &&
       (*(ushort *)(DAT_0800ee84 + 0x30) < 10000)) {
      uVar5 = uint32_to_float32(*(undefined4 *)(DAT_0800ee6c + 0x1c));
      uVar5 = soft_float32_multiply(uVar5,adc_calibration_table.coefficient_bits[ADC_CAL_OUTPUT_VOLTAGE_GAIN]);
      uVar4 = uint32_to_float32(calibration_sample_sums[6]);
      soft_float32_add(uVar4,uVar5);
      uVar5 = float32_to_uint32();
      calibration_sample_sums[6] = uVar5;
      calibration_capture.sample_count = calibration_capture.sample_count + 1;
    }
    capture_elapsed_ms = elapsed_hal_ticks(calibration_capture.capture_started_ms);
    if (capture_elapsed_ms >= 1000) {
      if (calibration_capture.sample_count <= 20) {
        *calibration_status_code_ptr_0800ee80 = 0xf;
        *calibration_step_ptr_0800ee5c = 0xf;
      }
      else {
        calibration_capture.measured_at_8v_mv = (short)(calibration_sample_sums[6] / (uint)calibration_capture.sample_count);
        calibration_sample_sums[6] = 0;
        *calibration_status_code_ptr_0800ee80 = 3;
        *calibration_step_ptr_0800ee5c = 4;
        seed_output_pwm_from_voltage_ratio(16000,DAT_0800ee84 + 0x54,0);
        start_output_pwm_channels();
        calibration_capture.capture_started_ms = HAL_GetTick();
      }
      calibration_capture.sample_count = 0;
    }
    break;
  case 4:
    capture_elapsed_ms = elapsed_hal_ticks(calibration_capture.capture_started_ms);
    if (((capture_elapsed_ms >= 100) && (14000 < *(ushort *)(DAT_0800ee84 + 0x30))) &&
       (*(ushort *)(DAT_0800ee84 + 0x30) < 18000)) {
      uVar5 = uint32_to_float32(*(undefined4 *)(DAT_0800ee6c + 0x1c));
      uVar5 = soft_float32_multiply(uVar5,adc_calibration_table.coefficient_bits[ADC_CAL_OUTPUT_VOLTAGE_GAIN]);
      uVar4 = uint32_to_float32(calibration_sample_sums[6]);
      soft_float32_add(uVar4,uVar5);
      uVar5 = float32_to_uint32();
      calibration_sample_sums[6] = uVar5;
      calibration_capture.sample_count = calibration_capture.sample_count + 1;
    }
    capture_elapsed_ms = elapsed_hal_ticks(calibration_capture.capture_started_ms);
    if (capture_elapsed_ms >= 1000) {
      if (calibration_capture.sample_count <= 20) {
        *calibration_status_code_ptr_0800ee80 = 0x10;
        *calibration_step_ptr_0800ee5c = 0xf;
      }
      else {
        calibration_capture.measured_at_16v_mv = (short)(calibration_sample_sums[6] / (uint)calibration_capture.sample_count);
        calibration_sample_sums[6] = 0;
        *calibration_status_code_ptr_0800ee80 = 3;
        *calibration_step_ptr_0800ee5c = 5;
        seed_output_pwm_from_voltage_ratio(24000,DAT_0800ee84 + 0x54,0);
        start_output_pwm_channels();
        calibration_capture.capture_started_ms = HAL_GetTick();
      }
      calibration_capture.sample_count = 0;
    }
    break;
  case 5:
    capture_elapsed_ms = elapsed_hal_ticks(calibration_capture.capture_started_ms);
    if (((capture_elapsed_ms >= 100) && (22000 < *(ushort *)(DAT_0800ee84 + 0x30))) &&
       (*(ushort *)(DAT_0800ee84 + 0x30) < 26000)) {
      uVar5 = uint32_to_float32(*(undefined4 *)(DAT_0800ee6c + 0x1c));
      uVar5 = soft_float32_multiply(uVar5,adc_calibration_table.coefficient_bits[ADC_CAL_OUTPUT_VOLTAGE_GAIN]);
      uVar4 = uint32_to_float32(calibration_sample_sums[6]);
      soft_float32_add(uVar4,uVar5);
      uVar5 = float32_to_uint32();
      calibration_sample_sums[6] = uVar5;
      calibration_capture.sample_count = calibration_capture.sample_count + 1;
    }
    capture_elapsed_ms = elapsed_hal_ticks(calibration_capture.capture_started_ms);
    if (capture_elapsed_ms >= 1000) {
      if (calibration_capture.sample_count <= 20) {
        *calibration_status_code_ptr_0800ee80 = 0xf;
        *calibration_step_ptr_0800ee5c = 0xf;
      }
      else {
        calibration_capture.measured_at_24v_mv = (short)(calibration_sample_sums[6] / (uint)calibration_capture.sample_count);
        calibration_sample_sums[6] = 0;
        *calibration_status_code_ptr_0800ee80 = 3;
        *calibration_step_ptr_0800ee5c = 6;
        seed_output_pwm_from_voltage_ratio(27000,DAT_0800ee84 + 0x54,0);
        start_output_pwm_channels();
        calibration_capture.capture_started_ms = HAL_GetTick();
      }
      calibration_capture.sample_count = 0;
    }
    break;
  case 6:
    capture_elapsed_ms = elapsed_hal_ticks(calibration_capture.capture_started_ms);
    if (((capture_elapsed_ms >= 100) && (25000 < *(ushort *)(DAT_0800f1b4 + 0x30))) &&
       (*(ushort *)(DAT_0800f1b4 + 0x30) < 29000)) {
      uVar5 = uint32_to_float32(*(undefined4 *)(DAT_0800f1b8 + 0x1c));
      uVar5 = soft_float32_multiply(uVar5,adc_calibration_table.coefficient_bits[ADC_CAL_OUTPUT_VOLTAGE_GAIN]);
      uVar4 = uint32_to_float32(calibration_sample_sums[6]);
      soft_float32_add(uVar4,uVar5);
      uVar6 = float32_to_uint32();
      calibration_sample_sums[6] = uVar6;
      calibration_capture.sample_count = calibration_capture.sample_count + 1;
    }
    capture_elapsed_ms = elapsed_hal_ticks(calibration_capture.capture_started_ms);
    if (capture_elapsed_ms >= 1000) {
      if (calibration_capture.sample_count <= 20) {
        *calibration_status_code_ptr_0800f1e0 = 0x10;
        *calibration_step_ptr_0800f1e4 = 0xf;
      }
      else {
        calibration_capture.measured_at_27v_mv = (ushort)(calibration_sample_sums[6] / (uint)calibration_capture.sample_count);
        calibration_sample_sums[6] = 0;
        uVar5 = int32_to_float32((uint)calibration_capture.measured_at_16v_mv - (uint)calibration_capture.measured_at_8v_mv);
        uVar5 = soft_float32_divide(uVar5,DAT_0800f1d4);
        adc_calibration_table.coefficient_bits[10] = uVar5;
        cVar8 = (uint)calibration_capture.measured_at_24v_mv <= (uint)calibration_capture.measured_at_27v_mv;
        uVar5 = int32_to_float32((uint)calibration_capture.measured_at_27v_mv - (uint)calibration_capture.measured_at_24v_mv);
        uVar5 = soft_float32_divide(uVar5,DAT_0800f1dc);
            adc_calibration_table.coefficient_bits[11] = uVar5;
        compare_float32_reversed_flags(adc_calibration_table.coefficient_bits[10],0x3f800000);
        if (cVar8 == '\0') {
          uVar5 = soft_float32_subtract(0x40000000,adc_calibration_table.coefficient_bits[10]);
          adc_calibration_table.coefficient_bits[10] = uVar5;
        }
        compare_float32_reversed_flags(adc_calibration_table.coefficient_bits[11],0x3f800000);
        if (cVar8 == '\0') {
          uVar5 = soft_float32_subtract(0x40000000,adc_calibration_table.coefficient_bits[11]);
          adc_calibration_table.coefficient_bits[11] = uVar5;
        }
        *calibration_status_code_ptr_0800f1e0 = 3;
        *calibration_step_ptr_0800f1e4 = 7;
        HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
      }
      calibration_capture.sample_count = 0;
    }
    break;
  case 7:
    if (keypad_action == B6NEO_KEY_PA10_HOLD) {
      *calibration_status_code_ptr_0800f1e0 = 5;
      *calibration_step_ptr_0800f1e4 = 8;
      calibration_capture.sample_count = 0;
      calibration_sample_sums[0] = 0;
      keypad_action = B6NEO_KEY_NONE;
    }
    break;
  case 8:
    uVar5 = uint32_to_float32(*(undefined4 *)(DAT_0800f1b8 + 0x24));
    uVar5 = soft_float32_subtract(uVar5,adc_calibration_table.coefficient_bits[ADC_CAL_OUTPUT_CURRENT_ZERO]);
    uVar4 = uint32_to_float32(calibration_sample_sums[0]);
    soft_float32_add(uVar4,uVar5);
    uVar6 = float32_to_uint32();
    calibration_sample_sums[0] = uVar6;
    bVar2 = calibration_capture.sample_count + 1;
    calibration_capture.sample_count = bVar2;
    cVar8 = bVar2 >= 200;
    if (bVar2 >= 200) {
      uVar5 = uint32_to_float32(calibration_sample_sums[0] / 200);
      uVar5 = soft_float32_multiply(uVar5,*(undefined4 *)(DAT_0800f1f0 + 0x24));
      compare_float32_flags(uVar5,DAT_0800f1f4);
      if (cVar8 == '\0') {
        uVar5 = uint32_to_float32(calibration_sample_sums[0] / 200);
        uVar5 = soft_float32_multiply(uVar5,*(undefined4 *)(DAT_0800f1f0 + 0x24));
        compare_float32_reversed_flags(uVar5,DAT_0800f1f8);
        if (cVar8 == '\0') {
          uVar5 = uint32_to_float32(calibration_sample_sums[0] / 200);
          uVar5 = soft_float32_divide(DAT_0800f1fc,uVar5);
          adc_calibration_table.coefficient_bits[ADC_CAL_OUTPUT_CURRENT_GAIN] = uVar5;
          *calibration_status_code_ptr_0800f1e0 = 6;
          *calibration_step_ptr_0800f1e4 = 0xe;
          calibration_capture.sample_count = 0;
          stop_charger_output_and_clear_mode();
          return;
        }
      }
      *calibration_status_code_ptr_0800f1e0 = 0x12;
      *calibration_step_ptr_0800f1e4 = 0x12;
      calibration_capture.sample_count = 0;
      stop_charger_output_and_clear_mode();
    }
    break;
  /* Save coefficients and compare both flash records with the captured values. */
  case 0xe:
    adc_calibration_table.check_bits = 0;
    for (uVar6 = 0; uVar6 < 0xe; uVar6 = uVar6 + 1 & 0xff) {
      uVar5 = soft_float32_add(adc_calibration_table.check_bits,
                           adc_calibration_table.coefficient_bits[uVar6]);
      adc_calibration_table.check_bits = uVar5;
    }
    uVar9 = float32_to_float64(adc_calibration_table.check_bits);
    soft_float64_add((int)uVar9,(int)((ulonglong)uVar9 >> 0x20),DAT_0800f200,DAT_0800f204);
    uVar5 = float64_to_float32();
    adc_calibration_table.check_bits = uVar5;
    memcpy(expected_coefficient_bits, adc_calibration_table.coefficient_bits, sizeof(adc_calibration_table.coefficient_bits));
    write_factory_calibration_record();
    load_factory_calibration_table(0xe);
    cVar8 = '\0';
    for (uVar6 = 0; cVar7 = uVar6 == 0xe, uVar6 < 0xe; uVar6 = uVar6 + 1 & 0xff) {
      compare_float32_reversed_flags(expected_coefficient_bits[uVar6],adc_calibration_table.coefficient_bits[uVar6]);
      if (cVar7 == '\0') {
        cVar8 = cVar8 + '\x01';
      }
    }
    if (cVar8 == '\0') {
      write_active_calibration_record();
      load_calibration_table(0xe);
      cVar8 = '\0';
      for (uVar6 = 0; cVar7 = uVar6 == 0xe, uVar6 < 0xe; uVar6 = uVar6 + 1 & 0xff) {
        compare_float32_reversed_flags(expected_coefficient_bits[uVar6],adc_calibration_table.coefficient_bits[uVar6]);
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
    HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_DISABLE_STATE);
    iVar3 = qualify_calibration_voltage_inputs(0);
    if (iVar3 == 1) {
      calibration_capture.sample_count = 0;
      for (uVar6 = 0; uVar6 < 10; uVar6 = uVar6 + 1 & 0xff) {
        calibration_sample_sums[uVar6] = 0;
      }
      *calibration_step_ptr_08029d58 = '\x01';
    }
    stop_charger_output_and_clear_mode();
  }
  else if (cVar2 == '\x01') {
    HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
    for (uVar6 = 0; uVar6 < 9; uVar6 = uVar6 + 1 & 0xff) {
      calibration_sample_sums[uVar6] =
           calibration_sample_sums[uVar6] + *(int *)(DAT_08029d68 + uVar6 * 4);
    }
    calibration_sample_sums[9] = calibration_sample_sums[9] + *(int *)(DAT_08029d68 + 0x24);
    ++calibration_capture.sample_count;
    if (calibration_capture.sample_count >= 200) {
      if (stock_charger_runtime->voltage_calibration_mode == VOLTAGE_CALIBRATION_CELLS) {
        for (uVar6 = 0; uVar6 < 6; uVar6 = uVar6 + 1 & 0xff) {
          uVar5 = uint32_to_float32(calibration_sample_sums[uVar6] / 200);
          uVar4 = uint32_to_float32(voltage_calibration_editor.reference_mv[uVar6]);
          uVar5 = soft_float32_divide(uVar4,uVar5);
          adc_calibration_table.coefficient_bits[uVar6] = uVar5;
        }
      }
      else {
        uVar5 = uint32_to_float32(calibration_sample_sums[7] / 200);
        uVar4 = uint32_to_float32(voltage_calibration_editor.reference_mv[6]);
        uVar5 = soft_float32_divide(uVar4,uVar5);
        adc_calibration_table.coefficient_bits[ADC_CAL_OUTPUT_VOLTAGE_GAIN] = uVar5;
      }
      *calibration_status_code_ptr_08029d78 = 1;
      *calibration_step_ptr_08029d58 = '\x0e';
      calibration_capture.sample_count = 0;
    }
  }
  else if (cVar2 == '\x0e') {
    adc_calibration_table.check_bits = 0;
    for (uVar6 = 0; uVar6 < 0xe; uVar6 = uVar6 + 1 & 0xff) {
      uVar5 = soft_float32_add(adc_calibration_table.check_bits,
                           adc_calibration_table.coefficient_bits[uVar6]);
      adc_calibration_table.check_bits = uVar5;
    }
    uVar8 = float32_to_float64(adc_calibration_table.check_bits);
    soft_float64_add((int)uVar8,(int)((ulonglong)uVar8 >> 0x20),DAT_08029d7c,DAT_08029d80);
    uVar5 = float64_to_float32();
    adc_calibration_table.check_bits = uVar5;
    memcpy(local_58, adc_calibration_table.coefficient_bits, sizeof(adc_calibration_table.coefficient_bits));
    write_active_calibration_record();
    load_calibration_table(0xe);
    cVar2 = '\0';
    for (uVar6 = 0; cVar7 = uVar6 == 0xe, uVar6 < 0xe; uVar6 = uVar6 + 1 & 0xff) {
      compare_float32_reversed_flags(local_58[uVar6],adc_calibration_table.coefficient_bits[uVar6]);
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

static void load_calibration_record(uint32_t flash_address, unsigned coefficient_count);

/* 0x0801BE14 - Load and validate the factory record into the live table. */
void load_factory_calibration_table(unsigned coefficient_count)
{
  load_calibration_record(STOCK_FACTORY_CALIBRATION_ADDRESS, coefficient_count);
}

/* 0x0801C040 - Load and validate the active record into the live table. */
void load_calibration_table(unsigned coefficient_count)
{
  load_calibration_record(STOCK_ACTIVE_CALIBRATION_ADDRESS, coefficient_count);
}

static void load_calibration_record(uint32_t flash_address, unsigned coefficient_count)
{
  static const uint32_t default_coefficients[] = STOCK_ADC_COEFFICIENT_BITS;
  uint8_t *record_bytes = (uint8_t *)&adc_calibration_table;
  uint16_t record_halfwords[sizeof(adc_calibration_table) / sizeof(uint16_t)];
  unsigned erased_prefix_bytes = 0;
  float coefficient_sum = 0.0f;
  float stored_check;

  copy_flash_halfwords(record_halfwords, (const uint16_t *)(uintptr_t)flash_address,
                       sizeof(record_halfwords));
  memcpy(&adc_calibration_table, record_halfwords, sizeof(adc_calibration_table));
  for (unsigned index = 0; index < coefficient_count; ++index) {
    float coefficient;
    memcpy(&coefficient, &adc_calibration_table.coefficient_bits[index], sizeof(coefficient));
    coefficient_sum += coefficient;
    /* The erased-data heuristic scans the first 14 bytes for the stock call count. */
    if (record_bytes[index] == UINT8_MAX) {
      ++erased_prefix_bytes;
    }
  }

  size_t coefficient_bytes = coefficient_count * sizeof(float);
  memcpy(&stored_check, record_bytes + coefficient_bytes, sizeof(stored_check));
  /* The Thumb branch checks the comparison flags before applying the erased-data check. */
  float computed_check = (float)((double)coefficient_sum + 8.888888);
  if (stored_check != computed_check || erased_prefix_bytes >= coefficient_count / 2) {
    memcpy(adc_calibration_table.coefficient_bits, default_coefficients, coefficient_bytes);
  }
}

/* 0x080238BC - Write the factory calibration record at 0x0807F800.
 * The write count is 0x3C halfwords (120 bytes), twice the size of the
 * 60-byte coefficient record read back by load_factory_calibration_table. */
void write_factory_calibration_record(void)

{
  flash_write_status = write_internal_flash_halfwords(
      (int)(uintptr_t)&adc_calibration_table, STOCK_FACTORY_CALIBRATION_ADDRESS, 0x3C);
}

/* 0x08023994 - Save the live calibration table to the active record at 0x0807FC00.
 * Write 30 halfwords (60 bytes): 14 floats and their check value. */
void write_active_calibration_record(void)

{
  flash_write_status = write_internal_flash_halfwords(
      (int)(uintptr_t)&adc_calibration_table, STOCK_ACTIVE_CALIBRATION_ADDRESS,
      sizeof(adc_calibration_table) / sizeof(uint16_t));
}

/* 0x0801C0DC - Qualify calibration voltages before collecting reference samples.
 * Require 101 consecutive passes. Track cell, output and input range failures
 * separately. At 100 failures of one type, publish calibration code 10, 11 or
 * 12 respectively, clear the active calibration mode and reset the counters. */
bool qualify_calibration_voltage_inputs(undefined4 factory_mode)

{
  uint8_t pass_count;
  int range_status;

  range_status = check_calibration_voltage_ranges(factory_mode);
  if (range_status == 1) {
    calibration_capture.cell_range_failure_count = calibration_capture.cell_range_failure_count + 1;
  }
  else if (range_status == 2) {
    calibration_capture.output_range_failure_count = calibration_capture.output_range_failure_count + 1;
  }
  else if (range_status == 3) {
    calibration_capture.input_range_failure_count = calibration_capture.input_range_failure_count + 1;
  }
  if (range_status == 0) {
    calibration_capture.sample_count = calibration_capture.sample_count + 1;
  }
  else {
    calibration_capture.sample_count = 0;
    if (calibration_capture.cell_range_failure_count < 100) {
      if (calibration_capture.output_range_failure_count < 100) {
        if (calibration_capture.input_range_failure_count >= 100) {
          *calibration_status_code_ptr_0801c1c4 = 0xc;
          *calibration_mode_ptr_0801c1c8 = 0;
          calibration_capture.cell_range_failure_count = 0;
          calibration_capture.output_range_failure_count = 0;
          calibration_capture.input_range_failure_count = 0;
        }
      }
      else {
        *calibration_status_code_ptr_0801c1c4 = 0xb;
        *calibration_mode_ptr_0801c1c8 = 0;
        calibration_capture.cell_range_failure_count = 0;
        calibration_capture.output_range_failure_count = 0;
        calibration_capture.input_range_failure_count = 0;
      }
    }
    else {
      *calibration_status_code_ptr_0801c1c4 = 10;
      *calibration_mode_ptr_0801c1c8 = 0;
      calibration_capture.cell_range_failure_count = 0;
      calibration_capture.output_range_failure_count = 0;
      calibration_capture.input_range_failure_count = 0;
    }
  }
  pass_count = calibration_capture.sample_count;
  if (100 < pass_count) {
    calibration_capture.cell_range_failure_count = 0;
    calibration_capture.output_range_failure_count = 0;
    calibration_capture.input_range_failure_count = 0;
  }
  return 100 < pass_count;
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
     (cVar3 = stock_charger_runtime->voltage_calibration_mode != VOLTAGE_CALIBRATION_CELLS, stock_charger_runtime->voltage_calibration_mode == VOLTAGE_CALIBRATION_PACK)) {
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
    if (stock_charger_runtime->voltage_calibration_mode == VOLTAGE_CALIBRATION_CELLS) {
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
  undefined4 input_handled;
  
  if ((active_screen_id == B6NEO_SCREEN_VOLTAGE_CALIBRATION) && (keypad_action != B6NEO_KEY_NONE)) {
    if (stock_charger_runtime->voltage_calibration_mode == VOLTAGE_CALIBRATION_CELLS) {
      switch (keypad_action) {
      case B6NEO_KEY_PC14_TAP:
        if ((voltage_calibration_editor.editing_value == '\x01') && (voltage_calibration_editor.selected_item < 6)) {
          if (voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] == 0) {
            voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] = 4300;
          }
          else {
            voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] =
                 voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] + -1;
          }
        }
        break;
      case B6NEO_KEY_PA10_TAP:
        if (voltage_calibration_editor.editing_value == '\0') {
          voltage_calibration_editor.selected_item = voltage_calibration_editor.selected_item + 1;
          if (7 < voltage_calibration_editor.selected_item) {
            voltage_calibration_editor.selected_item = 0;
          }
        }
        else if ((voltage_calibration_editor.selected_item < 6) &&
                (voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] =
                      voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] + 1,
                voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] > 4300)) {
          voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] = 0;
        }
        break;
      case B6NEO_KEY_PC15_TAP:
        if (voltage_calibration_editor.selected_item < 6) {
          voltage_calibration_editor.editing_value = voltage_calibration_editor.editing_value == '\0';
        }
        else if (voltage_calibration_editor.selected_item == 7) {
          pop_screen_and_request_transition();
          active_screen_id = B6NEO_SCREEN_CELL_MONITOR;
          if (get_requested_screen_id() != B6NEO_SCREEN_CELL_MONITOR) {
            set_requested_screen_id(B6NEO_SCREEN_CELL_MONITOR);
          }
          reset_calibration_state_and_stop_output();
        }
        break;
      case B6NEO_KEY_PC14_HOLD:
        if ((voltage_calibration_editor.editing_value == '\x01') && (voltage_calibration_editor.selected_item < 6)) {
          if (voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] == 0) {
            voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] = 4300;
          }
          else {
            voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] =
                 voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] + -1;
          }
          keypad_hold_rearm_request = 1;
        }
        break;
      case B6NEO_KEY_PA10_HOLD:
        if ((voltage_calibration_editor.editing_value == '\x01') && (voltage_calibration_editor.selected_item < 6)) {
          voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] =
               voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] + 1;
          if (voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] > 4300) {
            voltage_calibration_editor.reference_mv[voltage_calibration_editor.selected_item] = 0;
          }
          keypad_hold_rearm_request = 1;
        }
        break;
      case B6NEO_KEY_PC15_HOLD:
        if (voltage_calibration_editor.selected_item == 6) {
          voltage_calibration_editor.editing_value = voltage_calibration_editor.editing_value == '\0';
          *calibration_mode_ptr_08025d80 = 2;
          *calibration_status_code_ptr_08025d84 = 9;
          *calibration_step_ptr_08025d88 = 0;
          stop_charger_output_and_clear_mode();
        }
        break;
      default:
        break;
      }
    }
    else if (stock_charger_runtime->voltage_calibration_mode == VOLTAGE_CALIBRATION_PACK) {
      switch (keypad_action) {
      case B6NEO_KEY_PC14_TAP:
        if ((voltage_calibration_editor.editing_value == '\x01') && (voltage_calibration_editor.selected_item == 0)) {
          if (voltage_calibration_editor.reference_mv[6] == 0) {
            voltage_calibration_editor.reference_mv[6] = 25800;
          }
          else {
            voltage_calibration_editor.reference_mv[6] = voltage_calibration_editor.reference_mv[6] + -1;
          }
        }
        break;
      case B6NEO_KEY_PA10_TAP:
        if (voltage_calibration_editor.editing_value == '\0') {
          voltage_calibration_editor.selected_item = voltage_calibration_editor.selected_item + 1;
          if (2 < voltage_calibration_editor.selected_item) {
            voltage_calibration_editor.selected_item = 0;
          }
        }
        else if ((voltage_calibration_editor.selected_item == 0) &&
                (voltage_calibration_editor.reference_mv[6] = voltage_calibration_editor.reference_mv[6] + 1,
                voltage_calibration_editor.reference_mv[6] > 25800)) {
          voltage_calibration_editor.reference_mv[6] = 0;
        }
        break;
      case B6NEO_KEY_PC15_TAP:
        if (voltage_calibration_editor.selected_item == 0) {
          voltage_calibration_editor.editing_value = voltage_calibration_editor.editing_value == '\0';
        }
        else if (voltage_calibration_editor.selected_item == 2) {
          pop_screen_and_request_transition();
          active_screen_id = B6NEO_SCREEN_CELL_MONITOR;
          if (get_requested_screen_id() != B6NEO_SCREEN_CELL_MONITOR) {
            set_requested_screen_id(B6NEO_SCREEN_CELL_MONITOR);
          }
          reset_calibration_state_and_stop_output();
        }
        break;
      case B6NEO_KEY_PC14_HOLD:
        if ((voltage_calibration_editor.editing_value == '\x01') && (voltage_calibration_editor.selected_item == 0)) {
          if (voltage_calibration_editor.reference_mv[6] == 0) {
            voltage_calibration_editor.reference_mv[6] = 25800;
          }
          else {
            voltage_calibration_editor.reference_mv[6] = voltage_calibration_editor.reference_mv[6] + -2;
          }
          keypad_hold_rearm_request = 1;
        }
        break;
      case B6NEO_KEY_PA10_HOLD:
        if ((voltage_calibration_editor.editing_value == '\x01') && (voltage_calibration_editor.selected_item == 0)) {
          voltage_calibration_editor.reference_mv[6] = voltage_calibration_editor.reference_mv[6] + 2;
          if (voltage_calibration_editor.reference_mv[6] > 25800) {
            voltage_calibration_editor.reference_mv[6] = 0;
          }
          keypad_hold_rearm_request = 1;
        }
        break;
      case B6NEO_KEY_PC15_HOLD:
        if (voltage_calibration_editor.selected_item == 1) {
          voltage_calibration_editor.editing_value = voltage_calibration_editor.editing_value == '\0';
          *calibration_mode_ptr_08025d80 = 2;
          *calibration_status_code_ptr_08025d84 = 9;
          *calibration_step_ptr_08025d88 = 0;
          stop_charger_output_and_clear_mode();
        }
        break;
      default:
        break;
      }
    }
    input_handled = 1;
  }
  else {
    input_handled = 0;
  }
  return input_handled;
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
  if (active_screen_id == B6NEO_SCREEN_CALIBRATE) {
    switch (keypad_action) {
    case B6NEO_KEY_PC14_TAP:
    case B6NEO_KEY_PC14_HOLD:
      if (*output_debug_mode_ptr_0800ea44 == '\x01') {
        decrease_output_debug_setting();
      }
      break;
    case B6NEO_KEY_PA10_TAP:
    case B6NEO_KEY_PA10_HOLD:
      if (*output_debug_mode_ptr_0800ea44 == '\x01') {
        increase_output_debug_setting();
      }
      break;
    case B6NEO_KEY_PC15_TAP:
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
    case B6NEO_KEY_PC15_HOLD:
      pop_screen_and_request_transition();
      active_screen_id = B6NEO_SCREEN_MAIN_CHARGER;
      if (get_requested_screen_id() != B6NEO_SCREEN_MAIN_CHARGER) {
        set_requested_screen_id(B6NEO_SCREEN_MAIN_CHARGER);
      }
      reset_calibration_state_and_stop_output();
      break;
    /* Switch Calibrate/Debug. Entering Debug clears PWM and the PB5 enable. */
    case B6NEO_KEY_PC15_PC14_HOLD:
      *output_debug_mode_ptr_0800ea44 = *output_debug_mode_ptr_0800ea44 == '\0';
      if (*pcVar1 == '\x01') {
        set_output_pwm_period_profile(0);
        stop_charger_output_and_clear_mode();
        *debug_pwm_enabled_flag_ptr_0800ea64 = 0;
        *debug_relay_enabled_flag_ptr_0800ea68 = 0;
      }
      break;
    default:
      break;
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
    __HAL_TIM_SET_COMPARE(stock_output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL,
                          *debug_bu_ccr2_value_ptr_080133a4);
    break;
  case 1:
    if (10 < *debug_bo_ccr1_value_ptr_080133ac) {
      *debug_bo_ccr1_value_ptr_080133ac = *debug_bo_ccr1_value_ptr_080133ac - 1;
    }
    __HAL_TIM_SET_COMPARE(stock_output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL,
                          *debug_bo_ccr1_value_ptr_080133ac);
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
    HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_DISABLE_STATE);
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
    __HAL_TIM_SET_COMPARE(stock_output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL,
                          *debug_bu_ccr2_value_ptr_0801348c);
    break;
  case 1:
    if (*debug_bo_ccr1_value_ptr_08013498 < *DAT_08013490) {
      *debug_bo_ccr1_value_ptr_08013498 = *debug_bo_ccr1_value_ptr_08013498 + 1;
    }
    __HAL_TIM_SET_COMPARE(stock_output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL,
                          *debug_bo_ccr1_value_ptr_08013498);
    break;
  case 2:
    if ((*debug_voltage_setpoint_mv_ptr_0801349c < 30000) && (*(ushort *)(DAT_080134a0 + 0x30) < 29500)) {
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
    HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
  }
  return;
}
