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

#include <stddef.h>

#include "b6neo_common.h"
#include "b6neo_hardware.h"
#include "calibration.h"
#include "init.h"
#include "main.h"
#include "middle/adc.h"
#include "middle/pwm.h"
#include "misc_io.h"
#include "misc_utils.h"
#include "nvm_config.h"
#include "screens.h"
#include "usb_pd.h"

enum
{
  INPUT_POWER_RESERVE_MW = 2000,
  DC_INPUT_CURRENT_LIMIT_MA = 12000,
  DC_POWER_BUDGET_CEILING_MW = 200000,
  USB_PD_POWER_BUDGET_CEILING_MW = 100000,
  INPUT_PROTECTION_MAX_MV = 30000,
  INPUT_PROTECTION_STEP_MV = 4000,
  DC_INPUT_OVERVOLTAGE_SCANS = 20,
  OUTPUT_PROTECTION_MAX_MV = 28500,
  DC_OUTPUT_PROTECTION_MAX_MV = 34000,
  DC_OUTPUT_OVERVOLTAGE_SCANS = 10,
  NICKEL_VOLTAGE_COLLAPSE_SCANS = 10,
  NICKEL_CYCLE_STATE_02 = 2,
  NICKEL_CYCLE_STATE_04 = 4,
  INTERNAL_OVERTEMPERATURE_TENTHS = 901,
  INTERNAL_OVERTEMPERATURE_SAMPLE_LIMIT = 40,
  BALANCE_DISCHARGE_ADJUSTMENT_LIMIT = 40,
  BALANCE_DISCHARGE_BOOST_LIMIT = 56,
  BALANCE_CHARGE_UTILIZATION_LIMIT = 44,
  BALANCE_THERMAL_PENALTY_LIMIT = 44,
  BALANCE_THERMAL_START_TENTHS = 600,
  BALANCE_MIN_PWM_THRESHOLD = 10,
  BALANCE_MAX_PWM_THRESHOLD = 90,
  BALANCE_MODE_OFF = 0,
  BALANCE_MODE_EQUALIZE = 1,
  BALANCE_MODE_ABOVE_TARGET = 2,
  BALANCE_MODE_SCAN_CELL = 5,
};

/* Stock fault snapshots group a type tag with the reading and limit. */
typedef struct
{
  uint16_t kind;
  uint16_t reading;
  uint16_t limit;
} charger_fault_snapshot_t;

enum
{
  FAULT_SNAPSHOT_NONE = 0,
  FAULT_SNAPSHOT_FAST_OUTPUT_OVERVOLTAGE = 2,
  FAULT_SNAPSHOT_OUTPUT_CURRENT_03 = 3,
  FAULT_SNAPSHOT_OUTPUT_CURRENT_04 = 4,
  FAULT_SNAPSHOT_SCAN_OUTPUT_OVERVOLTAGE = 5,
};

/* The controller carries its current error and the two preceding samples. */
static incremental_pid_state_t dc_power_pid = {
  .increment_limit = 5,
  .proportional_gain = 30,
  .integral_gain = 15,
  .derivative_gain = 10,
}; /* Stock 0x20000130. */

/* Minimum cell voltage for normal equalization, indexed by chemistry. */
static const uint16_t balance_minimum_cell_mv[] = {
  4000, 4000, 3500, 4000, 4000, 4000, 4000,
}; /* Stock ROM 0x080406FC. */
static uint8_t balance_pwm_phase;             /* Stock 0x200000D4. */
static uint8_t balance_scan_step;             /* Stock 0x200000D5. */
static uint8_t balance_requested_cell_mask;   /* Stock 0x200000D0. */
static uint8_t balance_output_cell_mask;      /* Stock 0x200000A4. */

static uint8_t balance_timer_tick_count;           /* Stock 0x200000A1. */
static uint8_t skip_balance_cell_scan;             /* Stock 0x20000014. */
static uint8_t input_overvoltage_scan_count;       /* Stock 0x20000081. */
static uint8_t output_overvoltage_scan_count;      /* Stock 0x20000082. */
static uint8_t nickel_voltage_collapse_scan_count; /* Stock 0x20000083. */
static uint16_t nickel_pre_cycle_output_voltage_mv; /* Stock 0x20000084. */
static charger_fault_snapshot_t fault_snapshot;     /* Stock 0x20000068/6A/6C. */
static uint8_t overtemperature_sample_count;        /* Stock 0x20000182. */
static uint8_t charge_feedback_phase;             /* Stock 0x20000021. */
static uint32_t charger_power_budget_mw = USB_PD_POWER_BUDGET_CEILING_MW; /* 0x20000028. */
static uint32_t cached_usb_pd_power_budget_mw;    /* Stock 0x20000184. */
static bool usb_pd_power_budget_cached;           /* Stock 0x20000178. */
static uint32_t power_limited_discharge_current_ma; /* Stock 0x200000BC. */
static uint32_t balance_discharge_duty_boost;       /* Stock 0x200000C4. */
static int32_t balance_discharge_threshold_trim;   /* Stock 0x200000B8. */
static uint16_t balance_discharge_current_offset_ma; /* Stock 0x200000CA, wraps as a halfword. */
static uint16_t balance_compensated_current_ma;      /* Stock 0x200000C8. */
static uint16_t balance_charge_current_utilization; /* Stock 0x200000D2. */

int32_t usb_pd_contract_power_mw;                   /* Stock 0x2000017C. */
volatile uint8_t input_transition_state;            /* Stock 0x20002B45. */

_Static_assert(offsetof(charger_runtime_measurements_t, cells) == 0x08, "stock cell readings offset");
_Static_assert(offsetof(charger_runtime_measurements_t, voltage_calibration_mode) == 0xA7, "stock voltage calibration mode offset");
_Static_assert(offsetof(charger_runtime_measurements_t, output_voltage_mv) == 0x30, "stock output voltage offset");
_Static_assert(offsetof(charger_runtime_measurements_t, displayed_output_current_ma) == 0x3A, "stock current readout offset");
_Static_assert(offsetof(charger_runtime_measurements_t, elapsed_seconds) == 0x40, "stock elapsed time offset");
_Static_assert(offsetof(charger_runtime_measurements_t, balance_connected) == 0x4A, "stock balance status offset");
_Static_assert(offsetof(charger_runtime_measurements_t, displayed_pack_voltage_mv) == 0x4E, "stock pack estimate offset");

/* Keep partial ports and remaining address-based users on the same stock RAM. */
charger_runtime_measurements_t *const stock_charger_runtime =
    (charger_runtime_measurements_t *)(uintptr_t)0x200033E4;
volatile charger_input_status_t *const stock_charger_input_status =
    (volatile charger_input_status_t *)(uintptr_t)0x200035C8;
volatile charger_control_status_t *const stock_charger_control =
    (volatile charger_control_status_t *)(uintptr_t)0x2000348C;
_Static_assert(offsetof(charger_input_status_t, control_field_04) == 0x04, "stock control link offset");
_Static_assert(offsetof(charger_input_status_t, control_field_0e) == 0x14, "stock second control link offset");
_Static_assert(offsetof(charger_control_status_t, input_voltage_mv) == 0x08, "stock voltage link offset");
_Static_assert(offsetof(charger_control_status_t, temperature_tenths) == 0x0C, "stock temperature offset");
_Static_assert(offsetof(charger_control_status_t, unknown_0e) == 0x0E, "stock control halfword offset");
_Static_assert(offsetof(charger_control_status_t, input_power_limit_w) == 0x14, "stock power limit link offset");
_Static_assert(offsetof(charger_runtime_measurements_t, temperature_power_derating_mw) == 0x58, "stock derating offset");
_Static_assert(offsetof(charger_runtime_measurements_t, nickel_cell_count_estimate) == 0x8C, "stock nickel estimate offset");
_Static_assert(offsetof(charger_runtime_measurements_t, pack_resistance_mohm) == 0x96, "stock pack resistance offset");
_Static_assert(offsetof(charger_runtime_measurements_t, cell_resistance_mohm) == 0x98, "stock cell resistance offset");
_Static_assert(offsetof(charger_runtime_measurements_t, balance_pwm_threshold_percent) == 0xA4, "stock balance PWM offset");
_Static_assert(offsetof(charger_input_status_t, input_voltage_mv) == 0x08, "stock input voltage offset");
_Static_assert(offsetof(charger_input_status_t, temperature_tenths) == 0x10, "stock temperature link offset");
_Static_assert(offsetof(charger_runtime_measurements_t, housekeeping_seconds) == 0x3C, "stock housekeeping offset");
_Static_assert(offsetof(charger_runtime_measurements_t, terminal_pack_voltage_mv) == 0x50, "stock terminal snapshot offset");
_Static_assert(offsetof(nickel_cycle_history_t, discharge_capacity_mah) == 0x0A, "Stock cycle discharge capacity offset");
_Static_assert(offsetof(nickel_cycle_history_t, charge_seconds) == 0x14, "Stock cycle charge time offset");
_Static_assert(offsetof(nickel_cycle_history_t, discharge_seconds) == 0x28, "Stock cycle discharge time offset");

nickel_cycle_history_t *const stock_nickel_cycle_history = (nickel_cycle_history_t *)(uintptr_t)0x2000358Cu;
static uint8_t *const holding_output_pwm_seeded = (uint8_t *)(uintptr_t)0x200000B6u;
static uint8_t *const nickel_cycle_recording_phase = (uint8_t *)(uintptr_t)0x20000100u;
static uint8_t *const nickel_charge_cycle_number = (uint8_t *)(uintptr_t)0x20000101u;
static uint8_t *const nickel_discharge_cycle_number = (uint8_t *)(uintptr_t)0x20000102u;

static uint16_t *const stock_display_cell_mv = (uint16_t *)(uintptr_t)0x200034AC;

/* Millisecond timestamps and counters begin at zero in stock RAM. */
static uint32_t resistance_test_phase_started_ms; /* Stock 0x20000210. */
static uint32_t discharge_relay_enabled_ms; /* Stock 0x200000F4. */
static uint32_t low_current_started_ms; /* Stock 0x20000108. */
static uint32_t dc_output_relay_enabled_ms; /* Stock 0x20000154. */
static uint32_t lithium_storage_started_ms; /* Stock 0x200000F8. */
static uint32_t lithium_mode_6_settling_started_ms; /* Stock 0x200000FC. */
static uint32_t nickel_repeak_relay_enabled_ms; /* Stock 0x20000110. */
static uint32_t nickel_cycle_relay_enabled_ms; /* Stock 0x20000114. */
static uint32_t lead_acid_relay_enabled_ms; /* Stock 0x20000128. */
static uint32_t last_battery_task_service_ms; /* Stock 0x20000060. */
static uint32_t last_dc_output_service_ms; /* Stock 0x20000160. */
static uint32_t last_pack_measurement_ms; /* Stock 0x20000054. */
static uint32_t lithium_charge_relay_enabled_ms; /* Stock 0x200000EC. */
static uint32_t last_power_service_ms; /* Stock 0x2000009C. */
static uint16_t balance_connection_mismatch_ticks = 0;

static void update_power_and_protection_state(void);
static void check_session_capacity_and_time_limits(volatile charger_input_status_t *input,
                                                   const secondary_settings_record_t *settings,
                                                   const charger_runtime_measurements_t *runtime);
static void check_internal_overtemperature(volatile charger_input_status_t *input);
static void update_balance_discharge_duty(const volatile charger_control_status_t *control,
                                           charger_runtime_measurements_t *runtime,
                                           const primary_settings_record_t *settings);
static void update_charger_power_budget(void);
static uint32_t check_battery_task_faults(uint8_t *charger_runtime, uintptr_t task_settings,
                                          int startup_check);
static uint8_t update_cell_voltage_extrema_and_sum(charger_runtime_measurements_t *runtime);
static uint32_t calibrated_adc_voltage_f32(unsigned result_slot, unsigned calibration_index);
void calibrate_output_current_and_dispatch_feedback(void);

/* 0x080402DC - Run the input, protection and power-budget service every 100 HAL ticks. */
void service_power_and_protection_100ms(void)

