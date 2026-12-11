/* Run the production timing and coefficient calculations against modeled ADC readings. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    WIZARD_CLOSED, WIZARD_FIRST_CAPTURE, WIZARD_REFERENCES, WIZARD_FINAL_CAPTURE, WIZARD_DISCHARGE,
    WIZARD_ZERO_CAPTURE, WIZARD_SAVE, WIZARD_FAILED,
    CALIBRATION_MODE_IDLE, CALIBRATION_MODE_FACTORY, MAX_OUTPUT_ON_MS = 120000,
    MAX_OUTPUT_MV = 4800, B6NEO_INPUT_PRESENT_THRESHOLD_MV = 8000, B6NEO_DC_INPUT_MAXIMUM_MV = 30000,
    DISCHARGE_MS = 200, ZERO_OUTPUT_MAX_MV = 250, ZERO_SETTLE_MS = 20, ZERO_CAPTURE_MS = 60,
    SAMPLE_FROM_MS = 300, CAPTURE_MS = 500, MIN_CAPTURE_OUTPUT_MV = 3200,
    MIN_LOADED_CURRENT_MA = 200, MAX_LOADED_CURRENT_MA = 900,
    NO_LOAD_CURRENT_MA = 50,
    INPUT_REFERENCE_STEP_MV = 100, OUTPUT_REFERENCE_STEP_MV = 10,
    B6NEO_MAX_BALANCE_CELLS = 6, BALANCE_ALL_CAPTURED = 63,
    BALANCE_CONTACT_MV = 2500, BALANCE_STEADY_MS = 100,
    BALANCE_FILTER_DIVISOR = 4, BALANCE_MAX_DELTA_COUNTS = 32, ADC1_RESULT_CELL_1 = 0,
    ADC_CAL_CELL_VOLTAGE_GAIN_FIRST = 0, ADC_CALIBRATION_COEFFICIENT_COUNT = 14,
    STOCK_ACTIVE_CALIBRATION_ADDRESS = 1, LV_ALIGN_IN_TOP_MID = 0,
    ADC1_RESULT_INPUT_VOLTAGE = 6, ADC1_RESULT_OUTPUT_VOLTAGE = 7, ADC1_RESULT_OUTPUT_CURRENT = 9,
    ADC_CAL_INPUT_VOLTAGE_GAIN = 6, ADC_CAL_OUTPUT_VOLTAGE_GAIN = 7,
    ADC_CAL_OUTPUT_CURRENT_GAIN = 9, ADC_CAL_OUTPUT_CURRENT_ZERO = 12,
    WIZARD_INPUT_REFERENCE = 0, WIZARD_OUTPUT_REFERENCE = 1, OUTPUT_PWM_PROFILE_10_KHZ
};

typedef int wizard_phase_t;
typedef struct { uint32_t input, output, current; unsigned count; } wizard_samples_t;
typedef struct { uint32_t coefficient_bits[14]; uint32_t check_bits; } adc_calibration_record_t;
typedef struct {
    int32_t filtered_count, filtered_delta;
    uint32_t steady_since_ms;
    bool steady;
} balance_filter_t;
#define STOCK_ADC_COEFFICIENT_BITS {[0] = 0x3DD2BD3Cu}
static const uint32_t default_coefficient_bits[ADC_CALIBRATION_COEFFICIENT_COUNT] = {
    [ADC_CAL_OUTPUT_CURRENT_GAIN] = 0x3F000000u,
};

static float decode_coefficient(uint32_t bits)
{
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static wizard_phase_t phase;
static uint32_t phase_started_ms, output_started_ms, now, input_count, output_count, current_count;
static uint32_t cell_counts[B6NEO_MAX_BALANCE_CELLS], staged_balance_counts[B6NEO_MAX_BALANCE_CELLS];
static balance_filter_t balance_filters[B6NEO_MAX_BALANCE_CELLS];
static uint8_t staged_balance_mask;
static bool balance_sweep_started;
static bool load_not_detected;
static const char* message_text;
static const void *heading, *root;
static uint16_t references_mv[2];
static wizard_samples_t samples, loaded_samples;
static struct { unsigned mode; } calibration_workflow;
static struct { unsigned output_pwm_compare; } charger_runtime_state;
static bool power_enabled, discharge_profile;
static adc_calibration_record_t saved, saved_factory, old_active, old_factory;

static uint32_t __get_PRIMASK(void) { return 0; }
static void __disable_irq(void) {}
static void __set_PRIMASK(uint32_t mask) { assert(mask == 0); }
static uint32_t HAL_GetTick(void) { return now; }
static uint32_t adc1_get_scaled_result(unsigned slot)
{
    if (slot < B6NEO_MAX_BALANCE_CELLS) {
        return cell_counts[slot];
    }
    return slot == ADC1_RESULT_INPUT_VOLTAGE ? input_count
         : slot == ADC1_RESULT_OUTPUT_VOLTAGE ? output_count : current_count;
}
static uint16_t adc2_get_last_output_voltage_raw_count(void) { return output_count >> 4; }
static float decode_calibration_coefficient(unsigned index) { return index < B6NEO_MAX_BALANCE_CELLS ? 0.1f : 0.5f; }
static float voltage_mv(unsigned slot, unsigned index)
{
    return adc1_get_scaled_result(slot) * decode_calibration_coefficient(index);
}
static bool charger_fault_is_active(void) { return false; }
static bool readings_safe_for_output(void) { return true; }
static void stop_output(void) { power_enabled = false; }
static void fail_wizard(void) { stop_output(); phase = WIZARD_FAILED; }
static void drive_factory_calibration_discharge(uint16_t ma) { assert(ma < 1000 && discharge_profile); }
static void regulate_buck(uint16_t input, uint16_t output)
{
    assert(input >= 19965 && input <= 20000 && output >= 3997 && output <= 4000);
}
static float default_current_ma(float count) { return (count - 33000) * 0.5f; }
static void set_output_pwm_period_profile(unsigned profile)
{
    assert(profile == OUTPUT_PWM_PROFILE_10_KHZ && !power_enabled);
    discharge_profile = true;
}
static void start_output_pwm_channels(void) {}
static bool enable_output_power_stage(void) { return power_enabled = true; }
static bool write_calibration_records(adc_calibration_record_t* record, adc_calibration_record_t* factory)
{
    assert(!power_enabled && factory);
    saved = *record;
    saved_factory = *factory;
    return true;
}
static void read_calibration_record(uint32_t address, adc_calibration_record_t* result)
{
    assert(address == STOCK_ACTIVE_CALIBRATION_ADDRESS);
    *result = old_active;
}
static bool read_factory_calibration_record(adc_calibration_record_t* result)
{
    *result = old_factory;
    return old_factory.check_bits != 0;
}
static bool calibration_record_is_valid(const adc_calibration_record_t* record, unsigned count)
{
    assert(count == ADC_CALIBRATION_COEFFICIENT_COUNT);
    return record->check_bits != 0;
}
static void lv_label_set_static_text(const void* object, const char* text) { assert(object == heading); message_text = text; }
static void lv_obj_align(const void* object, const void* base, unsigned align, int x, int y)
{
    assert(object == heading && base == root && align == LV_ALIGN_IN_TOP_MID && x == 0 && y == 8);
}

#include "production.h"

static void sample_until(unsigned end)
{
    while (now <= end) {
        service_factory_calibration_capture();
        now += 5;
    }
}

static float coefficient(unsigned index)
{
    float value;
    memcpy(&value, &saved.coefficient_bits[index], sizeof(value));
    return value;
}

int main(void)
{
    input_count = 39930;
    output_count = 7994;
    current_count = 33800;
    power_enabled = true;
    phase = WIZARD_FIRST_CAPTURE;
    sample_until(295);
    assert(!samples.count && phase == WIZARD_FIRST_CAPTURE);
    sample_until(495);
    assert(samples.count == 40 && phase == WIZARD_FIRST_CAPTURE);
    sample_until(500);
    assert(phase == WIZARD_REFERENCES && power_enabled && references_mv[0] == 20000 && references_mv[1] == 4000);
    input_count = 40000;
    output_count = 8000;

    request_final_capture();
    assert(phase == WIZARD_FINAL_CAPTURE);
    phase = WIZARD_REFERENCES;

    cell_counts[0] = 30000;
    sample_until(now + 250);
    assert(balance_sweep_started && staged_balance_mask == 0);
    for (unsigned i = 0; i < 35; ++i) {
        cell_counts[0] = 35000 + 100 * i;
        sample_until(now);
    }
    assert(staged_balance_mask == 0);
    cell_counts[0] = 40000;
    while (!balance_filters[0].steady) {
        sample_until(now);
        assert(now < 1200);
    }
    sample_until(balance_filters[0].steady_since_ms + BALANCE_STEADY_MS - 5);
    assert(staged_balance_mask == 0);
    sample_until(now);
    assert(staged_balance_mask == 1 && staged_balance_counts[0] > 39900);
    cell_counts[0] = 0;
    request_final_capture();
    assert(phase == WIZARD_REFERENCES && strcmp(message_text, "Sweep all six inputs") == 0);
    for (unsigned cell = 1; cell < B6NEO_MAX_BALANCE_CELLS; ++cell) {
        cell_counts[cell] = 40000 + 100 * cell;
        sample_until(now + 300);
        assert(staged_balance_mask == (1u << (cell + 1)) - 1u);
        if (cell == B6NEO_MAX_BALANCE_CELLS - 1) {
            request_final_capture();
            assert(phase == WIZARD_REFERENCES && strcmp(message_text, "Remove balance probe") == 0);
        }
        cell_counts[cell] = 0;
    }
    request_final_capture();
    assert(phase == WIZARD_FINAL_CAPTURE);
    sample_until(phase_started_ms + 500);
    assert(phase == WIZARD_DISCHARGE && discharge_profile && loaded_samples.count == 40);
    sample_until(phase_started_ms + 195);
    assert(phase == WIZARD_DISCHARGE && power_enabled && samples.count == loaded_samples.count);
    output_count = 0;
    current_count = 33000;
    sample_until(phase_started_ms + 200);
    assert(phase == WIZARD_ZERO_CAPTURE && !power_enabled && !samples.count);
    sample_until(phase_started_ms + 60);
    assert(phase == WIZARD_SAVE && !power_enabled && samples.count == 8);
    assert(save_factory_calibration_measurements(20000, 4000, 40000, 8000, 33800, 33000, NULL));
    assert(coefficient(6) == 0.5f && coefficient(7) == 0.5f && coefficient(9) == 0.5f && coefficient(12) == 33000);
    assert(saved.coefficient_bits[0] == 0x3DD2BD3Cu);
    old_active.check_bits = old_factory.check_bits = 1;
    for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell) {
        old_active.coefficient_bits[cell] = 100 + cell;
        old_factory.coefficient_bits[cell] = 200 + cell;
    }
    assert(save_factory_calibration_measurements(20000, 4000, 40000, 8000, 33800, 33000, NULL));
    assert(memcmp(saved.coefficient_bits, old_active.coefficient_bits, sizeof(cell_counts)) == 0);
    assert(memcmp(saved_factory.coefficient_bits, old_factory.coefficient_bits, sizeof(cell_counts)) == 0);
    assert(save_factory_calibration_measurements(20000, 4050, 40000, 8000, 33800, 33000, staged_balance_counts));
    assert(memcmp(saved.coefficient_bits, saved_factory.coefficient_bits, sizeof(cell_counts)) == 0);
    for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell) {
        assert(coefficient(cell) == 4050.0f / staged_balance_counts[cell]);
    }
    assert(!save_factory_calibration_measurements(20000, 4000, 40000, 8000, 33800, 33000, cell_counts));
    assert(!save_factory_calibration_measurements(20000, 4000, 40000, 8000, 33000, 33000, NULL));
    assert(save_factory_calibration_measurements(20000, 4000, 40000, 8000, 33640, 33000, NULL));
    assert(save_factory_calibration_measurements(20000, 4000, 40000, 8000, 33960, 33000, NULL));
    assert(!save_factory_calibration_measurements(20000, 4000, 40000, 8000, 33638, 33000, NULL));
    assert(!save_factory_calibration_measurements(20000, 4000, 40000, 8000, 33962, 33000, NULL));
    assert(!save_factory_calibration_measurements(20000, 4000, 40000, 8000, 34176, 33000, NULL));
    phase = WIZARD_REFERENCES;
    output_count = 8000;
    power_enabled = true;
    cell_counts[0] = cell_counts[1] = 40000;
    sample_until(now);
    assert(phase == WIZARD_FAILED && !power_enabled);

    phase = WIZARD_FIRST_CAPTURE;
    power_enabled = true;
    guard_factory_calibration_current(901);
    assert(phase == WIZARD_FAILED && !power_enabled);
    phase = WIZARD_FIRST_CAPTURE;
    phase_started_ms = now;
    power_enabled = true;
    memset(cell_counts, 0, sizeof(cell_counts));
    current_count = 33000;
    sample_until(now + SAMPLE_FROM_MS);
    assert(phase == WIZARD_FAILED && !power_enabled && load_not_detected);
    puts("PASS factory capture windows, optional six-tap sweep, coefficient math, and overcurrent shutdown");
    return 0;
}
