/* Multimeter-assisted factory calibration. Foreground owns the UI and flash writes.
 * SysTick owns the timed capture, and the ADC current callback can shut the output down. */

#include "factory_calibration.h"

#ifndef B6NEO_USE_OLD_FACTORY_CALIBRATION
#include "calibration.h"
#include "charge_mgnt.h"
#include "hw_self_test.h"
#include "init.h"
#include "middle/adc.h"
#include "middle/board_outputs.h"
#include "middle/flash_nvm.h"
#include "middle/pwm.h"
#include "middle/usb_cdc.h"
#include "nvm_config.h"
#include "screens.h"
#include "src/lv_misc/lv_printf.h"
#include "ui_fonts.h"

#include <string.h>

// -----------------------------------------------------------------------------
// Configuration
// -----------------------------------------------------------------------------

enum
{
    TARGET_MV                = 4000,
    MAX_OUTPUT_MV            = 4800,
    MAX_START_OUTPUT_MV      = 3000,
    MIN_CAPTURE_OUTPUT_MV    = 3200,
    MAX_LOADED_CURRENT_MA    = 900,
    MIN_LOADED_CURRENT_MA    = 200,
    NO_LOAD_CURRENT_MA       = 50,
    ZERO_OUTPUT_MAX_MV       = 250,
    SAMPLE_FROM_MS           = 300,
    CAPTURE_MS               = 500,
    DISCHARGE_MS             = 200,
    ZERO_SETTLE_MS           = 20,
    ZERO_CAPTURE_MS          = 60,
    MAX_OUTPUT_ON_MS         = 120000,
    REBOOT_NOTICE_MS         = 2000,
    INPUT_REFERENCE_STEP_MV  = 100,
    OUTPUT_REFERENCE_STEP_MV = 10,
    BALANCE_CONTACT_MV       = 2500,
    BALANCE_STEADY_MS        = 100,
    BALANCE_FILTER_DIVISOR   = 4,
    BALANCE_MAX_DELTA_COUNTS = 32,
    BALANCE_ALL_CAPTURED     = (1u << B6NEO_MAX_BALANCE_CELLS) - 1u,
};

// -----------------------------------------------------------------------------
// Types
// -----------------------------------------------------------------------------

typedef enum
{
    WIZARD_CLOSED,
    WIZARD_CONNECT_LOAD,
    WIZARD_CONFIRM_OUTPUT,
    WIZARD_FIRST_WAIT,
    WIZARD_FIRST_CAPTURE,
    WIZARD_REFERENCES,
    WIZARD_FINAL_CAPTURE,
    WIZARD_DISCHARGE,
    WIZARD_ZERO_CAPTURE,
    WIZARD_SAVE,
    WIZARD_SAVED,
    WIZARD_FAILED,
} wizard_phase_t;

typedef enum
{
    WIZARD_INPUT_REFERENCE,
    WIZARD_OUTPUT_REFERENCE,
    WIZARD_CALIBRATE,
    WIZARD_ROW_COUNT,
} wizard_row_t;

typedef struct
{
    uint32_t input;
    uint32_t output;
    uint32_t current;
    unsigned count;
} wizard_samples_t;

typedef struct
{
    int32_t  filtered_count;
    int32_t  filtered_delta;
    uint32_t steady_since_ms;
    bool     steady;
} balance_filter_t;

// -----------------------------------------------------------------------------
// Wizard State
// -----------------------------------------------------------------------------

static volatile wizard_phase_t phase;
static wizard_phase_t          displayed_phase;
static uint32_t                phase_started_ms;
static uint32_t                output_started_ms;
static uint16_t                buck_compare;
static uint16_t                references_mv[2];
static wizard_samples_t        samples;
static wizard_samples_t        loaded_samples;
static balance_filter_t        balance_filters[B6NEO_MAX_BALANCE_CELLS];
static uint32_t                staged_balance_counts[B6NEO_MAX_BALANCE_CELLS];
static volatile uint8_t        staged_balance_mask;
static volatile bool           balance_sweep_started;
static volatile bool           load_not_detected;
static uint8_t                 displayed_balance_mask;
static wizard_row_t            selected_row;
static bool                    editing_reference;
static lv_obj_t*               root;
static lv_obj_t*               heading;
static lv_obj_t*               modal;
static lv_obj_t*               modal_text;
static lv_obj_t*               modal_ok;
static lv_obj_t*               rows[WIZARD_ROW_COUNT];
static lv_obj_t*               balance_caption;
static lv_obj_t*               balance_status;
static char                    reference_text[2][24];
static char                    balance_status_text[2 * B6NEO_MAX_BALANCE_CELLS];
static lv_style_t              label_style;

