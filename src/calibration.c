/* Calibration data and workflows. Load and validate the factory and active records, collect reference measurements, and
 * publish calibration status for the display. The ADC processing code applies the resulting coefficients. The flash
 * layer handles erase and programming. The factory and active records share an erase page. See docs/flash-memory-map.md
 * for their stock layout and the fallback behavior. */

#include "calibration.h"

#if B6NEO_DEBUG
#include "ui_debug.h"
#endif

#include <string.h>
#include <stddef.h>

#include "b6neo_hardware.h"
#include "charge_mgnt.h"
#include "factory_calibration.h"
#include "hw_self_test.h"
#include "middle/adc.h"
#include "middle/flash_nvm.h"
#include "middle/pwm.h"
#include "middle/board_outputs.h"
#include "misc_io.h"
#include "misc_utils.h"
#include "nvm_config.h"
#include "screens.h"
#include "stm32f1xx_hal.h"

// -----------------------------------------------------------------------------
// Configuration
// -----------------------------------------------------------------------------

#define STOCK_FACTORY_CALIBRATION_ADDRESS 0x0807F800u
#define STOCK_ACTIVE_CALIBRATION_ADDRESS  0x0807FC00u
#define CALIBRATION_BACKUP_ADDRESS        0x0807E000u

enum
{
    CALIBRATION_ACTIVE_OFFSET       = STOCK_ACTIVE_CALIBRATION_ADDRESS - STOCK_FACTORY_CALIBRATION_ADDRESS,
    CALIBRATION_BACKUP_CHECK_OFFSET = INTERNAL_FLASH_PAGE_BYTES - sizeof(uint16_t),
    CALIBRATION_FACTORY_VALID       = 1u << 0,
    CALIBRATION_ACTIVE_VALID        = 1u << 1,
    CALIBRATION_BOTH_VALID          = CALIBRATION_FACTORY_VALID | CALIBRATION_ACTIVE_VALID,
};

/* Derived from the stock RW initializer at 0x200001A0 (ROM 0x08040818).
 * Previous current gain: 0x3EF9641F (0.487092 mA/scaled count).
 * Previous current zero: 0x47000000 (32768 scaled counts).
 * Use the measured factory zero (32961) and 102% of the measured factory gain. */
#define STOCK_ADC_COEFFICIENT_BITS                                                                                     \
    {0x3DD2BD3Cu,                                                                                                      \
     0x3DD2BD3Cu,                                                                                                      \
     0x3DD49518u,                                                                                                      \
     0x3DD49518u,                                                                                                      \
     0x3DD182AAu,                                                                                                      \
     0x3DCCCCCDu,                                                                                                      \
     0x3F167A10u,                                                                                                      \
     0x3F0F1412u,                                                                                                      \
     0x3DD53261u,                                                                                                      \
     0x3F0CEADDu,                                                                                                      \
     0x3F800000u,                                                                                                      \
     0x3F800000u,                                                                                                      \
     0x4700C100u,                                                                                                      \
     0x3F800000u}

enum
{
    CALIBRATION_SERVICE_INTERVAL_MS    = 5,
    CALIBRATION_QUALIFY_PASS_THRESHOLD = 100,
    CALIBRATION_RANGE_FAILURE_LIMIT    = 100,
    CALIBRATION_BASELINE_SAMPLES       = 200,
    FACTORY_CELL_REFERENCE_MV          = 4200,
    FACTORY_INPUT_REFERENCE_MV         = 20000,
    FACTORY_OUTPUT_REFERENCE_MV        = 25200,
    FACTORY_CURRENT_REFERENCE_MA       = 2000,
    FACTORY_VOLTAGE_START_MAX_MV       = 5000,
    FACTORY_VOLTAGE_SETTLE_MS          = 100,
    FACTORY_VOLTAGE_CAPTURE_MS         = 1000,
    FACTORY_VOLTAGE_SAMPLE_THRESHOLD   = 20,
    CELL_REFERENCE_MAX_MV              = 4300,
    PACK_REFERENCE_MAX_MV              = CELL_REFERENCE_MAX_MV * B6NEO_MAX_BALANCE_CELLS,
    OUTPUT_DEBUG_MIN_COMPARE_TICKS     = 10,
    OUTPUT_DEBUG_SETPOINT_STEP_MV      = 500,
    OUTPUT_DEBUG_MIN_SETPOINT_MV       = 3000,
    OUTPUT_DEBUG_MAX_SETPOINT_MV       = 30000,
    OUTPUT_DEBUG_MAX_MEASURED_MV       = 29500,
};

// -----------------------------------------------------------------------------
// Types
// -----------------------------------------------------------------------------

typedef enum
{
    CALIBRATION_RANGE_OK = 0,
    CALIBRATION_RANGE_CELL,
    CALIBRATION_RANGE_OUTPUT,
    CALIBRATION_RANGE_INPUT,
    CALIBRATION_RANGE_COUNT,
} calibration_range_t;

#ifdef B6NEO_USE_OLD_FACTORY_CALIBRATION
typedef struct
{
    uint16_t             pwm_target_mv;
    uint16_t             minimum_exclusive_mv;
    uint16_t             maximum_exclusive_mv;
    calibration_status_t timeout_status;
} factory_voltage_point_t;

typedef enum
{
    FACTORY_VOLTAGE_POINT_8V = 0,
    FACTORY_VOLTAGE_POINT_16V,
    FACTORY_VOLTAGE_POINT_24V,
    FACTORY_VOLTAGE_POINT_27V,
    FACTORY_VOLTAGE_POINT_COUNT,
} factory_voltage_point_id_t;

enum
{
    FACTORY_CAPTURE_BASELINE = 1u << FACTORY_VOLTAGE_POINT_COUNT,
    FACTORY_CAPTURE_CURRENT  = 1u << (FACTORY_VOLTAGE_POINT_COUNT + 1),
    FACTORY_CAPTURE_COMPLETE = (FACTORY_CAPTURE_CURRENT << 1) - 1u,
};
#endif

typedef struct
{
    uint8_t  sample_count;
    uint8_t  range_failure_count[CALIBRATION_RANGE_COUNT];
    uint32_t adc_sums[ADC1_RESULT_OUTPUT_CURRENT + 1];
#ifdef B6NEO_USE_OLD_FACTORY_CALIBRATION
    uint8_t  factory_completed;
    uint32_t started_ms;
    uint32_t output_voltage_sum_mv;
    uint32_t current_delta_sum;
    uint16_t measured_output_mv[FACTORY_VOLTAGE_POINT_COUNT];
#endif
} calibration_capture_t;

// -----------------------------------------------------------------------------
// Calibration State
// -----------------------------------------------------------------------------

static volatile uint8_t primary_calibration_validity;
static const uint16_t   calibration_commit_offsets[] = {
    offsetof(adc_calibration_record_t, check_bits),
    CALIBRATION_ACTIVE_OFFSET + offsetof(adc_calibration_record_t, check_bits),
};

/* Stock 0x200001E0-0x200001E3. */
volatile calibration_workflow_t calibration_workflow;

adc_calibration_record_t adc_calibration_table = {
    .coefficient_bits = STOCK_ADC_COEFFICIENT_BITS,
};

/* Recovered RW block at 0x20002D70. The editor refreshes its references on entry. */
voltage_calibration_editor_t voltage_calibration_editor = {
    .reference_mv = {4200, 4200, 4200, 4200, 4200, 4200, 25200},
};

/* Stock 0x20002B58-0x20002B62. The screen and keypad share the same commands. */
output_debug_state_t output_debug = {
    .voltage_setpoint_mv = 5000,
    .buck_compare_ticks  = 30,
    .boost_compare_ticks = 1439,
};

