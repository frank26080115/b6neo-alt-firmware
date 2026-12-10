"""Synthetic rested nickel curves for the rising portion of a charge."""

from .cell import CellProfile


PROFILES = {
    "nimh": CellProfile(((0, 1000), (0.10, 1160), (0.50, 1260), (0.85, 1350), (1, 1420)), 55),
    "nicd": CellProfile(((0, 1000), (0.10, 1130), (0.50, 1230), (0.85, 1310), (1, 1390)), 40),
}
