# Simulation test conditions

Keep a known-good baseline for each task, change one condition to establish its effect, then combine conditions that could change the firmware's decision.

## Running tests

Use a normally powered B6neo running the debug firmware from this tree. Start at the main dashboard with the output disconnected from batteries and loads. Install `pyserial` on the host and close other programs using the COM port.

```powershell
python automated-simulated-testing/run_tests.py --list
python automated-simulated-testing/run_tests.py --case adc1_watchdog --port COM12
python automated-simulated-testing/run_tests.py --case charge_lipo_3s --port COM12
python automated-simulated-testing/run_tests.py --normal-charge --port COM12
python automated-simulated-testing/run_tests.py --charge-completion --port COM12
python automated-simulated-testing/run_tests.py --case fault_cell_short_6s --port COM12
python automated-simulated-testing/run_tests.py --charge-faults --port COM12
python automated-simulated-testing/run_tests.py --all
```

Run `python automated-simulated-testing/test_battery_model.py` to check the model and case catalogue without connecting to USB.
Run `python automated-simulated-testing/regression_harness.py` with Clang and LLD to check production control code and the HAL's TIM1 start/stop paths without USB. Use `--case control`, `--case pack`, or `--case pwm_restart` to run one harness.

The runner verifies idle, enables output simulation, and freezes flash. Normal-charge cases start from verified idle on the existing USB connection. The runner reboots before each watchdog case and before running another case after a fault or failure. It then waits for the same chip UID. Each watchdog case applies a shared ADC fixture, starts a short simulated output test, and checks the trip deadline and shutdown trace. Output simulation and flash freeze stay enabled until reset.

Cases live in [cases](cases/). Results and the full USB transcript go under `build/sim-tests` by default. Use `--output-dir` to choose a different new directory.
If the previous run ended with a latched fault, use `--reset-first`.

## Normal charging

| Chemistry | Smaller case | Larger case |
| --- | --- | --- |
| LiPo | 1S, 450 mAh, 400 mA | 3S, 850 mAh, 600 mA |
| Li-ion | 1S, 800 mAh, 400 mA | 2S, 1,200 mAh, 600 mA |
| LiFe | 2S, 600 mAh, 400 mA | 4S, 850 mAh, 600 mA |
| LiHV | 1S, 350 mAh, 400 mA | 3S, 650 mAh, 500 mA |
| NiMH | 4S, 600 mAh, 400 mA | 6S, 900 mAh, 500 mA |
| NiCd | 4S, 500 mAh, 400 mA | 6S, 800 mAh, 500 mA |
| Lead acid | 3S, 1,200 mAh, 400 mA | 6S, 1,300 mAh, 500 mA |

Each case starts partway charged on a simulated 20 V, 65 W USB-PD supply. The runner uses the actual menus to select chemistry, ordinary Charge, the cell count, and current. Connected multi-cell lithium fixtures also provide matching balance taps. The runner probes ADC scaling on the idle board, then publishes coherent sensor frames based on the simulated pack and PWM telemetry. It checks for fault-free regulation near the requested current for 1.5 s, checks that physical PB5 stays off, and verifies idle readback after Stop. Nickel cases allow time for the firmware's 60 s qualification period.

The cell curves are synthetic. The lithium curves are seeded from the firmware's gauge curves. Pack voltage accounts for current through cells and leads, and balance shunts affect each cell separately. The PWM model uses the observed 50 kHz voltage ratio and a provisional 2 Ω effective converter droop to keep the 50 ms USB feedback loop tractable. The IR discharge estimate is based on two observed plateaus. These cases check the start, steady-current, and stop paths. They provide no evidence about full-charge termination, absolute converter accuracy, protection latency, or actual battery safety. [PWM captures and model assumptions](../reverse-engineering/PWM-characterization/README.md)

## Faults during charging

