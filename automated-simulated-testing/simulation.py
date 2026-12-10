"""Run the battery plant independently of the USB transport."""

from dataclasses import dataclass

from power_supply import PowerSupply

CHARGE_OUTPUT = 1
REGULATE_CHARGE = 1
MEASURE_RESISTANCE = 5
CHARGE_ARR = 1439
IR_ARR = 7199
MAX_GAP_MS = 400
# The captures describe converter voltage better than current. Use an effective
# droop for a tractable 50 ms feedback loop and keep it independent of target_ma.
CONVERTER_RESISTANCE_OHMS = 2.0
MAX_PLANT_CURRENT_MA = 2600


def elapsed(later, earlier):
    return (later - earlier) & 0xFFFFFFFF


@dataclass(frozen=True)
class Actuators:
    millis: int
    active: bool
    output_mode: int
    phase: int
    ccr1: int
    ccr2: int
    arr: int
    bleed_mask: int

    @classmethod
    def from_hardware_row(cls, row):
        ccr1, arr1 = map(int, row["boost_ccr_arr"].split("/"))
        ccr2, arr2 = map(int, row["buck_ccr_arr"].split("/"))
        if arr1 != arr2 or not all(0 <= compare <= arr1 + 1 for compare in (ccr1, ccr2)):
            raise ValueError("Inconsistent PWM compare or period in hardware log")
        return cls(int(row["millis"]), bool(int(row["task_active"])), int(row["output_mode"]),
                   int(row["task_phase"]), ccr1, ccr2, arr1, int(row["balance_pins"]))


@dataclass(frozen=True)
class Measurements:
    input_mv: int
    output_mv: int
    current_ma: int
    cell_mv: tuple[int, ...]


class Simulation:
    def __init__(self, battery, supply=PowerSupply()):
        self.battery = battery
        self.supply = supply
        self.previous = None
        self.current_ma = 0
        self.measurements = self.measure(0)

    def advance(self, actuators):
        if self.previous is not None:
            gap = elapsed(actuators.millis, self.previous.millis)
            if not 0 < gap <= MAX_GAP_MS:
                raise ValueError(f"Invalid interval between hardware samples: {gap} ms")
            self.battery.integrate(self.current_ma, self.previous.bleed_mask, gap / 1000)
        self.current_ma = self.converter_current(actuators)
        self.previous = actuators
        self.measurements = self.measure(actuators.bleed_mask)
        return self.measurements

    def converter_current(self, state):
        if not state.active or not self.battery.main_connected:
            return 0
        pack_mv = self.battery.open_circuit_mv
        if state.phase == MEASURE_RESISTANCE and state.arr == IR_ARR and state.ccr2 == 0:
            # Fit the two brief, reported IR plateaus at roughly 11.4 V and 23.1 V.
            discharge_ma = (34000 + 1.46 * pack_mv) * state.ccr1 / (state.arr + 1)
            return -min(MAX_PLANT_CURRENT_MA, discharge_ma)
        if (state.phase == REGULATE_CHARGE and state.output_mode == CHARGE_OUTPUT
                and state.arr == CHARGE_ARR and state.ccr1 and state.ccr2):
            converter_mv = self.measurements.input_mv * state.ccr2 / state.ccr1
            current_ma = (converter_mv - pack_mv) / (CONVERTER_RESISTANCE_OHMS + self.battery.resistance_ohms)
            return min(MAX_PLANT_CURRENT_MA, max(0, current_ma))
        return 0

    def measure(self, bleed_mask):
        pack_mv, cell_mv = self.battery.voltages_mv(self.current_ma, bleed_mask)
        # The normal fixtures keep the main leads attached. An open fixture with
        # no residual model presents zero on the isolated output sense node.
        output_mv = max(0, round(pack_mv or 0))
        input_mv = self.supply.voltage_mv(output_mv * self.current_ma / 1000)
        return Measurements(input_mv, output_mv, round(self.current_ma), cell_mv)
