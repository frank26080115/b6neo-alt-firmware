/*
 * Charger and power-supply control.
 *
 * Own the operating state machines, closed-loop voltage and current control, cell balancing, and
 * internal-resistance measurements. Consume calibrated readings and validated settings, and request duty and
 * enable changes through the hardware layer.
 *
 * Route stop conditions and faults through the output shutdown path. Plan Smoke Stopper as a power-supply
 * mode that shuts off immediately at the current limit. Expose state, measurements, and faults for display
 * and diagnostics.
 */

#include "charge_mgnt.h"

#include "b6neo_common.h"
#include "b6neo_hardware.h"
#include "middle/adc.h"
#include "middle/pwm.h"
#include "misc_io.h"
#include "misc_utils.h"

/* Stock v2.17 routines retained for porting review. */
#if 0

/* 0x080402DC - Run the input, protection and power-budget service every 100 HAL ticks. */
void service_power_and_protection_100ms(void)

{
  int iVar1;
  undefined4 uVar2;

  iVar1 = elapsed_hal_ticks(*last_power_service_tick_ptr_080402f8);
  if (99 < iVar1) {
    update_power_and_protection_state();
    uVar2 = HAL_GetTick();
    *last_power_service_tick_ptr_080402f8 = uVar2;
  }
  return;
}

/* 0x0802C8C4 - After completion, restart PWM at a 200 mA request when voltage stays low.
 * Start below target minus 20 mV per cell. Stop above target minus 10 mV per cell.
 * With a balance connector, compare the average of the highest and lowest cell. */
void service_lithium_holding_voltage(char *holding_substate)

{
  byte bVar1;
  short sVar2;
  undefined1 *puVar3;
  byte *pbVar4;
  char cVar5;
  int iVar6;

  pbVar4 = DAT_0802ca38;
  iVar6 = DAT_0802ca34;
  puVar3 = DAT_0802ca30;
  if (DAT_0802ca30[0x4b] == DAT_0802ca30[0x4a]) {
    *DAT_0802ca38 = 0;
  }
  else {
    bVar1 = *DAT_0802ca38;
    *DAT_0802ca38 = *DAT_0802ca38 + 1;
    if (199 < bVar1) {
      *pbVar4 = 0;
      disable_pb5_and_clear_output_pwm();
      *puVar3 = 0xfe;
      *DAT_0802ca3c = 0x10;
    }
  }
  if (*holding_substate == '\0') {
    if (((puVar3[0x4a] == '\0') &&
        ((int)(uint)*(ushort *)(puVar3 + 0x4e) <
         (int)((uint)*(byte *)(iVar6 + 1) * (*(ushort *)(iVar6 + 0x3e) - 0x14)))) ||
       ((puVar3[0x4a] == '\x01' &&
        ((int)(((uint)*(ushort *)(puVar3 + 0x2c) + (uint)*(ushort *)(puVar3 + 0x2e)) / 2) <
         (int)(*(ushort *)(iVar6 + 0x3e) - 0x14))))) {
      bVar1 = *DAT_0802ca40;
      *DAT_0802ca40 = *DAT_0802ca40 + 1;
      if (10 < bVar1) {
        if (DAT_0802ca30[0x4a] == '\x01') {
          sVar2 = *(short *)(puVar3 + 0x4e);
        }
        else {
          sVar2 = *(short *)(puVar3 + 0x30);
        }
        if (*DAT_0802ca44 == '\0') {
          cVar5 = seed_output_pwm_from_voltage_ratio(sVar2 + 200,puVar3 + 0x54,0);
          *DAT_0802ca48 = cVar5;
        }
        else {
          write_output_pwm_compares(*DAT_0802ca48,*DAT_0802ca50,*DAT_0802ca4c);
        }
        *holding_substate = '\x01';
        *charge_feedback_phase_ptr_0802ca54 = '\x01';
        *charge_current_request_ma_ptr_0802ca58 = 200;
        *DAT_0802ca40 = 0;
        start_output_pwm_channels();
      }
    }
    else {
      *DAT_0802ca40 = 0;
    }
  }
  else if ((*holding_substate == '\x01') &&
          (update_lithium_charge_current_request(DAT_0802ca30,DAT_0802ca34), *charge_feedback_phase_ptr_0802ca54 == '\x01')) {
    iVar6 = holding_voltage_stop_threshold_reached(puVar3,iVar6);
    if (iVar6 == 0) {
      *DAT_0802ca40 = 0;
    }
    else {
      bVar1 = *DAT_0802ca40;
      *DAT_0802ca40 = *DAT_0802ca40 + 1;
      if (10 < bVar1) {
        if (*DAT_0802ca48 == '\0') {
          *DAT_0802ca50 = *(undefined2 *)(DAT_0802ca30 + 0x54);
          *DAT_0802ca4c = *DAT_0802ca5c;
        }
        else {
          *DAT_0802ca50 = *DAT_0802ca5c;
          *DAT_0802ca4c = *(undefined2 *)(DAT_0802ca30 + 0x54);
        }
        *DAT_0802ca44 = '\x01';
        *holding_substate = '\0';
        stop_output_pwm_channels();
        *DAT_0802ca40 = 0;
      }
    }
  }
  return;
}

/* 0x0802CA60 - Test the upper Holding Voltage threshold using measured output mV or cell readings. */
undefined4 holding_voltage_stop_threshold_reached(int charger_runtime,int task_settings)

{
  if (*(char *)(charger_runtime + 0x4a) == '\0') {
    if ((int)((uint)*(byte *)(task_settings + 1) * (*(ushort *)(task_settings + 0x3e) - 10)) <
        (int)(uint)*(ushort *)(charger_runtime + 0x30)) {
      return 1;
    }
  }
  else if ((int)(*(ushort *)(task_settings + 0x3e) - 10) <
           (int)(((uint)*(ushort *)(charger_runtime + 0x2c) + (uint)*(ushort *)(charger_runtime + 0x2e)) / 2)) {
    return 1;
  }
  return 0;
}

/* 0x0802C2AC - Return true for charger operating mode 3. */
bool is_dc_power_mode(void)

{
  return *(char *)(DAT_0802c2bc + 4) == '\x03';
}

/* 0x080276B0 - Called once per SysTick. The helpers mix per-tick work with HAL-time gates and call counters. */
void dispatch_charger_systick_services(void)

{
  int balance_fault_code;
  
  /* Calls execute serially in interrupt context. HAL-tick gates
   * are checked on entry. Counter gates count actual calls. */
  service_pack_measurements_20ms();
  service_one_second_housekeeping();
  service_active_task_one_second_checks();
  service_buzzer();
  service_power_and_protection_100ms();
  service_calibration_5ms();
  balance_fault_code = check_balance_connection_during_task(charger_runtime_addr_080276e4,primary_settings_ptr_080276e0);
  if (balance_fault_code != 0) {
    *charger_fault_code_ptr_080276e8 = (char)balance_fault_code;
  }
  return;
}

/* 0x0802761C - Drop PB5, clear TIM1 PWM compares, select the pulse profile and enter the resistance test state. */
void prepare_internal_resistance_test(void)

{
  undefined1 *puVar1;
  
  update_charge_pack_voltage_ceiling(DAT_08027660,DAT_0802765c);
  disable_pb5_and_clear_output_pwm();
  set_output_pwm_period_profile(1);
  puVar1 = DAT_08027660;
  DAT_08027660[0x4b] = DAT_08027660[0x4a];
  *(undefined2 *)(puVar1 + 0x54) = 0;
  *DAT_08027664 = 0;
  puVar1 = DAT_08027660;
  DAT_08027660[1] = 0;
  *puVar1 = 5;
  *battery_task_interval_ms_ptr_08027668 = 10;
  *DAT_0802766c = 0;
  return;
}

/* 0x080270EC - Sample unloaded voltage, apply a discharge pulse, then measure the loaded voltage and current.
 * Store pack resistance in mOhm at runtime +0x96 and optional cell values at +0x98.
 * Nonzero means the test ended, including an early exit with readings cleared. */
undefined4 step_internal_resistance_test(int charger_runtime)

{
  ushort *puVar1;
  undefined4 uVar2;
  int iVar3;
  uint uVar4;
  
  switch(*DAT_080274ec) {
  case '\0':
    for (uVar4 = 0; uVar4 < 6; uVar4 = uVar4 + 1 & 0xff) {
      *(undefined2 *)(DAT_080274f0 + uVar4 * 2) = 0;
      *(undefined2 *)(DAT_080274f4 + uVar4 * 2) = 0;
      *(undefined2 *)(charger_runtime + 0x98 + uVar4 * 2) = 0;
      *(undefined4 *)(DAT_080274f8 + uVar4 * 4) = 0;
    }
    *(undefined2 *)(charger_runtime + 0x96) = 0;
    *DAT_080274fc = 0;
    *DAT_08027500 = 0;
    *DAT_08027504 = 0;
    *gpiob_bsrr_addr_08027508 = 0x20;
    *DAT_080274ec = *DAT_080274ec + '\x01';
    uVar2 = HAL_GetTick();
    *DAT_0802750c = uVar2;
    *DAT_08027510 = *(ushort *)(charger_runtime + 0x30);
    break;
  case '\x01':
    iVar3 = elapsed_hal_ticks(*DAT_0802750c);
    if (199 < iVar3) {
      iVar3 = elapsed_hal_ticks(*DAT_0802750c);
      puVar1 = DAT_08027514;
      if (iVar3 < 1000) {
        if (*DAT_08027504 != 0xff) {
          *DAT_08027504 = *DAT_08027504 + 1;
          if (*(char *)(charger_runtime + 0x4a) == '\x01') {
            for (uVar4 = 0; uVar4 < 6; uVar4 = uVar4 + 1 & 0xff) {
              *(uint *)(DAT_080274f8 + uVar4 * 4) =
                   (uint)*(ushort *)(charger_runtime + 8 + uVar4 * 2) + *(int *)(DAT_080274f8 + uVar4 * 4);
            }
          }
          else {
            *DAT_080274fc = (uint)*(ushort *)(charger_runtime + 0x30) + *DAT_080274fc;
          }
        }
      }
      else {
        if (*(char *)(charger_runtime + 0x4a) == '\x01') {
          for (uVar4 = 0; iVar3 = DAT_080274f0, uVar4 < *(byte *)(charger_runtime + 2);
              uVar4 = uVar4 + 1 & 0xff) {
            *(short *)(DAT_080274f0 + uVar4 * 2) =
                 (short)(*(uint *)(DAT_080274f8 + uVar4 * 4) / (uint)*DAT_08027504);
            if ((*(ushort *)(charger_runtime + 8 + uVar4 * 2) + 200 < (uint)*(ushort *)(iVar3 + uVar4 * 2))
               || ((int)(uint)*(ushort *)(DAT_080274f0 + uVar4 * 2) <
                   (int)(*(ushort *)(charger_runtime + 8 + uVar4 * 2) - 200))) {
              *(undefined2 *)(DAT_080274f0 + uVar4 * 2) = *(undefined2 *)(charger_runtime + 8 + uVar4 * 2);
            }
            *DAT_08027514 = *(short *)(DAT_080274f0 + uVar4 * 2) + *DAT_08027514;
          }
        }
        else {
          *DAT_08027514 = (ushort)(*DAT_080274fc / (uint)*DAT_08027504);
          if ((*(ushort *)(charger_runtime + 0x30) + 200 < (uint)*puVar1) ||
             ((int)(uint)*DAT_08027514 < (int)(*(ushort *)(charger_runtime + 0x30) - 200))) {
            *DAT_08027514 = *(ushort *)(charger_runtime + 0x30);
          }
        }
        for (uVar4 = 0; uVar4 < 6; uVar4 = uVar4 + 1 & 0xff) {
          *(undefined4 *)(DAT_080274f8 + uVar4 * 4) = 0;
        }
        *DAT_080274fc = 0;
        *DAT_08027504 = 0;
        *DAT_080274ec = *DAT_080274ec + '\x01';
        uVar2 = HAL_GetTick();
        *DAT_0802750c = uVar2;
        if (*(ushort *)(charger_runtime + 0x30) < 16000) {
          *(undefined2 *)(charger_runtime + 0x54) = 100;
        }
        else {
          *(undefined2 *)(charger_runtime + 0x54) = 0x32;
        }
        write_output_pwm_compares(2,0,*(undefined2 *)(charger_runtime + 0x54));
        start_output_pwm_channels();
        *DAT_08027518 = 2000;
      }
    }
    break;
  case '\x02':
    iVar3 = elapsed_hal_ticks(*DAT_0802750c);
    if ((0x5dc < iVar3) || (1999 < *(ushort *)(charger_runtime + 0x36))) {
      *DAT_080274ec = *DAT_080274ec + '\x01';
      *DAT_0802751c = 1;
    }
    if ((*(ushort *)(charger_runtime + 0x30) / 3) * 4 < (uint)*DAT_08027510) {
      disable_pb5_and_clear_output_pwm();
      *DAT_080274ec = '\0';
      *(undefined2 *)(charger_runtime + 0x96) = 0;
      if (*(char *)(charger_runtime + 0x4a) == '\x01') {
        for (uVar4 = 0; uVar4 < *(byte *)(charger_runtime + 2); uVar4 = uVar4 + 1 & 0xff) {
          *(undefined2 *)(charger_runtime + 0x98 + uVar4 * 2) = 0;
        }
      }
      *DAT_08027520 = 0;
      return 1;
    }
    break;
  case '\x03':
    if ((*(ushort *)(charger_runtime + 0x30) / 3) * 4 < (uint)*DAT_08027510) {
      disable_pb5_and_clear_output_pwm();
      *DAT_080274ec = '\0';
      *(undefined2 *)(charger_runtime + 0x96) = 0;
      if (*(char *)(charger_runtime + 0x4a) == '\x01') {
        for (uVar4 = 0; uVar4 < *(byte *)(charger_runtime + 2); uVar4 = uVar4 + 1 & 0xff) {
          *(undefined2 *)(charger_runtime + 0x98 + uVar4 * 2) = 0;
        }
      }
      *DAT_08027520 = 0;
      return 1;
    }
    *DAT_08027504 = *DAT_08027504 + 1;
    *DAT_08027500 = (uint)*(ushort *)(charger_runtime + 0x36) + *DAT_08027500;
    if (*(char *)(charger_runtime + 0x4a) == '\x01') {
      for (uVar4 = 0; uVar4 < *(byte *)(charger_runtime + 2); uVar4 = uVar4 + 1 & 0xff) {
        *(uint *)(DAT_080274f8 + uVar4 * 4) =
             (uint)*(ushort *)(charger_runtime + 8 + uVar4 * 2) + *(int *)(DAT_080274f8 + uVar4 * 4);
        *DAT_080274fc = (uint)*(ushort *)(charger_runtime + 8 + uVar4 * 2) + *DAT_080274fc;
      }
    }
    else {
      *DAT_080274fc = (uint)*(ushort *)(charger_runtime + 0x30) + *DAT_080274fc;
    }
    if (0x18 < *DAT_08027504) {
      *DAT_08027524 = (ushort)(*DAT_08027500 / (uint)*DAT_08027504);
      if (*(char *)(charger_runtime + 0x4a) == '\x01') {
        for (uVar4 = 0; iVar3 = DAT_080274f4, uVar4 < *(byte *)(charger_runtime + 2);
            uVar4 = uVar4 + 1 & 0xff) {
          *(short *)(DAT_080274f4 + uVar4 * 2) =
               (short)(*(uint *)(DAT_080274f8 + uVar4 * 4) / (uint)*DAT_08027504);
          if ((*(ushort *)(charger_runtime + 8 + uVar4 * 2) + 200 < (uint)*(ushort *)(iVar3 + uVar4 * 2)) ||
             ((int)(uint)*(ushort *)(DAT_080274f4 + uVar4 * 2) <
              (int)(*(ushort *)(charger_runtime + 8 + uVar4 * 2) - 200))) {
            *(undefined2 *)(DAT_080274f4 + uVar4 * 2) = *(undefined2 *)(charger_runtime + 8 + uVar4 * 2);
          }
        }
      }
      puVar1 = DAT_08027528;
      *DAT_08027528 = (ushort)(*DAT_080274fc / (uint)*DAT_08027504);
      if ((*(ushort *)(charger_runtime + 0x30) + 200 < (uint)*puVar1) ||
         ((int)(uint)*DAT_08027528 < (int)(*(ushort *)(charger_runtime + 0x30) - 200))) {
        *DAT_08027528 = *(ushort *)(charger_runtime + 0x30);
      }
      disable_pb5_and_clear_output_pwm();
      *DAT_080274ec = *DAT_080274ec + '\x01';
    }
    break;
  case '\x04':
    if (0x29a < *DAT_08027524) {
      if (*(char *)(charger_runtime + 0x4a) == '\x01') {
        for (uVar4 = 0; uVar4 < *(byte *)(charger_runtime + 2); uVar4 = uVar4 + 1 & 0xff) {
          if (*(ushort *)(DAT_080274f0 + uVar4 * 2) < *(ushort *)(DAT_080274f4 + uVar4 * 2)) {
            *(undefined2 *)(charger_runtime + 0x98 + uVar4 * 2) = 1;
          }
          else {
            *(short *)(charger_runtime + 0x98 + uVar4 * 2) =
                 (short)((((uint)*(ushort *)(DAT_080274f0 + uVar4 * 2) -
                           (uint)*(ushort *)(DAT_080274f4 + uVar4 * 2) & 0xffff) * 1000) /
                        (uint)*DAT_08027524);
          }
          if (*(ushort *)(charger_runtime + 0x98 + uVar4 * 2) < 2) {
            *(undefined2 *)(charger_runtime + 0x98 + uVar4 * 2) = 1;
          }
          *(short *)(charger_runtime + 0x96) =
               *(short *)(charger_runtime + 0x98 + uVar4 * 2) + *(short *)(charger_runtime + 0x96);
        }
      }
      else {
        if (*DAT_08027608 < *DAT_0802760c) {
          *(short *)(charger_runtime + 0x96) =
               (short)((int)(((uint)*DAT_0802760c - (uint)*DAT_08027608) * 1000) /
                      (int)(uint)*DAT_08027610);
        }
        else {
          *(undefined2 *)(charger_runtime + 0x96) = 1;
        }
        if (*(short *)(charger_runtime + 0x96) == 0) {
          *(undefined2 *)(charger_runtime + 0x96) = 1;
        }
      }
      *DAT_08027614 = '\0';
      return 1;
    }
    if (*DAT_08027614 != '\0') {
      *(undefined2 *)(charger_runtime + 0x96) = 0;
      if (*(char *)(charger_runtime + 0x4a) == '\x01') {
        for (uVar4 = 0; uVar4 < *(byte *)(charger_runtime + 2); uVar4 = uVar4 + 1 & 0xff) {
          *(undefined2 *)(charger_runtime + 0x98 + uVar4 * 2) = 0;
        }
      }
      *DAT_08027614 = '\0';
      return 1;
    }
    *DAT_08027614 = '\x01';
    *DAT_08027618 = 0;
  }
  return 0;
}

/* 0x0802706C - Run the standalone Battery Meter resistance test (runtime mode 5).
 * Prepare the shared test from idle, then step it in state 5. When it ends or
 * the task reaches terminal state 0xFE, show End and clear the task run state. */
void step_battery_meter_resistance_test(void)

{
  byte task_state;
  byte *charger_runtime;
  int test_ended;
  
  task_state = *charger_runtime_ptr_080270e0;
  if (task_state != 4) {
    if (task_state < 5) {
      if (task_state == 0) {
        prepare_internal_resistance_test();
        charger_runtime_ptr_080270e0[4] = 5;
      }
    }
    else if (task_state == 5) {
      test_ended = step_internal_resistance_test(charger_runtime_ptr_080270e0);
      if (test_ended != 0) {
        /* Battery Meter status 2 displays "End". */
        *battery_meter_status_ptr_080270e4 = 2;
        *battery_task_run_flag_ptr_080270e8 = 0;
        charger_runtime = charger_runtime_ptr_080270e0;
        *charger_runtime_ptr_080270e0 = 0;
        charger_runtime[4] = 0;
      }
    }
    else if ((task_state != 0xaa) && (task_state == 0xfe)) {
      *battery_meter_status_ptr_080270e4 = 2;
      *battery_task_run_flag_ptr_080270e8 = 0;
      charger_runtime = charger_runtime_ptr_080270e0;
      *charger_runtime_ptr_080270e0 = 0;
      charger_runtime[4] = 0;
    }
  }
  return;
}

/* 0x08026418 - Update input-source status, charge limits, overtemperature, derating and the power budget. */
void update_power_and_protection_state(void)

{
  refresh_input_source_and_voltage_status(DAT_08026480,DAT_0802647c);
  check_session_capacity_and_time_limits(DAT_08026480,DAT_0802647c,DAT_08026488,DAT_08026484);
  check_internal_overtemperature();
  update_balance_discharge_duty(DAT_0802648c,DAT_08026488,DAT_08026484);
  update_charger_power_budget();
  if ((((*(ushort *)(DAT_08026480 + 8) < 0x1d4c) && (*(char *)(DAT_08026488 + 0x4a) != '\0')) &&
      (1 < *(byte *)(DAT_08026488 + 2))) && (*DAT_08026490 == '\0')) {
    *DAT_08026490 = '\x02';
  }
  else if (8000 < *(ushort *)(DAT_08026480 + 8)) {
    *DAT_08026490 = '\x01';
  }
  return;
}

/* 0x080259D8 - Stop power-stage PWM, clear PB5 and reset charger operation state. */
undefined4 stop_charger_output_and_clear_mode(undefined4 param_1,undefined4 param_2)

{
  undefined1 *puVar1;
  undefined4 extraout_r2;
  
  clear_output_pwm_compares(DAT_08025a00,param_2,DAT_08025a00[4]);
  *gpiob_brr_addr_08025a04 = 0x20;
  DAT_08025a00[0x32] = 0;
  *DAT_08025a08 = 0;
  puVar1 = DAT_08025a00;
  *DAT_08025a00 = 0;
  puVar1[4] = 0;
  return extraout_r2;
}

/* 0x080255C0 - Prepare the task and run startup checks before enabling the charge/discharge state machine. */
undefined4 try_start_battery_task(char *param_1,int param_2,undefined1 *param_3)

{
  char cVar1;
  int iVar2;
  undefined4 uVar3;
  uint uVar4;
  char cVar5;
  bool bVar6;
  
  cVar5 = 101; /* Startup check passes available before enabling the task. */
  iVar2 = is_nickel_chemistry_selected();
  if (iVar2 != 0) {
    *(undefined1 *)(DAT_08025690 + 0x8c) = *(undefined1 *)(DAT_0802568c + 3);
  }
  check_reversed_output_polarity_before_start();
  if (*param_1 == '\0') {
    reset_session_elapsed_counters();
    *(undefined2 *)(param_2 + 0x44) = 0;
    *(undefined2 *)(param_2 + 0x46) = 0;
    *(undefined2 *)(param_2 + 0x48) = 0;
    *param_1 = '\0';
    param_3[1] = param_3[3];
    *(undefined1 *)(param_2 + 1) = 0;
    *(undefined4 *)(param_2 + 0x58) = 0;
    for (uVar4 = 0; uVar4 < 6; uVar4 = uVar4 + 1 & 0xff) {
      *(undefined2 *)(param_2 + 0x98 + uVar4 * 2) = 0;
    }
    *(undefined2 *)(param_2 + 0x96) = 0;
    *DAT_0802569c = *(undefined2 *)(DAT_08025698 + 8);
    *(undefined2 *)(param_3 + 0x3c) = *(undefined2 *)(param_3 + (uint)(byte)param_3[2] * 2 + 0x2c);
    iVar2 = is_dc_power_mode();
    if (iVar2 == 0) {
      *(undefined2 *)(param_3 + 0x3a) = *(undefined2 *)(param_3 + (uint)(byte)param_3[2] * 2 + 0x1e)
      ;
    }
    while ((*param_1 == '\0' && (bVar6 = cVar5 != '\0', cVar5 = cVar5 + -1, bVar6))) {
      cVar1 = check_battery_task_faults(param_2,param_3,1);
      *param_1 = cVar1;
    }
    if ((*param_1 == '\0') && (*DAT_08025698 == '\0')) {
      uVar3 = 1;
      *DAT_080256a0 = 1;
      *param_3 = 1;
    }
    else {
      *DAT_08025694 = 1;
      uVar3 = 0;
    }
  }
  else {
    *DAT_08025694 = 1;
    uVar3 = 0;
  }
  return uVar3;
}

/* 0x0802385C - Step the per-task power ceiling using the input-sense value at offset 0x0c and the global power budget. */
void adjust_task_power_limit(int param_1)

{
  int iVar1;
  int iVar2;
  uint uVar3;
  
  uVar3 = *charger_power_budget_mw_ptr_080238b4;
  iVar1 = 5000;
  iVar2 = 3000;
  if (*(char *)(param_1 + 4) == '\x02') {
    uVar3 = 10000;
    iVar1 = 3000;
    iVar2 = 1000;
  }
  if (*(ushort *)(DAT_080238b8 + 0xc) < 0x321) {
    if (*(ushort *)(DAT_080238b8 + 0xc) < 0x30c) {
      if (iVar1 - 2000U < *(uint *)(param_1 + 0x58)) {
        *(int *)(param_1 + 0x58) = *(int *)(param_1 + 0x58) - iVar2;
      }
      else {
        *(undefined4 *)(param_1 + 0x58) = 0;
      }
    }
  }
  else if ((uint)(*(int *)(param_1 + 0x58) + iVar1) < uVar3) {
    *(int *)(param_1 + 0x58) = *(int *)(param_1 + 0x58) + iVar2;
  }
  return;
}

