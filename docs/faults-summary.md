# Charger fault summary

This covers faults defined in the alternative firmware for the original B6neo. Numbers are firmware fault IDs. Screen wording varies by language.

A startup validation failure rejects the requested operation and can show a dialog. During operation, an active input or control fault inhibits the power stage. The shutdown path drives PB5 low, clears the main PWM compares, and turns off the balance outputs. The dashboard gives input faults priority and normally opens an overlay and sounds the buzzer when a fault becomes active. Sensor faults that require a reset have separate handling. [Fault IDs](../inc/charge_mgnt.h) · [Protection and shutdown](../src/charge_mgnt.c) · [Dashboard notification](../src/main.c)

**Shared handlers** ? [`stop_charger_output_and_clear_mode()`](../src/charge_mgnt.c#L1164), [`disable_pb5_and_clear_output_pwm()`](../src/middle/pwm.c#L65), [`show_main_screen_fault_overlay_if_pending()`](../src/main.c#L183), [`show_fatal_fault_dialog()`](../src/screens.c#L5143).

## DC input too low (1)

The supply has sagged enough to make the output unreliable. During an active task, ADC1 compares the input voltage with the baseline captured at startup and shuts down if the drop exceeds the allowed step. Smoke Stopper also checks the minimum input needed to operate. The fault uses the low-input message.

For example, with a 20.0 V session baseline, a reading below 16.0 V trips the active-task sag check. Smoke Stopper uses a separate 7.5 V minimum.

**Functions** ? [`process_adc1_scan_and_update_measurements()`](../src/charge_mgnt.c#L1308), [`smoke_stopper_input_fault()`](../src/charge_mgnt.c#L3650).

## DC input too high (2)

The input exceeds the ADC protection limit, risking stress on the input and power-stage circuitry. Consecutive overvoltage scans trip the fast input check. It shuts off output and records the fault during an active operation. Smoke Stopper can also refuse to start on high input.

The ADC1 check treats a reading above 30 V or an increase greater than 4 V from the previous sample as out of range. Smoke Stopper uses a separate 28 V maximum.

**Functions** ? [`process_adc1_scan_and_update_measurements()`](../src/charge_mgnt.c#L1308), [`smoke_stopper_input_fault()`](../src/charge_mgnt.c#L3650).

## Connection break (3)

The main battery connection appears missing or unstable. The checks vary by task and include low pack voltage, a pack reading that disagrees with the cell sum, and voltage collapse under load. Firmware rejects startup or stops the task and reports a connection fault.

For a standalone resistance test, a pack below 3.5 V or a cell sum more than 1.0 V from the measured pack voltage when cells are detected fails validation.

**Functions** ? [`check_battery_task_faults()`](../src/charge_mgnt.c#L2735), [`validate_standalone_resistance_test()`](../src/charge_mgnt.c#L2045), [`process_adc1_scan_and_update_measurements()`](../src/charge_mgnt.c#L1308).

## Cell count error (4)

The detected series count, selected count, or pack voltage is inconsistent with the task’s expected pack configuration. Charging with the wrong count can apply an unsafe voltage target. The battery-task validator blocks startup or stops an active task when a count check fails.

For lithium packs, one example is a cell sum more than 1.5 V away from the main-lead voltage. With a detected balance count, this trips when the mismatch counter reaches 101. Each good check subtracts one from the counter.

**Functions** ? [`check_battery_task_faults()`](../src/charge_mgnt.c#L2735).

## Battery type error (5)

The measured pack voltage is incompatible with the selected chemistry or the supported operation. The checks use chemistry-specific voltage ranges and, where applicable, cell readings. The firmware rejects the task or stops it when the check fails. This is a plausibility check based on measurements.

For example, the standalone resistance test rejects a pack above 28 V as a battery type error if the earlier connection checks pass.

**Functions** ? [`check_battery_task_faults()`](../src/charge_mgnt.c#L2735), [`validate_standalone_resistance_test()`](../src/charge_mgnt.c#L2045).

## Capacity limit (6)

The session reached its configured capacity limit. The firmware compares accumulated capacity with the saved limit when that setting is enabled. It ends output and reports the limit so the user can tell why the task stopped.

The factory default is an enabled 12,000 mAh limit. Either the accumulated charge or discharge capacity can reach it.

**Functions** ? [`check_session_capacity_and_time_limits()`](../src/charge_mgnt.c#L2485).

## Time limit (7)

The session reached its configured safety timer. The firmware checks elapsed task time against the enabled limit, then stops output and reports the timer fault.

The factory default is an enabled 240-minute timer (4 hours). If both the timer and capacity limit are reached on one check, the timer fault takes precedence.

**Functions** ? [`check_session_capacity_and_time_limits()`](../src/charge_mgnt.c#L2485).

## Internal overtemperature (8)

The charger board is too hot. Its thermistor reading must remain above 90 °C through the overtemperature debounce before this fault is set. Output then shuts down. The sensor measures the charger board rather than the battery pack.

The fault is set on the 41st consecutive check above 90 ?C. A reading at or below 90 ?C resets the counter.

**Functions** ? [`check_internal_overtemperature()`](../src/charge_mgnt.c#L4067).

## Output overload (10)

Several fast protection checks share this fault, including output overvoltage. The ADC2 guard uses 28.5 V normally and 34 V in active regulated DC Power. It trips on the twelfth consecutive reading above the limit or the first reading more than 1.5 V over it. The fast path clears output immediately and records the reading and limit if the diagnostic snapshot is free.

**Functions** ? [`service_charger_systick()`](../src/charge_mgnt.c#L497), [`process_adc1_scan_and_update_measurements()`](../src/charge_mgnt.c#L1308), [`calibrate_output_current_and_dispatch_feedback()`](../src/charge_mgnt.c#L1473).

## Reversed polarity (11)

The battery appears to be connected backward. Before starting, firmware compares the ADC polarity-sense channel with the output-sense channel while the measured output voltage is low. A qualifying mismatch blocks the operation and reports reversed polarity.

**Functions** ? [`check_reversed_output_polarity_before_start()`](../src/charge_mgnt.c#L3031).

## Already charged (12)

The pack is already at or above the relevant starting threshold for the selected task. The battery-task checks use the chemistry, target, and available pack or cell measurements to reject a redundant charge. The UI reports the pack as fully charged.

**Functions** ? [`check_battery_task_faults()`](../src/charge_mgnt.c#L2735).

## Outlet overload or DC output above setpoint (15)

The output has behaved outside the mode’s expected limits. The same ID covers several conditions, including DC startup voltage already above the requested setpoint, sustained DC regulation faults, and pack or cell overvoltage checks during charging. Depending on the trigger, the firmware refuses startup or stops output. The shared fault message alone cannot distinguish the triggers.

For example, with regulated DC Power set to 12.0 V, its startup check rejects an already energized output above 11.5 V. The regulated Smoke Stopper startup check uses a different margin of 0.5 V above its setpoint.

**Functions** ? [`request_dc_power_start()`](../src/charge_mgnt.c#L3551), [`check_dc_power_output_protection()`](../src/charge_mgnt.c#L3149), [`update_lithium_charge_current_request()`](../src/charge_mgnt.c#L4169).

## Balance connection error (16)

The balance connection has changed or become inconsistent during a battery task. The firmware checks live balance detection and cell-count information against the connection at startup. This protects against continuing a task after losing reliable per-cell monitoring. It stops output and reports the balance connection error.

**Functions** ? [`check_balance_connection_during_task()`](../src/charge_mgnt.c#L1627).

## Cell voltage spread (18)

The difference between the highest and lowest measured cells exceeds the allowable spread for the applicable task checks. A pack total can look acceptable even when one cell is out of range. The firmware rejects or stops the task and reports the spread fault.

For lithium packs with detected balance cells, the check counts a spread **greater than 600 mV**. For example, 4.10 V on the highest cell and 3.45 V on the lowest is a **650 mV spread**. Each out-of-range check adds one and each in-range check removes one. The fault is raised when the counter reaches **101** while the output mode is outside Discharge.

**Functions** ? [`check_battery_task_faults()`](../src/charge_mgnt.c#L2735).

## Balance lead connected in DC output mode (20)

A balance lead is detected when starting a DC Power or Smoke Stopper output. The startup validator refuses to energize the output because those modes do not manage a battery through its balance taps. The startup dialog uses the shared message for fault 20.

**Functions** ? [`request_dc_power_start()`](../src/charge_mgnt.c#L3551), [`show_dc_power_fault_dialog()`](../src/ui_handle.c#L1712).

## Minimum input voltage (23)

Measured input is below the saved DC cutoff. The input service waits for startup sampling, gives USB-PD negotiation its attempt window, and debounces low readings before raising this warning. The message includes the configured cutoff. A valid PD report can clear the warning. The standalone resistance test can also report this when its input check fails. [Input policy](../src/usb_pd.c) ·

The default cutoff is **11.0 V**. After the startup and PD gates, the DC voltage check faults when its out-of-range counter exceeds 10.

**Functions** ? [`refresh_input_source_and_voltage_status()`](../src/usb_pd.c#L317), [`validate_standalone_resistance_test()`](../src/charge_mgnt.c#L2045), [`build_output_validation_fault_dialog()`](../src/screens.c#L1594).

## Maximum input voltage (24)

Measured DC input exceeds the 28 V maximum. This fault is used by the debounced input policy and by standalone resistance-test validation. The UI includes the limit in the warning. The faster ADC input-overvoltage check has a separate fault ID. [Input policy](../src/usb_pd.c) ·

**Functions** ? [`refresh_input_source_and_voltage_status()`](../src/usb_pd.c#L317), [`validate_standalone_resistance_test()`](../src/charge_mgnt.c#L2045), [`build_output_validation_fault_dialog()`](../src/screens.c#L1594).

## Input voltage drift (30)

Input voltage moved significantly from the saved session baseline. Every 20 active one-second passes, the firmware updates the baseline for drift within ±1 V. Drift beyond 1 V and up to 4 V in either direction trips this check and stops output. Larger changes are handled by other input checks where applicable.

**Functions** ? [`service_one_second_housekeeping()`](../src/main.c#L219).

## ADC1 acquisition failure (31)

The main scan cannot be trusted. Acquisition errors or 50 ms without a completed ADC1 scan latch the fault. ADC1 supplies pack, current, input, and cell readings, so the firmware stops output and inhibits further starts. A latched acquisition failure requires a power cycle. Startup validation can also report ADC acquisition when a fresh scan is unavailable. [ADC1 watchdog](../src/middle/adc.c) ·

**Functions** ? [`service_adc_scan_watchdog()`](../src/middle/adc.c#L205), [`adc_acquisition_fault_latched()`](../src/middle/adc.c#L218), [`service_charger_systick()`](../src/charge_mgnt.c#L497), [`try_start_battery_task()`](../src/charge_mgnt.c#L1214).

## No output power available (32)

An active mode that depends on input power lost its usable budget. Causes include loss of the verified USB-PD source or thermal derating reducing the budget to zero. The firmware stops output. PD retries can restore the source classification, but do not restart the stopped task. USB diagnostics distinguish a lost controller report from a failed I²C read. [Power budget](../src/charge_mgnt.c) ·

**Functions** ? [`update_power_and_protection_state()`](../src/charge_mgnt.c#L1130), [`update_charger_power_budget()`](../src/charge_mgnt.c#L1732), [`service_charger_systick()`](../src/charge_mgnt.c#L497), [`service_usb_pd_input()`](../src/usb_pd.c#L115).

## Smoke Stopper tripped (33)

Calibrated output current reached the configured Smoke Stopper limit. The current path checks the new ADC batch before display filtering, stops the output immediately, and reports the trip.

For example, a setting of **0.80 A** trips on the first qualifying ADC batch at **800 mA or higher**.

**Functions** ? [`calibrate_output_current_and_dispatch_feedback()`](../src/charge_mgnt.c#L1473), [`stop_charger_output_and_clear_mode()`](../src/charge_mgnt.c#L1164).

## Smoke Stopper backfeed voltage (34)

The output is already above the permitted voltage for a passthrough start. This can indicate an externally energized load. The startup validator checks the output against the input and rejects startup with a backfeed message.

At startup, Smoke Stopper rejects a measured output **more than 1.0 V above the input**. For example, with 9.0 V input, an output above 10.0 V triggers this check.

**Functions** ? [`request_dc_power_start()`](../src/charge_mgnt.c#L3551), [`show_dc_power_fault_dialog()`](../src/ui_handle.c#L1712).

## Temperature sensor fault (35)

A raw thermistor reading above 4090 counts is treated as invalid. The temperature conversion bottoms out at 0 °C, so a saturated reading could otherwise look like a cold board. The firmware latches output off and displays a sensor fault that requires a power cycle. [Thermistor guard](../src/charge_mgnt.c) ·

**Functions** ? [`service_charger_systick()`](../src/charge_mgnt.c#L497), [`temperature_from_adc_lookup()`](../src/misc_io.c#L587), [`show_fatal_fault_dialog()`](../src/screens.c#L5143).

## ADC2 conversion timeout (36)

The fast output-voltage guard lost fresh ADC2 conversions. The getter timestamps hardware end-of-conversion events, and the watchdog trips after 5 ms without one. Output shuts down and the firmware shows a dedicated reset-required fault. A simulated voltage reading cannot satisfy the hardware deadline. [ADC2 watchdog](../src/middle/adc.c) ·

**Functions** ? [`adc2_get_output_voltage_raw_count()`](../src/middle/adc.c#L249), [`service_adc2_watchdog()`](../src/middle/adc.c#L260), [`show_fatal_fault_dialog()`](../src/screens.c#L5143).

## Resistance test blocked by active output (37)

A standalone Batt IR test would apply a discharge load while the charger is busy. The UI checks that the outputs are idle before offering the test, and the start path rechecks before arming it. If busy, the dialog asks the user to stop output first. This refusal leaves the current operation running. [Batt IR keys and prompt](../src/ui_handle.c) ·

**Functions** ? [`handle_cell_monitor_input()`](../src/ui_handle.c#L742), [`try_start_battery_meter_resistance_test()`](../src/charge_mgnt.c#L2006), [`charger_outputs_are_idle()`](../src/charge_mgnt.c#L1200).

The inherited message table includes unused slots, such as “Not” (9) and “Offline” (22). They have no corresponding emitted fault in the current code. [Language strings](../src/data/language_string_tables.c)
