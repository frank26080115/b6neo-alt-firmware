# B6neo Anarch Game Firmware Port

## 1. Project objective

I have placed the game Anarch into the `sfg` directory. Port this game to the B6neo battery charger hardware as a standalone firmware application.

Anarch has been successfully ported to similarly constrained embedded platforms. Use the Gamebuino META and Pokitto ports as inspiration, particularly for display handling, memory usage, and engine configuration.

This is an entirely separate firmware application, not a feature running on top of the battery charging firmware. There is no battery charging capability while running this game.

The objective is to make a reasonably playable first-person shooter using the existing hardware, including its 160×128 LCD and three physical buttons.

The gameplay does not need to be faithful to the original game if modifications make it more enjoyable with the limited controls.

## 2. Hardware safety

This is fundamentally battery charging hardware being repurposed to run a video game. Electrical safety takes priority over all other requirements.

Study the existing charger firmware and its hardware initialization routines to determine which GPIO pins and peripherals control the power electronics.

Ensure the following:

- All power conversion circuitry remains disabled.
- All charging and discharging circuitry remains disabled.
- All MOSFETs associated with battery power paths are held in their electrically safe states.
- PWM peripherals associated with power electronics are not initialized or started.
- Battery balancing circuitry remains disabled.
- USB-PD negotiation is not intentionally used to request elevated voltages unless required for basic operation and explicitly justified.
- Unused peripherals are not initialized unnecessarily.
- GPIO safety does not depend on the game engine running correctly.
- Safe GPIO initialization happens as early as practical during startup, before display initialization and before entering the game engine.
- Consider the GPIO states inherited from the bootloader, as well as reset-default states.
- Error handlers and intentional software resets must not activate any power circuitry.

Do not blindly initialize every GPIO as a low output. Determine the correct inactive polarity of each relevant signal from the existing firmware and hardware information.

Do not reuse the charger firmware's complete initialization routine if it has side effects involving power conversion.

Document the safety-critical GPIO pins, their required states, and the rationale for each state.

Do not perform any automatic flashing or hardware testing that could activate the power circuitry. If a hardware safety condition cannot be established from the available information, flag it explicitly.

## 3. Flash layout and memory protection

Use the existing project's linker configuration and flash layout as a reference.

The game should be an alternative application firmware compatible with the existing bootloader.

Requirements:

- Preserve the existing application entry point and bootloader interface.
- Configure the vector table appropriately.
- Never overwrite the bootloader.
- Never overwrite factory calibration data.
- Never overwrite any reserved device-specific configuration.
- Prefer to avoid the charger firmware's NVM storage region entirely, so that the original charging firmware can subsequently be restored without losing its settings.
- Do not implement flash erase or write operations in the game firmware.
- Do not implement persistent game saves.

Determine the actual flash addresses and reserved regions from the existing project rather than assuming a generic STM32F103 memory layout.

Enforce the application flash boundaries through the linker script. The build must fail if the application exceeds its permitted flash region.

Ensure the generated firmware binaries do not contain padding or other data that would cause a normal firmware installation to overwrite protected regions.

## 4. Build system and source organization

Make sure `build-sfg.bat` performs the complete build of the game firmware.

The game must build independently of the charger firmware.

Use the following files for the primary platform implementation:

- `sfg\main_b6neo.c`
- `sfg\port_b6neo.c`
- `sfg\port_b6neo.h`

Additional files are acceptable where they serve a clear purpose, such as configuration, button processing, display handling, or gameplay modifications.

Try to reuse the existing:

- Linker directory
- External libraries directory
- CMSIS and MCU support files
- Startup code, where appropriate
- LCD driver
- Button GPIO definitions
- Existing compiler toolchain

If needed, use `tools` for additional build scripts or asset conversion utilities.

Avoid importing LVGL or unrelated charger functionality into the game firmware.

Keep modifications to upstream Anarch source code reasonably localized. Prefer configuration options, frontend implementations, and small, well-documented engine changes over extensive restructuring.

The build should produce:

- ELF file
- BIN file
- Linker map
- Flash and RAM usage summary

Build from a clean state when requested. Do not rely on artifacts generated by building the charging firmware first.

Compiler errors and linker errors must cause `build-sfg.bat` to return a nonzero exit code.

## 5. Display and rendering

The physical LCD resolution is 160×128 pixels with RGB565 output.

Anarch internally uses an 8-bit indexed color palette. Preserve the original Anarch palette instead of reducing it to RGB332.

Start with the following configuration:

