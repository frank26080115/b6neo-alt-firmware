"""Build a fresh pack using chemistry defaults and optional cell overrides."""

from random import Random

from .battery import Battery, MAX_TAPS
from .cell import Cell
from .lithium import PROFILES as LITHIUM
from .nickle import PROFILES as NICKEL
from .pb import PROFILES as LEAD_ACID

PROFILES = LITHIUM | NICKEL | LEAD_ACID
# Battery Type picker values from battery_chemistry_t.
CHEMISTRY_IDS = {"lipo": 0, "li_ion": 1, "life": 2, "lihv": 3, "nimh": 4, "nicd": 5, "lead_acid": 6}
CELL_FIELDS = {"capacity_mah", "initial_soc", "resistance_mohm"}


def make_battery(spec):
    chemistry = spec["chemistry"]
    profile = PROFILES[chemistry]
    count = spec["series_cells"]
    allowed_counts = (3, 6) if chemistry in LEAD_ACID else range(1, 16 if chemistry in NICKEL else MAX_TAPS + 1)
    if type(count) is not int or count not in allowed_counts:
        raise ValueError(f"Invalid series count for {chemistry}: {count!r}")
    balance = spec.get("balance_connected", chemistry in LITHIUM and count > 1)
    if type(balance) is not bool or (balance and count > MAX_TAPS):
        raise ValueError("A balanced pack needs at most six taps")
    overrides = spec.get("cell_overrides", {})
    positions = {str(index) for index in range(1, count + 1)}
    if set(overrides) - positions:
        raise ValueError("Cell overrides must use one-based cell indices inside the pack")
    initial_soc = spec["initial_soc"]
    variation = spec.get("soc_variation", 0)
    if not 0 <= initial_soc <= 1 or not 0 <= variation <= 0.1:
        raise ValueError("Initial SoC must be between 0 and 1 and its variation between 0 and 0.1")
    low_soc, high_soc = max(0, initial_soc - variation), min(1, initial_soc + variation)
    random = Random(spec.get("seed", 0))
    cells = []
    for index in range(1, count + 1):
        fields = dict(capacity_mah=spec["capacity_mah"],
                      initial_soc=random.uniform(low_soc, high_soc),
                      resistance_mohm=profile.resistance_mohm)
        override = overrides.get(str(index), {})
        if set(override) - CELL_FIELDS:
            raise ValueError(f"Unrecognized override for cell {index}")
        fields.update(override)
        cells.append(Cell(profile, **fields))
    return Battery(tuple(cells), balance)
