# Anarch on the B6neo

This standalone application uses the supplied CC0 [Anarch engine and assets](../sfg/LICENSE). It has its own build and source list. The charging firmware's drivers, LVGL, USB stack, calibration, and settings code are absent from the link.

## Build

From the repository root, run the batch file with GNU Make, the Arm GNU Toolchain, and Python 3 available. The batch file can also find Make and GCC in the STM32CubeIDE installation selected by `STM32CUBEIDE_DIR`.

```powershell
.\build-sfg.bat -j8
.\build-sfg.bat -j8 SFG_SCALE=2 SFG_SHOW_FPS=1
```

The default ELF, BIN, and map are `build/sfg/b6neo-sfg.{elf,bin,map}`. Alternate switches select separate subdirectories under `build/sfg`. From a shell with the tools on `PATH`, `make -f sfg/Makefile` uses the same build. The build validates the raw image locally with `tools/flash.py --check`.

| Build variable | Default | Effect |
| --- | --- | --- |
| `SFG_SCALE` | `1` | `1` renders at 160×128. `2` renders at 80×64 and doubles both axes during LCD output. |
| `SFG_SHOW_FPS` | `0` | Enables the displayed FPS counter and debugger-readable render and LCD transfer timings. |
| `SFG_AUTO_FIRE_MODE` | `1` | `1` uses target selection, `2` continuously fires in gameplay, `0` disables firing. |
| `SFG_INFINITE_HEALTH` | `0` | Set to `1` to prevent player damage. |
| `SFG_INFINITE_AMMO` | `0` | Set to `1` to keep usable weapons supplied with ammunition. |
| `SFG_LTO` | `1` | Disabling LTO generates per-function GCC `.su` stack reports with GCC 10. |

The simulation rate, turn speed, raycasting limits, and autofire cone are set in [b6neo_game_config.h](../sfg/b6neo_game_config.h). Button timings are in the input module. The Gamebuino and Pokitto frontends informed the fixed-step timing, indexed rendering, and raycasting limits. The native build casts at full horizontal resolution.

## Boot and flash protection

| Region | Address range, end exclusive |
| --- | --- |
| SkyRC bootloader | `0x08000000`–`0x0800C000` |
| Game or charger application | `0x0800C000`–`0x0807E000` |
| Charger calibration backup | `0x0807E000`–`0x0807E800` |
| Product identity and upgrade marker | `0x0807E800`–`0x0807F000` |
| Charger settings | `0x0807F000`–`0x0807F800` |
| Factory and active calibration | `0x0807F800`–`0x08080000` |

The shared [application linker script](../linker/b6neo_app.ld) enforces the flash and SRAM bounds. The raw image starts at the stock application vector table, with the stock `0x2000EF58` initial stack pointer. The BIN spans the actual loadable image. It is not padded to the boundary of reserved flash. The game has no firmware flash erase or program routines and the save hooks neither store data nor claim persistence. An external programmer still controls which erase pages it touches. The [full flash map](flash-memory-map.md) documents the protected pages and the limits of the stock updater evidence.

## Power electronics during the game

The game uses a conditional hook in the shared reset handler. It installs the application vectors and parks the outputs with interrupts masked, before copying initialized data or clearing BSS. The game uses SysTick as its only application timer. Its fault handler reapplies the safe pin states and halts. Exit returns to the game title. There is no game reset or bootloader jump command.

| Signal | State in game | Source of polarity or decision |
| --- | --- | --- |
| PB5 power-stage enable | Push-pull low | Active high in the charger shutdown and control code. |
| PA8, PA9, PB13, PB14 power PWM | Push-pull low. TIM1 held in reset and clock gated. | Matches the charger firmware's physical output simulation park. TIM1 alternate functions are removed. |
| PC4, PC5, PB0, PB1, PB2, PB10 balance discharge | Push-pull low | All six discharge outputs are active high. |
| PB4 input-path control | Push-pull high | Matches the stock DC overvoltage path. The downstream circuit and behavior on different supplies are electrically unverified. |
| PB7 fan and PA0 buzzer | Push-pull low | Both are unused by the game. |
| PB6 display backlight | GPIO low during startup, on after panel initialization | The backlight uses a constant GPIO level during gameplay. TIM4 stays disabled. |
| USB data and USB-PD I²C pins | Floating MCU inputs | The game does not initialize USB, talk to the PD controller, or request an elevated contract. A contract independently negotiated by the hardware or inherited from the bootloader is outside the game's control. |