- Game rendering resolution: 160×128
- Framebuffer: 8-bit indexed
- LCD output: RGB565
- Target minimum frame rate: 12 FPS
- Preferred frame rate: 20 FPS or higher, if practical

Use Anarch's existing RGB565 palette or generate an equivalent 256-entry lookup table stored in flash.

The game should render into an indexed framebuffer. Convert indexed pixels to RGB565 during LCD output.

Avoid allocating a second full-screen RGB565 framebuffer.

Prefer line buffers, small strip buffers, or an equivalent low-memory transfer mechanism. Use DMA if the existing LCD driver and hardware support it reliably.

Investigate whether palette conversion and SPI transmission can overlap using double-buffered line or strip buffers.

Correctly handle:

- LCD orientation
- RGB/BGR ordering
- RGB565 byte order
- Address window configuration
- Display refresh timing
- DMA completion, if applicable

If native-resolution performance is insufficient, support a compile-time fallback to 80×64 rendering with 2× nearest-neighbor scaling during LCD transmission.

Do not immediately downgrade the resolution merely because another port uses a lower resolution. Establish actual memory usage and performance first.

Provide a simple build-time configuration option to select the rendering resolution.

## 6. Flash and RAM optimization

The available application flash space is approximately 458 KB, subject to verification of the actual linker boundaries.

Anarch has compiled to under 300 KB on similar platforms. Use this as a desirable target, not an absolute requirement.

Keep immutable assets in flash, including:

- Maps
- Textures
- Sprites
- Color palettes
- Font data
- Constant lookup tables

Do not copy these assets into RAM during initialization.

Remove or compile out unused functionality where practical, particularly audio and music assets.

Use appropriate embedded compiler optimization settings, section garbage collection, and link-time optimization if they are compatible with the existing toolchain.

Avoid unnecessary floating-point arithmetic in frequently executed rendering and gameplay code.

Do not introduce large stack allocations without investigating their impact.

Analyze the linker map and report the RAM usage breakdown, including:

- Framebuffer
- LCD transfer buffers
- Anarch engine state
- Other static and global variables
- Initialized data copied into RAM
- Heap requirements, if any
- Reserved stack space

Use compiler stack-usage reports where available.

Prefer static allocation for predictable memory usage.

The final build must retain a reasonable stack margin rather than merely fitting within the nominal 64 KiB SRAM capacity.

## 7. Physical button handling

The hardware has three buttons:

- Up
- Enter
- Down

Implement a dedicated button-processing layer that converts physical button states and gestures into Anarch virtual inputs.

Do not scatter physical GPIO checks throughout the game engine.

Use debounced button states, rising and falling edges, press durations, and timestamps.

Suggested initial timing constants:

| Parameter | Initial value |
|---|---:|
| Button debounce | 15 ms |
| Maximum short-tap duration | 150 ms |
| Maximum interval between successive taps | 250 ms |
| Menu entry chord hold duration | 3000 ms |

Keep these values configurable.

Use nonblocking timing based on a monotonic millisecond counter.

Do not assume that the engine queries each virtual key exactly once per frame. Querying a virtual input must not inadvertently consume its state or change the button gesture state machine.

Generate one-shot actions in a manner compatible with the engine's input sampling and simulation update cadence.

## 8. Gameplay movement controls

During normal gameplay:

| Physical input | Action |
|---|---|
| Up held | Move forward |
| Down held | Move backward |
| Enter held | Turn in the current selected direction |
| Up held, then Down pressed | Jump forward |
| Down held, then Up pressed | Jump backward |
| Short Up tap | Request interaction |
| Three quick Down taps | Cycle weapon |
| All three buttons held for 3 seconds | Open menu |

### Turning

Every new press of Enter alternates the direction of rotation between left and right.

The direction remains constant for the entire duration of that particular Enter press.

For example:

- First press: turn left
- Release
- Second press: turn right
- Release
- Third press: turn left

Do not alternate direction continuously while Enter is held.

Allow movement and turning simultaneously.

Consider making the turn rate start relatively slowly and increase with hold duration. This may improve aiming precision while retaining the ability to turn around quickly.

Make turning sensitivity and any acceleration parameters configurable.

### Jumping

When Up is already held and Down is newly pressed:

- Preserve forward movement.
- Suppress backward movement.
- Trigger a jump.

When Down is already held and Up is newly pressed:

- Preserve backward movement.
- Suppress forward movement.
- Trigger a jump.

The first button pressed determines the intended horizontal direction.

A jump chord must trigger only one jump per deliberate gesture. Holding both buttons should not necessarily result in continuous jumping.