| Case | Stimulus and assertion | Firmware path |
| --- | --- | --- |
| `fault_cell_short_6s` | Collapse cell 3 to 50 mV in a 6S, 650 mAh LiPo and lower the two main-lead readings by the same amount. The other five taps stay live. Require fault 4 or 16 and shutdown within 1.45 s. | `detect_balance_connector_cells()` counts consecutive taps at or above 2.50 V. A low middle tap truncates that count, so `check_battery_task_faults()` and `check_balance_connection_during_task()` can race to report the fault. |
| `fault_cell_spread_debounce` | Drop cell 2 by 700 mV for a short interval, restore it long enough for the counter to decay, then repeat and sustain the drop. Require fault 18 after 0.88–1.40 s on the sustained drop. | `check_battery_task_faults()` qualifies spread above 600 mV for 101 checks. The remaining voltage on cell 2 keeps the tap count intact. |
| `fault_balance_connector_loss` | Remove all tap readings while holding the main-lead voltage. Require fault 16 after 0.85–1.45 s. | `check_balance_connection_during_task()` counts 1,002 consecutive mismatches with the starting connection. |
| `fault_pack_tap_mismatch` | Lower only the main-lead voltage by 1.85 V and hold the taps steady. Require fault 4 after 0.88–1.45 s. | `check_battery_task_faults()` counts disagreement above 1.50 V between the pack reading and the tap sum. |
| `fault_pd_loss_input_sag` | Keep charging through loss of the PD contract at 20 V, then lower input to 14 V and require fault 1 within 450 ms. | `can_continue_on_pd_fallback()` retains the last verified current limit at valid voltage. `process_adc1_scan_and_update_measurements()` trips on a drop exceeding 4 V from the active baseline. |
| `fault_adc2_overvoltage` | Keep ADC1 at pack voltage and set only ADC2 to 29.5 V. Require fault 10 in 10–14 ms. | `service_charger_systick()` trips after 12 consecutive readings above 28.5 V in ordinary charge. |
| `fault_thermistor_open` | Keep charging at raw count 4090, then raise it to 4094 and require fault 35 within 5 ms. | `service_charger_systick()` latches the sensor fault above 4090 and inhibits further output. |

The runner starts with closed-loop feedback and waits for stable charging. It then uses that healthy frame as the reference for every step. Each JSON step specifies sensor changes relative to the reference. An empty `set` restores the reference. Intermediate steps specify `healthy_ms`, with optional `max_ms` checked against the next frame's application tick. The last step specifies `fault_codes` and `within_ms`, with optional `min_ms`. ADC1, ADC2, and tap changes commit on one MCU tick. A PD change uses a separate CLI command just before the frame commit. The fault stages hold the last healthy current reading while applying the selected sensor disturbance. The cell-short case models the voltage collapse, with thermal behavior and the short current outside its scope.

A passing case checks the first firmware fault snapshot, the first idle readback, and continued shutdown for at least 400 ms after the sensors return to healthy values, without sending Stop during that observation. Set `latched` on the final step to require that the fault remains reported after restoration. The runner checks the logical PB5 shutdown trace within the firmware's one-second trace window. For debounced faults in these cases, it renews that window by reapplying the same stimulus before the fault is due. Fault latency is measured from the original MCU frame-application tick. The host sequences multi-frame disturbances at telemetry speed. Exact sub-frame pulse lengths need a timed restore on the MCU. [Fault IDs and thresholds](../docs/faults-summary.md)

## Charge completion and mode-transition regressions