/* 0x080210D8 - Convert ADC1 samples. PA5 feeds input mV and PA7 feeds output mV. */
void process_adc1_scan_and_update_measurements(undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  byte *pbVar1;
  undefined2 uVar2;
  ushort uVar3;
  undefined2 uVar4;
  int iVar5;
  undefined4 uVar6;
  undefined4 uVar7;
  byte bVar8;
  char cVar9;
  
  iVar5 = average_middle_half_adc_samples(DAT_080214e0,0x20,param_3,param_4,param_2);
  pbVar1 = DAT_080214e4;
  *(int *)(DAT_080214e4 + 4) = iVar5 << 4;
  if ((*DAT_080214e8 != '\x01') || (0xb < *pbVar1)) {
    DAT_080214ec[DAT_080214e4[1]] = *(undefined4 *)(DAT_080214e4 + 4);
  }
  if (DAT_080214e4[1] == 9) {
    calibrate_output_current_and_dispatch_feedback();
  }
  pbVar1 = DAT_080214e4;
  *DAT_080214e4 = *DAT_080214e4 + 1;
  if ((*DAT_080214e8 != '\0') && (*pbVar1 < 0xc)) {
    *pbVar1 = 0xc;
  }
  if (((*DAT_080214f0 == '\x01') && (*(char *)(DAT_080214f4 + 4) == '\x03')) &&
     (*DAT_080214e4 < 0xc)) {
    *DAT_080214e4 = 0xc;
  }
  pbVar1 = DAT_080214e4;
  if (0x13 < *DAT_080214e4) {
    *DAT_080214e4 = 0;
    if (*DAT_080214e8 != '\0') {
      *pbVar1 = 0xc;
    }
    if ((*DAT_080214f0 == '\x01') && (*(char *)(DAT_080214f4 + 4) == '\x03')) {
      *DAT_080214e4 = 0xc;
    }
    uVar6 = uint32_to_float32(*(undefined2 *)(DAT_080214f4 + 8));
    uVar6 = soft_float32_multiply(uVar6,0x3f000000);
    uVar7 = uint32_to_float32(*DAT_080214ec);
    uVar7 = soft_float32_multiply(uVar7,*DAT_080214f8);
    uVar7 = soft_float32_multiply(uVar7,0x3f000000);
    soft_float32_add(uVar7,uVar6);
    uVar2 = float32_to_uint32();
    iVar5 = DAT_080214f4;
    *(undefined2 *)(DAT_080214f4 + 8) = uVar2;
    uVar6 = uint32_to_float32(*(undefined2 *)(iVar5 + 10));
    uVar6 = soft_float32_multiply(uVar6,0x3f000000);
    uVar7 = uint32_to_float32(DAT_080214ec[1]);
    uVar7 = soft_float32_multiply(uVar7,DAT_080214f8[1]);
    uVar7 = soft_float32_multiply(uVar7,0x3f000000);
    soft_float32_add(uVar7,uVar6);
    uVar2 = float32_to_uint32();
    iVar5 = DAT_080214f4;
    *(undefined2 *)(DAT_080214f4 + 10) = uVar2;
    uVar6 = uint32_to_float32(*(undefined2 *)(iVar5 + 0xc));
    uVar6 = soft_float32_multiply(uVar6,0x3f000000);
    uVar7 = uint32_to_float32(DAT_080214ec[2]);
    uVar7 = soft_float32_multiply(uVar7,DAT_080214f8[2]);
    uVar7 = soft_float32_multiply(uVar7,0x3f000000);
    soft_float32_add(uVar7,uVar6);
    uVar2 = float32_to_uint32();
    iVar5 = DAT_080214f4;
    *(undefined2 *)(DAT_080214f4 + 0xc) = uVar2;
    uVar6 = uint32_to_float32(*(undefined2 *)(iVar5 + 0xe));
    uVar6 = soft_float32_multiply(uVar6,0x3f000000);
    uVar7 = uint32_to_float32(DAT_080214ec[3]);
    uVar7 = soft_float32_multiply(uVar7,DAT_080214f8[3]);
    uVar7 = soft_float32_multiply(uVar7,0x3f000000);
    soft_float32_add(uVar7,uVar6);
    uVar2 = float32_to_uint32();
    iVar5 = DAT_080214f4;
    *(undefined2 *)(DAT_080214f4 + 0xe) = uVar2;
    uVar6 = uint32_to_float32(*(undefined2 *)(iVar5 + 0x10));
    uVar6 = soft_float32_multiply(uVar6,0x3f000000);
    uVar7 = uint32_to_float32(DAT_080214ec[4]);
    uVar7 = soft_float32_multiply(uVar7,DAT_080214f8[4]);
    uVar7 = soft_float32_multiply(uVar7,0x3f000000);
    soft_float32_add(uVar7,uVar6);
    uVar2 = float32_to_uint32();
    iVar5 = DAT_080214f4;
    *(undefined2 *)(DAT_080214f4 + 0x10) = uVar2;
    uVar6 = uint32_to_float32(*(undefined2 *)(iVar5 + 0x12));
    uVar6 = soft_float32_multiply(uVar6,0x3f000000);
    uVar7 = uint32_to_float32(DAT_080214ec[5]);
    uVar7 = soft_float32_multiply(uVar7,DAT_080214f8[5]);
    uVar7 = soft_float32_multiply(uVar7,0x3f000000);
    soft_float32_add(uVar7,uVar6);
    uVar2 = float32_to_uint32();
    *(undefined2 *)(DAT_080214f4 + 0x12) = uVar2;
    update_cell_voltage_extrema_and_sum();
    bVar8 = 0;
    if ((*DAT_080214f0 == '\x01') && (*(char *)(DAT_080214f4 + 4) == '\x03')) {
      bVar8 = 0x14;
    }
    uVar6 = uint32_to_float32(DAT_080214ec[6]);
    soft_float32_multiply(uVar6,DAT_080214f8[6]);
    uVar3 = float32_to_uint32();
    pbVar1 = DAT_08021500;
    if ((uVar3 < 0x7531) && ((uint)uVar3 <= *(ushort *)(DAT_080214fc + 8) + 4000)) {
      if (*DAT_08021500 != 0) {
        *DAT_08021500 = *DAT_08021500 - 1;
      }
      if (*(short *)(DAT_08021504 + 0x1a) == 0) {
        HAL_GPIO_WritePin(DAT_08021508,0x10,0);
      }
    }
    else {
      *DAT_08021500 = *DAT_08021500 + 1;
      if (bVar8 <= *pbVar1) {
        if (*(short *)(DAT_08021504 + 0x1a) == 0) {
          HAL_GPIO_WritePin(DAT_08021508,0x10,1);
        }
        if ((*DAT_0802150c != '\0') && (*DAT_080214f0 != '\0')) {
          *DAT_080214fc = 2;
        }
        stop_charger_output_and_clear_mode();
      }
    }
    *(ushort *)(DAT_080214fc + 8) = uVar3;
    if ((*DAT_080214f0 == '\x01') &&
       ((int)(uint)*(ushort *)(DAT_080214fc + 8) < (int)(*DAT_08021510 - 4000))) {
      *DAT_08021514 = 1;
      stop_charger_output_and_clear_mode();
    }
    uVar6 = uint32_to_float32(*(undefined2 *)(DAT_080214f4 + 0x30));
    uVar6 = soft_float32_multiply(uVar6,DAT_08021518);
    uVar7 = uint32_to_float32(DAT_080214ec[7]);
    uVar7 = soft_float32_multiply(uVar7,DAT_080214f8[7]);
    uVar7 = soft_float32_multiply(uVar7,DAT_0802151c);
    soft_float32_add(uVar7,uVar6);
    uVar2 = float32_to_uint32();
    iVar5 = DAT_080214f4;
    *(undefined2 *)(DAT_080214f4 + 0x30) = uVar2;
    uVar2 = 0x6f54;
    bVar8 = 0;
    cVar9 = *DAT_080214f0 != '\0';
    if ((*DAT_080214f0 == '\x01') && (cVar9 = 2 < *(byte *)(iVar5 + 4), *(byte *)(iVar5 + 4) == 3))
    {
      uVar2 = 34000;
      bVar8 = 10;
    }
    uVar6 = uint32_to_float32(uVar2);
    uVar7 = uint32_to_float32(DAT_080214ec[7]);
    uVar7 = soft_float32_multiply(uVar7,DAT_080214f8[7]);
    compare_float32_flags(uVar7,uVar6);
    pbVar1 = DAT_08021520;
    if (cVar9 == '\0') {
      *DAT_08021520 = *DAT_08021520 + 1;
      if (bVar8 <= *pbVar1) {
        stop_charger_output_and_clear_mode();
        *DAT_08021514 = 10;
        if (*DAT_08021524 == 0) {
          *DAT_08021524 = 5;
          uVar6 = uint32_to_float32(DAT_080214ec[7]);
          soft_float32_multiply(uVar6,DAT_080214f8[7]);
          uVar4 = float32_to_uint32();
          *DAT_08021528 = uVar4;
          *DAT_0802152c = uVar2;
        }
      }
    }
    else if (*DAT_08021520 != 0) {
      *DAT_08021520 = *DAT_08021520 - 1;
    }
    pbVar1 = DAT_080215bc;
    if (((((DAT_080214f0[2] == '\x04') || (DAT_080214f0[2] == '\x05')) &&
         ((DAT_080214f0[0xb] == '\x02' ||
          ((DAT_080214f0[0xb] == '\x03' || (DAT_080214f0[0xb] == '\x01')))))) &&
        (*DAT_080215b0 == '\x01')) && (DAT_080215b4[4] != '\x03')) {
      if ((*DAT_080215b4 == '\x02') || (*DAT_080215b4 == '\x04')) {
        if ((uint)*(ushort *)(DAT_080215b4 + 0x30) < (uint)((int)(uint)*DAT_080215b8 >> 1)) {
          *DAT_080215bc = *DAT_080215bc + 1;
          if (9 < *pbVar1) {
            *DAT_080215c0 = 3;
            stop_charger_output_and_clear_mode();
          }
        }
        else if (*DAT_080215bc != 0) {
          *DAT_080215bc = *DAT_080215bc - 1;
        }
      }
      else {
        *DAT_080215bc = 0;
        *DAT_080215b8 = *(ushort *)(DAT_080215b4 + 0x30);
      }
    }
  }
  configure_and_start_next_adc_sample(DAT_080215c8,DAT_080215c4,6);
  return;
}

/* 0x08020D94 - Convert PA4 current sense to charge and discharge magnitudes, then prepare the Co readout. */
void calibrate_output_current_and_dispatch_feedback(void)

{
  uint *puVar1;
  ushort *puVar2;
  byte *pbVar3;
  ushort uVar4;
  undefined4 uVar5;
  int iVar6;
  undefined4 uVar7;
  char cVar8;
  undefined8 uVar9;
  
  uVar7 = 0x3f800000;
  if (*(ushort *)(DAT_08021074 + 0x30) < 0x2329) {
    cVar8 = 0x1067 < *(ushort *)(DAT_08021074 + 0x30);
    if (0x1068 < *(ushort *)(DAT_08021074 + 0x30)) {
      cVar8 = 0x67 < *(ushort *)(DAT_08021074 + 0x30) - 0x1000;
      uVar7 = int32_to_float32(*(ushort *)(DAT_08021074 + 0x30) - 0x1068);
      soft_float32_divide(uVar7,DAT_08021078);
      uVar9 = float32_to_float64();
      uVar9 = soft_float64_multiply((int)uVar9,(int)((ulonglong)uVar9 >> 0x20),DAT_08021088,DAT_0802108c,
                           uVar7);
      soft_float64_reverse_subtract((int)uVar9,(int)((ulonglong)uVar9 >> 0x20),0,DAT_08021084);
      uVar7 = float64_to_float32();
    }
  }
  else {
    cVar8 = 0x67 < *(ushort *)(DAT_08021074 + 0x30) - 0x1000;
    uVar7 = int32_to_float32(*(ushort *)(DAT_08021074 + 0x30) - 0x1068);
    soft_float32_divide(uVar7,DAT_08021078);
    uVar9 = float32_to_float64();
    uVar9 = soft_float64_multiply((int)uVar9,(int)((ulonglong)uVar9 >> 0x20),DAT_0802107c,DAT_08021080,uVar7)
    ;
    soft_float64_reverse_subtract((int)uVar9,(int)((ulonglong)uVar9 >> 0x20),0,DAT_08021084);
    uVar7 = float64_to_float32();
  }
  uVar5 = uint32_to_float32(*(undefined4 *)(DAT_08021090 + 0x24));
  compare_float32_flags(uVar5,*(undefined4 *)(DAT_08021094 + 0x30));
  if (cVar8 == '\0') {
    uVar7 = uint32_to_float32(*(undefined4 *)(DAT_08021090 + 0x24));
    uVar7 = soft_float32_subtract(uVar7,*(undefined4 *)(DAT_08021094 + 0x30));
    soft_float32_multiply(uVar7,*(undefined4 *)(DAT_08021094 + 0x24));
    uVar4 = float32_to_uint32();
    *DAT_08021098 = uVar4;
    *DAT_0802109c = 0;
  }
  else {
    *DAT_08021098 = 0;
    uVar5 = uint32_to_float32(*(undefined4 *)(DAT_08021090 + 0x24));
    uVar5 = soft_float32_reverse_subtract(uVar5,*(undefined4 *)(DAT_08021094 + 0x30));
    uVar5 = soft_float32_multiply(uVar5,*(undefined4 *)(DAT_08021094 + 0x24));
    soft_float32_multiply(uVar5,uVar7);
    uVar4 = float32_to_uint32();
    *DAT_0802109c = uVar4;
  }
  iVar6 = is_dc_power_mode();
  if (iVar6 == 0) {
    if ((((*(uint *)(DAT_08021074 + 0x40) < 6) || (399 < *(ushort *)(DAT_080210a0 + 0x3a))) ||
        (*DAT_080210a0 != '\x01')) || (*(char *)(DAT_08021074 + 4) != '\x01')) {
      *DAT_080210a8 = 0;
      *DAT_080210a4 = 0;
      *(short *)(DAT_08021074 + 0x34) =
           (short)(((uint)*DAT_08021098 * 5 + (uint)*(ushort *)(DAT_08021074 + 0x34) * 5) / 10);
    }
    else {
      *DAT_080210a4 = *DAT_080210a4 + (uint)*DAT_08021098;
      puVar2 = DAT_080210a8;
      *DAT_080210a8 = *DAT_080210a8 + 1;
      puVar1 = DAT_080210a4;
      if (0x10 < *puVar2) {
        *DAT_080210a4 = *DAT_080210a4 >> 4;
        *(short *)(DAT_08021074 + 0x34) =
             (short)((*puVar1 + (uint)*(ushort *)(DAT_08021074 + 0x34) * 9) / 10);
        *DAT_080210a4 = 0;
        *DAT_080210a8 = 0;
      }
    }
  }
  else {
    *(ushort *)(DAT_08021074 + 0x34) = *DAT_08021098;
  }
  *(short *)(DAT_08021074 + 0x36) =
       (short)(((uint)*DAT_0802109c * 5 + (uint)*(ushort *)(DAT_08021074 + 0x36) * 5) / 10);
  if (*DAT_080210a8 == 0) {
    dispatch_output_feedback();
  }
  if ((*DAT_080210a0 == '\x01') && (*(char *)(DAT_08021074 + 4) == '\x03')) {
    /* Co display field at runtime +0x3A. This DC Power path
     * copies charge current directly. The other paths mix 20%
     * of the selected current magnitude with 80% of the old value. */
    *(undefined2 *)(DAT_08021074 + 0x3a) = *(undefined2 *)(DAT_08021074 + 0x34);
  }
  else {
    iVar6 = is_dc_power_mode();
    if (((iVar6 == 0) && (iVar6 = is_battery_discharge_task_selected(), iVar6 != 0)) ||
       (*(char *)(DAT_08021074 + 4) == '\x02')) {
      *(short *)(DAT_08021074 + 0x3a) =
           (short)(((uint)*(ushort *)(DAT_08021074 + 0x36) * 2 +
                   (uint)*(ushort *)(DAT_08021074 + 0x3a) * 8) / 10);
    }
    else {
      *(short *)(DAT_08021074 + 0x3a) =
           (short)(((uint)*(ushort *)(DAT_08021074 + 0x34) * 2 +
                   (uint)*(ushort *)(DAT_08021074 + 0x3a) * 8) / 10);
    }
  }
  pbVar3 = DAT_080210ac;
  if ((*DAT_080210a0 == '\x01') && (*(char *)(DAT_08021074 + 4) == '\x03')) {
    if (*(ushort *)(DAT_08021074 + 0x3a) < 0x32c9) {
      if (*DAT_080210ac != 0) {
        *DAT_080210ac = *DAT_080210ac - 1;
      }
    }
    else {
      *DAT_080210ac = *DAT_080210ac + 1;
      if (99 < *pbVar3) {
        stop_charger_output_and_clear_mode();
        *DAT_080210b0 = 10;
        if (*DAT_080210b4 == 0) {
          *DAT_080210b4 = 3;
          *DAT_080210b8 = *(undefined2 *)(DAT_08021074 + 0x3a);
          *DAT_080210bc = 0;
        }
      }
    }
  }
  else {
    *DAT_080210ac = 0;
    if (13000 < *(ushort *)(DAT_08021074 + 0x3a)) {
      stop_charger_output_and_clear_mode();
      *DAT_080210b0 = 10;
      if (*DAT_080210b4 == 0) {
        *DAT_080210b4 = 4;
        *DAT_080210b8 = *(undefined2 *)(DAT_08021074 + 0x3a);
        *DAT_080210bc = 0;
      }
    }
  }
  return;
}

/* 0x08020D1C - Compare detected balance connection and cell count with the task state on every SysTick. */
undefined4 check_balance_connection_during_task(char *charger_runtime,char *primary_settings)

{
  ushort previous_mismatch_count;
  ushort *mismatch_count_slot;
  
  detect_balance_connector_cells(charger_runtime,primary_settings);
  mismatch_count_slot = balance_mismatch_tick_count_ptr_08020d90;
  if (((*primary_settings == '\x01') &&
      (((charger_runtime[0x4b] != charger_runtime[0x4a] || (primary_settings[1] != primary_settings[3])) && (charger_runtime[4] != '\x03'))))
     && (charger_runtime[4] != '\x05')) {
    previous_mismatch_count = *balance_mismatch_tick_count_ptr_08020d90;
    *balance_mismatch_tick_count_ptr_08020d90 = *balance_mismatch_tick_count_ptr_08020d90 + 1;
    /* Post-increment comparison triggers on the 1002nd consecutive
     * mismatch. Fault 0x10 reads "Balance Connection Error!" in English. */
    if (1000 < previous_mismatch_count) {
      *mismatch_count_slot = 0;
      if ((byte)charger_runtime[1] < 0xaa) {
        if (*charger_runtime != '\0') {
          disable_pb5_and_clear_output_pwm();
          return 0x10;
        }
      }
      else {
        disable_pb5_and_clear_output_pwm();
        *charger_runtime = -2;
      }
    }
  }
  else {
    *balance_mismatch_tick_count_ptr_08020d90 = 0;
  }
  return 0;
}

/* 0x0801E56C - Run the selected regulator from current measurement processing. */
void dispatch_output_feedback(void)

{
  int iVar1;
  
  if (*DAT_0801e628 == '\x01') {
    iVar1 = is_dc_power_mode();
    if (iVar1 == 0) {
      iVar1 = is_battery_discharge_task_selected();
      if ((iVar1 == 0) &&
         ((*DAT_0801e62c == '\x01' ||
          ((((*DAT_0801e62c == -0x56 && (*DAT_0801e630 == '\0')) && ((byte)DAT_0801e628[2] < 4)) ||
           ((*DAT_0801e62c == -0x56 && (3 < (byte)DAT_0801e628[2])))))))) {
        if (((*DAT_0801e634 == '\0') || (*DAT_0801e634 == '\x01')) ||
           ((*DAT_0801e634 == '\x02' || (iVar1 = is_nickel_chemistry_selected(), iVar1 != 0)))) {
          update_charge_current_pwm(DAT_0801e62c,DAT_0801e63c,*charge_current_request_ma_ptr_0801e638,*(undefined2 *)(DAT_0801e62c + 0x34))
          ;
        }
      }
      else if ((*DAT_0801e62c == '\x05') && (*DAT_0801e640 == '\x02')) {
        update_discharge_current_pwm(DAT_0801e62c,*charge_current_request_ma_ptr_0801e638,*(undefined2 *)(DAT_0801e62c + 0x36));
      }
      else if (*DAT_0801e62c == '\x03') {
        update_discharge_current_pwm(DAT_0801e62c,*charge_current_request_ma_ptr_0801e638,*(undefined2 *)(DAT_0801e62c + 0x36));
      }
    }
    else if (*DAT_0801e62c == '\x02') {
      update_dc_power_cc_cv(DAT_0801e62c,DAT_0801e628);
    }
  }
  return;
}

/* 0x0801E058 - Update the output power budget in mW.
 * The USB-C branch requires bit 0 of both raw status bytes to be set.
 * It displays V * I as input capacity and uses (input mW - 2000) * 0.8
 * for the candidate budget. At 20 V / 5 A this gives 78.4 W. */
void update_charger_power_budget(void)

{
  undefined4 usb_pd_budget_multiplier_f32;
  uint *budget_mw;
  undefined4 net_input_mw_f32;
  uint candidate_budget_mw;
  uint dc_limit_mw;
  undefined8 net_dc_input_mw_f64;
  const usb_pd_input_status_t *status = usb_pd_decoded_status_ptr_0801e14c;
  
  usb_pd_budget_multiplier_f32 = usb_pd_budget_multiplier_f32_0801e148;
  if (((status->status_reg_10 & 1) == 0) || ((status->status_reg_11 & 1) == 0)) {
    net_dc_input_mw_f64 = int32_to_float64(((uint)*(ushort *)(DAT_0801e164 + 8) * 12000) / 1000 - 2000);
    soft_float64_multiply((int)net_dc_input_mw_f64,(int)((ulonglong)net_dc_input_mw_f64 >> 0x20),DAT_0801e168,DAT_0801e16c);
    candidate_budget_mw = float64_to_uint32();
    dc_limit_mw = *(int *)(DAT_0801e170 + 4) * 1000;
    if (dc_limit_mw < candidate_budget_mw) {
      *charger_power_budget_mw_ptr_0801e154 = dc_limit_mw;
    }
    else {
      *charger_power_budget_mw_ptr_0801e154 = candidate_budget_mw;
    }
    if (DAT_0801e174 < *charger_power_budget_mw_ptr_0801e154) {
      *charger_power_budget_mw_ptr_0801e154 = DAT_0801e174;
    }
  }
  else {
    *usb_pd_contract_power_mw_ptr_0801e150 =
         (int)((uint)status->contract_voltage_mv * (uint)status->contract_current_ma) /
         1000;
    net_input_mw_f32 = int32_to_float32((int)((uint)status->contract_voltage_mv *
                              (uint)status->contract_current_ma) / 1000 + -2000);
    soft_float32_multiply(net_input_mw_f32,usb_pd_budget_multiplier_f32);
    candidate_budget_mw = float32_to_uint32();
    budget_mw = charger_power_budget_mw_ptr_0801e154;
    *charger_power_budget_mw_ptr_0801e154 = candidate_budget_mw;
    if (usb_pd_power_budget_ceiling_mw_0801e158 < *budget_mw) {
      *charger_power_budget_mw_ptr_0801e154 = usb_pd_power_budget_ceiling_mw_0801e158;
    }
    *usb_pd_power_budget_cached_ptr_0801e15c = '\x01';
    *cached_usb_pd_power_budget_mw_ptr_0801e160 = *charger_power_budget_mw_ptr_0801e154;
  }
  if (*usb_pd_power_budget_cached_ptr_0801e15c != '\0') {
    *charger_power_budget_mw_ptr_0801e154 = *cached_usb_pd_power_budget_mw_ptr_0801e160;
  }
  return;
}

/* 0x0801DE1C - Start the discharge leg of a NiMH/NiCd cycle.
 * Select the 10 kHz PWM profile, reset discharge feedback state, start
 * TIM1, assert PB5 (B6NEO_OUTPUT_ENABLE_PIN) and set a 10 ms service interval.
 * The caller supplies the cutoff and moves the runtime state to 3. */
void start_nickel_cycle_discharge(void)

{
  int iVar1;
  
  set_output_pwm_period_profile(1);
  iVar1 = charger_runtime_addr_0801de6c;
  *(undefined2 *)(charger_runtime_addr_0801de6c + 0x54) = 0;
  *(undefined4 *)(iVar1 + 0x58) = 0;
  *(undefined2 *)(iVar1 + 0x44) = 0;
  *(undefined2 *)(iVar1 + 0x46) = 0;
  *(undefined1 *)(iVar1 + 0x4b) = *(undefined1 *)(iVar1 + 0x4a);
  *DAT_0801de70 = 0;
  update_charge_pack_voltage_ceiling(charger_runtime_addr_0801de6c,battery_task_settings_addr_0801de74);
  iVar1 = charger_runtime_addr_0801de6c;
  *(undefined1 *)(charger_runtime_addr_0801de6c + 4) = 2;
  *(undefined1 *)(iVar1 + 1) = 0;
  start_output_pwm_channels();
  *gpiob_bsrr_addr_0801de78 = 0x20;
  *battery_task_interval_ms_ptr_0801de7c = 10;
  return;
}

bool service_discharge_and_stop_at_cutoff(undefined1 *param_1,undefined4 param_2)

{
  int iVar1;

  iVar1 = update_discharge_current_request(param_1,param_2);
  if (iVar1 != 0) {
    disable_pb5_and_clear_output_pwm();
    *param_1 = 0xfe;
  }
  return iVar1 != 0;
}

void step_battery_discharge_task(void)

{
  byte bVar1;
  undefined4 uVar2;
  int iVar3;

  bVar1 = *DAT_0800ce04;
  if (bVar1 == 5) {
    iVar3 = step_internal_resistance_test(DAT_0800ce04);
    if (iVar3 != 0) {
      *DAT_0800ce04 = 6;
      uVar2 = HAL_GetTick();
      *DAT_0800ce0c = uVar2;
      *gpiob_bsrr_addr_0800ce10 = 0x20;
    }
  }
  else if (bVar1 < 6) {
    if (bVar1 == 0) {
      prepare_internal_resistance_test();
      DAT_0800ce04[4] = 2;
    }
    else if (bVar1 == 3) {
      service_discharge_and_stop_at_cutoff(DAT_0800ce04,DAT_0800ce08);
    }
  }
  else if (bVar1 == 6) {
    iVar3 = elapsed_hal_ticks(*DAT_0800ce0c);
    if (400 < iVar3) {
      start_battery_discharge_output(DAT_0800ce04,DAT_0800ce08);
      *DAT_0800ce04 = 3;
    }
  }
  else if (bVar1 == 0xfe) {
    *DAT_0800ce08 = 0;
  }
  return;
}