static const uint32_t default_coefficient_bits[ADC_CALIBRATION_COEFFICIENT_COUNT] = STOCK_ADC_COEFFICIENT_BITS;

#ifdef B6NEO_USE_OLD_FACTORY_CALIBRATION
static const factory_voltage_point_t factory_voltage_points[FACTORY_VOLTAGE_POINT_COUNT] = {
    [FACTORY_VOLTAGE_POINT_8V]  = {8000, 6000, 10000, CALIBRATION_STATUS_FIRST_OR_THIRD_POINT_TIMEOUT},
    [FACTORY_VOLTAGE_POINT_16V] = {16000, 14000, 18000, CALIBRATION_STATUS_SECOND_OR_FOURTH_POINT_TIMEOUT},
    [FACTORY_VOLTAGE_POINT_24V] = {24000, 22000, 26000, CALIBRATION_STATUS_FIRST_OR_THIRD_POINT_TIMEOUT},
    [FACTORY_VOLTAGE_POINT_27V] = {27000, 25000, 29000, CALIBRATION_STATUS_SECOND_OR_FOURTH_POINT_TIMEOUT},
};
#endif

static calibration_capture_t    calibration_capture;
static adc_calibration_record_t calibration_candidate;
static uint32_t                 last_calibration_service_ms; /* Stock 0x200001F4. */

_Static_assert(sizeof(adc_calibration_record_t) == 60, "Stock calibration record size");
_Static_assert(sizeof(float) == sizeof(uint32_t), "Calibration checks require binary32");
_Static_assert(sizeof(voltage_calibration_editor_t) == 16, "Stock calibration editor size");
#ifdef B6NEO_USE_OLD_FACTORY_CALIBRATION
_Static_assert(CALIBRATION_STEP_CAPTURE_27V - CALIBRATION_STEP_CAPTURE_8V + 1 == FACTORY_VOLTAGE_POINT_COUNT,
               "Factory voltage points follow the workflow step order");
#endif

// -----------------------------------------------------------------------------
// Function Prototypes
// -----------------------------------------------------------------------------

#ifdef B6NEO_USE_OLD_FACTORY_CALIBRATION
static void step_factory_calibration(void);
#endif
static void                step_voltage_calibration(void);
static void                reset_calibration_state_and_stop_output(void);
static void                prepare_calibration_capture(calibration_mode_t mode);
static bool                collect_baseline_samples(void);
static bool                qualify_calibration_voltage_inputs(calibration_mode_t mode);
static calibration_range_t check_calibration_voltage_ranges(calibration_mode_t mode);
#ifdef B6NEO_USE_OLD_FACTORY_CALIBRATION
static void start_factory_voltage_point(factory_voltage_point_id_t point);
static void capture_factory_voltage_point(factory_voltage_point_id_t point);
static void capture_factory_current(void);
#endif
static void            save_calibration_coefficients(calibration_mode_t mode);
static void            finish_calibration(void);
static bool            load_calibration_record(uint32_t flash_address, unsigned coefficient_count);
static void            apply_calibration_record(const adc_calibration_record_t* record);
static void            read_calibration_record(uint32_t flash_address, adc_calibration_record_t* record);
static bool            calibration_record_is_valid(const adc_calibration_record_t* record, unsigned coefficient_count);
static bool            calibration_coefficient_is_valid(unsigned index, float coefficient);
static float           calibration_check_value(const adc_calibration_record_t* record, unsigned coefficient_count);
static uint8_t         calibration_page_validity(uint32_t page_address);
static uint8_t         calibration_backup_validity(void);
static bool            back_up_calibration_page(void);
static bool            write_calibration_page(adc_calibration_record_t* record, bool update_factory);
static bool            write_calibration_records(adc_calibration_record_t* active, adc_calibration_record_t* factory);
static const uint32_t* live_coefficient_bits(void);
static float           decode_coefficient(uint32_t bits);
static void            set_candidate_coefficient(unsigned index, float coefficient);
#ifdef B6NEO_USE_OLD_FACTORY_CALIBRATION
static void change_output_debug_setting(bool increase);
#endif

// -----------------------------------------------------------------------------
// Calibration Service
// -----------------------------------------------------------------------------

/* 0x0800F3C4 - Advance the selected calibration state machine every five HAL ticks. */
void service_calibration_5ms(void)
{
    if (elapsed_hal_ticks(last_calibration_service_ms) < CALIBRATION_SERVICE_INTERVAL_MS)
    {
        return;
    }
    if (calibration_workflow.mode == CALIBRATION_MODE_FACTORY)
    {
#ifdef B6NEO_USE_OLD_FACTORY_CALIBRATION
        step_factory_calibration();
#else
        service_factory_calibration_capture();
#endif
    }
    else if (calibration_workflow.mode == CALIBRATION_MODE_VOLTAGE)
    {
        step_voltage_calibration();
    }
    last_calibration_service_ms = HAL_GetTick();
}

// -----------------------------------------------------------------------------
// Calibration and Output Debug Input
// -----------------------------------------------------------------------------

/* 0x08025A0C - Edit a cell or pack reference, or select Play or Back. */
bool handle_voltage_calibration_keys(void)
{
    const b6neo_keypad_action_t action = keypad_action;
    if (active_screen_id != B6NEO_SCREEN_VOLTAGE_CALIBRATION || action == B6NEO_KEY_NONE)
    {
        return false;
    }

    const uint8_t mode = charger_runtime_state.voltage_calibration_mode;
    if (mode != VOLTAGE_CALIBRATION_CELLS && mode != VOLTAGE_CALIBRATION_PACK)
    {
        return true;
    }

    voltage_calibration_editor_t* editor       = &voltage_calibration_editor;
    const bool                    pack         = mode == VOLTAGE_CALIBRATION_PACK;
    const uint8_t                 selected_row = editor->selected_item;
    const uint8_t back_row = pack ? VOLTAGE_CALIBRATION_PACK_BACK_ROW : VOLTAGE_CALIBRATION_CELLS_BACK_ROW;
    const uint8_t play_row = pack ? VOLTAGE_CALIBRATION_PACK_PLAY_ROW : VOLTAGE_CALIBRATION_CELLS_PLAY_ROW;
    const bool    reference_selected =
        pack ? selected_row == VOLTAGE_CALIBRATION_PACK_REFERENCE_ROW : selected_row < B6NEO_MAX_BALANCE_CELLS;
    const uint16_t maximum_reference_mv = pack ? PACK_REFERENCE_MAX_MV : CELL_REFERENCE_MAX_MV;
    uint16_t*      reference_mv =
        reference_selected ? &editor->reference_mv[pack ? VOLTAGE_CALIBRATION_PACK_INDEX : selected_row] : NULL;

    switch (action)
    {
    case B6NEO_KEY_PC14_TAP:
    case B6NEO_KEY_PC14_HOLD:
        if (editor->editing_value && reference_selected)
        {
            const bool     held    = action == B6NEO_KEY_PC14_HOLD;
            const uint16_t step_mv = pack && held ? 2 : 1;
            *reference_mv          = *reference_mv == 0 ? maximum_reference_mv : (uint16_t)(*reference_mv - step_mv);
            if (held)
            {
                keypad_hold_rearm_request = 1;
            }
        }
        break;
    case B6NEO_KEY_PA10_TAP:
    case B6NEO_KEY_PA10_HOLD:
        if (editor->editing_value && reference_selected)
        {
            const bool     held    = action == B6NEO_KEY_PA10_HOLD;
            const uint16_t step_mv = pack && held ? 2 : 1;
            *reference_mv += step_mv;
            if (*reference_mv > maximum_reference_mv)
            {
                *reference_mv = 0;
            }
            if (held)
            {
                keypad_hold_rearm_request = 1;
            }
        }
        else if (!editor->editing_value && action == B6NEO_KEY_PA10_TAP)
        {
            ++editor->selected_item;
            if (editor->selected_item > back_row)
            {
                editor->selected_item = 0;
            }
        }
        break;
    case B6NEO_KEY_PC15_TAP:
        if (reference_selected)
        {
            editor->editing_value = !editor->editing_value;
        }
        else if (selected_row == back_row)
        {
            pop_screen_and_request_transition();
            active_screen_id = B6NEO_SCREEN_CELL_MONITOR;
            if (get_requested_screen_id() != B6NEO_SCREEN_CELL_MONITOR)
            {
                set_requested_screen_id(B6NEO_SCREEN_CELL_MONITOR);
            }
            reset_calibration_state_and_stop_output();
        }
        break;
    case B6NEO_KEY_PC15_HOLD:
        if (selected_row == play_row)
        {
            service_pending_settings();
            editor->editing_value       = !editor->editing_value;
            calibration_workflow.status = CALIBRATION_STATUS_PENDING;
            calibration_workflow.step   = CALIBRATION_STEP_QUALIFY_INPUTS;
            calibration_workflow.mode   = CALIBRATION_MODE_VOLTAGE;
            stop_charger_output_and_clear_mode();
        }
        break;
    default:
        break;
    }
    return true;
}