| Case | Expected result |
| --- | --- |
| `terminate_lipo`, `terminate_li_ion`, `terminate_life`, `terminate_lihv`, `terminate_lead_acid` | Start in steady current regulation. Raise the simulated pack into the constant-voltage region and hold 430 mA long enough to see the current request fall. Inject 140 mA and require firmware-driven completion and idle output without a Stop command. |
| `terminate_nimh`, `terminate_nicd` | Hold a flat voltage through two peak-average windows after qualification. Verify charging continues, then lower voltage and wait for automatic completion. The native harness supplies exact ±2 mV noise and compares two peak thresholds using the same drop. |
| `fault_6s_cell_rise` | Raise cell 3 to 4.24 V while the other five taps remain normal. Require only cell 3's bleed bit and a reduced current request. Raise it to 4.36 V and require fault 15, with shutdown and no restart. |
| `fault_6s_cell_1_collapse`, `fault_6s_cell_6_collapse` | Collapse either end cell to 50 mV while already balance charging and lower pack voltage by the same amount. Keep the remaining tap readings valid and require shutdown. |
| `startup_6s_cell_1_collapse`, `startup_6s_cell_6_collapse` | Set up 6S Balance Charge and collapse one end cell before confirming Start. Cell 1 must cause a startup rejection. Cell 6 must prompt before replacing the saved 6S with detected 5S. Decline twice and verify that output stays idle and the suggestion returns. |
| `dc_stop_then_6s_charge` | Regulate at 8 V in DC Power, stop, and reach a steady 6S boost charge on the same boot. The separate PWM harness covers the production register path. |

The native control harness executes the production SysTick protection path with synthetic ADC2 samples. It checks 11 high readings, one at the threshold, then 12 high readings, plus the first-sample overvoltage boundary. It also accrues 21 W of derating against a 50.4 W budget, changes the simulated contract to a 20 W budget, and verifies the real fault handler inhibits regulation. The PWM harness runs the actual firmware and HAL start/stop functions against RAM-backed TIM1 registers. It verifies recovery of MOE, CEN and both main and complementary enables after a flash guard leaves MOE clear and channel states busy. Register tests do not measure the board's physical PWM signals or gate-drive timing.

The native pack harness verifies that tap detection leaves the selected count intact. Starting without explicit confirmation rejects both collapses. Starting with a user-confirmed count requires matching taps, including a final check before the task arms. Both collapses still trip the connection check during an established 6S charge.

### Additional fault regressions to cover

| Code under review | Test to add | Evidence needed |
| --- | --- | --- |
| `service_charger_systick()` fast voltage guard | Hold the immediate-trip ADC2 stimulus high and check that repeated fault snapshots cannot flood the queue. | Capture the first report, output-off trace, and dropped-record count with MCU-timed ADC2 restoration. |
| `check_dc_power_output_protection()` | Start at a valid low setpoint with residual voltage, then exercise brief versus sustained collapse, reverse current, and overvoltage. | Extend the runner to configure DC Power, with separate sensing at the converter node and load. Verify the specific first fault and output state. |
| `check_reversed_output_polarity_before_start()` and `check_battery_task_faults()` | Attempt startup with reverse polarity, already-full cells, or a mismatched selected count. | Observe the start rejection and prove that logical PB5 and PWM never enable. These cases start from idle. |

## Combine reusable conditions

| Axis | Baseline fixtures or settings | Variants to combine deliberately |
| --- | --- | --- |
| Input source | `dc_12v`, `dc_20v`, `usb_pd_65w` | `usb_pd_27w`, `usb_pd_100w`, no contract, contract lost with voltage held, contract lost with voltage sag, source current limit |
| Pack | `lipo_3s_balanced`, `lipo_6s_balanced` | Low or near-target SoC, high series resistance, reduced capacity, one high cell, one low cell, NiMH, NiCd, lead acid |
| Connections | Main and expected balance leads present | Main lead opens during the task, balance connector removed, one missing tap, detected count differs from configured count, residual output voltage after disconnect |
| Charger task | Balance charge, default cutoff and current | Charge without balancing, discharge, storage in both directions, DisChg/Kill, resistance test, regulated DC Power, Smoke Stopper |
| Temperature and sensing | Stable thermistor and calibrated voltages | Thermal derating, sustained overheating, raw thermistor saturation, ADC2 voltage above guard, signed current near zero, disagreement between the sensed pack and tap sum |
| Previous state and timing | Idle after a clean start | DC Power stopped before charging, reattempt after a fault, late input after reset, drop during ramp versus drop during steady regulation |

