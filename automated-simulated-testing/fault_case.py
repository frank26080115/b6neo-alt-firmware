"""Timed disturbances and shutdown checks starting from a healthy charge."""

from dataclasses import asdict, replace

from battery.battery_factory import LITHIUM
from bridge import ReceiveTimeout, TRACE
from charge_case import (PHYSICAL_PB5, CaseFailure, adc_count, outputs_idle, require,
                         start_steady_charge, validate_charge_case)
from simulation import MAX_GAP_MS, elapsed

STEP_INPUTS = {"cell_mv", "cell_drop_mv", "balance_connected", "pack_delta_mv",
               "input_mv", "pd", "thermistor_count", "adc2_mv", "current_ma"}
# Fault flags identify the logical PB5 and simulated PWM at capture.
RUNNING_FLAGS = 0x0B
TRACE_PB5, TRACE_PWM_ENABLED = 3, 4
OUTPUT_OFF_TRACE_MS = 1000
SHUTDOWN_READBACK_MS = 250
STAY_OFF_MS = 400


def validate_fault_case(case):
    validate_charge_case(case)
    pack = case["pack"]
    steps = case["steps"]
    if not isinstance(steps, list) or not steps:
        raise ValueError("Fault case requires a sequence of steps")
    positions = {str(i) for i in range(1, pack["series_cells"] + 1)}
    has_taps = pack.get("balance_connected", pack["chemistry"] in LITHIUM and pack["series_cells"] > 1)
    for index, step in enumerate(steps):
        stimulus = step["set"]
        if not step["name"] or set(stimulus) - STEP_INPUTS:
            raise ValueError("Step requires a name and recognized stimulus fields")
        if "cell_mv" in stimulus and "cell_drop_mv" in stimulus:
            raise ValueError("Choose an absolute cell voltage or a cell drop")
        for field in ("cell_mv", "cell_drop_mv"):
            if field in stimulus:
                if (not has_taps or set(stimulus[field]) - positions
                        or any(type(mv) is not int or not 0 <= mv <= 4500 for mv in stimulus[field].values())):
                    raise ValueError("Cell stimulus requires connected taps and valid one-based positions and voltages")
        if "balance_connected" in stimulus and stimulus["balance_connected"] is not False:
            raise ValueError("Use balance_connected=false to remove taps, or omit it to restore them")
        if "pd" in stimulus and stimulus["pd"] not in ("none", "27", "65", "100"):
            raise ValueError("Invalid simulated PD state")
        for key, limits in {"input_mv": (0, 35000), "adc2_mv": (0, 32000),
                            "pack_delta_mv": (-8000, 8000), "thermistor_count": (0, 4095),
                            "current_ma": (-2600, 2600)}.items():
            if key in stimulus and not valid_int(stimulus[key], *limits):
                raise ValueError(f"Invalid {key}")
        if index == len(steps) - 1:
            if (set(step) - {"name", "set", "fault_codes", "within_ms", "min_ms", "latched"}
                    or not step["fault_codes"] or any(not valid_int(code, 1, 255) for code in step["fault_codes"])
                    or not valid_int(step["within_ms"], 1, 30000)
                    or not valid_int(step.get("min_ms", 0), 0, step["within_ms"])
                    or type(step.get("latched", False)) is not bool):
                raise ValueError("Final step must expect one or more fault codes and a deadline")
        elif (set(step) - {"name", "set", "healthy_ms", "max_ms", "bleed_cell", "target_max_ma"}
              or not valid_int(step["healthy_ms"], 50, 30000)
              or not valid_int(step.get("max_ms", 30000), step["healthy_ms"], 30000)
              or ("bleed_cell" in step and (not has_taps or not valid_int(step["bleed_cell"], 1, len(positions))))
              or ("target_max_ma" in step and not valid_int(step["target_max_ma"], 1, 1000))):
            raise ValueError("Intermediate steps must specify a healthy observation time and optional maximum duration")


def valid_int(value, minimum, maximum):
    return type(value) is int and minimum <= value <= maximum