undefined4 update_discharge_current_request(int param_1,int param_2)

{
  ushort uVar1;
  ushort uVar2;
  byte bVar3;
  int iVar4;
  uint uVar5;
  uint uVar6;

  if (*(char *)(param_1 + 0x4a) == '\x01') {
    *(undefined1 *)(param_1 + 0x32) = 2;
  }
  else {
    *(undefined1 *)(param_1 + 0x32) = 0;
  }
  uVar5 = (uint)((10000 - *(int *)(param_1 + 0x58)) * 1000) / (uint)*(ushort *)(param_1 + 0x30);
  if (uVar5 < *(ushort *)(param_2 + 0x3c)) {
    uVar6 = uVar5 & 0xffff;
  }
  else {
    uVar6 = (uint)*(ushort *)(param_2 + 0x3c);
  }
  *DAT_0800cf7c = uVar6;
  if (*DAT_0800cf80 == '\0') {
    *DAT_0800cf84 = (ushort)uVar6;
    if (*(char *)(param_1 + 0x4a) == '\0') {
      if ((int)(uint)*(ushort *)(param_1 + 0x30) <
          (int)((uint)*DAT_0800cf8c + (uint)*(byte *)(param_2 + 1) * -10)) {
        bVar3 = *DAT_0800cf88;
        *DAT_0800cf88 = *DAT_0800cf88 + 1;
        if (4 < bVar3) {
          *DAT_0800cf80 = '\x01';
        }
      }
      else {
        *DAT_0800cf88 = 0;
      }
    }
    else if (*(ushort *)(param_1 + 0x2e) < *(ushort *)(param_2 + 0x3e)) {
      bVar3 = *DAT_0800cf88;
      *DAT_0800cf88 = *DAT_0800cf88 + 1;
      if (4 < bVar3) {
        *DAT_0800cf80 = '\x01';
      }
    }
    else {
      *DAT_0800cf88 = 0;
    }
  }
  else if (*DAT_0800cf80 == '\x01') {
    if (*(char *)(param_1 + 0x4a) == '\0') {
      uVar1 = *DAT_0800cf8c;
      uVar2 = *(ushort *)(param_1 + 0x30);
    }
    else {
      uVar1 = *(ushort *)(param_2 + 0x3e);
      uVar2 = *(ushort *)(param_1 + 0x2e);
    }
    if (uVar1 < uVar2) {
      *DAT_0800cf84 = *DAT_0800cf84 + 10;
    }
    else if ((uVar2 < uVar1) && (0x32 < *DAT_0800cf84)) {
      *DAT_0800cf84 = *DAT_0800cf84 - 0x14;
    }
    if (uVar5 < *(ushort *)(param_2 + 0x3c)) {
      if (uVar5 < *(ushort *)(param_1 + 0x36)) {
        *DAT_0800cf80 = '\0';
      }
    }
    else if (*(ushort *)(param_2 + 0x3c) < *(ushort *)(param_1 + 0x36)) {
      *DAT_0800cf80 = '\0';
    }
    if (*(uint *)(param_1 + 0x40) < 5) {
      return 0;
    }
    if (*(ushort *)(param_1 + 0x36) < 200) {
      iVar4 = check_battery_voltage_cutoff(param_1,param_2,1);
      if (iVar4 == 0) {
        if (*(char *)(param_1 + 0x56) != '\0') {
          *(char *)(param_1 + 0x56) = *(char *)(param_1 + 0x56) + -1;
        }
      }
      else {
        bVar3 = *(char *)(param_1 + 0x56) + 1;
        *(byte *)(param_1 + 0x56) = bVar3;
        if (100 < bVar3) {
          *(undefined1 *)(param_1 + 0x56) = 0;
          return 1;
        }
      }
    }
  }
  return 0;
}

void start_battery_discharge_output(undefined4 param_1,undefined4 param_2)

{
  int iVar1;

  initialize_battery_output_feedback(param_1,param_2,1);
  *DAT_0800cfc4 = 100;
  iVar1 = DAT_0800cfc8;
  *(undefined1 *)(DAT_0800cfc8 + 4) = 2;
  *(undefined1 *)(iVar1 + 1) = 0;
  start_output_pwm_channels();
  *gpiob_bsrr_addr_0800cfcc = 0x20;
  *DAT_0800cfd0 = 10;
  return;
}

/* 0x0800DA5C (FUN_0800da5c) - Validate the connected pack and request Battery Meter resistance mode 5. */
void try_start_battery_meter_resistance_test(int param_1)

{
  undefined4 *puVar1;
  int iVar2;
  lv_obj_t *uVar3;

  check_reversed_output_polarity_before_start();
  if (800 < *(ushort *)(DAT_0800db54 + 0x30)) {
    if (*(ushort *)(DAT_0800db54 + 0x30) < 0x6d61) {
      if (*(ushort *)(DAT_0800db54 + 0x30) < 0xdac) {
        *DAT_0800db58 = '\x03';
      }
      else {
        iVar2 = compare_with_tolerance(*(undefined2 *)(DAT_0800db54 + 0x4c),
                             *(undefined2 *)(DAT_0800db54 + 0x30),1000);
        if ((iVar2 == 0) || (*(char *)(DAT_0800db54 + 2) == '\0')) {
          if (*(ushort *)(DAT_0800db58 + 8) < 0x6d61) {
            if ((uint)*(ushort *)(DAT_0800db58 + 8) < *(uint *)(DAT_0800db5c + 0x14)) {
              *DAT_0800db58 = '\x17';
            }
            else if ((uint)*(ushort *)(DAT_0800db58 + 8) < *(int *)(DAT_0800db5c + 0x14) - 2000U) {
              *DAT_0800db60 = 1;
            }
            else {
              *DAT_0800db58 = '\0';
              *DAT_0800db64 = 0;
            }
          }
          else {
            *DAT_0800db58 = '\x18';
          }
        }
        else {
          *DAT_0800db58 = '\x03';
        }
      }
    }
    else {
      *DAT_0800db58 = '\x05';
    }
    if (*DAT_0800db58 == '\0') {
      stop_charger_output_and_clear_mode();
      *DAT_0800db68 = 1;
      *DAT_0800db6c = *(undefined2 *)(DAT_0800db58 + 8);
      *DAT_0800db70 = 1;
      *(undefined1 *)(DAT_0800db54 + 4) = 5;
      *battery_meter_status_ptr_0800db74 = 1;
    }
    else if (param_1 == 1) {
      uVar3 = build_output_validation_fault_dialog((lv_obj_t *)(*DAT_0800db78));
      puVar1 = DAT_0800db7c;
      *DAT_0800db7c = uVar3;
      lv_mbox_stop_auto_close(*puVar1);
      *DAT_0800db80 = *DAT_0800db7c;
      *DAT_0800db64 = 10;
    }
  }
  return;
}

undefined8 service_balance_discharge_pwm(undefined4 param_1,undefined4 param_2)

{
  byte *pbVar1;
  undefined4 uVar2;
  undefined4 uVar3;
  uint uVar4;
  uint uVar5;
  uint uVar6;
  undefined8 uVar7;

  pbVar1 = DAT_0800dea0;
  *DAT_0800dea0 = *DAT_0800dea0 + 1;
  if (99 < *pbVar1) {
    *pbVar1 = 0;
    pbVar1 = DAT_0800dea4;
    *DAT_0800dea4 = *DAT_0800dea4 + 1;
    if (0xb < *pbVar1) {
      *pbVar1 = 0;
    }
    *DAT_0800deac = *DAT_0800dea8 / 100;
    *DAT_0800dea8 = 0;
  }
  if (*(char *)(DAT_0800deb0 + 0x32) == '\x04') {
    *DAT_0800deb4 = 1;
  }
  else if (*(byte *)(DAT_0800deb0 + 0xa4) < *DAT_0800dea0) {
    if (*(char *)(DAT_0800deb0 + 0x32) == '\0') {
      *DAT_0800deb4 = 0;
      *DAT_0800deb8 = 0;
    }
    else {
      *DAT_0800deb4 = 1;
      if ((*(char *)(DAT_0800deb0 + 0x33) != '\0') && (*(char *)(DAT_0800deb0 + 0x32) == '\x02')) {
        param_1 = int32_to_float32((uint)*(ushort *)(DAT_0800deb0 + 0x2c) +
                               (uint)*(ushort *)(DAT_0800deb0 + 0x2e));
        uVar2 = soft_float32_divide(param_1,0x40000000);
        uVar3 = soft_float32_divide(uVar2,DAT_0800dec8);
        soft_float32_multiply(uVar3,DAT_0800decc);
        uVar7 = float32_to_float64();
        soft_float64_multiply((int)uVar7,(int)((ulonglong)uVar7 >> 0x20),0x66666666,DAT_0800ded0,param_1,
                     uVar2,uVar3);
        uVar2 = float64_to_float32();
        uVar3 = soft_float32_add(*DAT_0800ded4,uVar2);
        *DAT_0800ded4 = uVar3;
        uVar2 = soft_float32_add(*DAT_0800ded8,uVar2);
        *DAT_0800ded8 = uVar2;
        uVar5 = 0;
        uVar6 = 0;
        for (uVar4 = 0; uVar4 < *(byte *)(DAT_0800deb0 + 2); uVar4 = uVar4 + 1 & 0xff) {
          if (((uint)*(byte *)(DAT_0800deb0 + 0x33) & 1 << uVar4) != 0) {
            uVar5 = *(ushort *)(DAT_0800deb0 + 8 + uVar4 * 2) + uVar5 & 0xffff;
            uVar6 = uVar6 + 1 & 0xffff;
          }
        }
        param_2 = uint32_to_float32(uVar5);
        uVar2 = int32_to_float32(uVar5 / uVar6);
        uVar2 = soft_float32_divide(uVar2,DAT_0800dec8);
        uVar2 = soft_float32_multiply(uVar2,param_2);
        uVar3 = uint32_to_float32(*DAT_0800dea8);
        soft_float32_add(uVar3,uVar2);
        uVar4 = float32_to_uint32();
        *DAT_0800dea8 = uVar4;
      }
      *DAT_0800deb8 = *(undefined1 *)(DAT_0800deb0 + 0x33);
    }
  }
  else {
    *DAT_0800deb8 = 0;
    if (*(char *)(DAT_0800deb0 + 0x32) == '\0') {
      *(undefined1 *)(DAT_0800deb0 + 0x33) = 0;
    }
    else if (*(char *)(DAT_0800deb0 + 0x32) == '\x01') {
      *DAT_0800debc = 0;
      for (uVar4 = 0; uVar4 < *(byte *)(DAT_0800deb0 + 2); uVar4 = uVar4 + 1 & 0xff) {
        if (((*(ushort *)(DAT_0800dec4 + (uint)*(byte *)(DAT_0800dec0 + 2) * 2) <
              *(ushort *)(DAT_0800deb0 + 8 + uVar4 * 2)) ||
            (*(char *)(DAT_0800dec0 + 0xb) == '\x02')) || (*(char *)(DAT_0800dec0 + 0xb) == '\x03'))
        {
          if ((*(ushort *)(DAT_0800deb0 + 0x2e) + 8 <
               (uint)*(ushort *)(DAT_0800deb0 + 8 + uVar4 * 2)) ||
             (*(ushort *)(DAT_0800dec0 + 0x3e) + 5 < (uint)*(ushort *)(DAT_0800deb0 + 8 + uVar4 * 2)
             )) {
            *DAT_0800debc = (byte)(1 << uVar4) | *DAT_0800debc;
          }
          else if ((uint)*(ushort *)(DAT_0800deb0 + 8 + uVar4 * 2) <
                   *(ushort *)(DAT_0800deb0 + 0x2e) + 4) {
            *DAT_0800debc = *DAT_0800debc & ~(byte)(1 << uVar4);
          }
        }
        else {
          *DAT_0800debc = *DAT_0800debc & ~(byte)(1 << uVar4);
        }
      }
      for (uVar4 = (uint)*(byte *)(DAT_0800deb0 + 2); uVar4 < 6; uVar4 = uVar4 + 1 & 0xff) {
        *DAT_0800debc = *DAT_0800debc & ~(byte)(1 << uVar4);
      }
      *(byte *)(DAT_0800deb0 + 0x33) = *DAT_0800debc;
    }
    else if (*(char *)(DAT_0800deb0 + 0x32) == '\x02') {
      *DAT_0800debc = 0;
      for (uVar4 = 0; uVar4 < *(byte *)(DAT_0800deb0 + 2); uVar4 = uVar4 + 1 & 0xff) {
        if (*(ushort *)(DAT_0800dec0 + 0x3e) < *(ushort *)(DAT_0800deb0 + 8 + uVar4 * 2)) {
          *DAT_0800debc = (byte)(1 << uVar4) | *DAT_0800debc;
        }
        else if ((int)(uint)*(ushort *)(DAT_0800deb0 + 8 + uVar4 * 2) <
                 (int)(*(ushort *)(DAT_0800dec0 + 0x3e) - 4)) {
          *DAT_0800debc = *DAT_0800debc & ~(byte)(1 << uVar4);
        }
      }
      for (uVar4 = (uint)*(byte *)(DAT_0800deb0 + 2); uVar4 < 6; uVar4 = uVar4 + 1 & 0xff) {
        *DAT_0800debc = *DAT_0800debc & ~(byte)(1 << uVar4);
      }
      *(byte *)(DAT_0800deb0 + 0x33) = *DAT_0800debc;
    }
    else if (*(char *)(DAT_0800deb0 + 0x32) == '\x05') {
      *(char *)(DAT_0800deb0 + 0x33) = (char)(1 << ((int)(uint)*DAT_0800dea4 >> 1));
    }
    *DAT_0800deb4 = 0;
  }
  set_balance_discharge_mask(*DAT_0800deb8);
  return CONCAT44(param_2,param_1);
}

void update_balance_discharge_duty(int param_1,int param_2,char *param_3)

{
  byte *pbVar1;
  uint *puVar2;
  int *piVar3;
  ushort *puVar4;
  undefined2 *puVar5;
  undefined2 uVar6;
  uint uVar7;
  undefined4 uVar8;
  undefined4 uVar9;
  bool bVar10;
  char cVar11;
  undefined8 uVar12;

  if (*param_3 == '\0') {
    *DAT_0800e0b0 = 0;
    *DAT_0800e0b4 = 0;
    *DAT_0800e0b8 = 0;
  }
  cVar11 = 1 < *(byte *)(param_2 + 4);
  if (*(byte *)(param_2 + 4) == 2) {
    if ((((*DAT_0800e0bc < (uint)*(ushort *)(param_3 + 0x3c)) && (3 < *(uint *)(param_2 + 0x3c))) &&
        (100 < *(ushort *)(param_2 + 0x36))) || (*DAT_0800e0c0 == '\x01')) {
      uVar12 = uint32_to_float64((uint)*(ushort *)(param_3 + 0x3c) - *DAT_0800e0bc);
      soft_float64_multiply((int)uVar12,(int)((ulonglong)uVar12 >> 0x20),DAT_0800e0c4,DAT_0800e0c8);
      uVar7 = float64_to_uint32();
      puVar2 = DAT_0800e0b0;
      *DAT_0800e0b0 = uVar7;
      if (0x38 < *puVar2) {
        *puVar2 = 0x38;
      }
      *(char *)(param_2 + 0xa4) = 'd' - (char)*DAT_0800e0b0;
      puVar4 = DAT_0800e0cc;
      *DAT_0800e0cc = *(short *)(param_2 + 0x36) + *DAT_0800e0b8;
      piVar3 = DAT_0800e0b4;
      if (*puVar4 < *(ushort *)(param_3 + 0x3c)) {
        *DAT_0800e0b4 = *DAT_0800e0b4 + -1;
        if (*piVar3 < -0x28) {
          *piVar3 = -0x28;
        }
        *DAT_0800e0b8 = *DAT_0800e0b8 + 10;
      }
      else {
        *DAT_0800e0b8 = *DAT_0800e0b8 + -10;
        piVar3 = DAT_0800e0b4;
        *DAT_0800e0b4 = *DAT_0800e0b4 + 1;
        if (0x28 < *piVar3) {
          *piVar3 = 0x28;
        }
      }
      *(char *)(param_2 + 0xa4) = *(char *)(param_2 + 0xa4) + (char)*DAT_0800e0b4;
    }
    else {
      *(undefined1 *)(param_2 + 0xa4) = 100;
    }
  }
  else {
    uVar8 = uint32_to_float32(*(undefined2 *)(param_2 + 0x2c));
    uVar8 = soft_float32_divide(uVar8,DAT_0800e0d0);
    uVar9 = uint32_to_float32(*(undefined2 *)(param_2 + 0x34));
    uVar8 = soft_float32_divide(uVar9,uVar8);
    soft_float32_multiply(uVar8,DAT_0800e0d4);
    uVar6 = float32_to_uint32();
    puVar5 = DAT_0800e0d8;
    *DAT_0800e0d8 = uVar6;
    uVar12 = uint32_to_float64(*puVar5);
    compare_float64_flags((int)uVar12,(int)((ulonglong)uVar12 >> 0x20),DAT_0800e0dc,DAT_0800e0e0);
    if (cVar11 == '\0') {
      *DAT_0800e0d8 = 0x2c;
    }
    uint32_to_float32(*DAT_0800e0d8);
    bVar10 = true;
    compare_float32_reversed_flags();
    if (!(bool)cVar11 || bVar10) {
      *DAT_0800e0d8 = 0;
    }
    if ((int)((uint)*(ushort *)(param_2 + 0x2c) - (uint)*(ushort *)(param_2 + 0x2e)) < 0x1f) {
      *(char *)(param_2 + 0xa4) = 'd' - (char)*DAT_0800e0d8;
    }
    else {
      *(undefined1 *)(param_2 + 0xa4) = 0;
    }
  }
  cVar11 = 599 < *(ushort *)(param_1 + 0xc);
  if (*(ushort *)(param_1 + 0xc) < 0x259) {
    *(undefined1 *)(param_2 + 0xa5) = 0;
  }
  else {
    *(char *)(param_2 + 0xa5) = (char)((int)(*(ushort *)(param_1 + 0xc) - 600) / 3);
    uVar12 = uint32_to_float64(*(undefined1 *)(param_2 + 0xa5));
    compare_float64_flags((int)uVar12,(int)((ulonglong)uVar12 >> 0x20),DAT_0800e0dc,DAT_0800e0e0);
    if (cVar11 == '\0') {
      *(undefined1 *)(param_2 + 0xa5) = 0x2c;
    }
  }
  pbVar1 = (byte *)(param_2 + 0xa4);
  *pbVar1 = *pbVar1 + *(char *)(param_2 + 0xa5);
  if (*pbVar1 < 10) {
    *pbVar1 = 10;
  }
  if (0x5a < *pbVar1) {
    *pbVar1 = 0x5a;
  }
  return;
}

void update_discharge_current_pwm(char *param_1,int param_2,int param_3)

{
  if (param_3 < param_2 + -10) {
    if (*param_1 == '\x05') {
      if (*(ushort *)(param_1 + 0x30) < 16000) {
        *(short *)(param_1 + 0x54) = *(short *)(param_1 + 0x54) + 10;
      }
      else {
        *(short *)(param_1 + 0x54) = *(short *)(param_1 + 0x54) + 5;
      }
    }
    else {
      *(short *)(param_1 + 0x54) = *(short *)(param_1 + 0x54) + 1;
    }
  }
  else if ((param_2 + 0x32 < param_3) && (*(short *)(param_1 + 0x54) != 0)) {
    *(short *)(param_1 + 0x54) = *(short *)(param_1 + 0x54) + -1;
  }
  if (*DAT_0800e240 < *(ushort *)(param_1 + 0x54)) {
    *(ushort *)(param_1 + 0x54) = *DAT_0800e240;
  }
  else if (*(ushort *)(param_1 + 0x54) < 0x1e) {
    param_1[0x54] = '\x1e';
    param_1[0x55] = '\0';
  }
  write_output_pwm_compares(2,0,*(undefined2 *)(param_1 + 0x54));
  return;
}

/* 0x0800E244 - Use measured current to adjust the PWM command and update TIM1 compares.
 * Called via dispatch_output_feedback after ADC current calibration. */
void update_charge_current_pwm(int charger_runtime,char *pwm_mode,int requested_ma,int measured_ma)

{
  byte *pbVar1;
  int iVar2;
  ushort uVar3;
  undefined2 uVar4;

  uVar4 = 0;
  uVar3 = 0;
  if ((measured_ma < requested_ma + -10) && (*(ushort *)(charger_runtime + 0x54) <= *DAT_0800e3ac)) {
    *(short *)(charger_runtime + 0x54) = *(short *)(charger_runtime + 0x54) + 1;
  }
  else if ((requested_ma + 0x32 < measured_ma) && (0x1e < *(ushort *)(charger_runtime + 0x54))) {
    *(short *)(charger_runtime + 0x54) = *(short *)(charger_runtime + 0x54) + -1;
  }
  pbVar1 = DAT_0800e3b0;
  if (*DAT_0800e3ac < *(ushort *)(charger_runtime + 0x54)) {
    DAT_0800e3b0[1] = 0;
    *(ushort *)(charger_runtime + 0x54) = *DAT_0800e3ac;
    *pbVar1 = *pbVar1 + 1;
    if ((0x14 < *pbVar1) && (*pwm_mode == '\0')) {
      iVar2 = is_dc_power_mode();
      if ((iVar2 == 0) ||
         ((uint)*(ushort *)(DAT_0800e3b8 + 0x46) <= ((uint)*(ushort *)(DAT_0800e3b4 + 8) * 0xc) / 10
         )) {
        *pwm_mode = '\x01';
      }
      else {
        *pwm_mode = '\x01';
      }
      *(undefined2 *)(charger_runtime + 0x54) = 0x1e;
    }
  }
  else if (*pwm_mode == '\0') {
    if (*(ushort *)(charger_runtime + 0x54) < 0x1f) {
      *DAT_0800e3b0 = 0;
      pbVar1[1] = 0;
      *(undefined2 *)(charger_runtime + 0x54) = 0x1e;
    }
  }
  else if (*pwm_mode == '\x01') {
    if (*(ushort *)(charger_runtime + 0x54) < 0x1f) {
      *DAT_0800e3b0 = 0;
      *(undefined2 *)(charger_runtime + 0x54) = 0x1e;
      pbVar1[1] = pbVar1[1] + 1;
      if (1 < pbVar1[1]) {
        *pwm_mode = '\0';
        *(ushort *)(charger_runtime + 0x54) = *DAT_0800e3ac;
      }
    }
    else if (*(short *)(charger_runtime + 0x54) == 0) {
      *DAT_0800e3b0 = 0;
      *(undefined2 *)(charger_runtime + 0x54) = 0;
      pbVar1[1] = pbVar1[1] + 1;
      if (1 < pbVar1[1]) {
        *pwm_mode = '\0';
        *(ushort *)(charger_runtime + 0x54) = *DAT_0800e3ac;
      }
    }
  }
  else {
    DAT_0800e3b0[1] = 0;
    pbVar1[1] = 0;
  }
  if (*pwm_mode == '\0') {
    uVar4 = *(undefined2 *)(charger_runtime + 0x54);
  }
  else {
    uVar3 = *(ushort *)(charger_runtime + 0x54);
  }
  if ((*DAT_0800e3bc == '\x02') && (100 < uVar3)) {
    uVar3 = 100;
  }
  write_output_pwm_compares(*pwm_mode,uVar4,uVar3);
  return;
}

/* 0x0800E740 - Compute the pack voltage ceiling from the cell target and configured count.
 * Add 5 mV per cell, or 10 mV per cell for a multi-cell pack without balance feedback. */
void update_charge_pack_voltage_ceiling(int charger_runtime,int task_settings)

{
  if (*(char *)(charger_runtime + 0x4a) == '\0') {
    if (*(char *)(task_settings + 1) == '\x01') {
      *charge_pack_voltage_ceiling_mv_ptr_0800e774 = *(short *)(task_settings + 0x3e) + 5;
    }
    else {
      *charge_pack_voltage_ceiling_mv_ptr_0800e774 = (ushort)*(byte *)(task_settings + 1) * (*(short *)(task_settings + 0x3e) + 10);
    }
  }
  else {
    *charge_pack_voltage_ceiling_mv_ptr_0800e774 = (ushort)*(byte *)(task_settings + 1) * (*(short *)(task_settings + 0x3e) + 5);
  }
  return;
}

/* 0x0800F400 - Set fault 6 for Capacity Limit or 7 for Time Limit when enabled. */
void check_session_capacity_and_time_limits(char *param_1,int param_2,char *param_3)

{
  if ((*param_3 != '\0') && (*param_1 == '\0')) {
    if (((*(ushort *)(param_2 + 0xe) <= *(ushort *)(param_3 + 0x44)) ||
        (*(ushort *)(param_2 + 0xe) <= *(ushort *)(param_3 + 0x46))) &&
       (*(char *)(param_2 + 9) != '\0')) {
      *param_1 = '\x06';
    }
    if ((*(char *)(param_2 + 10) != '\0') &&
       ((uint)*(ushort *)(param_2 + 0x10) * 0x3c <= *(uint *)(param_3 + 0x40))) {
      *param_1 = '\a';
    }
  }
  return;
}

/* 0x0800FA4C - Process charge/discharge status transitions into complete (0xAA)
 * or terminal (0xFE). Latch the status and snapshot the final pack/cell voltages.
 * Terminal state also requests output shutdown. The standalone Battery Meter
 * test handles its own completion in step_battery_meter_resistance_test. */
void service_battery_task_completion(int param_1)

