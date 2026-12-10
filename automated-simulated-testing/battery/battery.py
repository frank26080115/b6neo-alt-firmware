"""Series pack, lead resistance and individually switched balance shunts."""

from dataclasses import dataclass, field

from .cell import Cell

MAX_TAPS = 6
BALANCE_RESISTANCE_OHMS = 7.5


@dataclass
class Battery:
    cells: tuple[Cell, ...]
    balance_connected: bool
    lead_resistance_mohm: float = 15.0
    main_connected: bool = True
    missing_taps: set[int] = field(default_factory=set)

    @property
    def open_circuit_mv(self):
        return sum(cell.open_circuit_mv for cell in self.cells)

    @property
    def resistance_ohms(self):
        return (self.lead_resistance_mohm + sum(cell.resistance_mohm for cell in self.cells)) / 1000

    def cell_currents(self, pack_ma, balance_mask):
        main_ma = pack_ma if self.main_connected else 0
        for index, cell in enumerate(self.cells, 1):
            if self.balance_connected and index not in self.missing_taps and balance_mask & (1 << (index - 1)):
                # Simultaneously solve V = OCV + I_cell * R_cell and I_cell = I_main - V / R_shunt.
                resistance = cell.resistance_mohm / 1000
                yield (main_ma * BALANCE_RESISTANCE_OHMS - cell.open_circuit_mv) / (BALANCE_RESISTANCE_OHMS + resistance)
            else:
                yield main_ma

    def integrate(self, pack_ma, balance_mask, seconds):
        for cell, current in zip(self.cells, self.cell_currents(pack_ma, balance_mask)):
            cell.integrate(current, seconds)

    def voltages_mv(self, pack_ma, balance_mask):
        cell_mv = [cell.voltage_mv(current)
                   for cell, current in zip(self.cells, self.cell_currents(pack_ma, balance_mask))]
        pack_mv = sum(cell_mv) + pack_ma * self.lead_resistance_mohm / 1000 if self.main_connected else None
        taps = tuple(max(0, round(value)) if self.balance_connected and index not in self.missing_taps else 0
                     for index, value in enumerate(cell_mv[:MAX_TAPS], 1))
        return pack_mv, taps + (0,) * (MAX_TAPS - len(taps))
