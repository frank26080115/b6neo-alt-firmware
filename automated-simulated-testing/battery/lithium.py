"""Synthetic rested curves seeded by the firmware's lithium gauge curves."""

from .cell import CellProfile


PROFILES = {
    "lipo": CellProfile(((0, 3300), (0.10, 3660), (0.50, 3820), (0.85, 4030), (1, 4200)), 30),
    "li_ion": CellProfile(((0, 3000), (0.10, 3440), (0.50, 3700), (0.85, 3940), (1, 4100)), 50),
    "life": CellProfile(((0, 2800), (0.10, 3190), (0.50, 3300), (0.85, 3360), (1, 3600)), 35),
    "lihv": CellProfile(((0, 3400), (0.10, 3710), (0.50, 3870), (0.85, 4120), (1, 4350)), 30),
}
