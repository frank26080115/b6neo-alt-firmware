"""A series cell with a synthetic open-circuit curve and ohmic voltage drop."""

from dataclasses import dataclass, field
from math import isfinite


@dataclass(frozen=True)
class CellProfile:
    curve: tuple[tuple[float, int], ...]
    resistance_mohm: int

    def open_circuit_mv(self, soc):
        for (low, low_mv), (high, high_mv) in zip(self.curve, self.curve[1:]):
            if soc <= high:
                return low_mv + (high_mv - low_mv) * (soc - low) / (high - low)
        return self.curve[-1][1]


@dataclass
class Cell:
    profile: CellProfile
    capacity_mah: float
    resistance_mohm: float
    initial_soc: float
    charge_mah: float = field(init=False)

    def __post_init__(self):
        if not all(isfinite(value) for value in (self.capacity_mah, self.resistance_mohm, self.initial_soc)):
            raise ValueError("Cell parameters must be finite")
        if self.capacity_mah <= 0 or self.resistance_mohm <= 0 or not 0 <= self.initial_soc <= 1:
            raise ValueError("Cell requires positive capacity and resistance and a state of charge from 0 to 1")
        self.charge_mah = self.initial_soc * self.capacity_mah

    @property
    def soc(self):
        return self.charge_mah / self.capacity_mah

    @property
    def open_circuit_mv(self):
        return self.profile.open_circuit_mv(self.soc)

    def voltage_mv(self, current_ma):
        return self.open_circuit_mv + current_ma * self.resistance_mohm / 1000

    def integrate(self, current_ma, seconds):
        self.charge_mah = min(self.capacity_mah, max(0.0, self.charge_mah + current_ma * seconds / 3600))
