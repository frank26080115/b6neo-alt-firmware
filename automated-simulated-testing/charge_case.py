"""Normal-charge cases driven by the UI and the PWM-to-battery feedback loop."""

from dataclasses import asdict, dataclass, replace
from math import isfinite
from statistics import median
import time

from battery.battery_factory import CHEMISTRY_IDS, LITHIUM, NICKEL, make_battery
from bridge import ProtocolError, ReceiveTimeout
from simulation import Actuators, CHARGE_OUTPUT, REGULATE_CHARGE, Simulation, elapsed

ADC_APPLIED = 1
PHYSICAL_PB5 = 1 << 21
STEADY_MS = 1500
POWER_PROFILE_MV = 20000
PROBE_COUNTS = (2000, 850)  # Near 3.3 V per tap and 7.6 V at the output.


class CaseFailure(Exception):
    """The firmware behaved differently from the case expectation."""


def require(condition, detail):
    if not condition:
        raise CaseFailure(detail)


@dataclass(frozen=True)
class AdcFrame:
    cells: tuple[int, ...]
    input_count: int
    output_count: int
    current_count: int
    adc2_count: int
    thermistor_count: int = 1800

    def apply(self, bridge, previous=None, *, force=False):
        if self == previous and not force:
            return
        bridge.command("ta_stage")
        if previous is None or self.thermistor_count != previous.thermistor_count:
            bridge.command(f"ta_others -1 {self.thermistor_count} 0")
        if previous is None or self.cells != previous.cells:
            bridge.command("ta_cells " + " ".join(map(str, self.cells)))
        bridge.command(f"ta_io {self.input_count} {self.output_count} {self.current_count} {self.adc2_count}")
        since = len(bridge.lines)
        bridge.command("ta_apply 0")
        return bridge.wait_trace(since, ADC_APPLIED)

    def matches(self, row):
        return (int(row["adc1_input_voltage_x16"]) == self.input_count * 16
                and int(row["adc1_output_voltage_x16"]) == self.output_count * 16
                and int(row["adc2_output_voltage_raw"]) == self.adc2_count
                and int(row["adc1_output_current_x16"]) == self.current_count * 16
                and int(row["adc1_thermistor_x16"]) == self.thermistor_count * 16
                and all(int(row[f"adc1_cell_{index}_x16"]) == count * 16
                        for index, count in enumerate(self.cells, 1)))


@dataclass(frozen=True)
class AdcScale:
    cell_gains: tuple[float, ...]
    input_gain: float
    output_gain: float
    current_gain: float
    current_zero: float

    def frame(self, readings):
        output_count = adc_count(readings.output_mv / self.output_gain)
        return AdcFrame(tuple(adc_count(mv / gain) for mv, gain in zip(readings.cell_mv, self.cell_gains)),
                        adc_count(readings.input_mv / self.input_gain),
                        output_count, adc_count(readings.current_ma / self.current_gain + self.current_zero),
                        output_count)


@dataclass
class RunningCharge:
    simulation: Simulation
    scale: AdcScale
    frame: AdcFrame
    steady: dict


def validate_charge_case(case):
    settings = case["settings"]
    if set(settings) != {"charge_current_ma", "condition"}:
        raise ValueError("Normal charge requires charge_current_ma and condition")
    current = settings["charge_current_ma"]
    condition = settings["condition"]
    chemistry = case["pack"]["chemistry"]
    ranges = {"lipo": (4150, 4200), "li_ion": (4050, 4100), "life": (3580, 3650),
              "lihv": (4250, 4350), "lead_acid": (2300, 2400)}
    if type(condition) is not int or type(current) is not int or not 200 <= current <= 1000 or current % 100:
        raise ValueError("Invalid charge current or condition")
    if chemistry in NICKEL:
        if not -12 <= condition <= -3:
            raise ValueError("Nickel condition must be a signed delta-peak value from -12 to -3 mV")
    else:
        minimum, maximum = ranges[chemistry]
        if condition % 10 or not minimum <= condition <= maximum:
            raise ValueError("Invalid per-cell charge cutoff")
    make_battery(case["pack"])
    if type(case.get("balance_charge", False)) is not bool or (
            case.get("balance_charge") and chemistry not in LITHIUM):
        raise ValueError("Balance Charge requires a lithium chemistry")


def run_charge_case(bridge, case):
    charge = start_steady_charge(bridge, case)
    bridge.command("stop")
    rest_frame = charge.scale.frame(Simulation(charge.simulation.battery).measurements)
    rest_frame.apply(bridge, charge.frame)
    idle = wait_for_frame(bridge, rest_frame, settle_ms=250)
    check_output_idle(idle)
    return dict(charge.steady, stopped=idle, adc_scale=asdict(charge.scale),
                initial_cells=[dict(soc=cell.initial_soc, capacity_mah=cell.capacity_mah,
                                    resistance_mohm=cell.resistance_mohm)
                               for cell in charge.simulation.battery.cells])


