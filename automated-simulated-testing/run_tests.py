"""Run scripted and closed-loop tests on a B6neo running debug firmware."""

import argparse
from datetime import datetime
import json
from pathlib import Path
import re
import sys

from advanced_case import run_charge_completion, run_dc_then_charge, run_startup_rejection, validate_advanced_case
from bridge import Bridge, ProtocolError, TRACE, reconnect
from calibration_case import SCENARIOS, run_calibration_case
from charge_case import CaseFailure, require, run_charge_case, validate_charge_case
from fault_case import run_fault_case, validate_fault_case
from simulation import elapsed
from usb_logger import open_serial_with_retry

CASES_DIR = Path(__file__).resolve().parent / "cases"
ADC_APPLIED, ADC_STALL, PB5, PWM, ADC_LAST_FRESH = range(1, 6)
REGRESSIONS = {"charge_completion": run_charge_completion, "startup_rejection": run_startup_rejection,
               "dc_then_charge": run_dc_then_charge}


def load_cases(directory):
    fixtures = json.loads((directory / "fixtures.json").read_text(encoding="utf-8"))
    for name, fixture in fixtures.items():
        if (set(fixture) != {"input_adc", "output_adc", "adc2", "thermistor_adc", "pd"}
                or fixture["pd"] not in ("none", "27", "65", "100")
                or any(type(fixture[key]) is not int or not 0 <= fixture[key] <= 4095
                       for key in ("input_adc", "output_adc", "adc2", "thermistor_adc"))):
            raise ValueError(f"Invalid ADC/source fixture {name}")

    cases = {}
    seen_ids = set()
    for path in sorted(directory.glob("*.json")):
        if path.name == "fixtures.json":
            continue
        case = json.loads(path.read_text(encoding="utf-8"))
        case_id = case["id"]
        if not re.fullmatch(r"[a-z0-9_]+", case_id) or case_id in seen_ids:
            raise ValueError(f"{path.name}: invalid or duplicate case ID")
        seen_ids.add(case_id)
        if case["kind"] == "calibration":
            if case["scenario"] not in SCENARIOS:
                raise ValueError(f"{path.name}: invalid calibration scenario")
            cases[case_id] = case
            continue
        if case["kind"] in ("normal_charge", "charge_fault") or case["kind"] in REGRESSIONS:
            try:
                if case["kind"] == "charge_fault":
                    validate_fault_case(case)
                elif case["kind"] in REGRESSIONS:
                    validate_advanced_case(case)
                else:
                    validate_charge_case(case)
            except (KeyError, TypeError, ValueError) as error:
                raise ValueError(f"{path.name}: {error}") from error
            cases[case_id] = case
            continue
        if case["kind"] != "adc_watchdog" or type(case["adc"]) is not int or case["adc"] not in (1, 2):
            raise ValueError(f"{path.name}: invalid kind or ADC number")
        for key in ("fault_code", "timeout_ms", "shutdown_ms"):
            if type(case[key]) is not int or not 0 < case[key] <= 255:
                raise ValueError(f"{path.name}: invalid {key}")
        fixture_ids = case.get("matrix", {}).get("fixture", [case["fixture"]])
        if (set(case.get("matrix", {})) - {"fixture"} or not isinstance(fixture_ids, list)
                or not fixture_ids or len(set(fixture_ids)) != len(fixture_ids)):
            raise ValueError(f"{path.name}: invalid fixture matrix")
        for name in fixture_ids:
            if name not in fixtures:
                raise ValueError(f"{path.name}: unknown fixture {name!r}")
            expanded_id = f"{case_id}[fixture={name}]" if "matrix" in case else case_id
            cases[expanded_id] = dict(case, fixture=name, readings=fixtures[name])
    return cases


