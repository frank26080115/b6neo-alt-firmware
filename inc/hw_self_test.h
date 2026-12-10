#ifndef B6NEO_HW_SELF_TEST_H
#define B6NEO_HW_SELF_TEST_H

#include <stdbool.h>
#include <stdint.h>

#include "b6neo_consts.h"
#include "charge_mgnt.h"

// -----------------------------------------------------------------------------
// Boot Output Self-Test Configuration
// -----------------------------------------------------------------------------

/* Short-circuit pulse. Run only below START_BELOW. The final ADC1 sample must exceed PASS_ABOVE.
 * Either voltage ADC can trip OVERVOLTAGE. Current limit applies in either direction.
 * The foreground waits for RAMP_MS + HOLD_MS while the hardware watchdog continues running. */
#define BOOT_OUTPUT_TEST_START_BELOW_MV   100u
#define BOOT_OUTPUT_TEST_TARGET_MV        400u
#define BOOT_OUTPUT_TEST_PASS_ABOVE_MV    200u
#define BOOT_OUTPUT_TEST_OVERVOLTAGE_MV   500u
#define BOOT_OUTPUT_TEST_CURRENT_LIMIT_MA 500u
#define BOOT_OUTPUT_TEST_RAMP_MS          50u
#define BOOT_OUTPUT_TEST_HOLD_MS          300u

/* The duty cap bounds the buck compare independently of the feedback target.
 * Require enough input to regulate the pulse without using the normal input-present threshold. */
#define BOOT_OUTPUT_TEST_DUTY_CAP_MV  BOOT_OUTPUT_TEST_OVERVOLTAGE_MV
#define BOOT_OUTPUT_TEST_INPUT_MIN_MV BOOT_OUTPUT_TEST_DUTY_CAP_MV
#define BOOT_OUTPUT_TEST_INPUT_MAX_MV B6NEO_DC_INPUT_MAXIMUM_MV

/* With output off, fault if output falls inside this inclusive window around input.
 * The delay starts when the startup UI schedules the leak check. */
#define BOOT_OUTPUT_LEAK_CHECK_DELAY_MS 500u
#define BOOT_OUTPUT_LEAK_BELOW_INPUT_MV 2000u
#define BOOT_OUTPUT_LEAK_ABOVE_INPUT_MV 500u

void                 run_boot_output_short_test(void);
void                 schedule_boot_output_leak_check(void);
bool                 charger_startup_checks_allow_output(void);
bool                 charger_boot_self_tests_passed(void);
charger_fault_code_t boot_output_self_test_fault(void);

/* True while the short test owns this SysTick or current sample. */
bool service_boot_output_self_tests(uint16_t adc2_count);
bool update_boot_output_short_test(float measured_ma);

#endif