// -----------------------------------------------------------------------------
// Function Prototypes
// -----------------------------------------------------------------------------

static void     draw_wizard(wizard_phase_t screen_phase);
static void     refresh_reference_rows(void);
static void     refresh_balance_status(void);
static void     request_final_capture(void);
static void     sample_balance_sweep(uint32_t now, float output_mv, unsigned balance_contacts);
static unsigned count_balance_contacts(void);
static void     start_output(void);
static void     stop_output(void);
static void     fail_wizard(void);
static void     regulate_buck(uint16_t input_mv, uint16_t output_mv);
static bool     readings_safe_for_output(void);
static float    voltage_mv(adc1_result_slot_t slot, unsigned coefficient);
static float    default_current_ma(float count);
static void     reboot_from_wizard(void);

// -----------------------------------------------------------------------------
// Wizard Entry, Update, and Input
// -----------------------------------------------------------------------------

void open_factory_calibration_wizard(lv_obj_t* screen)
{
    root                   = screen;
    phase                  = WIZARD_CONNECT_LOAD;
    selected_row           = WIZARD_INPUT_REFERENCE;
    editing_reference      = false;
    staged_balance_mask    = 0;
    balance_sweep_started  = false;
    load_not_detected      = false;
    displayed_balance_mask = UINT8_MAX;
    memset(balance_filters, 0, sizeof(balance_filters));
    lv_style_copy(&label_style, &lv_style_plain);
    label_style.text.font  = B6NEO_SMALL_FONT;
    label_style.text.color = LV_COLOR_BLACK;
    /* Allocate the controls before any output can turn on. Subsequent screens reuse them. */
    heading = lv_label_create(root, NULL);
    modal   = lv_obj_create(root, NULL);
    if (heading == NULL || modal == NULL)
    {
        phase = WIZARD_CLOSED;
        return;
    }
    lv_obj_set_style(heading, &label_style);
    lv_label_set_static_text(heading, "Factory calibration");
    lv_obj_align(heading, root, LV_ALIGN_IN_TOP_MID, 0, 8);
    for (unsigned row = 0; row < WIZARD_ROW_COUNT; ++row)
    {
        rows[row] = lv_label_create(root, heading);
        if (rows[row] == NULL)
        {
            phase = WIZARD_CLOSED;
            return;
        }
    }
    lv_obj_set_style(modal, &lv_style_pretty);
    lv_obj_set_size(modal, 149, 94);
    lv_obj_align(modal, root, LV_ALIGN_CENTER, 0, 0);
    modal_text      = lv_label_create(modal, heading);
    modal_ok        = lv_label_create(modal, heading);
    balance_caption = lv_label_create(root, heading);
    balance_status  = lv_label_create(root, heading);
    if (modal_text == NULL || modal_ok == NULL || balance_caption == NULL || balance_status == NULL)
    {
        phase = WIZARD_CLOSED;
        return;
    }
    lv_label_set_static_text(balance_caption, "Bal.Inp.Det.");
    lv_obj_align(balance_caption, root, LV_ALIGN_IN_TOP_LEFT, 8, 91);
    lv_label_set_align(modal_text, LV_LABEL_ALIGN_CENTER);
    lv_label_set_static_text(modal_ok, "[ OK ]");
    lv_obj_align(modal_ok, modal, LV_ALIGN_IN_BOTTOM_MID, 0, -8);
    draw_wizard(WIZARD_CONNECT_LOAD);
}

