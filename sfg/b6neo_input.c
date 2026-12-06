/* Decode the three B6neo switches into held inputs and one-shot game actions. */

#include "b6neo_input.h"

#include <stdbool.h>

enum
{
    BUTTON_UP_INDEX,
    BUTTON_ENTER_INDEX,
    BUTTON_DOWN_INDEX,
    BUTTON_COUNT,
    MOVEMENT_BUTTONS = B6NEO_BUTTON_UP | B6NEO_BUTTON_DOWN,
    ALL_BUTTONS      = MOVEMENT_BUTTONS | B6NEO_BUTTON_ENTER,
    TURN_ACTIONS     = B6NEO_ACTION_TURN_LEFT | B6NEO_ACTION_TURN_RIGHT,
    MENU_NAVIGATION  = B6NEO_ACTION_MENU_UP | B6NEO_ACTION_MENU_DOWN,
    ONE_SHOT_ACTIONS = B6NEO_ACTION_JUMP | B6NEO_ACTION_INTERACT | B6NEO_ACTION_NEXT_WEAPON | B6NEO_ACTION_MENU |
                       B6NEO_ACTION_MENU_CONFIRM | B6NEO_ACTION_MENU_BACK | B6NEO_ACTION_SHOOT_BARREL,
};

typedef struct
{
    uint32_t           changed_at[BUTTON_COUNT];
    uint32_t           pressed_at[BUTTON_COUNT];
    uint32_t           last_down_tap;
    uint32_t           last_up_tap;
    uint32_t           menu_chord_started;
    uint32_t           snapshot_turn_hold_ms;
    uint16_t           held_actions;
    uint16_t           pending_actions;
    uint16_t           snapshot;
    uint16_t           turn_direction;
    uint16_t           jump_direction;
    uint16_t           pending_jump_direction;
    uint8_t            raw;
    uint8_t            debounced;
    uint8_t            consumed_buttons;
    uint8_t            down_taps;
    b6neo_input_mode_t mode;
    bool               menu_chord;
    bool               wait_for_release;
    bool               turn_right_next;
    bool               up_tap_pending;
} input_state_t;

static input_state_t state;

static void     sample_buttons(uint32_t now, uint8_t raw);
static void     handle_playing_buttons(uint32_t now, uint8_t pressed, uint8_t released);
static void     handle_menu_buttons(uint32_t now, uint8_t pressed, uint8_t released);
static void     handle_down_taps(uint32_t now, uint8_t pressed, uint8_t released);
static void     handle_up_taps(uint8_t pressed, uint8_t released);
static uint16_t jump_travel_direction(uint32_t now, uint8_t pressed);
static bool     released_as_tap(unsigned index, uint8_t released);

void b6neo_input_poll(uint32_t now, uint8_t raw_buttons, b6neo_input_mode_t mode)
{
    const uint8_t previous = state.debounced;
    sample_buttons(now, raw_buttons & ALL_BUTTONS);
    const uint8_t pressed  = state.debounced & ~previous;
    const uint8_t released = previous & ~state.debounced;

    state.held_actions = 0;
    if (mode != state.mode)
    {
        state.mode             = mode;
        state.pending_actions  = 0;
        state.consumed_buttons = 0;
        state.down_taps        = 0;
        state.up_tap_pending   = false;
        state.menu_chord       = false;
        state.wait_for_release = true;
    }
    if (state.wait_for_release)
    {
        state.wait_for_release = (state.raw | state.debounced) != 0;
        if (!state.wait_for_release)
        {
            state.consumed_buttons = 0;
        }
        state.held_actions = B6NEO_ACTION_SUPPRESS_AUTOFIRE;
        return;
    }

    if (mode == B6NEO_INPUT_PLAYING)
    {
        handle_playing_buttons(now, pressed, released);
    }
    else if (mode == B6NEO_INPUT_MENU)
    {
        handle_menu_buttons(now, pressed, released);
    }
    state.consumed_buttons &= ~released;
}

uint16_t b6neo_input_update(uint32_t now, uint8_t raw_buttons, b6neo_input_mode_t mode)
{
    b6neo_input_poll(now, raw_buttons, mode);
    const uint16_t old_pulses = state.snapshot & ONE_SHOT_ACTIONS;
    /* Leave a low simulation step between identical pulses so keyJustPressed sees a new edge. */
    uint16_t actions = state.pending_actions & ~old_pulses;
    if (state.held_actions & B6NEO_ACTION_SUPPRESS_AUTOFIRE)
    {
        actions &= B6NEO_ACTION_MENU;
    }
    state.pending_actions &= ~actions;
    state.snapshot = state.held_actions | actions;
    if (actions & B6NEO_ACTION_JUMP)
    {
        /* Keep the original movement direction even if the chord released between steps. */
        state.snapshot &= ~(B6NEO_ACTION_FORWARD | B6NEO_ACTION_BACKWARD);
        state.snapshot |= state.pending_jump_direction;
    }
    state.snapshot_turn_hold_ms = state.snapshot & TURN_ACTIONS ? now - state.pressed_at[BUTTON_ENTER_INDEX] : 0;
    return state.snapshot;
}