def run_watchdog_case(bridge, case):
    readings = case["readings"]

    # Let real boot checks settle and capture the measured zero-current count.
    baseline = bridge.wait_hardware(
        bridge.send("hwlog_start"), lambda row: int(row["millis"]) >= 10000,
        "steady boot baseline", timeout=14,
    )
    require(not any(int(baseline[key]) for key in ("task_active", "input_fault", "output_fault")),
            f"Board is not idle and fault-free after boot: {baseline}")
    require(abs(int(baseline["measured_ma"])) < 100, "Unexpected output current at idle")
    current_adc = int(baseline["adc1_output_current_x16"]) >> 4

    bridge.send("log_stop")
    bridge.command("stop")
    bridge.command("enable_sim_outputs", expected="OK: outputs simulated")
    bridge.command("freeze_flash", expected="OK: flash writes simulated")
    bridge.command(f"sim_pd {readings['pd']}")
    bridge.command("ta_stage")
    bridge.command("ta_cells 0 0 0 0 0 0")
    bridge.command(f"ta_others -1 {readings['thermistor_adc']} 0")
    bridge.command(f"ta_io {readings['input_adc']} {readings['output_adc']} {current_adc} {readings['adc2']}")
    commit = len(bridge.lines)
    bridge.command("ta_apply 0")
    bridge.wait_trace(commit, ADC_APPLIED)

    # The overrides are visible in hwlog as soon as they commit, while the
    # calibrated input changes only after a complete ADC1 scan. Arming before
    # then makes the first simulated scan look like an input voltage spike.
    baseline_input_adc = int(baseline["adc1_input_voltage_x16"])
    require(baseline_input_adc > 0, "No input ADC calibration reference")
    expected_input_mv = int(baseline["input_mv"]) * readings["input_adc"] * 16 / baseline_input_adc
    bridge.wait_hardware(
        bridge.send("hwlog_start"),
        lambda row: int(row["adc1_input_voltage_x16"]) == readings["input_adc"] * 16
        and abs(int(row["input_mv"]) - expected_input_mv) <= 150,
        "calibrated input to settle after the ADC frame",
    )
    bridge.send("log_stop")
    # Commit the same settled frame to renew the short output trace window.
    bridge.command("ta_stage")
    commit = len(bridge.lines)
    bridge.command("ta_apply 0")
    bridge.wait_trace(commit, ADC_APPLIED)

    armed = bridge.send("hw_out_test 0 0 on 2000")
    bridge.wait_trace(armed, PWM, 1, timeout=1.5)
    _, armed_tick, _ = bridge.wait_trace(armed, PB5, 1, timeout=1.5)
    # Require a short healthy interval before injecting the stall. Check values
    # in the firmware readback rather than relying solely on the command reply.
    readback = bridge.wait_hardware(
        armed, lambda row: 100 <= elapsed(int(row["millis"]), armed_tick) < 1800,
        "active simulated output and ADC readback", timeout=1.5,
    )
    require(not any(int(readback[key]) for key in ("input_fault", "output_fault")),
            "A fault appeared before the stall was injected")
    require(int(readback["adc1_input_voltage_x16"]) == readings["input_adc"] * 16 and
            int(readback["adc1_output_voltage_x16"]) == readings["output_adc"] * 16 and
            int(readback["adc2_output_voltage_raw"]) == readings["adc2"], "ADC frame readback did not match")

    injected = len(bridge.lines)
    try:
        bridge.command(f"sim_stall adc{case['adc']}")
    except ProtocolError as error:
        if str(error).startswith("ERR: Hardware test running"):
            raise ProtocolError("Installed debug firmware cannot inject an ADC stall during hw_out_test. "
                                "Flash the current debug build.") from error
        raise
    stall_index, stall_tick, _ = bridge.wait_trace(injected, ADC_STALL, case["adc"])
    fresh_index, _, fresh_tick = bridge.wait_trace(stall_index + 1, ADC_LAST_FRESH)
    fault_index, fault_tick, fault = bridge.wait_fault(fresh_index + 1)
    require(fault["code"] == case["fault_code"],
            f"Expected fault {case['fault_code']}, got {fault['code']}")
    # Fault flags: simulated outputs, logical PB5, physical PB5, simulated PWM.
    require(fault["flags"] & 0x0F == 0x0B, f"Outputs were not armed in simulation at trip: {fault}")
    age = elapsed(fault_tick, fresh_tick)
    require(case["timeout_ms"] <= age <= case["timeout_ms"] + 2,
            f"Watchdog tripped after {age} ms of stale ADC data, expected {case['timeout_ms']}–"
            f"{case['timeout_ms'] + 2} ms")
    _, pb5_off, _ = bridge.wait_trace(fault_index + 1, PB5, 0)
    _, pwm_off, _ = bridge.wait_trace(fault_index + 1, PWM, 0)
    for name, tick in (("PB5", pb5_off), ("PWM", pwm_off)):
        require(elapsed(tick, fault_tick) <= case["shutdown_ms"],
                f"{name} did not shut off within {case['shutdown_ms']} ms")

    # The raw output test stops its stream on the trip. Open a fresh log and
    # require the fault and zero compares to remain visible after shutdown.
    since = bridge.send("hwlog_start")
    settled = bridge.wait_hardware(
        since, lambda row: 250 <= elapsed(int(row["millis"]), fault_tick) < 3000,
        "post-fault hardware readback",
    )
    require(int(settled["output_fault"]) == case["fault_code"], "Fault did not remain latched")
    require(all(int(settled[key]) == 0 for key in ("task_active", "output_mode", "balance_pins")) and
            all(settled[key].split("/")[0] == "0" for key in ("buck_ccr_arr", "boost_ccr_arr")),
            "Outputs did not stay off after the fault")
    for line in bridge.lines[fault_index + 1:]:
        trace = TRACE.fullmatch(line)
        if trace:
            _, event, value = map(int, trace.groups())
            require(event not in (PB5, PWM) or value == 0, "Output re-enabled after the fault")
    return dict(stall_ms=stall_tick, last_fresh_ms=fresh_tick, fault_ms=fault_tick, stale_age_ms=age,
                pb5_off_ms=pb5_off, pwm_off_ms=pwm_off, snapshot=fault, settled=settled)