void update_factory_calibration_wizard(void)
{
    wizard_phase_t current = phase;
    if (current == WIZARD_CLOSED)
    {
        return;
    }
    if (current >= WIZARD_FIRST_CAPTURE && current <= WIZARD_ZERO_CAPTURE &&
        (charger_fault_is_active() || calibration_workflow.mode != CALIBRATION_MODE_FACTORY))
    {
        fail_wizard();
        current = WIZARD_FAILED;
    }
    const bool waiting = current == WIZARD_FIRST_CAPTURE || (current >= WIZARD_FINAL_CAPTURE && current <= WIZARD_SAVE);
    const wizard_phase_t screen_phase = waiting ? WIZARD_FIRST_WAIT : current;
    if (screen_phase != displayed_phase)
    {
        draw_wizard(screen_phase);
    }
    if (current == WIZARD_REFERENCES)
    {
        refresh_balance_status();
    }
    if (current == WIZARD_FIRST_WAIT)
    {
        /* Present Wait before turning on the output. This runs after the keypad callback. */
        lv_refr_now(NULL);
        start_output();
    }
    else if (current == WIZARD_SAVE)
    {
        /* The meter reading and final capture cannot be simultaneous. Keep the input source
         * steady between measuring it and confirming the capture. */
        const bool saved = !charger_fault_is_active() &&
                           save_factory_calibration_measurements(
                               references_mv[WIZARD_INPUT_REFERENCE],
                               references_mv[WIZARD_OUTPUT_REFERENCE],
                               (float)loaded_samples.input / loaded_samples.count,
                               (float)loaded_samples.output / loaded_samples.count,
                               (float)loaded_samples.current / loaded_samples.count,
                               (float)samples.current / samples.count,
                               staged_balance_mask == BALANCE_ALL_CAPTURED ? staged_balance_counts : NULL);
        phase_started_ms = HAL_GetTick();
        phase            = saved ? WIZARD_SAVED : WIZARD_FAILED;
    }
    else if (current == WIZARD_SAVED && HAL_GetTick() - phase_started_ms >= REBOOT_NOTICE_MS)
    {
#if B6NEO_DEBUG
        if (internal_flash_is_frozen())
        {
            return;
        }
#endif
        reboot_from_wizard();
    }
}

void handle_factory_calibration_key(b6neo_keypad_action_t action)
{
    const wizard_phase_t current = phase;
    if (action == B6NEO_KEY_PC15_HOLD && current != WIZARD_CLOSED && current != WIZARD_SAVE && current != WIZARD_SAVED)
    {
        reboot_from_wizard();
        return;
    }
    if (action == B6NEO_KEY_PC15_TAP)
    {
        switch (current)
        {
        case WIZARD_CONNECT_LOAD:
            phase = WIZARD_CONFIRM_OUTPUT;
            break;
        case WIZARD_CONFIRM_OUTPUT:
            phase = WIZARD_FIRST_WAIT;
            break;
        case WIZARD_REFERENCES:
            if (selected_row == WIZARD_CALIBRATE)
            {
                request_final_capture();
            }
            else
            {
                editing_reference = !editing_reference;
                refresh_reference_rows();
            }
            break;
        case WIZARD_FAILED:
            reboot_from_wizard();
            break;
        case WIZARD_SAVED:
#if B6NEO_DEBUG
            if (internal_flash_is_frozen())
            {
                reboot_from_wizard();
            }
#endif
            break;
        default:
            break;
        }
        return;
    }
    if (current != WIZARD_REFERENCES)
    {
        return;
    }
    const bool up   = action == B6NEO_KEY_PA10_TAP || action == B6NEO_KEY_PA10_HOLD;
    const bool down = action == B6NEO_KEY_PC14_TAP || action == B6NEO_KEY_PC14_HOLD;
    if (!up && !down)
    {
        return;
    }
    if (editing_reference)
    {
        const bool held = action == B6NEO_KEY_PA10_HOLD || action == B6NEO_KEY_PC14_HOLD;
        /* The wizard is intended for low-cost meters. The input reading is useful at 0.1 V precision. */
        const int step_mv = selected_row == WIZARD_INPUT_REFERENCE ? INPUT_REFERENCE_STEP_MV : OUTPUT_REFERENCE_STEP_MV;
        const int next    = references_mv[selected_row] + (up ? step_mv : -step_mv);
        const int lower =
            selected_row == WIZARD_INPUT_REFERENCE ? B6NEO_INPUT_PRESENT_THRESHOLD_MV : MIN_CAPTURE_OUTPUT_MV;
        const int upper = selected_row == WIZARD_INPUT_REFERENCE ? B6NEO_DC_INPUT_MAXIMUM_MV : MAX_OUTPUT_MV;
        if (next >= lower && next <= upper)
        {
            references_mv[selected_row] = (uint16_t)next;
        }
        if (held)
        {
            keypad_hold_rearm_request = 1;
        }
    }
    else
    {
        selected_row = (selected_row + (up ? WIZARD_ROW_COUNT - 1 : 1)) % WIZARD_ROW_COUNT;
    }
    refresh_reference_rows();
}

