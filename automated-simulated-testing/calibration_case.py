"""Drive the factory calibration wizard using debug ADC and output simulation."""

import re
import time

from bridge import ProtocolError
from charge_case import CaseFailure, PHYSICAL_PB5, outputs_idle, require

SCENARIOS = {"no_sweep", "six_taps", "wrong_load", "cancel"}
SCREEN = "screen/calibrate"
INPUT_ADC = 2127
OUTPUT_ADC = 447
ZERO_CURRENT_ADC = 2060
LOAD_CURRENT_ADC = 2105
WRONG_LOAD_ADC = 2127
TAP_COUNTS = (2430, 2430, 2410, 2410, 2444, 2500)
ADC_APPLIED = 1


def run_calibration_case(bridge, case, ports):
    scenario = case["scenario"]
    bridge.send("log_stop")
    bridge.command("enable_sim_outputs", expected="OK: outputs simulated")
    bridge.command("freeze_flash", expected="OK: flash writes simulated")
    bridge.command("sim_pd 65")
    before = calibration_snapshot(bridge)
    bridge.command("ta_stage")
    bridge.command("ta_cells 0 0 0 0 0 0")
    bridge.command("ta_others -1 1800 0")
    bridge.command(io_frame(0, ZERO_CURRENT_ADC))
    apply_frame(bridge)
    since = bridge.send("hwlog_start")
    bridge.wait_hardware(since, lambda row: outputs_idle(row) and 18000 <= int(row["input_mv"]) <= 22000,
                         "idle fixture with simulated input", timeout=5)

    open_wizard(bridge)
    bridge.command("confirm")
    wait_selection(bridge, "enable-output-ok")

    # An already energized ADC frame can fail the wizard's preflight. Wait for its first PWM command.
    since = bridge.send("confirm")
    active = bridge.wait_hardware(since, lambda row: int(row["buck_ccr_arr"].split("/")[0]) > 0,
                                  "first calibration PWM", timeout=2)
    require(not int(active["gpio_output"], 16) & PHYSICAL_PB5, "Physical PB5 asserted during simulation")
    bridge.command(io_frame(OUTPUT_ADC, LOAD_CURRENT_ADC))
    wait_selection(bridge, "input-voltage")
    if scenario == "cancel":
        bridge.send("confirm-hold")
        bridge.wait_disconnect(ports)
        return {"rebooted": True}

    reject_reference(bridge, "20.01")
    bridge.command("set_selected_value 20.00")
    bridge.command("minus")
    wait_selection(bridge, "output-voltage")
    reject_reference(bridge, "4.001")
    bridge.command("set_selected_value 4.00")
    bridge.command("minus")
    wait_selection(bridge, "calibrate")

    if scenario == "six_taps":
        touch_tap(bridge, 0)
        bridge.command("ta_cells 0 0 0 0 0 0")
        bridge.command("confirm")
        # Boot-time ADC scans and UI updates run on the device. Give the key time to be handled.
        time.sleep(0.35)
        require(bridge.see()[1:] == (SCREEN, "calibrate"), "A one-tap sweep did not block calibration")
        for tap in range(1, len(TAP_COUNTS)):
            touch_tap(bridge, tap)
            bridge.command("ta_cells 0 0 0 0 0 0")
    if scenario == "wrong_load":
        since = bridge.send(io_frame(OUTPUT_ADC, WRONG_LOAD_ADC))
        bridge.wait_hardware(since, lambda row: int(row["adc1_output_current_x16"]) == WRONG_LOAD_ADC * 16,
                             "wrong-load ADC readback")

    bridge.command("ta_stage")
    bridge.command(io_frame(0, ZERO_CURRENT_ADC))
    bridge.command("confirm")
    wait_selection(bridge, "loaded-capture")
    wait_selection(bridge, "discharging")
    apply_frame(bridge)
    require(bridge.see()[1:] == (SCREEN, "discharging"), "Zero-current ADC frame was applied too late")
    outcome = "calibration-failed" if scenario == "wrong_load" else "calibration-complete"
    wait_selection(bridge, outcome)
    since = len(bridge.lines)
    idle = bridge.wait_hardware(since, outputs_idle, "output shutdown after calibration")
    bridge.send("log_stop")
    after = calibration_snapshot(bridge)
    require(before == after, "Frozen calibration changed the factory flash bytes or page status")
    return {"selection": outcome, "flash_snapshot_unchanged": True, "idle": idle}


def io_frame(output_adc, current_adc):
    return f"ta_io {INPUT_ADC} {output_adc} {current_adc} {output_adc}"


def open_wizard(bridge):
    # The dashboard consumes the first chord if a dismissible fault overlay
    # is still visible after startup. Retry from the dashboard after it clears.
    for _ in range(3):
        bridge.command("calibrate")
        try:
            wait_selection(bridge, "connect-resistor-ok", timeout=0.8)
            return
        except CaseFailure:
            if bridge.see()[1:] != ("screen/main", "none"):
                raise
    raise CaseFailure("Calibration gesture was accepted three times but the dashboard never opened the wizard")


def apply_frame(bridge):
    since = len(bridge.lines)
    bridge.command("ta_apply 0")
    bridge.wait_trace(since, ADC_APPLIED)


def wait_selection(bridge, selection, timeout=3):
    deadline = time.monotonic() + timeout
    state = None
    while time.monotonic() < deadline:
        state = bridge.see()[1:]
        if state == (SCREEN, selection):
            return
        if state[0] == SCREEN and state[1] in ("calibration-failed", "calibration-complete"):
            break
        time.sleep(0.02)
    raise CaseFailure(f"Expected wizard selection {selection!r}, last state was {state}")


def reject_reference(bridge, value):
    try:
        bridge.command(f"set_selected_value {value}")
    except ProtocolError as error:
        if str(error) == "ERR: value is invalid or out of range":
            return
        raise
    raise CaseFailure(f"Wizard accepted an off-grid reference {value} V")


def touch_tap(bridge, tap):
    values = [0] * len(TAP_COUNTS)
    values[tap] = TAP_COUNTS[tap]
    bridge.command("ta_cells " + " ".join(map(str, values)))
    time.sleep(0.4)


def calibration_snapshot(bridge):
    since = bridge.send("nvm_dump")
    bridge.wait(lambda _, line: True if line == "OK nvm_dump complete" else None,
                since=since, timeout=5, description="complete NVM dump")
    lines = bridge.lines[since:]
    heading = lines.index("Factory calibration (flash)")
    record = lines[heading + 1]
    require(re.fullmatch(r"[0-9A-F]{2}(?: [0-9A-F]{2}){59}", record) is not None,
            "Factory calibration dump is not a 60-byte record")
    return [record, *[line for line in lines if line.startswith(("Calibration page 255:", "Backup page 252:"))]]
