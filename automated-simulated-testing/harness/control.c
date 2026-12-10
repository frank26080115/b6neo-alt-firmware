/* Native harness for timing and power transitions around the actual SysTick handler. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "b6neo_consts.h"

#define B6NEO_DEBUG 0
enum {
    BATTERY_TASK_INACTIVE, BATTERY_TASK_ACTIVE,
    CHARGER_OUTPUT_IDLE = 0, CHARGER_OUTPUT_CHARGE = 1, CHARGER_OUTPUT_DISCHARGE = 2,
    CHARGER_OUTPUT_DC_POWER = 3,
    BATTERY_TASK_PHASE_PREPARE = 0, DC_POWER_REGULATED = 0, DC_POWER_SMOKE_STOPPER = 1,
    BATTERY_TASK_PHASE_REGULATE_CHARGE = 1, BATTERY_TASK_PHASE_COMPLETE = 0xAA, BATTERY_TASK_PHASE_STOPPED = 0xFE,
    CHARGER_FAULT_NONE = 0, CHARGER_FAULT_OUTPUT_OVERLOAD = 10,
    CHARGER_FAULT_OUTLET_OVERLOAD = 15, CHARGER_FAULT_CONNECTION_BREAK = 3,
    CHARGER_FAULT_ADC_ACQUISITION = 31, CHARGER_FAULT_NO_AVAILABLE_POWER = 32,
    CHARGER_FAULT_TEMPERATURE_SENSOR = 35, CHARGER_FAULT_ADC2_TIMEOUT = 36,
    FAULT_SNAPSHOT_NONE = 0, FAULT_SNAPSHOT_FAST_OUTPUT_OVERVOLTAGE = 1,
    ADC1_RESULT_THERMISTOR, ADC_CAL_OUTPUT_VOLTAGE_GAIN, THERMISTOR_MAX_VALID_ADC_COUNT = 4090,
    INPUT_POWER_RESERVE_MW = 2000, DC_INPUT_CURRENT_LIMIT_MA = 12000,
    DC_POWER_BUDGET_CEILING_MW = 200000, USB_PD_POWER_BUDGET_CEILING_MW = 100000,
    BALANCE_MODE_OFF = 0, BALANCE_MODE_EQUALIZE = 1,
    OUTPUT_FEEDBACK_CURRENT_CONTROL = 0, OUTPUT_FEEDBACK_VOLTAGE_LIMIT, OUTPUT_FEEDBACK_RECOVERY_PROBE,
    OUTPUT_FEEDBACK_WAIT_FOR_CELL_SPREAD,
    BATTERY_CONDITION_CHARGE = 0, BATTERY_CUTOFF_PENDING = 0, BATTERY_CUTOFF_REACHED = 1,
    BATTERY_CUTOFF_WAIT_FOR_CELL_SPREAD = 2, NICKEL_VOLTAGE_SAMPLE_COUNT = 20,
};

typedef unsigned charger_fault_code_t;
typedef unsigned output_feedback_phase_t;
typedef unsigned battery_condition_direction_t;
typedef unsigned battery_cutoff_result_t;
typedef struct {
    uint8_t output_mode, task_state, balance_mode;
    uint32_t temperature_power_derating_mw;
    uint32_t elapsed_seconds;
    struct { uint16_t min_mv, max_mv; } cells;
    uint16_t charge_current_ma, output_voltage_mv, nickel_rest_elapsed_seconds, nickel_qualification_count;
    uint16_t termination_current_ma, output_pwm_compare;
    uint8_t balance_connected, charge_termination_sample_count;
    uint8_t nickel_cell_count_estimate;
    uint16_t nickel_average_voltage_mv, nickel_peak_voltage_mv, nickel_voltage_samples_mv[NICKEL_VOLTAGE_SAMPLE_COUNT];
} charger_runtime_measurements_t;
typedef struct {
    struct {
        struct { uint8_t active_mode, chemistry, configured_series_cells; } task;
        uint16_t task_charge_current_ma, temperature_cutoff_c, task_cell_target_mv, condition_mv_by_chemistry[7][2];
    } fields;
} primary_settings_record_t;

static primary_settings_record_t STOCK_PRIMARY_SETTINGS;
static struct { struct { uint16_t input_cutoff_mv, input_power_limit_w; } fields; } STOCK_SECONDARY_SETTINGS;
static charger_runtime_measurements_t charger_runtime_state;
static struct { uint16_t input_voltage_mv; uint8_t fault_code; } charger_input_state;
static struct { uint16_t board_temperature_tenths_c; uint8_t fault_code; } charger_control_state;
static struct { uint16_t contract_voltage_mv, contract_current_ma; } usb_pd_input_status;
static struct { uint16_t adc_count, voltage_mv; uint8_t overvoltage_samples; } fast_output_voltage_guard;
static struct { uint8_t kind; uint16_t reading, limit; } fault_snapshot;
static struct { uint16_t current_ma, pack_voltage_ceiling_mv; } charger_output_request;
static struct { uint16_t compare_limit_ticks; } output_pwm_state = {1409};
static struct {
    uint8_t above_target_cell_samples, above_target_pack_samples, at_output_limit_samples, cell_overvoltage_samples;
    uint8_t current_above_limit_samples, current_request_ramp_samples, idle_current_samples, low_current_timing;
    uint8_t pack_overvoltage_samples, recheck_voltage_after_probe;
    uint32_t low_current_started_s;
} lithium_regulation;
static struct {
    uint8_t above_target_pack_samples, at_output_limit_samples, current_above_limit_samples;
    uint8_t current_request_ramp_samples, low_current_timing, pack_overvoltage_samples;
    uint32_t low_current_started_s;
} lead_acid_regulation;
static struct { uint8_t voltage_rise_samples, peak_sample_index, high_cell_voltage_samples, current_request_ramp_samples; }
    nickel_regulation;
static uint16_t active_pd_contract_voltage_mv, active_pd_contract_current_ma, adc2_mv, voltage_rise_baseline_mv;
static uint32_t tick, low_current_started_ms, charger_power_budget_mw, usb_pd_contract_power_mw, irq_mask;
static uint8_t dc_power_session_mode, balance_output_cell_mask, lvgl_tick_divider, charger_second_pending;
static unsigned capture_count, ccr1, ccr2, bleed, regulation_calls, charge_current_limit_ma;
static bool pb5, temperature_sensor_fault_latched, pd_ready;
static output_feedback_phase_t charge_feedback_phase;

static uint8_t stop_charger_output_and_clear_mode(void);
static uint32_t available_output_power_mw(uint32_t budget_mw, const charger_runtime_measurements_t *runtime);
static uint32_t active_task_power_budget_mw(const charger_runtime_measurements_t *runtime);
static bool task_uses_input_power(const charger_runtime_measurements_t *runtime);
static bool can_continue_on_pd_fallback(uint16_t input_mv);

static uint32_t HAL_GetTick(void) { return tick; }
static int32_t elapsed_hal_ticks(uint32_t start) { return HAL_GetTick() - start; }
static uint32_t __get_PRIMASK(void) { return irq_mask; }
static void __disable_irq(void) { irq_mask = 1; }
static void __set_PRIMASK(uint32_t saved) { irq_mask = saved; }
static void lv_tick_inc(unsigned ms) { (void)ms; }
static bool adc_scan_is_ready(void) { return true; }
static bool service_adc2_watchdog(void) { return true; }
static bool service_adc_scan_watchdog(void) { return true; }
static void service_buzzer(void) {}
static void dispatch_charger_systick_services(void) {}
static void clear_session_measurements_on_fault(void) {}
static bool service_boot_output_self_tests(uint16_t sample) { (void)sample; return false; }
static void service_dc_power_output_5ms(charger_runtime_measurements_t *runtime, primary_settings_record_t *settings)
{ (void)runtime; (void)settings; }
static void service_battery_task_control(void) { ++regulation_calls; }
static int service_charge_current_recovery_probe(charger_runtime_measurements_t *runtime)
{ (void)runtime; return 0; }
static void set_balance_discharge_mask(uint8_t value) { bleed = value; }
static void disable_pb5_and_clear_output_pwm(void) { pb5 = false; ccr1 = ccr2 = 0; }
static void stop_output_pwm_channels(void) { ccr1 = ccr2 = 0; }
static void clear_output_pwm_compares(void) { ccr1 = ccr2 = 0; }
static bool usb_pd_reports_input_ready(void) { return pd_ready; }
static bool usb_pd_can_use_dc_power_budget(void) { return true; }
static bool is_dc_power_mode(void) { return charger_runtime_state.output_mode == CHARGER_OUTPUT_DC_POWER; }
static bool is_battery_discharge_task_selected(void) { return false; }
static bool is_smoke_stopper_mode(void) { return false; }
static unsigned smoke_stopper_input_fault(void) { return 0; }
static uint16_t adc2_get_output_voltage_raw_count(void) { return adc2_mv; }
static unsigned adc1_get_scaled_result(unsigned slot) { (void)slot; return 1800u << 4; }
static float decode_calibration_coefficient(unsigned slot) { (void)slot; return 1.0f / 16.0f; }
static void debug_capture_fault(unsigned code) { assert(code); ++capture_count; }
static bool charger_fault_is_active(void) { return charger_input_state.fault_code || charger_control_state.fault_code; }
static void set_charger_fault(uint8_t *slot, uint8_t code) { debug_capture_fault(code); *slot = code; }

#include "production.h"

static void arm_charge(void)
{
    STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_ACTIVE;
    charger_runtime_state.output_mode = CHARGER_OUTPUT_CHARGE;
    charger_runtime_state.output_voltage_mv = 11500;
    charger_runtime_state.balance_mode = 1;
    charger_runtime_state.temperature_power_derating_mw = 0;
    charger_control_state.fault_code = CHARGER_FAULT_NONE;
    fast_output_voltage_guard.overvoltage_samples = 0;
    fault_snapshot.kind = FAULT_SNAPSHOT_NONE;
    pb5 = true;
    ccr1 = 1409;
    ccr2 = 890;
    bleed = 4;
    tick = 0;
    regulation_calls = capture_count = 0;
    adc2_mv = 11500;
}

static void assert_shutdown(unsigned fault)
{
    assert(charger_control_state.fault_code == fault);
    assert(charger_runtime_state.output_mode == CHARGER_OUTPUT_IDLE && !STOCK_PRIMARY_SETTINGS.fields.task.active_mode);
    assert(!pb5 && !ccr1 && !ccr2 && !bleed);
}

static void adc2_sample(uint16_t mv)
{
    adc2_mv = mv;
    ++tick;
    service_charger_systick();
}

static void test_adc2_boundary(void)
{
    arm_charge();
    charger_power_budget_mw = 50000;
    for (unsigned i = 0; i < 11; ++i) {
        adc2_sample(29500);
        assert(pb5 && capture_count == 0);
    }
    adc2_sample(28500);
    assert(pb5 && fast_output_voltage_guard.overvoltage_samples == 0);
    for (unsigned i = 0; i < 11; ++i) {
        adc2_sample(29500);
        assert(pb5 && capture_count == 0);
    }
    adc2_sample(29500);
    assert_shutdown(CHARGER_FAULT_OUTPUT_OVERLOAD);
    assert(tick == 24 && capture_count == 1 && fault_snapshot.reading == 29500 && fault_snapshot.limit == 28500);
    arm_charge();
    adc2_sample(30000);
    assert(pb5);
    adc2_sample(30001);
    assert_shutdown(CHARGER_FAULT_OUTPUT_OVERLOAD);
    puts("PASS ADC2 11 high, threshold sample, 12 high and immediate-trip boundary");
}

static void test_budget_drop(void)
{
    arm_charge();
    pd_ready = true;
    usb_pd_input_status.contract_voltage_mv = charger_input_state.input_voltage_mv = 20000;
    usb_pd_input_status.contract_current_ma = 3250;
    update_charger_power_budget();
    assert(charger_power_budget_mw == 50400);
    charger_control_state.board_temperature_tenths_c = 810;
    for (unsigned second = 0; second < 7; ++second) {
        adjust_task_power_limit(&charger_runtime_state);
        assert(available_output_power_mw(charger_power_budget_mw, &charger_runtime_state) > 0);
    }
    assert(charger_runtime_state.temperature_power_derating_mw == 21000);
    adc2_sample(11500);
    assert(pb5 && regulation_calls == 1);
    usb_pd_input_status.contract_voltage_mv = 9000;
    usb_pd_input_status.contract_current_ma = 3000;
    update_charger_power_budget();
    assert(charger_power_budget_mw == 20000);
    assert(available_output_power_mw(charger_power_budget_mw, &charger_runtime_state) == 0);
    adc2_sample(11500);
    assert_shutdown(CHARGER_FAULT_NO_AVAILABLE_POWER);
    assert(regulation_calls == 1 && capture_count == 1);
    puts("PASS thermal derating 21 W exceeds new 20 W budget, no regulator step after trip");
}

static bool nickel_window(uint16_t center, bool noise)
{
    bool complete = false;
    for (unsigned i = 0; i < NICKEL_VOLTAGE_SAMPLE_COUNT; ++i) {
        charger_runtime_state.output_voltage_mv = center + (noise ? (i % 2 == 0 ? -2 : 2) : 0);
        charger_second_pending = 1;
        complete = update_nickel_charge_current_and_detect_peak(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
        assert(i == NICKEL_VOLTAGE_SAMPLE_COUNT - 1 || !complete);
    }
    return complete;
}

static void test_nickel_peak(void)
{
    arm_charge();
    charger_power_budget_mw = 50400;
    charger_control_state.board_temperature_tenths_c = 300;
    STOCK_PRIMARY_SETTINGS.fields.temperature_cutoff_c = 60;
    STOCK_PRIMARY_SETTINGS.fields.task_charge_current_ma = charger_runtime_state.charge_current_ma = 500;
    for (unsigned chemistry = 4; chemistry <= 5; ++chemistry) {
        STOCK_PRIMARY_SETTINGS.fields.task.chemistry = chemistry;
        STOCK_PRIMARY_SETTINGS.fields.condition_mv_by_chemistry[chemistry][0] = chemistry == 4 ? 5 : 8;
        charge_feedback_phase = OUTPUT_FEEDBACK_VOLTAGE_LIMIT;
        charger_runtime_state.nickel_cell_count_estimate = 4;
        charger_runtime_state.nickel_peak_voltage_mv = 0;
        nickel_regulation.peak_sample_index = 0;
        assert(!nickel_window(5620, false));
        assert(!nickel_window(5620, true));
        assert(nickel_window(5614, false) == (chemistry == 4));
        if (chemistry == 5) assert(nickel_window(5610, false));
    }
    uint8_t samples = 0;
    charger_runtime_state.charge_current_ma = 50;
    charger_runtime_state.output_voltage_mv = 5000;
    tick = 0;
    assert(!detect_low_current_voltage_rise(&charger_runtime_state, &samples));
    tick = 50;
    assert(!detect_low_current_voltage_rise(&charger_runtime_state, &samples));
    tick = 100;
    assert(!detect_low_current_voltage_rise(&charger_runtime_state, &samples));
    charger_runtime_state.output_voltage_mv = 5500;
    assert(!detect_low_current_voltage_rise(&charger_runtime_state, &samples));
    charger_runtime_state.output_voltage_mv = 5501;
    assert(detect_low_current_voltage_rise(&charger_runtime_state, &samples));
    puts("PASS nickel flat/noisy windows, chemistry-specific drop and exact voltage-rise boundary");
}

static void configure_taper(unsigned chemistry, unsigned cells, uint16_t target, bool with_taps)
{
    arm_charge();
    memset(&lithium_regulation, 0, sizeof(lithium_regulation));
    memset(&lead_acid_regulation, 0, sizeof(lead_acid_regulation));
    STOCK_PRIMARY_SETTINGS.fields.task.chemistry = chemistry;
    STOCK_PRIMARY_SETTINGS.fields.task.configured_series_cells = cells;
    STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv = target;
    STOCK_PRIMARY_SETTINGS.fields.task_charge_current_ma = 500;
    charger_runtime_state.task_state = BATTERY_TASK_PHASE_REGULATE_CHARGE;
    charger_runtime_state.balance_connected = with_taps;
    charger_runtime_state.termination_current_ma = 200;
    charger_runtime_state.charge_termination_sample_count = 0;
    charger_runtime_state.charge_current_ma = 430;
    charger_runtime_state.cells.min_mv = charger_runtime_state.cells.max_mv = target + 32;
    charger_runtime_state.output_voltage_mv = cells * (target + 32);
    charger_output_request.pack_voltage_ceiling_mv = cells * (target + (with_taps ? 5 : 10));
    charger_output_request.current_ma = 500;
    charger_power_budget_mw = 50400;
    charge_feedback_phase = OUTPUT_FEEDBACK_CURRENT_CONTROL;
}

static void test_cv_termination(void)
{
    static const uint16_t targets[] = {4200, 4100, 3650, 4350, 2400};
    for (unsigned i = 0; i <= sizeof(targets) / sizeof(targets[0]); ++i) {
        const bool lithium = i != 4;
        const bool with_taps = i < 4;
        const uint16_t target = targets[i == 5 ? 0 : i];
        bool (*step)(charger_runtime_measurements_t *, const primary_settings_record_t *) =
            lithium ? update_lithium_charge_current_request : service_lead_acid_charge_regulation;
        configure_taper(i == 5 ? 0 : (lithium ? i : 6), lithium ? 2 : 3, target, with_taps);
        for (unsigned sample = 0; sample < 120; ++sample) {
            assert(!step(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS));
            assert(!charger_fault_is_active());
        }
        assert(charge_feedback_phase == OUTPUT_FEEDBACK_VOLTAGE_LIMIT);
        assert(charger_output_request.current_ma <= 200);
        if (with_taps) {
            /* A balanced pack finishes only inside the 10 mV cell window. */
            charger_runtime_state.cells.min_mv = charger_runtime_state.cells.max_mv = target + 7;
            charger_runtime_state.output_voltage_mv = 2 * (target + 7);
        }
        charger_runtime_state.charge_current_ma = 140;
        for (unsigned sample = 0; sample < 50; ++sample) {
            assert(!step(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS));
        }
        assert(step(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS));
        assert(!charger_fault_is_active());
    }
    puts("PASS LiPo, Li-ion, LiFe, LiHV and lead-acid taper, 50 low-current checks then completion");
}

