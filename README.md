# b6neo-alt-firmware

Modified firmware for the SkyRC B6neo (not the B6neo+ or B6neo 2)

Added New Features:

 * Smoke Stopper Mode
 * Way better number selection that actually makes sense
 * USB command line interface
 * Data logging over USB
 * Mini game

Fixes a lot of bugs

## Build

Double-click **build.bat** or run it from a terminal. The script uses GNU Make
and the Arm GNU Toolchain from PATH or the STM32CubeIDE installation referenced
in GOAL.md. Set the `STM32CUBEIDE_DIR` environment variable if CubeIDE is
installed elsewhere. With both tools on PATH, `make` also works directly.

The repository includes CMSIS Core headers for Cortex-M3 with GCC and Arm Compiler 6,
plus the STM32F103xE device headers. To use another compatible SDK, set `CMSIS_CORE_INC`
and `CMSIS_DEVICE_INC` to its include directories. [Arm CMSIS 5.9.0](https://github.com/ARM-software/CMSIS_5/tree/5.9.0/CMSIS/Core/Include),
[STM32F1 CMSIS Device 4.3.5](https://github.com/STMicroelectronics/cmsis-device-f1/tree/v4.3.5/Include)

The build writes the raw application to `build/b6neo.bin` and produces an ELF
and map for inspection in the same directory.
The default build and `make memory` print flash and SRAM usage using Python 3
on PATH. Set `PYTHON` in Make to use a different executable.

For the separate Anarch game firmware, use `build-sfg.bat`. See the
[B6neo Anarch port notes](docs/sfg-b6neo.md) for its controls, build options,
and hardware verification status.

### Keil MDK 6

Run `build-keil.bat` to build with Arm Compiler 6 from `C:\Keil_v5` and
GNU Make from PATH. Set `KEIL_DIR` if MDK is installed elsewhere. The script
uses the installed MDK license and writes `build/keil/b6neo.bin`,
`b6neo.axf`, and `b6neo.map`. Make arguments can be passed to the batch file.

```powershell
.\build-keil.bat -j8
```

The GCC and Keil builds share the source list and the application flash and
SRAM boundaries. The Keil image uses [b6neo_app.sct](linker/b6neo_app.sct)
and the Arm C runtime to initialize RAM. The same flash-range check accepts
either binary.

The teardown identifies the board MCU as a CKS32F103RET6. The build uses the
STM32F103xE device headers and places the vector table at `0x0800C000`,
preserves the stock image's initial stack pointer `0x2000EF58`, and reserves
flash from `0x0807E800` for the stock persistent records. Startup selects the
internal 8 MHz HSI clock. The CDC bring-up then uses the inferred 8 MHz external
oscillator to supply the 48 MHz USB clock. The application CDC console sends
`.` every three seconds until a command is submitted. Its development VID/PID
is `1209:0001`. On Windows it appears as a USB Serial Device. Open its COM
port at 115200 baud and enter `version` to check the console.
The [teardown notes](docs/reverse-engineering-notes.md) record the PA15
routing level verified during USB bring-up.

| Button | Tap command | Hold command |
| --- | --- | --- |
| Plus | `plus` | `plus-hold` |
| Minus | `minus` | `minus-hold` |
| Confirm | `confirm` | `confirm-hold` |

Each command queues one keypad action. Hold commands generate one hold event
immediately. The UI processes one queued action per keypad poll when the
physical buttons are idle. The normal 7.5 V keypad input threshold still applies.

See [USB telemetry](docs/usb-telemetry.md) for continuous status and hardware CSV logs.

For memory testing, build with tracing enabled in a separate directory.

```powershell
make B6NEO_MEMORY_TRACE=1 BUILD_DIR=build/memory-trace
```

Build firmware with the USB ADC override commands enabled for bench testing.

```sh
make B6NEO_DEBUG=1
```

The debug binary is written to `build/debug/b6neo.bin`. Debug builds always
exclude the startup splash images and game, including their sprite data.
The startup warning still works. In a normal build, both features default to
enabled. Pass `B6NEO_SPLASH=0` or `B6NEO_GAME=0` to make to disable either one.
Nondefault release configurations use a separate output directory, such as
`build/splash-0-game-1/`.

In a debug build, `sim_pd off` restores hardware USB-PD polling and `sim_pd none`
simulates an unplugged USB-C source. Use `sim_pd 27`, `sim_pd 65`, or `sim_pd 100`
to simulate a 27 W, 65 W, or 100 W contract. This changes the simulated PD report.
Input-voltage checks still use the ADC reading, which can be overridden separately with `ta_io`.

Run `enable_sim_outputs` in a debug build to simulate the power stage, input-path
control, cell discharge, fan, and buzzer until reset. The physical actuators are
parked immediately. USB CDC, the display and its backlight, and sensor buses
remain live. Hardware CSV ADC columns use the ADC getters and reflect any active
ADC overrides. PWM columns report
commanded compare and period values, and a simulated PWM pin's GPIO bit is set
when its waveform would be high during any part of the cycle.


Run `freeze_flash` in a debug build to acknowledge valid flash writes without
erasing or programming flash until reset. Flash reads still return stored data.
A System Upgrade request is acknowledged in the UI without rebooting.

In a debug build, `see` prints one `millis;screen;selected-item` record.
Screen and item names are stable across UI languages. An unfocused item is
reported as `none`.

`set_selected_value <value>` opens the focused setting if necessary and
confirms it through the normal editor. Use decimals in the units shown on
screen, such as `4.25` for volts. Choice pickers accept a zero-based index or
the displayed option text. Use `Passthru` for the Smoke Stopper voltage option
and `off` for a disabled task limit. Invalid, unavailable, and out-of-range
values return an error. Navigation and Start rows cannot be edited.

When a screen or dialog opens, CDC emits one line in this format.

```text
<millis:tag:heap_unclaimed:stack_low_water:lvgl_free:lvgl_largest_free>
```

The memory fields are in bytes. `heap_unclaimed` is the SRAM the C heap
can still claim, excluding blocks already managed by the C library. It
reports zero with Keil because the Arm runtime receives the entire C heap
range at startup.
`stack_low_water` is the amount of the reserved stack still untouched
since boot. Zero means the watermark reached the bottom of the reserve.
The last two fields describe LVGL's separate memory pool. Reports share the
CLI transmit buffer and are dropped if a full line does not fit. Tracing is
off in the regular build.

## Flash

Install the Python HID dependency with `python -m pip install hidapi`.
To check a binary without opening USB, run
`python tools/flash.py --check build/b6neo.bin`.

Connect one B6neo in System Upgrade mode, reached by holding Up and Down
during power-up, then run:

```powershell
python tools/flash.py build/b6neo.bin
```

The script checks for B6neo model code `100198`, sends the raw application over
the stock bootloader's USB HID interface, and requests a reboot after the
bootloader accepts the image checksum. It limits the image to
`0x0800C000` through `0x0807E7FF`. The bootloader controls the physical erase
range, and that range still needs verification on hardware. See the
[flash memory map](docs/flash-memory-map.md) for the reserved pages.

The source and header comments under `src` and `inc` describe the proposed
module boundaries. Charger application features are at the planning stage.