void close_factory_calibration_wizard(void)
{
    const uint32_t mask = __get_PRIMASK();
    __disable_irq();
    if (phase != WIZARD_CLOSED && calibration_workflow.mode == CALIBRATION_MODE_FACTORY)
    {
        stop_output();
        calibration_workflow.mode = CALIBRATION_MODE_IDLE;
    }
    phase = WIZARD_CLOSED;
    __set_PRIMASK(mask);
}

bool factory_calibration_uses_defaults(void)
{
    return phase != WIZARD_CLOSED;
}

// -----------------------------------------------------------------------------
// Output Control and Capture
// -----------------------------------------------------------------------------

void service_factory_calibration_capture(void)
{
    const uint32_t mask = __get_PRIMASK();
    __disable_irq();
    const wizard_phase_t current = phase;
    if (current < WIZARD_FIRST_CAPTURE || current > WIZARD_ZERO_CAPTURE)
    {
        __set_PRIMASK(mask);
        return;
    }

    const uint32_t now              = HAL_GetTick();
    const uint32_t elapsed          = now - phase_started_ms;
    const uint32_t input_count      = adc1_get_scaled_result(ADC1_RESULT_INPUT_VOLTAGE);
    const uint32_t output_count     = adc1_get_scaled_result(ADC1_RESULT_OUTPUT_VOLTAGE);
    const uint32_t current_count    = adc1_get_scaled_result(ADC1_RESULT_OUTPUT_CURRENT);
    const float    input_mv         = input_count * decode_calibration_coefficient(ADC_CAL_INPUT_VOLTAGE_GAIN);
    const float    output_mv        = output_count * decode_calibration_coefficient(ADC_CAL_OUTPUT_VOLTAGE_GAIN);
    const float    fast_output_mv   = ((uint32_t)adc2_get_last_output_voltage_raw_count() << 4) *
                                      decode_calibration_coefficient(ADC_CAL_OUTPUT_VOLTAGE_GAIN);
    const unsigned balance_contacts = count_balance_contacts();
    if (now - output_started_ms >= MAX_OUTPUT_ON_MS || !readings_safe_for_output() || charger_fault_is_active() ||
        balance_contacts > (current == WIZARD_REFERENCES ? 1u : 0u) || input_mv < B6NEO_INPUT_PRESENT_THRESHOLD_MV ||
        input_mv > B6NEO_DC_INPUT_MAXIMUM_MV || output_mv > MAX_OUTPUT_MV || fast_output_mv > MAX_OUTPUT_MV)
    {
        fail_wizard();
    }
    else if (current == WIZARD_DISCHARGE)
    {
        if (elapsed >= DISCHARGE_MS)
        {
            stop_output();
            samples          = (wizard_samples_t){0};
            phase_started_ms = now;
            phase            = WIZARD_ZERO_CAPTURE;
        }
        else if (output_mv > ZERO_OUTPUT_MAX_MV)
        {
            const float discharge_ma = -default_current_ma((float)current_count);
            drive_factory_calibration_discharge(discharge_ma > 0 ? (uint16_t)discharge_ma : 0);
        }
        else
        {
            stop_output();
        }
    }
    else if (current == WIZARD_ZERO_CAPTURE)
    {
        if (elapsed >= ZERO_SETTLE_MS)
        {
            /* A passive load should be drained by now. A live voltage is not a zero-current reference. */
            if (output_mv > ZERO_OUTPUT_MAX_MV || fast_output_mv > ZERO_OUTPUT_MAX_MV)
            {
                fail_wizard();
            }
            else if (elapsed >= ZERO_CAPTURE_MS)
            {
                calibration_workflow.mode = CALIBRATION_MODE_IDLE;
                phase                     = samples.count ? WIZARD_SAVE : WIZARD_FAILED;
            }
            else
            {
                samples.current += current_count;
                ++samples.count;
            }
        }
    }
    else
    {
        regulate_buck((uint16_t)input_mv, (uint16_t)output_mv);
        if (current == WIZARD_REFERENCES)
        {
            sample_balance_sweep(now, output_mv, balance_contacts);
        }
        else if (elapsed >= SAMPLE_FROM_MS)
        {
            const float current_ma = default_current_ma((float)current_count);
            if (output_mv < MIN_CAPTURE_OUTPUT_MV || current_ma < MIN_LOADED_CURRENT_MA)
            {
                /* Near-zero current at a valid output voltage indicates an open load. */
                load_not_detected = output_mv >= MIN_CAPTURE_OUTPUT_MV && current_ma >= -NO_LOAD_CURRENT_MA &&
                                    current_ma <= NO_LOAD_CURRENT_MA;
                fail_wizard();
            }
            else if (elapsed < CAPTURE_MS)
            {
                samples.input += input_count;
                samples.output += output_count;
                samples.current += current_count;
                ++samples.count;
            }
            else if (!samples.count)
            {
                fail_wizard();
            }
            else if (current == WIZARD_FIRST_CAPTURE)
            {
                const float input_step  = samples.input * decode_calibration_coefficient(ADC_CAL_INPUT_VOLTAGE_GAIN) /
                                          ((float)samples.count * INPUT_REFERENCE_STEP_MV);
                const float output_step = samples.output * decode_calibration_coefficient(ADC_CAL_OUTPUT_VOLTAGE_GAIN) /
                                          ((float)samples.count * OUTPUT_REFERENCE_STEP_MV);
                references_mv[WIZARD_INPUT_REFERENCE]  = (uint16_t)(input_step + 0.5f) * INPUT_REFERENCE_STEP_MV;
                references_mv[WIZARD_OUTPUT_REFERENCE] = (uint16_t)(output_step + 0.5f) * OUTPUT_REFERENCE_STEP_MV;
                phase                                  = WIZARD_REFERENCES;
            }
            else
            {
                loaded_samples = samples;
                stop_output();
                set_output_pwm_period_profile(OUTPUT_PWM_PROFILE_10_KHZ);
                charger_runtime_state.output_pwm_compare = 0;
                start_output_pwm_channels();
                if (enable_output_power_stage())
                {
                    phase_started_ms = now;
                    phase            = WIZARD_DISCHARGE;
                }
                else
                {
                    fail_wizard();
                }
            }
        }
    }
    __set_PRIMASK(mask);
}