void b6neo_input_reset(void)
{
    state = (input_state_t){0};
}

uint16_t b6neo_input_actions(void)
{
    return state.snapshot;
}

uint32_t b6neo_input_turn_hold_ms(void)
{
    return state.snapshot_turn_hold_ms;
}

static void handle_playing_buttons(uint32_t now, uint8_t pressed, uint8_t released)
{
    if (state.debounced == ALL_BUTTONS)
    {
        if (!state.menu_chord)
        {
            state.menu_chord         = true;
            state.menu_chord_started = now;
            state.pending_actions    = 0;
            state.down_taps          = 0;
            state.up_tap_pending     = false;
        }
        if (state.raw == ALL_BUTTONS && now - state.menu_chord_started >= B6NEO_INPUT_MENU_CHORD_MS)
        {
            state.pending_actions  = B6NEO_ACTION_MENU;
            state.menu_chord       = false;
            state.wait_for_release = true;
        }
        state.held_actions = B6NEO_ACTION_SUPPRESS_AUTOFIRE;
        return;
    }
    if (state.menu_chord)
    {
        /* A cancelled all-button chord consumes its releases as well. */
        state.menu_chord       = false;
        state.wait_for_release = (state.raw | state.debounced) != 0;
        state.held_actions     = B6NEO_ACTION_SUPPRESS_AUTOFIRE;
        return;
    }
    const uint8_t movement = state.debounced & MOVEMENT_BUTTONS;
    if (movement == MOVEMENT_BUTTONS)
    {
        if (pressed & MOVEMENT_BUTTONS)
        {
            state.jump_direction = jump_travel_direction(now, pressed);
            state.consumed_buttons |= MOVEMENT_BUTTONS;
            state.down_taps = 0;
            state.up_tap_pending = false;
            state.pending_actions &= ~(B6NEO_ACTION_INTERACT | B6NEO_ACTION_NEXT_WEAPON | B6NEO_ACTION_SHOOT_BARREL);
            if (state.jump_direction != 0)
            {
                state.pending_jump_direction = state.jump_direction;
                state.pending_actions |= B6NEO_ACTION_JUMP;
            }
        }
        state.held_actions = state.jump_direction;
    }
    else if (movement == B6NEO_BUTTON_UP)
    {
        state.held_actions = B6NEO_ACTION_FORWARD;
    }
    else if (movement == B6NEO_BUTTON_DOWN)
    {
        state.held_actions = B6NEO_ACTION_BACKWARD;
    }

    if (pressed & B6NEO_BUTTON_ENTER)
    {
        state.turn_direction  = state.turn_right_next ? B6NEO_ACTION_TURN_RIGHT : B6NEO_ACTION_TURN_LEFT;
        state.turn_right_next = !state.turn_right_next;
    }
    if (state.debounced & B6NEO_BUTTON_ENTER)
    {
        state.held_actions |= state.turn_direction;
    }
    handle_up_taps(pressed, released);
    handle_down_taps(now, pressed, released);
    if (state.raw == ALL_BUTTONS)
    {
        /* Suppress immediately, but start the hold timer only after debouncing. */
        state.held_actions = B6NEO_ACTION_SUPPRESS_AUTOFIRE;
    }
}

static void handle_menu_buttons(uint32_t now, uint8_t pressed, uint8_t released)
{
    if (state.debounced & B6NEO_BUTTON_ENTER)
    {
        state.pending_actions &= ~MENU_NAVIGATION;
        if ((state.raw & B6NEO_BUTTON_ENTER) && !(state.consumed_buttons & B6NEO_BUTTON_ENTER) &&
            now - state.pressed_at[BUTTON_ENTER_INDEX] >= B6NEO_INPUT_MENU_BACK_MS)
        {
            state.pending_actions |= B6NEO_ACTION_MENU_BACK;
            state.consumed_buttons |= B6NEO_BUTTON_ENTER;
        }
        return;
    }
    if (released & B6NEO_BUTTON_ENTER)
    {
        if (!(state.consumed_buttons & B6NEO_BUTTON_ENTER))
        {
            const uint32_t press_ms = state.changed_at[BUTTON_ENTER_INDEX] - state.pressed_at[BUTTON_ENTER_INDEX];
            state.pending_actions |=
                press_ms < B6NEO_INPUT_MENU_BACK_MS ? B6NEO_ACTION_MENU_CONFIRM : B6NEO_ACTION_MENU_BACK;
        }
        return;
    }
    const uint8_t navigation = state.debounced & MOVEMENT_BUTTONS;
    if (navigation == B6NEO_BUTTON_UP || navigation == B6NEO_BUTTON_DOWN)
    {
        state.held_actions = navigation == B6NEO_BUTTON_UP ? B6NEO_ACTION_MENU_UP : B6NEO_ACTION_MENU_DOWN;
        if (pressed & navigation)
        {
            state.pending_actions = (state.pending_actions & ~MENU_NAVIGATION) | state.held_actions;
        }
    }
    else if (navigation == MOVEMENT_BUTTONS)
    {
        state.pending_actions &= ~MENU_NAVIGATION;
    }
}

