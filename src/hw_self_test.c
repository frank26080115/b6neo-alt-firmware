/* Boot-only output pulse and input-to-output leakage checks. */

#include "hw_self_test.h"
#include "debug_fault_log.h"

#include "calibration.h"
#include "middle/adc.h"
#include "middle/pwm.h"
#include "stm32f1xx_hal.h"

_Static_assert(BOOT_OUTPUT_TEST_RAMP_MS > 0, "Self-test ramp duration must be nonzero");
_Static_assert(BOOT_OUTPUT_TEST_INPUT_MIN_MV > 0, "Self-test input minimum must be nonzero");

typedef enum
{
    BOOT_OUTPUT_TEST_PENDING,
    BOOT_OUTPUT_TEST_RUNNING,
    BOOT_OUTPUT_TEST_DONE,
    BOOT_OUTPUT_TEST_FAILED,
    BOOT_OUTPUT_TEST_OVERVOLTAGE,
    BOOT_OUTPUT_LEAK_CHECK_WAITING,
    BOOT_OUTPUT_CHECKS_COMPLETE,
    BOOT_OUTPUT_NEAR_INPUT,
} boot_output_test_state_t;

static volatile boot_output_test_state_t boot_output_test_state;
static uint32_t                          boot_output_test_started_ms;
static uint16_t                          boot_output_test_compare;

static void                 finish_boot_output_short_test(boot_output_test_state_t result);
static void                 service_boot_output_short_test(uint16_t adc2_count);
static void                 service_boot_output_leak_check(void);
static charger_fault_code_t boot_output_fault_for_state(boot_output_test_state_t state);

void run_boot_output_short_test(void)
{
    if (boot_output_test_state != BOOT_OUTPUT_TEST_PENDING)
    {
        return;
    }

    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    if (!adc_scan_is_ready())
    {
        debug_capture_fault(CHARGER_FAULT_BOOT_OUTPUT_SHORT_TEST);
        boot_output_test_state = BOOT_OUTPUT_TEST_FAILED;
    }
    else if (!charger_fault_is_active() && charger_outputs_are_idle() &&
             calibrated_adc_voltage_mv(ADC1_RESULT_OUTPUT_VOLTAGE, ADC_CAL_OUTPUT_VOLTAGE_GAIN) <
                 BOOT_OUTPUT_TEST_START_BELOW_MV)
    {
        if (charger_boot_output_probe_allowed())
        {
            if (charger_input_state.input_voltage_mv < BOOT_OUTPUT_TEST_INPUT_MIN_MV ||
                charger_input_state.input_voltage_mv > BOOT_OUTPUT_TEST_INPUT_MAX_MV)
            {
                debug_capture_fault(CHARGER_FAULT_BOOT_OUTPUT_SHORT_TEST);
                boot_output_test_state = BOOT_OUTPUT_TEST_FAILED;
                __set_PRIMASK(interrupt_mask);
                return;
            }
            set_output_pwm_period_profile(OUTPUT_PWM_PROFILE_50_KHZ);
            write_output_pwm_compares(OUTPUT_PWM_BUCK, 0, 0);
            start_output_pwm_channels();
            boot_output_test_compare    = 0;
            boot_output_test_started_ms = HAL_GetTick();
            boot_output_test_state      = BOOT_OUTPUT_TEST_RUNNING;
            if (!enable_output_power_stage())
            {
                finish_boot_output_short_test(BOOT_OUTPUT_TEST_FAILED);
            }
        }
    }
    if (boot_output_test_state == BOOT_OUTPUT_TEST_PENDING)
    {
        boot_output_test_state = BOOT_OUTPUT_TEST_DONE;
    }
    __set_PRIMASK(interrupt_mask);

    /* SysTick ends the pulse even if the foreground is delayed. DMA can end it on any overcurrent sample. */
    while (boot_output_test_state == BOOT_OUTPUT_TEST_RUNNING)
    {
        if (charger_fault_is_active())
        {
            finish_boot_output_short_test(BOOT_OUTPUT_TEST_FAILED);
        }
        HAL_Delay(1);
    }
}

