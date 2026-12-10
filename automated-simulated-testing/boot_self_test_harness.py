"""Exercise the production boot self-test state machine with mocked hardware."""
import ctypes
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
STUB = """
#include <stdbool.h>
#include <stdint.h>
int _fltused;
#define B6NEO_INPUT_PRESENT_THRESHOLD_MV 8000u
#define B6NEO_DC_INPUT_MAXIMUM_MV 28000u
#define debug_capture_fault(code) ((void)0)
typedef enum {CHARGER_FAULT_NONE, CHARGER_FAULT_BOOT_OUTPUT_SHORT_TEST,
              CHARGER_FAULT_BOOT_OUTPUT_OVERVOLTAGE, CHARGER_FAULT_BOOT_OUTPUT_NEAR_INPUT} charger_fault_code_t;
enum {ADC1_RESULT_OUTPUT_VOLTAGE, ADC1_RESULT_INPUT_VOLTAGE, ADC_CAL_OUTPUT_VOLTAGE_GAIN,
      ADC_CAL_INPUT_VOLTAGE_GAIN, OUTPUT_PWM_PROFILE_50_KHZ, OUTPUT_PWM_BUCK};
static struct {uint16_t period_ticks;} output_pwm_state = {1439};
static struct {uint16_t input_voltage_mv;} charger_input_state = {12000};
static uint32_t tick, mask;
static float output_mv, driven_mv, current_ma;
static uint16_t fast_mv;
static bool enabled;
static uint32_t HAL_GetTick(void) {return tick;}
static uint32_t __get_PRIMASK(void) {return mask;}
static void __disable_irq(void) {mask = 1;}
static void __set_PRIMASK(uint32_t v) {mask = v;}
static bool adc_scan_is_ready(void) {return true;}
static bool charger_fault_is_active(void) {return false;}
static bool charger_outputs_are_idle(void) {return !enabled;}
static bool charger_boot_output_probe_allowed(void) {return true;}
static void set_output_pwm_period_profile(unsigned p) {}
static void write_output_pwm_compares(unsigned mode, unsigned buck, unsigned boost) {}
static void start_output_pwm_channels(void) {}
static void stop_output_pwm_channels(void) {}
static void disable_pb5_and_clear_output_pwm(void) {enabled = false;}
static bool enable_output_power_stage(void) {enabled = true; return true;}
static float decode_calibration_coefficient(unsigned index) {return 1.0f / 16.0f;}
static float calibrated_adc_voltage_mv(unsigned slot, unsigned index) {
    return slot == ADC1_RESULT_OUTPUT_VOLTAGE ? output_mv : 12000;
}
static void HAL_Delay(unsigned ms);
"""

TEST = """
static void HAL_Delay(unsigned ms) {
    tick += ms;
    output_mv = driven_mv;
    update_boot_output_short_test(current_ma);
    service_boot_output_self_tests(fast_mv);
}

__declspec(dllexport) unsigned run_case(float initial, float driven, float ma, uint16_t adc2,
                                        uint16_t leak_mv, unsigned expected_pulse_ms) {
    boot_output_test_state = BOOT_OUTPUT_TEST_PENDING;
    tick = mask = 0;
    enabled = false;
    output_mv = initial;
    driven_mv = driven;
    current_ma = ma;
    fast_mv = adc2;
    run_boot_output_short_test();
    if (enabled || tick != expected_pulse_ms) return 255;
    if (boot_output_self_test_fault() != CHARGER_FAULT_NONE) return boot_output_self_test_fault();
    schedule_boot_output_leak_check();
    output_mv = leak_mv;
    tick += BOOT_OUTPUT_LEAK_CHECK_DELAY_MS - 1;
    service_boot_output_self_tests(0);
    if (charger_startup_checks_allow_output()) return 255;
    ++tick;
    service_boot_output_self_tests(0);
    return boot_output_self_test_fault();
}

__declspec(dllexport) unsigned config(unsigned index) {
    static const unsigned values[] = {
        BOOT_OUTPUT_TEST_START_BELOW_MV, BOOT_OUTPUT_TEST_TARGET_MV, BOOT_OUTPUT_TEST_PASS_ABOVE_MV,
        BOOT_OUTPUT_TEST_OVERVOLTAGE_MV, BOOT_OUTPUT_TEST_CURRENT_LIMIT_MA,
        BOOT_OUTPUT_TEST_RAMP_MS + BOOT_OUTPUT_TEST_HOLD_MS, BOOT_OUTPUT_LEAK_BELOW_INPUT_MV,
    };
    return values[index];
}
"""


def main():
    source = "\n".join(
        (ROOT / path).read_text(encoding="utf-8")
        for path in ("inc/hw_self_test.h", "src/hw_self_test.c")
    )
    with TemporaryDirectory() as directory:
        c_file = Path(directory) / "self_test.c"
        dll = Path(directory) / "self_test.dll"
        c_file.write_text(STUB + re.sub(r"(?m)^#include .*?$", "", source) + TEST, encoding="utf-8")
        subprocess.run(
            ["clang", "-O2", "-ffreestanding", "-fno-stack-protector", "-nostdlib",
             "-fuse-ld=lld", "-shared", "-Xlinker", "/noentry", str(c_file), "-o", str(dll)],
            check=True,
        )
        library = ctypes.CDLL(str(dll))
        try:
            library.run_case.argtypes = [ctypes.c_float] * 3 + [ctypes.c_uint16] * 2 + [ctypes.c_uint]
            start, target, minimum, maximum, limit, total_ms, below_input = map(library.config, range(7))
            cases = {
                "pass": (max(start - 1, 0), target, limit, maximum, 0, total_ms, 0),
                "skip": (start, target, 0, 0, 0, 0, 0),
                "low final voltage": (0, minimum, 0, 0, 0, total_ms, 1),
                "reverse overcurrent": (0, target, -limit - 1, 0, 0, 1, 1),
                "ADC2 overvoltage": (0, target, 0, maximum + 1, 0, 1, 2),
                "leakage": (start, target, 0, 0, 12000 - below_input, 0, 3),
            }
            for name, (*inputs, expected) in cases.items():
                actual = library.run_case(*inputs)
                if actual != expected:
                    raise AssertionError(f"{name}: expected {expected}, got {actual}")
                print(f"PASS {name}")
        finally:
            ctypes.windll.kernel32.FreeLibrary(ctypes.c_void_p(library._handle))


if __name__ == "__main__":
    main()