def start_steady_charge(bridge, case, before_charge=None):
    simulation, scale, initial_frame = prepare_charge(bridge, case, before_charge)
    chemistry = case["pack"]["chemistry"]
    since = len(bridge.lines)
    bridge.command("confirm", expected="OK queued")
    last_frame, steady = check_regulation(bridge, since, simulation, scale, initial_frame, chemistry,
                                          case["settings"]["charge_current_ma"], task_mode(case))
    return RunningCharge(simulation, scale, last_frame, steady)


def prepare_charge(bridge, case, before_charge=None):
    pack = make_battery(case["pack"])
    simulation = Simulation(pack)
    baseline = bridge.wait_hardware(
        bridge.send("hwlog_start"), lambda row: int(row["millis"]) >= 10000,
        "boot checks to finish", timeout=14,
    )
    # The USB cable may only provide 9 V before the virtual PD contract is
    # installed. Permit just the idle cutoff warning during calibration setup.
    check_output_idle(baseline, allowed_input_fault=23)
    bridge.command("enable_sim_outputs", expected="OK: outputs simulated")
    bridge.command("freeze_flash", expected="OK: flash writes simulated")
    bridge.command(f"sim_pd {simulation.supply.pd}")
    scale, previous_frame = measure_adc_scale(bridge, baseline)
    if before_charge is not None:
        previous_frame = before_charge(scale, previous_frame)

    # Set the case's saved count with the balance lead unplugged, then insert the modeled pack.
    unplugged = replace(previous_frame, cells=(0,) * 6)
    unplugged.apply(bridge, previous_frame)
    wait_for_frame(bridge, unplugged, settle_ms=250)
    configure_charge(bridge, case)

    initial_frame = scale.frame(simulation.measurements)
    initial_frame.apply(bridge, unplugged)
    wait_for_frame(bridge, initial_frame, settle_ms=500)
    return simulation, scale, initial_frame


def task_mode(case):
    return int(case["pack"]["chemistry"] in LITHIUM and not case.get("balance_charge"))


def adc_count(value):
    if not isfinite(value) or not 0 <= round(value) <= 4095:
        raise ProtocolError(f"Modeled reading outside ADC range: {value:.1f} counts")
    return round(value)


def measure_adc_scale(bridge, baseline):
    # Probe the active calibration through telemetry. The NVM dump only reports
    # the saved factory record, which need not match what this boot is using.
    input_count = int(baseline["adc1_input_voltage_x16"]) / 16
    zero_count = int(baseline["adc1_output_current_x16"]) // 16
    input_mv = int(baseline["input_mv"])
    require(input_count > 0 and input_mv >= 7500, "No usable input ADC reference after boot")
    input_gain = input_mv / input_count
    cell_count, output_count = PROBE_COUNTS
    probe_a = AdcFrame((cell_count,) * 6, adc_count(POWER_PROFILE_MV / input_gain), output_count,
                       zero_count + 32, output_count)
    probe_b = AdcFrame(probe_a.cells, probe_a.input_count, output_count, zero_count + 128, output_count)
    probe_a.apply(bridge)
    first = wait_for_frame(bridge, probe_a, settle_ms=700)
    probe_b.apply(bridge, probe_a)
    second = wait_for_frame(bridge, probe_b, settle_ms=700)
    for row in (first, second):
        check_output_idle(row, check_current=False)
    current_gain = (int(second["measured_ma"]) - int(first["measured_ma"])) / (probe_b.current_count - probe_a.current_count)
    cell_gains = tuple((int(second[f"cell{index}_mv"]) + 1) / cell_count for index in range(1, 7))
    output_gain = (int(second["output_mv"]) + 3) / output_count
    if not (4 <= current_gain <= 15 and 1 <= min(cell_gains) <= max(cell_gains) <= 2.5 and 7 <= output_gain <= 11
            and abs(int(second["input_mv"]) - POWER_PROFILE_MV) <= 200):
        raise ProtocolError(f"ADC calibration probe did not settle: first={first}, second={second}")
    current_zero = probe_a.current_count - (int(first["measured_ma"]) + 1) / current_gain
    return AdcScale(cell_gains, int(second["input_mv"]) / probe_b.input_count, output_gain,
                    current_gain, current_zero), probe_b


def wait_for_frame(bridge, frame, settle_ms):
    first_ms = None

    def settled(row):
        nonlocal first_ms
        if not frame.matches(row):
            return False
        tick = int(row["millis"])
        if first_ms is None:
            first_ms = tick
        return elapsed(tick, first_ms) >= settle_ms

    return bridge.wait_hardware(len(bridge.lines), settled, "ADC frame readback and settled measurements", timeout=4)


