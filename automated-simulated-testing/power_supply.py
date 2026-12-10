"""Input supply model for battery cases."""

from dataclasses import dataclass


@dataclass(frozen=True)
class PowerSupply:
    open_circuit_mv: int = 20000
    pd: str = "65"
    resistance_mohm: float = 0.0
    efficiency: float = 0.90

    def voltage_mv(self, output_mw):
        input_ma = max(0.0, output_mw) * 1000 / (self.open_circuit_mv * self.efficiency)
        return max(0, round(self.open_circuit_mv - input_ma * self.resistance_mohm / 1000))