void guard_factory_calibration_current(float current_ma)
{
    if (phase >= WIZARD_FIRST_CAPTURE && phase <= WIZARD_DISCHARGE &&
        (current_ma > MAX_LOADED_CURRENT_MA || current_ma < -MAX_LOADED_CURRENT_MA))
    {
        fail_wizard();
    }
}

static void request_final_capture(void)
{
    const char*    message = NULL;
    const uint32_t mask    = __get_PRIMASK();
    __disable_irq();
    if (phase == WIZARD_REFERENCES && !charger_fault_is_active())
    {
        if (balance_sweep_started && staged_balance_mask != BALANCE_ALL_CAPTURED)
        {
            message = "Sweep all six inputs";
        }
        else if (count_balance_contacts() != 0)
        {
            message = "Remove balance probe";
        }
        else
        {
            samples          = (wizard_samples_t){0};
            phase_started_ms = HAL_GetTick();
            phase            = WIZARD_FINAL_CAPTURE;
        }
    }
    __set_PRIMASK(mask);
    if (message != NULL)
    {
        lv_label_set_static_text(heading, message);
        lv_obj_align(heading, root, LV_ALIGN_IN_TOP_MID, 0, 8);
    }
}

static void sample_balance_sweep(uint32_t now, float output_mv, unsigned balance_contacts)
{
    if (balance_contacts != 0)
    {
        balance_sweep_started = true;
    }
    const float tolerance_mv = output_mv * 0.2f;
    const float lower_mv     = output_mv - tolerance_mv;
    const float upper_mv     = output_mv + tolerance_mv;
    for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
    {
        const unsigned cell_mask = 1u << cell;
        if ((staged_balance_mask & cell_mask) != 0)
        {
            continue;
        }
        balance_filter_t* filter    = &balance_filters[cell];
        const int32_t     raw_count = (int32_t)adc1_get_scaled_result(ADC1_RESULT_CELL_1 + cell);
        /* Filter the scaled ADC counts and their change per 5 ms calibration tick. */
        const int32_t step = (raw_count - filter->filtered_count) / BALANCE_FILTER_DIVISOR;
        filter->filtered_count += step;
        filter->filtered_delta += (step - filter->filtered_delta) / BALANCE_FILTER_DIVISOR;

        const float default_gain = decode_calibration_coefficient(ADC_CAL_CELL_VOLTAGE_GAIN_FIRST + cell);
        const float raw_mv       = raw_count * default_gain;
        const float filtered_mv  = filter->filtered_count * default_gain;
        /* A stale filter value must not qualify again while the probe is being moved. */
        if (balance_contacts == 0 || output_mv < MIN_CAPTURE_OUTPUT_MV || raw_mv < lower_mv || raw_mv > upper_mv ||
            filtered_mv < lower_mv || filtered_mv > upper_mv || filter->filtered_delta < -BALANCE_MAX_DELTA_COUNTS ||
            filter->filtered_delta > BALANCE_MAX_DELTA_COUNTS)
        {
            filter->steady = false;
        }
        else if (!filter->steady)
        {
            filter->steady_since_ms = now;
            filter->steady          = true;
        }
        else if (now - filter->steady_since_ms >= BALANCE_STEADY_MS)
        {
            staged_balance_counts[cell] = (uint32_t)filter->filtered_count;
            staged_balance_mask |= cell_mask;
        }
    }
}

