#ifndef B6NEO_CONFIG_H
#define B6NEO_CONFIG_H

/*
 * Build-time firmware options and defaults selected by the build.
 *
 * Persisted user settings belong to
 * nvm_config.c. Map confirmed board revisions in b6neo_hardware.h.
 */

/* Shared UI color for headers, panels, menus and fault accents. Set to 0 for black. */
#define B6NEO_UI_BASE_RGB565 0 // 0x1187u

#endif /* B6NEO_CONFIG_H */