/* 0x0800E948 - Dispatch Calibrate keys. The two-key chord selects manual Debug. */
#ifdef B6NEO_USE_OLD_FACTORY_CALIBRATION
void handle_calibration_and_output_debug_input(void)
{
    if (active_screen_id != B6NEO_SCREEN_CALIBRATE)
    {
        return;
    }

    switch (keypad_action)
    {
    case B6NEO_KEY_PC14_TAP:
    case B6NEO_KEY_PC14_HOLD:
        if (output_debug.active)
        {
            change_output_debug_setting(false);
        }
        break;
    case B6NEO_KEY_PA10_TAP:
    case B6NEO_KEY_PA10_HOLD:
        if (output_debug.active)
        {
            change_output_debug_setting(true);
        }
        break;
    case B6NEO_KEY_PC15_TAP:
        if (!output_debug.active)
        {
            service_pending_settings();
            calibration_workflow.status = CALIBRATION_STATUS_PENDING;
            calibration_workflow.step   = CALIBRATION_STEP_QUALIFY_INPUTS;
            calibration_workflow.mode   = CALIBRATION_MODE_FACTORY;
            stop_charger_output_and_clear_mode();
        }
        else if (charger_input_state.fault_code == CHARGER_FAULT_NONE &&
                 charger_control_state.fault_code == CHARGER_FAULT_NONE)
        {
            output_debug.selected_control = (output_debug.selected_control + 1) % OUTPUT_DEBUG_CONTROL_COUNT;
        }
        else
        {
            charger_input_state.fault_code   = CHARGER_FAULT_NONE;
            charger_control_state.fault_code = CHARGER_FAULT_NONE;
        }
        break;
    case B6NEO_KEY_PC15_HOLD:
        pop_screen_and_request_transition();
        active_screen_id = B6NEO_SCREEN_MAIN_CHARGER;
        if (get_requested_screen_id() != B6NEO_SCREEN_MAIN_CHARGER)
        {
            set_requested_screen_id(B6NEO_SCREEN_MAIN_CHARGER);
        }
        reset_calibration_state_and_stop_output();
        break;
    case B6NEO_KEY_PC15_PC14_HOLD:
        output_debug.active = !output_debug.active;
        if (output_debug.active)
        {
            set_output_pwm_period_profile(OUTPUT_PWM_PROFILE_50_KHZ);
            stop_charger_output_and_clear_mode();
            service_pending_settings();
            output_debug.pwm_enabled   = false;
            output_debug.relay_enabled = false;
        }
        break;
    default:
        break;
    }
}
#endif

/* 0x080132FC / 0x080133CC - Apply the selected manual PWM or output enable command. */
// -----------------------------------------------------------------------------
// Loading, Recovery, and Saving
// -----------------------------------------------------------------------------

/* 0x0801BE14 - Load and validate the factory record into the live table. */
void load_factory_calibration_table(unsigned coefficient_count)
{
    if (coefficient_count != 0 && coefficient_count <= ADC_CALIBRATION_COEFFICIENT_COUNT &&
        !load_calibration_record(STOCK_FACTORY_CALIBRATION_ADDRESS, coefficient_count))
    {
        const adc_calibration_record_t defaults = {.coefficient_bits = STOCK_ADC_COEFFICIENT_BITS};
        apply_calibration_record(&defaults);
    }
}

/* 0x0801C040 - Load and validate the active record into the live table. */
void load_calibration_table(unsigned coefficient_count)
{
    primary_calibration_validity = calibration_page_validity(STOCK_FACTORY_CALIBRATION_ADDRESS);
    if (load_calibration_record(STOCK_ACTIVE_CALIBRATION_ADDRESS, coefficient_count))
    {
        return;
    }
    /* Use the backup for measurements while waiting for a safe repair window. */
    if (primary_calibration_validity == 0 && calibration_backup_validity() != 0 &&
        (load_calibration_record(CALIBRATION_BACKUP_ADDRESS + CALIBRATION_ACTIVE_OFFSET, coefficient_count) ||
         load_calibration_record(CALIBRATION_BACKUP_ADDRESS, coefficient_count)))
    {
        return;
    }
    load_factory_calibration_table(coefficient_count);
}

bool calibration_data_is_usable(void)
{
    return primary_calibration_validity != 0;
}

/* Run after the leak test so the first backup can finish while the warning is still visible. */
boot_calibration_result_t service_boot_calibration_recovery(void)
{
    if (charger_fatal_fault() != CHARGER_FAULT_NONE)
    {
        return BOOT_CALIBRATION_FINISHED;
    }
    if (!charger_boot_self_tests_passed() || charger_fault_is_active() || !charger_outputs_are_idle() ||
        calibration_workflow.mode != CALIBRATION_MODE_IDLE ||
        charger_input_state.input_voltage_mv < B6NEO_INPUT_PRESENT_THRESHOLD_MV ||
        charger_input_state.input_voltage_mv > B6NEO_DC_INPUT_MAXIMUM_MV)
    {
        return BOOT_CALIBRATION_PENDING;
    }
#if B6NEO_DEBUG
    if (internal_flash_is_frozen())
    {
        return BOOT_CALIBRATION_FINISHED;
    }
#endif
    const uint8_t primary = primary_calibration_validity;
    const uint8_t backup  = calibration_backup_validity();
    if (backup != 0 && (primary == 0 || (backup == CALIBRATION_BOTH_VALID && primary != backup)))
    {
        /* The checksum replaces the final halfword in the backup. Restore the stock dump's zero padding. */
        const uint16_t           tail  = 0;
        const flash_page_patch_t patch = {CALIBRATION_BACKUP_CHECK_OFFSET, sizeof(tail), &tail};
        flash_write_status             = replace_internal_flash_page(STOCK_FACTORY_CALIBRATION_ADDRESS,
                                                                     CALIBRATION_BACKUP_ADDRESS,
                                                                     &patch,
                                                                     1,
                                                                     calibration_commit_offsets,
                                                                     2);
        /* Leave the normal output interlock in place until the reboot reloads the restored coefficients. */
        return flash_write_status == HAL_OK ? BOOT_CALIBRATION_RESTORED : BOOT_CALIBRATION_FINISHED;
    }
    if (primary != 0 && backup == 0)
    {
        back_up_calibration_page();
    }
    return BOOT_CALIBRATION_FINISHED;
}