def configure_charge(bridge, case):
    chemistry = case["pack"]["chemistry"]
    count = case["pack"]["series_cells"]
    settings = case["settings"]
    main, system, parameters, charge = ("screen/main", "screen/system-setting",
                                        "screen/task-parameters", "screen/charge-setting")
    wait_for_screen(bridge, main)
    bridge.command("confirm-hold", expected="OK queued")
    wait_for_screen(bridge, system)
    focus(bridge, system, "task-parameters")
    bridge.command("confirm", expected="OK queued")
    wait_for_screen(bridge, parameters)
    for item, value in (("safety-timer", "off"), ("capacity-limit", "off"),
                        ("trickle-charge", "0"), ("holding-voltage", "0")):
        set_value(bridge, parameters, item, value)
    for screen in (parameters, system):
        focus(bridge, screen, "back")
        bridge.command("confirm", expected="OK queued")
        wait_for_screen(bridge, system if screen == parameters else main)
    for _ in range(4):
        if bridge.see()[1] == charge:
            break
        bridge.command("confirm", expected="OK queued")
        time.sleep(0.15)
    wait_for_screen(bridge, charge)
    condition = settings["condition"]
    for item, value in (
        ("battery-type", CHEMISTRY_IDS[chemistry]),
        ("task-mode", task_mode(case)),
        ("battery-cell", count),
        ("condition", condition if chemistry in NICKEL else f"{condition / 1000:.2f}"),
        ("charge-current", f"{settings['charge_current_ma'] / 1000:.1f}"),
    ):
        set_value(bridge, charge, item, value)
    focus(bridge, charge, "start")


def wait_for_screen(bridge, screen):
    deadline = time.monotonic() + 3
    while time.monotonic() < deadline:
        state = bridge.see()
        if state[1] == screen:
            return state
        time.sleep(0.05)
    raise CaseFailure(f"Expected {screen}, last UI state was {state}")


def focus(bridge, screen, item):
    for _ in range(28):
        _, actual_screen, selected = bridge.see()
        require(actual_screen == screen, f"While looking for {item}, got {actual_screen} instead of {screen}")
        if selected == item:
            return
        bridge.command("minus", expected="OK queued")
        # Acknowledgement means queued. Allow the keypad task to consume it.
        time.sleep(0.12)
    raise CaseFailure(f"Could not focus {screen} / {item}, last selected {selected}")


def set_value(bridge, screen, item, value):
    focus(bridge, screen, item)
    bridge.command(f"set_selected_value {value}")
    wait_for_screen(bridge, screen)


def outputs_idle(row):
    return (not any(int(row[key]) for key in ("task_active", "output_mode", "balance_pins"))
            and not int(row["gpio_output"], 16) & PHYSICAL_PB5
            and all(row[key].split("/")[0] == "0" for key in ("buck_ccr_arr", "boost_ccr_arr")))


def check_output_idle(row, check_current=True, *, allowed_input_fault=0):
    require(outputs_idle(row), f"Expected idle outputs: {row}")
    require(int(row["input_fault"]) in (0, allowed_input_fault) and not int(row["output_fault"]),
            f"Unexpected fault with idle outputs: {row}")
    if check_current:
        require(abs(int(row["measured_ma"])) <= 100, f"Unexpected current with idle outputs: {row}")


def check_regulation(bridge, since, simulation, scale, frame, chemistry, current_ma, requested_mode):
    deadline = time.monotonic() + (95 if chemistry in NICKEL else 25)
    steady = []
    last = None
    started = False
    tolerance = max(110, current_ma * 0.25)
    while time.monotonic() < deadline:
        try:
            index, row = bridge.wait_hardware_indexed(since, frame.matches, "fresh charge telemetry", timeout=2)
        except ReceiveTimeout as error:
            raise ProtocolError(f"{error}; last matched row: {last}") from error
        fault = next((line for line in bridge.lines[since:index + 1]
                      if line.startswith("#,") and ",FAULT," in line), None)
        require(fault is None, f"Charge emitted a fault snapshot: {fault}")
        require(not int(row["input_fault"]) and not int(row["output_fault"]), f"Charge reported a fault: {row}")
        require(not int(row["gpio_output"], 16) & PHYSICAL_PB5, f"Physical PB5 asserted during simulation: {row}")
        state = Actuators.from_hardware_row(row)
        require(not started or state.active, f"Charge stopped before reaching steady current: {row}")
        if state.active:
            started = True
            require(int(row["chemistry"]) == CHEMISTRY_IDS[chemistry]
                    and int(row["task_mode"]) == requested_mode,
                    f"Unexpected chemistry or task while active: {row}")
        last = row
        try:
            readings = simulation.advance(state)
        except ValueError as error:
            raise ProtocolError(f"{error}; last row: {row}") from error
        measured = int(row["measured_ma"])
        target = int(row["target_ma"])
        if (started and state.phase == REGULATE_CHARGE and state.output_mode == CHARGE_OUTPUT
                and abs(target - current_ma) <= 40 and abs(measured - current_ma) <= tolerance
                and state.ccr1 and state.ccr2):
            steady.append((state.millis, measured))
            if elapsed(state.millis, steady[0][0]) >= STEADY_MS:
                return frame, dict(steady_ms=elapsed(state.millis, steady[0][0]),
                            steady_samples=len(steady), median_current_ma=median(value for _, value in steady),
                            final_soc=[cell.soc for cell in simulation.battery.cells],
                            regulation_index=index, regulation=row)
        else:
            steady.clear()
        new_frame = scale.frame(readings)
        new_frame.apply(bridge, frame)
        frame = new_frame
        since = index + 1
    raise CaseFailure(f"Charge did not settle near {current_ma} mA. Last telemetry: {last}")
