# USB console and testing commands

## Connect to the charger console

The charger firmware uses USB CDC with development VID/PID `1209:0001`.
The serial port appears after the startup splash and warning finish. The USB
logger and simulated test runner allow up to 25 seconds for enumeration.
On Windows, open the USB Serial Device COM port at 115200 baud. The console
prints a `.` every three seconds until you submit a command. Use `version`
to check the connection and display firmware and device IDs.

| Command | Action |
| --- | --- |
| `version` | Show firmware and device IDs. |
| `nvm_dump` | Print the saved factory calibration and both settings records as hex and decoded values. |
| `stop` | Stop charger output. |
| `reboot` | Shut down charger output and restart the firmware. The USB serial port disconnects during reset. |
| `debug_draw` | Force a full LCD redraw and dump its pixel data over USB. |
| `plus`, `minus`, `confirm` | Queue a short button press. |
| `plus-hold`, `minus-hold`, `confirm-hold` | Queue one hold event. |

Each button command queues one action. The UI processes one action per
keypad poll when the physical buttons are idle. The normal 7.5 V keypad
input threshold still applies. A queue acknowledgement means the action is
waiting to be processed.

Use `log_start`, `hwlog_start`, `log_stop`, and `log_columns` for CSV
logging. [USB telemetry format](usb-telemetry.md)

## Debug-only commands

Build with `make B6NEO_DEBUG=1` to enable these commands. [Debug build options](other-fw-engineering-notes.md#debug-builds-and-memory-tracing)

| Command | Action |
| --- | --- |
| `enable_sim_outputs` | Simulate actuator commands until reset. |
| `hw_out_test <CCR1> <CCR2> <on\|off\|freq> <ms> [ARR]` | Run a raw output test for 1–2000 ms. Omit ARR or pass `0` to keep the current PWM period. Use `359` for 200 kHz, `1439` for 50 kHz, or `7199` for 10 kHz. The selected period remains until another profile is selected. |
| `freeze_flash` | Acknowledge valid flash writes without erasing or programming flash until reset. |
| `splash <image> <seconds>` | Preview a bundled splash, then return to the previous screen. Use `1` for ChargeBoy Color, `2` for ChargeMon, or `3` for Pip-Boy. Requires `B6NEO_SPLASH=1`. |
| `charge_demo` | Freeze the dashboard at a simulated 6S LiPo balance charge with yellow `P: 200.0W` and cell 2 highlighted. Use `stop` to restore the previous ADC overrides. Physical outputs stay in simulation mode until reset. |

The `splash` and `charge_demo` USB commands also require `B6NEO_DEMO=1`.

## On-device photo demos

Build with `B6NEO_DEMO=1` and open **System Setting → Demo**, directly below **System Info**. The menu works from the charger buttons without a USB console. The three splash previews last 30 seconds or until Confirm. Confirm also exits the game and the static 6S charge preview. The menu omits the game or splash choices when those assets are disabled at build time.

The on-device charge preview uses fixed display values while the charger stays idle. It leaves live ADC readings in place.
| `sim_pd off\|none\|27\|65\|100` | Restore real PD polling or simulate no connection, 27 W, 65 W, or 100 W. |
| `ta_cells <c1> <c2> <c3> <c4> <c5> <c6>` | Override the six cell ADC slots. |
| `ta_io <input> <output> <current> <adc2>` | Override the input voltage, output voltage, output current, and fast output voltage ADC slots. |
| `ta_others <aux> <thermistor> <polarity>` | Override the auxiliary analog, thermistor, and polarity sense slots. |
| `ta_set <slot> <value>` | Override one ADC slot by raw index. |
| `ta_stage` | Copy live overrides into a staging frame. Subsequent `ta_*` edits change the frame only. Requires simulated outputs. |
| `ta_apply <delay_ms>` | Apply the staged frame together on a control tick, after 0–65535 ms. A trace reports its application time and frame ID. |
| `sim_stall adc1\|adc2` | With simulated outputs enabled, stop ADC1 scan service or ADC2 conversion freshness updates. The normal watchdog detects the stall. Reboot to clear it. |
| `see` | Print one `millis;screen;selected-item` record. |
| `set_selected_value <value>` | Set and confirm the currently focused setting. |

ADC overrides take signed decimal raw counts. A negative count restores the
hardware reading for that slot. The charger still uses the input voltage ADC
reading to check the supply when PD is simulated.

Simulation trace lines use `#,millis,SIM_TRACE,event,value`. Event IDs are
1 for ADC frame applied (frame number), 2 for ADC stall (ADC number), 3 for
logical PB5 changed (0/1), 4 for simulated PWM enabled changed (0/1), and
5 for the last fresh ADC sample before the stall (MCU tick).
PB5 and PWM changes are traced for one second after a frame applies or a
stall is armed. Events share the fault queue and preserve order within a tick.

The offline boot test harness runs the actual self-test state machine with
mocked hardware. On Windows with Clang and LLD installed, run
`python automated-simulated-testing/boot_self_test_harness.py`.

`enable_sim_outputs` parks the physical power stage, input-path control,
cell discharge, fan, and buzzer immediately. USB CDC, the backlight, and the
sensor buses stay active. Hardware CSV ADC columns reflect active ADC
overrides. With output simulation enabled, actuator fields report simulated
commands. A simulated PWM pin's GPIO bit is set if the waveform would be
high during any part of the cycle.

With `freeze_flash` enabled, reads still return stored data. The System Upgrade
screen acknowledges a request without rebooting.

Screen and item names reported by `see` are stable across UI languages.
An unfocused item is reported as `none`. When scripting button input, poll
`see` for the expected screen and selection before sending a value.

`set_selected_value` opens the focused editor if necessary. Use decimals in
the units shown on screen, such as `4.25` for volts. Choice pickers accept a
zero-based index or the displayed option text. Use `Passthru` for the
Smoke Stopper voltage option and `off` to disable a task limit. Invalid or
out-of-range values return an error. Navigation and Start rows are
unavailable for editing.

## Memory trace reports

With `B6NEO_MEMORY_TRACE=1`, opening a screen or dialog emits one line.

```text
<millis:tag:heap_unclaimed:stack_low_water:lvgl_free:lvgl_largest_free>
```

| Memory field | Meaning in bytes |
| --- | --- |
| `heap_unclaimed` | SRAM the C heap can still claim, excluding blocks managed by the C library. Keil reports zero because its runtime receives the full heap range at startup. |
| `stack_low_water` | Reserved stack still untouched since boot. Zero means the watermark reached the bottom of the reserve. |
| `lvgl_free` | Total free space in LVGL's separate memory pool. |
| `lvgl_largest_free` | Largest free block in the LVGL memory pool. |

Reports share the CLI transmit buffer and are dropped when a full line
cannot fit.