void restore_factory_calibration(void)
{
    adc_calibration_record_t record;
    if (read_factory_calibration_record(&record) && write_calibration_page(&record, false))
    {
        apply_calibration_record(&record);
    }
}

/* The foreground settings service shares the flash page scratch buffer. Sample capture ends before publishing this
 * step from SysTick. */
void service_pending_calibration_save(void)
{
    const calibration_mode_t mode = calibration_workflow.mode;
    if (calibration_workflow.step == CALIBRATION_STEP_SAVE_COEFFICIENTS &&
        (mode == CALIBRATION_MODE_FACTORY || mode == CALIBRATION_MODE_VOLTAGE) && charger_outputs_are_idle())
    {
        save_calibration_coefficients(mode);
    }
}

static void save_calibration_coefficients(calibration_mode_t mode)
{
    const bool factory = mode == CALIBRATION_MODE_FACTORY;
    /* A partial voltage calibration can validate a record containing defaults if every copy was lost.
     * That loss is unlikely. The fallback current gain is deliberately conservative on the reference unit. */
#ifdef B6NEO_USE_OLD_FACTORY_CALIBRATION
    const bool complete = !factory || calibration_capture.factory_completed == FACTORY_CAPTURE_COMPLETE;
#else
    const bool complete = !factory;
#endif
    const bool saved = complete && write_calibration_page(&calibration_candidate, factory);
    if (saved)
    {
        apply_calibration_record(&calibration_candidate);
    }
    calibration_workflow.save_verification_failed = !saved;
    calibration_workflow.status = saved ? CALIBRATION_STATUS_SUCCESS : CALIBRATION_STATUS_VERIFY_FAILED;
    calibration_workflow.step   = CALIBRATION_STEP_FINISH;
}

#ifndef B6NEO_USE_OLD_FACTORY_CALIBRATION
bool save_factory_calibration_measurements(uint16_t        input_mv,
                                           uint16_t        output_mv,
                                           float           input_count,
                                           float           output_count,
                                           float           loaded_current_count,
                                           float           zero_current_count,
                                           const uint32_t* cell_counts)
{
    const float delta = loaded_current_count - zero_current_count;
    if (input_count <= 0 || output_count <= 0 || delta <= 0)
    {
        return false;
    }
    adc_calibration_record_t record      = {.coefficient_bits = STOCK_ADC_COEFFICIENT_BITS};
    const float              input_gain  = input_mv / input_count;
    const float              output_gain = output_mv / output_count;
    /* A 10 ohm load draws output_mV / 10 milliamps. */
    const float expected_ma = output_mv / 10.0f;
    const float measured_ma = delta * decode_coefficient(default_coefficient_bits[ADC_CAL_OUTPUT_CURRENT_GAIN]);
    if (measured_ma < expected_ma * 0.8f || measured_ma > expected_ma * 1.2f)
    {
        return false;
    }
    const float current_gain = expected_ma / delta;
    memcpy(&record.coefficient_bits[ADC_CAL_INPUT_VOLTAGE_GAIN], &input_gain, sizeof(input_gain));
    memcpy(&record.coefficient_bits[ADC_CAL_OUTPUT_VOLTAGE_GAIN], &output_gain, sizeof(output_gain));
    memcpy(&record.coefficient_bits[ADC_CAL_OUTPUT_CURRENT_GAIN], &current_gain, sizeof(current_gain));
    memcpy(&record.coefficient_bits[ADC_CAL_OUTPUT_CURRENT_ZERO], &zero_current_count, sizeof(zero_current_count));
    if (cell_counts != NULL)
    {
        for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
        {
            if (cell_counts[cell] == 0)
            {
                return false;
            }
            const float gain = (float)output_mv / cell_counts[cell];
            memcpy(&record.coefficient_bits[ADC_CAL_CELL_VOLTAGE_GAIN_FIRST + cell], &gain, sizeof(gain));
        }
        return write_calibration_records(&record, &record);
    }

    /* Keep each valid record's cell gains when no sweep was requested. They were not used for the measurements. */
    adc_calibration_record_t previous_active;
    adc_calibration_record_t previous_factory;
    read_calibration_record(STOCK_ACTIVE_CALIBRATION_ADDRESS, &previous_active);
    const bool   active_valid  = calibration_record_is_valid(&previous_active, ADC_CALIBRATION_COEFFICIENT_COUNT);
    const bool   factory_valid = read_factory_calibration_record(&previous_factory);
    const size_t cell_bytes    = B6NEO_MAX_BALANCE_CELLS * sizeof(record.coefficient_bits[0]);
    if (active_valid || factory_valid)
    {
        memcpy(record.coefficient_bits,
               active_valid ? previous_active.coefficient_bits : previous_factory.coefficient_bits,
               cell_bytes);
    }
    if (!factory_valid)
    {
        return write_calibration_records(&record, &record);
    }
    adc_calibration_record_t factory = record;
    memcpy(factory.coefficient_bits, previous_factory.coefficient_bits, cell_bytes);
    return write_calibration_records(&record, &factory);
}
#endif

// -----------------------------------------------------------------------------
// Calibration Capture
// -----------------------------------------------------------------------------

/* 0x0800EA6C - Capture the factory fixture voltages, then the output current. */
#ifdef B6NEO_USE_OLD_FACTORY_CALIBRATION
static void step_factory_calibration(void)
{
    const calibration_step_t step = calibration_workflow.step;
    switch (step)
    {
    case CALIBRATION_STEP_QUALIFY_INPUTS:
        prepare_calibration_capture(CALIBRATION_MODE_FACTORY);
        break;
    case CALIBRATION_STEP_CAPTURE_BASELINE:
        if (collect_baseline_samples())
        {
            const uint32_t* sums = calibration_capture.adc_sums;
            set_candidate_coefficient(
                ADC_CAL_OUTPUT_VOLTAGE_GAIN,
                FACTORY_OUTPUT_REFERENCE_MV / (float)(sums[ADC1_RESULT_OUTPUT_VOLTAGE] / CALIBRATION_BASELINE_SAMPLES));
            set_candidate_coefficient(ADC_CAL_OUTPUT_CURRENT_ZERO,
                                      (float)(sums[ADC1_RESULT_OUTPUT_CURRENT] / CALIBRATION_BASELINE_SAMPLES));
            set_candidate_coefficient(
                ADC_CAL_INPUT_VOLTAGE_GAIN,
                FACTORY_INPUT_REFERENCE_MV / (float)(sums[ADC1_RESULT_INPUT_VOLTAGE] / CALIBRATION_BASELINE_SAMPLES));
            for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
            {
                set_candidate_coefficient(ADC_CAL_CELL_VOLTAGE_GAIN_FIRST + cell,
                                          FACTORY_CELL_REFERENCE_MV /
                                              (float)(sums[ADC1_RESULT_CELL_1 + cell] / CALIBRATION_BASELINE_SAMPLES));
            }
            for (unsigned index = 0; index < ADC_CALIBRATION_COEFFICIENT_COUNT; ++index)
            {
                if (!calibration_coefficient_is_valid(
                        index,
                        decode_coefficient(calibration_candidate.coefficient_bits[index])))
                {
                    calibration_workflow.status = CALIBRATION_STATUS_VERIFY_FAILED;
                    calibration_workflow.step   = CALIBRATION_STEP_FINISH;
                    return;
                }
            }
            calibration_capture.factory_completed |= FACTORY_CAPTURE_BASELINE;
            calibration_workflow.status      = CALIBRATION_STATUS_BASELINE_CAPTURED;
            calibration_workflow.step        = CALIBRATION_STEP_WAIT_FOR_VOLTAGE_CAPTURE;
            calibration_capture.sample_count = 0;
        }
        break;
    case CALIBRATION_STEP_WAIT_FOR_VOLTAGE_CAPTURE:
        if (charger_runtime_state.output_voltage_mv <= FACTORY_VOLTAGE_START_MAX_MV &&
            keypad_action == B6NEO_KEY_PA10_HOLD)
        {
            calibration_workflow.status = CALIBRATION_STATUS_VOLTAGE_CAPTURE_STARTED;
            start_factory_voltage_point(FACTORY_VOLTAGE_POINT_8V);
        }
        break;
    case CALIBRATION_STEP_CAPTURE_8V:
    case CALIBRATION_STEP_CAPTURE_16V:
    case CALIBRATION_STEP_CAPTURE_24V:
    case CALIBRATION_STEP_CAPTURE_27V:
        capture_factory_voltage_point((factory_voltage_point_id_t)(step - CALIBRATION_STEP_CAPTURE_8V));
        break;
    case CALIBRATION_STEP_WAIT_FOR_CURRENT_CAPTURE:
        if (keypad_action == B6NEO_KEY_PA10_HOLD)
        {
            calibration_workflow.status           = CALIBRATION_STATUS_CURRENT_CAPTURE_STARTED;
            calibration_workflow.step             = CALIBRATION_STEP_CAPTURE_CURRENT;
            calibration_capture.sample_count      = 0;
            calibration_capture.current_delta_sum = 0;
            keypad_action                         = B6NEO_KEY_NONE;
        }
        break;
    case CALIBRATION_STEP_CAPTURE_CURRENT:
        capture_factory_current();
        break;
    case CALIBRATION_STEP_FINISH:
        finish_calibration();
        break;
    default:
        break;
    }
}
#endif

