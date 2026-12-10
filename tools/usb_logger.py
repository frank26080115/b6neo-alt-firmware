"""Record B6neo USB telemetry to a CSV file until Ctrl+C."""

import argparse
from datetime import datetime
from pathlib import Path
import sys
import time


USB_ID = (0x1209, 0x0001)
START_COMMANDS = {"L": b"log_start\r", "H": b"hwlog_start\r"}
HEADER_TIMEOUT_S = 5


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-p", "--port", help="COM port or number, e.g. COM12 or 12 (auto-detected by default)")
    parser.add_argument("-o", "--output", type=Path, help="new CSV file (default is timestamped in the current directory)")
    parser.add_argument("-m", "--mode", type=str.upper, choices=START_COMMANDS, default="H",
                        help="L for status or H for hardware (default)")
    args = parser.parse_args()

    try:
        import serial
        from serial.tools import list_ports
    except ImportError:
        print("Install pyserial with: python -m pip install pyserial", file=sys.stderr)
        return 1

    try:
        port = args.port or detect_port(list_ports.comports())
        if port.isdecimal():
            port = f"COM{int(port)}"
        output = args.output or Path(f"{datetime.now():%Y-%m-%d_%H-%M-%S-%f}.csv")
        with serial.Serial(port, baudrate=115200, timeout=0.2, write_timeout=1) as console:
            with output.open("x", encoding="utf-8", newline="\n", buffering=1) as csv_file:
                print(f"Logging {args.mode} from {port} to {output}. Press Ctrl+C to stop.", file=sys.stderr)
                try:
                    console.reset_input_buffer()
                    console.write(START_COMMANDS[args.mode])
                    record_log(console, csv_file, args.mode)
                finally:
                    stop_log(console)
    except KeyboardInterrupt:
        return 0
    except (OSError, ValueError) as error:
        print(f"USB logger: {error}", file=sys.stderr)
        return 1
    return 0


def detect_port(ports):
    matches = [port.device for port in ports if (port.vid, port.pid) == USB_ID]
    if len(matches) == 1:
        return matches[0]
    if not matches:
        raise ValueError("No B6neo USB CDC port found. Specify --port if you know its COM number.")
    raise ValueError(f"Multiple matching ports ({', '.join(matches)}). Choose one with --port.")


def record_log(console, csv_file, mode):
    pending = b""
    column_count = 0
    deadline = time.monotonic() + HEADER_TIMEOUT_S
    while True:
        pending += console.read(console.in_waiting or 1)
        *lines, pending = pending.split(b"\n")
        for raw_line in lines:
            line = raw_line.decode("ascii", errors="replace").strip()
            fields = line.split(",")
            if column_count == 0:
                hardware_header = "buck_ccr_arr" in fields and "boost_ccr_arr" in fields
                if fields[:2] != ["log_type", "millis"] or hardware_header != (mode == "H"):
                    continue
                column_count = len(fields)
            elif len(fields) != column_count or fields[0] != mode or not fields[1].isdecimal():
                continue
            csv_file.write(line + "\n")
            print(line, flush=True)
        if column_count == 0 and time.monotonic() >= deadline:
            raise ValueError(f"Timed out waiting for the {mode} log header.")


def stop_log(console):
    try:
        console.write(b"log_stop\r")
        # Give CDC time to deliver the command before closing the port.
        console.read(4096)
    except (OSError, KeyboardInterrupt) as error:
        print(f"Could not complete log_stop: {error}", file=sys.stderr)


if __name__ == "__main__":
    sys.exit(main())