static void handle_down_taps(uint32_t now, uint8_t pressed, uint8_t released)
{
    if ((pressed & (B6NEO_BUTTON_UP | B6NEO_BUTTON_ENTER)) ||
        (state.down_taps != 0 && !((state.debounced | state.raw) & B6NEO_BUTTON_DOWN) &&
         !(released & B6NEO_BUTTON_DOWN) && now - state.last_down_tap > B6NEO_INPUT_TAP_GAP_MS))
    {
        state.down_taps = 0;
    }
    if (released & B6NEO_BUTTON_DOWN)
    {
        if (!released_as_tap(BUTTON_DOWN_INDEX, released))
        {
            state.down_taps = 0;
            return;
        }
        if (state.pressed_at[BUTTON_DOWN_INDEX] - state.last_down_tap > B6NEO_INPUT_TAP_GAP_MS)
        {
            state.down_taps = 0;
        }
        state.last_down_tap = state.changed_at[BUTTON_DOWN_INDEX];
        if (++state.down_taps == 3)
        {
            state.pending_actions |= B6NEO_ACTION_NEXT_WEAPON;
            state.down_taps = 0;
        }
    }
}

static void handle_up_taps(uint8_t pressed, uint8_t released)
{
    if (pressed & (B6NEO_BUTTON_DOWN | B6NEO_BUTTON_ENTER))
    {
        state.up_tap_pending = false;
    }
    if (!(released & B6NEO_BUTTON_UP))
    {
        return;
    }
    if (!released_as_tap(BUTTON_UP_INDEX, released))
    {
        state.up_tap_pending = false;
        return;
    }
    if (state.up_tap_pending && state.pressed_at[BUTTON_UP_INDEX] - state.last_up_tap <= B6NEO_INPUT_UP_TAP_GAP_MS)
    {
        state.pending_actions = (state.pending_actions & ~B6NEO_ACTION_INTERACT) | B6NEO_ACTION_SHOOT_BARREL;
        state.up_tap_pending = false;
        return;
    }
    state.last_up_tap = state.changed_at[BUTTON_UP_INDEX];
    state.up_tap_pending = true;
    state.pending_actions |= B6NEO_ACTION_INTERACT;
}

static void sample_buttons(uint32_t now, uint8_t raw)
{
    const uint8_t changed = raw ^ state.raw;
    state.raw             = raw;
    for (unsigned index = 0; index < BUTTON_COUNT; ++index)
    {
        const uint8_t bit = 1u << index;
        if (changed & bit)
        {
            state.changed_at[index] = now;
        }
        if (((raw ^ state.debounced) & bit) && now - state.changed_at[index] >= B6NEO_INPUT_DEBOUNCE_MS)
        {
            state.debounced ^= bit;
            if (raw & bit)
            {
                state.pressed_at[index] = state.changed_at[index];
            }
        }
    }
}

static uint16_t jump_travel_direction(uint32_t now, uint8_t pressed)
{
    if (!(pressed & B6NEO_BUTTON_UP))
    {
        return B6NEO_ACTION_FORWARD;
    }
    if (!(pressed & B6NEO_BUTTON_DOWN))
    {
        return B6NEO_ACTION_BACKWARD;
    }
    const uint32_t up_held_ms   = now - state.pressed_at[BUTTON_UP_INDEX];
    const uint32_t down_held_ms = now - state.pressed_at[BUTTON_DOWN_INDEX];
    if (up_held_ms == down_held_ms)
    {
        return 0;
    }
    return up_held_ms > down_held_ms ? B6NEO_ACTION_FORWARD : B6NEO_ACTION_BACKWARD;
}

static bool released_as_tap(unsigned index, uint8_t released)
{
    const uint8_t bit = 1u << index;
    const uint32_t maximum_ms = index == BUTTON_UP_INDEX ? B6NEO_INPUT_UP_TAP_MS : B6NEO_INPUT_TAP_MS;
    return (released & ~state.consumed_buttons & bit) &&
           state.changed_at[index] - state.pressed_at[index] <= maximum_ms;
}