void schedule_boot_output_leak_check(void)
{
    if (boot_output_test_state == BOOT_OUTPUT_TEST_DONE)
    {
        disable_pb5_and_clear_output_pwm();
        boot_output_test_started_ms = HAL_GetTick();
        boot_output_test_state      = BOOT_OUTPUT_LEAK_CHECK_WAITING;
    }
}

bool charger_startup_checks_allow_output(void)
{
    return boot_output_test_state == BOOT_OUTPUT_CHECKS_COMPLETE || boot_output_test_state == BOOT_OUTPUT_TEST_RUNNING;
}

bool charger_boot_self_tests_passed(void)
{
    return boot_output_test_state == BOOT_OUTPUT_CHECKS_COMPLETE;
}

charger_fault_code_t boot_output_self_test_fault(void)
{
    return boot_output_fault_for_state(boot_output_test_state);
}

static charger_fault_code_t boot_output_fault_for_state(boot_output_test_state_t state)
{
    if (state == BOOT_OUTPUT_TEST_OVERVOLTAGE)
    {
        return CHARGER_FAULT_BOOT_OUTPUT_OVERVOLTAGE;
    }
    if (state == BOOT_OUTPUT_NEAR_INPUT)
    {
        return CHARGER_FAULT_BOOT_OUTPUT_NEAR_INPUT;
    }
    return state == BOOT_OUTPUT_TEST_FAILED ? CHARGER_FAULT_BOOT_OUTPUT_SHORT_TEST : CHARGER_FAULT_NONE;
}

bool service_boot_output_self_tests(uint16_t adc2_count)
{
    if (boot_output_test_state == BOOT_OUTPUT_TEST_RUNNING)
    {
        service_boot_output_short_test(adc2_count);
        return true;
    }
    if (boot_output_test_state == BOOT_OUTPUT_LEAK_CHECK_WAITING)
    {
        service_boot_output_leak_check();
    }
    return false;
}

bool update_boot_output_short_test(float measured_ma)
{
    if (boot_output_test_state != BOOT_OUTPUT_TEST_RUNNING)
    {
        return false;
    }
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    if (boot_output_test_state == BOOT_OUTPUT_TEST_RUNNING)
    {
        const uint16_t input_mv    = charger_input_state.input_voltage_mv;
        const float    measured_mv = calibrated_adc_voltage_mv(ADC1_RESULT_OUTPUT_VOLTAGE, ADC_CAL_OUTPUT_VOLTAGE_GAIN);
        if (measured_mv > BOOT_OUTPUT_TEST_OVERVOLTAGE_MV)
        {
            finish_boot_output_short_test(BOOT_OUTPUT_TEST_OVERVOLTAGE);
        }
        else if (measured_ma > BOOT_OUTPUT_TEST_CURRENT_LIMIT_MA ||
                 measured_ma < -(float)BOOT_OUTPUT_TEST_CURRENT_LIMIT_MA || input_mv < BOOT_OUTPUT_TEST_INPUT_MIN_MV ||
                 input_mv > BOOT_OUTPUT_TEST_INPUT_MAX_MV || charger_fault_is_active())
        {
            finish_boot_output_short_test(BOOT_OUTPUT_TEST_FAILED);
        }
        else
        {
            const uint32_t elapsed_ms = HAL_GetTick() - boot_output_test_started_ms;
            const uint32_t ramp_ms    = elapsed_ms < BOOT_OUTPUT_TEST_RAMP_MS ? elapsed_ms : BOOT_OUTPUT_TEST_RAMP_MS;
            const uint32_t target_mv  = BOOT_OUTPUT_TEST_TARGET_MV * ramp_ms / BOOT_OUTPUT_TEST_RAMP_MS;
            /* Bound the compare to a low duty throughout the test, including if Vout never rises. */
            const uint32_t duty_cap_mv = BOOT_OUTPUT_TEST_DUTY_CAP_MV * ramp_ms / BOOT_OUTPUT_TEST_RAMP_MS;
            const uint16_t max_compare = (uint16_t)(duty_cap_mv * output_pwm_state.period_ticks / input_mv);
            if (boot_output_test_compare > max_compare)
            {
                boot_output_test_compare = max_compare;
            }
            else if (measured_mv < target_mv && boot_output_test_compare < max_compare)
            {
                ++boot_output_test_compare;
            }
            else if (measured_mv > target_mv && boot_output_test_compare != 0)
            {
                --boot_output_test_compare;
            }
            write_output_pwm_compares(OUTPUT_PWM_BUCK, boot_output_test_compare, 0);
        }
    }
    __set_PRIMASK(interrupt_mask);
    return true;
}

