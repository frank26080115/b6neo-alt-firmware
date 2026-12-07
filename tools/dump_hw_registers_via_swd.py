"""Capture a B6neo register snapshot over a Black Magic Probe's GDB port."""

import argparse
from datetime import datetime
from pathlib import Path
import re
import sys
import time


ROOT = Path(__file__).resolve().parents[1]
FACTORY_APP = ROOT / "reverse-engineering" / "b6neo-factory-v1.55-app.bin"
APP_BASE = 0x0800C000


class CaptureError(Exception):
    """The probe or target could not complete the capture."""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument(
        "--idle", action="store_true",
        help="confirm charging, discharge, and DC output are stopped before the CPU is halted",
    )
    mode.add_argument(
        "--live", action="store_true",
        help="capture while the charger is operating, briefly pausing the control loop",
    )
    parser.add_argument("--port", help="probe GDB port, such as COM11 (auto-detected by default)")
    parser.add_argument("-o", "--output", type=Path, help="output file (default is timestamped under reverse-engineering)")
    args = parser.parse_args()
    try:
        import serial
        from serial.tools import list_ports
    except ImportError:
        print("Install pyserial with: python -m pip install pyserial", file=sys.stderr)
        return 1

    now = datetime.now().astimezone()
    capture_mode = "live" if args.live else "idle"
    output = args.output or ROOT / "reverse-engineering" / f"b6neo-{capture_mode}-registers-{now:%Y%m%d-%H%M%S-%f}.txt"
    lines = [
        f"B6neo {capture_mode} register snapshot, {now.isoformat(timespec='seconds')}",
        "Black Magic Probe GDB over SWD. Register reads taken with the CPU halted.",
        "GPIO BSRR/BRR and timer EGR are write-only. Timer DMAR and ADC data registers were omitted.",
        "Zeros from clock-gated or unimplemented peripherals may not reflect their configuration.",
    ]
    try:
        if output.exists():
            raise CaptureError(f"Output already exists: {output}")
        port = args.port or find_probe(list_ports.comports())
        with serial.Serial(port, 115200, timeout=0.25, write_timeout=1) as connection:
            connection.reset_input_buffer()
            count, errors = capture(connection, port, lines)
        save(output, lines)
        print(f"Saved {count} registers to {output}. Debugger detached.")
        if errors:
            print(f"{errors} reads failed. See the dump for details.", file=sys.stderr)
            return 1
        return 0
    except (CaptureError, OSError, KeyboardInterrupt) as error:
        reason = str(error) or "interrupted"
        print(f"Capture stopped: {reason}", file=sys.stderr)
        if any(line == "[SCB]" for line in lines):
            try:
                lines.append(f"\nCapture stopped: {reason}")
                save(output, lines)
                print(f"Partial dump saved to {output}.", file=sys.stderr)
            except OSError as save_error:
                print(f"Could not save partial dump: {save_error}", file=sys.stderr)
        return 130 if isinstance(error, KeyboardInterrupt) else 1


def capture(connection, port, lines):
    scan_output = []
    status = request(connection, "qRcmd," + b"swd_scan".hex(), scan_output)
    lines.extend((f"Probe port: {port}", *scan_output))
    targets = [
        (number, marker, driver)
        for line in scan_output
        for number, marker, driver in re.findall(r"^\s*(\d+)\s+(\*?)\s*(.+)$", line, re.MULTILINE)
    ]
    if status != "OK" or len(targets) != 1 or not targets[0][2].startswith("STM32F1"):
        details = "\n".join(scan_output) or status
        raise CaptureError(f"Expected one STM32F1 target on {port}. Probe reported:\n{details}")
    number, attached, _ = targets[0]
    if attached:
        raise CaptureError("A debugger already owns the target")

    count = errors = 0
    started = time.monotonic()
    try:
        status = request(connection, f"vAttach;{int(number):x}")
        if not status.startswith(("T", "S")):
            raise CaptureError(f"Attach failed: {status!r}")
        for group, base, registers in register_groups():
            lines.extend(("", f"[{group}]"))
            for name, offset in sorted(registers.items(), key=lambda register: register[1]):
                address = base + offset
                data = read_memory(connection, address, 4)
                if data is None:
                    errors += 1
                    value = "read error"
                else:
                    count += 1
                    value = f"{int.from_bytes(data, 'little'):08X}"
                lines.append(f"{address:08X}  {name:<10}  {value}")

        vector = read_memory(connection, APP_BASE, 64)
        if vector is None:
            lines.append(f"\nApplication vector prefix 0x{APP_BASE:08X}: read error")
            errors += 1
        else:
            lines.append(f"\nApplication vector prefix 0x{APP_BASE:08X}: {vector.hex(' ')}")
    finally:
        # Even if the attach reply was lost, the probe may have halted the CPU.
        try:
            status = request(connection, "D")
            if status != "OK":
                raise CaptureError(f"Detach returned {status!r}")
        except (CaptureError, OSError) as error:
            raise CaptureError(f"Could not confirm the target resumed: {error}") from error
        finally:
            lines.append(f"Capture duration through detach: {time.monotonic() - started:.2f} s")

    lines.append("Debugger detach: OK")
    if vector is not None and FACTORY_APP.is_file():
        with FACTORY_APP.open("rb") as factory:
            lines.append(f"Factory v1.55 vector prefix match: {vector == factory.read(len(vector))}")
    return count, errors