Suppress unrelated short-tap and weapon-cycle gestures when buttons participate in a jump chord.

Investigate Anarch's existing jump input handling and use its dedicated virtual jump key if available.

Do not replace the original jumping physics unless necessary.

### Interaction

A short Up press followed by release should request interaction.

Inspect the existing Anarch source to determine how doors, switches, elevators, level exits, and item pickups are actually activated.

Do not assume there is a dedicated interaction key if the engine does not provide one.

Preserve automatic proximity-based item collection where it already exists.

If additional interaction logic is required, make a small engine modification that allows a short Up tap to request a context-sensitive interaction with an object directly in front of the player.

Retain original keycard requirements, progression rules, and interaction distance restrictions.

If doors already open automatically under appropriate conditions, do not unnecessarily replace that behavior.

### Weapon cycling

Three consecutive short Down taps should cycle to the next available weapon.

A long Down press is ordinary backward movement and must not count as a tap.

Reset the tap sequence if the allowed interval between taps expires.

Reset the sequence after successfully cycling the weapon.

Button presses consumed by jumping or menu gestures must not count toward weapon cycling.

It is acceptable for the player to move backward slightly during the three taps. Avoid delaying ordinary movement while waiting to determine whether a triple tap is occurring.

## 9. Input gesture precedence

Multiple physical button combinations can otherwise trigger conflicting actions.

Use the following precedence, from highest to lowest:

1. All-three-button menu gesture.
2. Forward or backward jump chord.
3. Ordinary movement and turning.
4. Completed short-tap interaction gesture.
5. Completed triple-tap weapon gesture.

When all three buttons are held, suppress movement, turning, jumping, weapon cycling, interaction, and automatic firing while waiting for the menu gesture to complete.

Once the three-second hold has completed, generate exactly one menu request.

Require release of the physical buttons before allowing further menu navigation or selection.

Avoid accidental interaction or weapon switching when releasing buttons after a chord.

Menu entry, jump, interaction, and weapon cycling should be deliberate one-shot events, not repeatedly triggered every simulation frame.

## 10. Automatic firing

There is no dedicated fire button.

Implement automatic firing during gameplay.

The preferred behavior is similar to a triggerbot: the weapon fires when an enemy is reasonably aligned with the player's current firing direction and there is a clear path to the enemy.

Do not automatically rotate the player toward enemies.

Investigate and reuse the relevant existing engine functionality, including:

- `SFG_spriteIsVisible`
- `SFG_getMonsterWorldPosition`
- `SFG_autoaimVertically`
- Existing aiming and raycasting functions
- Existing projectile collision and weapon cooldown logic

Verify the actual semantics of these functions before using them.

Visibility alone is not sufficient. An enemy being visible at the edge of the screen should not necessarily cause the player to fire at a wall directly ahead.

The automatic firing decision should consider:

- Whether the target is alive
- Whether the target is hostile
- Whether the target is within an appropriate horizontal aiming tolerance
- Whether the target is obstructed by a wall or other relevant geometry
- Whether the current weapon can reasonably hit the target
- Whether the game is in an active gameplay state

Start with a relatively generous horizontal aiming tolerance, approximately ±5 degrees, or an equivalent tolerance expressed in the engine's native angle units.

Make this tolerance configurable.

Prefer the nearest suitable target when multiple enemies qualify.

Preserve Anarch's existing vertical autoaim behavior rather than adding a separate vertical aiming system.

Preserve the original weapon fire rates, recoil, cooldowns, projectile behavior, and animations.

Do not directly spawn projectiles to bypass the original weapon logic.

When possible, implement automatic firing by providing the appropriate virtual fire input.

Avoid introducing a computationally expensive additional raycasting pass for every enemy on every rendered frame. Reuse existing visibility or aiming information where practical.

It should be possible to select between these modes at compile time:

- Automatic target-based firing (default)
- Continuous firing (simple fallback)
- Automatic firing disabled (debugging)

Automatic firing must be disabled in menus, loading screens, map screens, and other non-gameplay states.

This is particularly important because the fire input is also used for menu confirmation.

## 11. Simplified gameplay

Because of the limited physical controls, implement the following gameplay accommodations:

- Infinite player health
- Infinite ammunition
- No need to collect ammunition to continue fighting
- No need to collect health items to survive

Make these accommodations compile-time options, enabled by default.

Do not modify enemy health, weapon damage, or enemy AI merely to implement infinite player health.

Preserve enemy attacks, enemy death animations, level progression, keys, doors, and other gameplay mechanics.