static void finish_boot_output_short_test(boot_output_test_state_t result)
{
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    if (boot_output_test_state == BOOT_OUTPUT_TEST_RUNNING)
    {
        debug_capture_fault(boot_output_fault_for_state(result));
        disable_pb5_and_clear_output_pwm();
        if (result != BOOT_OUTPUT_TEST_DONE)
        {
            stop_output_pwm_channels();
        }
        boot_output_test_state = result;
    }
    __set_PRIMASK(interrupt_mask);
}

static void service_boot_output_short_test(uint16_t adc2_count)
{
    const float fast_output_mv =
        (float)((uint32_t)adc2_count << 4) * decode_calibration_coefficient(ADC_CAL_OUTPUT_VOLTAGE_GAIN);
    if (fast_output_mv > BOOT_OUTPUT_TEST_OVERVOLTAGE_MV)
    {
        finish_boot_output_short_test(BOOT_OUTPUT_TEST_OVERVOLTAGE);
    }
    else if (charger_fault_is_active())
    {
        finish_boot_output_short_test(BOOT_OUTPUT_TEST_FAILED);
    }
    else if (HAL_GetTick() - boot_output_test_started_ms >= BOOT_OUTPUT_TEST_RAMP_MS + BOOT_OUTPUT_TEST_HOLD_MS)
    {
        const float measured_mv = calibrated_adc_voltage_mv(ADC1_RESULT_OUTPUT_VOLTAGE, ADC_CAL_OUTPUT_VOLTAGE_GAIN);
        if (measured_mv > BOOT_OUTPUT_TEST_OVERVOLTAGE_MV)
        {
            finish_boot_output_short_test(BOOT_OUTPUT_TEST_OVERVOLTAGE);
        }
        else
        {
            finish_boot_output_short_test(measured_mv > BOOT_OUTPUT_TEST_PASS_ABOVE_MV ? BOOT_OUTPUT_TEST_DONE
                                                                                       : BOOT_OUTPUT_TEST_FAILED);
        }
    }
}

static void service_boot_output_leak_check(void)
{
    if (HAL_GetTick() - boot_output_test_started_ms < BOOT_OUTPUT_LEAK_CHECK_DELAY_MS)
    {
        return;
    }

    const float input_mv  = calibrated_adc_voltage_mv(ADC1_RESULT_INPUT_VOLTAGE, ADC_CAL_INPUT_VOLTAGE_GAIN);
    const float output_mv = calibrated_adc_voltage_mv(ADC1_RESULT_OUTPUT_VOLTAGE, ADC_CAL_OUTPUT_VOLTAGE_GAIN);
    /* At low input voltage the comparison window can include zero. Require an energized output. */
    if (output_mv >= BOOT_OUTPUT_TEST_START_BELOW_MV && output_mv >= input_mv - BOOT_OUTPUT_LEAK_BELOW_INPUT_MV &&
        output_mv <= input_mv + BOOT_OUTPUT_LEAK_ABOVE_INPUT_MV)
    {
        /* A connected pack can match the input window while USB-PD is negotiating. Accept this conservative
         * lockout: the dialog asks the user to unplug the pack and reboot, so the pack cannot trigger it again. */
        debug_capture_fault(CHARGER_FAULT_BOOT_OUTPUT_NEAR_INPUT);
        boot_output_test_state = BOOT_OUTPUT_NEAR_INPUT;
        stop_output_pwm_channels();
    }
    else
    {
        boot_output_test_state = BOOT_OUTPUT_CHECKS_COMPLETE;
    }
}