def make_step_frame(base, scale, stimulus):
    """Build one coherent frame relative to the healthy pre-disturbance frame."""
    cells = list(base.cells)
    pack_mv = base.output_count * scale.output_gain
    for field in ("cell_mv", "cell_drop_mv"):
        for text, mv in stimulus.get(field, {}).items():
            index = int(text) - 1
            gain = scale.cell_gains[index]
            old_mv = cells[index] * gain
            cell_mv = mv if field == "cell_mv" else max(0, old_mv - mv)
            cells[index] = adc_count(cell_mv / gain)
            pack_mv += (cells[index] - base.cells[index]) * gain
    pack_mv += stimulus.get("pack_delta_mv", 0)
    if stimulus.get("balance_connected") is False:
        cells = [0] * len(cells)
    output_count = adc_count(pack_mv / scale.output_gain)
    return replace(base, cells=tuple(cells), output_count=output_count,
                   input_count=adc_count(stimulus["input_mv"] / scale.input_gain)
                   if "input_mv" in stimulus else base.input_count,
                   adc2_count=adc_count(stimulus["adc2_mv"] / scale.output_gain)
                   if "adc2_mv" in stimulus else output_count,
                   current_count=adc_count(stimulus["current_ma"] / scale.current_gain + scale.current_zero)
                   if "current_ma" in stimulus else base.current_count,
                   thermistor_count=stimulus.get("thermistor_count", base.thermistor_count))


def run_fault_case(bridge, case):
    charge = start_steady_charge(bridge, case)
    base = charge.frame
    pd_default = charge.simulation.supply.pd
    frame, pd = base, pd_default
    evidence = []
    previous_step = None
    stage_start = charge.steady["regulation_index"] + 1
    for step in case["steps"]:
        stimulus = step["set"]
        next_pd = stimulus.get("pd", pd_default)
        if next_pd != pd:
            bridge.command(f"sim_pd {next_pd}")
        pd = next_pd
        next_frame = make_step_frame(base, charge.scale, stimulus)
        index, tick, frame_id = next_frame.apply(bridge, frame, force=True)
        frame = next_frame
        for line in bridge.lines[stage_start:index]:
            require(bridge.fault_record(0, line) is None, f"Fault before {step['name']} was applied: {line}")
        if previous_step:
            duration = elapsed(tick, previous_step["applied_ms"])
            evidence[-1]["duration_ms"] = duration
            require(duration <= previous_step.get("max_ms", 30000),
                    f"{previous_step['name']} lasted {duration} ms, longer than its configured maximum")
        observation = dict(name=step["name"], applied_ms=tick, frame_id=frame_id, frame=asdict(frame))
        if "healthy_ms" in step:
            observation.update(stayed_active(bridge, index + 1, tick, frame, step["healthy_ms"],
                                             bleed_cell=step.get("bleed_cell"), target_max_ma=step.get("target_max_ma")))
            stage_start = observation["last_healthy_index"] + 1
            previous_step = dict(step, applied_ms=tick)
            evidence.append(observation)
            continue

        trace_start = tick
        # Keep the firmware trace armed through the expected debounce window
        # by committing the identical frame again before the earliest trip.
        if step.get("min_ms", 0) >= 700 and step["within_ms"] >= OUTPUT_OFF_TRACE_MS:
            stayed_active(bridge, index + 1, tick, frame, step["min_ms"] - 200)
            _, trace_start, _ = frame.apply(bridge, frame, force=True)
            observation["trace_rearmed_ms"] = trace_start
        fault_index, fault_tick, fault = wait_for_expected_fault(bridge, index + 1, tick, frame, step)
        observation.update(fault=fault, fault_ms=fault_tick, latency_ms=elapsed(fault_tick, tick))
        if elapsed(fault_tick, trace_start) + 5 < OUTPUT_OFF_TRACE_MS:
            _, pb5_tick, _ = bridge.wait_trace(fault_index + 1, TRACE_PB5, 0)
            require(elapsed(pb5_tick, fault_tick) <= 5, f"Logical PB5 took {elapsed(pb5_tick, fault_tick)} ms to turn off")
            observation["pb5_off_ms"] = pb5_tick

        # Restore healthy values without a Stop or button press. Verify that
        # removing the trigger cannot restart the session that just faulted.
        if pd != pd_default:
            bridge.command(f"sim_pd {pd_default}")
        rest = replace(base, current_count=adc_count(charge.scale.current_zero))
        restored_index, restored_tick, _ = rest.apply(bridge, frame, force=True)
        observation.update(verify_shutdown(bridge, fault_index + 1, fault_tick, restored_index, restored_tick,
                                           step["fault_codes"], latched=step.get("latched", False)))
        evidence.append(observation)
    return dict(steady=charge.steady, steps=evidence)