Keep **modeled state**, **charger settings**, and **reported sensor values** separate. For example, a pack fixture can have six cells while the selected charger task is set to five. A missing tap can change the ADC stream without changing a cell's state of charge. A PD contract can disappear while `input_mv` stays at 20 V. These are useful conditions to specify independently.

### Expansion rules

1. Each JSON case names its baseline fixtures and the few axes it wants to vary. Expand the product of those values only. Axes omitted from the matrix keep their baseline values.
2. Expand in a stable order with readable IDs, for example `buck_charge[power=dc_20v,pack=lipo_3s_balanced]`. Each variant gets fresh state. Record the full resolved settings and random seed even when the case uses shared fixture names.
3. Use a separate case when the action sequence or expected outcome changes. A successful charge and a cell-count rejection can share fixtures while keeping their expected outcomes distinct. For dependent conditions, use a named fixture for the pair or enumerate the combinations explicitly.
4. Validate structural errors such as unknown fixture IDs, impossible cell indices and missing timeouts before opening USB. Allow deliberate device-level mismatches if the case describes the expected rejection. For example, a lithium pack with missing taps is a valid test input for a balance-charge rejection.
5. Treat threshold tests as separate below/equal/above variants when equality matters. Record the quantized ADC value actually sent and the value reported by the firmware. Use a deliberate margin when a physical-unit boundary cannot be represented by an exact ADC count. For debounced faults, include both a short event that should recover and a sustained event that should trip.

## First test cases

These are candidate cases. The thresholds and exact screen IDs should be confirmed against the firmware when the case files are written.

| Case ID | Conditions to combine | Expected observations |
| --- | --- | --- |
| `sim_setup_and_stop` | Known debug board, valid DC input, idle | Simulation and flash freeze acknowledge. Injected values appear in telemetry. `stop` ends the case with idle output and clear balance mask. |
| `buck_charge` | 3S LiPo, 20 V input, balanced pack, modest charge current | Charging starts and settles in the buck operating region. Current is positive and converges near its request. No fault. |
| `boost_charge` | 6S LiPo with the same current on 12 V and 20 V input, separate variants | Charging settles with CCR2 fixed and the boost leg regulating. Both runs pass independently. Compare the settled CCR1 values after both runs. |
| `dc_then_balance_charge` | Brief DC Power session, explicit stop, then 6S charge from 20 V input | PWM resumes in boost and charge current rises. Compare with `boost_charge` after a fresh boot. Catch a false `Connection Break!` even if CCR values change. |
| `cc_to_cv` | One pack chemistry and count, a near-target SoC, bounded current request | The pack reaches the intended voltage region, current tapers, and the task terminates as expected. No sustained overshoot. |
| `balance_one_high_cell` | One cell high enough to bleed, matched pack and charger counts | The expected cell bit asserts when eligible. Observe several bleed cycles and verify current and charge are accounted for on that cell. |
| `wrong_balance_count` | Same pack readings, matching and mismatched charger count in separate cases | Matching count permits start. Mismatch yields the expected validation fault and no sustained output command. |
| `connection_loss_while_charging` | Establish stable charge, then open main leads or disconnect balance leads in separate variants | The corresponding fault appears, and output and bleed commands shut down. Verify it stays stopped for a defined window. |
| `pd_contract_loss` | Same starting PD contract and pack. One case holds voltage, another crosses the input cutoff | With sufficient input voltage, charging can continue through the contract loss under the fallback policy. The below-cutoff variant should stop and show the applicable input fault. |
| `thermal_limit` | Same task with normal temperature, warm derating, or sustained high temperature | Compare available output power and current against the normal run. Verify that the sustained fault stops output. Script raw thermistor saturation separately. |
| `storage_direction` | Same lithium chemistry and target, initial voltage above or below target | Storage selects the correct charge or discharge direction and terminates near its target. |
| `discharge_cutoff` | Same pack near cutoff, regular Discharge versus DisChg/Kill | Normal discharge respects its configured cutoff. The Kill case uses its own end condition and keeps the expected protections. |
| `nickel_peak_setting` | Identical scripted pack-voltage traces, different saved NiMH and NiCd peak-drop values | The same voltage drop terminates only the variant whose own threshold was reached. Use fresh averaged samples and a trace long enough for the peak detector. |
| `fault_shutdown_order` | Overcurrent or overvoltage during ramp and during regulation, with precisely timed samples | The expected protection trips within its specified deadline. Logical PB5, PWM and bleed commands turn off. No re-enable in the same tick or later without an explicit allowed restart. |
| `adc_freshness` | ADC1 scan stops or ADC2 conversions stop, with the last voltage still in range | The corresponding watchdog trips within its deadline, disables output, and keeps the fault latched as specified. Inject at the acquisition boundary. |
| `settings_save_then_charge` | Settings save requested during a task, then stop and start a second task. Include a flash error variant | Flash programming is deferred while active. The production timer-start path works after the write or its error cleanup. Verify timer enable in addition to CCRs. |
| `boot_output_checks` | Output initially below or above the pulse threshold, successful pulse, short, overvoltage, or near-input voltage during the leak window | Test runs or skips on the expected branch. A failed test keeps output disabled after boot and reports the right fault. Establish the values before the first check. |

