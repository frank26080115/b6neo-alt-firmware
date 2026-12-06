#ifndef B6NEO_GAME_CONFIG_H
#define B6NEO_GAME_CONFIG_H

#ifndef B6NEO_SFG_SCALE
#define B6NEO_SFG_SCALE 1
#endif
#ifndef B6NEO_SFG_SHOW_FPS
#define B6NEO_SFG_SHOW_FPS 0
#endif

#if B6NEO_SFG_SCALE != 1 && B6NEO_SFG_SCALE != 2
#error The B6neo display scale must be 1 or 2.
#endif

#define SFG_SCREEN_RESOLUTION_X (160 / B6NEO_SFG_SCALE)
#define SFG_SCREEN_RESOLUTION_Y (128 / B6NEO_SFG_SCALE)
#define SFG_RESOLUTION_SCALEDOWN 1

/* Keep simulation at a fixed 40 ms per step. The frontend presents once per render. */
#define SFG_FPS 25
#define SFG_PLAYER_TURN_SPEED 135

/* Start with the Pokitto port's ray budget. Cast at native horizontal resolution. */
#define SFG_RAYCASTING_MAX_STEPS 20
#define SFG_RAYCASTING_MAX_HITS 5
#define SFG_DIMINISH_SPRITES 0
#define SFG_DITHERED_SHADOW 0

#define SFG_CAN_EXIT 1
#define SFG_EXIT_TO_TITLE 1
#define SFG_NO_PERSISTENCE_MENU 1
#define SFG_THREE_BUTTON_UI 1
#ifndef SFG_AUTO_FIRE_MODE
#define SFG_AUTO_FIRE_MODE 1
#endif
#ifndef SFG_AUTO_FIRE_AIM_DEGREES
#define SFG_AUTO_FIRE_AIM_DEGREES 5
#endif
#ifndef SFG_INFINITE_HEALTH
#define SFG_INFINITE_HEALTH 0
#endif
#ifndef SFG_INFINITE_AMMO
#define SFG_INFINITE_AMMO 0
#endif

#if SFG_AUTO_FIRE_MODE < 0 || SFG_AUTO_FIRE_MODE > 2
#error SFG_AUTO_FIRE_MODE must be 0 (off), 1 (targeted), or 2 (continuous).
#endif

#endif /* B6NEO_GAME_CONFIG_H */