def register_groups():
    gpio = {"CRL": 0, "CRH": 4, "IDR": 8, "ODR": 12, "LCKR": 24}
    timer = {
        "CR1": 0, "CR2": 4, "SMCR": 8, "DIER": 12, "SR": 16,
        "CCMR1": 24, "CCMR2": 28, "CCER": 32, "CNT": 36, "PSC": 40,
        "ARR": 44, "CCR1": 52, "CCR2": 56, "CCR3": 60, "CCR4": 64, "DCR": 72,
    }
    advanced_timer = timer | {"RCR": 48, "BDTR": 68}
    basic_timer = {name: timer[name] for name in ("CR1", "CR2", "DIER", "SR", "CNT", "PSC", "ARR")}
    adc = consecutive("SR CR1 CR2 SMPR1 SMPR2 JOFR1 JOFR2 JOFR3 JOFR4 HTR LTR SQR1 SQR2 SQR3 JSQR")

    yield "SCB", 0xE000ED00, {"CPUID": 0, "VTOR": 8}
    yield "DBGMCU", 0xE0042000, consecutive("IDCODE CR")
    yield "RCC", 0x40021000, consecutive("CR CFGR CIR APB2RSTR APB1RSTR AHBENR APB2ENR APB1ENR BDCR CSR")
    yield "AFIO", 0x40010000, consecutive("EVCR MAPR EXTICR1 EXTICR2 EXTICR3 EXTICR4") | {"MAPR2": 28}
    for index, port in enumerate("ABCDEFG"):
        yield f"GPIO{port}", 0x40010800 + index * 0x400, gpio
    yield "TIM1", 0x40012C00, advanced_timer
    for number in range(2, 8):
        yield f"TIM{number}", 0x40000000 + (number - 2) * 0x400, timer if number < 6 else basic_timer
    yield "TIM8", 0x40013400, advanced_timer
    for number, address in enumerate((0x40012400, 0x40012800, 0x40013C00), start=1):
        yield f"ADC{number}", address, adc
    for number, base, channels in ((1, 0x40020000, 7), (2, 0x40020400, 5)):
        yield f"DMA{number}", base, {"ISR": 0}
        for channel in range(1, channels + 1):
            yield f"DMA{number}_CH{channel}", base + 8 + 20 * (channel - 1), consecutive("CCR CNDTR CPAR CMAR")


def request(connection, command, console=None):
    payload = command.encode("ascii")
    packet = b"$" + payload + b"#" + checksum(payload)
    connection.write(packet)
    deadline = time.monotonic() + 3
    while time.monotonic() < deadline:
        marker = connection.read(1)
        if marker == b"-":
            connection.write(packet)
        if marker != b"$":
            continue
        framed = connection.read_until(b"#")
        received = connection.read(2)
        if not framed.endswith(b"#") or received.lower() != checksum(framed[:-1]):
            connection.write(b"-")
            continue
        connection.write(b"+")
        reply = framed[:-1].decode("ascii")
        if reply.startswith("O") and reply != "OK":
            if console is not None:
                console.append(bytes.fromhex(reply[1:]).decode(errors="replace").strip())
        else:
            return reply
    raise CaptureError(f"Timed out waiting for the probe during {command}")


def read_memory(connection, address, length):
    reply = request(connection, f"m{address:x},{length:x}")
    if len(reply) != length * 2:
        return None
    try:
        return bytes.fromhex(reply)
    except ValueError:
        return None


def find_probe(ports):
    probes = [port for port in ports if (port.vid, port.pid) == (0x1D50, 0x6018)]
    gdb_ports = [
        port.device for port in probes
        if "gdb" in f"{port.description} {port.interface}".lower()
        or (port.location or "").endswith(":x.0")
    ]
    if not gdb_ports:
        # Windows can report the GDB port without a USB location and label both ports USB Serial Device.
        gdb_ports = [port.device for port in probes if not port.location]
    if len(gdb_ports) != 1:
        devices = ", ".join(port.device for port in probes) or "none"
        raise CaptureError(f"Could not select a single Black Magic GDB port ({devices}). Use --port.")
    return gdb_ports[0]


def checksum(payload):
    return f"{sum(payload) & 0xFF:02x}".encode("ascii")


def consecutive(names):
    return {name: index * 4 for index, name in enumerate(names.split())}


def save(output, lines):
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("x", encoding="utf-8") as file:
        file.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    sys.exit(main())
