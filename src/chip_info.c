/*
 * MCU identification and serial number.
 *
 * Read the device ID, revision, flash-size field, and unique ID once their register locations are confirmed
 * for the target. Keep MCU identity distinct from the board revision and charger model. Provide a stable
 * serial representation for the UI, diagnostics, and USB descriptors.
 */

#include "chip_info.h"
