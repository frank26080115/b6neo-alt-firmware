# B6neo flash memory map

The provisional STM32F103xE target has 512 KiB of main flash at
`[0x08000000, 0x08080000)` with 2 KiB (`0x800`-byte) erase pages. Page numbers
are zero-based and all end addresses below are exclusive. The v2.17 app uses
the same page stride and upper bound. The MCU marking and the contents of the
reserved pages still need confirmation from a device. [ST PM0075, table 4](https://www.st.com/resource/en/programming_manual/pm0075-stm32f10xxx-flash-memory-programming-stmicroelectronics.pdf#page=8)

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
- The copied routines are under `#if 0` while their dependencies and write
  behavior are reviewed. The application does not write the reserved records
  through these routines.

## Stock write behavior to review

- `write_internal_flash_halfwords` at `0x080236EC` snapshots `0x400` **bytes**
  before erasing a `0x800`-byte page and programming `0x400` **halfwords**.
  The upper half of the page can be rewritten from stale scratch data. That
  half includes the active calibration record. Its multi-page path also
  advances the destination by the halfword count as if it were a byte count.
- `write_factory_calibration_record` passes the 60-byte record size as a
  halfword count. `write_system_upgrade_request_record` passes 20 halfwords
  from a 20-byte buffer. The areas beyond the logical record sizes are reserved
  and any stray writes within them must not be treated as format fields.
- Any later record writer needs to preserve the full erase page, including
  neighboring records and unidentified bytes, and verify the result. The
  paired settings records and paired calibration records share erase pages,
  so the second record provides no independent copy if its page rewrite fails.

The record addresses were checked against the corresponding literals in the
stock update image. The application base is also written to VTOR by
`firmware_main`. The copied routines are indexed in
[the annotated decompilation](../reverse-engineering/b6neo-v217-annotated.c)
by their `already copied` markers.
