# Simulation test conditions

Keep a known-good baseline for each task, change one condition to establish its effect, then combine conditions that could change the firmware's decision.

## Running tests

Use a normally powered B6neo running the debug firmware from this tree. Start at the main dashboard with the output disconnected from batteries and loads. Install `pyserial` on the host and close other programs using the COM port.

```powershell
python automated-simulated-testing/run_tests.py --list
python automated-simulated-testing/run_tests.py --case adc1_watchdog --port COM12
python automated-simulated-testing/run_tests.py --case charge_lipo_3s --port COM12
python automated-simulated-testing/run_tests.py --normal-charge --port COM12
python automated-simulated-testing/run_tests.py --all
```

Run `python automated-simulated-testing/test_battery_model.py` to check the model and case catalogue without connecting to USB.

The runner verifies idle, enables output simulation, and freezes flash. Normal-charge cases start from verified idle on the existing USB connection. The runner reboots before each watchdog case and before returning to charging after a watchdog or failed case. It then waits for the same chip UID. Each watchdog case applies a shared ADC fixture, starts a short simulated output test, and checks the trip deadline and shutdown trace. Output simulation and flash freeze stay enabled until reset.

Cases live in [cases](cases/). Results and the full USB transcript go under `build/sim-tests` by default. Use `--output-dir` to choose a different new directory.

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
