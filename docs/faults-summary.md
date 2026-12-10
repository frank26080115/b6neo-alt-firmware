# Charger fault summary

This covers faults defined in the alternative firmware for the original B6neo. Numbers are firmware fault IDs. Screen wording varies by language. User-side means the supply, pack, load, settings, or connections. Connection faults count as user-side even if a cracked solder joint could produce the same symptom. Either means the fault alone cannot distinguish a user-side cause from an internal charger problem.

A startup validation failure rejects the requested operation and can show a dialog. During operation, an active input or control fault inhibits the power stage. The shutdown path drives PB5 low, clears the main PWM compares, and turns off the balance outputs. The dashboard gives input faults priority and normally opens an overlay and sounds the buzzer when a fault becomes active. Sensor faults that require a reset have separate handling. [Fault IDs](../inc/charge_mgnt.h) · [Protection and shutdown](../src/charge_mgnt.c) · [Dashboard notification](../src/main.c)

**Shared handlers** [`stop_charger_output_and_clear_mode()`](../src/charge_mgnt.c#L1215), [`disable_pb5_and_clear_output_pwm()`](../src/middle/pwm.c#L66), [`show_main_screen_fault_overlay_if_pending()`](../src/main.c#L183), [`show_fatal_fault_dialog()`](../src/screens.c#L5192).

## DC input too low (1)

**Classification** User-side. Check the supply and input cable under load.

The supply has sagged enough to make the output unreliable. During an active task, ADC1 compares the input voltage with the baseline captured at startup and shuts down if the drop exceeds the allowed step. Smoke Stopper also checks the minimum input needed to operate. The fault uses the low-input message.

For example, with a 20.0 V session baseline, a reading below 16.0 V trips the active-task sag check. Smoke Stopper uses a separate 7.5 V minimum.

**Functions** [`process_adc1_scan_and_update_measurements()`](../src/charge_mgnt.c#L1569), [`smoke_stopper_input_fault()`](../src/charge_mgnt.c#L4087).

## DC input too high (2)

**Classification** User-side. Check the supply voltage and connections for spikes or intermittent contact.

The input exceeds the ADC protection limit, risking stress on the input and power-stage circuitry. Consecutive overvoltage scans trip the fast input check. It shuts off output and records the fault during an active operation. Smoke Stopper can also refuse to start on high input.

The ADC1 check treats a reading above 30 V or an increase greater than 4 V from the previous sample as out of range. Smoke Stopper uses a separate 28 V maximum.

**Functions** [`process_adc1_scan_and_update_measurements()`](../src/charge_mgnt.c#L1569), [`smoke_stopper_input_fault()`](../src/charge_mgnt.c#L4087).

## Connection break (3)

**Classification** User-side. Treat a missing or unstable main battery connection as a connection issue.

The main battery connection appears missing or unstable. The checks vary by task and include low pack voltage, a pack reading that disagrees with the cell sum, and voltage collapse under load. Firmware rejects startup or stops the task and reports a connection fault.

For a standalone resistance test, a pack below 3.5 V or a cell sum more than 1.0 V from the measured pack voltage when cells are detected fails validation.

**Functions** [`check_battery_task_faults()`](../src/charge_mgnt.c#L3151), [`validate_standalone_resistance_test()`](../src/charge_mgnt.c#L2437), [`process_adc1_scan_and_update_measurements()`](../src/charge_mgnt.c#L1569).

## Cell count error (4)

**Classification** User-side. Check the selected series count, pack wiring, and balance connection.

The detected series count, selected count, or pack voltage is inconsistent with the task’s expected pack configuration. Charging with the wrong count can apply an unsafe voltage target. The battery-task validator blocks startup or stops an active task when a count check fails.

For lithium packs, one example is a cell sum more than 1.5 V away from the main-lead voltage. With a detected balance count, this trips when the mismatch counter reaches 101. Each good check subtracts one from the counter.

When Start detects a lithium cell count different from the saved count, Charge Setting asks which count to use. No cancels Start and keeps the saved count. Yes runs startup validation with the detected count. If the taps change before the task can arm, startup reports Cell Count Error.

**Functions** [`check_battery_task_faults()`](../src/charge_mgnt.c#L3151).

## Battery type error (5)

**Classification** User-side. Check the pack chemistry, voltage, and selected task.

The measured pack voltage is incompatible with the selected chemistry or the supported operation. The checks use chemistry-specific voltage ranges and, where applicable, cell readings. The firmware rejects the task or stops it when the check fails. This is a plausibility check based on measurements.

For example, the standalone resistance test rejects a pack above 28 V as a battery type error if the earlier connection checks pass.

**Functions** [`check_battery_task_faults()`](../src/charge_mgnt.c#L3151), [`validate_standalone_resistance_test()`](../src/charge_mgnt.c#L2437).

## Capacity limit (6)

**Classification** User-side setting. The configured capacity limit ended the task.

The session reached its configured capacity limit. The firmware compares accumulated capacity with the saved limit when that setting is enabled. It ends output and reports the limit so the user can tell why the task stopped.

The factory default is an enabled 12,000 mAh limit. Either the accumulated charge or discharge capacity can reach it.

**Functions** [`check_session_capacity_and_time_limits()`](../src/charge_mgnt.c#L2900).

## Time limit (7)

**Classification** User-side setting. The configured timer ended the task.

The session reached its configured safety timer. The firmware checks elapsed task time against the enabled limit, then stops output and reports the timer fault.

The factory default is an enabled 240-minute timer (4 hours). If both the timer and capacity limit are reached on one check, the timer fault takes precedence.

**Functions** [`check_session_capacity_and_time_limits()`](../src/charge_mgnt.c#L2900).

## Internal overtemperature (8)

**Classification** Either. Blocked airflow or a hot environment are user-side conditions. A failed fan or abnormal internal heating can produce the same reading.

The charger board is too hot. Its thermistor reading must remain above 90 °C through the overtemperature debounce before this fault is set. Output then shuts down. The sensor measures the charger board rather than the battery pack.

The fault is set on the 41st consecutive check above 90 °C. A reading at or below 90 °C resets the counter.

**Functions** [`check_internal_overtemperature()`](../src/charge_mgnt.c#L4510).

## Output overload (10)

**Classification** Either. External voltage, load, or wiring can trip the guard. An internal sensing or power-stage fault can also trip it.

Several fast protection checks share this fault, including output overvoltage. The ADC2 guard uses 28.5 V normally and 34 V in active regulated DC Power. It trips on the twelfth consecutive reading above the limit or the first reading more than 1.5 V over it. The fast path clears output immediately and records the reading and limit if the diagnostic snapshot is free.

`service_charger_systick()` evaluates this guard every millisecond. A reading at or below the limit resets the count. For example, during regulated DC Power a 35.0 V reading must persist for 12 checks, while a reading above 35.5 V trips on the first check. These are absolute protection limits. The DC Power setpoint-relative protection below can trip at much lower voltages.

**Functions** [`service_charger_systick()`](../src/charge_mgnt.c#L530), [`process_adc1_scan_and_update_measurements()`](../src/charge_mgnt.c#L1569), [`calibrate_output_current_and_dispatch_feedback()`](../src/charge_mgnt.c#L1735).

## Reversed polarity (11)

**Classification** User-side. Check the polarity at the output leads.

The battery appears to be connected backward. Before starting, firmware compares the ADC polarity-sense channel with the output-sense channel while the measured output voltage is low. A qualifying mismatch blocks the operation and reports reversed polarity.

**Functions** [`check_reversed_output_polarity_before_start()`](../src/charge_mgnt.c#L3453).

## Already charged (12)

**Classification** User-side pack or task selection. The measured pack already satisfies the relevant charge threshold.

The pack is already at or above the relevant starting threshold for the selected task. The battery-task checks use the chemistry, target, and available pack or cell measurements to reject a redundant charge. The UI reports the pack as fully charged.

**Functions** [`check_battery_task_faults()`](../src/charge_mgnt.c#L3151).

## Outlet overload (15)

**Classification** Either. A load or battery setup can trip this fault, as can an internal power-stage or sensing problem.

The output exceeded a mode-specific limit during operation. Causes include sustained DC output overvoltage, reverse current, or excess current and power. Battery charging can also report this fault on sustained pack or cell overvoltage. Firmware stops output.

- **Regulated DC Power.** The same counter advances if the measured output exceeds the requested voltage by more than 1.0 V or reverse current exceeds 200 mA. It trips on the 251st consecutive qualifying check and resets when neither condition holds. At a 5.0 V setpoint, the voltage condition starts above 6.0 V.
- **Lithium charging.** `update_lithium_charge_current_request()` counts pack and cell overvoltage separately. Either counter trips on the 151st consecutive qualifying check. The pack limit is the configured series count multiplied by the per-cell target plus 0.50 V per cell. The cell check qualifies when the lowest cell is more than 0.07 V above target or the highest cell is more than 0.12 V above target. For 3S at 4.20 V per cell, those checks use 14.10 V pack, 4.27 V lowest cell, and 4.32 V highest cell. Each counter resets when its condition clears.
- **Lead-acid charging.** The pack limit is the configured series count multiplied by the per-cell target plus 0.30 V per cell. The 101st consecutive check above that limit trips. At six cells and 2.40 V per cell, the limit is 16.20 V.

**Functions** [`check_dc_power_output_protection()`](../src/charge_mgnt.c#L3596), [`update_lithium_charge_current_request()`](../src/charge_mgnt.c#L4637), [`step_lead_acid_charge_state_machine()`](../src/charge_mgnt.c#L5804).

## Balance connection error (16)

**Classification** User-side. Treat a balance plug or cell-tap connection fault as a connection issue.

The balance connection has changed or become inconsistent during a battery task. The firmware checks live balance detection and cell-count information against the connection at startup. This protects against continuing a task after losing reliable per-cell monitoring. It stops output and reports the balance connection error.

**Functions** [`check_balance_connection_during_task()`](../src/charge_mgnt.c#L1895).

## Cell voltage spread (18)

**Classification** User-side. The measurements indicate pack imbalance or an inconsistent balance connection.

The difference between the highest and lowest measured cells exceeds the allowable spread for the applicable task checks. A pack total can look acceptable even when one cell is out of range. The firmware rejects or stops the task and reports the spread fault.

For lithium packs with detected balance cells, the check counts a spread **greater than 600 mV**. For example, 4.10 V on the highest cell and 3.45 V on the lowest is a **650 mV spread**. Each out-of-range check adds one and each in-range check removes one. The fault is raised when the counter reaches **101** while the output mode is outside Discharge.

**Functions** [`check_battery_task_faults()`](../src/charge_mgnt.c#L3151).

## Balance lead connected in DC output mode (20)

**Classification** User-side. A balance lead is connected for a mode that expects no balance connection.

A balance lead is detected when starting a DC Power or Smoke Stopper output. The startup validator refuses to energize the output because those modes do not manage a battery through its balance taps. The startup dialog uses the shared message for fault 20.

**Functions** [`request_dc_power_start()`](../src/charge_mgnt.c#L3977), [`show_dc_power_fault_dialog()`](../src/ui_handle.c#L1725).

## Minimum input voltage (23)

**Classification** User-side. Check the measured supply voltage, wiring, and configured input cutoff.

Measured input is below the saved DC cutoff. The input service waits for startup sampling, gives USB-PD negotiation its attempt window, and debounces low readings before raising this warning. The message includes the configured cutoff. A valid PD report can clear the warning. The standalone resistance test can also report this when its input check fails. [Input policy](../src/usb_pd.c)

The default cutoff is **11.0 V**. After the startup and PD gates, the DC voltage check faults when its out-of-range counter exceeds 10.

**Functions** [`refresh_input_source_and_voltage_status()`](../src/usb_pd.c#L317), [`validate_standalone_resistance_test()`](../src/charge_mgnt.c#L2437), [`build_output_validation_fault_dialog()`](../src/screens.c#L1607).

## Maximum input voltage (24)

**Classification** User-side. The measured supply is above the DC input limit.

Measured DC input exceeds the 28 V maximum. This fault is used by the debounced input policy and by standalone resistance-test validation. The UI includes the limit in the warning. The faster ADC input-overvoltage check has a separate fault ID. [Input policy](../src/usb_pd.c)

**Functions** [`refresh_input_source_and_voltage_status()`](../src/usb_pd.c#L317), [`validate_standalone_resistance_test()`](../src/charge_mgnt.c#L2437), [`build_output_validation_fault_dialog()`](../src/screens.c#L1607).

## Input voltage drift (30)

**Classification** User-side. Check the supply and input connection for voltage drift under load.

Input voltage moved significantly from the saved session baseline. Every 20 active one-second passes, the firmware updates the baseline for drift within ±1 V. Drift beyond 1 V and up to 4 V in either direction trips this check and stops output. Larger changes are handled by other input checks where applicable.

**Functions** [`service_active_task_one_second_checks()`](../src/main.c#L237).

## ADC1 acquisition failure (31)

**Classification** Internal charger fault if acquisition is latched. The measurement path is unavailable. Incomplete startup acquisition can also reject a start temporarily.

The main scan cannot be trusted. Acquisition errors or 50 ms without a completed ADC1 scan latch the fault. ADC1 supplies pack, current, input, and cell readings, so the firmware stops output and inhibits further starts. A latched acquisition failure requires a power cycle. Startup validation can also report ADC acquisition when a fresh scan is unavailable. [ADC1 watchdog](../src/middle/adc.c)

**Functions** [`service_adc_scan_watchdog()`](../src/middle/adc.c#L205), [`adc_acquisition_fault_latched()`](../src/middle/adc.c#L218), [`service_charger_systick()`](../src/charge_mgnt.c#L530), [`try_start_battery_task()`](../src/charge_mgnt.c#L1457).

## No output power available (32)

**Classification** Either. The supply may no longer meet the task's power needs, or the charger may have lost controller communication or derated its output.

An active mode that depends on input power lost its usable budget. Causes include a supply outside the allowed voltage range, loss of a verified USB-PD source without a usable fallback, or thermal derating reducing the budget to zero. The firmware stops output. PD retries can restore the source classification, but do not restart the stopped task. USB diagnostics distinguish a lost controller report from a failed I²C read. [Power budget](../src/charge_mgnt.c)

**Functions** [`update_power_and_protection_state()`](../src/charge_mgnt.c#L1180), [`update_charger_power_budget()`](../src/charge_mgnt.c#L2000), [`service_charger_systick()`](../src/charge_mgnt.c#L530), [`service_usb_pd_input()`](../src/usb_pd.c#L115).

## Smoke Stopper tripped (33)

**Classification** User-side. The attached load or wiring drew enough current to reach the selected trip limit.

Calibrated output current reached the configured Smoke Stopper limit. The current path checks the new ADC batch before display filtering, stops the output immediately, and reports the trip.

For example, a setting of **0.80 A** trips on the first qualifying ADC batch at **800 mA or higher**.

**Functions** [`calibrate_output_current_and_dispatch_feedback()`](../src/charge_mgnt.c#L1735), [`stop_charger_output_and_clear_mode()`](../src/charge_mgnt.c#L1215).

## Smoke Stopper backfeed voltage (34)

**Classification** User-side. An energized load or connected source may be driving voltage back into the charger.

The output is already above the permitted voltage for a passthrough start. This can indicate an externally energized load. The startup validator checks the output against the input and rejects startup with a backfeed message.

At startup, Smoke Stopper rejects a measured output **more than 1.0 V above the input**. For example, with 9.0 V input, an output above 10.0 V triggers this check.

**Functions** [`request_dc_power_start()`](../src/charge_mgnt.c#L3977), [`show_dc_power_fault_dialog()`](../src/ui_handle.c#L1725).

## Temperature sensor fault (35)

**Classification** Internal charger hardware fault suspected. Check the thermistor and its sensing circuit.

A raw thermistor reading above 4090 counts is treated as invalid. The temperature conversion bottoms out at 0 °C, so a saturated reading could otherwise look like a cold board. The firmware latches output off and displays a sensor fault that requires a power cycle. [Thermistor guard](../src/charge_mgnt.c)

**Functions** [`service_charger_systick()`](../src/charge_mgnt.c#L530), [`temperature_from_adc_lookup()`](../src/misc_io.c#L587), [`show_fatal_fault_dialog()`](../src/screens.c#L5192).

## ADC2 conversion timeout (36)

**Classification** Internal charger fault. The fast voltage measurement path stopped producing fresh conversions. The timeout alone cannot distinguish hardware from firmware.

The fast output-voltage guard lost fresh ADC2 conversions. The getter timestamps hardware end-of-conversion events, and the watchdog trips after 5 ms without one. Output shuts down and the firmware shows a dedicated reset-required fault. A simulated voltage reading cannot satisfy the hardware deadline. [ADC2 watchdog](../src/middle/adc.c)

**Functions** [`adc2_get_output_voltage_raw_count()`](../src/middle/adc.c#L249), [`service_adc2_watchdog()`](../src/middle/adc.c#L260), [`show_fatal_fault_dialog()`](../src/screens.c#L5192).

## Resistance test blocked by active output (37)

**Classification** User-side. Stop the active output before requesting a resistance test.

A standalone Batt IR test would apply a discharge load while the charger is busy. The UI checks that the outputs are idle before offering the test, and the start path rechecks before arming it. If busy, the dialog asks the user to stop output first. This refusal leaves the current operation running. [Batt IR keys and prompt](../src/ui_handle.c)

**Functions** [`handle_cell_monitor_input()`](../src/ui_handle.c#L742), [`try_start_battery_meter_resistance_test()`](../src/charge_mgnt.c#L2398), [`charger_outputs_are_idle()`](../src/charge_mgnt.c#L1443).

## DC output set to zero (38)

**Classification** User-side setting. Select an output voltage above zero before starting.

Startup refuses to enable regulated DC Power or Smoke Stopper at a zero-voltage setpoint and asks for a voltage above 0 V. The normal picker starts at 0.2 V. Smoke Stopper Passthru is a separate setting.

**Functions** [`get_dc_power_start_fault()`](../src/charge_mgnt.c#L4020), [`show_dc_power_fault_dialog()`](../src/ui_handle.c#L1725).

## Output voltage too high before start (39)

**Classification** Either. An attached source can energize the output. Residual charge inside the charger or an internal power-path fault can also raise the sensed voltage.

The measured output is already too high to start without risking backfeed. For example, with regulated DC Power set to 12.0 V, firmware refuses startup above 11.5 V. At a 0.9 V setpoint, it refuses above 0.45 V. Regulated Smoke Stopper uses a separate threshold 0.5 V above its setpoint.

**Functions** [`get_dc_power_start_fault()`](../src/charge_mgnt.c#L4020), [`request_dc_power_start()`](../src/charge_mgnt.c#L3977).

## Output voltage fell too low (40)

**Classification** Either. An external load or connection can pull the voltage down. An internal converter or sensing fault can produce the same result.

Regulated DC Power measures output voltage against a floor that depends on the requested voltage. The firmware resets the counter during the ramp. After the ramp, each reading below the floor adds one, while each reading at or above it subtracts one down to zero. The 201st accumulated low reading clears PB5 and the PWM compares, ends the task, and reports the fault. A heavy load pulling the voltage down while current limiting can also trigger this check.

| Requested voltage | Low-voltage floor | Example |
| --- | --- | --- |
| Up to 6.0 V | Setpoint ÷ 1.18 | 0.90 V → 0.762 V |
| Above 6.0 V through 10.0 V | Setpoint ÷ 2.4 | 9.00 V → 3.750 V |
| Above 10.0 V | Setpoint ÷ 5.5 | 12.00 V → 2.181 V |

The firmware truncates each floor to whole millivolts. The debug `hw_out_test` command drives raw compare values without entering regulated DC Power, so this setpoint-relative collapse check does not apply to that test.

**Functions** [`check_dc_power_output_protection()`](../src/charge_mgnt.c#L3596).

## Boot output short test failed (41)

**Classification** Either. A short across the output is user-side. If the fault repeats with the output disconnected, suspect the charger hardware or its sensing and regulation.

If sensed output starts below 0.1 V and startup conditions permit the test, firmware ramps toward 0.3 V over 100 ms and holds the setpoint for 300 ms. With the default thresholds, a final reading of 0.2 V or less, or a sampled current magnitude above 0.5 A during the pulse, fails the test. Unavailable ADC measurements or interrupted startup can also prevent it from passing. Output is locked out until reboot. The dialog tells the user to leave the battery disconnected and have the hardware inspected.

The pulse thresholds, duty cap, timing and leak-check window are configurable in [hw_self_test.h](../inc/hw_self_test.h).

**Functions** [`run_boot_output_short_test()`](../src/hw_self_test.c#L33), [`update_boot_output_short_test()`](../src/hw_self_test.c#L126), [`service_boot_output_short_test()`](../src/hw_self_test.c#L192), [`show_fatal_fault_dialog()`](../src/screens.c#L5255).

## Boot output overvoltage during self-test (42)

**Classification** Internal charger hardware fault suspected. The output rose above the permitted test voltage. An external source connected during the test could also raise it.

Either output ADC reading above 0.4 V during the 0.3 V boot pulse ends the test. The firmware shuts off the output and locks it out until reboot. The dialog reports a hardware fault and tells the user to leave the battery disconnected and have the hardware inspected.

**Functions** [`service_boot_output_short_test()`](../src/hw_self_test.c#L192), [`update_boot_output_short_test()`](../src/hw_self_test.c#L126), [`show_fatal_fault_dialog()`](../src/screens.c#L5255).

## Boot output near input voltage (43)

**Classification** Either. A connected battery near the input voltage is user-side. If the fault repeats with the output disconnected, suspect a leak from input to output inside the charger.

With output disabled, firmware compares measured input and output about 500 ms after the unattended-charging warning appears, even if the first pulse was skipped. With at least 8.0 V measured input, it latches a fault if output is anywhere from 2.0 V below input to 0.5 V above it, including both endpoints. For example, with 12.0 V input, a reading from 10.0 V through 12.5 V trips the check. Output remains disabled, and the dialog asks the user to disconnect the battery and reboot.

**Functions** [`schedule_boot_output_leak_check()`](../src/hw_self_test.c#L83), [`service_boot_output_leak_check()`](../src/hw_self_test.c#L219), [`show_fatal_fault_dialog()`](../src/screens.c#L5255).

The inherited message table includes unused slots, such as “Not” (9) and “Offline” (22). They have no corresponding emitted fault in the current code. [Language strings](../src/data/language_string_tables.c)
