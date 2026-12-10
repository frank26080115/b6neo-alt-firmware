"""Offline checks for the model and the normal-charge fixture catalogue."""

from collections import Counter
from io import StringIO
import unittest

from battery.battery_factory import PROFILES, make_battery
from bridge import Bridge
from charge_case import AdcFrame, AdcScale, CaseFailure
from fault_case import make_step_frame, verify_shutdown
from power_supply import PowerSupply
from run_tests import CASES_DIR, load_cases
from simulation import Actuators, Simulation


class BatteryTests(unittest.TestCase):
    def test_charge_cases_cover_all_chemistries_with_small_packs(self):
        counts = Counter()
        for case in load_cases(CASES_DIR).values():
            if case["kind"] != "normal_charge":
                continue
            fixture = case["pack"]
            counts[fixture["chemistry"]] += 1
            with self.subTest(case=case["id"]):
                battery = make_battery(fixture)
                self.assertEqual(len(battery.cells), fixture["series_cells"])
                self.assertLessEqual(fixture["capacity_mah"], 1500)
                self.assertGreater(battery.open_circuit_mv, 0)
        self.assertEqual(counts, {chemistry: 2 for chemistry in PROFILES})

    def test_completion_and_endpoint_collapse_cases(self):
        cases = load_cases(CASES_DIR)
        self.assertEqual({case["pack"]["chemistry"] for case in cases.values() if case["kind"] == "charge_completion"},
                         set(PROFILES))
        for cell in (1, 6):
            start = cases[f"startup_6s_cell_{cell}_collapse"]
            running = cases[f"fault_6s_cell_{cell}_collapse"]
            self.assertEqual(start["shorted_cell"], cell)
            self.assertEqual(running["steps"][0]["set"]["cell_mv"], {str(cell): 50})

    def test_bleed_lowers_only_its_cell_charge_and_voltage(self):
        battery = make_battery(dict(chemistry="lipo", series_cells=3, capacity_mah=450, initial_soc=0.5))
        _, taps = battery.voltages_mv(0, 0b010)
        self.assertLess(taps[1], taps[0])
        self.assertEqual(taps[0], taps[2])
        self.assertEqual(taps[3:], (0, 0, 0))
        battery.integrate(300, 0b010, 30)
        self.assertLess(battery.cells[1].charge_mah, 225)
        self.assertEqual(battery.cells[0].charge_mah, 227.5)
        self.assertEqual(battery.cells[2].charge_mah, 227.5)

    def test_converter_current_and_millis_wrap(self):
        fixture = dict(chemistry="lipo", series_cells=3, capacity_mah=450, initial_soc=0.6)
        model = Simulation(make_battery(fixture))
        first = model.advance(Actuators(0xFFFFFFE0, True, 1, 1, 1409, 920, 1439, 0))
        self.assertGreater(first.current_ma, 0)
        second = model.advance(Actuators(18, True, 1, 1, 1409, 840, 1439, 0))
        self.assertLess(second.current_ma, first.current_ma)
        self.assertAlmostEqual(model.battery.cells[0].charge_mah,
                               270 + first.current_ma * 0.05 / 3600,
                               places=4)
        ir = model.advance(Actuators(68, True, 1, 5, 318, 0, 7199, 0))
        self.assertLess(ir.current_ma, 0)
        stopped = model.advance(Actuators(118, False, 0, 0, 0, 0, 1439, 0))
        self.assertEqual(stopped.current_ma, 0)
        self.assertGreater(stopped.output_mv, 0)
        with self.assertRaisesRegex(ValueError, "interval"):
            model.advance(Actuators(1000, False, 0, 0, 0, 0, 1439, 0))

    def test_fixture_seed_and_missing_tap(self):
        fixture = dict(chemistry="life", series_cells=2, capacity_mah=400, initial_soc=0.5,
                       seed=2, soc_variation=0.01, cell_overrides={"1": {"resistance_mohm": 80}})
        first = make_battery(fixture)
        self.assertEqual(first.cells, make_battery(fixture).cells)
        self.assertEqual(first.cells[0].resistance_mohm, 80)
        first.missing_taps.add(1)
        first.main_connected = False
        pack, taps = first.voltages_mv(0, 0)
        self.assertIsNone(pack)
        self.assertEqual(taps[0], 0)
        self.assertGreater(taps[1], 0)

    def test_boost_current_responds_to_ccr1(self):
        fixture = dict(chemistry="lipo", series_cells=4, capacity_mah=650, initial_soc=0.6)
        battery = make_battery(fixture)
        model = Simulation(battery, PowerSupply(open_circuit_mv=12000, pd="none"))
        low = model.advance(Actuators(0, True, 1, 1, 1100, 1409, 1439, 0))
        high = model.advance(Actuators(50, True, 1, 1, 1040, 1409, 1439, 0))
        self.assertLess(low.current_ma, high.current_ma)
        self.assertGreater(high.output_mv, high.input_mv)

    def test_cell_short_changes_one_tap_and_the_pack_sense_voltage(self):
        scale = AdcScale((2,) * 6, 8, 10, 8, 2048)
        base = AdcFrame((1900,) * 6, 2500, 2280, 2100, 2280)
        short = make_step_frame(base, scale, {"cell_mv": {"3": 50}})
        self.assertEqual(short.cells, (1900, 1900, 25, 1900, 1900, 1900))
        self.assertEqual((short.output_count, short.adc2_count), (1905, 1905))
        unplugged = make_step_frame(base, scale, {"balance_connected": False})
        self.assertEqual(unplugged.cells, (0,) * 6)
        self.assertEqual(unplugged.output_count, base.output_count)
        self.assertEqual(make_step_frame(base, scale, {"adc2_mv": 29500}).output_count, base.output_count)
        self.assertEqual(make_step_frame(base, scale, {}), base)

    def test_shutdown_assertion_rejects_a_reenabled_output(self):
        bridge = Bridge(None, StringIO())
        row = dict(millis="110", task_active="0", output_mode="0", balance_pins="0", gpio_output="0",
                   buck_ccr_arr="0/1439", boost_ccr_arr="0/1439", input_fault="0", output_fault="18")
        bridge.lines = ["hardware", "#,120,SIM_TRACE,3,1"]
        bridge.hardware = {0: row}
        with self.assertRaisesRegex(CaseFailure, "re-enabled"):
            verify_shutdown(bridge, 0, 100, 1, 120, [18])

    def test_shutdown_requires_reset_latch_only_for_fatal_case(self):
        bridge = Bridge(None, StringIO())
        row = dict(task_active="0", output_mode="0", balance_pins="0", gpio_output="0",
                   buck_ccr_arr="0/1439", boost_ccr_arr="0/1439", input_fault="0", output_fault="35")
        bridge.lines = ["hardware", "#,120,SIM_TRACE,1,2", "hardware", "hardware"]
        bridge.hardware = {0: dict(row, millis="110"),
                           2: dict(row, millis="320", output_fault="0"),
                           3: dict(row, millis="520", output_fault="0")}
        self.assertEqual(verify_shutdown(bridge, 0, 100, 1, 120, [35])["first_idle_ms"], 110)
        with self.assertRaisesRegex(CaseFailure, "fault cleared"):
            verify_shutdown(bridge, 0, 100, 1, 120, [35], latched=True)


if __name__ == "__main__":
    unittest.main()
