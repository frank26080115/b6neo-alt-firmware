"""Verify that the tools tolerate late USB enumeration and COM renumbering."""

from io import StringIO
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from bridge import Bridge, reconnect
from usb_logger import USB_ID, open_serial_with_retry


class UsbEnumerationTests(unittest.TestCase):
    def setUp(self):
        self.now = 0
        self.device = SimpleNamespace(device="COM15", vid=USB_ID[0], pid=USB_ID[1])
        clock = patch.multiple("time", monotonic=lambda: self.now, sleep=self.advance)
        clock.start()
        self.addCleanup(clock.stop)

    def advance(self, seconds):
        self.now += seconds

    def delayed_ports(self):
        return [self.device] if self.now >= 8 else []

    def serial_open(self, port, **_options):
        if self.now < 8:
            raise OSError("USB device has not attached")
        return SimpleNamespace(port=port)

    def test_open_waits_past_the_old_five_second_limit(self):
        serial = SimpleNamespace(Serial=self.serial_open)
        for requested in (None, "15"):
            with self.subTest(port=requested):
                self.now = 0
                opened = open_serial_with_retry(serial, self.delayed_ports, requested, read_timeout=0.05)
                self.assertEqual(opened.port, "COM15")
                self.assertEqual(self.now, 8)

    def test_reconnect_can_find_the_same_device_after_a_long_boot(self):
        serial = SimpleNamespace(Serial=self.serial_open)
        with patch.object(Bridge, "identity", return_value="same-device"):
            bridge = reconnect(serial, lambda: [self.device] if self.now >= 17 else [],
                               "COM12", "same-device", StringIO())
        self.assertEqual(bridge.console.port, "COM15")
        self.assertEqual(self.now, 17)


if __name__ == "__main__":
    unittest.main()
