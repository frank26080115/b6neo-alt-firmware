"""Flash a raw B6neo application through the stock System Upgrade HID protocol.

The command framing and acknowledgments come from Charger Master E's
UPDate_Send_USB_CMD, RecDataParser, and Get_Machine_ID.
"""

import argparse
from collections.abc import Callable
from datetime import datetime
from pathlib import Path
import struct
import sys
import time


APPLICATION_START = 0x0800C000
APPLICATION_END = 0x0807E800
SRAM_START = 0x20000000
# The factory v1.55 image uses a higher initial stack than the v2.17 updater image.
MAX_SUPPORTED_STACK_TOP = 0x2000FA98
VECTOR_COUNT = 76

USB_VENDOR_ID = 0x0000
USB_PRODUCT_ID = 0x0001
B6NEO_MODEL = b"100198"

HID_INPUT_BYTES = 64
BLOCK_BYTES = 1024
DATA_BYTES = 31
REPORTS_PER_BLOCK = (BLOCK_BYTES + DATA_BYTES - 1) // DATA_BYTES

CMD_BEGIN = 0x01
CMD_BLOCK = 0x02
CMD_DATA = 0x03
CMD_VERIFY = 0x04
CMD_REBOOT = 0x05
CMD_EXTENDED = 0x0F
CMD_IDENTITY = 0x57


