"""Report application flash and SRAM usage from a B6neo build."""

import re
import sys
from pathlib import Path


def fields(report: str, pattern: str) -> tuple[int, ...]:
    match = re.search(pattern, report, re.MULTILINE)
    if match is None:
        raise ValueError(f"Missing map entry matching {pattern}")
    return tuple(int(value, 16) for value in match.groups())


def main() -> None:
    toolchain, binary, map_file = sys.argv[1:]
    report = Path(map_file).read_text(encoding="utf-8", errors="replace")
    if toolchain == "gcc":
        flash_size, = fields(report, r"^FLASH\s+0x[\da-f]+\s+(0x[\da-f]+)")
        ram_base, ram_size = fields(report, r"^RAM\s+(0x[\da-f]+)\s+(0x[\da-f]+)")
        heap_start, = fields(report, r"^\s*(0x[\da-f]+)\s+__heap_start =")
        stack_base, = fields(report, r"^\s*(0x[\da-f]+)\s+__stack_limit =")
    else:
        flash_size, = fields(report, r"Load Region LR_APP \(.*?, Max: (0x[\da-f]+)")
        ram_base, static_size = fields(report, r"Execution Region RW_APP \(Base: (0x[\da-f]+), Size: (0x[\da-f]+)")
        stack_base, stack_size = fields(report, r"Execution Region APP_STACK \(Base: (0x[\da-f]+), Size: (0x[\da-f]+)")
        heap_start = (ram_base + static_size + 7) & ~7
        ram_size = stack_base + stack_size - ram_base

    flash_used = Path(binary).stat().st_size
    stack_size = ram_base + ram_size - stack_base
    static_size = heap_start - ram_base
    heap_size = stack_base - heap_start
    print(f"Flash: {flash_used:,} / {flash_size:,} B ({flash_size - flash_used:,} B free)")
    print(f"SRAM:  {static_size + stack_size:,} / {ram_size:,} B committed "
          f"({static_size:,} B static + {stack_size:,} B reserved stack, {heap_size:,} B heap headroom)")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        sys.exit(f"Memory report: {error}")