def run_suite(serial, ports, port, selected, output, *, reset_first=False):
    output.mkdir(parents=True, exist_ok=False)
    results = {}
    with (output / "usb.log").open("w", encoding="utf-8", buffering=1) as transcript:
        bridge = Bridge(open_serial_with_retry(serial, ports, port, read_timeout=0.05), transcript)
        try:
            port = bridge.console.port
            uid = bridge.identity()
            print(f"B6neo {uid} on {port}. Cases that leave a fault reset before the next case.")
            reset_required = reset_first
            for case_id, case in selected.items():
                evidence = None
                result = None
                watchdog = case["kind"] == "adc_watchdog"
                calibration = case["kind"] == "calibration"
                try:
                    bridge.command("stop")
                    # Charge cases prove they are idle and fault-free before and after.
                    # Reset around watchdog cases or a failure to clear latched faults.
                    if watchdog or calibration or reset_required:
                        bridge.reboot(ports)
                        bridge.console.close()
                        bridge = reconnect(serial, ports, port, uid, transcript)
                        port = bridge.console.port
                    if watchdog:
                        evidence = run_watchdog_case(bridge, case)
                    elif calibration:
                        evidence = run_calibration_case(bridge, case, ports)
                        if evidence.get("rebooted"):
                            bridge.console.close()
                            bridge = reconnect(serial, ports, port, uid, transcript)
                            port = bridge.console.port
                            tick, screen, _ = bridge.see()
                            require(screen in ("screen/main", "screen/cell-monitor"),
                                    f"Cancel rebooted to unexpected screen {screen!r}")
                            evidence.update(reconnect_uptime_ms=tick, reconnect_screen=screen)
                    elif case["kind"] == "charge_fault":
                        evidence = run_fault_case(bridge, case)
                    elif case["kind"] in REGRESSIONS:
                        evidence = REGRESSIONS[case["kind"]](bridge, case)
                    else:
                        evidence = run_charge_case(bridge, case)
                    result = dict(status="PASS", evidence=evidence)
                except CaseFailure as error:
                    result = dict(status="FAIL", detail=str(error))
                except (ProtocolError, OSError, KeyError, ValueError) as error:
                    result = dict(status="ERROR", detail=str(error))
                finally:
                    if bridge.console.is_open:
                        try:
                            bridge.command("stop")
                            bridge.send("log_stop")
                        except (ProtocolError, OSError) as error:
                            result = dict(status="ERROR", detail=f"Cleanup not confirmed: {error}",
                                          earlier_result=result)

                results[case_id] = dict(result, case=case)
                reset_required = (case["kind"] in ("charge_fault", "startup_rejection", "adc_watchdog", "calibration")
                                  or result["status"] != "PASS")
                (output / "results.json").write_text(json.dumps({"uid": uid, "cases": results}, indent=2) + "\n",
                                                    encoding="utf-8")
                if result["status"] != "PASS":
                    detail = result["detail"]
                elif case["kind"] == "normal_charge":
                    detail = f"{evidence['median_current_ma']:g} mA over {evidence['steady_ms']} ms"
                elif case["kind"] == "charge_fault":
                    trip = evidence["steps"][-1]
                    detail = f"fault {trip['fault']['code']} after {trip['latency_ms']} ms, output stayed off"
                elif watchdog:
                    detail = f"{evidence['stale_age_ms']} ms stale data"
                else:
                    detail = case["description"]
                print(f"{result['status']} {case_id}: {detail}")
                if result["status"] == "ERROR":
                    return 2
        finally:
            bridge.console.close()
    return 1 if any(result["status"] == "FAIL" for result in results.values()) else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    selection = parser.add_mutually_exclusive_group(required=True)
    selection.add_argument("--list", action="store_true", help="list test cases without opening USB")
    selection.add_argument("--case", action="append", help="case ID or expanded variant ID (repeatable)")
    selection.add_argument("--all", action="store_true", help="run every case")
    selection.add_argument("--normal-charge", action="store_true", help="run the normal-charge cases only")
    selection.add_argument("--charge-faults", action="store_true", help="run the in-charge fault sequences only")
    selection.add_argument("--charge-completion", action="store_true", help="run charge-termination cases only")
    selection.add_argument("--calibration", action="store_true", help="run the factory calibration wizard cases only")
    parser.add_argument("--port", help="COM port or number (autodetected if omitted)")
    parser.add_argument("--reset-first", action="store_true", help="reboot before the first case to clear a prior fault")
    parser.add_argument("--output-dir", type=Path, help="new directory for the transcript and results")
    args = parser.parse_args()
    try:
        cases = load_cases(CASES_DIR)
        if args.list:
            for key, case in cases.items():
                print(f"{key}: {case['description']}")
            return 0
        selected = {}
        requested = cases if args.all else args.case
        if args.normal_charge:
            requested = [key for key, case in cases.items() if case["kind"] == "normal_charge"]
        if args.charge_faults:
            requested = [key for key, case in cases.items() if case["kind"] == "charge_fault"]
        if args.charge_completion:
            requested = [key for key, case in cases.items() if case["kind"] == "charge_completion"]
        if args.calibration:
            requested = [key for key, case in cases.items() if case["kind"] == "calibration"]
        for key in requested:
            matches = {name: case for name, case in cases.items() if name == key or case["id"] == key}
            if not matches:
                parser.error(f"Unknown case {key!r}. Use --list to see available cases.")
            selected.update(matches)
        if not selected:
            parser.error("No cases found")

        try:
            import serial
            from serial.tools import list_ports
        except ImportError as error:
            raise ProtocolError("Install pyserial with: python -m pip install pyserial") from error

        output = args.output_dir or Path("build") / "sim-tests" / datetime.now().strftime("%Y-%m-%d_%H-%M-%S-%f")
        print("Use an unloaded charger with no battery or load on its output.")
        print(f"Evidence: {output}")
        return run_suite(serial, list_ports.comports, args.port, selected, output, reset_first=args.reset_first)
    except (OSError, ProtocolError, KeyError, TypeError, ValueError) as error:
        print(f"Test setup failed: {error}", file=sys.stderr)
        return 2
    except KeyboardInterrupt:
        print("Test run interrupted.", file=sys.stderr)
        return 130


if __name__ == "__main__":
    sys.exit(main())