{
  char *pcVar1;
  short sVar2;
  uint uVar3;

  pcVar1 = DAT_0800fbec;
  sVar2 = 0;
  if ((*DAT_0800fbec == -2) || ((*DAT_0800fbec == -0x56 && (*DAT_0800fbf0 != -0x56)))) {
    DAT_0800fbec[1] = *DAT_0800fbec;
    if (*pcVar1 == -2) {
      param_1 = stop_charger_output_and_clear_mode();
    }
    if (*DAT_0800fbf0 != -0x56) {
      *DAT_0800fbf4 = 1;
    }
    if ((*(byte *)(DAT_0800fbf8 + 2) < 4) && (*(char *)(DAT_0800fbf8 + 0xb) == '\x02')) {
      DAT_0800fbec[0x53] = DAT_0800fbec[0x52];
    }
    else if (param_1 == 1) {
      DAT_0800fbec[0x53] = 'd';
    }
    else if (param_1 == 2) {
      DAT_0800fbec[0x53] = '\0';
    }
    *(undefined2 *)(DAT_0800fbec + 0x50) = *(undefined2 *)(DAT_0800fbec + 0x4e);
    for (uVar3 = 0; uVar3 < 6; uVar3 = uVar3 + 1 & 0xff) {
      *(undefined2 *)(DAT_0800fbec + uVar3 * 2 + 0x20) =
           *(undefined2 *)(DAT_0800fbec + uVar3 * 2 + 8);
    }
    if ((param_1 == 1) || (param_1 == 4)) {
      if (DAT_0800fbec[0x4a] == '\x01') {
        for (uVar3 = 0; uVar3 < (byte)DAT_0800fbec[2]; uVar3 = uVar3 + 1 & 0xff) {
          if (*(ushort *)(DAT_0800fbf8 + 0x3e) < *(ushort *)(DAT_0800fbec + uVar3 * 2 + 0x20)) {
            *(undefined2 *)(DAT_0800fbec + uVar3 * 2 + 0x20) = *(undefined2 *)(DAT_0800fbf8 + 0x3e);
          }
          sVar2 = *(short *)(DAT_0800fbec + uVar3 * 2 + 0x20) + sVar2;
        }
        *(short *)(DAT_0800fbec + 0x50) = sVar2;
      }
      else if (((*(char *)(DAT_0800fbf8 + 2) != '\x04') && (*(char *)(DAT_0800fbf8 + 2) != '\x05'))
              && (*DAT_0800fbfc < *(ushort *)(DAT_0800fbec + 0x50))) {
        *(ushort *)(DAT_0800fbec + 0x50) = *DAT_0800fbfc;
      }
    }
    else if (param_1 == 2) {
      if (DAT_0800fbec[0x4a] == '\x01') {
        for (uVar3 = 0; uVar3 < (byte)DAT_0800fbec[2]; uVar3 = uVar3 + 1 & 0xff) {
          if (*(ushort *)(DAT_0800fbec + uVar3 * 2 + 0x20) < *(ushort *)(DAT_0800fbf8 + 0x3e)) {
            *(undefined2 *)(DAT_0800fbec + uVar3 * 2 + 0x20) = *(undefined2 *)(DAT_0800fbf8 + 0x3e);
          }
          sVar2 = *(short *)(DAT_0800fbec + uVar3 * 2 + 0x20) + sVar2;
        }
        *(short *)(DAT_0800fbec + 0x50) = sVar2;
      }
      else if (((*(char *)(DAT_0800fbf8 + 2) != '\x04') && (*(char *)(DAT_0800fbf8 + 2) != '\x05'))
              && (*(ushort *)(DAT_0800fbec + 0x50) < *DAT_0800fbfc)) {
        *(ushort *)(DAT_0800fbec + 0x50) =
             (ushort)*(byte *)(DAT_0800fbf8 + 1) * *(short *)(DAT_0800fbf8 + 0x3e);
      }
    }
  }
  *DAT_0800fbf0 = *DAT_0800fbec;
  return;
}

/* 0x0800FE70 - Check faults, then advance the chemistry-specific battery task. */
void step_battery_charge_discharge(void)

{
  const battery_task_settings_prefix_t *settings =
      (const battery_task_settings_prefix_t *)(uintptr_t)battery_task_settings_addr_0800fed4;
  int iVar1;

  iVar1 = check_battery_task_faults(charger_runtime_ptr_0800fed8,battery_task_settings_addr_0800fed4,0);
  if (iVar1 != 0) {
    disable_pb5_and_clear_output_pwm();
    if ((byte)charger_runtime_ptr_0800fed8[1] < 0xaa) {
      *charger_fault_code_ptr_0800fedc = (char)iVar1;
    }
    else if (0xa9 < (byte)charger_runtime_ptr_0800fed8[1]) {
      *charger_runtime_ptr_0800fed8 = 0xfe;
    }
  }
  switch ((battery_chemistry_t)settings->chemistry) {
  case BATTERY_CHEMISTRY_LIPO:
  case BATTERY_CHEMISTRY_LI_ION:
  case BATTERY_CHEMISTRY_LIFE:
  case BATTERY_CHEMISTRY_LIHV:
    dispatch_lithium_task_mode();
    break;
  case BATTERY_CHEMISTRY_NIMH:
  case BATTERY_CHEMISTRY_NICD:
    dispatch_nickel_task_mode();
    break;
  case BATTERY_CHEMISTRY_LEAD_ACID:
    dispatch_lead_acid_task_mode();
  }
  return;
}

/* 0x0800FEE0 - Rate-limit battery task state updates using the configurable HAL-tick interval. */
void service_battery_task_control(void)

{
  int iVar1;
  undefined4 uVar2;

  if (*DAT_0800ff2c == '\x01') {
    iVar1 = elapsed_hal_ticks(*last_battery_task_tick_ptr_0800ff30);
    /* Startup interval is 20 ms. Task state machines can change it. */
    if ((int)(uint)*battery_task_interval_ms_ptr_0800ff34 <= iVar1) {
      uVar2 = HAL_GetTick();
      *last_battery_task_tick_ptr_0800ff30 = uVar2;
      iVar1 = is_dc_power_mode();
      if (iVar1 == 0) {
        if (*(char *)(DAT_0800ff38 + 4) == '\x05') {
          /* Mode 5 is the standalone Battery Meter measurement. */
          step_battery_meter_resistance_test();
        }
        else {
          step_battery_charge_discharge();
        }
      }
    }
  }
  else {
    uVar2 = HAL_GetTick();
    *last_battery_task_tick_ptr_0800ff30 = uVar2;
  }
  service_battery_task_completion();
  return;
}

undefined4 check_battery_voltage_cutoff(int param_1,int param_2,int param_3)

{
  if (param_3 == 0) {
    if (*(char *)(param_1 + 0x4a) == '\0') {
      if (*(char *)(param_2 + 1) == '\x01') {
        if (*(ushort *)(param_2 + 0x3e) < *(ushort *)(param_1 + 0x30)) {
          return 1;
        }
      }
      else if ((uint)*(byte *)(param_2 + 1) * (*(ushort *)(param_2 + 0x3e) + 10) <
               (uint)*(ushort *)(param_1 + 0x30)) {
        return 1;
      }
    }
    else if (*(char *)(param_2 + 1) == '\x01') {
      if (*(ushort *)(param_2 + 0x3e) < *(ushort *)(param_1 + 0x2e)) {
        return 1;
      }
    }
    else if (*(ushort *)(param_2 + 0x3e) < *(ushort *)(param_1 + 0x2e)) {
      if ((uint)*(ushort *)(param_1 + 0x2c) < *(ushort *)(param_2 + 0x3e) + 10) {
        return 1;
      }
      return 2;
    }
  }
  else if (*(char *)(param_1 + 0x4a) == '\0') {
    if (*(ushort *)(param_1 + 0x30) <= *DAT_080100dc) {
      if ((uint)*DAT_080100dc * 3 >> 2 < (uint)*(ushort *)(param_1 + 0x30)) {
        return 1;
      }
      *DAT_080100e0 = 3;
    }
  }
  else if (*(ushort *)(param_1 + 0x2c) <= *(ushort *)(param_2 + 0x3e)) {
    return 1;
  }
  return 0;
}

/* 0x08010120 - Validate cell count, balance readings and pack voltage during startup and while running. */
undefined4 check_battery_task_faults(byte *charger_runtime,int task_settings,int startup_check)

{
  int comparison_result;
  bool skip_startup_check;

  /* Settings +2 is chemistry and +3 is the working cell count; +1
   * holds the count captured at task start. Runtime +2 is the
   * detected balance count, +0x30 output mV and +0x4C summed cell mV.
   * Persistent checks increment on a bad reading and decrement
   * toward zero on a good reading. Most trip at count 101. */
  if (*(byte *)(task_settings + 2) < 4) { /* LiPo, Li-ion, LiFe, LiHV */
    if ((charger_runtime[2] == 0) || (charger_runtime[2] == *(byte *)(task_settings + 3))) {
      if (*detected_balance_count_fault_counter_ptr_08010500 != 0) {
        *detected_balance_count_fault_counter_ptr_08010500 = *detected_balance_count_fault_counter_ptr_08010500 - 1;
      }
    }
    else {
      *detected_balance_count_fault_counter_ptr_08010500 = *detected_balance_count_fault_counter_ptr_08010500 + 1;
    }
    if (100 < *detected_balance_count_fault_counter_ptr_08010500) {
      *detected_balance_count_fault_counter_ptr_08010500 = 0;
      return 4; /* Cell Error! */
    }
    if (*(char *)(task_settings + 1) == *(char *)(task_settings + 3)) {
      if (*configured_cell_count_change_counter_ptr_08010504 != 0) {
        *configured_cell_count_change_counter_ptr_08010504 = *configured_cell_count_change_counter_ptr_08010504 - 1;
      }
    }
    else {
      *configured_cell_count_change_counter_ptr_08010504 = *configured_cell_count_change_counter_ptr_08010504 + 1;
    }
    if (100 < *configured_cell_count_change_counter_ptr_08010504) {
      *configured_cell_count_change_counter_ptr_08010504 = 0;
      return 4; /* Cell Error! */
    }
    comparison_result = compare_with_tolerance(*(undefined2 *)(charger_runtime + 0x4c),*(undefined2 *)(charger_runtime + 0x30),0x5dc);
    if ((comparison_result == 0) || (charger_runtime[2] == 0)) {
      if (*balance_sum_vs_output_fault_counter_ptr_08010508 != 0) {
        *balance_sum_vs_output_fault_counter_ptr_08010508 = *balance_sum_vs_output_fault_counter_ptr_08010508 - 1;
      }
    }
    else {
      *balance_sum_vs_output_fault_counter_ptr_08010508 = *balance_sum_vs_output_fault_counter_ptr_08010508 + 1;
    }
    if (100 < *balance_sum_vs_output_fault_counter_ptr_08010508) {
      *balance_sum_vs_output_fault_counter_ptr_08010508 = 0;
      return 4; /* Cell Error! */
    }
    if ((charger_runtime[2] == 0) ||
       (comparison_result = compare_with_tolerance(*(undefined2 *)(charger_runtime + 0x2e),*(undefined2 *)(charger_runtime + 0x2c),600),
       comparison_result == 0)) {
      if (*cell_voltage_spread_fault_counter_ptr_0801050c != 0) {
        *cell_voltage_spread_fault_counter_ptr_0801050c = *cell_voltage_spread_fault_counter_ptr_0801050c - 1;
      }
    }
    else {
      *cell_voltage_spread_fault_counter_ptr_0801050c = *cell_voltage_spread_fault_counter_ptr_0801050c + 1;
    }
    if ((100 < *cell_voltage_spread_fault_counter_ptr_0801050c) && (charger_runtime[4] != 2)) {
      *cell_voltage_spread_fault_counter_ptr_0801050c = 0;
      return 0x12; /* Cell Volt Diff.! */
    }
    if ((uint)*(ushort *)(charger_runtime + 0x30) <
        (uint)*(byte *)(task_settings + 3) *
        (uint)*(ushort *)(lithium_minimum_mv_per_cell_table_08010510 + (uint)*(byte *)(task_settings + 2) * 2)) {
      *pack_voltage_range_fault_counter_ptr_08010514 = *pack_voltage_range_fault_counter_ptr_08010514 + 1;
    }
    else if (*pack_voltage_range_fault_counter_ptr_08010514 != 0) {
      *pack_voltage_range_fault_counter_ptr_08010514 = *pack_voltage_range_fault_counter_ptr_08010514 - 1;
    }
    if (100 < *pack_voltage_range_fault_counter_ptr_08010514) {
      *pack_voltage_range_fault_counter_ptr_08010514 = 0;
      return 3; /* Connection Break! */
    }
    if ((charger_runtime[2] == 0) &&
       ((((0x9c4 < *(ushort *)(charger_runtime + 0x12) || (0x9c4 < *(ushort *)(charger_runtime + 0x10))) ||
         (0x9c4 < *(ushort *)(charger_runtime + 0xe))) ||
        ((0x9c4 < *(ushort *)(charger_runtime + 0xc) || (0x9c4 < *(ushort *)(charger_runtime + 10))))))) {
      *unexpected_balance_tap_fault_counter_ptr_08010518 = *unexpected_balance_tap_fault_counter_ptr_08010518 + 1;
    }
    else if (*unexpected_balance_tap_fault_counter_ptr_08010518 != 0) {
      *unexpected_balance_tap_fault_counter_ptr_08010518 = *unexpected_balance_tap_fault_counter_ptr_08010518 - 1;
    }
    if (100 < *unexpected_balance_tap_fault_counter_ptr_08010518) {
      *unexpected_balance_tap_fault_counter_ptr_08010518 = 0;
      return 4; /* Cell Error! */
    }
    if ((((uint)*(ushort *)(lithium_maximum_mv_per_cell_table_0801051c + (uint)*(byte *)(task_settings + 2) * 2) *
          (uint)*(byte *)(task_settings + 3) + 1000 < (uint)*(ushort *)(charger_runtime + 0x30)) &&
        (1 < *(byte *)(task_settings + 3))) ||
       (((uint)*(ushort *)(lithium_maximum_mv_per_cell_table_0801051c + (uint)*(byte *)(task_settings + 2) * 2) *
         (uint)*(byte *)(task_settings + 3) + 500 < (uint)*(ushort *)(charger_runtime + 0x30) &&
        (*(char *)(task_settings + 3) == '\x01')))) {
      *pack_voltage_or_disconnect_fault_counter_ptr_08010520 = *pack_voltage_or_disconnect_fault_counter_ptr_08010520 + 1;
    }
    else if (*pack_voltage_or_disconnect_fault_counter_ptr_08010520 != 0) {
      *pack_voltage_or_disconnect_fault_counter_ptr_08010520 = *pack_voltage_or_disconnect_fault_counter_ptr_08010520 - 1;
    }
    if (100 < *pack_voltage_or_disconnect_fault_counter_ptr_08010520) {
      *pack_voltage_or_disconnect_fault_counter_ptr_08010520 = 0;
      return 5; /* Battery Type! */
    }
    /* At task start, also check task-specific voltage/cell conditions. */
    skip_startup_check = startup_check == 0;
    do {
      while( true ) {
        if (skip_startup_check) {
          return 0;
        }
        if (charger_runtime[2] == 0) break;
        skip_startup_check = *(char *)(task_settings + 0xb) == '\x03';
        if ((!skip_startup_check) && (skip_startup_check = *(char *)(task_settings + 0xb) == '\x02', !skip_startup_check)) {
          if (((*(char *)(task_settings + 0xb) == '\0') || (*(char *)(task_settings + 0xb) == '\x04')) &&
             (*(char *)(task_settings + 0x76) != '\0')) {
            return 0;
          }
          if ((int)(*(ushort *)(task_settings + 0x3e) - 10) < (int)(uint)*(ushort *)(charger_runtime + 0x2e)) {
            return 0xc; /* Fully Charged! */
          }
          return 0;
        }
      }
      if (*(char *)(task_settings + 0xb) == '\0') {
        return 4; /* Cell Error! */
      }
      skip_startup_check = true;
    } while ((*(char *)(task_settings + 0xb) == '\x03') ||
            (skip_startup_check = true, *(char *)(task_settings + 0xb) == '\x02'));
    if ((int)((*(ushort *)(task_settings + 0x3e) - 0x14) * (uint)*(byte *)(task_settings + 3)) <
        (int)(uint)*(ushort *)(charger_runtime + 0x30)) {
      return 0xc; /* Fully Charged! */
    }
  }
  else if (*(byte *)(task_settings + 2) < 6) { /* NiMH / NiCd */
    if (*(ushort *)(charger_runtime + 0x30) < 0x6d61) {
      if (*pack_voltage_range_fault_counter_ptr_08010514 != 0) {
        *pack_voltage_range_fault_counter_ptr_08010514 = *pack_voltage_range_fault_counter_ptr_08010514 - 1;
      }
    }
    else {
      *pack_voltage_range_fault_counter_ptr_08010514 = *pack_voltage_range_fault_counter_ptr_08010514 + 1;
    }
    if (100 < *pack_voltage_range_fault_counter_ptr_08010514) {
      *pack_voltage_range_fault_counter_ptr_08010514 = 0;
      return 5; /* Battery Type! */
    }
    if (*(ushort *)(charger_runtime + 0x30) < 300) {
      *pack_voltage_or_disconnect_fault_counter_ptr_08010520 = *pack_voltage_or_disconnect_fault_counter_ptr_08010520 + 1;
    }
    else if (*pack_voltage_or_disconnect_fault_counter_ptr_08010520 != 0) {
      *pack_voltage_or_disconnect_fault_counter_ptr_08010520 = *pack_voltage_or_disconnect_fault_counter_ptr_08010520 - 1;
    }
    if (100 < *pack_voltage_or_disconnect_fault_counter_ptr_08010520) {
      *pack_voltage_or_disconnect_fault_counter_ptr_08010520 = 0;
      return 3; /* Connection Break! */
    }
    if (charger_runtime[2] == 0) {
      if (*detected_balance_count_fault_counter_ptr_08010500 != 0) {
        *detected_balance_count_fault_counter_ptr_08010500 = *detected_balance_count_fault_counter_ptr_08010500 - 1;
      }
    }
    else {
      *detected_balance_count_fault_counter_ptr_08010500 = *detected_balance_count_fault_counter_ptr_08010500 + 1;
    }
    if (100 < *detected_balance_count_fault_counter_ptr_08010500) {
      *detected_balance_count_fault_counter_ptr_08010500 = 0;
      return 5; /* Battery Type! */
    }
    if (((uint)*(ushort *)(charger_runtime + 0x30) < (uint)*(byte *)(task_settings + 3) * 500) ||
       ((uint)*(byte *)(task_settings + 3) * 2000 < (uint)*(ushort *)(charger_runtime + 0x30))) {
      *nickel_cell_voltage_range_fault_counter_ptr_08010524 = *nickel_cell_voltage_range_fault_counter_ptr_08010524 + 1;
    }
    else if (*nickel_cell_voltage_range_fault_counter_ptr_08010524 != 0) {
      *nickel_cell_voltage_range_fault_counter_ptr_08010524 = *nickel_cell_voltage_range_fault_counter_ptr_08010524 - 1;
    }
    if (100 < *nickel_cell_voltage_range_fault_counter_ptr_08010524) {
      *nickel_cell_voltage_range_fault_counter_ptr_08010524 = 0;
      return 5; /* Battery Type! */
    }
  }
  else { /* Lead acid. Some voltage checks return immediately. */
    if (*charger_runtime < 0xaa) {
      if ((uint)*(ushort *)(charger_runtime + 0x30) < (uint)*(byte *)(task_settings + 3) * 0x5dc) {
        return 3; /* Connection Break! */
      }
      if (((uint)*(ushort *)(task_settings + 0x3e) * (uint)*(byte *)(task_settings + 3) + 700 <
           (uint)*(ushort *)(charger_runtime + 0x30)) && (*(char *)(task_settings + 0xb) != '\x03')) {
        return 5; /* Battery Type! */
      }
    }
    if (charger_runtime[2] == 0) {
      if (*detected_balance_count_fault_counter_ptr_08010500 != 0) {
        *detected_balance_count_fault_counter_ptr_08010500 = *detected_balance_count_fault_counter_ptr_08010500 - 1;
      }
    }
    else {
      *detected_balance_count_fault_counter_ptr_08010500 = *detected_balance_count_fault_counter_ptr_08010500 + 1;
    }
    if (100 < *detected_balance_count_fault_counter_ptr_08010500) {
      *detected_balance_count_fault_counter_ptr_08010500 = 0;
      return 5; /* Battery Type! */
    }
    if (startup_check != 0) {
      if (*(char *)(task_settings + 0xb) == '\x03') {
        if ((uint)*(ushort *)(charger_runtime + 0x30) <
            (uint)*(ushort *)(task_settings + 0x3e) * (uint)*(byte *)(task_settings + 3)) {
          return 5; /* Battery Type! */
        }
      }
      else if ((int)((*(ushort *)(task_settings + 0x3e) - 0x14) * (uint)*(byte *)(task_settings + 3)) <
               (int)(uint)*(ushort *)(charger_runtime + 0x30)) {
        return 0xc; /* Fully Charged! */
      }
    }
  }
  return 0;
}

/* 0x08010544 - Check for reversed battery polarity before a task or meter test starts.
 * Compare scaled ADC1 slot 13 (IN10, PC0) against slot 7 (output sense, IN7, PA7)
 * plus 20000 raw units. With output below 2000 mV and both fault bytes clear,
 * latch charger fault 11 ("Reversed Polarity!"). The PC0 circuit is unverified. */
void check_reversed_output_polarity_before_start(void)

{
  if (*(int *)(scaled_adc1_samples_addr_0801058c + 0x1c) + 20000U < *(uint *)(scaled_adc1_samples_addr_0801058c + 0x34)) {
    if (((*charger_fault_code_ptr_08010590 == '\0') && (*input_fault_code_ptr_08010594 == '\0')) &&
       (*(ushort *)(charger_runtime_addr_08010598 + 0x30) < 2000)) {
      *charger_fault_code_ptr_08010590 = 11; /* Reversed Polarity! */
      *DAT_0801059c = '\0';
    }
  }
  else if (*DAT_0801059c != '\0') {
    *DAT_0801059c = *DAT_0801059c + -1;
  }
  return;
}

void reset_session_elapsed_counters(void)

{
  int iVar1;

  *DAT_080105ec = 0;
  iVar1 = DAT_080105f0;
  *(undefined4 *)(DAT_080105f0 + 0x40) = 0;
  *(undefined4 *)(iVar1 + 0x3c) = 0;
  return;
}

/* 0x080105F4 - Reset capacity and session counters if the reset flag allows it. The caller checks the fault bytes. */
void clear_session_measurements_on_fault(void)

{
  int iVar1;
  uint uVar2;

  if (*session_reset_enabled_ptr_0801063c != '\0') {
    reset_session_elapsed_counters();
    iVar1 = DAT_08010640;
    *(undefined2 *)(DAT_08010640 + 0x44) = 0;
    *(undefined2 *)(iVar1 + 0x46) = 0;
    *(undefined2 *)(iVar1 + 0x48) = 0;
    *DAT_08010644 = 0;
    *DAT_08010648 = 0;
    for (uVar2 = 0; uVar2 < 6; uVar2 = uVar2 + 1 & 0xff) {
      *(undefined2 *)(DAT_08010640 + 0x98 + uVar2 * 2) = 0;
    }
    *(undefined2 *)(DAT_08010640 + 0x96) = 0;
  }
  return;
}

undefined4 service_charge_current_recovery_probe(char *param_1)

{
  byte bVar1;
  byte *pbVar2;
  undefined4 uVar3;

  *DAT_0801175c = 0x32;
  pbVar2 = DAT_08011760;
  if (*(ushort *)(param_1 + 0x34) < 0x33) {
    bVar1 = *DAT_08011760;
    *DAT_08011760 = bVar1 + 1;
    if (0x32 < (byte)(bVar1 + 1)) {
      *pbVar2 = 0;
      if (*param_1 == '\x01') {
        *DAT_08011764 = 3;
      }
      else {
        *param_1 = -2;
      }
    }
    uVar3 = 0;
  }
  else {
    uVar3 = 1;
  }
  return uVar3;
}

/* The Thumb instructions save only the low byte of the initial pack-mV reading. */
undefined4 detect_low_current_voltage_rise(int param_1,byte *param_2)

{
  byte bVar1;
  undefined4 uVar2;
  int iVar3;

  if (*(ushort *)(param_1 + 0x34) < 0x5a) {
    if (*param_2 == 0) {
      *DAT_080117c8 = *(byte *)(param_1 + 0x30);
      uVar2 = HAL_GetTick();
      *DAT_080117cc = uVar2;
    }
    bVar1 = *param_2;
    *param_2 = bVar1 + 1;
    if (((1 < bVar1) && (iVar3 = elapsed_hal_ticks(*DAT_080117cc), 99 < iVar3)) &&
       ((ushort)(*DAT_080117c8 + 500) < *(ushort *)(param_1 + 0x30))) {
      *DAT_080117d0 = 0;
      *param_2 = 0;
      return 1;
    }
  }
  else if (*param_2 != 0) {
    *param_2 = *param_2 - 1;
  }
  return 0;
}

/* 0x08011E00 - Debounce three output faults in DC Power mode. Each trip clears PB5 and PWM compares and sets Outlet Overload (0x0F). */
void check_dc_power_output_protection(void)

