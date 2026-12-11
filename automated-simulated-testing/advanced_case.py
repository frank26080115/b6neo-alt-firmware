"""Firmware tests for normal termination, startup rejection and mode transitions."""

from dataclasses import replace
import time

from battery.battery_factory import LITHIUM, NICKEL
from bridge import ReceiveTimeout, TRACE
from charge_case import (PHYSICAL_PB5, CaseFailure, adc_count, check_output_idle, focus, outputs_idle,
                         prepare_charge, require, set_value, start_steady_charge, validate_charge_case,
                         wait_for_frame, wait_for_screen)
from fault_case import make_step_frame, stayed_active
from simulation import MAX_GAP_MS, Simulation, elapsed

CHARGE_COMPLETE, CHARGE_STOPPED = 0xAA, 0xFE


def validate_advanced_case(case):
    validate_charge_case(case)
    if case["kind"] == "startup_rejection":
        if (case["pack"]["series_cells"] != 6 or not case.get("balance_charge")
                or type(case["shorted_cell"]) is not int or not 1 <= case["shorted_cell"] <= 6):
            raise ValueError("Startup collapse requires 6S Balance Charge and a cell from 1 to 6")


def run_charge_completion(bridge, case):
    charge = start_steady_charge(bridge, case)
    base, scale = charge.frame, charge.scale
    chemistry = case["pack"]["chemistry"]
    count = case["pack"]["series_cells"]
    cutoff = case["settings"]["condition"]
    if chemistry in NICKEL:
        # Cover two complete 20-s averaging windows on a flat plateau. The
        # falling edge is large enough to exceed the programmed peak drop
        # after ADC quantization, while remaining in the cell-count range.
        peak = make_step_frame(base, scale, {"pack_delta_mv": 120})
        index, tick, _ = peak.apply(bridge, base)
        held = stayed_active(bridge, index + 1, tick, peak, 42000)
        tail = make_step_frame(base, scale, {"pack_delta_mv": 80})
        start, _, _ = tail.apply(bridge, peak)
        finished = wait_for_completion(bridge, start + 1, timeout=44)
        clear_end_current(bridge, charge, tail)
        return dict(steady=charge.steady, plateau=held, completed=finished)

    current_adc = adc_count(430 / scale.current_gain + scale.current_zero)
    taper = replace(base, current_count=current_adc)
    index, tick, _ = taper.apply(bridge, base, force=True)
    stayed_active(bridge, index + 1, tick, taper, 350)
    balanced = chemistry in LITHIUM and charge.simulation.battery.balance_connected
    if balanced:
        near = make_step_frame(taper, scale, {"cell_mv": {str(i): cutoff + 32 for i in range(1, count + 1)}})
    else:
        output = adc_count((cutoff + 33) * count / scale.output_gain)
        near = replace(taper, output_count=output, adc2_count=output)
    index, tick, _ = near.apply(bridge, taper)
    held = stayed_active(bridge, index + 1, tick, near, 1500, target_max_ma=220)
    tail = replace(near, current_count=adc_count(140 / scale.current_gain + scale.current_zero))
    if balanced:
        tail = make_step_frame(tail, scale, {"cell_mv": {str(i): cutoff + 7 for i in range(1, count + 1)}})
    start, _, _ = tail.apply(bridge, near)
    finished = wait_for_completion(bridge, start + 1, timeout=8)
    clear_end_current(bridge, charge, tail)
    return dict(steady=charge.steady, taper=held, completed=finished)


def clear_end_current(bridge, charge, previous):
    rest_frame = charge.scale.frame(Simulation(charge.simulation.battery).measurements)
    rest_frame.apply(bridge, previous)
    check_output_idle(wait_for_frame(bridge, rest_frame, settle_ms=250))


def wait_for_completion(bridge, since, timeout):
    first_idle = previous = None

    def match(index, line):
        nonlocal first_idle, previous
        require(bridge.fault_record(index, line) is None, f"Fault instead of charge completion: {line}")
        row = bridge.hardware.get(index)
        if row is None:
            return None
        require(not any(int(row[key]) for key in ("input_fault", "output_fault")), f"Charge fault: {row}")
        require(not int(row["gpio_output"], 16) & PHYSICAL_PB5, f"Physical output enabled during simulation: {row}")
        status = int(row["task_status"])
        if not outputs_idle(row):
            require(first_idle is None, f"Output restarted after completion: {row}")
            return None
        require(status in (CHARGE_COMPLETE, CHARGE_STOPPED), f"Charge stopped without completion status: {row}")
        tick = int(row["millis"])
        if first_idle is None:
            first_idle = tick
        else:
            require(0 < elapsed(tick, previous) <= MAX_GAP_MS, f"Missing telemetry after completion: {row}")
        previous = tick
        if elapsed(tick, first_idle) >= 400:
            return row

    try:
        return bridge.wait(match, since=since, timeout=timeout, description="fault-free charge completion")
    except ReceiveTimeout as error:
        rows = [row for index, row in bridge.hardware.items() if index >= since]
        if rows:
            raise CaseFailure(f"Charge did not terminate. Last telemetry: {rows[-1]}") from error
        raise


