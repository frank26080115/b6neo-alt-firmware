"""USB transport and record parsing for the simulated charger tests."""

from pathlib import Path
import re
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from usb_logger import USB_ENUMERATION_TIMEOUT_S, USB_ID

TRACE = re.compile(r"#,(\d+),SIM_TRACE,(\d+),(\d+)")
UI_STATE = re.compile(r"(\d+);([^;]+);([^;]+)")
FAULT_COLUMNS = (
    "code input_mv output_mv measured_ma target_ma output_mode task_phase balance_mask "
    "ccr1 ccr2 arr flags ccer adc1_input_x16 adc1_output_x16 adc1_current_x16 "
    "adc1_thermistor_x16 adc2_raw cell1_mv cell2_mv cell3_mv cell4_mv cell5_mv cell6_mv"
).split()


class ProtocolError(Exception):
    """The USB session could not provide the required evidence."""


class ReceiveTimeout(ProtocolError):
    """An expected USB record did not arrive before its deadline."""


class Bridge:
    def __init__(self, console, transcript):
        self.console = console
        self.transcript = transcript
        self.pending = b""
        self.lines = []
        self.header = []
        self.hardware = {}

    def send(self, command):
        start = len(self.lines)
        self.transcript.write(f"> {command}\n")
        data = (command + "\r").encode("ascii")
        if self.console.write(data) != len(data):
            raise ProtocolError(f"Short USB write sending {command!r}")
        return start

    def receive(self):
        self.pending += self.console.read(self.console.in_waiting or 1)
        *lines, self.pending = self.pending.split(b"\n")
        for raw in lines:
            line = raw.decode("ascii", errors="replace").strip().lstrip("> ").strip()
            if not line:
                continue
            self.transcript.write(f"< {line}\n")
            fields = line.split(",")
            if fields[:2] == ["log_type", "millis"]:
                self.header = fields
            elif fields[0] == "H" and len(fields) == len(self.header):
                self.hardware[len(self.lines)] = dict(zip(self.header, fields))
            self.lines.append(line)
        if len(self.pending) > 16384:
            raise ProtocolError("USB console sent an unterminated line")

    def wait(self, match, *, since, timeout=3, description):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            while since < len(self.lines):
                index = since
                line = self.lines[index]
                since += 1
                if line.startswith("ERR:"):
                    raise ProtocolError(line)
                if line.startswith("Unknown command:"):
                    raise ProtocolError(line)
                if ",FAULT_DROPPED," in line:
                    raise ProtocolError("Firmware dropped fault/trace records")
                evidence = match(index, line)
                if evidence is not None:
                    return evidence
            self.receive()
        raise ReceiveTimeout(f"Timed out waiting for {description}")

    def command(self, command, *, expected="OK"):
        self.wait(
            lambda _, line: line if line.startswith(expected) else None,
            since=self.send(command), description=f"{command!r} acknowledgement",
        )

    def identity(self):
        since = self.send("version")
        self.wait(lambda _, line: line if line.startswith("Product identity : 313030313938") else None,
                  since=since, timeout=5, description="B6neo model identity")
        return self.wait(lambda _, line: line.split(":", 1)[1].strip() if line.startswith("Chip unique ID") else None,
                         since=since, description="chip UID")

    def wait_hardware(self, since, predicate, description, timeout=3):
        return self.wait_hardware_indexed(since, predicate, description, timeout)[1]

    def wait_hardware_indexed(self, since, predicate, description, timeout=3):
        def match(index, _):
            row = self.hardware.get(index)
            return (index, row) if row is not None and predicate(row) else None
        return self.wait(match, since=since, timeout=timeout, description=description)

    def see(self):
        record = self.wait(lambda _, line: UI_STATE.fullmatch(line), since=self.send("see"),
                           description="screen selection")
        return int(record[1]), record[2], record[3]

    def wait_trace(self, since, event, value=None, timeout=3):
        def match(index, line):
            parsed = TRACE.fullmatch(line)
            if parsed:
                tick, actual, data = map(int, parsed.groups())
                if actual == event and (value is None or data == value):
                    return index, tick, data
            return None
        return self.wait(match, since=since, timeout=timeout, description=f"trace event {event} value {value}")

    @staticmethod
    def fault_record(index, line):
        fields = line.split(",")
        if fields[:1] != ["#"] or fields[2:3] != ["FAULT"]:
            return None
        if len(fields) != len(FAULT_COLUMNS) + 3:
            raise ProtocolError(f"Unrecognized fault snapshot: {line}")
        return index, int(fields[1]), dict(zip(FAULT_COLUMNS, map(int, fields[3:])))

    def wait_fault(self, since, timeout=3):
        return self.wait(self.fault_record, since=since, timeout=timeout, description="fault snapshot")

    def reboot(self, ports):
        self.send("reboot")
        self.wait_disconnect(ports)

    def wait_disconnect(self, ports):
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            try:
                self.receive()
            except OSError:
                return
            if all(p.device != self.console.port for p in ports()):
                return
        raise ProtocolError("USB did not disconnect after reboot")


def open_bridge(serial, port, transcript):
    return Bridge(serial.Serial(port, baudrate=115200, timeout=0.05, write_timeout=1), transcript)


def reconnect(serial, ports, old_port, uid, transcript):
    deadline = time.monotonic() + USB_ENUMERATION_TIMEOUT_S
    last_error = None
    while time.monotonic() < deadline:
        candidates = [p.device for p in ports() if (p.vid, p.pid) == USB_ID]
        for device in sorted(candidates, key=lambda candidate: candidate != old_port):
            try:
                bridge = open_bridge(serial, device, transcript)
            except OSError as error:
                last_error = error
                continue
            matched = False
            try:
                matched = bridge.identity() == uid
                if matched:
                    return bridge
            except (OSError, ReceiveTimeout) as error:
                last_error = error
            finally:
                if not matched:
                    bridge.console.close()
        time.sleep(0.25)
    detail = f": {last_error}" if last_error is not None else ""
    raise ProtocolError(f"B6neo {uid} did not reconnect after reboot{detail}")