{
  byte *fault_count;
  ushort minimum_output_mv;
  float overcurrent_ratio;
  float overcurrent_threshold_ma;

  fault_count = dc_overvoltage_or_reverse_current_count_ptr_08012018;
  if (*(char *)(charger_runtime_addr_08012010 + 4) == '\x03') {
    /* Trip on the 251st consecutive check with Vout > request + 1000 mV
     * or reverse/discharge current > 200 mA. */
    if ((*(ushort *)(primary_settings_ptr_08012014 + 0x46) + 1000 < (uint)*(ushort *)(charger_runtime_addr_08012010 + 0x30)) ||
       (200 < *(ushort *)(charger_runtime_addr_08012010 + 0x36))) {
      *dc_overvoltage_or_reverse_current_count_ptr_08012018 = *dc_overvoltage_or_reverse_current_count_ptr_08012018 + 1;
      if (0xfa < *fault_count) {
        disable_pb5_and_clear_output_pwm();
        *primary_settings_ptr_08012014 = 0;
        *(undefined1 *)(charger_runtime_addr_08012010 + 4) = 0;
        *charger_fault_code_ptr_0801201c = 0xf;
        *dc_overvoltage_or_reverse_current_count_ptr_08012018 = 0;
      }
    }
    else {
      *dc_overvoltage_or_reverse_current_count_ptr_08012018 = 0;
    }
    /* Detect output collapse. The 201st accumulated low reading trips.
     * Each in-range sample decrements the counter by one. */
    if (*(ushort *)(primary_settings_ptr_08012014 + 0x46) <= 6000) {
      minimum_output_mv = (ushort)((double)*(ushort *)(primary_settings_ptr_08012014 + 0x46) / 1.18);
    }
    else if (*(ushort *)(primary_settings_ptr_08012014 + 0x46) <= 10000) {
      minimum_output_mv = (ushort)((double)*(ushort *)(primary_settings_ptr_08012014 + 0x46) / 2.4);
    }
    else {
      minimum_output_mv = (ushort)((double)*(ushort *)(primary_settings_ptr_08012014 + 0x46) / 5.5);
    }
    *dc_minimum_output_mv_ptr_08012024 = minimum_output_mv;
    fault_count = dc_voltage_collapse_count_ptr_08012034;
    if (*(ushort *)(charger_runtime_addr_08012010 + 0x30) < *dc_minimum_output_mv_ptr_08012024) {
      *dc_voltage_collapse_count_ptr_08012034 = *dc_voltage_collapse_count_ptr_08012034 + 1;
      if (200 < *fault_count) {
        disable_pb5_and_clear_output_pwm();
        *primary_settings_ptr_08012014 = 0;
        *(undefined1 *)(charger_runtime_addr_08012010 + 4) = 0;
        *charger_fault_code_ptr_0801201c = 0xf;
        *dc_voltage_collapse_count_ptr_08012034 = 0;
      }
    }
    else if (*dc_voltage_collapse_count_ptr_08012034 != 0) {
      *dc_voltage_collapse_count_ptr_08012034 = *dc_voltage_collapse_count_ptr_08012034 - 1;
    }
    /* A current-dependent tolerance is paired with a power test.
     * At 0x08011FAC the soft-float carry skips the fault path for Iout
     * <= threshold. Compare mV * mA on both sides, in microwatts. */
    if (*(ushort *)(primary_settings_ptr_08012014 + 0x48) < 2000) {
      overcurrent_ratio = 1.20f;
    }
    else if (*(ushort *)(primary_settings_ptr_08012014 + 0x48) < 4000) {
      overcurrent_ratio = 1.15f;
    }
    else if (*(ushort *)(primary_settings_ptr_08012014 + 0x48) < 8000) {
      overcurrent_ratio = 1.10f;
    }
    else {
      overcurrent_ratio = 1.05f;
    }
    overcurrent_threshold_ma = (float)*(ushort *)(primary_settings_ptr_08012014 + 0x48) * overcurrent_ratio;
    fault_count = dc_overcurrent_and_power_count_ptr_08012044;
    if (((float)*(ushort *)(charger_runtime_addr_08012010 + 0x34) > overcurrent_threshold_ma) &&
        ((int)((uint)*(ushort *)(primary_settings_ptr_08012014 + 0x46) * (uint)*(ushort *)(primary_settings_ptr_08012014 + 0x48)) <
         (int)((uint)*(ushort *)(charger_runtime_addr_08012010 + 0x30) * (uint)*(ushort *)(charger_runtime_addr_08012010 + 0x34)))) {
      *dc_overcurrent_and_power_count_ptr_08012044 = *dc_overcurrent_and_power_count_ptr_08012044 + 1;
      if (200 < *fault_count) {
        disable_pb5_and_clear_output_pwm();
        *primary_settings_ptr_08012014 = 0;
        *(undefined1 *)(charger_runtime_addr_08012010 + 4) = 0;
        *charger_fault_code_ptr_0801201c = 0xf;
        *dc_overcurrent_and_power_count_ptr_08012044 = 0;
      }
    }
    else if (*dc_overcurrent_and_power_count_ptr_08012044 != 0) {
      *dc_overcurrent_and_power_count_ptr_08012044 = *dc_overcurrent_and_power_count_ptr_08012044 - 1;
    }
  }
  return;
}

/* 0x08012048 - Check protection and select current or voltage as feedback to the shared output PWM controller. */
undefined4 update_dc_power_cc_cv(int charger_runtime,int primary_settings)

{
  byte previous_switch_count;
  bool switched_to_cc;
  bool switched_to_cv;
  uint power_limited_target;
  uint available_power_mw;
  float budget_divisor;

  switched_to_cc = false;
  switched_to_cv = false;
  /* Settings +0x46 is requested mV and +0x48 is requested mA.
   * Runtime +0x30 and +0x34 carry measured mV and charge mA.
   * Runtime +0x58 is the derating to subtract from the available mW. */
  check_dc_power_output_protection();
  if (*(char *)(charger_runtime + 0x4a) != '\x01') {
    /* CC. Switch to CV on check seven above Vreq + 100 mV, or
     * immediately below Vreq - 200 mV if Iout is within +/-100 mA of Ireq.
     * While in CC, current ceiling in mA is available mW / requested V. */
    if (*dc_power_cv_selected_ptr_080122ec == '\0') {
      if (*(ushort *)(primary_settings + 0x46) + 100 < (uint)*(ushort *)(charger_runtime + 0x30)) {
        previous_switch_count = *dc_feedback_switch_counter_ptr_080122f0;
        *dc_feedback_switch_counter_ptr_080122f0 = *dc_feedback_switch_counter_ptr_080122f0 + 1;
        if (5 < previous_switch_count) {
          if (*(ushort *)(charger_runtime + 0x34) < 0x1f5) {
            power_limited_target = (uint)*(ushort *)(primary_settings + 0x46);
          }
          else {
            budget_divisor = *(ushort *)(charger_runtime + 0x34) / 1000.0f;
            available_power_mw = (uint)*charger_power_budget_mw_ptr_080122f8 - *(uint *)(charger_runtime + 0x58);
            power_limited_target = (uint)((float)available_power_mw / budget_divisor);
          }
          if (power_limited_target < *(ushort *)(primary_settings + 0x46)) {
            *dc_effective_voltage_request_mv_ptr_08012308 = (short)power_limited_target;
          }
          else {
            *dc_effective_voltage_request_mv_ptr_08012308 = *(undefined2 *)(primary_settings + 0x46);
          }
          apply_dc_power_feedback_to_pwm(charger_runtime_addr_08012304,output_pwm_mode_ptr_08012300,*dc_effective_voltage_request_mv_ptr_08012308,*(undefined2 *)(charger_runtime_addr_08012304 + 0x30));
          *dc_power_cv_selected_ptr_080122ec = '\x01';
          *dc_feedback_switch_counter_ptr_080122f0 = 0;
          switched_to_cv = true;
        }
      }
      else {
        *dc_feedback_switch_counter_ptr_080122f0 = 0;
        if ((((int)(uint)*(ushort *)(charger_runtime + 0x30) < (int)(*(ushort *)(primary_settings + 0x46) - 200)) &&
            ((int)(*(ushort *)(primary_settings + 0x48) - 100) < (int)(uint)*(ushort *)(charger_runtime + 0x34))) &&
           ((uint)*(ushort *)(charger_runtime + 0x34) < *(ushort *)(primary_settings + 0x48) + 100)) {
          if (*(ushort *)(charger_runtime + 0x34) < 0x1f5) {
            power_limited_target = (uint)*(ushort *)(primary_settings + 0x46);
          }
          else {
            budget_divisor = *(ushort *)(charger_runtime + 0x34) / 1000.0f;
            available_power_mw = (uint)*charger_power_budget_mw_ptr_080122f8 - *(uint *)(charger_runtime + 0x58);
            power_limited_target = (uint)((float)available_power_mw / budget_divisor);
          }
          if (power_limited_target < *(ushort *)(primary_settings + 0x46)) {
            *dc_effective_voltage_request_mv_ptr_08012308 = (short)power_limited_target;
          }
          else {
            *dc_effective_voltage_request_mv_ptr_08012308 = *(undefined2 *)(primary_settings + 0x46);
          }
          apply_dc_power_feedback_to_pwm(charger_runtime_addr_08012304,output_pwm_mode_ptr_08012300,*dc_effective_voltage_request_mv_ptr_08012308,*(undefined2 *)(charger_runtime_addr_08012304 + 0x30));
          *dc_power_cv_selected_ptr_080122ec = '\x01';
          *dc_feedback_switch_counter_ptr_080122f0 = 0;
          switched_to_cv = true;
        }
      }
      if (!switched_to_cv) {
        budget_divisor = *(ushort *)(primary_settings + 0x46) / 1000.0f;
        available_power_mw = (uint)*charger_power_budget_mw_ptr_080122f8 - *(uint *)(charger_runtime + 0x58);
        power_limited_target = (uint)((float)available_power_mw / budget_divisor);
        if (power_limited_target < *(ushort *)(primary_settings + 0x48)) {
          *dc_effective_current_request_ma_ptr_080122fc = (short)power_limited_target;
        }
        else {
          *dc_effective_current_request_ma_ptr_080122fc = *(undefined2 *)(primary_settings + 0x48);
        }
        apply_dc_power_feedback_to_pwm(charger_runtime_addr_08012304,output_pwm_mode_ptr_08012300,*dc_effective_current_request_ma_ptr_080122fc,*(undefined2 *)(charger_runtime + 0x34));
      }
    }
    /* CV. Switch to CC on check three above Ireq + 50 mA.
     * While in CV, voltage ceiling in mV is available mW / measured A.
     * At 500 mA or less, keep the requested voltage. */
    else if (*dc_power_cv_selected_ptr_080122ec == '\x01') {
      if (*(ushort *)(primary_settings + 0x48) + 0x32 < (uint)*(ushort *)(charger_runtime + 0x34)) {
        previous_switch_count = *dc_feedback_switch_counter_ptr_080122f0;
        *dc_feedback_switch_counter_ptr_080122f0 = *dc_feedback_switch_counter_ptr_080122f0 + 1;
        if (1 < previous_switch_count) {
          budget_divisor = *(ushort *)(primary_settings + 0x46) / 1000.0f;
          available_power_mw = (uint)*charger_power_budget_mw_ptr_080122f8 - *(uint *)(charger_runtime + 0x58);
          power_limited_target = (uint)((float)available_power_mw / budget_divisor);
          if (power_limited_target < *(ushort *)(primary_settings + 0x48)) {
            *dc_effective_current_request_ma_ptr_080122fc = (short)power_limited_target;
          }
          else {
            *dc_effective_current_request_ma_ptr_080122fc = *(undefined2 *)(primary_settings + 0x48);
          }
          apply_dc_power_feedback_to_pwm(charger_runtime_addr_08012304,output_pwm_mode_ptr_08012300,*dc_effective_current_request_ma_ptr_080122fc,*(undefined2 *)(charger_runtime + 0x34));
          *dc_power_cv_selected_ptr_080122ec = '\0';
          *dc_feedback_switch_counter_ptr_080122f0 = 0;
          switched_to_cc = true;
        }
      }
      else {
        *dc_feedback_switch_counter_ptr_080122f0 = 0;
      }
      if (!switched_to_cc) {
        if (*(ushort *)(charger_runtime + 0x34) < 0x1f5) {
          power_limited_target = (uint)*(ushort *)(primary_settings + 0x46);
        }
        else {
          budget_divisor = *(ushort *)(charger_runtime + 0x34) / 1000.0f;
          available_power_mw = (uint)*charger_power_budget_mw_ptr_080122f8 - *(uint *)(charger_runtime + 0x58);
          power_limited_target = (uint)((float)available_power_mw / budget_divisor);
        }
        if (power_limited_target < *(ushort *)(primary_settings + 0x46)) {
          *dc_effective_voltage_request_mv_ptr_08012308 = (short)power_limited_target;
        }
        else {
          *dc_effective_voltage_request_mv_ptr_08012308 = *(undefined2 *)(primary_settings + 0x46);
        }
        apply_dc_power_feedback_to_pwm(charger_runtime_addr_08012304,output_pwm_mode_ptr_08012300,*dc_effective_voltage_request_mv_ptr_08012308,*(undefined2 *)(charger_runtime_addr_08012304 + 0x30));
      }
    }
  }
  return 0;
}

/* 0x080127BC - Step the DC Power state machine every five HAL ticks while active. */
void service_dc_power_output_5ms(undefined4 param_1,undefined4 param_2)

{
  int iVar1;
  undefined4 uVar2;

  if (*DAT_080127f8 == '\x01') {
    iVar1 = is_dc_power_mode();
    if (iVar1 == 0) {
      uVar2 = HAL_GetTick();
      *last_dc_power_tick_ptr_080127fc = uVar2;
    }
    else {
      iVar1 = elapsed_hal_ticks(*last_dc_power_tick_ptr_080127fc);
      if (4 < iVar1) {
        step_dc_power_output(param_1,param_2);
        uVar2 = HAL_GetTick();
        *last_dc_power_tick_ptr_080127fc = uVar2;
      }
    }
  }
  return;
}

/* 0x08012800 - Advance DC Power startup and stop transitions. */
void step_dc_power_output(char *param_1,undefined1 *param_2)

{
  char cVar1;
  undefined4 uVar2;
  int iVar3;

  cVar1 = *param_1;
  if (cVar1 == '\0') {
    clear_output_pwm_compares();
    seed_dc_power_startup_pwm(param_1,param_2);
    start_output_pwm_channels();
    param_1[4] = '\x03';
    *param_1 = '\x01';
    param_1[1] = '\0';
    uVar2 = HAL_GetTick();
    *DAT_08012868 = uVar2;
  }
  else if (cVar1 == '\x01') {
    iVar3 = elapsed_hal_ticks(*DAT_08012868);
    if (499 < iVar3) {
      *gpiob_bsrr_addr_0801286c = 0x20;
      *param_1 = '\x02';
    }
  }
  else if ((cVar1 != '\x02') && (cVar1 == -2)) {
    disable_pb5_and_clear_output_pwm();
    *param_2 = 0;
  }
  return;
}

/* 0x08012870 - Validate output startup, copy the configured current request and arm DC Power mode. */
undefined4 request_dc_power_start(int param_1)

{
  undefined4 *puVar1;
  char cVar2;
  undefined4 uVar3;

  *DAT_080128fc = *(undefined2 *)(DAT_080128f8 + 8);
  cVar2 = get_dc_power_start_fault(DAT_08012904,DAT_08012900);
  *DAT_08012908 = cVar2;
  *DAT_0801290c = 0;
  *DAT_08012910 = *(undefined2 *)(DAT_080128f8 + 8);
  *(undefined2 *)(DAT_08012900 + 0x48) = *(undefined2 *)(DAT_08012900 + 0x78);
  if (*DAT_08012908 == '\0') {
    stop_charger_output_and_clear_mode();
    if (param_1 == 1) {
      return_to_dashboard_for_dc_power();
    }
    *(undefined1 *)(DAT_08012904 + 4) = 3;
    uVar3 = 1;
    *DAT_08012900 = 1;
    *DAT_08012914 = 1;
  }
  else {
    if (param_1 == 1) {
      uVar3 = build_output_validation_fault_dialog((lv_obj_t *)(*DAT_08012918));
      puVar1 = DAT_0801291c;
      *DAT_0801291c = uVar3;
      lv_mbox_stop_auto_close(*puVar1);
      *DAT_08012920 = *DAT_0801291c;
      *DAT_08012924 = 1;
      *DAT_08012928 = 10;
    }
    uVar3 = 0;
  }
  return uVar3;
}

char get_dc_power_start_fault(int param_1,int param_2)

{
  char cVar1;

  if (*DAT_08012960 == '\0') {
    if (*(char *)(param_1 + 0x4a) == '\x01') {
      cVar1 = '\x14';
    }
    else if ((int)(*(ushort *)(param_2 + 0x46) - 500) < (int)(uint)*(ushort *)(param_1 + 0x4e)) {
      cVar1 = '\x0f';
    }
    else {
      cVar1 = '\0';
    }
  }
  else {
    cVar1 = *DAT_08012960;
  }
  return cVar1;
}

/* 0x08012964 - Adjust the signed PWM command at runtime +0x54, switch converter modes at the limits and write TIM1. */
void apply_dc_power_feedback_to_pwm(int charger_runtime,undefined4 unused_mode_ptr,int target,int measured)

{
  undefined4 *pid_state;
  byte *mode_switch_counts;
  short compare_step;
  ushort mode_1_command;
  undefined2 mode_0_command;

  pid_state = dc_power_pid_state_ptr_08012aac;
  mode_0_command = 0;
  mode_1_command = 0;
  /* target and measured share units (mA in CC, mV in CV). The
   * incremental PID uses coefficients 30, 15, 10, scaled by 1024,
   * and limits each update to +/-5 timer counts. */
  *dc_power_pid_state_ptr_08012aac = 5;
  pid_state[3] = 0x1e;
  pid_state[4] = 0xf;
  pid_state[5] = 10;
  pid_state[2] = measured;
  pid_state[1] = target;
  /* With active DC Power in CC, adjust by one count. Below target
   * decrements the command. Other cases use the incremental PID. */
  if (((*primary_settings_mode_byte_ptr_08012ab0 == '\x01') && (*(char *)(charger_runtime_addr_08012ab4 + 4) == '\x03')) &&
     (*dc_power_cv_selected_ptr_08012ab8 == '\0')) {
    if (measured < target) {
      *(short *)(charger_runtime + 0x54) = *(short *)(charger_runtime + 0x54) + -1;
    }
    else {
      *(short *)(charger_runtime + 0x54) = *(short *)(charger_runtime + 0x54) + 1;
    }
  }
  else {
    compare_step = compute_incremental_pid_step(dc_power_pid_state_ptr_08012aac);
    *(short *)(charger_runtime + 0x54) = compare_step + *(short *)(charger_runtime + 0x54);
  }
  if ((*(ushort *)(charger_runtime + 0x54) & 0x8000) != 0) {
    *(undefined2 *)(charger_runtime + 0x54) = 0x1e;
  }
  mode_switch_counts = dc_pwm_mode_switch_counts_ptr_08012ac0;
  if (*output_pwm_compare_limit_ptr_08012abc < *(ushort *)(charger_runtime + 0x54)) {
    dc_pwm_mode_switch_counts_ptr_08012ac0[1] = 0;
    *(ushort *)(charger_runtime + 0x54) = *output_pwm_compare_limit_ptr_08012abc;
    *mode_switch_counts = *mode_switch_counts + 1;
    if ((1 < *mode_switch_counts) && (*output_pwm_mode_ptr_08012ac4 == '\0')) {
      *output_pwm_mode_ptr_08012ac4 = '\x01';
      *(undefined2 *)(charger_runtime + 0x54) = 0;
    }
  }
  else if (*output_pwm_mode_ptr_08012ac4 == '\0') {
    if (*(short *)(charger_runtime + 0x54) == 0x1e) {
      *dc_pwm_mode_switch_counts_ptr_08012ac0 = 0;
      mode_switch_counts[1] = 0;
      *(undefined2 *)(charger_runtime + 0x54) = 0x1e;
    }
  }
  else if (*output_pwm_mode_ptr_08012ac4 == '\x01') {
    if (*(short *)(charger_runtime + 0x54) == 0) {
      *dc_pwm_mode_switch_counts_ptr_08012ac0 = 0;
      *(undefined2 *)(charger_runtime + 0x54) = 0;
      mode_switch_counts[1] = mode_switch_counts[1] + 1;
      if (1 < mode_switch_counts[1]) {
        *output_pwm_mode_ptr_08012ac4 = '\0';
        *(ushort *)(charger_runtime + 0x54) = *output_pwm_compare_limit_ptr_08012abc;
      }
    }
  }
  else {
    dc_pwm_mode_switch_counts_ptr_08012ac0[1] = 0;
    mode_switch_counts[1] = 0;
  }
  if (*output_pwm_mode_ptr_08012ac4 == '\0') {
    mode_0_command = *(undefined2 *)(charger_runtime + 0x54);
  }
  else {
    mode_1_command = *(ushort *)(charger_runtime + 0x54);
  }
  if ((*dc_power_cv_selected_ptr_08012ab8 == '\x02') && (100 < mode_1_command)) {
    mode_1_command = 100;
  }
  write_output_pwm_compares(*output_pwm_mode_ptr_08012ac4,mode_0_command,mode_1_command);
  return;
}

/* 0x08013E9C - Count consecutive balance channels above 2499 mV and update the detected cell count and presence flag. */
void detect_balance_connector_cells(int param_1,int param_2)

{
  uint uVar1;

  for (uVar1 = 0; (uVar1 < 6 && (0x9c3 < *(ushort *)(param_1 + 8 + uVar1 * 2)));
      uVar1 = uVar1 + 1 & 0xff) {
  }
  *(char *)(param_1 + 2) = (char)uVar1;
  if (*(char *)(param_1 + 2) != '\0') {
    *(undefined1 *)(param_2 + 3) = *(undefined1 *)(param_1 + 2);
  }
  if (uVar1 == 0) {
    *(undefined1 *)(param_1 + 0x4a) = 0;
  }
  else {
    *(undefined1 *)(param_1 + 0x4a) = 1;
  }
  return;
}

void estimate_lithium_charge_percentage(int param_1,int param_2)

{
  char cVar1;
  undefined1 uVar2;
  uint uVar3;
  uint uVar4;

  uVar4 = 0;
  if (*(char *)(param_1 + 0x4a) == '\x01') {
    for (uVar3 = 0; uVar3 < *(byte *)(param_1 + 2); uVar3 = uVar3 + 1 & 0xff) {
      uVar4 = *(ushort *)(param_1 + 8 + uVar3 * 2) + uVar4 & 0xffff;
    }
    uVar4 = uVar4 / *(byte *)(param_1 + 2);
  }
  else {
    uVar4 = (uint)*(ushort *)(param_1 + 0x4e) / (uint)*(byte *)(param_2 + 3);
  }
  cVar1 = *(char *)(param_2 + 2);
  if (cVar1 == '\0') {
    param_2 = DAT_08013f80;
  }
  else if (cVar1 == '\x01') {
    param_2 = DAT_08013f84;
  }
  else if (cVar1 == '\x02') {
    param_2 = DAT_08013f88;
  }
  else if (cVar1 == '\x03') {
    param_2 = DAT_08013f8c;
  }
  uVar3 = 0;
  do {
    if (100 < uVar3) {
code_r0x08013f64:
      if ((100 < uVar3) && (*(byte *)(param_1 + 4) < 2)) {
        uVar3 = uVar3 - 1 & 0xff;
      }
      uVar2 = (undefined1)uVar3;
      if (100 < uVar3) {
        uVar2 = 100;
      }
      *(undefined1 *)(param_1 + 0x52) = uVar2;
      return;
    }
    if (uVar4 <= *(ushort *)(param_2 + uVar3 * 2)) {
      if (uVar3 != 0) {
        uVar3 = uVar3 - 1 & 0xff;
      }
      goto code_r0x08013f64;
    }
    uVar3 = uVar3 + 1 & 0xff;
  } while( true );
}

uint update_cell_voltage_extrema_and_sum(int param_1)

{
  uint uVar1;
  uint uVar2;
  ushort uVar3;
  ushort uVar4;

  uVar3 = 0xffff;
  uVar4 = 0;
  uVar1 = 0;
  *(undefined2 *)(param_1 + 0x4c) = 0;
  for (uVar2 = 0; uVar2 < *(byte *)(param_1 + 2); uVar2 = uVar2 + 1 & 0xff) {
    *(short *)(param_1 + 0x4c) = *(short *)(param_1 + 8 + uVar2 * 2) + *(short *)(param_1 + 0x4c);
    if (uVar4 < *(ushort *)(param_1 + 8 + uVar2 * 2)) {
      uVar4 = *(ushort *)(param_1 + 8 + uVar2 * 2);
    }
    if (*(ushort *)(param_1 + 8 + uVar2 * 2) < uVar3) {
      uVar3 = *(ushort *)(param_1 + 8 + uVar2 * 2);
      uVar1 = uVar2;
    }
  }
  if (uVar3 == 0xffff) {
    uVar3 = 0;
  }
  *(ushort *)(param_1 + 0x2c) = uVar4;
  *(ushort *)(param_1 + 0x2e) = uVar3;
  return uVar1;
}

/* 0x08013FFC - Refresh cell presence, choose a pack voltage estimate and copy the cell readings. */
void refresh_pack_and_cell_voltage_estimates(int param_1,undefined4 param_2)

{
  undefined2 uVar1;
  uint uVar2;
  undefined8 uVar3;
  undefined8 uVar4;

  detect_balance_connector_cells(param_1,param_2);
  if (*(char *)(DAT_0801414c + 0x4a) == '\x01') {
    *(undefined2 *)(param_1 + 0x4e) = *(undefined2 *)(param_1 + 0x4c);
  }
  else if (*DAT_08014150 == '\0') {
    if (*(ushort *)(DAT_0801414c + 0x30) < 0x1069) {
      uVar3 = uint32_to_float64(*(undefined2 *)(DAT_0801414c + 0x30));
      int32_to_float32(0x1068 - (uint)*(ushort *)(DAT_0801414c + 0x30));
      uVar4 = float32_to_float64();
      uVar4 = soft_float64_multiply((int)uVar4,(int)((ulonglong)uVar4 >> 0x20),DAT_08014160,DAT_08014164);
      uVar4 = soft_float64_reverse_subtract((int)uVar4,(int)((ulonglong)uVar4 >> 0x20),0,DAT_0801415c);
      soft_float64_add((int)uVar4,(int)((ulonglong)uVar4 >> 0x20),(int)uVar3,
                   (int)((ulonglong)uVar3 >> 0x20));
      uVar1 = float64_to_uint32();
      *(undefined2 *)(DAT_0801414c + 0x4e) = uVar1;
    }
    else {
      uVar3 = uint32_to_float64(*(undefined2 *)(DAT_0801414c + 0x30));
      int32_to_float32(*(ushort *)(DAT_0801414c + 0x30) - 0x1068);
      uVar4 = float32_to_float64();
      uVar4 = soft_float64_multiply((int)uVar4,(int)((ulonglong)uVar4 >> 0x20),DAT_08014154,DAT_08014158);
      uVar4 = soft_float64_add((int)uVar4,(int)((ulonglong)uVar4 >> 0x20),0,DAT_0801415c);
      soft_float64_add((int)uVar4,(int)((ulonglong)uVar4 >> 0x20),(int)uVar3,
                   (int)((ulonglong)uVar3 >> 0x20));
      uVar1 = float64_to_uint32();
      *(undefined2 *)(DAT_0801414c + 0x4e) = uVar1;
    }
  }
  else {
    *(undefined2 *)(param_1 + 0x4e) = *(undefined2 *)(param_1 + 0x30);
  }
  for (uVar2 = 0; uVar2 < 6; uVar2 = uVar2 + 1 & 0xff) {
    *(undefined2 *)(DAT_08014168 + uVar2 * 2) = *(undefined2 *)(param_1 + 8 + uVar2 * 2);
  }
  for (uVar2 = 0; uVar2 < 6; uVar2 = uVar2 + 1 & 0xff) {
    if (*(ushort *)(DAT_08014168 + uVar2 * 2) < 0x9c4) {
      *(undefined2 *)(DAT_08014168 + uVar2 * 2) = 0;
    }
  }
  return;
}

