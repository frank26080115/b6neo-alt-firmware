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
  FUN_0800dedc(DAT_0802648c,DAT_08026488,DAT_08026484);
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
  iVar2 = FUN_0802c2f0();
  if (iVar2 != 0) {
    *(undefined1 *)(DAT_08025690 + 0x8c) = *(undefined1 *)(DAT_0802568c + 3);
  }
  check_reversed_output_polarity_before_start();
  if (*param_1 == '\0') {
    FUN_080105dc();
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
  
  iVar5 = FUN_0800cd20(DAT_080214e0,0x20,param_3,param_4,param_2);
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
    FUN_08013f90();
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
  FUN_080256a4(DAT_080215c8,DAT_080215c4,6);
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
    if (((iVar6 == 0) && (iVar6 = FUN_0802c2c0(), iVar6 != 0)) ||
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
      iVar1 = FUN_0802c2c0();
      if ((iVar1 == 0) &&
         ((*DAT_0801e62c == '\x01' ||
          ((((*DAT_0801e62c == -0x56 && (*DAT_0801e630 == '\0')) && ((byte)DAT_0801e628[2] < 4)) ||
           ((*DAT_0801e62c == -0x56 && (3 < (byte)DAT_0801e628[2])))))))) {
        if (((*DAT_0801e634 == '\0') || (*DAT_0801e634 == '\x01')) ||
           ((*DAT_0801e634 == '\x02' || (iVar1 = FUN_0802c2f0(), iVar1 != 0)))) {
          update_charge_current_pwm(DAT_0801e62c,DAT_0801e63c,*charge_current_request_ma_ptr_0801e638,*(undefined2 *)(DAT_0801e62c + 0x34))
          ;
        }
      }
      else if ((*DAT_0801e62c == '\x05') && (*DAT_0801e640 == '\x02')) {
        FUN_0800e1b4(DAT_0801e62c,*charge_current_request_ma_ptr_0801e638,*(undefined2 *)(DAT_0801e62c + 0x36));
      }
      else if (*DAT_0801e62c == '\x03') {
        FUN_0800e1b4(DAT_0801e62c,*charge_current_request_ma_ptr_0801e638,*(undefined2 *)(DAT_0801e62c + 0x36));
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

#endif