class FlashError(Exception):
    """The image or bootloader exchange failed a compatibility check."""


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("image", type=Path, help="raw application binary linked at 0x0800C000")
    parser.add_argument("--check", action="store_true", help="validate the image without accessing USB")
    args = parser.parse_args()

    try:
        image = load_image(args.image)
        checksum = sum(image)
        end = APPLICATION_START + len(image)
        modified = datetime.fromtimestamp(args.image.stat().st_mtime).astimezone()
        print(
            f"{args.image}  |  {len(image):,} bytes  |  "
            f"0x{APPLICATION_START:08X} through 0x{end - 1:08X}  |  sum 0x{checksum:08X}"
            f"  |  last modified {modified.isoformat(sep=' ', timespec='seconds')}",
            flush=True,
        )
        if args.check:
            return 0

        device = open_upgrade_device()
        try:
            confirm_model(device)
            print("B6neo identified. Sending application...", flush=True)
            upload_image(device, image, checksum)
        finally:
            device.close()
        print("Bootloader checksum accepted. Reboot requested.")
        return 0
    except (FlashError, OSError) as error:
        print(f"Flash failed: {error}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("\nFlash interrupted.", file=sys.stderr)
        return 130


def load_image(path: Path) -> bytes:
    max_size = APPLICATION_END - APPLICATION_START
    with path.open("rb") as source:
        image = source.read(max_size + 1)
    if len(image) > max_size:
        raise FlashError(f"Image exceeds the {max_size:,}-byte application window.")

    vectors = struct.Struct(f"<{VECTOR_COUNT}I")
    if len(image) < vectors.size + 2:
        raise FlashError("Image is too short to contain the B6neo application vectors and code.")

    stack_top, reset, *handlers = vectors.unpack_from(image)
    if not (SRAM_START < stack_top <= MAX_SUPPORTED_STACK_TOP and stack_top % 8 == 0):
        raise FlashError(f"Invalid initial stack pointer 0x{stack_top:08X}.")
    if not reset:
        raise FlashError("Image has no reset handler.")

    code_start = APPLICATION_START + vectors.size
    code_end = APPLICATION_START + len(image)
    for index, vector in enumerate((reset, *handlers), start=1):
        if vector and ((vector & 1) == 0 or not code_start <= (vector & ~1) <= code_end - 2):
            raise FlashError(f"Vector {index} points outside the Thumb code in this application (0x{vector:08X}).")
    return image


def open_upgrade_device():
    try:
        import hid
    except ImportError as error:
        raise FlashError("Install the HID dependency with 'python -m pip install hidapi'.") from error
    if not hasattr(hid, "device"):
        raise FlashError("The 'hid' module must be provided by the 'hidapi' Python package.")

    # HIDAPI treats VID zero as a wildcard, so filter the enumeration explicitly.
    paths = {
        entry["path"]
        for entry in hid.enumerate(USB_VENDOR_ID, USB_PRODUCT_ID)
        if entry["vendor_id"] == USB_VENDOR_ID and entry["product_id"] == USB_PRODUCT_ID
    }
    if not paths:
        raise FlashError("No upgrade HID device at 0000:0001. Connect the B6neo in System Upgrade mode.")
    if len(paths) != 1:
        raise FlashError("Multiple upgrade HID interfaces at 0000:0001. Leave only the target connected.")
    device = hid.device()
    device.open_path(paths.pop())
    return device


def confirm_model(device) -> None:
    send_report(device, CMD_EXTENDED, bytes((3, CMD_IDENTITY, 1, CMD_IDENTITY + 1)))
    identity = wait_for_reply(
        device,
        "product identification",
        lambda reply: reply[1] == CMD_EXTENDED and reply[3] == CMD_IDENTITY,
        timeout=3,
    )
    model = identity[6:12]
    if model != B6NEO_MODEL:
        raise FlashError(f"Expected B6neo product code {B6NEO_MODEL!r}, received {model!r}.")


def upload_image(device, image: bytes, checksum: int) -> None:
    metadata = struct.pack(">II", len(image), checksum)
    send_report(device, CMD_BEGIN, metadata)
    reply = wait_for_reply(device, "image header", lambda reply: reply[1] == CMD_BEGIN)
    # Charger Master E checks bytes 0–8, excluding the low checksum byte at index 9.
    if reply[2:9] != metadata[:7]:
        raise FlashError("Bootloader did not echo the expected image length and checksum prefix.")

    last_percent = -1
    for offset in range(0, len(image), BLOCK_BYTES):
        block = image[offset:offset + BLOCK_BYTES]
        header = struct.pack(">IH", offset, len(block))
        stage = f"block at application offset 0x{offset:05X}"
        send_report(device, CMD_BLOCK, header)
        reply = wait_for_reply(
            device,
            stage,
            lambda reply: reply[1] == CMD_BLOCK and reply[2:6] == header[:4],
        )
        if reply[8] != 1:
            raise FlashError(f"Bootloader rejected the {stage} (status 0x{reply[8]:02X}).")

        # The stock updater sends 34 data reports even for the last short block.
        for start in range(0, REPORTS_PER_BLOCK * DATA_BYTES, DATA_BYTES):
            send_report(device, CMD_DATA, block[start:start + DATA_BYTES])

        sent = offset + len(block)
        percent = sent * 100 // len(image)
        if percent != last_percent and sys.stdout.isatty():
            print(f"\rSent {sent:,}/{len(image):,} bytes ({percent}%)", end="", flush=True)
            last_percent = percent
    if last_percent >= 0:
        print()

    print("Waiting for the bootloader checksum result...", flush=True)
    send_report(device, CMD_VERIFY)
    reply = wait_for_reply(device, "final checksum result", lambda reply: reply[1] == CMD_VERIFY and reply[3] == 0)
    if reply[2] != 1:
        raise FlashError(f"Bootloader checksum verification failed (status 0x{reply[2]:02X}).")
    send_report(device, CMD_REBOOT)


def send_report(device, command: int, payload: bytes = b"") -> None:
    # The leading zero is HIDAPI's report-ID byte for unnumbered reports.
    # Windows HIDAPI pads to the device's actual output report length.
    size = 2 + DATA_BYTES if sys.platform == "win32" else 1 + HID_INPUT_BYTES
    report = (bytes((0, command)) + payload).ljust(size, b"\0")
    if device.write(report) < len(report):
        raise FlashError(f"HID write failed for command 0x{command:02X}.")


def wait_for_reply(device, stage: str, matches: Callable[[bytes], bool], timeout: int = 30) -> bytes:
    deadline = time.monotonic() + timeout
    while (remaining_ms := int((deadline - time.monotonic()) * 1000)) > 0:
        payload = device.read(HID_INPUT_BYTES, remaining_ms)
        if not payload:
            break
        if len(payload) != HID_INPUT_BYTES:
            raise FlashError(f"Received a short HID report while waiting for {stage}.")
        # Charger Master E's indexes include the unnumbered report ID, which HIDAPI removes on input.
        reply = b"\0" + bytes(payload)
        if matches(reply):
            return reply
    raise FlashError(f"Timed out waiting for {stage}. Check that the charger is in System Upgrade mode.")


if __name__ == "__main__":
    sys.exit(main())
