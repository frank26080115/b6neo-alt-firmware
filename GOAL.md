We have a SkyRC B6neo battery charger. We want to modify the firmware to fix some bugs and add additional functionality.

We have done some disassembly and decompilation into C code. We have annotated it a lot with some function names and variable names. This is all in `reverse-engineering\b6neo-v217-annotated.c`, the original binary is in `reverse-engineering\3901-0200-23_V217_UPDATEROM.bin.0025400f9805eca2dbd865765613d4f9`

The software that connects to the device to perform firmware update has been decompiled via dotpeek and resides in `reverse-engineering\chargemaster_e\Charger_Master_E`, we will need this later to implement the firmware binary upload.

The teardown identifies the microcontroller as a CKS32F103RET6 with 512 KiB of flash. We use the STM32F103xE device headers with the ST HAL. See the [reverse-engineering notes](docs/reverse-engineering-notes.md) for the MCU, USB-PD controller, and USB data switch evidence.

We believe the base address is 0x0800C000 for the application, and there is a bootloader that runs on every reset. `write_system_upgrade_request_record` writes a magic word to flash so that on reset, the bootloader stays in bootloader mode. Also, pressing both the up and down button while booting will also activate the bootloader.

A copy of the STM32F1 HAL driver is at `libs\stm32f1xx-hal-driver`

The project uses LVGL a ton, and a copy of it is now in `libs\lvgl-6.1.2`

We want our code to look like a well engineered standalone project as much as possible. For example, formatting strings shouldn't be a global constant, it should be written as a string inside the function call itself. The goal is not a 1:1 binary copy of the original firmware.

As we move functions from `reverse-engineering\b6neo-v217-annotated.c` into our own code, we need to mark them as "already moved" (and use `////` to comment the old code out for visual purposes), especially ones that are from `libs\lvgl-6.1.2` or `libs\stm32f1xx-hal-driver`

There are plenty of math functions and standard library functions that have been detected but we should use normal looking equations and actual library functions to replace them. Logically they should perform the same things.

This is a battery charger, so this shouldn't be difficult. We could just build everything from scratch but we are using the reverse engineered code to fill in details.

There is a copy of STM32CubeIDE at `C:\ST\STM32CubeIDE_1.14.1\STM32CubeIDE`, not sure if this is useful, but the plugins directory has a bunch of compiler tools

The teardown identifies several parts. Board wiring still needs tracing where the firmware only establishes which MCU pins are used.

Additional Features Wanted:

 * USB port to use CDC for debugging, command line (for testing), flash dump (for testing/diagnostics), and telemetry
 * A "Smoke Stopper" mode for the power supply mode. Basically run maximum voltage without step-up but if current limit is reached at all, kill power immediately
 * more to come as I think of them

TODOs:

 * setup a project that can actually be built, this involves setting up startup files, linker script, makefile maybe, etc
 * figure out a memory map for the configuration and calibration tables and such
 * figure out hardware mapping
 * create the flashing script
 * figure out if the hardware version is determined at run time or compile time
 * there's probably a ton of stuff to do

Strategy:

 * Move all the disassembled functions into appropriate files, this will lower our workload for labelling more unlabelled functions
 * Implement USB CDC, a command line, and do a flash dump. We want some visibility into the bootloader code and also we want a copy of the calibration table.
 * Keep renaming functions and variables, inline mathematics as we go
 * Stuff in the disassembly/decompilation often have a name with a hex address attached, when we don't need that address, remove it from the name
 * For testing purposes, check if `lcd_write_pixel_buffer` is always writing the entire screen, we want a cache of the frame buffer so we can read it out via USB. Then implement button press commands via USB. Then we can use Python to do device testing.
