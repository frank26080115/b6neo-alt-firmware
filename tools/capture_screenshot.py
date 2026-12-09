"""Capture a B6neo debug_draw frame from USB CDC and save a PNG."""

import argparse
from pathlib import Path
import re
import time

from PIL import Image
import serial


RECTANGLE = re.compile(
    rb"lcd_write_rect_pixels\((\d+),(\d+),(\d+),(\d+),0x[\da-fA-F]+\)"
    rb" count=(\d+) depth=(8|16)\s*\[([^\]]*)\]"
)
WIDTH, HEIGHT = 160, 128


def render_frame(capture):
    frame = Image.new("RGB", (WIDTH, HEIGHT))
    coverage = Image.new("1", frame.size)
    for rectangle in RECTANGLE.finditer(capture):
        x0, y0, x1, y1, count, depth = map(int, rectangle.groups()[:6])
        width, height = x1 - x0 + 1, y1 - y0 + 1
        values = [int(token, 16) for token in re.findall(rb"0x[\da-fA-F]+", rectangle[7])]
        if not (0 <= x0 <= x1 < WIDTH and 0 <= y0 <= y1 < HEIGHT and len(values) == count == width * height):
            raise ValueError("Invalid LCD rectangle or pixel count")
        channels = ((11, 31), (5, 63), (0, 31)) if depth == 16 else ((5, 7), (2, 7), (0, 3))
        rgb = bytes(((value >> shift) & maximum) * 255 // maximum
                    for value in values for shift, maximum in channels)
        frame.paste(Image.frombytes("RGB", (width, height), rgb), (x0, y0))
        coverage.paste(1, (x0, y0, x1 + 1, y1 + 1))
    if not all(coverage.get_flattened_data() if hasattr(coverage, "get_flattened_data") else coverage.getdata()):
        raise ValueError("LCD dump did not cover the full frame")
    return frame


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="USB CDC port, for example COM12")
    parser.add_argument("output", type=Path, help="destination PNG")
    args = parser.parse_args()
    capture = bytearray()
    try:
        with serial.Serial(args.port, 115200, timeout=0.1) as console:
            console.write(b"debug_draw\r")
            deadline = time.monotonic() + 7
            while time.monotonic() < deadline:
                capture.extend(console.read(console.in_waiting or 1))
                if b"OK debug_draw complete" in capture:
                    render_frame(capture).save(args.output)
                    print(args.output)
                    return
                if b"ERR: debug_draw USB timeout" in capture:
                    break
        raise ValueError("Timed out waiting for debug_draw to complete")
    except (ValueError, OSError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