static void start_output(void)
{
    service_pending_settings();
    const uint32_t mask = __get_PRIMASK();
    __disable_irq();
    const float input_mv       = voltage_mv(ADC1_RESULT_INPUT_VOLTAGE, ADC_CAL_INPUT_VOLTAGE_GAIN);
    const float output_mv      = voltage_mv(ADC1_RESULT_OUTPUT_VOLTAGE, ADC_CAL_OUTPUT_VOLTAGE_GAIN);
    const float fast_output_mv = ((uint32_t)adc2_get_last_output_voltage_raw_count() << 4) *
                                 decode_calibration_coefficient(ADC_CAL_OUTPUT_VOLTAGE_GAIN);
    if (!charger_boot_self_tests_passed() || !charger_outputs_are_idle() || !readings_safe_for_output() ||
        count_balance_contacts() != 0 || !charger_boot_output_probe_allowed() || output_mv > MAX_START_OUTPUT_MV ||
        fast_output_mv > MAX_START_OUTPUT_MV || input_mv < B6NEO_INPUT_PRESENT_THRESHOLD_MV ||
        input_mv > B6NEO_DC_INPUT_MAXIMUM_MV)
    {
        fail_wizard();
    }
    else
    {
        samples                   = (wizard_samples_t){0};
        calibration_workflow.mode = CALIBRATION_MODE_FACTORY;
        calibration_workflow.step = CALIBRATION_STEP_QUALIFY_INPUTS;
        set_output_pwm_period_profile(OUTPUT_PWM_PROFILE_50_KHZ);
        buck_compare = (uint16_t)(TARGET_MV * output_pwm_state.period_ticks / input_mv);
        write_output_pwm_compares(OUTPUT_PWM_BUCK, buck_compare, 0);
        start_output_pwm_channels();
        phase_started_ms = output_started_ms = HAL_GetTick();
        phase                                = WIZARD_FIRST_CAPTURE;
        if (!enable_output_power_stage())
        {
            fail_wizard();
        }
    }
    __set_PRIMASK(mask);
}

static void regulate_buck(uint16_t input_mv, uint16_t output_mv)
{
    const uint32_t maximum  = (uint32_t)MAX_OUTPUT_MV * output_pwm_state.period_ticks / input_mv;
    const int      error_mv = TARGET_MV - (int)output_mv;
    const int      change   = error_mv / 100;
    int            next     = (int)buck_compare + change;
    if (next < 0)
    {
        next = 0;
    }
    if ((unsigned)next > maximum)
    {
        next = (int)maximum;
    }
    buck_compare = (uint16_t)next;
    write_output_pwm_compares(OUTPUT_PWM_BUCK, buck_compare, 0);
}