/* 0x0801416C - Refresh pack and cell voltage estimates every 20 HAL ticks. DC Power mode uses the raw output reading. */
void service_pack_measurements_20ms(void)

{
  int iVar1;
  undefined4 uVar2;

  iVar1 = elapsed_hal_ticks(*last_pack_measurements_tick_ptr_080141a0);
  if (0x13 < iVar1) {
    iVar1 = is_dc_power_mode();
    if (iVar1 == 0) {
      refresh_pack_and_cell_voltage_estimates(charger_runtime_addr_080141a8,primary_settings_ptr_080141a4);
    }
    else {
      *(undefined2 *)(charger_runtime_addr_080141a8 + 0x4e) = *(undefined2 *)(charger_runtime_addr_080141a8 + 0x30);
    }
    uVar2 = HAL_GetTick();
    *last_pack_measurements_tick_ptr_080141a0 = uVar2;
  }
  return;
}

/* 0x080141AC - Update elapsed seconds and integrate current in mA into capacity in mAh. */
void accumulate_session_time_and_capacity(byte *param_1,int param_2)

{
  undefined2 uVar1;
  ushort uVar2;
  undefined4 uVar3;
  undefined4 uVar4;
  int iVar5;
  undefined4 uVar6;

  if (*DAT_08014450 == '\0') {
    *DAT_08014454 = 0;
    *DAT_08014458 = 0;
  }
  else if (*param_1 < 0xaa) {
    if (param_1[4] == 1) {
      *(int *)(param_1 + 0x40) = *(int *)(param_1 + 0x40) + 1;
      if (((*(char *)(param_2 + 2) == '\x04') || (*(char *)(param_2 + 2) == '\x05')) &&
         ((*(char *)(param_2 + 0xb) == '\x02' || (*(char *)(param_2 + 0xb) == '\x02')))) {
        if (*param_1 == 2) {
          return;
        }
        if (*param_1 == 4) {
          return;
        }
      }
      uVar3 = uint32_to_float32(*(undefined2 *)(param_1 + 0x34));
      uVar3 = soft_float32_add(uVar3,*DAT_08014458);
      *DAT_08014458 = uVar3;
      uVar3 = soft_float32_divide(*DAT_08014458,DAT_0801445c);
      uVar4 = uint32_to_float32(*(undefined2 *)(param_1 + 0x44));
      soft_float32_add(uVar4,uVar3);
      uVar1 = float32_to_uint32();
      *(undefined2 *)(param_1 + 0x44) = uVar1;
      uVar2 = float32_to_uint32(*DAT_08014458);
      uVar3 = int32_to_float32((uint)uVar2 % 0xe10);
      *DAT_08014458 = uVar3;
      *(undefined2 *)(param_1 + 0x48) = *(undefined2 *)(param_1 + 0x44);
      if (((DAT_08014450[2] == '\x04') || (DAT_08014450[2] == '\x05')) && (*DAT_08014460 != '\0')) {
        *(undefined2 *)(cycle_charge_capacity_mah_addr_08014468 + (*DAT_08014464 - 1) * 2) = *(undefined2 *)(param_1 + 0x44);
        *(int *)(cycle_charge_time_sec_addr_0801446c + (*DAT_08014464 - 1) * 4) =
             *(int *)(cycle_charge_time_sec_addr_0801446c + (*DAT_08014464 - 1) * 4) + 1;
      }
    }
    else if (param_1[4] == 2) {
      *(int *)(param_1 + 0x40) = *(int *)(param_1 + 0x40) + 1;
      if (((*(char *)(param_2 + 2) == '\x04') || (*(char *)(param_2 + 2) == '\x05')) &&
         ((*(char *)(param_2 + 0xb) == '\x02' || (*(char *)(param_2 + 0xb) == '\x02')))) {
        if (*param_1 == 2) {
          return;
        }
        if (*param_1 == 4) {
          return;
        }
      }
      uVar3 = uint32_to_float32(*(undefined2 *)(param_1 + 0x36));
      uVar3 = soft_float32_add(uVar3,*DAT_08014458);
      *DAT_08014458 = uVar3;
      uVar3 = soft_float32_divide(*DAT_08014458,DAT_0801445c);
      uVar4 = uint32_to_float32(*(undefined2 *)(param_1 + 0x46));
      soft_float32_add(uVar4,uVar3);
      uVar1 = float32_to_uint32();
      *(undefined2 *)(param_1 + 0x46) = uVar1;
      uVar2 = float32_to_uint32(*DAT_08014458);
      uVar3 = int32_to_float32((uint)uVar2 % 0xe10);
      *DAT_08014458 = uVar3;
      *(undefined2 *)(param_1 + 0x48) = *(undefined2 *)(param_1 + 0x46);
      if (((DAT_08014450[2] == '\x04') || (DAT_08014450[2] == '\x05')) && (*DAT_08014460 != '\0')) {
        *(undefined2 *)(cycle_discharge_capacity_mah_addr_08014474 + (*DAT_08014470 - 1) * 2) = *(undefined2 *)(param_1 + 0x46);
        *(int *)(cycle_discharge_time_sec_addr_08014478 + (*DAT_08014470 - 1) * 4) =
             *(int *)(cycle_discharge_time_sec_addr_08014478 + (*DAT_08014470 - 1) * 4) + 1;
      }
      uVar3 = soft_float32_divide(*DAT_0801447c,DAT_0801445c);
      uVar4 = uint32_to_float32(*DAT_08014480);
      soft_float32_add(uVar4,uVar3);
      uVar1 = float32_to_uint32();
      *DAT_08014480 = uVar1;
      uVar2 = float32_to_uint32(*DAT_0801447c);
      uVar3 = int32_to_float32((uint)uVar2 % 0xe10);
      *DAT_0801447c = uVar3;
    }
    iVar5 = is_nickel_chemistry_selected();
    if (iVar5 == 0) {
      uVar3 = uint32_to_float32(*(undefined1 *)(param_2 + 1));
      uVar4 = uint32_to_float32(*(undefined2 *)(DAT_08014484 + (uint)*(byte *)(param_2 + 2) * 2));
      uVar6 = uint32_to_float32(*(undefined2 *)(param_1 + 0x48));
      uVar4 = soft_float32_multiply(uVar6,uVar4);
      uVar3 = soft_float32_multiply(uVar4,uVar3);
      uVar3 = soft_float32_divide(uVar3,DAT_08014488);
      uVar3 = soft_float32_divide(uVar3,DAT_08014488);
      *DAT_08014454 = uVar3;
    }
    else {
      uVar3 = uint32_to_float32(param_1[0x8c]);
      uVar4 = uint32_to_float32(*(undefined2 *)(DAT_08014484 + (uint)*(byte *)(param_2 + 2) * 2));
      uVar6 = uint32_to_float32(*(undefined2 *)(param_1 + 0x48));
      uVar4 = soft_float32_multiply(uVar6,uVar4);
      uVar3 = soft_float32_multiply(uVar4,uVar3);
      uVar3 = soft_float32_divide(uVar3,DAT_08014488);
      uVar3 = soft_float32_divide(uVar3,DAT_08014488);
      *DAT_08014454 = uVar3;
    }
  }
  return;
}

uint average_nickel_peak_voltage_samples(void)

{
  uint uVar1;
  uint uVar2;

  uVar1 = 0;
  for (uVar2 = 0; uVar2 < 0x14; uVar2 = uVar2 + 1 & 0xff) {
    uVar1 = uVar1 + *(ushort *)(DAT_080144e4 + uVar2 * 2);
  }
  return uVar1 / 0x14 & 0xffff;
}

/* 0x08017A98 - Run the charger services in SysTick context. Also feed LVGL ticks and monitor the fast ADC2 voltage reading. */
void service_charger_systick(void)

{
  byte previous_overvoltage_count;
  byte *lvgl_tick_divider;
  ushort *adc_count_slot;
  ushort adc_value;
  undefined4 adc_float;
  uint overvoltage_limit_mv;

  if ((*charger_fault_code_ptr_08017b74 != '\0') || (*input_fault_code_ptr_08017b78 != '\0')) {
    stop_charger_output_and_clear_mode();
    clear_session_measurements_on_fault();
  }
  dispatch_charger_systick_services();
  service_dc_power_output_5ms(charger_runtime_addr_08017b80,primary_settings_ptr_08017b7c);
  service_battery_task_control();
  lvgl_tick_divider = lvgl_systick_divider_ptr_08017b84;
  *lvgl_systick_divider_ptr_08017b84 = *lvgl_systick_divider_ptr_08017b84 + 1;
  /* Advance the LVGL clock by 5 ms every five SysTicks.
   * LVGL task callbacks run in firmware_main_loop. */
  if (4 < *lvgl_tick_divider) {
    lv_tick_inc(5);
    *lvgl_systick_divider_ptr_08017b84 = 0;
  }
  /* ADC2 channel 7 is the fast voltage reading used by this guard. */
  adc_value = HAL_ADC_GetValue(adc2_handle_ptr_08017b88);
  adc_count_slot = fast_adc2_count_ptr_08017b8c;
  *fast_adc2_count_ptr_08017b8c = adc_value;
  adc_float = int32_to_float32((uint)*adc_count_slot << 4);
  soft_float32_multiply(adc_float,*(undefined4 *)(adc_calibration_table_addr_08017b90 + 0x1c));
  adc_value = float32_to_uint32();
  *fast_adc2_voltage_mv_ptr_08017b94 = adc_value;
  /* Use 28.5 V normally and 34 V during active DC Power operation. */
  overvoltage_limit_mv = 0x6f54;
  if ((*primary_settings_ptr_08017b7c == '\x01') && (*(char *)(charger_runtime_addr_08017b80 + 4) == '\x03')) {
    overvoltage_limit_mv = 34000;
  }
  if (overvoltage_limit_mv < *fast_adc2_voltage_mv_ptr_08017b94) {
    previous_overvoltage_count = *overvoltage_sample_count_ptr_08017b98;
    *overvoltage_sample_count_ptr_08017b98 = *overvoltage_sample_count_ptr_08017b98 + 1;
    /* Trip on the 12th consecutive high reading, or on the first
     * reading more than 1500 mV above the threshold. */
    if ((previous_overvoltage_count < 0xb) && ((uint)*fast_adc2_voltage_mv_ptr_08017b94 <= overvoltage_limit_mv + 0x5dc)) {
      return;
    }
    stop_charger_output_and_clear_mode();
    *charger_fault_code_ptr_08017b74 = '\n';
    *overvoltage_sample_count_ptr_08017b98 = 0;
    if (*fault_snapshot_kind_ptr_08017b9c == 0) {
      *fault_snapshot_kind_ptr_08017b9c = 2;
      *fault_snapshot_reading_ptr_08017ba0 = *fast_adc2_voltage_mv_ptr_08017b94;
      *fault_snapshot_limit_ptr_08017ba4 = (short)overvoltage_limit_mv;
    }
  }
  else {
    *overvoltage_sample_count_ptr_08017b98 = 0;
  }
  return;
}

void HAL_TIM_PeriodElapsedCallback(int param_1)

{
  byte *pbVar1;

  pbVar1 = DAT_080186ec;
  if ((param_1 == DAT_080186e4) && (*DAT_080186e8 != '\0')) {
    *DAT_080186ec = *DAT_080186ec + 1;
    if (9 < *pbVar1) {
      *pbVar1 = 0;
      service_balance_discharge_pwm();
    }
  }
  return;
}

/* 0x08018DDC - Reset battery feedback and seed charge PWM from measured voltage + 200 mV.
 * The discharge path selects the low-frequency PWM profile and starts at command 50. */
void initialize_battery_output_feedback(int charger_runtime,int task_settings)

{
  short measured_voltage_mv;
  undefined1 uVar2;
  int iVar3;

  *(undefined2 *)(charger_runtime + 0x8a) = 0;
  *(undefined2 *)(charger_runtime + 0x88) = 0;
  *(undefined2 *)(charger_runtime + 0x92) = 0;
  update_charge_pack_voltage_ceiling(charger_runtime,task_settings);
  iVar3 = is_battery_discharge_task_selected();
  if (iVar3 == 0) {
    if (*(char *)(DAT_08018e5c + 0x4a) == '\x01') {
      measured_voltage_mv = *(short *)(charger_runtime + 0x4e);
    }
    else {
      measured_voltage_mv = *(short *)(charger_runtime + 0x30);
    }
    uVar2 = seed_output_pwm_from_voltage_ratio(measured_voltage_mv + 200,charger_runtime + 0x54,0);
    *DAT_08018e60 = uVar2;
  }
  else {
    set_output_pwm_period_profile(1);
    *(undefined2 *)(charger_runtime + 0x54) = 0x32;
  }
  *(undefined4 *)(charger_runtime + 0x58) = 0;
  *(undefined2 *)(charger_runtime + 0x44) = 0;
  *(undefined2 *)(charger_runtime + 0x46) = 0;
  *(undefined1 *)(charger_runtime + 0x4b) = *(undefined1 *)(charger_runtime + 0x4a);
  *charge_feedback_phase_ptr_08018e64 = 0;
  *DAT_08018e68 = (uint)*(ushort *)(task_settings + 0x3a);
  return;
}

/* 0x08018E6C - Seed PWM before enabling PB5. Set the feedback selector to voltage (CV) at startup. */
void seed_dc_power_startup_pwm(int param_1,int param_2)

{
  undefined1 uVar1;

  if (*(short *)(DAT_08018ec0 + 0x1a) == 0) {
    *DAT_08018ec4 = (short)((int)(uint)*(ushort *)(param_2 + 0x46) >> 1);
  }
  else if (*(ushort *)(param_1 + 0x30) < 0x1389) {
    *DAT_08018ec4 = 5000;
  }
  else {
    *DAT_08018ec4 = *(short *)(param_1 + 0x30) + 1000;
  }
  uVar1 = seed_output_pwm_from_voltage_ratio(*DAT_08018ec4,param_1 + 0x54,0);
  *DAT_08018ec8 = uVar1;
  *(undefined4 *)(param_1 + 0x58) = 0;
  *dc_power_cv_selected_ptr_08018ecc = 1;
  return;
}

/* 0x08018F5C - Debounce the internal temperature limit and set fault 8. */
void check_internal_overtemperature(void)

{
  byte bVar1;

  if (**(ushort **)(DAT_08018f90 + 0x10) < 0x385) {
    *DAT_08018f94 = 0;
  }
  else {
    bVar1 = *DAT_08018f94;
    *DAT_08018f94 = bVar1 + 1;
    if (0x28 < (byte)(bVar1 + 1)) {
      *DAT_08018f90 = 8;
      *DAT_08018f94 = 0;
    }
  }
  return;
}

/* 0x08019CF0 - Advance the lithium charge output from startup through completion. */
void step_lithium_charge_state_machine(void)

{
  byte charge_state;
  byte *charger_runtime;
  int result;
  undefined4 now_ms;

  charge_state = *charger_runtime_ptr_08019de0;
  /* PB5 is already high. Wait more than 400 ms, then seed and start TIM1. */
  if (charge_state == LITHIUM_CHARGE_WAIT_FOR_OUTPUT) {
    result = elapsed_hal_ticks(*charge_path_enable_tick_ptr_08019df4);
    if (400 < result) {
      initialize_battery_output_feedback(charger_runtime_ptr_08019de0,battery_task_settings_ptr_08019de4,1);
      start_output_pwm_channels();
      charger_runtime = charger_runtime_ptr_08019de0;
      charger_runtime_ptr_08019de0[4] = 1;
      *charger_runtime = LITHIUM_CHARGE_REGULATE;
      charger_runtime[1] = 0;
      /* Start the current request at 200 mA and service this task every 10 ms. */
      *charge_current_request_ma_ptr_08019dfc = 200;
      *gpiob_bsrr_addr_08019df8 = 0x20;
      *battery_task_interval_ms_ptr_08019e00 = 10;
    }
  }
  else if (charge_state < 7) {
    if (charge_state == LITHIUM_CHARGE_PREPARE_IR) {
      prepare_internal_resistance_test();
      charger_runtime_ptr_08019de0[4] = 1;
    }
    /* The CC/CV logic updates the request. ADC feedback drives the PWM compares. */
    else if (charge_state == LITHIUM_CHARGE_REGULATE) {
      result = update_lithium_charge_current_request(charger_runtime_ptr_08019de0,battery_task_settings_ptr_08019de4);
      if ((result != 0) && (*charger_runtime_ptr_08019de0 = LITHIUM_CHARGE_COMPLETE, *(char *)(secondary_charge_settings_addr_08019de8 + 0xc) != '\0')) {
        /* Holding Voltage (secondary settings +0x0c) starts with PWM stopped. */
        *charge_feedback_phase_ptr_08019dec = 1;
        *holding_voltage_substate_ptr_08019df0 = 0;
        clear_output_pwm_compares();
        stop_output_pwm_channels();
      }
    }
    else if ((charge_state == LITHIUM_CHARGE_MEASURE_IR) && (result = step_internal_resistance_test(charger_runtime_ptr_08019de0), result != 0)) {
      /* The resistance pulse has ended. Record when PB5 is reasserted. */
      *charger_runtime_ptr_08019de0 = LITHIUM_CHARGE_WAIT_FOR_OUTPUT;
      now_ms = HAL_GetTick();
      *charge_path_enable_tick_ptr_08019df4 = now_ms;
      *gpiob_bsrr_addr_08019df8 = 0x20;
    }
  }
  /* Storage can enter here to charge a low pack without an IR pulse. */
  else if (charge_state == LITHIUM_CHARGE_START_WITHOUT_IR) {
    *charger_runtime_ptr_08019de0 = LITHIUM_CHARGE_WAIT_FOR_OUTPUT;
    now_ms = HAL_GetTick();
    *charge_path_enable_tick_ptr_08019df4 = now_ms;
    *gpiob_bsrr_addr_08019df8 = 0x20;
  }
  else if (charge_state == LITHIUM_CHARGE_COMPLETE) {
    if (*(char *)(secondary_charge_settings_addr_08019de8 + 0xc) == '\0') {
      /* The outer battery task finalizer stops the power stage in state 0xFE. */
      *charger_runtime_ptr_08019de0 = LITHIUM_CHARGE_FINISH;
    }
    else {
      service_lithium_holding_voltage(holding_voltage_substate_ptr_08019df0);
    }
  }
  else if (charge_state == LITHIUM_CHARGE_FINISH) {
    /* Clear the battery task run flag. */
    *battery_task_settings_ptr_08019de4 = 0;
  }
  return;
}

/* 0x08019E04 - Ramp the CC request within the configured current and power limits.
 * In CV, adjust that same current request using pack and cell voltages. Return nonzero at charge completion. */
undefined4 update_lithium_charge_current_request(char *charger_runtime,int task_settings)

{
  byte bVar1;
  char feedback_phase;
  ushort uVar3;
  uint *puVar4;
  byte *pbVar5;
  int iVar6;
  uint uVar7;

  if (charger_runtime[0x4a] == '\x01') {
    charger_runtime[0x32] = '\x01';
  }
  else {
    charger_runtime[0x32] = '\0';
  }
  if ((uint)*(byte *)(task_settings + 1) * (*(ushort *)(task_settings + 0x3e) + 500) <
      (uint)*(ushort *)(charger_runtime + 0x30)) {
    bVar1 = *DAT_0801a230;
    *DAT_0801a230 = *DAT_0801a230 + 1;
    if (0x95 < bVar1) {
      *DAT_0801a234 = 0xf;
    }
  }
  else {
    *DAT_0801a230 = 0;
  }
  if ((*(ushort *)(task_settings + 0x3e) + 0x46 < (uint)*(ushort *)(charger_runtime + 0x2e)) ||
     (*(ushort *)(task_settings + 0x3e) + 0x78 < (uint)*(ushort *)(charger_runtime + 0x2c))) {
    bVar1 = *DAT_0801a238;
    *DAT_0801a238 = *DAT_0801a238 + 1;
    if (0x95 < bVar1) {
      *DAT_0801a234 = 0xf;
    }
  }
  else {
    *DAT_0801a238 = 0;
  }
  feedback_phase = *charge_feedback_phase_ptr_0801a23c;
  if (feedback_phase == '\0') {
    if (*charger_runtime == -0x56) {
      *DAT_0801a240 = 500;
    }
    else {
      *DAT_0801a240 =
           (uint)((*charger_power_budget_mw_ptr_0801a244 - *(int *)(charger_runtime + 0x58)) * 1000) /
           (uint)*(ushort *)(charger_runtime + 0x30);
    }
    if (*DAT_0801a240 < (uint)*(ushort *)(task_settings + 0x3a)) {
      uVar3 = (ushort)*DAT_0801a240;
    }
    else {
      uVar3 = *(ushort *)(task_settings + 0x3a);
    }
    if ((int)(uint)*charge_current_request_ma_ptr_0801a248 < (int)(uVar3 - 10)) {
      bVar1 = *DAT_0801a24c;
      *DAT_0801a24c = *DAT_0801a24c + 1;
      if (10 < bVar1) {
        *charge_current_request_ma_ptr_0801a248 = *charge_current_request_ma_ptr_0801a248 + 5;
      }
    }
    else {
      *DAT_0801a24c = 0;
      if ((uVar3 + 10 < (uint)*charge_current_request_ma_ptr_0801a248) && (100 < *charge_current_request_ma_ptr_0801a248)) {
        *charge_current_request_ma_ptr_0801a248 = *charge_current_request_ma_ptr_0801a248 - 10;
      }
    }
    if (charger_runtime[0x4a] != '\0') {
      if (*(ushort *)(task_settings + 0x3e) + 5 < (uint)*(ushort *)(charger_runtime + 0x2c)) {
        bVar1 = *DAT_0801a250;
        *DAT_0801a250 = *DAT_0801a250 + 1;
        if (10 < bVar1) {
          *charge_feedback_phase_ptr_0801a23c = '\x01';
        }
      }
      else if (*DAT_0801a250 != 0) {
        *DAT_0801a250 = *DAT_0801a250 - 1;
      }
    }
    if (*charge_pack_voltage_ceiling_mv_ptr_0801a254 < *(ushort *)(charger_runtime + 0x30)) {
      bVar1 = DAT_0801a250[1];
      DAT_0801a250[1] = DAT_0801a250[1] + 1;
      if (10 < bVar1) {
        *charge_feedback_phase_ptr_0801a23c = '\x01';
      }
    }
    else if (DAT_0801a250[1] != 0) {
      DAT_0801a250[1] = DAT_0801a250[1] - 1;
    }
    pbVar5 = DAT_0801a25c;
    if (((*charge_pack_voltage_ceiling_mv_ptr_0801a254 < *(ushort *)(charger_runtime + 0x30)) ||
        (*(short *)(charger_runtime + 0x54) == *DAT_0801a258)) && (*(ushort *)(charger_runtime + 0x34) < 0x32)) {
      bVar1 = *DAT_0801a25c;
      *DAT_0801a25c = *DAT_0801a25c + 1;
      if (2 < bVar1) {
        *charge_feedback_phase_ptr_0801a23c = '\x02';
        *DAT_0801a260 = 0;
        *pbVar5 = 0;
      }
    }
    else if (*DAT_0801a25c != 0) {
      *DAT_0801a25c = *DAT_0801a25c - 1;
    }
  }
  else if (feedback_phase == '\x01') {
    if (charger_runtime[0x4a] == '\0') {
      uVar7 = (uint)*charge_pack_voltage_ceiling_mv_ptr_0801a254;
      uVar3 = *(ushort *)(charger_runtime + 0x30);
      if ((uVar3 < uVar7) && (*charge_current_request_ma_ptr_0801a248 < *(ushort *)(task_settings + 0x3a))) {
        bVar1 = *DAT_0801a24c;
        *DAT_0801a24c = *DAT_0801a24c + 1;
        if (10 < bVar1) {
          *charge_current_request_ma_ptr_0801a248 = *charge_current_request_ma_ptr_0801a248 + 5;
        }
      }
      else {
        *DAT_0801a24c = 0;
        if ((uVar7 + 10 < (uint)uVar3) && (0x96 < *charge_current_request_ma_ptr_0801a248)) {
          *charge_current_request_ma_ptr_0801a248 = *charge_current_request_ma_ptr_0801a248 - 0x14;
        }
      }
    }
    else {
      uVar7 = (uint)(ushort)(*(short *)(task_settings + 0x3e) + 5);
      uVar3 = *(ushort *)(charger_runtime + 0x2c);
      if ((uVar3 < uVar7) && (*charge_current_request_ma_ptr_0801a248 < *(ushort *)(task_settings + 0x3a))) {
        bVar1 = *DAT_0801a24c;
        *DAT_0801a24c = *DAT_0801a24c + 1;
        if (10 < bVar1) {
          *charge_current_request_ma_ptr_0801a248 = *charge_current_request_ma_ptr_0801a248 + 5;
        }
      }
      else {
        *DAT_0801a24c = 0;
        if ((uVar7 + 5 < (uint)uVar3) && (0x96 < *charge_current_request_ma_ptr_0801a248)) {
          *charge_current_request_ma_ptr_0801a248 = *charge_current_request_ma_ptr_0801a248 - 0x14;
        }
      }
    }
    puVar4 = DAT_0801a240;
    if (*charger_runtime == -0x56) {
      *DAT_0801a240 = 500;
      if (*puVar4 < (uint)*(ushort *)(charger_runtime + 0x34)) {
        uVar7 = (uint)(ushort)*DAT_0801a240;
      }
    }
    else if (*charger_runtime == '\x01') {
      *DAT_0801a240 =
           (uint)((*charger_power_budget_mw_ptr_0801a244 - *(int *)(charger_runtime + 0x58)) * 1000) /
           (uint)*(ushort *)(charger_runtime + 0x30);
      if (*puVar4 < (uint)*(ushort *)(task_settings + 0x3a)) {
        uVar3 = (ushort)*DAT_0801a240;
      }
      else {
        uVar3 = *(ushort *)(task_settings + 0x3a);
      }
      uVar7 = (uint)uVar3;
      iVar6 = should_check_charge_termination(charger_runtime,task_settings);
      if (iVar6 == 1) {
        iVar6 = check_battery_voltage_cutoff(charger_runtime,task_settings,0);
        pbVar5 = DAT_0801a264;
        if (iVar6 == 1) {
          *DAT_0801a264 = 0;
          feedback_phase = charger_runtime[0x56];
          charger_runtime[0x56] = feedback_phase + 1U;
          if (0x32 < (byte)(feedback_phase + 1U)) {
            charger_runtime[0x56] = '\0';
            return 1;
          }
        }
        else if ((iVar6 == 2) &&
                (bVar1 = *DAT_0801a264, *DAT_0801a264 = *DAT_0801a264 + 1, 0x32 < bVar1)) {
          charger_runtime[0x56] = '\0';
          *pbVar5 = 0;
          *charge_feedback_phase_ptr_0801a23c = '\x05';
        }
        else if (*(char *)(task_settings + 1) == '\x01') {
          charger_runtime[0x56] = '\0';
        }
        if (((*(ushort *)(charger_runtime + 0x34) < 200) && (charger_runtime[0x4a] == '\x01')) ||
           (charger_runtime[0x4a] == '\0')) {
          if (*DAT_0801a268 == '\0') {
            *DAT_0801a270 = *(int *)(DAT_0801a26c + 0x40);
            *DAT_0801a268 = '\x01';
          }
          if (((charger_runtime[0x4a] == '\x01') &&
              (0x3b < (uint)(*(int *)(charger_runtime + 0x40) - *DAT_0801a270))) ||
             ((charger_runtime[0x4a] == '\0' && (0x3b < (uint)(*(int *)(charger_runtime + 0x40) - *DAT_0801a270)))))
          {
            *DAT_0801a268 = '\0';
            charger_runtime[0x56] = '\0';
            return 1;
          }
        }
        else {
          *DAT_0801a268 = '\0';
        }
      }
      else {
        *DAT_0801a268 = '\0';
        if (*DAT_0801a264 != 0) {
          *DAT_0801a264 = *DAT_0801a264 - 1;
        }
        if (charger_runtime[0x56] != '\0') {
          charger_runtime[0x56] = charger_runtime[0x56] + -1;
        }
      }
    }
    if (uVar7 < *(ushort *)(charger_runtime + 0x34)) {
      bVar1 = *DAT_0801a274;
      *DAT_0801a274 = *DAT_0801a274 + 1;
      if (2 < bVar1) {
        *charge_feedback_phase_ptr_0801a23c = '\0';
        *charge_current_request_ma_ptr_0801a248 = (ushort)uVar7;
      }
    }
    else if (*DAT_0801a274 != 0) {
      *DAT_0801a274 = *DAT_0801a274 - 1;
    }
    pbVar5 = DAT_0801a25c;
    if (((*charge_pack_voltage_ceiling_mv_ptr_0801a254 < *(ushort *)(charger_runtime + 0x30)) ||
        (*(short *)(charger_runtime + 0x54) == *DAT_0801a258)) && (*(ushort *)(charger_runtime + 0x34) < 0x32)) {
      bVar1 = *DAT_0801a25c;
      *DAT_0801a25c = *DAT_0801a25c + 1;
      if (2 < bVar1) {
        *DAT_0801a368 = 2;
        *DAT_0801a36c = 0;
        *pbVar5 = 0;
      }
    }
    else if (*DAT_0801a370 != '\0') {
      *DAT_0801a370 = *DAT_0801a370 + -1;
    }
  }
  else if (feedback_phase == '\x02') {
    *DAT_0801a374 = 0x32;
    if (0x32 < *(ushort *)(DAT_0801a378 + 0x34)) {
      *DAT_0801a368 = 0;
    }
    pbVar5 = DAT_0801a36c;
    bVar1 = *DAT_0801a36c;
    *DAT_0801a36c = bVar1 + 1;
    if (0x32 < (byte)(bVar1 + 1)) {
      *pbVar5 = 0;
      if (*charger_runtime == '\x01') {
        *DAT_0801a37c = 3;
      }
      else {
        *charger_runtime = -2;
      }
    }
  }
  else if (feedback_phase == '\x05') {
    clear_output_pwm_compares();
    *DAT_0801a374 = 0;
    iVar6 = check_battery_voltage_cutoff(charger_runtime,task_settings,0);
    pbVar5 = DAT_0801a380;
    if (iVar6 == 1) {
      feedback_phase = charger_runtime[0x56];
      charger_runtime[0x56] = feedback_phase + 1U;
      if (0x32 < (byte)(feedback_phase + 1U)) {
        *DAT_0801a380 = 0;
        charger_runtime[0x56] = '\0';
        return 1;
      }
    }
    else if (iVar6 == 0) {
      bVar1 = *DAT_0801a380;
      *DAT_0801a380 = bVar1 + 1;
      if (0x32 < (byte)(bVar1 + 1)) {
        charger_runtime[0x56] = '\0';
        *pbVar5 = 0;
        *DAT_0801a374 = 0x96;
        *DAT_0801a368 = 1;
      }
    }
    else {
      if (charger_runtime[0x56] != '\0') {
        charger_runtime[0x56] = charger_runtime[0x56] + -1;
      }
      if (*DAT_0801a380 != 0) {
        *DAT_0801a380 = *DAT_0801a380 - 1;
      }
    }
  }
  return 0;
}

