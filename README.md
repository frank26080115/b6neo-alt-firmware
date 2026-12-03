# b6neo-alt-firmware
Modified firmware for the SkyRC B6neo

## Build the scaffold

Double-click **build.bat** or run it from a terminal. The script uses GNU Make
and the Arm GNU Toolchain from PATH or the STM32CubeIDE installation referenced
in GOAL.md. Set the `STM32CUBEIDE_DIR` environment variable if CubeIDE is
installed elsewhere. With both tools on PATH, `make` also works directly.

The HAL requires CMSIS Core headers in `libs/CMSIS/Core/Include` and STM32F1
device headers in `libs/cmsis-device-f1/Include`. Supply those headers or set
`CMSIS_CORE_INC` and `CMSIS_DEVICE_INC` to their locations.

The build writes the raw application to `build/b6neo.bin` and produces an ELF
and map for inspection in the same directory.

The provisional STM32F103xE target places the vector table at `0x0800C000`,
preserves the stock image's initial stack pointer `0x2000EF58`, and reserves
flash from `0x0807E800` for the stock persistent records. Startup selects the
internal 8 MHz HSI clock. The CDC bring-up then uses the inferred 8 MHz external
oscillator to supply the 48 MHz USB clock. It sends `hello world` once a second
after USB enumeration. The test VID/PID is `1209:0001` for private development.
The MCU selection, D+ pull-up wiring, bootloader handoff, and updater image
format still need device validation before flashing.

The source and header comments under `src` and `inc` describe the proposed
module boundaries. Charger application features are at the planning stage.