/* 0x08029B78 - Accumulate ADC samples against the selected reference voltage. */
static void step_voltage_calibration(void)
{
    switch (calibration_workflow.step)
    {
    case CALIBRATION_STEP_QUALIFY_INPUTS:
        prepare_calibration_capture(CALIBRATION_MODE_VOLTAGE);
        break;
    case CALIBRATION_STEP_CAPTURE_BASELINE:
        if (collect_baseline_samples())
        {
            const uint32_t* sums = calibration_capture.adc_sums;
            if (charger_runtime_state.voltage_calibration_mode == VOLTAGE_CALIBRATION_CELLS)
            {
                for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
                {
                    set_candidate_coefficient(
                        ADC_CAL_CELL_VOLTAGE_GAIN_FIRST + cell,
                        voltage_calibration_editor.reference_mv[cell] /
                            (float)(sums[ADC1_RESULT_CELL_1 + cell] / CALIBRATION_BASELINE_SAMPLES));
                }
            }
            else
            {
                set_candidate_coefficient(ADC_CAL_OUTPUT_VOLTAGE_GAIN,
                                          voltage_calibration_editor.reference_mv[VOLTAGE_CALIBRATION_PACK_INDEX] /
                                              (float)(sums[ADC1_RESULT_OUTPUT_VOLTAGE] / CALIBRATION_BASELINE_SAMPLES));
            }
            calibration_workflow.status      = CALIBRATION_STATUS_BASELINE_CAPTURED;
            calibration_workflow.step        = CALIBRATION_STEP_SAVE_COEFFICIENTS;
            calibration_capture.sample_count = 0;
        }
        break;
    case CALIBRATION_STEP_FINISH:
        finish_calibration();
        break;
    default:
        break;
    }
}

#ifdef B6NEO_USE_OLD_FACTORY_CALIBRATION
static void start_factory_voltage_point(factory_voltage_point_id_t point)
{
    calibration_workflow.step = (calibration_step_t)(CALIBRATION_STEP_CAPTURE_8V + point);
    seed_output_pwm_from_voltage_ratio(factory_voltage_points[point].pwm_target_mv,
                                       &charger_runtime_state.output_pwm_compare,
                                       OUTPUT_PWM_PROFILE_50_KHZ);
    start_output_pwm_channels();
    if (point == FACTORY_VOLTAGE_POINT_8V)
    {
        set_charger_output_enable(OUTPUT_ENABLE_OFF);
    }
    calibration_capture.started_ms            = HAL_GetTick();
    calibration_capture.output_voltage_sum_mv = 0;
}

static void capture_factory_voltage_point(factory_voltage_point_id_t point)
{
    const factory_voltage_point_t* window    = &factory_voltage_points[point];
    const uint16_t                 output_mv = charger_runtime_state.output_voltage_mv;
    if (elapsed_hal_ticks(calibration_capture.started_ms) >= FACTORY_VOLTAGE_SETTLE_MS &&
        output_mv > window->minimum_exclusive_mv && output_mv < window->maximum_exclusive_mv)
    {
        const float sample_mv = (float)adc1_get_scaled_result(ADC1_RESULT_OUTPUT_VOLTAGE) *
                                decode_coefficient(calibration_candidate.coefficient_bits[ADC_CAL_OUTPUT_VOLTAGE_GAIN]);
        const float sum_mv    = (float)calibration_capture.output_voltage_sum_mv + sample_mv;
        calibration_capture.output_voltage_sum_mv = (uint32_t)(sum_mv < 0.0f ? -sum_mv : sum_mv);
        ++calibration_capture.sample_count;
    }
    if (elapsed_hal_ticks(calibration_capture.started_ms) < FACTORY_VOLTAGE_CAPTURE_MS)
    {
        return;
    }

    const uint8_t sample_count       = calibration_capture.sample_count;
    calibration_capture.sample_count = 0;
    if (sample_count <= FACTORY_VOLTAGE_SAMPLE_THRESHOLD)
    {
        calibration_workflow.status = window->timeout_status;
        calibration_workflow.step   = CALIBRATION_STEP_FINISH;
        return;
    }

    uint16_t* measured_mv = calibration_capture.measured_output_mv;
    measured_mv[point]    = (uint16_t)(calibration_capture.output_voltage_sum_mv / sample_count);
    calibration_capture.factory_completed |= (uint8_t)(1u << point);
    calibration_workflow.status = CALIBRATION_STATUS_VOLTAGE_POINT_CAPTURED;
    if (point < FACTORY_VOLTAGE_POINT_27V)
    {
        start_factory_voltage_point((factory_voltage_point_id_t)(point + 1));
        return;
    }

    const float low_range_ratio =
        (measured_mv[FACTORY_VOLTAGE_POINT_16V] - measured_mv[FACTORY_VOLTAGE_POINT_8V]) / 8000.0f;
    const float high_range_ratio =
        (measured_mv[FACTORY_VOLTAGE_POINT_27V] - measured_mv[FACTORY_VOLTAGE_POINT_24V]) / 3000.0f;
    /* The stock firmware reflects ratios above unity around 1.0. */
    set_candidate_coefficient(ADC_CAL_OUTPUT_VOLTAGE_8_TO_16_V_CORRECTION,
                              low_range_ratio > 1.0f ? 2.0f - low_range_ratio : low_range_ratio);
    set_candidate_coefficient(ADC_CAL_OUTPUT_VOLTAGE_24_TO_27_V_CORRECTION,
                              high_range_ratio > 1.0f ? 2.0f - high_range_ratio : high_range_ratio);
    calibration_workflow.step = CALIBRATION_STEP_WAIT_FOR_CURRENT_CAPTURE;
    enable_output_power_stage();
}