static void test_one_high_cell(void)
{
    configure_taper(0, 6, 4200, true);
    charger_runtime_state.cells.min_mv = 3840;
    charger_runtime_state.cells.max_mv = 4240;
    charger_runtime_state.output_voltage_mv = 5 * 3840 + 4240;
    for (unsigned sample = 0; sample < 120; ++sample) {
        assert(!update_lithium_charge_current_request(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS));
        assert(!charger_fault_is_active());
    }
    assert(charge_feedback_phase == OUTPUT_FEEDBACK_VOLTAGE_LIMIT && charger_output_request.current_ma <= 200);
    charger_runtime_state.cells.max_mv = 4360;
    charger_runtime_state.output_voltage_mv += 120;
    for (unsigned sample = 0; sample < 150; ++sample) {
        assert(!update_lithium_charge_current_request(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS));
        assert(!charger_fault_is_active());
    }
    assert(!update_lithium_charge_current_request(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS));
    assert(charger_control_state.fault_code == CHARGER_FAULT_OUTLET_OVERLOAD);
    adc2_sample(charger_runtime_state.output_voltage_mv);
    assert_shutdown(CHARGER_FAULT_OUTLET_OVERLOAD);
    puts("PASS one high 6S cell limits the current and trips overvoltage on check 151");
}

int main(void)
{
    test_adc2_boundary();
    test_budget_drop();
    test_nickel_peak();
    test_cv_termination();
    test_one_high_cell();
    return 0;
}
