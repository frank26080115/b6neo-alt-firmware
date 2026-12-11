/* Exercise pack qualification, startup and bleed selection from production C. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "b6neo_types.h"

#define B6NEO_DEBUG 0
enum {
    CHARGER_FAULT_NONE = 0, CHARGER_FAULT_CONNECTION_BREAK = 3, CHARGER_FAULT_CELL_COUNT = 4,
    CHARGER_FAULT_BATTERY_TYPE = 5, CHARGER_FAULT_ALREADY_CHARGED = 12, CHARGER_FAULT_BALANCE_CONNECTION = 16,
    CHARGER_FAULT_CELL_VOLTAGE_SPREAD = 18, CHARGER_FAULT_ADC_ACQUISITION = 31,
    CHARGER_FAULT_CALIBRATION_INVALID = 44,
    CHARGER_OUTPUT_IDLE = 0, CHARGER_OUTPUT_CHARGE = 1, CHARGER_OUTPUT_DISCHARGE = 2,
    CHARGER_OUTPUT_DC_POWER = 3, CHARGER_OUTPUT_RESISTANCE_TEST = 5,
    CHARGER_TASK_STATUS_IDLE = 0, CHARGER_TASK_STATUS_COMPLETE = 0xAA,
    BATTERY_TASK_PHASE_PREPARE = 0, BATTERY_TASK_PHASE_REGULATE_CHARGE = 1, BATTERY_TASK_PHASE_COMPLETE = 0xAA,
    BATTERY_TASK_PHASE_STOPPED = 0xFE, DISCHARGE_KILL_PACK_PRESENT_MINIMUM_MV = 300,
    BALANCE_MODE_OFF = 0, BALANCE_MODE_EQUALIZE = 1, BALANCE_MODE_ABOVE_TARGET = 2,
    BALANCE_MODE_OFF_4 = 4, BALANCE_MODE_SCAN_CELL = 5,
};

typedef unsigned charger_fault_code_t;
typedef struct {
    uint8_t output_mode, task_state, task_status, detected_series_cells, balance_connected_at_start;
    uint8_t balance_connected, balance_mode, balance_cell_mask, balance_pwm_threshold_percent;
    uint16_t output_voltage_mv, cell_voltage_sum_mv, cell_resistance_mohm[6], pack_resistance_mohm;
    uint16_t charge_capacity_mah, discharge_capacity_mah, displayed_capacity_mah;
    uint16_t nickel_cell_count_estimate;
    uint32_t temperature_power_derating_mw;
    struct { uint16_t min_mv, max_mv, measured_mv[6]; } cells;
} charger_runtime_measurements_t;
typedef struct {
    struct {
        battery_task_settings_prefix_t task;
        uint8_t skip_balanced_startup_full_check;
        uint16_t task_cell_target_mv, task_discharge_current_ma, task_charge_current_ma;
        uint16_t discharge_current_by_chemistry_ma[7], charge_current_by_chemistry_ma[7];
    } fields;
} primary_settings_record_t;
static struct task_fault_counters {
    uint8_t balance_sum_vs_output, cell_voltage_spread, configured_cell_count_change;
    uint8_t detected_balance_count_mismatch, nickel_cell_voltage_range, pack_voltage_or_disconnect;
    uint8_t pack_voltage_out_of_range, unexpected_balance_tap;
} task_fault_samples;
static primary_settings_record_t STOCK_PRIMARY_SETTINGS;
static charger_runtime_measurements_t charger_runtime_state;
static struct { uint16_t input_voltage_mv; uint8_t fault_code; } charger_input_state = {20000, 0};
static struct { uint16_t contract_voltage_mv, contract_current_ma; } usb_pd_input_status = {20000, 3250};
static struct {
    uint32_t balance_power_adjustment_uw;
    float balance_capacity_remainder_ma_seconds, capacity_remainder_ma_seconds;
} charger_session_totals;
static uint8_t balance_pwm_phase, balance_scan_step, balance_requested_cell_mask, balance_output_cell_mask;
static uint8_t skip_balance_cell_scan, bleed_pins;
static uint32_t balance_power_sum_uw, irq_mask;
static uint16_t balance_connection_mismatch_ticks, input_supply_baseline_mv;
static uint16_t active_pd_contract_voltage_mv, active_pd_contract_current_ma;
static bool pb5, drop_taps_during_start;
static bool settings_save_pending, factory_settings_reset_pending, fault_during_settings_save;
static bool disconnect_main_lead_during_save;
static unsigned settings_saves;
static bool charger_fault_is_active(void) { return charger_input_state.fault_code != CHARGER_FAULT_NONE; }
static void service_pending_settings(void)
{
    assert(STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_INACTIVE && !pb5);
    assert(settings_save_pending && irq_mask == 0);
    settings_save_pending = false;
    ++settings_saves;
    if (fault_during_settings_save) charger_input_state.fault_code = CHARGER_FAULT_CONNECTION_BREAK;
    if (disconnect_main_lead_during_save) charger_runtime_state.output_voltage_mv = 0;
}
static bool calibration_valid = true;
static bool calibration_data_is_usable(void) { return calibration_valid; }
static bool is_zero_volt_discharge_kill(const primary_settings_record_t *settings) { (void)settings; return false; }
static bool adc_scan_is_ready(void) { return true; }
static void check_reversed_output_polarity_before_start(void) {}
static void request_repeating_buzzer_alert(void) {}
static void request_three_tone_sequence(void) {}
static void reset_session_elapsed_counters(void) {}
static bool is_dc_power_mode(void) { return false; }
static bool is_nickel_chemistry_selected(void) { return false; }
static bool usb_pd_reports_input_ready(void)
{
    if (drop_taps_during_start) {
        for (unsigned cell = 0; cell < 6; ++cell) charger_runtime_state.cells.measured_mv[cell] = 0;
    }
    return true;
}
static uint32_t __get_PRIMASK(void) { return irq_mask; }
static void __disable_irq(void) { irq_mask = 1; }
static void __set_PRIMASK(uint32_t saved) { irq_mask = saved; }
static void set_charger_fault(volatile uint8_t *slot, uint8_t code) { *slot = code; }
static void debug_capture_fault(unsigned code) { assert(code); }
static void disable_pb5_and_clear_output_pwm(void) { pb5 = false; }
static void set_balance_discharge_mask(uint8_t mask) { bleed_pins = mask; }

#include "production.h"

static void qualify_pack(void)
{
    charger_runtime_measurements_t *runtime = &charger_runtime_state;
    detect_balance_connector_cells(runtime, &STOCK_PRIMARY_SETTINGS);
    update_cell_voltage_extrema_and_sum(runtime);
}

static void setup_pack(void)
{
    charger_runtime_state = (charger_runtime_measurements_t){0};
    task_fault_samples = (struct task_fault_counters){0};
    STOCK_PRIMARY_SETTINGS = (primary_settings_record_t){0};
    STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv = 4200;
    STOCK_PRIMARY_SETTINGS.fields.task.task_mode = LITHIUM_TASK_BALANCE_CHARGE;
    STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells = 6;
    STOCK_PRIMARY_SETTINGS.fields.charge_current_by_chemistry_ma[0] = 500;
    for (unsigned i = 0; i < 6; ++i) charger_runtime_state.cells.measured_mv[i] = 3840;
    charger_runtime_state.output_voltage_mv = 6 * 3840;
    balance_connection_mismatch_ticks = 0;
    balance_pwm_phase = balance_scan_step = balance_requested_cell_mask = balance_output_cell_mask = bleed_pins = 0;
    pb5 = false;
    qualify_pack();
    assert(charger_runtime_state.detected_series_cells == 6);
}

static void short_cell(unsigned index)
{
    uint16_t *cell = &charger_runtime_state.cells.measured_mv[index];
    charger_runtime_state.output_voltage_mv -= *cell - 50;
    *cell = 50;
    qualify_pack();
}

static void test_running_collapse(unsigned index)
{
    setup_pack();
    uint8_t fault = 0;
    assert(try_start_battery_task(&fault, &charger_runtime_state, &STOCK_PRIMARY_SETTINGS, false));
    charger_runtime_state.output_mode = CHARGER_OUTPUT_CHARGE;
    charger_runtime_state.task_state = BATTERY_TASK_PHASE_REGULATE_CHARGE;
    charger_runtime_state.balance_connected_at_start = true;
    pb5 = true;
    short_cell(index);
    assert(charger_runtime_state.detected_series_cells == index);
    for (unsigned tick = 1; tick <= 1002; ++tick) {
        fault = check_balance_connection_during_task(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
        assert(tick == 1002 || (fault == 0 && pb5));
    }
    assert(fault == CHARGER_FAULT_BALANCE_CONNECTION && !pb5);
    printf("PASS collapse of cell %u during 6S charge requests shutdown\n", index + 1);
}

static bool test_startup_collapse(unsigned index)
{
    setup_pack();
    short_cell(index);
    assert(STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells == 6);
    uint8_t fault = 0;
    bool accepted = try_start_battery_task(&fault, &charger_runtime_state, &STOCK_PRIMARY_SETTINGS, false);
    if (accepted || fault == 0 || STOCK_PRIMARY_SETTINGS.fields.task.active_mode != BATTERY_TASK_INACTIVE) {
        fprintf(stderr, "FAIL startup accepted shorted cell %u and armed the task as %uS (fault %u)\n",
                index + 1, STOCK_PRIMARY_SETTINGS.fields.task.configured_series_cells, fault);
        return false;
    }
    printf("PASS startup rejects collapse of cell %u (fault %u)\n", index + 1, fault);
    return true;
}

static void test_confirmed_count_requires_matching_taps(void)
{
    /* An explicit Yes is allowed to substitute the count before validation. */
    setup_pack();
    short_cell(5);
    STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells = 5;
    uint8_t fault = 0;
    assert(try_start_battery_task(&fault, &charger_runtime_state, &STOCK_PRIMARY_SETTINGS, true));
    assert(STOCK_PRIMARY_SETTINGS.fields.task.configured_series_cells == 5 && !pb5);

    setup_pack();
    STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells = 5;
    fault = 0;
    assert(!try_start_battery_task(&fault, &charger_runtime_state, &STOCK_PRIMARY_SETTINGS, true));
    assert(fault == CHARGER_FAULT_CELL_COUNT && !STOCK_PRIMARY_SETTINGS.fields.task.active_mode);

    setup_pack();
    for (unsigned cell = 0; cell < 6; ++cell) charger_runtime_state.cells.measured_mv[cell] = 0;
    STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells = 5;
    fault = 0;
    assert(!try_start_battery_task(&fault, &charger_runtime_state, &STOCK_PRIMARY_SETTINGS, true));
    assert(fault == CHARGER_FAULT_CELL_COUNT && !STOCK_PRIMARY_SETTINGS.fields.task.active_mode);

    setup_pack();
    short_cell(5);
    STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells = 5;
    drop_taps_during_start = true;
    fault = 0;
    assert(!try_start_battery_task(&fault, &charger_runtime_state, &STOCK_PRIMARY_SETTINGS, true));
    assert(fault == CHARGER_FAULT_CELL_COUNT && !STOCK_PRIMARY_SETTINGS.fields.task.active_mode);
    drop_taps_during_start = false;
    puts("PASS confirmed count requires the same detected taps before arming");
}

