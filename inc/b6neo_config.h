#ifndef B6NEO_CONFIG_H
#define B6NEO_CONFIG_H

/*
 * Build-time firmware options and defaults selected by the build.
 *
 * Persisted user settings belong to
 *
 * nvm_config.c. Map confirmed board revisions in b6neo_hardware.h.
 */

/* Shared UI color for headers, panels, menus and fault accents. Set to 0 for black. */
#define B6NEO_UI_BASE_RGB565 0 // 0x1187u

/* Smoke Stopper only. Set to 1 to try static 100% passthrough after PWM startup.
 * Leave at 0 for periodic gate-drive
 * refresh. Continuous high-side drive is unverified on this board. */
#ifndef B6NEO_SMOKE_STOPPER_STATIC_PWM
#define B6NEO_SMOKE_STOPPER_STATIC_PWM 1
#endif

#endif /* B6NEO_CONFIG_H */
