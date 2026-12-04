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
| 24–252 | `0x0800C000` | `0x0807E800` | 458 KiB | Application vector table, code, read-only data, and flash initializers for RAM. |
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

- The [linker script](../linker/b6neo_app.ld) allocates application flash only
  in pages 24–252. The vector table starts at `0x0800C000` and flash initializers
  for RAM count against the same window. The linker checks the boundaries and
  fails if the application exceeds that region.
- A raw `build/b6neo.bin` has no load address. A programmer must apply it at
  `0x0800C000`, fit within `0x72800` bytes (468,992 bytes), and erase only the
  application pages it needs. It must preserve pages 0–23 and 253–255 and
  avoid mass erase, even for a short image.
- The linker controls the image layout. The programmer or device-side updater
  controls what gets erased. The available stock file and the host-side
  Charger Master E code cannot establish the device-side bootloader's erase
  bounds. Those bounds need verification before using that updater.
- The copied stock write routines are present in the source for review.
  The USB CDC bring-up entry point has no path that calls them.

## Record writes

The stock halfword writer at `0x080236EC` saved only the lower 1 KiB before
erasing and rewriting a 2 KiB page. The port snapshots the full page so a
calibration write retains the neighboring record and reserved bytes. Each
calibration writer supplies 30 halfwords and verifies those bytes after the
write. The factory and active records share an erase page, so they provide
no independent recovery copy if erasing or rewriting that page is interrupted.

The stock multi-page path still advances the destination by the halfword count
as if it were a byte count. The current calibration writes fit in one page.
The stock factory writer requests 120 bytes, beyond the 60-byte record described
above. The System Upgrade request path still carries the stock 20-halfword
count from a 20-byte buffer.

The record addresses were checked against the corresponding literals in the
stock update image. The application base is also written to VTOR by
`firmware_main`. The copied routines are indexed in
[the annotated decompilation](../reverse-engineering/b6neo-v217-annotated.c)
by their `already copied` markers.