Consider disabling player damage screen flashing and excessive damage-induced knockback in infinite-health mode, as they may otherwise interfere with navigation.

Do not remove the ability to acquire new weapons.

Preserve the original game's weapon variety.

## 12. Menu handling

Holding all three physical buttons for three seconds should bring up the existing Anarch menu during gameplay.

While the menu is active:

| Physical button | Action |
|---|---|
| Up | Previous menu entry |
| Down | Next menu entry |
| Enter | Confirm selection |

Use the existing Anarch virtual inputs for menu navigation.

Disable all gameplay gestures and automatic firing while the menu is active.

Inspect how the engine handles secondary menu screens, including the overhead map and level selection.

Ensure that the player can exit these screens and return to the main menu without requiring a fourth physical button.

If necessary, use a long Enter press or another deliberate gesture as the cancel/back action in these secondary screens.

Do not allow a held button from gameplay to immediately select a menu entry when the menu first opens.

Retain the existing Continue, Map, Play, and Exit functionality where practical.

Remove, disable, or harmlessly stub menu options that depend on functionality this port does not implement.

Define what Exit does on this bare-metal platform. Prefer a return to the game's title screen or a safe software reset rather than returning from `main()`.

Do not automatically jump into the charger firmware or bootloader unless the existing bootloader interface explicitly supports doing so safely.

## 13. Sound and persistence

Do not implement sound or music.

Implement the required audio platform functions as harmless stubs.

Where supported by the engine configuration, compile out sound and music data to conserve flash.

Do not implement persistent game saving or loading.

I understand that Anarch may unlock all ten levels when persistent storage is unavailable. Verify this behavior against the supplied version of the engine.

All ten levels should be selectable from the beginning, regardless of whether additional modifications are necessary to achieve that behavior.

Do not simulate save success if the platform does not actually save anything.

Do not write to charger NVM, factory calibration memory, or internal flash for game progress.

## 14. Timing and performance

Use a monotonic millisecond time source for Anarch's platform timing functions.

Preserve the engine's intended simulation timing and movement speed. The player should not move faster or slower merely because the rendering frame rate changes.

Use existing engine timing mechanisms rather than introducing an incompatible game loop.

Provide an optional, compile-time-enabled FPS counter or performance overlay.

If hardware measurements are not possible, document the instrumentation needed and distinguish estimates from measured performance.

If performance is insufficient, investigate the bottleneck before optimizing.

Suggested optimization order:

1. Compiler optimization settings.
2. Per-pixel function overhead.
3. Framebuffer access efficiency.
4. Palette conversion efficiency.
5. LCD transfer efficiency.
6. Avoidable engine features and computations.
7. Rendering resolution reduction.

Avoid sacrificing image quality or removing major game features before establishing that doing so is necessary.

The target is a minimum of 12 displayed FPS during representative gameplay, not merely in an empty room or static menu.

## 15. Acceptance criteria

The implementation is considered successful when:

- `build-sfg.bat` builds the game independently.
- The generated firmware fits within its permitted application flash region.
- The bootloader, factory calibration, and charger NVM regions are preserved.
- Safety-critical outputs are initialized to their verified inactive states.
- No charging, balancing, or discharging functionality is active.
- Anarch renders correctly on the 160×128 LCD.
- Native-resolution rendering or the configured fallback works correctly.
- Actual or instrumented performance can be evaluated against the 12 FPS target.
- SRAM usage includes sufficient stack headroom.
- All three physical buttons function according to the specified control scheme.
- Forward and backward jumping work.
- Weapon cycling works.
- Doors, pickups, and level progression remain functional.
- Automatic firing behaves sensibly.
- Infinite health and ammunition work when enabled.
- The menu can be opened, navigated, and exited.
- All ten levels are selectable.
- No persistent flash writes are performed.
- No audio hardware is required.

## 16. Final deliverables

In addition to the implementation, provide a concise technical summary containing:

- Files created and modified
- Build instructions
- Flash layout and protected regions
- Safety-critical GPIO configuration
- Actual compiled flash usage
- Actual static RAM usage
- Estimated or measured stack usage
- Performance measurements, if available
- Description of the button state machine
- Description of the automatic firing algorithm
- List of modifications to the original Anarch engine
- Known limitations and unverified hardware behavior
- Configuration options available for future tuning

Explicitly distinguish what has been verified through compilation, source inspection, automated tests, and actual hardware testing.

Do not claim successful hardware operation or measured frame rates if those have not actually been tested.
