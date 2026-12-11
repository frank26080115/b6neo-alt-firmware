"""Compile selected production C functions into deterministic native test executables."""

import argparse
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
HERE = Path(__file__).resolve().parent
HAL = "libs/stm32f1xx-hal-driver/Src"
CONTROL = "src/charge_mgnt.c"
PACK_TABLES = ("lithium_minimum_cell_mv", "lithium_maximum_cell_mv", "balance_minimum_cell_mv")
SOURCES = {
    "control": {
        CONTROL: ("service_charger_systick", "stop_charger_output_and_clear_mode", "adjust_task_power_limit",
                  "update_charger_power_budget", "can_continue_on_pd_fallback", "active_task_power_budget_mw",
                  "task_uses_input_power", "available_output_power_mw", "power_limited_output_value",
                  "detect_low_current_voltage_rise", "average_nickel_peak_voltage_samples",
                  "update_nickel_charge_current_and_detect_peak", "should_check_charge_termination",
                  "check_battery_voltage_cutoff", "update_lithium_charge_current_request",
                  "service_lead_acid_charge_regulation"),
    },
    "pwm_restart": {
        f"{HAL}/stm32f1xx_hal_tim.c": ("TIM_CCxChannelCmd", "HAL_TIM_PWM_Start", "HAL_TIM_PWM_Stop"),
        f"{HAL}/stm32f1xx_hal_tim_ex.c": ("TIM_CCxNChannelCmd", "HAL_TIMEx_PWMN_Start", "HAL_TIMEx_PWMN_Stop"),
        "src/middle/pwm.c": ("start_output_pwm_channels", "stop_output_pwm_channels"),
        "src/middle/flash_nvm.c": ("begin_flash_write",),
    },
    "pack": {
        CONTROL: ("detect_balance_connector_cells", "update_cell_voltage_extrema_and_sum",
                  "check_balance_connection_during_task", "check_battery_task_faults",
                  "battery_start_cell_count_mismatch", "try_start_battery_task", "service_balance_discharge_pwm"),
    },
    "factory_calibration": {
        "src/factory_calibration.c": ("sample_balance_sweep", "count_balance_contacts", "request_final_capture",
                                      "service_factory_calibration_capture", "guard_factory_calibration_current"),
        "src/calibration.c": ("save_factory_calibration_measurements",),
    },
}


def extract_function(source, name):
    pattern = rf"(?m)^[^\s#/][\w *]+\b{re.escape(name)}\([^;{{}}]*\)\s*\{{"
    matches = list(re.finditer(pattern, source))
    if len(matches) != 1:
        raise ValueError(f"Expected one definition of {name}, found {len(matches)}")
    start = matches[0].start()
    end = re.search(r"(?m)^}", source[matches[0].end():])
    if end is None:
        raise ValueError(f"Cannot find end of {name}")
    return source[start:matches[0].end() + end.end()]


def build_and_run(name, output, compiler):
    chunks = []
    for path, names in SOURCES[name].items():
        source = (ROOT / path).read_text(encoding="utf-8-sig")
        if name == "pack":
            for table in PACK_TABLES:
                pattern = rf"(?m)^static const uint16_t {table}\[\] = \{{[^}}]+\}};"
                chunks.append(re.search(pattern, source)[0])
        for func in names:
            body = extract_function(source, func)
            line = source[:source.index(body)].count("\n") + 1
            chunks.append(f'#line {line} "{path}"\n{body}')
    (output / "production.h").write_text("\n\n".join(chunks) + "\n", encoding="utf-8")
    exe = output / f"{name}.exe"
    subprocess.run([compiler, "-std=c11", "-O2", "-fuse-ld=lld", "-Wall", "-Wextra", "-Werror",
                    "-I", str(output), "-I", str(ROOT / "inc"),
                    str(HERE / "harness" / f"{name}.c"), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--case", choices=SOURCES, help="run just one harness")
    parser.add_argument("--compiler", default="clang")
    args = parser.parse_args()
    failed = []
    with TemporaryDirectory() as directory:
        for name in (args.case,) if args.case else SOURCES:
            try:
                build_and_run(name, Path(directory), args.compiler)
            except subprocess.CalledProcessError:
                failed.append(name)
    if failed:
        parser.exit(1, f"Failed harnesses: {', '.join(failed)}\n")


if __name__ == "__main__":
    main()