Start with `sim_setup_and_stop`, scripted validation and fault sequences, then `buck_charge` and `boost_charge` when the converter model is ready. Add the remaining cases in small groups. Pair temperature, source loss or pack imbalance with the task that exercises that logic first, then test selected interactions such as PD loss during thermal derating.

## Proposed JSON case format

Use one case per file under `cases/`, and a shared `fixtures.json` for reusable profiles. The runner comments in [run_tests.py](run_tests.py) describe selection and execution. These are planned fields for implementation.

| Field | What it describes |
| --- | --- |
| `id`, `description` | Unique stable case ID and the behavior under test. |
| `mode` | `scripted` for explicitly supplied sensor readings or `closed_loop` for a source and pack responding to charger commands. |
| `fixtures` | Named power, pack, connection and sensor profiles. A profile has defined initial values and units. |
| `settings` | Task, selected chemistry, cell count, current request and cutoffs to set on the charger. |
| `matrix` | Optional selections by fixture axis. A variant replaces the default fixture on that axis. Use explicit IDs when testing a single variant. |
| `seed`, `requires` | Seed for repeatable variation and the firmware capabilities or telemetry fields that the case needs. |
| `steps`, `timeout_ms` | Ordered actions and an overall deadline. Examples include selecting a task, applying a condition, waiting for a phase and checking a fault. Each wait gets its own time limit. |

Use an assertion to specify **what** must change, **when** it must change, and **how long** the result must hold. For example, wait for active charge and a fresh frame, remove the main lead, then check for the expected fault and idle output within a specified deadline. Record the last observed values on failure. A single sample can prove a latched fault was reported. Claims about stability or sustained protection require multiple fresh samples with acceptable gaps.

Use millivolts, milliamps and milliseconds in case fields and add units to field names. Use a separate raw-count field for deliberate ADC tests. Use stable screen and item IDs from `see` and ordinary editor units when issuing `set_selected_value`. [USB test commands](../docs/usb-testing-commands.md) · [Telemetry fields](../docs/usb-telemetry.md)

## Coverage boundaries