static void test_high_cell_bleed(void)
{
    setup_pack();
    charger_runtime_state.cells.measured_mv[2] = 4240;
    charger_runtime_state.output_voltage_mv += 400;
    qualify_pack();
    charger_runtime_state.balance_mode = BALANCE_MODE_EQUALIZE;
    charger_runtime_state.balance_pwm_threshold_percent = 50;
    uint8_t high_bits = 0;
    for (unsigned tick = 0; tick < 200; ++tick) {
        service_balance_discharge_pwm();
        high_bits |= bleed_pins;
    }
    assert(high_bits == (1u << 2));
    puts("PASS only the high cell's balance output asserts across two PWM periods");
}

static void test_invalid_calibration_blocks_start(void)
{
    setup_pack();
    calibration_valid = false;
    uint8_t fault = 0;
    assert(!try_start_battery_task(&fault, &charger_runtime_state, &STOCK_PRIMARY_SETTINGS, false));
    assert(fault == CHARGER_FAULT_CALIBRATION_INVALID && !STOCK_PRIMARY_SETTINGS.fields.task.active_mode && !pb5);
    calibration_valid = true;
    puts("PASS invalid calibration prevents an otherwise valid pack from arming");
}

static void test_settings_saved_before_start(void)
{
    setup_pack();
    const unsigned before = settings_saves;
    uint8_t fault = 0;
    assert(try_start_battery_task(&fault, &charger_runtime_state, &STOCK_PRIMARY_SETTINGS, false));
    assert(settings_saves == before + 1 && STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE);

    setup_pack();
    fault_during_settings_save = true;
    assert(!try_start_battery_task(&fault, &charger_runtime_state, &STOCK_PRIMARY_SETTINGS, false));
    assert(settings_saves == before + 2 && !STOCK_PRIMARY_SETTINGS.fields.task.active_mode && !pb5);
    charger_input_state.fault_code = CHARGER_FAULT_NONE;
    fault_during_settings_save = false;

    setup_pack();
    disconnect_main_lead_during_save = true;
    fault = 0;
    assert(!try_start_battery_task(&fault, &charger_runtime_state, &STOCK_PRIMARY_SETTINGS, false));
    assert(settings_saves == before + 3 && fault != CHARGER_FAULT_NONE);
    assert(charger_runtime_state.detected_series_cells == 6 && !STOCK_PRIMARY_SETTINGS.fields.task.active_mode && !pb5);
    disconnect_main_lead_during_save = false;
    puts("PASS startup catches both a latched fault and main-lead loss during the settings save");
}

int main(void)
{
    test_running_collapse(0);
    test_running_collapse(5);
    test_high_cell_bleed();
    bool cell1 = test_startup_collapse(0);
    bool cell6 = test_startup_collapse(5);
    test_confirmed_count_requires_matching_taps();
    test_invalid_calibration_blocks_start();
    test_settings_saved_before_start();
    return !(cell1 && cell6);
}