static void capture_factory_current(void)
{
    const float zero_count    = decode_coefficient(calibration_candidate.coefficient_bits[ADC_CAL_OUTPUT_CURRENT_ZERO]);
    const float current_delta = (float)adc1_get_scaled_result(ADC1_RESULT_OUTPUT_CURRENT) - zero_count;
    /* The stock float-to-unsigned helper drops the sign before truncating each sum. */
    const float delta_sum                 = (float)calibration_capture.current_delta_sum + current_delta;
    calibration_capture.current_delta_sum = (uint32_t)(delta_sum < 0.0f ? -delta_sum : delta_sum);
    if (++calibration_capture.sample_count < CALIBRATION_BASELINE_SAMPLES)
    {
        return;
    }

    const float mean_current_delta   = (float)(calibration_capture.current_delta_sum / CALIBRATION_BASELINE_SAMPLES);
    const float default_current_gain = decode_coefficient(default_coefficient_bits[ADC_CAL_OUTPUT_CURRENT_GAIN]);
    const float measured_current_ma  = mean_current_delta * default_current_gain;
    if (measured_current_ma > 1200 && measured_current_ma < 2800)
    {
        set_candidate_coefficient(ADC_CAL_OUTPUT_CURRENT_GAIN, FACTORY_CURRENT_REFERENCE_MA / mean_current_delta);
        calibration_capture.factory_completed |= FACTORY_CAPTURE_CURRENT;
        calibration_workflow.status = CALIBRATION_STATUS_CURRENT_CAPTURED;
        calibration_workflow.step   = CALIBRATION_STEP_SAVE_COEFFICIENTS;
    }
    else
    {
        calibration_workflow.status = CALIBRATION_STATUS_CURRENT_OUT_OF_RANGE;
        calibration_workflow.step   = CALIBRATION_STEP_CURRENT_OUT_OF_RANGE;
    }
    calibration_capture.sample_count = 0;
    stop_charger_output_and_clear_mode();
}
#endif

/* 0x0800E0E4 - Clear the workflow when leaving a calibration screen. */
static void reset_calibration_state_and_stop_output(void)
{
    calibration_workflow.mode                     = CALIBRATION_MODE_IDLE;
    calibration_workflow.status                   = CALIBRATION_STATUS_IDLE;
    calibration_workflow.step                     = CALIBRATION_STEP_QUALIFY_INPUTS;
    calibration_workflow.save_verification_failed = false;
    stop_charger_output_and_clear_mode();
}

static void finish_calibration(void)
{
    calibration_workflow.mode = CALIBRATION_MODE_IDLE;
    stop_charger_output_and_clear_mode();
    calibration_workflow.save_verification_failed = false;
}

static void prepare_calibration_capture(calibration_mode_t mode)
{
    set_charger_output_enable(OUTPUT_ENABLE_OFF);
    const bool ready = qualify_calibration_voltage_inputs(mode);
    if (ready)
    {
        /* Keep the previous validated coefficients live until the candidate has been saved and verified. */
        calibration_candidate = adc_calibration_table;
#ifdef B6NEO_USE_OLD_FACTORY_CALIBRATION
        calibration_capture.factory_completed = 0;
#endif
        calibration_capture.sample_count = 0;
        memset(calibration_capture.adc_sums, 0, sizeof(calibration_capture.adc_sums));
        calibration_workflow.step = CALIBRATION_STEP_CAPTURE_BASELINE;
    }
    stop_charger_output_and_clear_mode();
}

static bool collect_baseline_samples(void)
{
    set_charger_output_enable(OUTPUT_ENABLE_OFF);
    for (unsigned slot = ADC1_RESULT_CELL_1; slot <= ADC1_RESULT_OUTPUT_CURRENT; ++slot)
    {
        calibration_capture.adc_sums[slot] += adc1_get_scaled_result(slot);
    }
    return ++calibration_capture.sample_count >= CALIBRATION_BASELINE_SAMPLES;
}

/* 0x0801C0DC - Require 101 consecutive passes. Any range failure restarts that count. */
static bool qualify_calibration_voltage_inputs(calibration_mode_t mode)
{
    const calibration_range_t range = check_calibration_voltage_ranges(mode);
    if (range == CALIBRATION_RANGE_OK)
    {
        if (++calibration_capture.sample_count <= CALIBRATION_QUALIFY_PASS_THRESHOLD)
        {
            return false;
        }
        memset(calibration_capture.range_failure_count, 0, sizeof(calibration_capture.range_failure_count));
        return true;
    }

    calibration_capture.sample_count = 0;
    if (++calibration_capture.range_failure_count[range] >= CALIBRATION_RANGE_FAILURE_LIMIT)
    {
        static const calibration_status_t range_status[CALIBRATION_RANGE_COUNT] = {
            [CALIBRATION_RANGE_CELL]   = CALIBRATION_STATUS_CELL_INPUT_RANGE,
            [CALIBRATION_RANGE_OUTPUT] = CALIBRATION_STATUS_OUTPUT_RANGE,
            [CALIBRATION_RANGE_INPUT]  = CALIBRATION_STATUS_INPUT_RANGE,
        };
        calibration_workflow.status = range_status[range];
        calibration_workflow.mode   = CALIBRATION_MODE_IDLE;
        memset(calibration_capture.range_failure_count, 0, sizeof(calibration_capture.range_failure_count));
    }
    return false;
}

/* 0x0800E7E4 - Qualify raw inputs using the ROM defaults for every calibration mode. */
static calibration_range_t check_calibration_voltage_ranges(calibration_mode_t mode)
{
    const bool    factory      = mode == CALIBRATION_MODE_FACTORY;
    const uint8_t voltage_mode = charger_runtime_state.voltage_calibration_mode;
    if (factory)
    {
        const float input_mv = (float)adc1_get_scaled_result(ADC1_RESULT_INPUT_VOLTAGE) *
                               decode_coefficient(default_coefficient_bits[ADC_CAL_INPUT_VOLTAGE_GAIN]);
        if (input_mv < 18000 || input_mv > 22000)
        {
            return CALIBRATION_RANGE_INPUT;
        }
    }
    if (factory || voltage_mode == VOLTAGE_CALIBRATION_PACK)
    {
        const float    output_mv         = (float)adc1_get_scaled_result(ADC1_RESULT_OUTPUT_VOLTAGE) *
                                           decode_coefficient(default_coefficient_bits[ADC_CAL_OUTPUT_VOLTAGE_GAIN]);
        const unsigned minimum_output_mv = factory ? 20000 : 2000;
        if (output_mv < minimum_output_mv || output_mv > 27200)
        {
            return CALIBRATION_RANGE_OUTPUT;
        }
    }
    if (voltage_mode == VOLTAGE_CALIBRATION_CELLS)
    {
        for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
        {
            const float cell_mv = (float)adc1_get_scaled_result(ADC1_RESULT_CELL_1 + cell) *
                                  decode_coefficient(default_coefficient_bits[ADC_CAL_CELL_VOLTAGE_GAIN_FIRST + cell]);
            if (cell_mv < 3200 || cell_mv > 5200)
            {
                return CALIBRATION_RANGE_CELL;
            }
        }
    }
    return CALIBRATION_RANGE_OK;
}

// -----------------------------------------------------------------------------
// Flash Record Helpers
// -----------------------------------------------------------------------------

