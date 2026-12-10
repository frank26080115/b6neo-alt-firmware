"""Synthetic rested profile for a small sealed lead-acid cell."""

from .cell import CellProfile


PROFILES = {
    "lead_acid": CellProfile(((0, 1900), (0.10, 1960), (0.50, 2030), (0.85, 2100), (1, 2150)), 45),
}