undefined4 should_check_charge_termination(int param_1,int param_2)

{
  if (*(ushort *)(param_1 + 0x34) < *(ushort *)(param_1 + 0x38)) {
    return 1;
  }
  if (*(ushort *)(param_1 + 0x34) < 400) {
    if ((*(char *)(param_1 + 0x4a) == '\x01') &&
       (*(ushort *)(param_2 + 0x3e) + 5 < (uint)*(ushort *)(param_1 + 0x2e))) {
      return 1;
    }
    if ((*(char *)(param_1 + 0x4a) == '\x01') &&
       (*(ushort *)(param_2 + 0x3e) + 0x1e < (uint)*(ushort *)(param_1 + 0x2c))) {
      return 1;
    }
    if ((*(char *)(param_1 + 0x4a) == '\0') &&
       ((uint)*(byte *)(param_2 + 1) * (*(ushort *)(param_2 + 0x3e) + 10) <
        (uint)*(ushort *)(param_1 + 0x30))) {
      return 1;
    }
    if ((*(char *)(param_2 + 1) == '\x01') && (*(ushort *)(param_1 + 0x34) < 300)) {
      return 1;
    }
    if (((int)(*(ushort *)(param_1 + 0x30) - 2000) < (int)(uint)*(ushort *)(DAT_0801a414 + 8)) &&
       ((uint)*(ushort *)(DAT_0801a414 + 8) < *(ushort *)(param_1 + 0x30) + 2000)) {
      return 1;
    }
  }
  return 0;
}

/* 0x0801A454 - Compare pack or cell voltage with the storage target and choose the charge or discharge path. */
void step_lithium_storage_task(void)

{
  undefined2 uVar1;
  undefined4 uVar2;
  int iVar3;
  undefined8 uVar4;
  undefined8 uVar5;

  if (*DAT_0801a5d4 == '\0') {
    *DAT_0801a5d4 = '\x01';
    uVar2 = HAL_GetTick();
    *DAT_0801a5d8 = uVar2;
  }
  else {
    iVar3 = elapsed_hal_ticks(*DAT_0801a5d8);
    if (0xfa < iVar3) {
      if (*DAT_0801a5dc == '\0') {
        if (DAT_0801a5dc[0x4a] == '\0') {
          if (*(ushort *)(DAT_0801a5dc + 0x4e) < 0x1069) {
            uVar4 = uint32_to_float64(*(undefined2 *)(DAT_0801a5dc + 0x4e));
            int32_to_float32(0x1068 - (uint)*(ushort *)(DAT_0801a5dc + 0x4e));
            uVar5 = float32_to_float64();
            uVar5 = soft_float64_multiply((int)uVar5,(int)((ulonglong)uVar5 >> 0x20),DAT_0801a5f0,
                                 DAT_0801a5f4);
            uVar5 = soft_float64_reverse_subtract((int)uVar5,(int)((ulonglong)uVar5 >> 0x20),0,DAT_0801a5ec);
            soft_float64_add((int)uVar5,(int)((ulonglong)uVar5 >> 0x20),(int)uVar4,
                         (int)((ulonglong)uVar4 >> 0x20));
            uVar1 = float64_to_uint32();
          }
          else {
            uVar4 = uint32_to_float64(*(undefined2 *)(DAT_0801a5dc + 0x4e));
            int32_to_float32(*(ushort *)(DAT_0801a5dc + 0x4e) - 0x1068);
            uVar5 = float32_to_float64();
            uVar5 = soft_float64_multiply((int)uVar5,(int)((ulonglong)uVar5 >> 0x20),DAT_0801a5e4,
                                 DAT_0801a5e8);
            uVar5 = soft_float64_add((int)uVar5,(int)((ulonglong)uVar5 >> 0x20),0,DAT_0801a5ec);
            soft_float64_add((int)uVar5,(int)((ulonglong)uVar5 >> 0x20),(int)uVar4,
                         (int)((ulonglong)uVar4 >> 0x20));
            uVar1 = float64_to_uint32();
          }
          iVar3 = compare_with_tolerance(uVar1,(ushort)*(byte *)(DAT_0801a5e0 + 1) *
                                     *(short *)(DAT_0801a5e0 + 0x3e),10);
        }
        else {
          iVar3 = compare_with_tolerance(*(undefined2 *)(DAT_0801a5dc + 0x2e),
                               *(undefined2 *)(DAT_0801a5e0 + 0x3e),0);
        }
        if (iVar3 == 0) {
          *DAT_0801a5dc = -2;
          *DAT_0801a5f8 = '\x02';
          DAT_0801a5dc[4] = '\x01';
        }
        else if (iVar3 == 1) {
          *DAT_0801a5f8 = '\x01';
          start_lithium_storage_discharge();
          *DAT_0801a5dc = '\x03';
        }
        else {
          *DAT_0801a5dc = '\a';
          *DAT_0801a5f8 = '\x02';
        }
        DAT_0801a5dc[0x4b] = DAT_0801a5dc[0x4a];
      }
      else if (*DAT_0801a5f8 == '\x01') {
        step_battery_discharge_task();
      }
      else if (*DAT_0801a5f8 == '\x02') {
        step_lithium_charge_state_machine();
      }
    }
  }
  return;
}

void start_lithium_storage_discharge(void)

{
  int iVar1;

  disable_pb5_and_clear_output_pwm();
  if (*(char *)(DAT_0801a684 + 0x4a) == '\0') {
    if (*(char *)(DAT_0801a688 + 1) == '\x01') {
      *DAT_0801a68c = *(short *)(DAT_0801a688 + 0x3e) + 0xf;
    }
    else {
      *DAT_0801a68c = (ushort)*(byte *)(DAT_0801a688 + 1) * (*(short *)(DAT_0801a688 + 0x3e) + 0x14)
      ;
    }
  }
  else {
    *DAT_0801a68c = (ushort)*(byte *)(DAT_0801a688 + 1) * (*(short *)(DAT_0801a688 + 0x3e) + 5);
  }
  set_output_pwm_period_profile(1);
  iVar1 = DAT_0801a684;
  *(undefined2 *)(DAT_0801a684 + 0x54) = 0;
  *(undefined4 *)(iVar1 + 0x58) = 0;
  *(undefined2 *)(iVar1 + 0x44) = 0;
  *(undefined2 *)(iVar1 + 0x46) = 0;
  *(undefined1 *)(iVar1 + 0x4b) = *(undefined1 *)(iVar1 + 0x4a);
  *DAT_0801a690 = 0;
  iVar1 = DAT_0801a684;
  *(undefined1 *)(DAT_0801a684 + 4) = 2;
  *(undefined1 *)(iVar1 + 1) = 0;
  start_output_pwm_channels();
  *gpiob_bsrr_addr_0801a694 = 0x20;
  *DAT_0801a698 = 10;
  return;
}

/* 0x0801A69C - Dispatch lithium Balance CHG, Charge, Storage, Discharge and the separate mode-6 sequence. */
void dispatch_lithium_task_mode(void)

{
  char *pcVar1;
  undefined4 uVar2;
  int iVar3;

  pcVar1 = DAT_0801a874;
  switch(DAT_0801a870[0xb]) {
  case 0:
  case 1:
    pcVar1[0x38] = -0x38;
    pcVar1[0x39] = '\0';
    step_lithium_charge_state_machine();
    break;
  case 2:
    *(ushort *)(DAT_0801a874 + 0x38) = *(ushort *)(DAT_0801a870 + 0x3a) / 5;
    if (500 < *(ushort *)(pcVar1 + 0x38)) {
      pcVar1[0x38] = -0xc;
      pcVar1[0x39] = '\x01';
    }
    if (*(ushort *)(DAT_0801a874 + 0x38) < 300) {
      pcVar1 = DAT_0801a874;
      pcVar1[0x38] = ',';
      pcVar1[0x39] = '\x01';
    }
    step_lithium_storage_task();
    break;
  case 3:
    step_battery_discharge_task();
    break;
  case 6:
    if (*DAT_0801a878 == '\0') {
      if ((int)((uint)*(ushort *)(DAT_0801a870 + 0x3e) * (uint)(byte)DAT_0801a870[3] + -0x32) <
          (int)(uint)*(ushort *)(DAT_0801a874 + 0x30)) {
        *DAT_0801a878 = '\x02';
        *(undefined2 *)(DAT_0801a870 + 0x3e) =
             *(undefined2 *)(DAT_0801a870 + (uint)(byte)DAT_0801a870[2] * 4 + 0x4c);
        uVar2 = HAL_GetTick();
        *DAT_0801a87c = uVar2;
      }
      else {
        pcVar1[0x38] = -0x38;
        pcVar1[0x39] = '\0';
        *DAT_0801a878 = '\x01';
      }
    }
    else if (*DAT_0801a878 == '\x01') {
      if ((*DAT_0801a874 == -0x56) || (*DAT_0801a874 == -2)) {
        disable_pb5_and_clear_output_pwm();
        *DAT_0801a874 = '\0';
        uVar2 = HAL_GetTick();
        *DAT_0801a87c = uVar2;
        *DAT_0801a878 = '\x02';
      }
      else {
        step_lithium_charge_state_machine();
      }
    }
    else if (*DAT_0801a878 == '\x02') {
      iVar3 = elapsed_hal_ticks(*DAT_0801a87c);
      if (1000 < iVar3) {
        *DAT_0801a878 = '\x03';
        pcVar1 = DAT_0801a874;
        pcVar1[0x44] = '\0';
        pcVar1[0x45] = '\0';
        pcVar1[0x46] = '\0';
        pcVar1[0x47] = '\0';
        pcVar1[0x48] = '\0';
        pcVar1[0x49] = '\0';
        *DAT_0801a880 = 0;
        *DAT_0801a884 = 0;
        DAT_0801a870[1] = DAT_0801a870[3];
        pcVar1 = DAT_0801a874;
        DAT_0801a874[1] = '\0';
        pcVar1[0x58] = '\0';
        pcVar1[0x59] = '\0';
        pcVar1[0x5a] = '\0';
        pcVar1[0x5b] = '\0';
        *pcVar1 = '\0';
        pcVar1[1] = '\0';
        *(undefined2 *)(DAT_0801a870 + 0x3e) =
             *(undefined2 *)(DAT_0801a870 + (uint)(byte)DAT_0801a870[2] * 4 + 0x4c);
        start_lithium_storage_discharge();
      }
    }
    else if (*DAT_0801a878 == '\x03') {
      step_battery_discharge_task();
      if (*DAT_0801a874 == -2) {
        disable_pb5_and_clear_output_pwm();
        pcVar1 = DAT_0801a874;
        pcVar1[0x44] = '\0';
        pcVar1[0x45] = '\0';
        *DAT_0801a884 = 0;
        DAT_0801a870[1] = DAT_0801a870[3];
        pcVar1 = DAT_0801a874;
        DAT_0801a874[1] = '\0';
        pcVar1[0x58] = '\0';
        pcVar1[0x59] = '\0';
        pcVar1[0x5a] = '\0';
        pcVar1[0x5b] = '\0';
        *pcVar1 = '\0';
        uVar2 = HAL_GetTick();
        *DAT_0801a87c = uVar2;
        *DAT_0801a878 = '\x04';
        *DAT_0801a870 = 1;
      }
    }
    else if (*DAT_0801a878 == '\x04') {
      iVar3 = elapsed_hal_ticks(*DAT_0801a87c);
      if (1000 < iVar3) {
        *DAT_0801a878 = '\x05';
        pcVar1 = DAT_0801a874;
        pcVar1[0x38] = -0x38;
        pcVar1[0x39] = '\0';
        pcVar1[0x58] = '\0';
        pcVar1[0x59] = '\0';
        pcVar1[0x5a] = '\0';
        pcVar1[0x5b] = '\0';
        *(undefined2 *)(DAT_0801a870 + 0x3e) =
             *(undefined2 *)(DAT_0801a870 + (uint)(byte)DAT_0801a870[2] * 2 + 0x7e);
      }
    }
    else if (*DAT_0801a878 == '\x05') {
      step_lithium_charge_state_machine();
    }
  }
  return;
}

void step_nickel_charge_and_repeak(void)

{
  byte bVar1;
  byte *pbVar2;
  int iVar3;
  undefined4 uVar4;

  bool bVar5;

  bVar1 = *DAT_0801d8f4;
  if (bVar1 == 5) {
    *DAT_0801d8f8 = '\0';
    iVar3 = step_internal_resistance_test(DAT_0801d8f4);
    if (iVar3 != 0) {
      *DAT_0801d8f4 = 6;
      uVar4 = HAL_GetTick();
      *DAT_0801d90c = uVar4;
      *gpiob_bsrr_addr_0801d904 = 0x20;
    }
    goto code_r0x0801d8f2;
  }
  if (bVar1 < 6) {
    if (bVar1 == 0) {
      prepare_internal_resistance_test();
      DAT_0801d8f4[4] = 1;
      goto code_r0x0801d8f2;
    }
    if (bVar1 == 1) {
      if ((*DAT_0801d8f8 != '\x01') && (*DAT_0801d8fc < 6)) {
        *DAT_0801d8fc = *DAT_0801d8fc + 1;
      }
      *DAT_0801d8f8 = '\x01';
      iVar3 = update_nickel_charge_current_and_detect_peak(DAT_0801d8f4,DAT_0801d900);
      pbVar2 = DAT_0801d8f4;
      if (iVar3 != 0) {
        if ((DAT_0801d900[0xb] == '\x01') && (DAT_0801d8f4[0x90] == 0)) {
          *DAT_0801d8f4 = 2;
          pbVar2[0x90] = pbVar2[0x90] + 1;
          pbVar2[0x92] = 0;
          pbVar2[0x93] = 0;
          set_buzzer_tone(0xa8c,100,1);
          clear_output_pwm_compares();
          *gpiob_bsrr_addr_0801d904 = 0x20;
        }
        else {
          *DAT_0801d8f4 = 0xaa;
        }
      }
      goto code_r0x0801d8f2;
    }
    bVar5 = bVar1 == 2;
  }
  else {
    if (bVar1 == 6) {
      *DAT_0801d8f8 = '\0';
      iVar3 = elapsed_hal_ticks(*DAT_0801d90c);
      if (400 < iVar3) {
        start_nickel_charge_output(1);
      }
      goto code_r0x0801d8f2;
    }
    if (bVar1 == 0xaa) {
      if (*(byte *)(DAT_0801d910 + 0xb) < 0x32) {
        *DAT_0801d8f4 = 0xfe;
      }
      else {
        service_nickel_postcharge_current(DAT_0801d8f4,DAT_0801d900);
      }
      if (24000 < *(ushort *)(DAT_0801d8f4 + 0x30)) {
        *DAT_0801d8f4 = 0xfe;
      }
      goto code_r0x0801d8f2;
    }
    bVar5 = false;
    if (bVar1 == 0xfe) {
      *DAT_0801d900 = 0;
      goto code_r0x0801d8f2;
    }
  }
  if (bVar5) {
    *DAT_0801d8f8 = '\0';
    if (*charger_second_pending_ptr_0801d908 != '\0') {
      *charger_second_pending_ptr_0801d908 = '\0';
      *(short *)(DAT_0801d8f4 + 0x92) = *(short *)(DAT_0801d8f4 + 0x92) + 1;
    }
    if (*(ushort *)(DAT_0801d8f4 + 0x92) < (ushort)((ushort)(byte)DAT_0801d900[0x19] * 0x3c)) {
      *(undefined2 *)(DAT_0801d8f4 + 0x84) = *(undefined2 *)(DAT_0801d8f4 + 0x30);
    }
    else {
      start_nickel_charge_output(0);
      *DAT_0801d900 = 1;
    }
  }
code_r0x0801d8f2:
  /* Thumb 0x0801D8F2 returns with pop {r4, pc}. */


  return;
}

undefined4 update_nickel_charge_current_and_detect_peak(int param_1,int param_2)

{
  ushort *puVar1;
  char cVar2;
  byte bVar3;
  undefined2 uVar4;
  byte *pbVar5;
  ushort uVar6;
  int iVar7;
  uint uVar8;

  *DAT_0801db40 =
       (uint)((*charger_power_budget_mw_ptr_0801db3c - *(int *)(param_1 + 0x58)) * 1000) / (uint)*(ushort *)(param_1 + 0x30)
  ;
  cVar2 = *DAT_0801db44;
  if (cVar2 == '\0') {
    if (*DAT_0801db40 < 200) {
      uVar8 = (uint)(ushort)*DAT_0801db40;
    }
    else {
      uVar8 = 200;
    }
    if ((*(ushort *)(param_1 + 0x34) < uVar8) && (*DAT_0801db48 < uVar8)) {
      *DAT_0801db48 = *DAT_0801db48 + 5;
    }
    else if ((uVar8 + 100 < (uint)*(ushort *)(param_1 + 0x34)) && (100 < *DAT_0801db48)) {
      *DAT_0801db48 = *DAT_0801db48 - 10;
    }
    if ((5 < *(ushort *)(param_1 + 0x92)) &&
       (iVar7 = detect_low_current_voltage_rise(param_1,DAT_0801db4c), iVar7 == 1)) {
      *DAT_0801db44 = '\x02';
    }
    if (*charger_second_pending_ptr_0801db50 != '\0') {
      *charger_second_pending_ptr_0801db50 = '\0';
      *(short *)(param_1 + 0x92) = *(short *)(param_1 + 0x92) + 1;
    }
    if (0x3b < *(ushort *)(param_1 + 0x92)) {
      *(undefined2 *)(param_1 + 0x92) = 0;
      *(char *)(param_1 + 0x8c) = (char)(*(ushort *)(param_1 + 0x30) / 0x5dc) + '\x01';
      *DAT_0801db44 = '\x01';
      *DAT_0801db54 = 0;
      *(short *)(param_1 + 0x88) = *(short *)(param_1 + 0x88) + 1;
      *DAT_0801db58 = 0;
      *DAT_0801db4c = 0;
    }
  }
  else if (cVar2 == '\x01') {
    if (*DAT_0801db40 < (uint)*(ushort *)(param_2 + 0x3a)) {
      uVar6 = (ushort)*DAT_0801db40;
    }
    else {
      uVar6 = *(ushort *)(param_2 + 0x3a);
    }
    uVar8 = (uint)uVar6;
    uVar6 = *(ushort *)(param_1 + 0x34);
    if ((uVar6 < uVar8) && (*DAT_0801db48 < uVar8)) {
      bVar3 = *DAT_0801db5c;
      *DAT_0801db5c = *DAT_0801db5c + 1;
      if (10 < bVar3) {
        *DAT_0801db48 = *DAT_0801db48 + 5;
      }
    }
    else {
      *DAT_0801db5c = 0;
      if ((uVar8 + 10 < (uint)uVar6) && (100 < *DAT_0801db48)) {
        *DAT_0801db48 = *DAT_0801db48 - 10;
      }
    }
    iVar7 = detect_low_current_voltage_rise(param_1,DAT_0801db4c);
    if (iVar7 == 1) {
      *DAT_0801db44 = '\x02';
    }
    if ((uint)*(byte *)(param_1 + 0x8c) * 0x708 < (uint)*(ushort *)(param_1 + 0x30)) {
      bVar3 = *DAT_0801db58;
      *DAT_0801db58 = bVar3 + 1;
      if ((byte)(bVar3 + 1) < 0x65) {
        if (*DAT_0801db58 != 0) {
          *DAT_0801db58 = *DAT_0801db58 - 1;
        }
      }
      else {
        *DAT_0801db44 = '\0';
        *DAT_0801db4c = 0;
      }
    }
    if (*charger_second_pending_ptr_0801db50 != '\0') {
      *charger_second_pending_ptr_0801db50 = '\0';
      pbVar5 = DAT_0801db54;
      uVar4 = *(undefined2 *)(param_1 + 0x30);
      bVar3 = *DAT_0801db54;
      *DAT_0801db54 = *DAT_0801db54 + 1;
      *(undefined2 *)(param_1 + 0x5c + (uint)bVar3 * 2) = uVar4;
      if (0x13 < *pbVar5) {
        *pbVar5 = 0;
        uVar6 = average_nickel_peak_voltage_samples();
        puVar1 = (ushort *)(param_1 + 0x84);
        *puVar1 = uVar6;
        if (*(ushort *)(param_1 + 0x8a) < *puVar1) {
          *(ushort *)(param_1 + 0x8a) = *puVar1;
        }
        if ((uint)*(ushort *)(param_2 + 0x5a) + (uint)*puVar1 <= (uint)*(ushort *)(param_1 + 0x8a))
        {
          return 1;
        }
      }
    }
    if (*(ushort *)(param_2 + 0x1c) <= *(ushort *)(DAT_0801db60 + 0xe)) {
      return 1;
    }
  }
  else if (cVar2 == '\x02') {
    iVar7 = service_charge_current_recovery_probe(param_1);
    if (iVar7 == 1) {
      *DAT_0801db44 = '\x01';
    }
    *DAT_0801db4c = 0;
  }
  return 0;
}