def run_startup_rejection(bridge, case):
    _, scale, healthy = prepare_charge(bridge, case)
    cell = case["shorted_cell"]
    short = make_step_frame(healthy, scale, {"cell_mv": {str(cell): 50}})
    short.apply(bridge, healthy)
    settled = wait_for_frame(bridge, short, settle_ms=300)
    check_output_idle(settled)
    require(int(settled[f"cell{cell}_mv"]) < 100, f"Cell {cell} has not collapsed in readback")
    # Renew tracing just before Start so even a brief PB5 command fails the test.
    trace_index, tick, _ = short.apply(bridge, short, force=True)
    declined = cell > 1
    if declined:
        decline_detected_count(bridge, trace_index + 1)
    bridge.command("confirm", expected="OK queued")
    rejection = None
    samples = 0

    def match(index, line):
        nonlocal rejection, samples
        trace = TRACE.fullmatch(line)
        require(not trace or int(trace[2]) not in (3, 4) or int(trace[3]) == 0,
                f"Startup attempted to enable output with cell {cell} shorted: {line}")
        fault = bridge.fault_record(index, line)
        if fault is not None:
            require(fault[2]["code"] in (3, 4, 16, 18), f"Unexpected startup rejection: {fault}")
            require(fault[2]["flags"] & 7 == 1, f"Output was already enabled at rejection: {fault}")
            rejection = fault[2]
        row = bridge.hardware.get(index)
        if row is not None:
            require(outputs_idle(row), f"Startup with cell {cell} shorted entered an active task: {row}")
            samples += 1
            if rejection and samples >= 5 and elapsed(int(row["millis"]), tick) >= 800:
                return dict(fault=rejection, idle=row, declined=declined)

    try:
        return bridge.wait(match, since=trace_index + 1, timeout=2, description="startup denial and idle outputs")
    except ReceiveTimeout as error:
        raise CaseFailure(f"No startup rejection recorded for shorted cell {cell}") from error


def decline_detected_count(bridge, since):
    # Detection opens the prompt before Start gets a button press.
    wait_for_charge_selection(bridge, "detected-cell-count-no")
    bridge.command("plus", expected="OK queued")
    wait_for_charge_selection(bridge, "detected-cell-count-yes")
    bridge.command("minus", expected="OK queued")
    wait_for_charge_selection(bridge, "detected-cell-count-no")
    bridge.command("confirm", expected="OK queued")
    wait_for_charge_selection(bridge, "start")
    bridge.wait_hardware(len(bridge.lines), lambda _: True, "idle after declining detected count")
    for index in range(since, len(bridge.lines)):
        trace = TRACE.fullmatch(bridge.lines[index])
        require(not trace or int(trace[2]) not in (3, 4) or int(trace[3]) == 0,
                f"Declining the detected count enabled output: {bridge.lines[index]}")
        if index in bridge.hardware:
            check_output_idle(bridge.hardware[index])


def wait_for_charge_selection(bridge, selection):
    deadline = time.monotonic() + 2
    while time.monotonic() < deadline:
        _, screen, item = bridge.see()
        if screen == "screen/charge-setting" and item == selection:
            return
        time.sleep(0.05)
    raise CaseFailure(f"Expected Charge Setting selection {selection}, got {screen}/{item}")

def run_dc_then_charge(bridge, case):
    dc_result = {}

    def dc_power_session(scale, previous):
        unloaded = replace(previous, cells=(0,) * 6, output_count=0, adc2_count=0,
                           current_count=adc_count(scale.current_zero))
        unloaded.apply(bridge, previous)
        wait_for_frame(bridge, unloaded, settle_ms=400)
        system, dc = "screen/system-setting", "screen/dc-power"
        bridge.command("confirm-hold", expected="OK queued")
        wait_for_screen(bridge, system)
        focus(bridge, system, "dc-power")
        bridge.command("confirm", expected="OK queued")
        wait_for_screen(bridge, dc)
        set_value(bridge, dc, "voltage", "8.0")
        set_value(bridge, dc, "current", "1.0")
        focus(bridge, dc, "start")
        bridge.command("confirm", expected="OK queued")
        # An obscured menu reports no row once the DC battery warning opens.
        for _ in range(30):
            if bridge.see()[2] == "none":
                break
            time.sleep(0.05)
        else:
            raise CaseFailure("DC Power battery warning did not open")
        since = len(bridge.lines)
        bridge.command("confirm", expected="OK queued")
        bridge.wait_hardware(since, lambda row: int(row["task_active"]) == 1 and int(row["output_mode"]) == 3,
                             "active DC Power")
        out = adc_count(8000 / scale.output_gain)
        running = replace(unloaded, output_count=out, adc2_count=out)
        applied, _, _ = running.apply(bridge, unloaded)
        bridge.wait_hardware(applied + 1, lambda row: int(row["task_phase"]) == 2 and running.matches(row),
                             "DC Power regulation")
        row = wait_for_frame(bridge, running, settle_ms=300)
        require(int(row["output_mode"]) == 3 and int(row["task_phase"]) == 2
                and abs(int(row["output_mv"]) - 8000) <= 100
                and not any(int(row[key]) for key in ("input_fault", "output_fault")),
                f"DC Power did not regulate before Stop: {row}")
        dc_result["regulated"] = row
        bridge.command("stop")
        rest = wait_for_frame(bridge, running, settle_ms=250)
        check_output_idle(rest)
        wait_for_screen(bridge, dc)
        for screen, destination in ((dc, system), (system, "screen/main")):
            focus(bridge, screen, "back")
            bridge.command("confirm", expected="OK queued")
            wait_for_screen(bridge, destination)
        dc_result["stopped"] = rest
        return running

    charge = start_steady_charge(bridge, case, dc_power_session)
    bridge.command("stop")
    clear_end_current(bridge, charge, charge.frame)
    row = charge.steady["regulation"]
    boost, arr = map(int, row["boost_ccr_arr"].split("/"))
    buck = int(row["buck_ccr_arr"].split("/")[0])
    require(buck == arr - 30 and 0 < boost < buck,
            "Expected the 6S charge to enter boost after stopping DC Power")
    return dict(dc_result, charge=charge.steady)
