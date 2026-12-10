# Firmware engineering notes

## Build the charger

Run `build.bat` from the repository root or double-click it. The script uses
GNU Make and the Arm GNU Toolchain from `PATH` or the STM32CubeIDE installation
described in [GOAL.md](../GOAL.md). Set `STM32CUBEIDE_DIR` if CubeIDE is installed
elsewhere. With the tools on `PATH`, `make` works directly.

The GNU build produces `build/b6neo.bin`, `build/b6neo.elf`, and
`build/b6neo.map`. The build and `make memory` use Python 3 to report flash and
SRAM usage. Set `PYTHON` in Make to select a different Python executable.

The repository includes Cortex-M3 CMSIS Core headers and STM32F103xE device
headers. Set `CMSIS_CORE_INC` and `CMSIS_DEVICE_INC` to use compatible headers
from another SDK. [Arm CMSIS 5.9.0](https://github.com/ARM-software/CMSIS_5/tree/5.9.0/CMSIS/Core/Include) ?
[STM32F1 CMSIS Device 4.3.5](https://github.com/STMicroelectronics/cmsis-device-f1/tree/v4.3.5/Include)

### Keil MDK 6

```powershell
.\build-keil.bat -j8
```

The batch file uses Arm Compiler 6 from `C:\Keil_v5`, GNU Make from `PATH`, and
the installed MDK license. Set `KEIL_DIR` if MDK is installed elsewhere. The
output directory is `build/keil`, with `b6neo.bin`, `b6neo.axf`, and
`b6neo.map`. The batch file accepts Make arguments.

The GCC and Keil builds share the source list and application flash and SRAM
boundaries. Keil uses the scatter file and the Arm C runtime to initialize RAM.
The same raw image check accepts binaries from either toolchain.
[GCC linker script](../linker/b6neo_app.ld) ? [Keil scatter file](../linker/b6neo_app.sct)

### Debug builds and memory tracing

```powershell
make B6NEO_DEBUG=1
make B6NEO_MEMORY_TRACE=1 BUILD_DIR=build/memory-trace
```

GCC writes the debug binary to `build/debug/b6neo.bin`. Debug builds exclude the
startup splash images and built-in mini-game, including their sprite data. The
startup warning still works. Release builds include both features by default.
Use `B6NEO_SPLASH=0` or `B6NEO_GAME=0` to disable either one. Nondefault release
configurations use a separate output directory such as `build/splash-0-game-1/`.

Memory tracing is off by default. The trace reports and USB-only debug
commands are described in the [USB testing guide](usb-testing-commands.md).

Anarch is a separate firmware built with `build-sfg.bat`. See the
[Anarch port notes](sfg-b6neo.md) for its build and controls.

## Flash the charger

Install the HID dependency with `python -m pip install hidapi`. Use the
following command to validate a raw binary without opening USB.

```powershell
python tools/flash.py --check build/b6neo.bin
```

Hold Up and Down during power-up to enter System Upgrade mode. Connect one
B6neo in that mode and run the uploader.

```powershell
python tools/flash.py build/b6neo.bin
```

The uploader checks for model code `100198`, sends the application over the
stock bootloader's USB HID interface, and requests a reboot after the
bootloader accepts the checksum. The image must fit within `0x0800C000`
through `0x0807E7FF`. The device bootloader controls the physical erase range.
Its erase behavior still needs verification on hardware. [Flash memory map](flash-memory-map.md)

## Board startup

The teardown identifies a CKS32F103RET6 MCU. The firmware uses STM32F103xE
device headers, places the vector table at `0x0800C000`, preserves the stock
initial stack pointer `0x2000EF58`, and reserves flash from `0x0807E000` for
persistent records. Startup uses the internal 8 MHz oscillator. USB CDC
bring-up uses the inferred 8 MHz external oscillator to supply the 48 MHz USB
clock. The teardown notes record the PA15 USB routing level verified during
bring-up. [Reverse-engineering notes](reverse-engineering-notes.md) ?
[Board pin map](../inc/b6neo_hardware.h)

Source organization is described in the [code layout guide](code-layout-policy.md).

## Bug fixes

### Charger control and protection

- ADC1 DMA errors or 50 ms without a complete scan shut off the output. The
  fast ADC2 voltage guard checks for fresh hardware conversions and latches a
  reset-required fault after 5 ms without one. [ADC driver](../src/middle/adc.c)
- A thermistor reading above 4090 raw ADC counts latches the output off and
  displays a temperature sensor fault. The reported temperature bottoms out
  at 0 °C. [Charger control](../src/charge_mgnt.c)
- A battery fault prevents the control loop from turning the output back on
  in the same tick. [Charger control](../src/charge_mgnt.c)
- A lost USB-PD contract expires the old power budget. Thermal derating
  floors the remaining budget at zero, and charging and regulated DC Power
  stop when no power is available. [USB-PD](../src/usb_pd.c), [charger control](../src/charge_mgnt.c)
- Voltage calibration rejects out-of-range gain coefficients. NiMH and NiCd
  qualification retain the full starting voltage so truncation cannot make a
  flat pack appear to rise by more than 500 mV.
  [Calibration](../src/calibration.c), [charger control](../src/charge_mgnt.c)

### Settings and flashing

- Pending settings are saved before starting charger output, output tests, or calibration.
  Calibration results are saved after capture with the outputs idle. The flash
  writer leaves the idle TIM1 configuration alone and rejects cross-page writes.
  [Settings](../src/nvm_config.c), [calibration](../src/calibration.c), [flash writer](../src/middle/flash_nvm.c)
- Calibration saves now verify a separate page backup before rewriting the stock
  calibration page. Boot can restore the backup after the output self-tests pass.
  The charger blocks normal output if both stock calibration records are invalid.
  [Calibration recovery](flash-memory-map.md#calibration-recovery-added-by-this-firmware)
- System Upgrade preserves the identity record's trailing bytes, writes the
  20-byte record using the correct halfword count, and reboots only after
  verifying the write. [System Upgrade](../src/sys_upgrade.c), [flash memory map](flash-memory-map.md)
- Saved language indexes outside the translation tables fall back to the
  default language. Charge Setting only indexes the highlight and visibility
  arrays for rows before Back. [Settings](../src/nvm_config.c), [screens](../src/screens.c)

### Display and controls

- **Plus** increases numeric settings and **Minus** decreases them. Numeric
  pickers use spinboxes with the units shown on screen. [Input handling](../src/ui_handle.c)
- The recovered stock menu font restores the original text widths and
  measurement symbols, fixing overlap on rows such as **Battery Cell**.
  [Stock menu font](../src/data/stock_menu_font.c)
- A smaller LCD draw buffer, lighter formatting, and a larger stack reserve
  reduce the memory pressure found while diagnosing the watchdog reset when
  confirming 4.25 V. [LVGL display driver](../src/middle/lv_extras.c), [linker script](../linker/b6neo_app.ld)
- USB CDC startup configures the board's USB routing and the 48 MHz USB clock
  so the host can enumerate the console. [USB CDC](../src/middle/usb_cdc.c)
- Smoke Stopper returns to its own screen after a trip or a manual stop.
  [Input handling](../src/ui_handle.c)
