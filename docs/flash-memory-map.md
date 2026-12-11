# B6neo flash memory map

The CKS32F103RET6 identified in the [teardown](reverse-engineering-notes.md)
has 512 KiB of main flash at
`[0x08000000, 0x08080000)` with 2 KiB (`0x800`-byte) erase pages. Page numbers
are zero-based and all end addresses below are exclusive. The v2.17 app uses
the same page stride and upper bound. The contents of the reserved pages
still need confirmation from a device.
[CKS family datasheet](https://datasheet.lcsc.com/lcsc/2209301801_CKS-CKS32F103RCT6_C5185727.pdf)

## Erase-page layout

| Pages | Start | End | Size | Use |
| --- | --- | --- | ---: | --- |
| 0–23 | `0x08000000` | `0x0800C000` | 48 KiB | Reserved for the SkyRC bootloader and any data in its region. |
| 24–251 | `0x0800C000` | `0x0807E000` | 456 KiB | Application vector table, code, read-only data, and flash initializers for RAM. |
| 252 | `0x0807E000` | `0x0807E800` | 2 KiB | Calibration backup added by this firmware. Preserve the entire page when flashing. |
| 253 | `0x0807E800` | `0x0807F000` | 2 KiB | Model identity and System Upgrade request. Preserve the entire page. |
| 254 | `0x0807F000` | `0x0807F800` | 2 KiB | Primary and secondary settings on the same page. Preserve the entire page. |
| 255 | `0x0807F800` | `0x08080000` | 2 KiB | Factory and active calibration on the same page. Preserve the entire page. |

The 347,404-byte stock v2.17 update image occupies
`[0x0800C000, 0x08060D0C)` when loaded at the address used by its vector
table. It provides no device contents for the bootloader or persistence
pages. The rest of the linkable application window is unverified on hardware.

## Factory application splash

The factory application from the SWD dump contains the “Charge in Style,
Mighty!” splash. Its 160 × 128 pixels are stored as 40,960 bytes of
little-endian RGB565 at `[0x0804E814, 0x08058814)`. The draw routine at
`0x08021A58` loads the LVGL image descriptor. These addresses apply to the
factory dump.

| Boundary page | Start | End | Contents |
| --- | --- | --- | --- |
| First | `0x0804E800` | `0x0804E814` | 20 bytes of other application data before the pixels. |
| Last | `0x08058800` | `0x08058814` | Final 20 bytes of pixels. |
| Last | `0x08058814` | `0x08058820` | 12-byte LVGL image descriptor. |
| Last | `0x08058820` | `0x08059000` | Other application data, including RGB565 color values, flash pointers, and localized menu strings. |

A same-size bitmap replacement can reuse the descriptor. Preserve the
20 non-image bytes on the first page and all 2,028 non-image bytes on the
last page when erasing and rewriting those pages.

## Stock records

| Page | Record start | Logical bytes | Evidence from v2.17 |
| --- | --- | ---: | --- |
| 253 | `0x0807E800` | 20 | `initialize_flash_identity_record` reads and may rewrite 20 bytes. The ordinary header is `FF FF` and the upgrade request writes `55 AA`. Both use a 16-byte identity template from `0x0804070A` after the header. The startup routine retains the two trailing bytes from its read. |
| 254 | `0x0807F000` | 138 (`0x8A`) | `load_and_validate_settings` passes `0x89` bytes to the halfword reader, which rounds up. `write_settings_records` writes `0x45` halfwords. The primary comparison checks the first 137 bytes. |
| 254 | `0x0807F200` | 36 (`0x24`) | The secondary read passes `0x23` bytes and the write uses `0x12` halfwords. The secondary comparison checks the first 35 bytes. |
| 255 | `0x0807F800` | 60 (`0x3C`) | `load_factory_calibration_table` reads 14 little-endian binary32 coefficients and a binary32 check value. The stock writer requests 120 bytes. |
| 255 | `0x0807FC00` | 60 (`0x3C`) | `load_calibration_table` reads the same format. `write_active_calibration_record` writes `0x1E` halfwords. |

The calibration check value is the sequential binary32 sum of the 14 coefficients,
plus the binary64 constant `8.888888`, rounded back to binary32. The loaders also
check for erased bytes and use the built-in coefficients at `0x08040818` if
validation fails. Stock reads and writes identify record locations but leave the
contents of the surrounding bytes unverified. Preserve those bytes as part of
their pages.

## Image and erase boundaries

- The [GCC linker script](../linker/b6neo_app.ld) and
  [Keil scatter file](../linker/b6neo_app.sct) allocate application flash only
  in pages 24–251. The vector table starts at `0x0800C000` and flash initializers
  for RAM count against the same window. The linker checks the boundaries and
  fails if the application exceeds that region.
- A raw `build/b6neo.bin` has no load address. A programmer must apply it at
  `0x0800C000`, fit within `0x72000` bytes (466,944 bytes), and erase only the
  application pages it needs. It must preserve pages 0–23 and 252–255 and
  avoid mass erase, even for a short image.
- The linker controls the image layout. The programmer or device-side updater
  controls what gets erased. The available stock file and the host-side
  Charger Master E code cannot establish the device-side bootloader's erase
  bounds. Those bounds need verification before using that updater.
- The running application can update settings, calibration and the System
  Upgrade record in the persistent pages.

## Record writes

The stock halfword writer at `0x080236EC` saved only the lower 1 KiB before
erasing and rewriting a 2 KiB page. The port snapshots the full erase page
so writes preserve neighboring records and reserved bytes.

The application record writer accepts aligned writes that fit inside one of
pages 252–255. It rejects cross-page writes before unlocking flash. The System
Upgrade path writes ten halfwords, preserves the record's two trailing bytes,
and verifies the complete record before requesting a reset.

The record addresses were checked against the corresponding literals in the
stock update image. The application base is also written to VTOR by
`firmware_main`. The copied routines are indexed in
[the annotated decompilation](../reverse-engineering/b6neo-v217-annotated.c)
by their `already copied` markers.

## Calibration recovery added by this firmware

Page 252 holds the first 2,046 bytes of page 255 at matching offsets.
The final two bytes at `0x0807E7FE` hold a little-endian Fletcher-16 of those
2,046 bytes. On restore the final two bytes of page 255 are set to `00 00`,
matching the zero padding seen in the factory dump. The extra 60 bytes
following the factory record are preserved.

`service_boot_calibration_recovery` waits for both startup self-tests to pass,
idle outputs, and a measured input of at least 8 V within the normal DC
input range. It silently seeds an unusable backup when page 255 has usable
calibration. A usable backup repairs page 255 if both stock records there
are invalid. A backup containing both valid records also repairs a page
with only one valid record. A primary page with two valid records is left
alone whenever the backup is usable, even if their records differ. Successful
repair shows a locked notice and reboots after three seconds.
USB attach waits for the boot recovery decision. If recovery is still
waiting on its prerequisites one second after the startup screens close,
USB attaches and automatic recovery waits for the next boot.

`write_calibration_page` verifies the backup before erasing page 255.
It preserves a more complete existing backup for boot recovery.
Page 255 retains its stock per-record checksums. The writer verifies the rest
of the page before programming those checksums and verifies the entire page
afterward. If neither primary record is valid, normal output stays locked.
The calibration menu remains accessible from the idle dashboard by holding
all three buttons. The powered factory routine still requires its normal
fixture and safety checks.
If both primary records are invalid, voltage-only calibration cannot create
a valid record. Factory calibration must finish the baseline, all four
voltage points, and current capture before the firmware writes a checksum.

The stock USB updater's erase range has not been verified for page 252.