// -----------------------------------------------------------------------------
// Display Updates
// -----------------------------------------------------------------------------

static void draw_wizard(wizard_phase_t screen_phase)
{
    displayed_phase            = screen_phase;
    const bool show_references = screen_phase == WIZARD_REFERENCES;
    lv_obj_set_hidden(heading, !show_references);
    lv_obj_set_hidden(balance_caption, !show_references);
    lv_obj_set_hidden(balance_status, !show_references);
    for (unsigned row = 0; row < WIZARD_ROW_COUNT; ++row)
    {
        lv_obj_set_hidden(rows[row], !show_references);
    }
    lv_obj_set_hidden(modal, show_references);
    if (screen_phase == WIZARD_REFERENCES)
    {
        refresh_reference_rows();
        return;
    }

    const char* message;
    bool        show_ok = false;
    switch (screen_phase)
    {
    case WIZARD_CONNECT_LOAD:
        message = "Disconnect any battery.\nConnect a 10 ohm\n10 W, 1% resistor.";
        show_ok = true;
        break;
    case WIZARD_CONFIRM_OUTPUT:
        message = "Output will turn on\nat about 4 V.";
        show_ok = true;
        break;
    case WIZARD_FAILED:
        message = load_not_detected ? "No load detected.\nConnect a 10 ohm\n10 W, 1% resistor."
                                    : "Calibration failed.\nCheck load and readings.";
        show_ok = true;
        break;
    case WIZARD_SAVED:
#if B6NEO_DEBUG
        if (internal_flash_is_frozen())
        {
            message = "Calibration simulated.\nFlash unchanged.";
            show_ok = true;
            break;
        }
#endif
        message = "Calibration complete.\nRebooting...";
        break;
    default:
        message = "Wait";
        break;
    }
    lv_label_set_static_text(modal_text, message);
    lv_obj_set_hidden(modal_ok, !show_ok);
    lv_obj_align(modal_text, modal, LV_ALIGN_CENTER, 0, show_ok ? -10 : 0);
}

static void refresh_reference_rows(void)
{
    static const char* const captions[] = {"Input V", "Output V"};
    for (unsigned row = 0; row < WIZARD_CALIBRATE; ++row)
    {
        const uint16_t mv     = references_mv[row];
        const char     marker = selected_row != row ? ' ' : editing_reference ? '*' : '>';
        lv_snprintf(reference_text[row],
                    sizeof(reference_text[row]),
                    "%c %s: %u.%02u",
                    marker,
                    captions[row],
                    (unsigned)mv / 1000u,
                    ((unsigned)mv % 1000u) / 10u);
        lv_label_set_static_text(rows[row], reference_text[row]);
        lv_obj_align(rows[row], root, LV_ALIGN_IN_TOP_LEFT, 8, 31 + row * 19);
    }
    lv_label_set_static_text(rows[WIZARD_CALIBRATE], selected_row == WIZARD_CALIBRATE ? "> Calibrate" : "  Calibrate");
    lv_obj_align(rows[WIZARD_CALIBRATE], root, LV_ALIGN_IN_TOP_LEFT, 8, 31 + WIZARD_CALIBRATE * 19);
}

static void refresh_balance_status(void)
{
    const uint8_t captured = staged_balance_mask;
    if (captured == displayed_balance_mask)
    {
        return;
    }
    displayed_balance_mask = captured;
    if (captured == BALANCE_ALL_CAPTURED)
    {
        lv_label_set_static_text(heading, "Factory calibration");
        lv_obj_align(heading, root, LV_ALIGN_IN_TOP_MID, 0, 8);
    }
    const char* text = "None";
    if (captured != 0)
    {
        char* next = balance_status_text;
        for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
        {
            if ((captured & (1u << cell)) != 0)
            {
                if (next != balance_status_text)
                {
                    *next++ = ' ';
                }
                *next++ = (char)('1' + cell);
            }
        }
        *next = '\0';
        text  = balance_status_text;
    }
    lv_label_set_static_text(balance_status, text);
    lv_obj_align(balance_status, root, LV_ALIGN_IN_TOP_LEFT, 8, 108);
}