static bool load_calibration_record(uint32_t flash_address, unsigned coefficient_count)
{
    if (coefficient_count == 0 || coefficient_count > ADC_CALIBRATION_COEFFICIENT_COUNT)
    {
        return false;
    }
    adc_calibration_record_t record;
    read_calibration_record(flash_address, &record);
    if (!calibration_record_is_valid(&record, coefficient_count))
    {
        return false;
    }
    /* A legacy short record stores its checksum where the next coefficient would be. */
    for (unsigned index = coefficient_count; index < ADC_CALIBRATION_COEFFICIENT_COUNT; ++index)
    {
        record.coefficient_bits[index] = default_coefficient_bits[index];
    }
    apply_calibration_record(&record);
    return true;
}

static void apply_calibration_record(const adc_calibration_record_t* record)
{
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    adc_calibration_table = *record;
    __set_PRIMASK(interrupt_mask);
}

static void read_calibration_record(uint32_t flash_address, adc_calibration_record_t* record)
{
    uint16_t record_halfwords[sizeof(*record) / sizeof(uint16_t)];
    copy_flash_halfwords(record_halfwords, (const uint16_t*)(uintptr_t)flash_address, sizeof(record_halfwords));
    memcpy(record, record_halfwords, sizeof(*record));
}

static bool calibration_record_is_valid(const adc_calibration_record_t* record, unsigned coefficient_count)
{
    const uint8_t* record_bytes        = (const uint8_t*)record;
    unsigned       erased_prefix_bytes = 0;
    /* A stock call with 14 coefficients checks only the first 14 bytes for erased data. */
    for (unsigned index = 0; index < coefficient_count; ++index)
    {
        if (!calibration_coefficient_is_valid(index, decode_coefficient(record->coefficient_bits[index])))
        {
            return false;
        }
        if (record_bytes[index] == UINT8_MAX)
        {
            ++erased_prefix_bytes;
        }
    }

    const uint32_t stored_check_bits = coefficient_count == ADC_CALIBRATION_COEFFICIENT_COUNT
                                           ? record->check_bits
                                           : record->coefficient_bits[coefficient_count];
    return erased_prefix_bytes < coefficient_count / 2 &&
           decode_coefficient(stored_check_bits) == calibration_check_value(record, coefficient_count);
}

static bool calibration_coefficient_is_valid(unsigned index, float coefficient)
{
    /* 12-bit current ADC results are shifted by four. The zero-current point is near midscale. */
    if (index == ADC_CAL_OUTPUT_CURRENT_ZERO)
    {
        return coefficient >= 24576.0f && coefficient <= 40960.0f;
    }
    if (index == ADC_CAL_OUTPUT_CURRENT_GAIN)
    {
        /* Accommodate the factory fixture's 1.2–2.8 A qualification window at a 2 A reference. */
        return coefficient >= 0.30f && coefficient <= 0.85f;
    }
    const float nominal = decode_coefficient(default_coefficient_bits[index]);
    if (index <= ADC_CAL_OUTPUT_VOLTAGE_GAIN)
    {
        /* These gains set the live cell, input and output protection thresholds. */
        return coefficient >= nominal * 0.90f && coefficient <= nominal * 1.10f;
    }
    return coefficient >= nominal * 0.75f && coefficient <= nominal * 1.25f;
}

static float calibration_check_value(const adc_calibration_record_t* record, unsigned coefficient_count)
{
    float sum = 0.0f;
    for (unsigned index = 0; index < coefficient_count; ++index)
    {
        sum += decode_coefficient(record->coefficient_bits[index]);
    }
    return (float)((double)sum + 8.888888);
}

static uint8_t calibration_page_validity(uint32_t page_address)
{
    adc_calibration_record_t record;
    read_calibration_record(page_address, &record);
    const uint8_t factory =
        calibration_record_is_valid(&record, ADC_CALIBRATION_COEFFICIENT_COUNT) ? CALIBRATION_FACTORY_VALID : 0;
    read_calibration_record(page_address + CALIBRATION_ACTIVE_OFFSET, &record);
    const uint8_t active =
        calibration_record_is_valid(&record, ADC_CALIBRATION_COEFFICIENT_COUNT) ? CALIBRATION_ACTIVE_VALID : 0;
    return factory | active;
}

static uint8_t calibration_backup_validity(void)
{
    const uint8_t* backup = (const uint8_t*)(uintptr_t)CALIBRATION_BACKUP_ADDRESS;
    uint16_t       stored;
    memcpy(&stored, backup + CALIBRATION_BACKUP_CHECK_OFFSET, sizeof(stored));
    return stored == fletcher16(backup, CALIBRATION_BACKUP_CHECK_OFFSET)
               ? calibration_page_validity(CALIBRATION_BACKUP_ADDRESS)
               : 0;
}

static bool back_up_calibration_page(void)
{
    const uint8_t*           primary  = (const uint8_t*)(uintptr_t)STOCK_FACTORY_CALIBRATION_ADDRESS;
    const uint16_t           checksum = fletcher16(primary, CALIBRATION_BACKUP_CHECK_OFFSET);
    const flash_page_patch_t patch    = {CALIBRATION_BACKUP_CHECK_OFFSET, sizeof(checksum), &checksum};
    flash_write_status =
        replace_internal_flash_page(CALIBRATION_BACKUP_ADDRESS, STOCK_FACTORY_CALIBRATION_ADDRESS, &patch, 1, NULL, 0);
    if (flash_write_status == HAL_OK)
    {
        const uint8_t* backup = (const uint8_t*)(uintptr_t)CALIBRATION_BACKUP_ADDRESS;
        uint16_t       stored;
        memcpy(&stored, backup + CALIBRATION_BACKUP_CHECK_OFFSET, sizeof(stored));
        if (stored != checksum || stored != fletcher16(backup, CALIBRATION_BACKUP_CHECK_OFFSET) ||
            memcmp(backup, primary, CALIBRATION_BACKUP_CHECK_OFFSET) != 0)
        {
            flash_write_status = HAL_ERROR;
        }
    }
    return flash_write_status == HAL_OK;
}

static bool write_calibration_page(adc_calibration_record_t* record, bool update_factory)
{
    return write_calibration_records(record, update_factory ? record : NULL);
}

static bool seal_calibration_record(adc_calibration_record_t* record)
{
    const float check = calibration_check_value(record, ADC_CALIBRATION_COEFFICIENT_COUNT);
    memcpy(&record->check_bits, &check, sizeof(check));
    return calibration_record_is_valid(record, ADC_CALIBRATION_COEFFICIENT_COUNT);
}

static bool write_calibration_records(adc_calibration_record_t* active, adc_calibration_record_t* factory)
{
    if (!seal_calibration_record(active) || (factory != NULL && factory != active && !seal_calibration_record(factory)))
    {
        flash_write_status = HAL_ERROR;
        return false;
    }

#if B6NEO_DEBUG
    if (internal_flash_is_frozen())
    {
        flash_write_status = HAL_OK;
        return true;
    }
#endif
    const uint8_t backup  = calibration_backup_validity();
    const uint8_t primary = calibration_page_validity(STOCK_FACTORY_CALIBRATION_ADDRESS);
    if (backup != 0 && (primary == 0 || (backup == CALIBRATION_BOTH_VALID && primary != backup)))
    {
        /* Boot recovery owns the only complete copy. A calibration save must leave it intact. */
        flash_write_status = HAL_BUSY;
        return false;
    }
    if (!back_up_calibration_page())
    {
        return false;
    }
    const flash_page_patch_t patches[] = {
        {CALIBRATION_ACTIVE_OFFSET, sizeof(*active), active},
        {0, sizeof(*factory), factory},
    };
    flash_write_status           = replace_internal_flash_page(STOCK_FACTORY_CALIBRATION_ADDRESS,
                                                               STOCK_FACTORY_CALIBRATION_ADDRESS,
                                                               patches,
                                                               factory != NULL ? 2 : 1,
                                                               calibration_commit_offsets,
                                                               2);
    primary_calibration_validity = calibration_page_validity(STOCK_FACTORY_CALIBRATION_ADDRESS);
    return flash_write_status == HAL_OK;
}