The existing [board map](../inc/b6neo_hardware.h) identifies MCU pins. It cannot establish the gate-driver outputs, the voltages at power connectors, or GPIO levels before the bootloader hands control to the application. Those conditions need independent hardware verification. The clock follows the existing 72 MHz application configuration with an 8 MHz internal-clock fallback. The game reloads an inherited watchdog without starting one. [STM32F1 reference manual](https://www.st.com/resource/en/reference_manual/rm0008-.pdf)

## Controls and gameplay

| Input | Gameplay |
| --- | --- |
| Hold Up or Down | Move forward or backward. |
| Hold Enter | Turn. Each new press alternates left and right. |
| While holding one movement button, press the other | Jump once while continuing in the direction of the first button. |
| Short Up | Interact with a door ahead. Original automatic door behavior and keycard restrictions still apply. |
| Two quick Up taps | Each tap can last up to 200 ms, with up to 350 ms from the first release to the second press. Fires once at the nearest barrel in your aim if the weapon is ready and can reach it. |
| Three short Down taps | Cycle available weapons. |
| Hold all three for three seconds | Open the menu. Release all buttons before navigating. |

In menus, Up and Down navigate, short Enter confirms, and long Enter goes back from a secondary screen. On Play, long Enter opens the level selector. All ten levels are available from launch. The Map page supports long Enter to return. The sound and persistent-load entries are hidden.

The dedicated input layer debounces buttons, tracks press/release timing, and gives the menu chord priority over jumping, movement, and taps. SysTick samples the switches every millisecond, including during rendering and LCD transfers. Each simulation step consumes a stable virtual input snapshot. A short tap or chord produces one action even when the engine reads keys repeatedly.

Automatic fire uses the engine's normal weapon path. It looks for the nearest eligible live enemy inside a configurable ±5° cone, checks weapon reach and the 3D floor, ceiling and door geometry, and uses the original vertical aim calculation for the selected target. The default search limit is 12 map tiles. Target checks run when the weapon can fire. The stock cooldown, recoil, and projectile behavior still apply. Fire is suppressed outside gameplay and while the three-button menu chord is held.

The engine changes also add a short-Up interaction request for a door ahead, preserve the original access checks, and queue a weapon change if the previous shot is still cooling down. The infinite-ammo mode starts with a usable machine gun. The player can still acquire other weapon classes. The changes are in [game.h](../sfg/game.h) and [settings.h](../sfg/settings.h).

## Display, performance, and verification

The original 256-entry RGB565 lookup table lives in flash. The indexed framebuffer uses 20,480 bytes at native resolution or 5,120 bytes with scaling. The board uses an 8-bit 8080-style parallel GPIO bus. The port converts and sends each pixel directly with no RGB565 framebuffer, line buffer, SPI transfer, or DMA allocation. It retains the charger driver's panel IDs, initialization settings, address windows and high-byte-first pixel order.

There are no hardware FPS measurements. With `SFG_SHOW_FPS=1`, the display counts completed LCD frames. `b6neo_frame_stats` exposes the most recent and maximum render and transfer time in milliseconds. Evaluate the 12 displayed FPS target in representative gameplay. The 25 Hz game simulation and the displayed frame rate are separate. An HSI fallback is expected to render more slowly.

### GCC 10.3.1 build results

| Memory, in bytes | 160×128 default | 80×64 with FPS counter |
| --- | ---: | ---: |
| Flash image | 119,660 | 122,796 |
| Indexed framebuffer | 20,480 | 5,120 |
| LCD transfer buffers | 0 | 0 |
| Engine and raycaster state | 1,904 | 1,680 |
| Other statics and alignment | 80 | 112 |
| Initialized RAM copied from flash | 0 | 0 |
| Total static RAM | 22,464 | 6,912 |
| Reserved stack | 8,192 | 8,192 |
| Unallocated SRAM | 30,616 | 46,168 |

The linked game needs no heap. GCC's no-LTO stack reports show fixed frames up to 248 bytes, plus nested calls and bounded variable-length ray-hit arrays. The largest added targeting array is at most 26 hits at the default range, or 1,040 bytes on Cortex-M3. Allowing for the surrounding game and raycaster calls, a conservative source and compiler-report estimate is under 3 KiB in the default configuration. The 8 KiB reserve leaves margin. Actual peak stack usage has not been measured on hardware.

### Checks performed

- Clean rebuilds passed for the native image, scaled image with FPS enabled, continuous fire, disabled fire with stock health and ammo, and the no-LTO diagnostic image. The original charger GCC build also passed.
- The raw image validator accepted the vector table and address range. A deliberately oversized link was rejected, and an invalid scale produced a nonzero batch exit code. The default BIN covers `[0x0800C000, 0x0802936C)`. ELF inspection found no charger, LVGL, USB middleware, heap allocator, or flash programming code.
- Host tests exercised menu and level selection, both jump directions, turning, tap and chord timing, targeting with walls and dead or off-axis enemies, the normal ammo and cooldown path, and the absence of save writes. The title and all ten level openings rendered into the indexed framebuffer at both resolutions on the host.
- Source comparison matched both LCD control sequences to the charger driver. Hardware testing is still needed for the GPIO and gate-driver states during handoff, PB4 behavior, LCD timing and orientation, physical buttons, stack watermark, and measured FPS.

The reusable host checks can run separately from the firmware build.

```powershell
clang -std=c11 -O2 -Isfg sfg/tests/input_test.c sfg/b6neo_input.c -fuse-ld=lld -o build/sfg-input-test.exe
.\build\sfg-input-test.exe
clang -std=c11 -O2 -Isfg sfg/tests/engine_test.c -fuse-ld=lld -o build/sfg-engine-test.exe
.\build\sfg-engine-test.exe
```

The main port files are [main_b6neo.c](../sfg/main_b6neo.c), [port_b6neo.c](../sfg/port_b6neo.c), and [port_b6neo.h](../sfg/port_b6neo.h), with the separate [button layer](../sfg/b6neo_input.c). [The build](../sfg/Makefile) reuses the shared startup assembly, application linker, CMSIS headers and board pin definitions. There has been no flashing or hardware testing as part of the port.
