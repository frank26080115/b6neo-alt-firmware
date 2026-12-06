#ifndef SFG_B6NEO_INPUT_H
#define SFG_B6NEO_INPUT_H

#include <stdint.h>

#ifndef B6NEO_INPUT_DEBOUNCE_MS
#define B6NEO_INPUT_DEBOUNCE_MS 15u
#endif
#ifndef B6NEO_INPUT_TAP_MS
#define B6NEO_INPUT_TAP_MS 150u
#endif
#ifndef B6NEO_INPUT_TAP_GAP_MS
#define B6NEO_INPUT_TAP_GAP_MS 250u
#endif
#ifndef B6NEO_INPUT_UP_TAP_MS
#define B6NEO_INPUT_UP_TAP_MS 200u
#endif
#ifndef B6NEO_INPUT_UP_TAP_GAP_MS
#define B6NEO_INPUT_UP_TAP_GAP_MS 350u
#endif
#ifndef B6NEO_INPUT_MENU_CHORD_MS
#define B6NEO_INPUT_MENU_CHORD_MS 3000u
#endif
#ifndef B6NEO_INPUT_MENU_BACK_MS
#define B6NEO_INPUT_MENU_BACK_MS 650u
#endif

enum
{
    B6NEO_BUTTON_UP    = 1u << 0,
    B6NEO_BUTTON_ENTER = 1u << 1,
    B6NEO_BUTTON_DOWN  = 1u << 2,
};

typedef enum
{
    B6NEO_INPUT_INACTIVE,
    B6NEO_INPUT_PLAYING,
    B6NEO_INPUT_MENU,
} b6neo_input_mode_t;

enum
{
    B6NEO_ACTION_FORWARD           = 1u << 0,
    B6NEO_ACTION_BACKWARD          = 1u << 1,
    B6NEO_ACTION_TURN_LEFT         = 1u << 2,
    B6NEO_ACTION_TURN_RIGHT        = 1u << 3,
    B6NEO_ACTION_JUMP              = 1u << 4,
    B6NEO_ACTION_INTERACT          = 1u << 5,
    B6NEO_ACTION_NEXT_WEAPON       = 1u << 6,
    B6NEO_ACTION_MENU              = 1u << 7,
    B6NEO_ACTION_MENU_UP           = 1u << 8,
    B6NEO_ACTION_MENU_DOWN         = 1u << 9,
    B6NEO_ACTION_MENU_CONFIRM      = 1u << 10,
    B6NEO_ACTION_MENU_BACK         = 1u << 11,
    B6NEO_ACTION_SUPPRESS_AUTOFIRE = 1u << 12,
    B6NEO_ACTION_SHOOT_BARREL      = 1u << 13,
};

void b6neo_input_reset(void);

/* Poll physical switches as often as convenient, including between simulation steps. */
void b6neo_input_poll(uint32_t now, uint8_t raw_buttons, b6neo_input_mode_t mode);

/* Publish one stable snapshot and take queued actions once per simulation step. */
uint16_t b6neo_input_update(uint32_t now, uint8_t raw_buttons, b6neo_input_mode_t mode);
uint16_t b6neo_input_actions(void);
uint32_t b6neo_input_turn_hold_ms(void);

#endif