- ADC value overrides exercise the fault logic that consumes readings. They cannot simulate a physical ADC2 conversion watchdog timeout or a DMA stall. Those cases need a dedicated test hook or an offline firmware harness.
- Short-circuit and leakage checks at boot need a way to establish test conditions before the checks execute. Keep those cases pending until setup can be deterministic across reboots.
- The existing hardware CSV shows CCRs, ARR, balance selections, and physical PB5. To verify logical enable order or distinguish a disabled PWM channel from a commanded compare during simulation, expose logical PB5 and PWM-enabled state in debug telemetry. Until then, use only assertions the log can support.
- At 50 ms intervals, ordinary hardware telemetry can verify settled behavior and many latched faults. It cannot measure millisecond trip latency accurately. Use an on-device timestamp or faster capture for latency tests.

## What gives us confidence

Use the USB runner as the main end-to-end test suite. It drives the real firmware on the MCU and can check that UI actions, task transitions, limits, fault messages and recovery agree with the expected behavior. Run both successful and failing cases with the same starting configuration wherever possible. On a failure case, assert the specific fault, output shutdown and whether an explicit restart is required. A displayed error alone does not verify shutdown.

Use three complementary ways to gather evidence:

| Test method | What it verifies | What it needs |
| --- | --- | --- |
| Scripted ADC and PD inputs over USB | Thresholds, debounce, mode transitions, UI and recovery without depending on the battery model | Current commands, timestamped telemetry and known expected outcomes |
| Closed-loop source and pack simulations | Regulation across input and pack combinations, CC/CV transitions, taper, power limits and slower load or temperature changes | Model fitted from measured runs and checked on separate captures. Keep input and pack parameters within the model's validated range. |
| On-device timing and peripheral tests | ADC freshness watchdogs, exact trip timing, output enable order, boot checks, actual TIM1/HAL setup and flash sequencing | Tick-timed stimuli and a short event trace for fast faults. Use driver-level tests for paths bypassed by normal simulation and flash freeze. |

**The DC Power restart regression needs two tests.** A normal simulated case can verify that the charger requests boost and recovers after Stop. `enable_sim_outputs` bypasses the HAL PWM start calls, and `freeze_flash` returns before the flash-write protection masks TIM1's master output enable. Test that second path with a register/HAL test harness that can reproduce `MOE=0` with channels still enabled and HAL states busy, then verify that the next start actually re-arms the production path. Confirm the timer setup on the MCU in a controlled peripheral test. This gap exists even with perfect hardware. [PWM start path](../src/middle/pwm.c#L38) · [Flash-write path](../src/middle/flash_nvm.c#L39)

### Firmware additions in priority order

1. **A debug state snapshot and first-fault record.** Report build identity and supported hooks, simulation and flash-freeze state, logical PB5, simulated PWM enabled, and real TIM1 `MOE`, `CCER` and `CEN` separately. Include the current task phase, relevant fault codes and MCU timestamp. Preserve the triggering sample and actuator state on the first fault before shutdown can replace them with idle readings. Keep the existing CSV layout usable by current callers.
2. **Apply a complete ADC frame at a known control tick.** Stage the existing ADC groups and commit them together, then report the applied frame ID and MCU timestamp. This avoids temporarily combining a new pack voltage with old tap or current readings. For fast faults, arm a short sequence in advance so USB scheduling cannot determine when the stimulus hits. Capture the first failing sample, the trip and the output-off events in a bounded on-device trace. Drain it over USB after the test.
3. **Targeted acquisition and boot fault injection.** Add debug-only controls that suppress ADC1 scan publication or ADC2 conversion freshness separately. Let the existing watchdogs detect the missing updates. For boot tests, arm the fixture before reset and apply it before the self-tests execute, with one-shot behavior and output simulation already active. Keep all injection controls unavailable in release builds. Confirm that release builds exclude both the commands and the test hooks.

Keep a coverage checklist alongside the cases. For each output-affecting protection, record a normal case, a case that should trip, a case that should recover without tripping where applicable, and evidence of the correct output state after each. Include transitions between modes without a reset to expose stale state. Run targeted driver checks for flash restore and verify the production configuration separately. Treat a skipped required check or a missing trace as a coverage gap rather than a pass.