// -----------------------------------------------------------------------------
// ADC Coefficient Access
// -----------------------------------------------------------------------------

float decode_calibration_coefficient(unsigned coefficient_index)
{
    return decode_coefficient(live_coefficient_bits()[coefficient_index]);
}

static const uint32_t* live_coefficient_bits(void)
{
#ifndef B6NEO_USE_OLD_FACTORY_CALIBRATION
    if (factory_calibration_uses_defaults())
    {
        return default_coefficient_bits;
    }
#endif
    return adc_calibration_table.coefficient_bits;
}

float calibrated_adc_voltage_mv(adc1_result_slot_t result_slot, unsigned calibration_index)
{
    return (float)adc1_get_scaled_result(result_slot) * decode_calibration_coefficient(calibration_index);
}

static float decode_coefficient(uint32_t bits)
{
    float coefficient;
    memcpy(&coefficient, &bits, sizeof(coefficient));
    return coefficient;
}

static void set_candidate_coefficient(unsigned index, float coefficient)
{
    memcpy(&calibration_candidate.coefficient_bits[index], &coefficient, sizeof(coefficient));
}

// -----------------------------------------------------------------------------
// Diagnostics and Debug Input
// -----------------------------------------------------------------------------

bool read_factory_calibration_record(adc_calibration_record_t* record)
{
    read_calibration_record(STOCK_FACTORY_CALIBRATION_ADDRESS, record);
    return calibration_record_is_valid(record, ADC_CALIBRATION_COEFFICIENT_COUNT);
}

calibration_flash_status_t read_calibration_flash_status(void)
{
    const uint8_t  primary = calibration_page_validity(STOCK_FACTORY_CALIBRATION_ADDRESS);
    const uint8_t* backup  = (const uint8_t*)(uintptr_t)CALIBRATION_BACKUP_ADDRESS;
    uint16_t       stored;
    memcpy(&stored, backup + CALIBRATION_BACKUP_CHECK_OFFSET, sizeof(stored));
    const bool      checksum_valid = stored == fletcher16(backup, CALIBRATION_BACKUP_CHECK_OFFSET);
    const uint8_t   records        = checksum_valid ? calibration_page_validity(CALIBRATION_BACKUP_ADDRESS) : 0;
    const uint32_t* live           = live_coefficient_bits();
    return (calibration_flash_status_t){
        .factory_valid               = (primary & CALIBRATION_FACTORY_VALID) != 0,
        .active_valid                = (primary & CALIBRATION_ACTIVE_VALID) != 0,
        .backup_checksum_valid       = checksum_valid,
        .backup_factory_valid        = (records & CALIBRATION_FACTORY_VALID) != 0,
        .backup_active_valid         = (records & CALIBRATION_ACTIVE_VALID) != 0,
        .backup_factory_matches_live = (records & CALIBRATION_FACTORY_VALID) != 0 &&
                                       memcmp(backup, live, sizeof(adc_calibration_table.coefficient_bits)) == 0,
        .backup_active_matches_live =
            (records & CALIBRATION_ACTIVE_VALID) != 0 &&
            memcmp(backup + CALIBRATION_ACTIVE_OFFSET, live, sizeof(adc_calibration_table.coefficient_bits)) == 0,
        .backup_matches_primary = checksum_valid && memcmp(backup,
                                                           (const void*)(uintptr_t)STOCK_FACTORY_CALIBRATION_ADDRESS,
                                                           CALIBRATION_BACKUP_CHECK_OFFSET) == 0,
    };
}

#if B6NEO_DEBUG
bool debug_set_voltage_calibration_reference(int32_t millivolts)
{
    const uint8_t  mode = charger_runtime_state.voltage_calibration_mode;
    const unsigned row  = voltage_calibration_editor.selected_item;
    const bool     pack = mode == VOLTAGE_CALIBRATION_PACK;
    if ((pack && row != VOLTAGE_CALIBRATION_PACK_REFERENCE_ROW) ||
        (!pack && (mode != VOLTAGE_CALIBRATION_CELLS || row >= B6NEO_MAX_BALANCE_CELLS)) ||
        calibration_workflow.mode != CALIBRATION_MODE_IDLE || millivolts < 0 ||
        millivolts > (pack ? PACK_REFERENCE_MAX_MV : CELL_REFERENCE_MAX_MV))
    {
        return false;
    }
    voltage_calibration_editor.reference_mv[pack ? VOLTAGE_CALIBRATION_PACK_INDEX : row] = (uint16_t)millivolts;
    voltage_calibration_editor.editing_value                                             = false;
    return true;
}
#endif

#ifdef B6NEO_USE_OLD_FACTORY_CALIBRATION
static void change_output_debug_setting(bool increase)
{
    switch (output_debug.selected_control)
    {
    case OUTPUT_DEBUG_BUCK_COMPARE:
        if (increase && output_debug.buck_compare_ticks < output_pwm_state.period_ticks)
        {
            ++output_debug.buck_compare_ticks;
        }
        else if (!increase && output_debug.buck_compare_ticks > OUTPUT_DEBUG_MIN_COMPARE_TICKS)
        {
            --output_debug.buck_compare_ticks;
        }
        board_write_pwm_compare(&output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL, output_debug.buck_compare_ticks);
        break;
    case OUTPUT_DEBUG_BOOST_COMPARE:
        if (increase && output_debug.boost_compare_ticks < output_pwm_state.period_ticks)
        {
            ++output_debug.boost_compare_ticks;
        }
        else if (!increase && output_debug.boost_compare_ticks > OUTPUT_DEBUG_MIN_COMPARE_TICKS)
        {
            --output_debug.boost_compare_ticks;
        }
        board_write_pwm_compare(&output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL, output_debug.boost_compare_ticks);
        break;
    case OUTPUT_DEBUG_VOLTAGE_SETPOINT:
        if (increase && output_debug.voltage_setpoint_mv < OUTPUT_DEBUG_MAX_SETPOINT_MV &&
            charger_runtime_state.output_voltage_mv < OUTPUT_DEBUG_MAX_MEASURED_MV)
        {
            output_debug.voltage_setpoint_mv += OUTPUT_DEBUG_SETPOINT_STEP_MV;
        }
        else if (!increase && output_debug.voltage_setpoint_mv > OUTPUT_DEBUG_MIN_SETPOINT_MV)
        {
            output_debug.voltage_setpoint_mv -= OUTPUT_DEBUG_SETPOINT_STEP_MV;
        }
        seed_output_pwm_from_voltage_ratio(output_debug.voltage_setpoint_mv,
                                           &charger_runtime_state.output_pwm_compare,
                                           OUTPUT_PWM_PROFILE_50_KHZ);
        output_debug.buck_compare_ticks  = output_pwm_state.last_ccr2;
        output_debug.boost_compare_ticks = output_pwm_state.last_ccr1;
        break;
    case OUTPUT_DEBUG_PWM_ENABLE:
        output_debug.pwm_enabled = increase;
        if (increase)
        {
            start_output_pwm_channels();
        }
        else
        {
            stop_output_pwm_channels();
        }
        break;
    case OUTPUT_DEBUG_RELAY_ENABLE:
        output_debug.relay_enabled = increase && enable_output_power_stage();
        if (!increase)
        {
            set_charger_output_enable(OUTPUT_ENABLE_OFF);
        }
        break;
    case OUTPUT_DEBUG_CONTROL_COUNT:
        break;
    }
}
#endif