{
  const int32_t elapsed_ms = elapsed_hal_ticks(last_power_service_ms);
  if (elapsed_ms >= 100) {
    update_power_and_protection_state();
    last_power_service_ms = HAL_GetTick();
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
    if (bVar1 >= 200) {
      *pbVar4 = 0;
      disable_pb5_and_clear_output_pwm();
      *puVar3 = 0xfe;
      stock_charger_control->fault_code = 0x10;
    }
  }
  if (*holding_substate == '\0') {
    if (((puVar3[0x4a] == '\0') &&
        ((int)(uint)*(ushort *)(puVar3 + 0x4e) <
         (int)((uint)*(byte *)(iVar6 + 1) * (*(ushort *)(iVar6 + 0x3e) - 20)))) ||
       ((puVar3[0x4a] == '\x01' &&
        ((int)(((uint)*(ushort *)(puVar3 + 0x2c) + (uint)*(ushort *)(puVar3 + 0x2e)) / 2) <
         (int)(*(ushort *)(iVar6 + 0x3e) - 20))))) {
      bVar1 = *DAT_0802ca40;
      *DAT_0802ca40 = *DAT_0802ca40 + 1;
      if (10 < bVar1) {
        if (DAT_0802ca30[0x4a] == '\x01') {
          sVar2 = *(short *)(puVar3 + 0x4e);
        }
        else {
          sVar2 = *(short *)(puVar3 + 0x30);
        }
        if (*holding_output_pwm_seeded == '\0') {
          cVar5 = seed_output_pwm_from_voltage_ratio(sVar2 + 200,puVar3 + 0x54,0);
          *DAT_0802ca48 = cVar5;
        }
        else {
          write_output_pwm_compares(*DAT_0802ca48,*DAT_0802ca50,*DAT_0802ca4c);
        }
        *holding_substate = '\x01';
        charge_feedback_phase = '\x01';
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
          (update_lithium_charge_current_request(DAT_0802ca30,DAT_0802ca34), charge_feedback_phase == '\x01')) {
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
          *DAT_0802ca4c = *stock_output_pwm_compare_limit;
        }
        else {
          *DAT_0802ca50 = *stock_output_pwm_compare_limit;
          *DAT_0802ca4c = *(undefined2 *)(DAT_0802ca30 + 0x54);
        }
        *holding_output_pwm_seeded = '\x01';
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
  return stock_charger_runtime->output_mode == CHARGER_OUTPUT_DC_POWER;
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
    stock_charger_control->fault_code = (uint8_t)balance_fault_code;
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
  int32_t phase_elapsed_ms;
  uint8_t cell_index;
  
  switch(*DAT_080274ec) {
  case '\0':
    for (cell_index = 0; cell_index < 6; cell_index = cell_index + 1 & 0xff) {
      *(undefined2 *)(DAT_080274f0 + cell_index * 2) = 0;
      *(undefined2 *)(DAT_080274f4 + cell_index * 2) = 0;
      *(undefined2 *)(charger_runtime + 0x98 + cell_index * 2) = 0;
      *(undefined4 *)(DAT_080274f8 + cell_index * 4) = 0;
    }
    *(undefined2 *)(charger_runtime + 0x96) = 0;
    *DAT_080274fc = 0;
    *DAT_08027500 = 0;
    *DAT_08027504 = 0;
    HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
    *DAT_080274ec = *DAT_080274ec + '\x01';
    resistance_test_phase_started_ms = HAL_GetTick();
    *DAT_08027510 = *(ushort *)(charger_runtime + 0x30);
    break;
  case '\x01':
    phase_elapsed_ms = elapsed_hal_ticks(resistance_test_phase_started_ms);
    if (phase_elapsed_ms >= 200) {
      phase_elapsed_ms = elapsed_hal_ticks(resistance_test_phase_started_ms);
      puVar1 = DAT_08027514;
      if (phase_elapsed_ms < 1000) {
        if (*DAT_08027504 != UINT8_MAX) {
          *DAT_08027504 = *DAT_08027504 + 1;
          if (*(char *)(charger_runtime + 0x4a) == '\x01') {
            for (cell_index = 0; cell_index < 6; cell_index = cell_index + 1 & 0xff) {
              *(uint *)(DAT_080274f8 + cell_index * 4) =
                   (uint)*(ushort *)(charger_runtime + 8 + cell_index * 2) + *(int *)(DAT_080274f8 + cell_index * 4);
            }
          }
          else {
            *DAT_080274fc = (uint)*(ushort *)(charger_runtime + 0x30) + *DAT_080274fc;
          }
        }
      }
      else {
        if (*(char *)(charger_runtime + 0x4a) == '\x01') {
          for (cell_index = 0; cell_index < *(byte *)(charger_runtime + 2);
              cell_index = cell_index + 1 & 0xff) {
            *(short *)(DAT_080274f0 + cell_index * 2) =
                 (short)(*(uint *)(DAT_080274f8 + cell_index * 4) / (uint)*DAT_08027504);
            if ((*(ushort *)(charger_runtime + 8 + cell_index * 2) + 200 < (uint)*(ushort *)(DAT_080274f0 + cell_index * 2))
               || ((int)(uint)*(ushort *)(DAT_080274f0 + cell_index * 2) <
                   (int)(*(ushort *)(charger_runtime + 8 + cell_index * 2) - 200))) {
              *(undefined2 *)(DAT_080274f0 + cell_index * 2) = *(undefined2 *)(charger_runtime + 8 + cell_index * 2);
            }
            *DAT_08027514 = *(short *)(DAT_080274f0 + cell_index * 2) + *DAT_08027514;
          }
        }
        else {
          *DAT_08027514 = (ushort)(*DAT_080274fc / (uint)*DAT_08027504);
          if ((*(ushort *)(charger_runtime + 0x30) + 200 < (uint)*puVar1) ||
             ((int)(uint)*DAT_08027514 < (int)(*(ushort *)(charger_runtime + 0x30) - 200))) {
            *DAT_08027514 = *(ushort *)(charger_runtime + 0x30);
          }
        }
        for (cell_index = 0; cell_index < 6; cell_index = cell_index + 1 & 0xff) {
          *(undefined4 *)(DAT_080274f8 + cell_index * 4) = 0;
        }
        *DAT_080274fc = 0;
        *DAT_08027504 = 0;
        *DAT_080274ec = *DAT_080274ec + '\x01';
        resistance_test_phase_started_ms = HAL_GetTick();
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
    phase_elapsed_ms = elapsed_hal_ticks(resistance_test_phase_started_ms);
    if ((phase_elapsed_ms > 1500) || (*(ushort *)(charger_runtime + 0x36) >= 2000)) {
      *DAT_080274ec = *DAT_080274ec + '\x01';
      *DAT_0802751c = 1;
    }
    if ((*(ushort *)(charger_runtime + 0x30) / 3) * 4 < (uint)*DAT_08027510) {
      disable_pb5_and_clear_output_pwm();
      *DAT_080274ec = '\0';
      *(undefined2 *)(charger_runtime + 0x96) = 0;
      if (*(char *)(charger_runtime + 0x4a) == '\x01') {
        for (cell_index = 0; cell_index < *(byte *)(charger_runtime + 2); cell_index = cell_index + 1 & 0xff) {
          *(undefined2 *)(charger_runtime + 0x98 + cell_index * 2) = 0;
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
        for (cell_index = 0; cell_index < *(byte *)(charger_runtime + 2); cell_index = cell_index + 1 & 0xff) {
          *(undefined2 *)(charger_runtime + 0x98 + cell_index * 2) = 0;
        }
      }
      *DAT_08027520 = 0;
      return 1;
    }
    *DAT_08027504 = *DAT_08027504 + 1;
    *DAT_08027500 = (uint)*(ushort *)(charger_runtime + 0x36) + *DAT_08027500;
    if (*(char *)(charger_runtime + 0x4a) == '\x01') {
      for (cell_index = 0; cell_index < *(byte *)(charger_runtime + 2); cell_index = cell_index + 1 & 0xff) {
        *(uint *)(DAT_080274f8 + cell_index * 4) =
             (uint)*(ushort *)(charger_runtime + 8 + cell_index * 2) + *(int *)(DAT_080274f8 + cell_index * 4);
        *DAT_080274fc = (uint)*(ushort *)(charger_runtime + 8 + cell_index * 2) + *DAT_080274fc;
      }
    }
    else {
      *DAT_080274fc = (uint)*(ushort *)(charger_runtime + 0x30) + *DAT_080274fc;
    }
    if (*DAT_08027504 >= 25) {
      *DAT_08027524 = (ushort)(*DAT_08027500 / (uint)*DAT_08027504);
      if (*(char *)(charger_runtime + 0x4a) == '\x01') {
        for (cell_index = 0; cell_index < *(byte *)(charger_runtime + 2);
            cell_index = cell_index + 1 & 0xff) {
          *(short *)(DAT_080274f4 + cell_index * 2) =
               (short)(*(uint *)(DAT_080274f8 + cell_index * 4) / (uint)*DAT_08027504);
          if ((*(ushort *)(charger_runtime + 8 + cell_index * 2) + 200 < (uint)*(ushort *)(DAT_080274f4 + cell_index * 2)) ||
             ((int)(uint)*(ushort *)(DAT_080274f4 + cell_index * 2) <
              (int)(*(ushort *)(charger_runtime + 8 + cell_index * 2) - 200))) {
            *(undefined2 *)(DAT_080274f4 + cell_index * 2) = *(undefined2 *)(charger_runtime + 8 + cell_index * 2);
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
    if (*DAT_08027524 > 666) {
      if (*(char *)(charger_runtime + 0x4a) == '\x01') {
        for (cell_index = 0; cell_index < *(byte *)(charger_runtime + 2); cell_index = cell_index + 1 & 0xff) {
          if (*(ushort *)(DAT_080274f0 + cell_index * 2) < *(ushort *)(DAT_080274f4 + cell_index * 2)) {
            *(undefined2 *)(charger_runtime + 0x98 + cell_index * 2) = 1;
          }
          else {
            *(short *)(charger_runtime + 0x98 + cell_index * 2) =
                 (short)((((uint)*(ushort *)(DAT_080274f0 + cell_index * 2) -
                           (uint)*(ushort *)(DAT_080274f4 + cell_index * 2) & 0xffff) * 1000) /
                        (uint)*DAT_08027524);
          }
          if (*(ushort *)(charger_runtime + 0x98 + cell_index * 2) < 2) {
            *(undefined2 *)(charger_runtime + 0x98 + cell_index * 2) = 1;
          }
          *(short *)(charger_runtime + 0x96) =
               *(short *)(charger_runtime + 0x98 + cell_index * 2) + *(short *)(charger_runtime + 0x96);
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
        for (cell_index = 0; cell_index < *(byte *)(charger_runtime + 2); cell_index = cell_index + 1 & 0xff) {
          *(undefined2 *)(charger_runtime + 0x98 + cell_index * 2) = 0;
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
        battery_meter_test_status = BATTERY_METER_TEST_ENDED;
        *battery_task_run_flag_ptr_080270e8 = 0;
        charger_runtime = charger_runtime_ptr_080270e0;
        *charger_runtime_ptr_080270e0 = 0;
        charger_runtime[4] = 0;
      }
    }
    else if ((task_state != 0xaa) && (task_state == 0xfe)) {
      battery_meter_test_status = BATTERY_METER_TEST_ENDED;
      *battery_task_run_flag_ptr_080270e8 = 0;
      charger_runtime = charger_runtime_ptr_080270e0;
      *charger_runtime_ptr_080270e0 = 0;
      charger_runtime[4] = 0;
    }
  }
  return;
}

/* 0x08026418 - Update input-source status, charge limits, overtemperature, derating and the power budget. */
static void update_power_and_protection_state(void)
{
  volatile charger_input_status_t *input = stock_charger_input_status;
  secondary_settings_record_t *settings = &STOCK_SECONDARY_SETTINGS;
  charger_runtime_measurements_t *runtime = stock_charger_runtime;

  refresh_input_source_and_voltage_status(input, settings);
  check_session_capacity_and_time_limits(input, settings, runtime);
  check_internal_overtemperature(input);
  update_balance_discharge_duty(stock_charger_control, runtime, &STOCK_PRIMARY_SETTINGS);
  update_charger_power_budget();

  /* A balance-connected pack can boot into the monitor without the main supply. */
  if (input->input_voltage_mv < B6NEO_INPUT_ABSENT_THRESHOLD_MV &&
      runtime->balance_connected != 0 && runtime->detected_series_cells > 1 &&
      input_transition_state == INPUT_TRANSITION_UNOBSERVED) {
    input_transition_state = INPUT_TRANSITION_REQUEST_BALANCE_MONITOR;
  }
  else if (input->input_voltage_mv > B6NEO_INPUT_PRESENT_THRESHOLD_MV) {
    input_transition_state = INPUT_TRANSITION_MAIN_SUPPLY_PRESENT;
  }
}

/* 0x080259D8 - Stop power-stage PWM, clear PB5 and reset charger operation state. */
uint8_t stop_charger_output_and_clear_mode(void)
{
  uint8_t previous_output_mode = stock_charger_runtime->output_mode;

  clear_output_pwm_compares();
  HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_DISABLE_STATE);
  stock_charger_runtime->balance_mode = BALANCE_MODE_OFF;
  STOCK_PRIMARY_SETTINGS.fields.task.active_mode = 0;
  stock_charger_runtime->task_state = 0;
  stock_charger_runtime->output_mode = CHARGER_OUTPUT_IDLE;
  return previous_output_mode;
}

/* 0x080255C0 - Prepare the task and run startup checks before enabling the charge/discharge state machine. */
bool try_start_battery_task(volatile uint8_t *fault_code, charger_runtime_measurements_t *runtime,
                            primary_settings_record_t *settings)
{
  battery_task_settings_prefix_t *task = &settings->fields.task;

  if (is_nickel_chemistry_selected() != 0) {
    stock_charger_runtime->nickel_cell_count_estimate = STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells;
  }
  check_reversed_output_polarity_before_start();
  if (*fault_code != CHARGER_FAULT_NONE) {
    request_repeating_buzzer_alert();
    return false;
  }

  reset_session_elapsed_counters();
  runtime->charge_capacity_mah = 0;
  runtime->discharge_capacity_mah = 0;
  runtime->displayed_capacity_mah = 0;
  *fault_code = CHARGER_FAULT_NONE;
  task->configured_series_cells = task->working_series_cells;
  runtime->task_status = 0;
  runtime->temperature_power_derating_mw = 0;
  for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell) {
    runtime->cell_resistance_mohm[cell] = 0;
  }
  runtime->pack_resistance_mohm = 0;
  input_supply_baseline_mv = stock_charger_input_status->input_voltage_mv;
  settings->fields.task_discharge_current_ma = settings->fields.discharge_current_by_chemistry_ma[task->chemistry];
  if (!is_dc_power_mode()) {
    settings->fields.task_charge_current_ma = settings->fields.charge_current_by_chemistry_ma[task->chemistry];
  }

  /* The stock start path caps repeated checks before it enables the task. */
  for (uint8_t checks_left = 101; *fault_code == CHARGER_FAULT_NONE && checks_left != 0; --checks_left) {
    *fault_code = (uint8_t)check_battery_task_faults((uint8_t *)runtime, (uintptr_t)settings, 1);
  }
  if (*fault_code != CHARGER_FAULT_NONE || stock_charger_input_status->fault_code != CHARGER_FAULT_NONE) {
    request_repeating_buzzer_alert();
    return false;
  }
  request_three_tone_sequence();
  task->active_mode = 1;
  return true;
}

/* 0x0802385C - Step the per-task power ceiling using the input-sense value at offset 0x0c and the global power budget. */
void adjust_task_power_limit(charger_runtime_measurements_t *runtime)
{
  uint32_t power_budget_mw = charger_power_budget_mw;
  uint32_t increase_headroom_mw = 5000;
  uint32_t derating_step_mw = 3000;
  if (runtime->output_mode == CHARGER_OUTPUT_DISCHARGE) {
    power_budget_mw = 10000;
    increase_headroom_mw = 3000;
    derating_step_mw = 1000;
  }

  /* Hysteresis keeps the temperature derating steady between 78.0 and 80.0 C. */
  if (stock_charger_control->temperature_tenths <= 800) {
    if (stock_charger_control->temperature_tenths < 780) {
      if (runtime->temperature_power_derating_mw > increase_headroom_mw - 2000u) {
        runtime->temperature_power_derating_mw -= derating_step_mw;
      }
      else {
        runtime->temperature_power_derating_mw = 0;
      }
    }
  }
  else if (runtime->temperature_power_derating_mw + increase_headroom_mw < power_budget_mw) {
    runtime->temperature_power_derating_mw += derating_step_mw;
  }
}

/* 0x080210D8 - Convert ADC1 samples. PA5 feeds input mV and PA7 feeds output mV. */
void process_adc1_scan_and_update_measurements(void)
{
  adc_scan_progress_t *scan = stock_adc1_scan_progress;
  charger_runtime_measurements_t *runtime = stock_charger_runtime;
  volatile charger_input_status_t *input = stock_charger_input_status;
  const battery_task_settings_prefix_t *task = &STOCK_PRIMARY_SETTINGS.fields.task;

  /* Skip four warm-up conversions and store the middle-half mean at 16x scale. */
  uint16_t adc_middle_half_mean = average_middle_half_adc_samples(
      &stock_adc1_dma_samples[ADC1_DMA_WARMUP_SAMPLES], ADC1_DMA_FILTER_SAMPLES);
  scan->scaled_result = (uint32_t)adc_middle_half_mean << 4;
  if (skip_balance_cell_scan != 1 || scan->entry_index >= ADC1_SCAN_FIRST_NON_CELL_ENTRY) {
    stock_adc1_scaled_results[scan->result_slot] = scan->scaled_result;
  }
  if (scan->result_slot == ADC1_RESULT_OUTPUT_CURRENT) {
    calibrate_output_current_and_dispatch_feedback();
  }

  ++scan->entry_index;
  if (scan->entry_index < ADC1_SCAN_FIRST_NON_CELL_ENTRY &&
      (skip_balance_cell_scan != 0 ||
       (task->active_mode == 1 && runtime->output_mode == CHARGER_OUTPUT_DC_POWER))) {
    scan->entry_index = ADC1_SCAN_FIRST_NON_CELL_ENTRY;
  }
  if (scan->entry_index >= ADC1_SCAN_ENTRY_COUNT) {
    scan->entry_index = 0;
    if (skip_balance_cell_scan != 0 ||
        (task->active_mode == 1 && runtime->output_mode == CHARGER_OUTPUT_DC_POWER)) {
      scan->entry_index = ADC1_SCAN_FIRST_NON_CELL_ENTRY;
    }

    /* Cell readings give the old and new samples equal weight. Each term is
     * rounded separately by the stock binary32 operations. */
    for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell) {
      uint32_t previous_half_f32 = soft_float32_multiply(
          uint32_to_float32(runtime->cells.measured_mv[cell]), 0x3F000000u);
      uint32_t new_half_f32 = soft_float32_multiply(
          calibrated_adc_voltage_f32(cell, ADC_CAL_CELL_VOLTAGE_GAIN_FIRST + cell), 0x3F000000u);
      runtime->cells.measured_mv[cell] = (uint16_t)float32_to_uint32(
          soft_float32_add(new_half_f32, previous_half_f32));
    }
    update_cell_voltage_extrema_and_sum(runtime);

    uint8_t input_overvoltage_limit = 0;
    if (task->active_mode == 1 && runtime->output_mode == CHARGER_OUTPUT_DC_POWER) {
      input_overvoltage_limit = DC_INPUT_OVERVOLTAGE_SCANS;
    }
    uint16_t input_voltage_mv = (uint16_t)float32_to_uint32(
        calibrated_adc_voltage_f32(ADC1_RESULT_INPUT_VOLTAGE, ADC_CAL_INPUT_VOLTAGE_GAIN));
    if (input_voltage_mv <= INPUT_PROTECTION_MAX_MV &&
        input_voltage_mv <= input->input_voltage_mv + INPUT_PROTECTION_STEP_MV) {
      if (input_overvoltage_scan_count != 0) {
        --input_overvoltage_scan_count;
      }
      if (STOCK_SECONDARY_SETTINGS.fields.input_source_status == INPUT_SOURCE_DC_OR_UNDETECTED) {
        HAL_GPIO_WritePin(B6NEO_INPUT_PATH_CONTROL_PORT, B6NEO_INPUT_PATH_CONTROL_PIN, GPIO_PIN_RESET);
      }
    }
    else {
      ++input_overvoltage_scan_count;
      if (input_overvoltage_scan_count >= input_overvoltage_limit) {
        if (STOCK_SECONDARY_SETTINGS.fields.input_source_status == INPUT_SOURCE_DC_OR_UNDETECTED) {
          HAL_GPIO_WritePin(B6NEO_INPUT_PATH_CONTROL_PORT, B6NEO_INPUT_PATH_CONTROL_PIN, GPIO_PIN_SET);
        }
        if (board_application_ready != 0 && task->active_mode != 0) {
          input->fault_code = CHARGER_FAULT_DC_INPUT_TOO_HIGH;
        }
        stop_charger_output_and_clear_mode();
      }
    }
    input->input_voltage_mv = input_voltage_mv;
    if (task->active_mode == 1 &&
        (int32_t)input->input_voltage_mv < (int32_t)input_supply_baseline_mv - INPUT_PROTECTION_STEP_MV) {
      stock_charger_control->fault_code = CHARGER_FAULT_DC_INPUT_TOO_LOW;
      stop_charger_output_and_clear_mode();
    }

    uint32_t previous_output_f32 = soft_float32_multiply(
        uint32_to_float32(runtime->output_voltage_mv), 0x3F4CCCCDu); /* 0.8f */
    uint32_t new_output_f32 = soft_float32_multiply(
        calibrated_adc_voltage_f32(ADC1_RESULT_OUTPUT_VOLTAGE, ADC_CAL_OUTPUT_VOLTAGE_GAIN),
        0x3E4CCCCDu); /* 0.2f */
    runtime->output_voltage_mv = (uint16_t)float32_to_uint32(
        soft_float32_add(new_output_f32, previous_output_f32));

    uint16_t output_voltage_limit_mv = OUTPUT_PROTECTION_MAX_MV;
    uint8_t output_overvoltage_limit = 0;
    if (task->active_mode == 1 && runtime->output_mode == CHARGER_OUTPUT_DC_POWER) {
      output_voltage_limit_mv = DC_OUTPUT_PROTECTION_MAX_MV;
      output_overvoltage_limit = DC_OUTPUT_OVERVOLTAGE_SCANS;
    }

    /* Protection uses the unfiltered sample. The stock flag helper orders
     * nonnegative binary32 bit patterns by magnitude against a positive limit. */
    uint32_t measured_output_f32 = calibrated_adc_voltage_f32(
        ADC1_RESULT_OUTPUT_VOLTAGE, ADC_CAL_OUTPUT_VOLTAGE_GAIN);
    uint32_t output_limit_f32 = uint32_to_float32(output_voltage_limit_mv);
    if ((measured_output_f32 & 0x80000000u) == 0 && measured_output_f32 > output_limit_f32) {
      ++output_overvoltage_scan_count;
      if (output_overvoltage_scan_count >= output_overvoltage_limit) {
        stop_charger_output_and_clear_mode();
        stock_charger_control->fault_code = CHARGER_FAULT_OUTPUT_OVERLOAD;
        if (fault_snapshot.kind == FAULT_SNAPSHOT_NONE) {
          fault_snapshot.kind = FAULT_SNAPSHOT_SCAN_OUTPUT_OVERVOLTAGE;
          fault_snapshot.reading = (uint16_t)float32_to_uint32(
              calibrated_adc_voltage_f32(ADC1_RESULT_OUTPUT_VOLTAGE, ADC_CAL_OUTPUT_VOLTAGE_GAIN));
          fault_snapshot.limit = output_voltage_limit_mv;
        }
      }
    }
    else if (output_overvoltage_scan_count != 0) {
      --output_overvoltage_scan_count;
    }

    /* Nickel repeak and cycle states watch for loss of the pack under load. */
    if ((task->chemistry == BATTERY_CHEMISTRY_NIMH || task->chemistry == BATTERY_CHEMISTRY_NICD) &&
        (task->task_mode == NICKEL_TASK_REPEAK ||
         task->task_mode == NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE ||
         task->task_mode == NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE) &&
        task->active_mode == 1 && runtime->output_mode != CHARGER_OUTPUT_DC_POWER) {
      if (runtime->task_state == NICKEL_CYCLE_STATE_02 || runtime->task_state == NICKEL_CYCLE_STATE_04) {
        if (runtime->output_voltage_mv < nickel_pre_cycle_output_voltage_mv / 2) {
          ++nickel_voltage_collapse_scan_count;
          if (nickel_voltage_collapse_scan_count >= NICKEL_VOLTAGE_COLLAPSE_SCANS) {
            input->fault_code = CHARGER_FAULT_CONNECTION_BREAK;
            stop_charger_output_and_clear_mode();
          }
        }
        else if (nickel_voltage_collapse_scan_count != 0) {
          --nickel_voltage_collapse_scan_count;
        }
      }
      else {
        nickel_voltage_collapse_scan_count = 0;
        nickel_pre_cycle_output_voltage_mv = runtime->output_voltage_mv;
      }
    }
  }
  configure_and_start_next_adc_sample(stock_adc1_handle, scan, ADC_SAMPLETIME_71CYCLES_5);
}

static uint32_t calibrated_adc_voltage_f32(unsigned result_slot, unsigned calibration_index)
{
  return soft_float32_multiply(uint32_to_float32(stock_adc1_scaled_results[result_slot]),
                               adc_calibration_table.coefficient_bits[calibration_index]);
}

/* 0x08020D94 - Convert PA4 current sense to charge and discharge magnitudes, then prepare the Co readout. */
void calibrate_output_current_and_dispatch_feedback(void)

{
  uint *puVar1;
  ushort *puVar2;
  byte *output_overcurrent_count;
  ushort calibrated_current_ma;
  undefined4 uVar5;
  int iVar6;
  undefined4 uVar7;
  char cVar8;
  undefined8 uVar9;
  
  uVar7 = 0x3f800000;
  if (stock_charger_runtime->output_voltage_mv <= 9000) {
    cVar8 = stock_charger_runtime->output_voltage_mv >= 4200;
    if (stock_charger_runtime->output_voltage_mv > 4200) {
      cVar8 = stock_charger_runtime->output_voltage_mv >= 4200;
      uVar7 = int32_to_float32(stock_charger_runtime->output_voltage_mv - 4200);
      soft_float32_divide(uVar7,DAT_08021078);
      uVar9 = float32_to_float64();
      uVar9 = soft_float64_multiply((int)uVar9,(int)((ulonglong)uVar9 >> 0x20),DAT_08021088,DAT_0802108c,
                           uVar7);
      soft_float64_reverse_subtract((int)uVar9,(int)((ulonglong)uVar9 >> 0x20),0,DAT_08021084);
      uVar7 = float64_to_float32();
    }
  }
  else {
    cVar8 = stock_charger_runtime->output_voltage_mv >= 4200;
    uVar7 = int32_to_float32(stock_charger_runtime->output_voltage_mv - 4200);
    soft_float32_divide(uVar7,DAT_08021078);
    uVar9 = float32_to_float64();
    uVar9 = soft_float64_multiply((int)uVar9,(int)((ulonglong)uVar9 >> 0x20),DAT_0802107c,DAT_08021080,uVar7)
    ;
    soft_float64_reverse_subtract((int)uVar9,(int)((ulonglong)uVar9 >> 0x20),0,DAT_08021084);
    uVar7 = float64_to_float32();
  }
  uVar5 = uint32_to_float32(stock_adc1_scaled_results[ADC1_RESULT_OUTPUT_CURRENT]);
  compare_float32_flags(uVar5,adc_calibration_table.coefficient_bits[ADC_CAL_OUTPUT_CURRENT_ZERO]);
  if (cVar8 == '\0') {
    uVar7 = uint32_to_float32(stock_adc1_scaled_results[ADC1_RESULT_OUTPUT_CURRENT]);
    uVar7 = soft_float32_subtract(uVar7,adc_calibration_table.coefficient_bits[ADC_CAL_OUTPUT_CURRENT_ZERO]);
    soft_float32_multiply(uVar7,adc_calibration_table.coefficient_bits[ADC_CAL_OUTPUT_CURRENT_GAIN]);
    calibrated_current_ma = float32_to_uint32();
    *DAT_08021098 = calibrated_current_ma;
    *DAT_0802109c = 0;
  }
  else {
    *DAT_08021098 = 0;
    uVar5 = uint32_to_float32(stock_adc1_scaled_results[ADC1_RESULT_OUTPUT_CURRENT]);
    uVar5 = soft_float32_reverse_subtract(uVar5,adc_calibration_table.coefficient_bits[ADC_CAL_OUTPUT_CURRENT_ZERO]);
    uVar5 = soft_float32_multiply(uVar5,adc_calibration_table.coefficient_bits[ADC_CAL_OUTPUT_CURRENT_GAIN]);
    soft_float32_multiply(uVar5,uVar7);
    calibrated_current_ma = float32_to_uint32();
    *DAT_0802109c = calibrated_current_ma;
  }
  iVar6 = is_dc_power_mode();
  if (iVar6 == 0) {
    if ((((stock_charger_runtime->elapsed_seconds < 6) || (*(ushort *)(DAT_080210a0 + 0x3a) >= 400)) ||
        (*DAT_080210a0 != '\x01')) || (stock_charger_runtime->output_mode != CHARGER_OUTPUT_CHARGE)) {
      *DAT_080210a8 = 0;
      *DAT_080210a4 = 0;
      stock_charger_runtime->charge_current_ma =
           (short)(((uint)*DAT_08021098 * 5 + (uint)stock_charger_runtime->charge_current_ma * 5) / 10);
    }
    else {
      *DAT_080210a4 = *DAT_080210a4 + (uint)*DAT_08021098;
      puVar2 = DAT_080210a8;
      *DAT_080210a8 = *DAT_080210a8 + 1;
      puVar1 = DAT_080210a4;
      if (*puVar2 > 16) {
        *DAT_080210a4 = *DAT_080210a4 >> 4;
        stock_charger_runtime->charge_current_ma =
             (short)((*puVar1 + (uint)stock_charger_runtime->charge_current_ma * 9) / 10);
        *DAT_080210a4 = 0;
        *DAT_080210a8 = 0;
      }
    }
  }
  else {
    stock_charger_runtime->charge_current_ma = *DAT_08021098;
  }
  stock_charger_runtime->discharge_current_ma =
       (short)(((uint)*DAT_0802109c * 5 + (uint)stock_charger_runtime->discharge_current_ma * 5) / 10);
  if (*DAT_080210a8 == 0) {
    dispatch_output_feedback();
  }
  if ((*DAT_080210a0 == '\x01') && (stock_charger_runtime->output_mode == CHARGER_OUTPUT_DC_POWER)) {
    /* Co display field at runtime +0x3A. This DC Power path
     * copies charge current directly. The other paths mix 20%
     * of the selected current magnitude with 80% of the old value. */
    stock_charger_runtime->displayed_output_current_ma = stock_charger_runtime->charge_current_ma;
  }
  else {
    iVar6 = is_dc_power_mode();
    if (((iVar6 == 0) && (iVar6 = is_battery_discharge_task_selected(), iVar6 != 0)) ||
       (stock_charger_runtime->output_mode == CHARGER_OUTPUT_DISCHARGE)) {
      stock_charger_runtime->displayed_output_current_ma =
           (short)(((uint)stock_charger_runtime->discharge_current_ma * 2 +
                   (uint)stock_charger_runtime->displayed_output_current_ma * 8) / 10);
    }
    else {
      stock_charger_runtime->displayed_output_current_ma =
           (short)(((uint)stock_charger_runtime->charge_current_ma * 2 +
                   (uint)stock_charger_runtime->displayed_output_current_ma * 8) / 10);
    }
  }
  output_overcurrent_count = DAT_080210ac;
  if ((*DAT_080210a0 == '\x01') && (stock_charger_runtime->output_mode == CHARGER_OUTPUT_DC_POWER)) {
    if (stock_charger_runtime->displayed_output_current_ma <= 13000) {
      if (*DAT_080210ac != 0) {
        *DAT_080210ac = *DAT_080210ac - 1;
      }
    }
    else {
      *DAT_080210ac = *DAT_080210ac + 1;
      if (*output_overcurrent_count >= 100) {
        stop_charger_output_and_clear_mode();
        stock_charger_control->fault_code = CHARGER_FAULT_OUTPUT_OVERLOAD;
        if (fault_snapshot.kind == FAULT_SNAPSHOT_NONE) {
          fault_snapshot.kind = FAULT_SNAPSHOT_OUTPUT_CURRENT_03;
          fault_snapshot.reading = stock_charger_runtime->displayed_output_current_ma;
          fault_snapshot.limit = 0;
        }
      }
    }
  }
  else {
    *DAT_080210ac = 0;
    if (stock_charger_runtime->displayed_output_current_ma > 13000) {
      stop_charger_output_and_clear_mode();
      stock_charger_control->fault_code = CHARGER_FAULT_OUTPUT_OVERLOAD;
      if (fault_snapshot.kind == FAULT_SNAPSHOT_NONE) {
        fault_snapshot.kind = FAULT_SNAPSHOT_OUTPUT_CURRENT_04;
        fault_snapshot.reading = stock_charger_runtime->displayed_output_current_ma;
        fault_snapshot.limit = 0;
      }
    }
  }
  return;
}

/* 0x08020D1C - Compare detected balance connection and cell count with the task state on every SysTick. */
undefined4 check_balance_connection_during_task(char *charger_runtime,char *primary_settings)

{
  charger_runtime_measurements_t *runtime = (charger_runtime_measurements_t *)(void *)charger_runtime;
  const battery_task_settings_prefix_t *settings =
      (const battery_task_settings_prefix_t *)(void *)primary_settings;

  detect_balance_connector_cells(charger_runtime,primary_settings);
  if (settings->active_mode == 1 &&
      (runtime->balance_connected_at_start != runtime->balance_connected ||
       settings->configured_series_cells != settings->working_series_cells) &&
      runtime->output_mode != CHARGER_OUTPUT_DC_POWER &&
      runtime->output_mode != CHARGER_OUTPUT_RESISTANCE_TEST) {
    uint16_t previous_mismatch_count = balance_connection_mismatch_ticks++;
    /* Post-increment comparison triggers on the 1002nd consecutive
     * mismatch. Fault 0x10 reads "Balance Connection Error!" in English. */
    if (1000 < previous_mismatch_count) {
      balance_connection_mismatch_ticks = 0;
      if (runtime->task_status < 0xaa) {
        if (runtime->task_state != 0) {
          disable_pb5_and_clear_output_pwm();
          return 0x10;
        }
      }
      else {
        disable_pb5_and_clear_output_pwm();
        runtime->task_state = 0xfe;
      }
    }
  }
  else {
    balance_connection_mismatch_ticks = 0;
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
          ((((*DAT_0801e62c == -0x56 && (*holding_output_pwm_seeded == '\0')) && ((byte)DAT_0801e628[2] < 4)) ||
           ((*DAT_0801e62c == -0x56 && (3 < (byte)DAT_0801e628[2])))))))) {
        if (((charge_feedback_phase == '\0') || (charge_feedback_phase == '\x01')) ||
           ((charge_feedback_phase == '\x02' || (iVar1 = is_nickel_chemistry_selected(), iVar1 != 0)))) {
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

/* 0x0801E058 - Reserve 2 W for the charger, then scale and cap the output budget. */
static void update_charger_power_budget(void)
{
  if (usb_pd_reports_input_ready()) {
    uint32_t contract_microwatts = (uint32_t)usb_pd_input_status.contract_voltage_mv *
                                  usb_pd_input_status.contract_current_ma;
    usb_pd_contract_power_mw = (int32_t)contract_microwatts / 1000;
    int32_t net_input_mw = usb_pd_contract_power_mw - INPUT_POWER_RESERVE_MW;
    /* The stock float-to-unsigned helper discards the sign of the scaled value. */
    float scaled_mw = (float)net_input_mw * 0.8f;
    uint32_t candidate_budget_mw = (uint32_t)(scaled_mw < 0.0f ? -scaled_mw : scaled_mw);
    charger_power_budget_mw = candidate_budget_mw;
    if (charger_power_budget_mw > USB_PD_POWER_BUDGET_CEILING_MW) {
      charger_power_budget_mw = USB_PD_POWER_BUDGET_CEILING_MW;
    }
    usb_pd_power_budget_cached = true;
    cached_usb_pd_power_budget_mw = charger_power_budget_mw;
  }
  else {
    int32_t net_input_mw = ((int32_t)stock_charger_input_status->input_voltage_mv *
                            DC_INPUT_CURRENT_LIMIT_MA) / 1000 - INPUT_POWER_RESERVE_MW;
    double scaled_mw = (double)net_input_mw * 0.98;
    uint32_t candidate_budget_mw = (uint32_t)(scaled_mw < 0.0 ? -scaled_mw : scaled_mw);
    uint32_t dc_limit_mw = STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w * 1000u;
    charger_power_budget_mw = candidate_budget_mw;
    if (charger_power_budget_mw > dc_limit_mw) {
      charger_power_budget_mw = dc_limit_mw;
    }
    if (charger_power_budget_mw > DC_POWER_BUDGET_CEILING_MW) {
      charger_power_budget_mw = DC_POWER_BUDGET_CEILING_MW;
    }
  }

  /* Stock keeps the last USB-PD budget even if the next report falls back to DC. */
  if (usb_pd_power_budget_cached) {
    charger_power_budget_mw = cached_usb_pd_power_budget_mw;
  }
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
  charge_feedback_phase = 0;
  update_charge_pack_voltage_ceiling(charger_runtime_addr_0801de6c,battery_task_settings_addr_0801de74);
  iVar1 = charger_runtime_addr_0801de6c;
  *(undefined1 *)(charger_runtime_addr_0801de6c + 4) = 2;
  *(undefined1 *)(iVar1 + 1) = 0;
  start_output_pwm_channels();
  HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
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
  int iVar3;

  bVar1 = *DAT_0800ce04;
  if (bVar1 == 5) {
    iVar3 = step_internal_resistance_test(DAT_0800ce04);
    if (iVar3 != 0) {
      *DAT_0800ce04 = 6;
      discharge_relay_enabled_ms = HAL_GetTick();
      HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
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
    const int32_t relay_settling_ms = elapsed_hal_ticks(discharge_relay_enabled_ms);
    if (400 < relay_settling_ms) {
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
  power_limited_discharge_current_ma = uVar6;
  if (charge_feedback_phase == '\0') {
    *DAT_0800cf84 = (ushort)uVar6;
    if (*(char *)(param_1 + 0x4a) == '\0') {
      if ((int)(uint)*(ushort *)(param_1 + 0x30) <
          (int)((uint)*DAT_0800cf8c + (uint)*(byte *)(param_2 + 1) * -10)) {
        bVar3 = *DAT_0800cf88;
        *DAT_0800cf88 = *DAT_0800cf88 + 1;
        if (4 < bVar3) {
          charge_feedback_phase = '\x01';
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
        charge_feedback_phase = '\x01';
      }
    }
    else {
      *DAT_0800cf88 = 0;
    }
  }
  else if (charge_feedback_phase == '\x01') {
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
    else if ((uVar2 < uVar1) && (*DAT_0800cf84 > 50)) {
      *DAT_0800cf84 = *DAT_0800cf84 - 0x14;
    }
    if (uVar5 < *(ushort *)(param_2 + 0x3c)) {
      if (uVar5 < *(ushort *)(param_1 + 0x36)) {
        charge_feedback_phase = '\0';
      }
    }
    else if (*(ushort *)(param_2 + 0x3c) < *(ushort *)(param_1 + 0x36)) {
      charge_feedback_phase = '\0';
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
  HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
  *DAT_0800cfd0 = 10;
  return;
}

/* 0x0800DA5C (FUN_0800da5c) - Validate the connected pack and request Battery Meter resistance mode 5. */
void try_start_battery_meter_resistance_test(int show_fault_dialog)

{
  int pack_voltage_comparison;
  lv_obj_t *fault_dialog;

  check_reversed_output_polarity_before_start();
  if (800 < stock_charger_runtime->output_voltage_mv) {
    if (stock_charger_runtime->output_voltage_mv <= 28000) {
      if (stock_charger_runtime->output_voltage_mv < 3500) {
        stock_charger_input_status->fault_code = CHARGER_FAULT_CONNECTION_BREAK;
      }
      else {
        pack_voltage_comparison = compare_with_tolerance(stock_charger_runtime->cell_voltage_sum_mv,
                             stock_charger_runtime->output_voltage_mv,1000);
        if ((pack_voltage_comparison == 0) || (stock_charger_runtime->detected_series_cells == 0)) {
          if (stock_charger_input_status->input_voltage_mv <= 28000) {
            if ((uint)stock_charger_input_status->input_voltage_mv < STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv) {
              stock_charger_input_status->fault_code = CHARGER_FAULT_MINIMUM_INPUT_VOLTAGE;
            }
            else if ((uint)stock_charger_input_status->input_voltage_mv < STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv - 2000U) {
              stock_charger_control->fault_code = CHARGER_FAULT_DC_INPUT_TOO_LOW;
            }
            else {
              stock_charger_input_status->fault_code = CHARGER_FAULT_NONE;
              STOCK_BATTERY_METER_EDITOR_ID = 0;
            }
          }
          else {
            stock_charger_input_status->fault_code = CHARGER_FAULT_MAXIMUM_INPUT_VOLTAGE;
          }
        }
        else {
          stock_charger_input_status->fault_code = CHARGER_FAULT_CONNECTION_BREAK;
        }
      }
    }
    else {
      stock_charger_input_status->fault_code = '\x05';
    }
    if (stock_charger_input_status->fault_code == CHARGER_FAULT_NONE) {
      stop_charger_output_and_clear_mode();
      request_three_tone_sequence();
      input_supply_baseline_mv = stock_charger_input_status->input_voltage_mv;
      *DAT_0800db70 = 1;
      stock_charger_runtime->output_mode = CHARGER_OUTPUT_RESISTANCE_TEST;
      battery_meter_test_status = BATTERY_METER_TEST_RUNNING;
    }
    else if (show_fault_dialog == 1) {
      fault_dialog = build_output_validation_fault_dialog(battery_meter_screen_root);
      STOCK_BATTERY_METER_FAULT_DIALOG = fault_dialog;
      lv_mbox_stop_auto_close(fault_dialog);
      STOCK_BATTERY_METER_KEY_TARGET = fault_dialog;
      STOCK_BATTERY_METER_EDITOR_ID = BATTERY_METER_FAULT_DIALOG_FOCUSED;
    }
  }
  return;
}

undefined8 service_balance_discharge_pwm(undefined4 param_1,undefined4 param_2)

{
  undefined4 uVar2;
  undefined4 uVar3;
  uint32_t cell_index;
  uint32_t selected_cell_voltage_sum_mv;
  uint32_t selected_cell_count;
  undefined8 uVar7;

  balance_pwm_phase = balance_pwm_phase + 1;
  if (balance_pwm_phase >= 100) {
    balance_pwm_phase = 0;
    balance_scan_step = balance_scan_step + 1;
    if (balance_scan_step >= 12) {
      balance_scan_step = 0;
    }
    *DAT_0800deac = *DAT_0800dea8 / 100;
    *DAT_0800dea8 = 0;
  }
  if (stock_charger_runtime->balance_mode == '\x04') {
    skip_balance_cell_scan = 1;
  }
  else if (stock_charger_runtime->balance_pwm_threshold_percent < balance_pwm_phase) {
    if (stock_charger_runtime->balance_mode == BALANCE_MODE_OFF) {
      skip_balance_cell_scan = 0;
      balance_output_cell_mask = 0;
    }
    else {
      skip_balance_cell_scan = 1;
      if ((stock_charger_runtime->balance_cell_mask != 0) && (stock_charger_runtime->balance_mode == BALANCE_MODE_ABOVE_TARGET)) {
        param_1 = int32_to_float32((uint)stock_charger_runtime->cells.max_mv +
                               (uint)stock_charger_runtime->cells.min_mv);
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
        selected_cell_voltage_sum_mv = 0;
        selected_cell_count = 0;
        for (cell_index = 0; cell_index < stock_charger_runtime->detected_series_cells; cell_index = cell_index + 1 & 0xff) {
          if (((uint)stock_charger_runtime->balance_cell_mask & 1 << cell_index) != 0) {
            selected_cell_voltage_sum_mv = stock_charger_runtime->cells.measured_mv[cell_index] + selected_cell_voltage_sum_mv & 0xffff;
            selected_cell_count = selected_cell_count + 1 & 0xffff;
          }
        }
        param_2 = uint32_to_float32(selected_cell_voltage_sum_mv);
        uVar2 = int32_to_float32(selected_cell_voltage_sum_mv / selected_cell_count);
        uVar2 = soft_float32_divide(uVar2,DAT_0800dec8);
        uVar2 = soft_float32_multiply(uVar2,param_2);
        uVar3 = uint32_to_float32(*DAT_0800dea8);
        soft_float32_add(uVar3,uVar2);
        *DAT_0800dea8 = float32_to_uint32();
      }
      balance_output_cell_mask = stock_charger_runtime->balance_cell_mask;
    }
  }
  else {
    balance_output_cell_mask = 0;
    if (stock_charger_runtime->balance_mode == BALANCE_MODE_OFF) {
      stock_charger_runtime->balance_cell_mask = 0;
    }
    else if (stock_charger_runtime->balance_mode == BALANCE_MODE_EQUALIZE) {
      balance_requested_cell_mask = 0;
      for (cell_index = 0; cell_index < stock_charger_runtime->detected_series_cells; cell_index = cell_index + 1 & 0xff) {
        if (((balance_minimum_cell_mv[STOCK_PRIMARY_SETTINGS.fields.task.chemistry] <
              stock_charger_runtime->cells.measured_mv[cell_index]) ||
            (STOCK_PRIMARY_SETTINGS.fields.task.task_mode == '\x02')) || (STOCK_PRIMARY_SETTINGS.fields.task.task_mode == '\x03'))
        {
          if ((stock_charger_runtime->cells.min_mv + 8 <
               (uint)stock_charger_runtime->cells.measured_mv[cell_index]) ||
             (STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv + 5 < (uint)stock_charger_runtime->cells.measured_mv[cell_index]
             )) {
            balance_requested_cell_mask |= (uint8_t)(1u << cell_index);
          }
          else if ((uint)stock_charger_runtime->cells.measured_mv[cell_index] <
                   stock_charger_runtime->cells.min_mv + 4) {
            balance_requested_cell_mask &= (uint8_t)~(1u << cell_index);
          }
        }
        else {
          balance_requested_cell_mask &= (uint8_t)~(1u << cell_index);
        }
      }
      for (cell_index = (uint)stock_charger_runtime->detected_series_cells; cell_index < 6; cell_index = cell_index + 1 & 0xff) {
        balance_requested_cell_mask &= (uint8_t)~(1u << cell_index);
      }
      stock_charger_runtime->balance_cell_mask = balance_requested_cell_mask;
    }
    else if (stock_charger_runtime->balance_mode == BALANCE_MODE_ABOVE_TARGET) {
      balance_requested_cell_mask = 0;
      for (cell_index = 0; cell_index < stock_charger_runtime->detected_series_cells; cell_index = cell_index + 1 & 0xff) {
        if (STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv < stock_charger_runtime->cells.measured_mv[cell_index]) {
          balance_requested_cell_mask |= (uint8_t)(1u << cell_index);
        }
        else if ((int)(uint)stock_charger_runtime->cells.measured_mv[cell_index] <
                 (int)(STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv - 4)) {
          balance_requested_cell_mask &= (uint8_t)~(1u << cell_index);
        }
      }
      for (cell_index = (uint)stock_charger_runtime->detected_series_cells; cell_index < 6; cell_index = cell_index + 1 & 0xff) {
        balance_requested_cell_mask &= (uint8_t)~(1u << cell_index);
      }
      stock_charger_runtime->balance_cell_mask = balance_requested_cell_mask;
    }
    else if (stock_charger_runtime->balance_mode == BALANCE_MODE_SCAN_CELL) {
      stock_charger_runtime->balance_cell_mask = (char)(1 << ((int)(uint)balance_scan_step >> 1));
    }
    skip_balance_cell_scan = 0;
  }
  set_balance_discharge_mask(balance_output_cell_mask);
  return CONCAT44(param_2,param_1);
}

/* 0x0800DEDC - Set the inverse PWM threshold used by the balance bleed service. */
static void update_balance_discharge_duty(const volatile charger_control_status_t *control,
                                           charger_runtime_measurements_t *runtime,
                                           const primary_settings_record_t *settings)
{
  if (settings->fields.task.active_mode == 0) {
    balance_discharge_duty_boost = 0;
    balance_discharge_threshold_trim = 0;
    balance_discharge_current_offset_ma = 0;
  }

  if (runtime->output_mode == CHARGER_OUTPUT_DISCHARGE) {
    uint16_t requested_current_ma = settings->fields.task_discharge_current_ma;
    if ((requested_current_ma > power_limited_discharge_current_ma &&
         runtime->housekeeping_seconds > 3 && runtime->discharge_current_ma > 100) ||
        charge_feedback_phase == 1) {
      /* Use the current lost to the power limit, then trim against measured current. */
      uint32_t current_shortfall_ma = requested_current_ma - power_limited_discharge_current_ma;
      balance_discharge_duty_boost = (uint32_t)((double)current_shortfall_ma * 0.1);
      if (balance_discharge_duty_boost > BALANCE_DISCHARGE_BOOST_LIMIT) {
        balance_discharge_duty_boost = BALANCE_DISCHARGE_BOOST_LIMIT;
      }
      runtime->balance_pwm_threshold_percent = (uint8_t)(100u - balance_discharge_duty_boost);
      balance_compensated_current_ma =
          (uint16_t)(runtime->discharge_current_ma + balance_discharge_current_offset_ma);

      if (balance_compensated_current_ma < requested_current_ma) {
        if (--balance_discharge_threshold_trim < -BALANCE_DISCHARGE_ADJUSTMENT_LIMIT) {
          balance_discharge_threshold_trim = -BALANCE_DISCHARGE_ADJUSTMENT_LIMIT;
        }
        balance_discharge_current_offset_ma += 10;
      }
      else {
        balance_discharge_current_offset_ma -= 10;
        if (++balance_discharge_threshold_trim > BALANCE_DISCHARGE_ADJUSTMENT_LIMIT) {
          balance_discharge_threshold_trim = BALANCE_DISCHARGE_ADJUSTMENT_LIMIT;
        }
      }
      runtime->balance_pwm_threshold_percent += (uint8_t)balance_discharge_threshold_trim;
    }
    else {
      runtime->balance_pwm_threshold_percent = 100;
    }
  }
  else {
    uint16_t max_cell_mv = runtime->cells.max_mv;
    /* The stock soft-float divide returns zero for a zero divisor. */
    float utilization = 0.0f;
    if (max_cell_mv != 0) {
      float reference_current_ma = (float)max_cell_mv / 7.5f;
      utilization = ((float)runtime->charge_current_ma / reference_current_ma) * 100.0f;
    }
    balance_charge_current_utilization = (uint16_t)(uint32_t)utilization;
    if (balance_charge_current_utilization > BALANCE_CHARGE_UTILIZATION_LIMIT) {
      balance_charge_current_utilization = BALANCE_CHARGE_UTILIZATION_LIMIT;
    }
    runtime->balance_pwm_threshold_percent = 0;
    if ((int32_t)max_cell_mv - runtime->cells.min_mv <= 30) {
      runtime->balance_pwm_threshold_percent = (uint8_t)(100u - balance_charge_current_utilization);
    }
  }

  runtime->balance_temperature_penalty = 0;
  if (control->temperature_tenths > BALANCE_THERMAL_START_TENTHS) {
    runtime->balance_temperature_penalty =
        (uint8_t)((control->temperature_tenths - BALANCE_THERMAL_START_TENTHS) / 3);
    if (runtime->balance_temperature_penalty > BALANCE_THERMAL_PENALTY_LIMIT) {
      runtime->balance_temperature_penalty = BALANCE_THERMAL_PENALTY_LIMIT;
    }
  }
  /* Stock adds the penalty in an eight-bit field before clamping the result. */
  runtime->balance_pwm_threshold_percent += runtime->balance_temperature_penalty;
  if (runtime->balance_pwm_threshold_percent < BALANCE_MIN_PWM_THRESHOLD) {
    runtime->balance_pwm_threshold_percent = BALANCE_MIN_PWM_THRESHOLD;
  }
  if (runtime->balance_pwm_threshold_percent > BALANCE_MAX_PWM_THRESHOLD) {
    runtime->balance_pwm_threshold_percent = BALANCE_MAX_PWM_THRESHOLD;
  }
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
  else if ((param_2 + 50 < param_3) && (*(short *)(param_1 + 0x54) != 0)) {
    *(short *)(param_1 + 0x54) = *(short *)(param_1 + 0x54) + -1;
  }
  if (*stock_output_pwm_compare_limit < *(ushort *)(param_1 + 0x54)) {
    *(ushort *)(param_1 + 0x54) = *stock_output_pwm_compare_limit;
  }
  else if (*(ushort *)(param_1 + 0x54) < 30) {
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
  if ((measured_ma < requested_ma + -10) && (*(ushort *)(charger_runtime + 0x54) <= *stock_output_pwm_compare_limit)) {
    *(short *)(charger_runtime + 0x54) = *(short *)(charger_runtime + 0x54) + 1;
  }
  else if ((requested_ma + 50 < measured_ma) && (*(ushort *)(charger_runtime + 0x54) > 30)) {
    *(short *)(charger_runtime + 0x54) = *(short *)(charger_runtime + 0x54) + -1;
  }
  pbVar1 = DAT_0800e3b0;
  if (*stock_output_pwm_compare_limit < *(ushort *)(charger_runtime + 0x54)) {
    DAT_0800e3b0[1] = 0;
    *(ushort *)(charger_runtime + 0x54) = *stock_output_pwm_compare_limit;
    *pbVar1 = *pbVar1 + 1;
    if ((*pbVar1 > 20) && (*pwm_mode == '\0')) {
      iVar2 = is_dc_power_mode();
      if ((iVar2 == 0) ||
         ((uint)*(ushort *)(DAT_0800e3b8 + 0x46) <= ((uint)stock_charger_input_status->input_voltage_mv * 12) / 10
         )) {
        *pwm_mode = '\x01';
      }
      else {
        *pwm_mode = '\x01';
      }
      *(undefined2 *)(charger_runtime + 0x54) = 30;
    }
  }
  else if (*pwm_mode == '\0') {
    if (*(ushort *)(charger_runtime + 0x54) <= 30) {
      *DAT_0800e3b0 = 0;
      pbVar1[1] = 0;
      *(undefined2 *)(charger_runtime + 0x54) = 30;
    }
  }
  else if (*pwm_mode == '\x01') {
    if (*(ushort *)(charger_runtime + 0x54) <= 30) {
      *DAT_0800e3b0 = 0;
      *(undefined2 *)(charger_runtime + 0x54) = 30;
      pbVar1[1] = pbVar1[1] + 1;
      if (1 < pbVar1[1]) {
        *pwm_mode = '\0';
        *(ushort *)(charger_runtime + 0x54) = *stock_output_pwm_compare_limit;
      }
    }
    else if (*(short *)(charger_runtime + 0x54) == 0) {
      *DAT_0800e3b0 = 0;
      *(undefined2 *)(charger_runtime + 0x54) = 0;
      pbVar1[1] = pbVar1[1] + 1;
      if (1 < pbVar1[1]) {
        *pwm_mode = '\0';
        *(ushort *)(charger_runtime + 0x54) = *stock_output_pwm_compare_limit;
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
  if ((charge_feedback_phase == '\x02') && (100 < uVar3)) {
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
static void check_session_capacity_and_time_limits(volatile charger_input_status_t *input,
                                                   const secondary_settings_record_t *settings,
                                                   const charger_runtime_measurements_t *runtime)
{
  if (runtime->task_state != 0 && input->fault_code == CHARGER_FAULT_NONE) {
    if ((runtime->charge_capacity_mah >= settings->fields.capacity_limit_mah ||
         runtime->discharge_capacity_mah >= settings->fields.capacity_limit_mah) &&
        settings->fields.capacity_limit_enabled != 0) {
      input->fault_code = CHARGER_FAULT_CAPACITY_LIMIT;
    }
    /* The timer fault takes precedence when both limits are reached on one tick. */
    if (settings->fields.safety_timer_enabled != 0 &&
        runtime->elapsed_seconds >= settings->fields.safety_timer_minutes * 60u) {
      input->fault_code = CHARGER_FAULT_TIME_LIMIT;
    }
  }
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
      request_completion_buzzer_sequence();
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

  iVar1 = check_battery_task_faults((uint8_t *)stock_charger_runtime, (uintptr_t)settings, 0);
  if (iVar1 != 0) {
    disable_pb5_and_clear_output_pwm();
    if ((byte)charger_runtime_ptr_0800fed8[1] < 0xaa) {
      stock_charger_control->fault_code = (uint8_t)iVar1;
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

  if (*DAT_0800ff2c == '\x01') {
    const int32_t task_service_elapsed_ms = elapsed_hal_ticks(last_battery_task_service_ms);
    /* Startup interval is 20 ms. Task state machines can change it. */
    if ((int)(uint)*battery_task_interval_ms_ptr_0800ff34 <= task_service_elapsed_ms) {
      last_battery_task_service_ms = HAL_GetTick();
      if (!is_dc_power_mode()) {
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
    last_battery_task_service_ms = HAL_GetTick();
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
      stock_charger_control->fault_code = CHARGER_FAULT_CONNECTION_BREAK;
    }
  }
  else if (*(ushort *)(param_1 + 0x2c) <= *(ushort *)(param_2 + 0x3e)) {
    return 1;
  }
  return 0;
}

/* 0x08010120 - Validate cell count, balance readings and pack voltage during startup and while running. */
static uint32_t check_battery_task_faults(uint8_t *charger_runtime, uintptr_t task_settings, int startup_check)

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
    comparison_result = compare_with_tolerance(*(undefined2 *)(charger_runtime + 0x4c),*(undefined2 *)(charger_runtime + 0x30),1500);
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
       ((((*(ushort *)(charger_runtime + 0x12) > 2500 || (*(ushort *)(charger_runtime + 0x10) > 2500)) ||
         (*(ushort *)(charger_runtime + 0xe) > 2500)) ||
        ((*(ushort *)(charger_runtime + 0xc) > 2500 || (*(ushort *)(charger_runtime + 10) > 2500)))))) {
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
    if ((int)((*(ushort *)(task_settings + 0x3e) - 20) * (uint)*(byte *)(task_settings + 3)) <
        (int)(uint)*(ushort *)(charger_runtime + 0x30)) {
      return 0xc; /* Fully Charged! */
    }
  }
  else if (*(byte *)(task_settings + 2) < 6) { /* NiMH / NiCd */
    if (*(ushort *)(charger_runtime + 0x30) <= 28000) {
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
      if ((uint)*(ushort *)(charger_runtime + 0x30) < (uint)*(byte *)(task_settings + 3) * 1500) {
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
      else if ((int)((*(ushort *)(task_settings + 0x3e) - 20) * (uint)*(byte *)(task_settings + 3)) <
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
    if (((stock_charger_control->fault_code == CHARGER_FAULT_NONE) && (stock_charger_input_status->fault_code == CHARGER_FAULT_NONE)) &&
       (*(ushort *)(charger_runtime_addr_08010598 + 0x30) < 2000)) {
      stock_charger_control->fault_code = 11; /* Reversed Polarity! */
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

  active_session_systick_count = 0;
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

  if (STOCK_DASHBOARD_CONFIRM_PRESS_COUNT != '\0') {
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
  if (*(ushort *)(param_1 + 0x34) <= 50) {
    bVar1 = *DAT_08011760;
    *DAT_08011760 = bVar1 + 1;
    if ((byte)(bVar1 + 1) > 50) {
      *pbVar2 = 0;
      if (*param_1 == '\x01') {
        stock_charger_control->fault_code = CHARGER_FAULT_CONNECTION_BREAK;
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
  uint8_t previous_sample_count;

  if (*(ushort *)(param_1 + 0x34) < 90) {
    if (*param_2 == 0) {
      *DAT_080117c8 = *(byte *)(param_1 + 0x30);
      low_current_started_ms = HAL_GetTick();
    }
    previous_sample_count = *param_2;
    *param_2 = previous_sample_count + 1;
    if (((1 < previous_sample_count) && elapsed_hal_ticks(low_current_started_ms) >= 100) &&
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
      if (*fault_count > 250) {
        disable_pb5_and_clear_output_pwm();
        *primary_settings_ptr_08012014 = 0;
        *(undefined1 *)(charger_runtime_addr_08012010 + 4) = 0;
        stock_charger_control->fault_code = 0xf;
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
        stock_charger_control->fault_code = 0xf;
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
        stock_charger_control->fault_code = 0xf;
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
          if (*(ushort *)(charger_runtime + 0x34) <= 500) {
            power_limited_target = (uint)*(ushort *)(primary_settings + 0x46);
          }
          else {
            budget_divisor = *(ushort *)(charger_runtime + 0x34) / 1000.0f;
            available_power_mw = (uint)charger_power_budget_mw - *(uint *)(charger_runtime + 0x58);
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
          if (*(ushort *)(charger_runtime + 0x34) <= 500) {
            power_limited_target = (uint)*(ushort *)(primary_settings + 0x46);
          }
          else {
            budget_divisor = *(ushort *)(charger_runtime + 0x34) / 1000.0f;
            available_power_mw = (uint)charger_power_budget_mw - *(uint *)(charger_runtime + 0x58);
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
        available_power_mw = (uint)charger_power_budget_mw - *(uint *)(charger_runtime + 0x58);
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
      if (*(ushort *)(primary_settings + 0x48) + 50 < (uint)*(ushort *)(charger_runtime + 0x34)) {
        previous_switch_count = *dc_feedback_switch_counter_ptr_080122f0;
        *dc_feedback_switch_counter_ptr_080122f0 = *dc_feedback_switch_counter_ptr_080122f0 + 1;
        if (1 < previous_switch_count) {
          budget_divisor = *(ushort *)(primary_settings + 0x46) / 1000.0f;
          available_power_mw = (uint)charger_power_budget_mw - *(uint *)(charger_runtime + 0x58);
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
        if (*(ushort *)(charger_runtime + 0x34) <= 500) {
          power_limited_target = (uint)*(ushort *)(primary_settings + 0x46);
        }
        else {
          budget_divisor = *(ushort *)(charger_runtime + 0x34) / 1000.0f;
          available_power_mw = (uint)charger_power_budget_mw - *(uint *)(charger_runtime + 0x58);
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

  if (*DAT_080127f8 == '\x01') {
    if (!is_dc_power_mode()) {
      last_dc_output_service_ms = HAL_GetTick();
    }
    else {
      const int32_t dc_service_elapsed_ms = elapsed_hal_ticks(last_dc_output_service_ms);
      if (4 < dc_service_elapsed_ms) {
        step_dc_power_output(param_1,param_2);
        last_dc_output_service_ms = HAL_GetTick();
      }
    }
  }
  return;
}

/* 0x08012800 - Advance DC Power startup and stop transitions. */
void step_dc_power_output(char *param_1,undefined1 *param_2)

{
  char cVar1;

  cVar1 = *param_1;
  if (cVar1 == '\0') {
    clear_output_pwm_compares();
    seed_dc_power_startup_pwm(param_1,param_2);
    start_output_pwm_channels();
    param_1[4] = '\x03';
    *param_1 = '\x01';
    param_1[1] = '\0';
    dc_output_relay_enabled_ms = HAL_GetTick();
  }
  else if (cVar1 == '\x01') {
    const int32_t relay_settling_ms = elapsed_hal_ticks(dc_output_relay_enabled_ms);
    if (relay_settling_ms >= 500) {
      HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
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

  input_supply_baseline_mv = stock_charger_input_status->input_voltage_mv;
  cVar2 = get_dc_power_start_fault(DAT_08012904,DAT_08012900);
  stock_charger_control->fault_code = cVar2;
  fault_snapshot.kind = FAULT_SNAPSHOT_NONE;
  *DAT_08012910 = stock_charger_input_status->input_voltage_mv;
  *(undefined2 *)(DAT_08012900 + 0x48) = *(undefined2 *)(DAT_08012900 + 0x78);
  if (stock_charger_control->fault_code == CHARGER_FAULT_NONE) {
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
      uVar3 = build_output_validation_fault_dialog(dc_power_screen_root);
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

  if (stock_charger_input_status->fault_code == CHARGER_FAULT_NONE) {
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
    cVar1 = stock_charger_input_status->fault_code;
  }
  return cVar1;
}

/* 0x08012964 - Adjust the signed PWM command at runtime +0x54, switch converter modes at the limits and write TIM1. */
void apply_dc_power_feedback_to_pwm(int charger_runtime,undefined4 unused_mode_ptr,int target,int measured)

{
  byte *mode_switch_counts;
  short compare_step;
  ushort mode_1_command;
  undefined2 mode_0_command;

  mode_0_command = 0;
  mode_1_command = 0;
  /* target and measured share units (mA in CC, mV in CV). The
   * incremental PID uses coefficients 30, 15, 10, scaled by 1024,
   * and limits each update to +/-5 timer counts. */
  dc_power_pid.increment_limit = 5;
  dc_power_pid.proportional_gain = 0x1e;
  dc_power_pid.integral_gain = 0xf;
  dc_power_pid.derivative_gain = 10;
  dc_power_pid.measured = measured;
  dc_power_pid.target = target;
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
    compare_step = compute_incremental_pid_step(&dc_power_pid);
    *(short *)(charger_runtime + 0x54) = compare_step + *(short *)(charger_runtime + 0x54);
  }
  if ((*(ushort *)(charger_runtime + 0x54) & 0x8000) != 0) {
    *(undefined2 *)(charger_runtime + 0x54) = 30;
  }
  mode_switch_counts = dc_pwm_mode_switch_counts_ptr_08012ac0;
  if (*stock_output_pwm_compare_limit < *(ushort *)(charger_runtime + 0x54)) {
    dc_pwm_mode_switch_counts_ptr_08012ac0[1] = 0;
    *(ushort *)(charger_runtime + 0x54) = *stock_output_pwm_compare_limit;
    *mode_switch_counts = *mode_switch_counts + 1;
    if ((1 < *mode_switch_counts) && (*output_pwm_mode_ptr_08012ac4 == '\0')) {
      *output_pwm_mode_ptr_08012ac4 = '\x01';
      *(undefined2 *)(charger_runtime + 0x54) = 0;
    }
  }
  else if (*output_pwm_mode_ptr_08012ac4 == '\0') {
    if (*(short *)(charger_runtime + 0x54) == 30) {
      *dc_pwm_mode_switch_counts_ptr_08012ac0 = 0;
      mode_switch_counts[1] = 0;
      *(undefined2 *)(charger_runtime + 0x54) = 30;
    }
  }
  else if (*output_pwm_mode_ptr_08012ac4 == '\x01') {
    if (*(short *)(charger_runtime + 0x54) == 0) {
      *dc_pwm_mode_switch_counts_ptr_08012ac0 = 0;
      *(undefined2 *)(charger_runtime + 0x54) = 0;
      mode_switch_counts[1] = mode_switch_counts[1] + 1;
      if (1 < mode_switch_counts[1]) {
        *output_pwm_mode_ptr_08012ac4 = '\0';
        *(ushort *)(charger_runtime + 0x54) = *stock_output_pwm_compare_limit;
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
void detect_balance_connector_cells(int runtime_address,int settings_address)

{
  charger_runtime_measurements_t *runtime = (charger_runtime_measurements_t *)(uintptr_t)runtime_address;
  battery_task_settings_prefix_t *settings = (battery_task_settings_prefix_t *)(uintptr_t)settings_address;
  uint8_t detected_cells = 0;

  while (detected_cells < B6NEO_MAX_BALANCE_CELLS && runtime->cells.measured_mv[detected_cells] >= 2500) {
    detected_cells++;
  }
  runtime->detected_series_cells = detected_cells;
  if (detected_cells != 0) {
    /* Retain the previous task cell count when the connector disappears. */
    settings->working_series_cells = detected_cells;
  }
  runtime->balance_connected = detected_cells != 0;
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

static uint8_t update_cell_voltage_extrema_and_sum(charger_runtime_measurements_t *runtime)
{
  uint8_t lowest_cell_index = 0;
  uint16_t minimum_cell_mv = UINT16_MAX;
  uint16_t maximum_cell_mv = 0;

  runtime->cell_voltage_sum_mv = 0;
  for (uint8_t cell_index = 0; cell_index < runtime->detected_series_cells; cell_index++) {
    uint16_t cell_mv = runtime->cells.measured_mv[cell_index];
    runtime->cell_voltage_sum_mv += cell_mv;
    if (maximum_cell_mv < cell_mv) {
      maximum_cell_mv = cell_mv;
    }
    if (cell_mv < minimum_cell_mv) {
      minimum_cell_mv = cell_mv;
      lowest_cell_index = cell_index;
    }
  }
  if (minimum_cell_mv == UINT16_MAX) {
    minimum_cell_mv = 0;
  }
  runtime->cells.max_mv = maximum_cell_mv;
  runtime->cells.min_mv = minimum_cell_mv;
  return lowest_cell_index;
}

/* 0x08013FFC - Refresh cell presence, choose a pack voltage estimate and copy the cell readings. */
void refresh_pack_and_cell_voltage_estimates(int runtime_address,undefined4 settings_address)

{
  charger_runtime_measurements_t *runtime = (charger_runtime_measurements_t *)(uintptr_t)runtime_address;
  uint16_t estimated_pack_mv;
  uint8_t cell_index;
  undefined8 uVar3;
  undefined8 uVar4;

  detect_balance_connector_cells(runtime_address,settings_address);
  /* The stock terminal-only correction uses the board runtime. */
  if (stock_charger_runtime->balance_connected == 1) {
    runtime->displayed_pack_voltage_mv = runtime->cell_voltage_sum_mv;
  }
  else if (*DAT_08014150 == '\0') {
    if (stock_charger_runtime->output_voltage_mv <= 4200) {
      uVar3 = uint32_to_float64(stock_charger_runtime->output_voltage_mv);
      int32_to_float32(4200 - (uint)stock_charger_runtime->output_voltage_mv);
      uVar4 = float32_to_float64();
      uVar4 = soft_float64_multiply((int)uVar4,(int)((ulonglong)uVar4 >> 0x20),DAT_08014160,DAT_08014164);
      uVar4 = soft_float64_reverse_subtract((int)uVar4,(int)((ulonglong)uVar4 >> 0x20),0,DAT_0801415c);
      soft_float64_add((int)uVar4,(int)((ulonglong)uVar4 >> 0x20),(int)uVar3,
                   (int)((ulonglong)uVar3 >> 0x20));
      estimated_pack_mv = float64_to_uint32();
      stock_charger_runtime->displayed_pack_voltage_mv = estimated_pack_mv;
    }
    else {
      uVar3 = uint32_to_float64(stock_charger_runtime->output_voltage_mv);
      int32_to_float32(stock_charger_runtime->output_voltage_mv - 4200);
      uVar4 = float32_to_float64();
      uVar4 = soft_float64_multiply((int)uVar4,(int)((ulonglong)uVar4 >> 0x20),DAT_08014154,DAT_08014158);
      uVar4 = soft_float64_add((int)uVar4,(int)((ulonglong)uVar4 >> 0x20),0,DAT_0801415c);
      soft_float64_add((int)uVar4,(int)((ulonglong)uVar4 >> 0x20),(int)uVar3,
                   (int)((ulonglong)uVar3 >> 0x20));
      estimated_pack_mv = float64_to_uint32();
      stock_charger_runtime->displayed_pack_voltage_mv = estimated_pack_mv;
    }
  }
  else {
    runtime->displayed_pack_voltage_mv = runtime->output_voltage_mv;
  }
  for (cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; cell_index++) {
    stock_display_cell_mv[cell_index] = runtime->cells.measured_mv[cell_index];
  }
  for (cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; cell_index++) {
    if (stock_display_cell_mv[cell_index] < 2500) {
      stock_display_cell_mv[cell_index] = 0;
    }
  }
  return;
}

/* 0x0801416C - Refresh pack and cell voltage estimates every 20 HAL ticks. DC Power mode uses the raw output reading. */
void service_pack_measurements_20ms(void)

{

  const int32_t measurement_elapsed_ms = elapsed_hal_ticks(last_pack_measurement_ms);
  if (measurement_elapsed_ms >= 20) {
    if (!is_dc_power_mode()) {
      refresh_pack_and_cell_voltage_estimates(charger_runtime_addr_080141a8,primary_settings_ptr_080141a4);
    }
    else {
      *(undefined2 *)(charger_runtime_addr_080141a8 + 0x4e) = *(undefined2 *)(charger_runtime_addr_080141a8 + 0x30);
    }
    last_pack_measurement_ms = HAL_GetTick();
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
      if (((DAT_08014450[2] == '\x04') || (DAT_08014450[2] == '\x05')) && (*nickel_cycle_recording_phase != '\0')) {
        stock_nickel_cycle_history->charge_capacity_mah[*nickel_charge_cycle_number - 1] = *(undefined2 *)(param_1 + 0x44);
        stock_nickel_cycle_history->charge_seconds[*nickel_charge_cycle_number - 1]++;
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
      if (((DAT_08014450[2] == '\x04') || (DAT_08014450[2] == '\x05')) && (*nickel_cycle_recording_phase != '\0')) {
        stock_nickel_cycle_history->discharge_capacity_mah[*nickel_discharge_cycle_number - 1] = *(undefined2 *)(param_1 + 0x46);
        stock_nickel_cycle_history->discharge_seconds[*nickel_discharge_cycle_number - 1]++;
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
  for (uVar2 = 0; uVar2 < 20; uVar2 = uVar2 + 1 & 0xff) {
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

  if ((stock_charger_control->fault_code != CHARGER_FAULT_NONE) || (stock_charger_input_status->fault_code != CHARGER_FAULT_NONE)) {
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
  adc_value = HAL_ADC_GetValue(stock_adc2_handle);
  adc_count_slot = fast_adc2_count_ptr_08017b8c;
  *fast_adc2_count_ptr_08017b8c = adc_value;
  adc_float = int32_to_float32((uint)*adc_count_slot << 4);
  soft_float32_multiply(adc_float,adc_calibration_table.coefficient_bits[ADC_CAL_OUTPUT_VOLTAGE_GAIN]);
  adc_value = float32_to_uint32();
  *fast_adc2_voltage_mv_ptr_08017b94 = adc_value;
  /* Use 28.5 V normally and 34 V during active DC Power operation. */
  overvoltage_limit_mv = 28500;
  if ((*primary_settings_ptr_08017b7c == '\x01') && (*(char *)(charger_runtime_addr_08017b80 + 4) == '\x03')) {
    overvoltage_limit_mv = 34000;
  }
  if (overvoltage_limit_mv < *fast_adc2_voltage_mv_ptr_08017b94) {
    previous_overvoltage_count = *overvoltage_sample_count_ptr_08017b98;
    *overvoltage_sample_count_ptr_08017b98 = *overvoltage_sample_count_ptr_08017b98 + 1;
    /* Trip on the 12th consecutive high reading, or on the first
     * reading more than 1500 mV above the threshold. */
    if ((previous_overvoltage_count < 11) && ((uint)*fast_adc2_voltage_mv_ptr_08017b94 <= overvoltage_limit_mv + 1500)) {
      return;
    }
    stop_charger_output_and_clear_mode();
    stock_charger_control->fault_code = CHARGER_FAULT_OUTPUT_OVERLOAD;
    *overvoltage_sample_count_ptr_08017b98 = 0;
    if (fault_snapshot.kind == FAULT_SNAPSHOT_NONE) {
      fault_snapshot.kind = FAULT_SNAPSHOT_FAST_OUTPUT_OVERVOLTAGE;
      fault_snapshot.reading = *fast_adc2_voltage_mv_ptr_08017b94;
      fault_snapshot.limit = (short)overvoltage_limit_mv;
    }
  }
  else {
    *overvoltage_sample_count_ptr_08017b98 = 0;
  }
  return;
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *timer_handle)
{
  /* The 1 ms service timer steps the balance PWM once every ten callbacks. */
  if (timer_handle == &board_service_timer && board_application_ready != 0) {
    balance_timer_tick_count += 1;
    if (balance_timer_tick_count >= 10) {
      balance_timer_tick_count = 0;
      service_balance_discharge_pwm();
    }
  }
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
  charge_feedback_phase = 0;
  *DAT_08018e68 = (uint)*(ushort *)(task_settings + 0x3a);
  return;
}

/* 0x08018E6C - Seed PWM before enabling PB5. Set the feedback selector to voltage (CV) at startup. */
void seed_dc_power_startup_pwm(int param_1,int param_2)

{
  undefined1 uVar1;

  if (STOCK_SECONDARY_SETTINGS.fields.input_source_status == INPUT_SOURCE_DC_OR_UNDETECTED) {
    *DAT_08018ec4 = (short)((int)(uint)*(ushort *)(param_2 + 0x46) >> 1);
  }
  else if (*(ushort *)(param_1 + 0x30) <= 5000) {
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
static void check_internal_overtemperature(volatile charger_input_status_t *input)
{
  if (*input->temperature_tenths < INTERNAL_OVERTEMPERATURE_TENTHS) {
    overtemperature_sample_count = 0;
  }
  else {
    ++overtemperature_sample_count;
    if (overtemperature_sample_count > INTERNAL_OVERTEMPERATURE_SAMPLE_LIMIT) {
      input->fault_code = CHARGER_FAULT_INTERNAL_OVERTEMPERATURE;
      overtemperature_sample_count = 0;
    }
  }
}

/* 0x08019CF0 - Advance the lithium charge output from startup through completion. */
void step_lithium_charge_state_machine(void)

{
  byte charge_state;
  byte *charger_runtime;
  int task_step_result;

  charge_state = *charger_runtime_ptr_08019de0;
  /* PB5 is already high. Wait more than 400 ms, then seed and start TIM1. */
  if (charge_state == LITHIUM_CHARGE_WAIT_FOR_OUTPUT) {
    const int32_t relay_settling_ms = elapsed_hal_ticks(lithium_charge_relay_enabled_ms);
    if (400 < relay_settling_ms) {
      initialize_battery_output_feedback(charger_runtime_ptr_08019de0,battery_task_settings_ptr_08019de4,1);
      start_output_pwm_channels();
      charger_runtime = charger_runtime_ptr_08019de0;
      charger_runtime_ptr_08019de0[4] = 1;
      *charger_runtime = LITHIUM_CHARGE_REGULATE;
      charger_runtime[1] = 0;
      /* Start the current request at 200 mA and service this task every 10 ms. */
      *charge_current_request_ma_ptr_08019dfc = 200;
      HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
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
      task_step_result = update_lithium_charge_current_request(charger_runtime_ptr_08019de0,battery_task_settings_ptr_08019de4);
      if ((task_step_result != 0) && (*charger_runtime_ptr_08019de0 = LITHIUM_CHARGE_COMPLETE, STOCK_SECONDARY_SETTINGS.fields.holding_voltage_enabled != 0)) {
        /* Holding Voltage (secondary settings +0x0c) starts with PWM stopped. */
        charge_feedback_phase = 1;
        *holding_voltage_substate_ptr_08019df0 = 0;
        clear_output_pwm_compares();
        stop_output_pwm_channels();
      }
    }
    else if ((charge_state == LITHIUM_CHARGE_MEASURE_IR) && (task_step_result = step_internal_resistance_test(charger_runtime_ptr_08019de0), task_step_result != 0)) {
      /* The resistance pulse has ended. Record when PB5 is reasserted. */
      *charger_runtime_ptr_08019de0 = LITHIUM_CHARGE_WAIT_FOR_OUTPUT;
      lithium_charge_relay_enabled_ms = HAL_GetTick();
      HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
    }
  }
  /* Storage can enter here to charge a low pack without an IR pulse. */
  else if (charge_state == LITHIUM_CHARGE_START_WITHOUT_IR) {
    *charger_runtime_ptr_08019de0 = LITHIUM_CHARGE_WAIT_FOR_OUTPUT;
    lithium_charge_relay_enabled_ms = HAL_GetTick();
    HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
  }
  else if (charge_state == LITHIUM_CHARGE_COMPLETE) {
    if (STOCK_SECONDARY_SETTINGS.fields.holding_voltage_enabled == 0) {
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
    if (bVar1 >= 150) {
      stock_charger_control->fault_code = 0xf;
    }
  }
  else {
    *DAT_0801a230 = 0;
  }
  if ((*(ushort *)(task_settings + 0x3e) + 70 < (uint)*(ushort *)(charger_runtime + 0x2e)) ||
     (*(ushort *)(task_settings + 0x3e) + 120 < (uint)*(ushort *)(charger_runtime + 0x2c))) {
    bVar1 = *DAT_0801a238;
    *DAT_0801a238 = *DAT_0801a238 + 1;
    if (bVar1 >= 150) {
      stock_charger_control->fault_code = 0xf;
    }
  }
  else {
    *DAT_0801a238 = 0;
  }
  feedback_phase = charge_feedback_phase;
  if (feedback_phase == '\0') {
    if (*charger_runtime == -0x56) {
      *DAT_0801a240 = 500;
    }
    else {
      *DAT_0801a240 =
           (uint)((charger_power_budget_mw - *(int *)(charger_runtime + 0x58)) * 1000) /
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
          charge_feedback_phase = '\x01';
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
        charge_feedback_phase = '\x01';
      }
    }
    else if (DAT_0801a250[1] != 0) {
      DAT_0801a250[1] = DAT_0801a250[1] - 1;
    }
    pbVar5 = DAT_0801a25c;
    if (((*charge_pack_voltage_ceiling_mv_ptr_0801a254 < *(ushort *)(charger_runtime + 0x30)) ||
        (*(short *)(charger_runtime + 0x54) == (int16_t)*stock_output_pwm_compare_limit)) && (*(ushort *)(charger_runtime + 0x34) < 50)) {
      bVar1 = *DAT_0801a25c;
      *DAT_0801a25c = *DAT_0801a25c + 1;
      if (2 < bVar1) {
        charge_feedback_phase = '\x02';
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
        if ((uVar7 + 10 < (uint)uVar3) && (*charge_current_request_ma_ptr_0801a248 > 150)) {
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
        if ((uVar7 + 5 < (uint)uVar3) && (*charge_current_request_ma_ptr_0801a248 > 150)) {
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
           (uint)((charger_power_budget_mw - *(int *)(charger_runtime + 0x58)) * 1000) /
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
          if ((byte)(feedback_phase + 1U) > 50) {
            charger_runtime[0x56] = '\0';
            return 1;
          }
        }
        else if ((iVar6 == 2) &&
                (bVar1 = *DAT_0801a264, *DAT_0801a264 = *DAT_0801a264 + 1, bVar1 > 50)) {
          charger_runtime[0x56] = '\0';
          *pbVar5 = 0;
          charge_feedback_phase = '\x05';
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
              ((uint)(*(int *)(charger_runtime + 0x40) - *DAT_0801a270) >= 60)) ||
             ((charger_runtime[0x4a] == '\0' && ((uint)(*(int *)(charger_runtime + 0x40) - *DAT_0801a270) >= 60))))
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
        charge_feedback_phase = '\0';
        *charge_current_request_ma_ptr_0801a248 = (ushort)uVar7;
      }
    }
    else if (*DAT_0801a274 != 0) {
      *DAT_0801a274 = *DAT_0801a274 - 1;
    }
    pbVar5 = DAT_0801a25c;
    if (((*charge_pack_voltage_ceiling_mv_ptr_0801a254 < *(ushort *)(charger_runtime + 0x30)) ||
        (*(short *)(charger_runtime + 0x54) == (int16_t)*stock_output_pwm_compare_limit)) && (*(ushort *)(charger_runtime + 0x34) < 50)) {
      bVar1 = *DAT_0801a25c;
      *DAT_0801a25c = *DAT_0801a25c + 1;
      if (2 < bVar1) {
        charge_feedback_phase = 2;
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
    if (*(ushort *)(DAT_0801a378 + 0x34) > 50) {
      charge_feedback_phase = 0;
    }
    pbVar5 = DAT_0801a36c;
    bVar1 = *DAT_0801a36c;
    *DAT_0801a36c = bVar1 + 1;
    if ((byte)(bVar1 + 1) > 50) {
      *pbVar5 = 0;
      if (*charger_runtime == '\x01') {
        stock_charger_control->fault_code = CHARGER_FAULT_CONNECTION_BREAK;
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
      if ((byte)(feedback_phase + 1U) > 50) {
        *DAT_0801a380 = 0;
        charger_runtime[0x56] = '\0';
        return 1;
      }
    }
    else if (iVar6 == 0) {
      bVar1 = *DAT_0801a380;
      *DAT_0801a380 = bVar1 + 1;
      if ((byte)(bVar1 + 1) > 50) {
        charger_runtime[0x56] = '\0';
        *pbVar5 = 0;
        *DAT_0801a374 = 0x96;
        charge_feedback_phase = 1;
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
       (*(ushort *)(param_2 + 0x3e) + 30 < (uint)*(ushort *)(param_1 + 0x2c))) {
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
    if (((int)(*(ushort *)(param_1 + 0x30) - 2000) < (int)(uint)stock_charger_input_status->input_voltage_mv) &&
       ((uint)stock_charger_input_status->input_voltage_mv < *(ushort *)(param_1 + 0x30) + 2000)) {
      return 1;
    }
  }
  return 0;
}

/* 0x0801A454 - Compare pack or cell voltage with the storage target and choose the charge or discharge path. */
void step_lithium_storage_task(void)

{
  undefined2 uVar1;
  int iVar3;
  undefined8 uVar4;
  undefined8 uVar5;

  if (STOCK_LITHIUM_STORAGE_TIMER_STARTED == '\0') {
    STOCK_LITHIUM_STORAGE_TIMER_STARTED = '\x01';
    lithium_storage_started_ms = HAL_GetTick();
  }
  else {
    const int32_t storage_settling_ms = elapsed_hal_ticks(lithium_storage_started_ms);
    if (storage_settling_ms > 250) {
      if (*DAT_0801a5dc == '\0') {
        if (DAT_0801a5dc[0x4a] == '\0') {
          if (*(ushort *)(DAT_0801a5dc + 0x4e) <= 4200) {
            uVar4 = uint32_to_float64(*(undefined2 *)(DAT_0801a5dc + 0x4e));
            int32_to_float32(4200 - (uint)*(ushort *)(DAT_0801a5dc + 0x4e));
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
            int32_to_float32(*(ushort *)(DAT_0801a5dc + 0x4e) - 4200);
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
  charge_feedback_phase = 0;
  iVar1 = DAT_0801a684;
  *(undefined1 *)(DAT_0801a684 + 4) = 2;
  *(undefined1 *)(iVar1 + 1) = 0;
  start_output_pwm_channels();
  HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
  *DAT_0801a698 = 10;
  return;
}

/* 0x0801A69C - Dispatch lithium Balance CHG, Charge, Storage, Discharge and the separate mode-6 sequence. */
void dispatch_lithium_task_mode(void)

{
  char *pcVar1;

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
      if ((int)((uint)*(ushort *)(DAT_0801a870 + 0x3e) * (uint)(byte)DAT_0801a870[3] + -50) <
          (int)(uint)*(ushort *)(DAT_0801a874 + 0x30)) {
        *DAT_0801a878 = '\x02';
        *(undefined2 *)(DAT_0801a870 + 0x3e) =
             *(undefined2 *)(DAT_0801a870 + (uint)(byte)DAT_0801a870[2] * 4 + 0x4c);
        lithium_mode_6_settling_started_ms = HAL_GetTick();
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
        lithium_mode_6_settling_started_ms = HAL_GetTick();
        *DAT_0801a878 = '\x02';
      }
      else {
        step_lithium_charge_state_machine();
      }
    }
    else if (*DAT_0801a878 == '\x02') {
      const int32_t mode_6_settling_ms = elapsed_hal_ticks(lithium_mode_6_settling_started_ms);
      if (1000 < mode_6_settling_ms) {
        *DAT_0801a878 = '\x03';
        pcVar1 = DAT_0801a874;
        pcVar1[0x44] = '\0';
        pcVar1[0x45] = '\0';
        pcVar1[0x46] = '\0';
        pcVar1[0x47] = '\0';
        pcVar1[0x48] = '\0';
        pcVar1[0x49] = '\0';
        *DAT_0801a880 = 0;
        stock_charger_control->fault_code = CHARGER_FAULT_NONE;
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
        stock_charger_control->fault_code = CHARGER_FAULT_NONE;
        DAT_0801a870[1] = DAT_0801a870[3];
        pcVar1 = DAT_0801a874;
        DAT_0801a874[1] = '\0';
        pcVar1[0x58] = '\0';
        pcVar1[0x59] = '\0';
        pcVar1[0x5a] = '\0';
        pcVar1[0x5b] = '\0';
        *pcVar1 = '\0';
        lithium_mode_6_settling_started_ms = HAL_GetTick();
        *DAT_0801a878 = '\x04';
        *DAT_0801a870 = 1;
      }
    }
    else if (*DAT_0801a878 == '\x04') {
      const int32_t mode_6_settling_ms = elapsed_hal_ticks(lithium_mode_6_settling_started_ms);
      if (1000 < mode_6_settling_ms) {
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

  bool bVar5;

  bVar1 = *DAT_0801d8f4;
  if (bVar1 == 5) {
    *nickel_cycle_recording_phase = '\0';
    iVar3 = step_internal_resistance_test(DAT_0801d8f4);
    if (iVar3 != 0) {
      *DAT_0801d8f4 = 6;
      nickel_repeak_relay_enabled_ms = HAL_GetTick();
      HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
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
      if ((*nickel_cycle_recording_phase != '\x01') && (*nickel_charge_cycle_number < 6)) {
        *nickel_charge_cycle_number = *nickel_charge_cycle_number + 1;
      }
      *nickel_cycle_recording_phase = '\x01';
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
          HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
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
      *nickel_cycle_recording_phase = '\0';
      const int32_t relay_settling_ms = elapsed_hal_ticks(nickel_repeak_relay_enabled_ms);
      if (400 < relay_settling_ms) {
        start_nickel_charge_output(1);
      }
      goto code_r0x0801d8f2;
    }
    if (bVar1 == 0xaa) {
      if (STOCK_SECONDARY_SETTINGS.fields.trickle_charge_current_ma < 50) {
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
    *nickel_cycle_recording_phase = '\0';
    if (charger_second_pending != '\0') {
      charger_second_pending = '\0';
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
       (uint)((charger_power_budget_mw - *(int *)(param_1 + 0x58)) * 1000) / (uint)*(ushort *)(param_1 + 0x30)
  ;
  cVar2 = charge_feedback_phase;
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
      charge_feedback_phase = '\x02';
    }
    if (charger_second_pending != '\0') {
      charger_second_pending = '\0';
      *(short *)(param_1 + 0x92) = *(short *)(param_1 + 0x92) + 1;
    }
    if (*(ushort *)(param_1 + 0x92) >= 60) {
      *(undefined2 *)(param_1 + 0x92) = 0;
      *(char *)(param_1 + 0x8c) = (char)(*(ushort *)(param_1 + 0x30) / 1500) + '\x01';
      charge_feedback_phase = '\x01';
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
      charge_feedback_phase = '\x02';
    }
    if ((uint)*(byte *)(param_1 + 0x8c) * 1800 < (uint)*(ushort *)(param_1 + 0x30)) {
      bVar3 = *DAT_0801db58;
      *DAT_0801db58 = bVar3 + 1;
      if ((byte)(bVar3 + 1) <= 100) {
        if (*DAT_0801db58 != 0) {
          *DAT_0801db58 = *DAT_0801db58 - 1;
        }
      }
      else {
        charge_feedback_phase = '\0';
        *DAT_0801db4c = 0;
      }
    }
    if (charger_second_pending != '\0') {
      charger_second_pending = '\0';
      pbVar5 = DAT_0801db54;
      uVar4 = *(undefined2 *)(param_1 + 0x30);
      bVar3 = *DAT_0801db54;
      *DAT_0801db54 = *DAT_0801db54 + 1;
      *(undefined2 *)(param_1 + 0x5c + (uint)bVar3 * 2) = uVar4;
      if (*pbVar5 >= 20) {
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
    if (((const primary_settings_record_t *)(uintptr_t)param_2)->fields.temperature_cutoff_c <=
        stock_charger_control->unknown_0e) {
      return 1;
    }
  }
  else if (cVar2 == '\x02') {
    iVar7 = service_charge_current_recovery_probe(param_1);
    if (iVar7 == 1) {
      charge_feedback_phase = '\x01';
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
  HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
  puVar1 = DAT_0801dbc0;
  *(undefined2 *)(DAT_0801dbc0 + 0x84) = *(undefined2 *)(DAT_0801dbc0 + 0x30);
  puVar2 = DAT_0801dbc0;
  DAT_0801dbc0[0x8c] = (char)(*(ushort *)(puVar1 + 0x84) / 1500) + '\x01';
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
  int iVar5;
  bool bVar6;

  bVar1 = *DAT_0801ddfc;
  if (bVar1 == 4) {
LAB_0801dd36:
    *nickel_cycle_recording_phase = '\0';
    clear_output_pwm_compares();
    if ((byte)DAT_0801de00[0x14] <= DAT_0801ddfc[0x90]) {
      *DAT_0801ddfc = 0xaa;
      return;
    }
    if (charger_second_pending != '\0') {
      charger_second_pending = '\0';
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
      *(undefined2 *)(DAT_0801de00 + 0x3e) = 1800;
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
      DAT_0801ddfc[0x8c] = (char)(*(ushort *)(pbVar2 + 0x84) / 1500) + 1;
      pbVar3[0x90] = 0;
      if (DAT_0801de00[0x15] == '\0') {
        *pbVar3 = 6;
        nickel_cycle_relay_enabled_ms = HAL_GetTick();
        HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
      }
      else {
        *(undefined2 *)(DAT_0801de00 + 0x3e) =
             *(undefined2 *)(DAT_0801de00 + (uint)(byte)DAT_0801de00[2] * 4 + 0x4c);
        start_nickel_cycle_discharge();
        pbVar2 = DAT_0801ddfc;
        *DAT_0801ddfc = 3;
        pbVar2[4] = 2;
      }
      *nickel_cycle_recording_phase = '\0';
      return;
    }
    if (bVar1 == 1) {
      if ((*nickel_cycle_recording_phase != '\x01') && (*nickel_charge_cycle_number < 6)) {
        *nickel_charge_cycle_number = *nickel_charge_cycle_number + 1;
      }
      *nickel_cycle_recording_phase = '\x01';
      *(undefined2 *)(DAT_0801de00 + 0x3e) = 1800;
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
      HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
      return;
    }
    if (bVar1 == 2) goto LAB_0801dd36;
    bVar6 = bVar1 == 3;
  }
  else {
    if (bVar1 == 6) {
      *nickel_cycle_recording_phase = '\0';
      const int32_t relay_settling_ms = elapsed_hal_ticks(nickel_cycle_relay_enabled_ms);
      if (relay_settling_ms <= 400) {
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
    if ((*nickel_cycle_recording_phase != '\x02') && (*nickel_discharge_cycle_number < 6)) {
      *nickel_discharge_cycle_number = *nickel_discharge_cycle_number + 1;
    }
    *nickel_cycle_recording_phase = '\x02';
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
    HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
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
         (uint)((charger_power_budget_mw - *(int *)(param_1 + 0x58)) * 1000) /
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
      charge_feedback_phase = 0;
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
    if ((*nickel_cycle_recording_phase != '\x02') && (*nickel_discharge_cycle_number < 6)) {
      *nickel_discharge_cycle_number = *nickel_discharge_cycle_number + 1;
    }
    *nickel_cycle_recording_phase = '\x02';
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

  bVar1 = *charger_runtime_ptr_08020700;
  if (bVar1 == 5) {
    iVar3 = step_internal_resistance_test(charger_runtime_ptr_08020700);
    if (iVar3 != 0) {
      *charger_runtime_ptr_08020700 = 6;
      lead_acid_relay_enabled_ms = HAL_GetTick(); /* Begin the post-test settling interval. */
      HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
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
    const int32_t relay_settling_ms = elapsed_hal_ticks(lead_acid_relay_enabled_ms);
    if (400 < relay_settling_ms) { /* Start regulation once more than 400 ms have elapsed. */
      initialize_battery_output_feedback(charger_runtime_ptr_08020700,battery_task_settings_ptr_08020704,1);
      pbVar2 = charger_runtime_ptr_08020700;
      charger_runtime_ptr_08020700[4] = 1;
      *pbVar2 = 1;
      pbVar2[1] = 0;
      *charge_current_request_ma_ptr_08020710 = 200;
      HAL_GPIO_WritePin(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, B6NEO_OUTPUT_ENABLE_STATE);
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
    if (bVar1 >= 100) {
      stock_charger_control->fault_code = 0xf;
    }
  }
  else {
    *DAT_08020a10 = 0;
  }
  cVar2 = charge_feedback_phase;
  if (cVar2 == '\0') {
    if (*param_1 == -0x56) {
      *DAT_08020a1c = 1000;
    }
    else {
      *DAT_08020a1c =
           (uint)((charger_power_budget_mw - *(int *)(param_1 + 0x58)) * 1000) /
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
      if (bVar1 > 30) {
        *charge_current_request_ma_ptr_08020a24 = *charge_current_request_ma_ptr_08020a24 + 1;
      }
    }
    else {
      *DAT_08020a28 = 0;
      if ((uVar8 + 10 < (uint)uVar3) && (100 < *charge_current_request_ma_ptr_08020a24)) {
        *charge_current_request_ma_ptr_08020a24 = *charge_current_request_ma_ptr_08020a24 - 0x14;
      }
    }
    if (*DAT_08020a2c + 20 < (uint)*(ushort *)(param_1 + 0x30)) {
      bVar1 = *DAT_08020a30;
      *DAT_08020a30 = *DAT_08020a30 + 1;
      if (5 < bVar1) {
        charge_feedback_phase = '\x01';
      }
    }
    else if (*DAT_08020a30 != 0) {
      *DAT_08020a30 = *DAT_08020a30 - 1;
    }
    pbVar6 = DAT_08020a34;
    if ((*DAT_08020a2c + 50 < (uint)*(ushort *)(param_1 + 0x30)) &&
       (*(ushort *)(param_1 + 0x34) < 50)) {
      bVar1 = *DAT_08020a34;
      *DAT_08020a34 = *DAT_08020a34 + 1;
      if (2 < bVar1) {
        charge_feedback_phase = '\x02';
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
      if (bVar1 > 20) {
        *charge_current_request_ma_ptr_08020a24 = *charge_current_request_ma_ptr_08020a24 + 1;
      }
    }
    else {
      *DAT_08020a28 = 0;
      if ((uVar3 + 10 < (uint)uVar4) && (*charge_current_request_ma_ptr_08020a24 > 150)) {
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
          if ((byte)(cVar2 + 1U) > 50) {
            param_1[0x56] = '\0';
            return 1;
          }
        }
        if (*DAT_08020a38 == '\0') {
          *DAT_08020a40 = *(int *)(DAT_08020a3c + 0x40);
          *DAT_08020a38 = '\x01';
        }
        if ((uint)(*(int *)(param_1 + 0x40) - *DAT_08020a40) >= 180) {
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
         (uint)((charger_power_budget_mw - *(int *)(param_1 + 0x58)) * 1000) /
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
        charge_feedback_phase = '\0';
        *charge_current_request_ma_ptr_08020a24 = uVar3;
      }
    }
    else if (*DAT_08020a44 != 0) {
      *DAT_08020a44 = *DAT_08020a44 - 1;
    }
    pbVar6 = DAT_08020a34;
    if (((*DAT_08020a2c < *(ushort *)(param_1 + 0x30)) ||
        (*(short *)(param_1 + 0x54) == (int16_t)*stock_output_pwm_compare_limit)) && (*(ushort *)(param_1 + 0x34) < 50)) {
      bVar1 = *DAT_08020a34;
      *DAT_08020a34 = *DAT_08020a34 + 1;
      if (10 < bVar1) {
        charge_feedback_phase = '\x02';
        *pbVar6 = 0;
      }
    }
    else if (*DAT_08020a34 != 0) {
      *DAT_08020a34 = *DAT_08020a34 - 1;
    }
  }
  else if ((cVar2 == '\x02') && (iVar7 = service_charge_current_recovery_probe(param_1), iVar7 == 1)) {
    charge_feedback_phase = '\0';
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
  primary_settings_record_t *const settings = &STOCK_PRIMARY_SETTINGS;
  if (charger_power_budget_mw < 30000) {
    STOCK_DC_OUTPUT_VOLTAGE_LIMIT_MV = charger_power_budget_mw / 100 * 100;
  }
  else {
    STOCK_DC_OUTPUT_VOLTAGE_LIMIT_MV = 27000;
  }

  if (settings->fields.dc_output_voltage_mv > STOCK_DC_OUTPUT_VOLTAGE_LIMIT_MV) {
    settings->fields.dc_output_voltage_mv = (uint16_t)STOCK_DC_OUTPUT_VOLTAGE_LIMIT_MV;
  }
  if (settings->fields.dc_output_voltage_mv < 5000) {
    settings->fields.dc_output_voltage_mv = 5000;
  }

  STOCK_DC_OUTPUT_CURRENT_LIMIT_MA =
      (int)((((uint64_t)(charger_power_budget_mw * 1000) / settings->fields.dc_output_voltage_mv) / 100) * 100) - 100;
  if (STOCK_DC_OUTPUT_CURRENT_LIMIT_MA < 1000) {
    STOCK_DC_OUTPUT_CURRENT_LIMIT_MA = 1000;
  }
  if (STOCK_DC_OUTPUT_CURRENT_LIMIT_MA > 10000) {
    STOCK_DC_OUTPUT_CURRENT_LIMIT_MA = 10000;
  }
  if (settings->fields.dc_output_current_ma > STOCK_DC_OUTPUT_CURRENT_LIMIT_MA) {
    settings->fields.task_charge_current_ma = (uint16_t)STOCK_DC_OUTPUT_CURRENT_LIMIT_MA;
    settings->fields.dc_output_current_ma = settings->fields.task_charge_current_ma;
  }
}

void load_battery_task_voltage_target(int param_1,int param_2,int param_3,int param_4)

{
  char cVar1;
  int iVar2;
  uint16_t *target_mv;
  uint uVar4;

  uVar4 = (uint)*(byte *)(param_1 + 2);
  cVar1 = *(char *)(param_1 + 0xb);
  target_mv = (uint16_t *)(param_1 + 0x3e);
  iVar2 = is_battery_discharge_task_selected();
  if (param_4 == 1) {
    iVar2 = param_3;
  }
  switch(uVar4) {
  case 0:
    if (cVar1 == '\x02') {
      *target_mv = *(undefined2 *)(DAT_08023c40 + 0x7e + (uint)*(byte *)(DAT_08023c40 + 2) * 2);
    }
    else if (cVar1 == '\x03') {
      *target_mv = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    else {
      *target_mv = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    if ((param_4 == 1) && (param_2 == 1)) {
      if (iVar2 == 1) {
        *target_mv = 3300;
      }
      else {
        *target_mv = 4200;
      }
    }
    break;
  case 1:
    if (cVar1 == '\x02') {
      *target_mv = *(undefined2 *)(DAT_08023c40 + 0x7e + (uint)*(byte *)(DAT_08023c40 + 2) * 2);
    }
    else if (cVar1 == '\x03') {
      *target_mv = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    else {
      *target_mv = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    if ((param_4 == 1) && (param_2 == 1)) {
      if (iVar2 == 1) {
        *target_mv = 3200;
      }
      else {
        *target_mv = 4100;
      }
    }
    break;
  case 2:
    if (cVar1 == '\x02') {
      *target_mv = *(undefined2 *)(DAT_08023c40 + 0x7e + (uint)*(byte *)(DAT_08023c40 + 2) * 2);
    }
    else if (cVar1 == '\x03') {
      *target_mv = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    else {
      *target_mv = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    if ((param_4 == 1) && (param_2 == 1)) {
      if (iVar2 == 1) {
        *target_mv = 2900;
      }
      else {
        *target_mv = 3650;
      }
    }
    break;
  case 3:
    if (cVar1 == '\x02') {
      *target_mv = *(undefined2 *)(DAT_08023c40 + 0x7e + (uint)*(byte *)(DAT_08023c40 + 2) * 2);
    }
    else if (cVar1 == '\x03') {
      *target_mv = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    else {
      *target_mv = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    if ((param_4 == 1) && (param_2 == 1)) {
      if (iVar2 == 1) {
        *target_mv = 3400;
      }
      else {
        *target_mv = 4350;
      }
    }
    break;
  case 4:
  case 5:
    if (cVar1 == '\x04') {
      *target_mv = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    else {
      *target_mv = 1800;
    }
    *(undefined1 *)(param_1 + 0x18) = 5;
    break;
  case 6:
    if (cVar1 == '\0') {
      *target_mv = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    else if (cVar1 == '\x03') {
      *target_mv = *(undefined2 *)(param_1 + 0x4a + uVar4 * 4 + iVar2 * 2);
    }
    else {
      *target_mv = 2450;
    }
  }
  return;
}

/* Nickel chemistry with a charge/discharge cycle task mode (2 or 3). */
bool is_nickel_cycle_task_selected(void)
{
  const uint8_t task_mode = STOCK_PRIMARY_SETTINGS.fields.task.task_mode;
  return is_nickel_chemistry_selected() &&
      (task_mode == NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE ||
       task_mode == NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE);
}

/* Nickel chemistry with the Re-Peak task mode (1). */
bool is_nickel_repeak_task_selected(void)
{
  const uint8_t task_mode = STOCK_PRIMARY_SETTINGS.fields.task.task_mode;
  return is_nickel_chemistry_selected() && task_mode == NICKEL_TASK_REPEAK;
}

/* Recognize the Discharge mode index for each chemistry family. */
bool is_battery_discharge_task_selected(void)
{
  const battery_task_settings_prefix_t *task = &STOCK_PRIMARY_SETTINGS.fields.task;
  const battery_chemistry_t chemistry = task->chemistry;
  const uint8_t task_mode = task->task_mode;

  if (chemistry <= BATTERY_CHEMISTRY_LIHV) {
    return task_mode == LITHIUM_TASK_DISCHARGE;
  }
  if (chemistry <= BATTERY_CHEMISTRY_NICD) {
    return task_mode == NICKEL_TASK_DISCHARGE;
  }
  return chemistry == BATTERY_CHEMISTRY_LEAD_ACID && task_mode == LEAD_ACID_TASK_DISCHARGE;
}

/* The stock Battery Type indices 4 and 5 are NiMH and NiCd. */
bool is_nickel_chemistry_selected(void)
{
  const battery_chemistry_t chemistry = STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
  return chemistry == BATTERY_CHEMISTRY_NIMH || chemistry == BATTERY_CHEMISTRY_NICD;
}

void reset_battery_task_cycle_history(void)
{
  *holding_output_pwm_seeded = 0;
  *nickel_cycle_recording_phase = 0;
  *nickel_charge_cycle_number = 0;
  *nickel_discharge_cycle_number = 0;
  for (unsigned i = 0; i < NICKEL_CYCLE_HISTORY_LENGTH; ++i) {
    stock_nickel_cycle_history->charge_capacity_mah[i] = 0;
    stock_nickel_cycle_history->discharge_capacity_mah[i] = 0;
    stock_nickel_cycle_history->charge_seconds[i] = 0;
    stock_nickel_cycle_history->discharge_seconds[i] = 0;
  }
}