void start_nickel_charge_output(int param_1)

{
  undefined1 *puVar1;
  undefined1 *puVar2;

  initialize_battery_output_feedback(DAT_0801dbc0,DAT_0801dbbc,0);
  puVar1 = DAT_0801dbc0;
  DAT_0801dbc0[4] = 1;
  *puVar1 = 1;
  puVar1[1] = 0;
  *DAT_0801dbc4 = 200;
  *gpiob_bsrr_addr_0801dbc8 = 0x20;
  puVar1 = DAT_0801dbc0;
  *(undefined2 *)(DAT_0801dbc0 + 0x84) = *(undefined2 *)(DAT_0801dbc0 + 0x30);
  puVar2 = DAT_0801dbc0;
  DAT_0801dbc0[0x8c] = (char)(*(ushort *)(puVar1 + 0x84) / 0x5dc) + '\x01';
  if (param_1 == 1) {
    puVar2[0x90] = 0;
  }
  *DAT_0801dbcc = 10;
  return;
}

void step_nickel_charge_discharge_cycle(undefined1 param_1)

{
  byte bVar1;
  byte *pbVar2;
  byte *pbVar3;
  undefined4 uVar4;
  int iVar5;
  bool bVar6;

  bVar1 = *DAT_0801ddfc;
  if (bVar1 == 4) {
LAB_0801dd36:
    *DAT_0801de0c = '\0';
    clear_output_pwm_compares();
    if ((byte)DAT_0801de00[0x14] <= DAT_0801ddfc[0x90]) {
      *DAT_0801ddfc = 0xaa;
      return;
    }
    if (*charger_second_pending_ptr_0801de18 != '\0') {
      *charger_second_pending_ptr_0801de18 = '\0';
      *(short *)(DAT_0801ddfc + 0x92) = *(short *)(DAT_0801ddfc + 0x92) + 1;
    }
    if (*(ushort *)(DAT_0801ddfc + 0x92) < (ushort)((ushort)(byte)DAT_0801de00[0x19] * 0x3c)) {
      *(undefined2 *)(DAT_0801ddfc + 0x84) = *(undefined2 *)(DAT_0801ddfc + 0x30);
      return;
    }
    if (*DAT_0801ddfc == 2) {
      *(undefined2 *)(DAT_0801de00 + 0x3e) = 900;
      start_nickel_cycle_discharge();
      pbVar2 = DAT_0801ddfc;
      *DAT_0801ddfc = 3;
      pbVar2[4] = 2;
    }
    else {
      *(undefined2 *)(DAT_0801de00 + 0x3e) = 0x708;
      start_nickel_charge_output(0);
    }
    *DAT_0801de00 = 1;
    return;
  }
  if (bVar1 < 5) {
    if (bVar1 == 0) {
      DAT_0801de00[0x15] = param_1;
      pbVar2 = DAT_0801ddfc;
      *(undefined2 *)(DAT_0801ddfc + 0x84) = *(undefined2 *)(DAT_0801ddfc + 0x30);
      pbVar3 = DAT_0801ddfc;
      DAT_0801ddfc[0x8c] = (char)(*(ushort *)(pbVar2 + 0x84) / 0x5dc) + 1;
      pbVar3[0x90] = 0;
      if (DAT_0801de00[0x15] == '\0') {
        *pbVar3 = 6;
        uVar4 = HAL_GetTick();
        *DAT_0801de04 = uVar4;
        *gpiob_bsrr_addr_0801de08 = 0x20;
      }
      else {
        *(undefined2 *)(DAT_0801de00 + 0x3e) =
             *(undefined2 *)(DAT_0801de00 + (uint)(byte)DAT_0801de00[2] * 4 + 0x4c);
        start_nickel_cycle_discharge();
        pbVar2 = DAT_0801ddfc;
        *DAT_0801ddfc = 3;
        pbVar2[4] = 2;
      }
      *DAT_0801de0c = '\0';
      return;
    }
    if (bVar1 == 1) {
      if ((*DAT_0801de0c != '\x01') && (*DAT_0801de10 < 6)) {
        *DAT_0801de10 = *DAT_0801de10 + 1;
      }
      *DAT_0801de0c = '\x01';
      *(undefined2 *)(DAT_0801de00 + 0x3e) = 0x708;
      iVar5 = update_nickel_charge_current_and_detect_peak(DAT_0801ddfc);
      pbVar2 = DAT_0801ddfc;
      if (iVar5 == 0) {
        return;
      }
      *DAT_0801ddfc = 2;
      if (DAT_0801de00[0x15] == '\x01') {
        pbVar2[0x90] = pbVar2[0x90] + 1;
      }
      pbVar2 = DAT_0801ddfc;
      pbVar2[0x92] = 0;
      pbVar2[0x93] = 0;
      set_buzzer_tone(0xa8c,100,1);
      *gpiob_bsrr_addr_0801de08 = 0x20;
      return;
    }
    if (bVar1 == 2) goto LAB_0801dd36;
    bVar6 = bVar1 == 3;
  }
  else {
    if (bVar1 == 6) {
      *DAT_0801de0c = '\0';
      iVar5 = elapsed_hal_ticks(*DAT_0801de04);
      if (iVar5 < 0x191) {
        return;
      }
      start_nickel_charge_output(1);
      return;
    }
    if (bVar1 == 0xaa) {
      *DAT_0801ddfc = 0xfe;
      return;
    }
    bVar6 = false;
    if (bVar1 == 0xfe) goto LAB_0801ddec;
  }
  if (bVar6) {
    if ((*DAT_0801de0c != '\x02') && (*DAT_0801de14 < 6)) {
      *DAT_0801de14 = *DAT_0801de14 + 1;
    }
    *DAT_0801de0c = '\x02';
    iVar5 = update_discharge_current_request(DAT_0801ddfc,DAT_0801de00);
    pbVar2 = DAT_0801ddfc;
    if (iVar5 == 0) {
      return;
    }
    *DAT_0801ddfc = 4;
    if (DAT_0801de00[0x15] == '\0') {
      pbVar2[0x90] = pbVar2[0x90] + 1;
    }
    pbVar2 = DAT_0801ddfc;
    pbVar2[0x92] = 0;
    pbVar2[0x93] = 0;
    set_buzzer_tone(0xa8c,100,1);
    *gpiob_bsrr_addr_0801de08 = 0x20;
    return;
  }
LAB_0801ddec:
  *DAT_0801de00 = 0;
  return;
}

void service_nickel_postcharge_current(int param_1)

{
  uint *puVar1;
  int iVar2;
  uint uVar3;

  puVar1 = DAT_0801df30;
  if (*DAT_0801df28 == '\0') {
    *DAT_0801df30 =
         (uint)((*charger_power_budget_mw_ptr_0801df2c - *(int *)(param_1 + 0x58)) * 1000) /
         (uint)*(ushort *)(param_1 + 0x30);
    if (*puVar1 < 200) {
      uVar3 = (uint)(ushort)*puVar1;
    }
    else {
      uVar3 = 200;
    }
    if ((*(ushort *)(param_1 + 0x34) < uVar3) && (*DAT_0801df34 < uVar3)) {
      *DAT_0801df34 = *DAT_0801df34 + 5;
    }
    else if ((uVar3 + 100 < (uint)*(ushort *)(param_1 + 0x34)) && (100 < *DAT_0801df34)) {
      *DAT_0801df34 = *DAT_0801df34 - 10;
    }
    iVar2 = detect_low_current_voltage_rise(param_1,DAT_0801df38);
    if (iVar2 == 1) {
      *DAT_0801df28 = '\x02';
    }
  }
  else if (*DAT_0801df28 == '\x02') {
    iVar2 = service_charge_current_recovery_probe(param_1);
    if (iVar2 == 1) {
      *DAT_0801df3c = 0;
    }
    *DAT_0801df38 = 0;
  }
  return;
}

/* 0x0801DF40 (FUN_0801df40) - Dispatch NiMH/NiCd task modes from settings +0x0B. */
void dispatch_nickel_task_mode(void)

{
  const battery_task_settings_prefix_t *settings =
      (const battery_task_settings_prefix_t *)(uintptr_t)battery_task_settings_addr_0801dfa4;

  *(undefined1 *)(charger_runtime_addr_0801dfa0 + 0x32) = 0;
  switch ((nickel_task_mode_t)settings->task_mode) {
  case NICKEL_TASK_CHARGE:
  case NICKEL_TASK_REPEAK:
    step_nickel_charge_and_repeak();
    break;
  case NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE:
    step_nickel_charge_discharge_cycle(0);
    break;
  case NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE:
    step_nickel_charge_discharge_cycle(1);
    break;
  case NICKEL_TASK_DISCHARGE:
    if ((*DAT_0801dfa8 != '\x02') && (*DAT_0801dfac < 6)) {
      *DAT_0801dfac = *DAT_0801dfac + 1;
    }
    *DAT_0801dfa8 = '\x02';
    step_battery_discharge_task();
  }
  return;
}

/* 0x08020660 (FUN_08020660) - Lead-acid charge sequencing around the initial internal-resistance test. */
void step_lead_acid_charge_state_machine(void)

{
  byte bVar1;
  byte *pbVar2;
  int iVar3;
  undefined4 uVar4;

  bVar1 = *charger_runtime_ptr_08020700;
  if (bVar1 == 5) {
    iVar3 = step_internal_resistance_test(charger_runtime_ptr_08020700);
    if (iVar3 != 0) {
      *charger_runtime_ptr_08020700 = 6;
      uVar4 = HAL_GetTick();
      *lead_acid_post_ir_start_tick_ptr_08020708 = uVar4; /* Begin the post-test settling interval. */
      *gpiob_bsrr_addr_0802070c = 0x20; /* Assert PB5 (B6NEO_OUTPUT_ENABLE_PIN). */
    }
  }
  else if (bVar1 < 6) {
    if (bVar1 == 0) {
      prepare_internal_resistance_test();
      charger_runtime_ptr_08020700[4] = 1;
    }
    else if ((bVar1 == 1) && (iVar3 = service_lead_acid_charge_regulation(charger_runtime_ptr_08020700,battery_task_settings_ptr_08020704), iVar3 != 0)) {
      *charger_runtime_ptr_08020700 = 0xfe;
    }
  }
  else if (bVar1 == 6) {
    iVar3 = elapsed_hal_ticks(*lead_acid_post_ir_start_tick_ptr_08020708);
    if (400 < iVar3) { /* Start regulation once more than 400 ms have elapsed. */
      initialize_battery_output_feedback(charger_runtime_ptr_08020700,battery_task_settings_ptr_08020704,1);
      pbVar2 = charger_runtime_ptr_08020700;
      charger_runtime_ptr_08020700[4] = 1;
      *pbVar2 = 1;
      pbVar2[1] = 0;
      *charge_current_request_ma_ptr_08020710 = 200;
      *gpiob_bsrr_addr_0802070c = 0x20;
      *battery_task_interval_ms_ptr_08020714 = 10;
    }
  }
  else if (bVar1 == 0xfe) {
    *battery_task_settings_ptr_08020704 = 0; /* Clear the active task mode byte on terminal state 0xFE. */
  }
  return;
}

/* 0x08020718 (FUN_08020718) - Adjust the current request using measured voltage, task limits and the power budget. Return 1 on charge termination. */
undefined4 service_lead_acid_charge_regulation(char *param_1,int param_2)

{
  byte bVar1;
  char cVar2;
  ushort uVar3;
  ushort uVar4;
  uint *puVar5;
  byte *pbVar6;
  int iVar7;
  uint uVar8;

  param_1[0x32] = '\0';
  if ((uint)*(byte *)(param_2 + 1) * (*(ushort *)(param_2 + 0x3e) + 300) <
      (uint)*(ushort *)(param_1 + 0x30)) {
    bVar1 = *DAT_08020a10;
    *DAT_08020a10 = *DAT_08020a10 + 1;
    if (99 < bVar1) {
      *DAT_08020a14 = 0xf;
    }
  }
  else {
    *DAT_08020a10 = 0;
  }
  cVar2 = *DAT_08020a18;
  if (cVar2 == '\0') {
    if (*param_1 == -0x56) {
      *DAT_08020a1c = 1000;
    }
    else {
      *DAT_08020a1c =
           (uint)((*charger_power_budget_mw_ptr_08020a20 - *(int *)(param_1 + 0x58)) * 1000) /
           (uint)*(ushort *)(param_1 + 0x30);
    }
    if (*DAT_08020a1c < (uint)*(ushort *)(param_2 + 0x3a)) {
      uVar3 = (ushort)*DAT_08020a1c;
    }
    else {
      uVar3 = *(ushort *)(param_2 + 0x3a);
    }
    uVar8 = (uint)uVar3;
    uVar3 = *(ushort *)(param_1 + 0x34);
    if ((uVar3 < uVar8) && (*charge_current_request_ma_ptr_08020a24 < uVar8)) {
      bVar1 = *DAT_08020a28;
      *DAT_08020a28 = *DAT_08020a28 + 1;
      if (0x1e < bVar1) {
        *charge_current_request_ma_ptr_08020a24 = *charge_current_request_ma_ptr_08020a24 + 1;
      }
    }
    else {
      *DAT_08020a28 = 0;
      if ((uVar8 + 10 < (uint)uVar3) && (100 < *charge_current_request_ma_ptr_08020a24)) {
        *charge_current_request_ma_ptr_08020a24 = *charge_current_request_ma_ptr_08020a24 - 0x14;
      }
    }
    if (*DAT_08020a2c + 0x14 < (uint)*(ushort *)(param_1 + 0x30)) {
      bVar1 = *DAT_08020a30;
      *DAT_08020a30 = *DAT_08020a30 + 1;
      if (5 < bVar1) {
        *DAT_08020a18 = '\x01';
      }
    }
    else if (*DAT_08020a30 != 0) {
      *DAT_08020a30 = *DAT_08020a30 - 1;
    }
    pbVar6 = DAT_08020a34;
    if ((*DAT_08020a2c + 0x32 < (uint)*(ushort *)(param_1 + 0x30)) &&
       (*(ushort *)(param_1 + 0x34) < 0x32)) {
      bVar1 = *DAT_08020a34;
      *DAT_08020a34 = *DAT_08020a34 + 1;
      if (2 < bVar1) {
        *DAT_08020a18 = '\x02';
        *pbVar6 = 0;
      }
    }
    else if (*DAT_08020a34 != 0) {
      *DAT_08020a34 = *DAT_08020a34 - 1;
    }
  }
  else if (cVar2 == '\x01') {
    uVar3 = *DAT_08020a2c;
    uVar4 = *(ushort *)(param_1 + 0x30);
    if (((uint)uVar4 < (uint)uVar3) && (*charge_current_request_ma_ptr_08020a24 < *(ushort *)(param_2 + 0x3a))) {
      bVar1 = *DAT_08020a28;
      *DAT_08020a28 = *DAT_08020a28 + 1;
      if (0x14 < bVar1) {
        *charge_current_request_ma_ptr_08020a24 = *charge_current_request_ma_ptr_08020a24 + 1;
      }
    }
    else {
      *DAT_08020a28 = 0;
      if ((uVar3 + 10 < (uint)uVar4) && (0x96 < *charge_current_request_ma_ptr_08020a24)) {
        *charge_current_request_ma_ptr_08020a24 = *charge_current_request_ma_ptr_08020a24 - 0x14;
      }
    }
    if (*param_1 == '\x01') {
      iVar7 = should_check_charge_termination(param_1,param_2);
      if (iVar7 == 1) {
        iVar7 = check_battery_voltage_cutoff(param_1,param_2,0);
        if (iVar7 == 0) {
          if (param_1[0x56] != '\0') {
            param_1[0x56] = param_1[0x56] + -1;
          }
        }
        else {
          cVar2 = param_1[0x56];
          param_1[0x56] = cVar2 + 1U;
          if (0x32 < (byte)(cVar2 + 1U)) {
            param_1[0x56] = '\0';
            return 1;
          }
        }
        if (*DAT_08020a38 == '\0') {
          *DAT_08020a40 = *(int *)(DAT_08020a3c + 0x40);
          *DAT_08020a38 = '\x01';
        }
        if (0xb3 < (uint)(*(int *)(param_1 + 0x40) - *DAT_08020a40)) {
          *DAT_08020a38 = '\0';
          param_1[0x56] = '\0';
          return 1;
        }
      }
      else {
        *DAT_08020a38 = '\0';
        if (param_1[0x56] != '\0') {
          param_1[0x56] = param_1[0x56] + -1;
        }
      }
    }
    puVar5 = DAT_08020a1c;
    *DAT_08020a1c =
         (uint)((*charger_power_budget_mw_ptr_08020a20 - *(int *)(param_1 + 0x58)) * 1000) /
         (uint)*(ushort *)(param_1 + 0x30);
    if (*puVar5 < (uint)*(ushort *)(param_2 + 0x3a)) {
      uVar3 = (ushort)*DAT_08020a1c;
    }
    else {
      uVar3 = *(ushort *)(param_2 + 0x3a);
    }
    if (uVar3 < *(ushort *)(param_1 + 0x34)) {
      bVar1 = *DAT_08020a44;
      *DAT_08020a44 = *DAT_08020a44 + 1;
      if (2 < bVar1) {
        *DAT_08020a18 = '\0';
        *charge_current_request_ma_ptr_08020a24 = uVar3;
      }
    }
    else if (*DAT_08020a44 != 0) {
      *DAT_08020a44 = *DAT_08020a44 - 1;
    }
    pbVar6 = DAT_08020a34;
    if (((*DAT_08020a2c < *(ushort *)(param_1 + 0x30)) ||
        (*(short *)(param_1 + 0x54) == *DAT_08020a48)) && (*(ushort *)(param_1 + 0x34) < 0x32)) {
      bVar1 = *DAT_08020a34;
      *DAT_08020a34 = *DAT_08020a34 + 1;
      if (10 < bVar1) {
        *DAT_08020a18 = '\x02';
        *pbVar6 = 0;
      }
    }
    else if (*DAT_08020a34 != 0) {
      *DAT_08020a34 = *DAT_08020a34 - 1;
    }
  }
  else if ((cVar2 == '\x02') && (iVar7 = service_charge_current_recovery_probe(param_1), iVar7 == 1)) {
    *DAT_08020a18 = '\0';
  }
  return 0;
}

/* 0x08020A4C (FUN_08020a4c) - Dispatch Normal, AGM and Cold Charge modes (0-2) or shared discharge (3). */
void dispatch_lead_acid_task_mode(void)

{
  char cVar1;
  int iVar2;

  *(undefined1 *)(charger_runtime_addr_08020a98 + 0x32) = 0;
  iVar2 = charger_runtime_addr_08020a98;
  cVar1 = *(char *)(battery_task_settings_addr_08020a9c + 0xb);
  if (((cVar1 == '\0') || (cVar1 == '\x01')) || (cVar1 == '\x02')) {
    *(ushort *)(charger_runtime_addr_08020a98 + 0x38) = *(ushort *)(battery_task_settings_addr_08020a9c + 0x3a) / 10;
    if (*(ushort *)(iVar2 + 0x38) < 200) {
      *(undefined2 *)(iVar2 + 0x38) = 200;
    }
    step_lead_acid_charge_state_machine();
  }
  else if (cVar1 == '\x03') {
    step_battery_discharge_task();
  }
  return;
}

void clamp_dc_power_settings_to_input_budget(void)

{
  int iVar1;
  uint *puVar2;

  if (*charger_power_budget_mw_ptr_08020d0c < 30000) {
    *DAT_08020d10 = (*charger_power_budget_mw_ptr_08020d0c / 100) * 100;
  }
  else {
    *DAT_08020d10 = 27000;
  }
  if (*DAT_08020d10 < (uint)*(ushort *)(DAT_08020d14 + 0x46)) {
    *(short *)(DAT_08020d14 + 0x46) = (short)*DAT_08020d10;
  }
  if (*(ushort *)(DAT_08020d14 + 0x46) < 5000) {
    *(undefined2 *)(DAT_08020d14 + 0x46) = 5000;
  }
  puVar2 = DAT_08020d18;
  *DAT_08020d18 =
       (int)(((ulonglong)(*charger_power_budget_mw_ptr_08020d0c * 1000) / (ulonglong)*(ushort *)(DAT_08020d14 + 0x46)) / 100
            ) * 100 - 100;
  if (*puVar2 < 1000) {
    *puVar2 = 1000;
  }
  if (10000 < *DAT_08020d18) {
    *DAT_08020d18 = 10000;
  }
  iVar1 = DAT_08020d14;
  if (*DAT_08020d18 < (uint)*(ushort *)(DAT_08020d14 + 0x78)) {
    *(short *)(DAT_08020d14 + 0x3a) = (short)*DAT_08020d18;
    *(undefined2 *)(iVar1 + 0x78) = *(undefined2 *)(iVar1 + 0x3a);
  }
  return;
}

void load_battery_task_voltage_target(int param_1,int param_2,int param_3,int param_4)

{
  char cVar1;
  int iVar2;
  undefined2 *puVar3;
  uint uVar4;

  uVar4 = (uint)*(byte *)(param_1 + 2);
  cVar1 = *(char *)(param_1 + 0xb);
  puVar3 = (undefined2 *)(param_1 + 0x3e);
  iVar2 = is_battery_discharge_task_selected();
  if (param_4 == 1) {
    iVar2 = param_3;
  }
  switch(uVar4) {
  case 0:
    if (cVar1 == '\x02') {
      *puVar3 = *(undefined2 *)(DAT_08023c40 + 0x7e + (uint)*(byte *)(DAT_08023c40 + 2) * 2);
    }
    else if (cVar1 == '\x03') {
      *puVar3 = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    else {
      *puVar3 = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    if ((param_4 == 1) && (param_2 == 1)) {
      if (iVar2 == 1) {
        *puVar3 = 0xce4;
      }
      else {
        *puVar3 = 0x1068;
      }
    }
    break;
  case 1:
    if (cVar1 == '\x02') {
      *puVar3 = *(undefined2 *)(DAT_08023c40 + 0x7e + (uint)*(byte *)(DAT_08023c40 + 2) * 2);
    }
    else if (cVar1 == '\x03') {
      *puVar3 = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    else {
      *puVar3 = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    if ((param_4 == 1) && (param_2 == 1)) {
      if (iVar2 == 1) {
        *puVar3 = 0xc80;
      }
      else {
        *puVar3 = 0x1004;
      }
    }
    break;
  case 2:
    if (cVar1 == '\x02') {
      *puVar3 = *(undefined2 *)(DAT_08023c40 + 0x7e + (uint)*(byte *)(DAT_08023c40 + 2) * 2);
    }
    else if (cVar1 == '\x03') {
      *puVar3 = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    else {
      *puVar3 = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    if ((param_4 == 1) && (param_2 == 1)) {
      if (iVar2 == 1) {
        *puVar3 = 0xb54;
      }
      else {
        *puVar3 = 0xe42;
      }
    }
    break;
  case 3:
    if (cVar1 == '\x02') {
      *puVar3 = *(undefined2 *)(DAT_08023c40 + 0x7e + (uint)*(byte *)(DAT_08023c40 + 2) * 2);
    }
    else if (cVar1 == '\x03') {
      *puVar3 = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    else {
      *puVar3 = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    if ((param_4 == 1) && (param_2 == 1)) {
      if (iVar2 == 1) {
        *puVar3 = 0xd48;
      }
      else {
        *puVar3 = 0x10fe;
      }
    }
    break;
  case 4:
  case 5:
    if (cVar1 == '\x04') {
      *puVar3 = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    else {
      *puVar3 = 0x708;
    }
    *(undefined1 *)(param_1 + 0x18) = 5;
    break;
  case 6:
    if (cVar1 == '\0') {
      *puVar3 = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    else if (cVar1 == '\x03') {
      *puVar3 = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    else {
      *puVar3 = 0x992;
    }
  }
  return;
}

/* Nickel chemistry with a charge/discharge cycle task mode (2 or 3). */
undefined4 is_nickel_cycle_task_selected(undefined4 param_1,undefined4 param_2)

{
  int iVar1;
  undefined4 uVar2;
  int extraout_r2;

  iVar1 = is_nickel_chemistry_selected(DAT_0802c28c,param_2,*(undefined1 *)(DAT_0802c28c + 0xb));
  if ((iVar1 == 0) || ((extraout_r2 != 2 && (extraout_r2 != 3)))) {
    uVar2 = 0;
  }
  else {
    uVar2 = 1;
  }
  return uVar2;
}

/* Nickel chemistry with the Re-Peak task mode (1). */
undefined4 is_nickel_repeak_task_selected(undefined4 param_1,undefined4 param_2)

{
  int iVar1;
  undefined4 uVar2;
  int extraout_r2;

  iVar1 = is_nickel_chemistry_selected(DAT_0802c2a8,param_2,*(undefined1 *)(DAT_0802c2a8 + 0xb));
  if ((iVar1 == 0) || (extraout_r2 != 1)) {
    uVar2 = 0;
  }
  else {
    uVar2 = 1;
  }
  return uVar2;
}

/* Recognize the Discharge mode index for each chemistry family. */
undefined4 is_battery_discharge_task_selected(void)

{
  byte bVar1;
  char cVar2;
  undefined4 uVar3;

  bVar1 = *(byte *)(DAT_0802c2ec + 2);
  cVar2 = *(char *)(DAT_0802c2ec + 0xb);
  if ((((bVar1 < 4) && (cVar2 == '\x03')) || ((3 < bVar1 && ((bVar1 < 6 && (cVar2 == '\x04')))))) ||
     ((bVar1 == 6 && (cVar2 == '\x03')))) {
    uVar3 = 1;
  }
  else {
    uVar3 = 0;
  }
  return uVar3;
}

/* The stock Battery Type indices 4 and 5 are NiMH and NiCd. */
undefined4 is_nickel_chemistry_selected(void)

{
  undefined4 uVar1;

  if ((*(byte *)(DAT_0802c304 + 2) < 4) || (5 < *(byte *)(DAT_0802c304 + 2))) {
    uVar1 = 0;
  }
  else {
    uVar1 = 1;
  }
  return uVar1;
}

#endif
