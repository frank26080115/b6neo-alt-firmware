# b6neo-alt-firmware
Modified firmware for the SkyRC B6neo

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

The debug binary is written to `build/debug/b6neo.bin`. The normal build uses hardware ADC readings only.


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