// -----------------------------------------------------------------------------
// Output Shutdown and Measurement Helpers
// -----------------------------------------------------------------------------

static void stop_output(void)
{
    disable_pb5_and_clear_output_pwm();
    stop_output_pwm_channels();
}

static void fail_wizard(void)
{
    const uint32_t mask = __get_PRIMASK();
    __disable_irq();
    stop_output();
    calibration_workflow.mode = CALIBRATION_MODE_IDLE;
    phase                     = WIZARD_FAILED;
    __set_PRIMASK(mask);
}

static bool readings_safe_for_output(void)
{
#if B6NEO_DEBUG
    if (board_outputs_are_simulated())
    {
        return internal_flash_is_frozen() && adc_scan_is_ready();
    }
    for (unsigned slot = 0; slot < ADC_SIMULATED_RESULT_COUNT; ++slot)
    {
        if (adc_simulated_readings[slot] >= 0)
        {
            return false;
        }
    }
#endif
    return adc_scan_is_ready();
}

static float voltage_mv(adc1_result_slot_t slot, unsigned coefficient)
{
    return adc1_get_scaled_result(slot) * decode_calibration_coefficient(coefficient);
}

static unsigned count_balance_contacts(void)
{
    /* Only the references screen permits a single live tap for the calibration probe. */
    unsigned contacts = 0;
    for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
    {
        if (voltage_mv(ADC1_RESULT_CELL_1 + cell, ADC_CAL_CELL_VOLTAGE_GAIN_FIRST + cell) >= BALANCE_CONTACT_MV)
        {
            ++contacts;
        }
    }
    return contacts;
}

static float default_current_ma(float count)
{
    return (count - decode_calibration_coefficient(ADC_CAL_OUTPUT_CURRENT_ZERO)) *
           decode_calibration_coefficient(ADC_CAL_OUTPUT_CURRENT_GAIN);
}

static void reboot_from_wizard(void)
{
    close_factory_calibration_wizard();
    usb_cdc_disconnect_for_reset();
    NVIC_SystemReset();
}

// -----------------------------------------------------------------------------
// Debug UI Access
// -----------------------------------------------------------------------------

#if B6NEO_DEBUG
const char* factory_calibration_selection(void)
{
    static const char* const reference_items[] = {"input-voltage", "output-voltage", "calibrate"};
    switch (phase)
    {
    case WIZARD_CONNECT_LOAD:
        return "connect-resistor-ok";
    case WIZARD_CONFIRM_OUTPUT:
        return "enable-output-ok";
    case WIZARD_FIRST_WAIT:
    case WIZARD_FIRST_CAPTURE:
        return "initial-capture";
    case WIZARD_REFERENCES:
        return reference_items[selected_row];
    case WIZARD_FINAL_CAPTURE:
        return "loaded-capture";
    case WIZARD_DISCHARGE:
        return "discharging";
    case WIZARD_ZERO_CAPTURE:
        return "zero-current";
    case WIZARD_SAVE:
        return "saving";
    case WIZARD_SAVED:
        return "calibration-complete";
    case WIZARD_FAILED:
        return "calibration-failed";
    default:
        return "wait";
    }
}

bool factory_calibration_set_reference(int32_t millivolts)
{
    if (phase != WIZARD_REFERENCES || selected_row == WIZARD_CALIBRATE)
    {
        return false;
    }
    const int lower = selected_row == WIZARD_INPUT_REFERENCE ? B6NEO_INPUT_PRESENT_THRESHOLD_MV : MIN_CAPTURE_OUTPUT_MV;
    const int upper = selected_row == WIZARD_INPUT_REFERENCE ? B6NEO_DC_INPUT_MAXIMUM_MV : MAX_OUTPUT_MV;
    const int step  = selected_row == WIZARD_INPUT_REFERENCE ? INPUT_REFERENCE_STEP_MV : OUTPUT_REFERENCE_STEP_MV;
    if (millivolts < lower || millivolts > upper || millivolts % step != 0)
    {
        return false;
    }
    references_mv[selected_row] = (uint16_t)millivolts;
    refresh_reference_rows();
    return true;
}
#endif

#endif