def stayed_active(bridge, since, start_ms, frame, duration_ms, *, bleed_cell=None, target_max_ma=None):
    first, previous, samples = None, None, 0
    seen_bleed = 0
    minimum_target = None

    def match(index, line):
        nonlocal first, previous, samples, seen_bleed, minimum_target
        require(bridge.fault_record(index, line) is None, f"Fault during the healthy interval: {line}")
        row = bridge.hardware.get(index)
        if row is None:
            return None
        require(int(row["task_active"]) == 1 and int(row["output_mode"]) == 1 and int(row["task_phase"]) == 1
                and not int(row["input_fault"]) and not int(row["output_fault"])
                and not int(row["gpio_output"], 16) & PHYSICAL_PB5
                and all(int(row[key].split("/")[0]) > 0 for key in ("buck_ccr_arr", "boost_ccr_arr")),
                f"Charge stopped or faulted: {row}")
        if not frame.matches(row):
            return None
        tick = int(row["millis"])
        if first is None:
            require(elapsed(tick, start_ms) <= MAX_GAP_MS, f"Late readback of the applied frame: {row}")
            first = tick
        elif not 0 < elapsed(tick, previous) <= MAX_GAP_MS:
            raise CaseFailure(f"Missing fresh telemetry during healthy interval: {row}")
        previous = tick
        samples += 1
        seen_bleed |= int(row["balance_pins"])
        target = int(row["target_ma"])
        minimum_target = target if minimum_target is None else min(minimum_target, target)
        if samples >= 2 and elapsed(tick, start_ms) >= duration_ms:
            if bleed_cell is not None:
                require(seen_bleed == 1 << (bleed_cell - 1), f"Expected only cell {bleed_cell} to bleed, mask={seen_bleed}")
            if target_max_ma is not None:
                require(0 < minimum_target <= target_max_ma, f"Expected reduced current request, got {minimum_target} mA")
            return dict(healthy_samples=samples, first_healthy_ms=first, last_healthy_ms=tick, last_healthy_index=index)

    return bridge.wait(match, since=since, timeout=duration_ms / 1000 + 2, description="continuous charging")


def wait_for_expected_fault(bridge, since, start_ms, frame, step):
    try:
        index, tick, fault = bridge.wait_fault(since, timeout=step["within_ms"] / 1000 + 1.5)
    except ReceiveTimeout as error:
        rows = [row for index, row in bridge.hardware.items() if index >= since]
        if rows:
            raise CaseFailure(f"No expected fault after {step['name']}. Last telemetry: {rows[-1]}") from error
        raise
    require(fault["code"] in step["fault_codes"], f"Unexpected first fault after {step['name']}: {fault}")
    latency = elapsed(tick, start_ms)
    require(step.get("min_ms", 0) <= latency <= step["within_ms"], f"Fault after {latency} ms: {fault}")
    require(fault["flags"] & 0x0F == RUNNING_FLAGS and fault["output_mode"] == 1 and fault["task_phase"] == 1,
            f"Expected active simulated charging at the fault: {fault}")
    require(fault["adc1_input_x16"] == 16 * frame.input_count and fault["adc1_output_x16"] == 16 * frame.output_count
            and fault["adc1_current_x16"] == 16 * frame.current_count
            and fault["adc1_thermistor_x16"] == 16 * frame.thermistor_count
            and fault["adc2_raw"] == frame.adc2_count, f"Fault snapshot did not use the injected ADC frame: {fault}")
    return index, tick, fault


def verify_shutdown(bridge, since, fault_ms, restore_index, restore_ms, fault_codes, *, latched=False):
    first, previous, observed_fault = None, None, False

    def match(index, line):
        nonlocal first, previous, observed_fault
        trace = TRACE.fullmatch(line)
        if trace:
            require(int(trace[2]) not in (TRACE_PB5, TRACE_PWM_ENABLED) or int(trace[3]) == 0,
                    f"Power stage re-enabled: {line}")
        fault = bridge.fault_record(index, line)
        require(fault is None or fault[2]["code"] in fault_codes, f"Another fault followed shutdown: {line}")
        row = bridge.hardware.get(index)
        if row is None:
            return None
        tick = int(row["millis"])
        if elapsed(tick, fault_ms) > 0x7FFFFFFF:
            return None
        require(outputs_idle(row), f"Outputs stayed on or restarted after fault: {row}")
        active_fault = any(int(row[key]) in fault_codes for key in ("input_fault", "output_fault"))
        observed_fault |= active_fault
        if first is None:
            require(elapsed(tick, fault_ms) <= SHUTDOWN_READBACK_MS, f"Late shutdown readback: {row}")
            first = tick
        elif not 0 < elapsed(tick, previous) <= MAX_GAP_MS:
            raise CaseFailure(f"Missing fresh telemetry after shutdown: {row}")
        previous = tick
        if index > restore_index and elapsed(tick, restore_ms) >= STAY_OFF_MS:
            require(observed_fault, "The hardware log did not report the fault after shutdown")
            require(not latched or active_fault, "The fault cleared when healthy ADC readings were restored")
            return dict(first_idle_ms=first, restored_ms=restore_ms, stayed_off=row)

    return bridge.wait(match, since=since, timeout=3, description="shutdown and no restart after restoring sensors")
