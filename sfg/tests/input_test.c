/* Host-side input regression checks. A failed check returns its line number. */

#include "b6neo_input.h"

#define CHECK(expression)                                                                                              \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(expression))                                                                                             \
            return __LINE__;                                                                                           \
    } while (0)

enum
{
    ALL_BUTTONS = B6NEO_BUTTON_UP | B6NEO_BUTTON_ENTER | B6NEO_BUTTON_DOWN,
};

static uint16_t update(uint32_t now, uint8_t buttons, b6neo_input_mode_t mode)
{
    return b6neo_input_update(now, buttons, mode);
}

static void sample_switch(uint32_t now, uint8_t buttons, b6neo_input_mode_t mode)
{
    b6neo_input_poll(now, buttons, mode);
    b6neo_input_poll(now + B6NEO_INPUT_DEBOUNCE_MS, buttons, mode);
}

static void start(b6neo_input_mode_t mode)
{
    b6neo_input_reset();
    b6neo_input_poll(0, 0, mode);
}

int main(void)
{
    /* Bouncing input cannot move until it has been held for the debounce interval. */
    start(B6NEO_INPUT_PLAYING);
    b6neo_input_poll(2, B6NEO_BUTTON_UP, B6NEO_INPUT_PLAYING);
    b6neo_input_poll(4, 0, B6NEO_INPUT_PLAYING);
    b6neo_input_poll(6, B6NEO_BUTTON_UP, B6NEO_INPUT_PLAYING);
    CHECK(update(20, B6NEO_BUTTON_UP, B6NEO_INPUT_PLAYING) == 0);
    CHECK(update(21, B6NEO_BUTTON_UP, B6NEO_INPUT_PLAYING) == B6NEO_ACTION_FORWARD);
    sample_switch(70, 0, B6NEO_INPUT_PLAYING);
    CHECK(update(90, 0, B6NEO_INPUT_PLAYING) == B6NEO_ACTION_INTERACT);
    CHECK(b6neo_input_actions() == B6NEO_ACTION_INTERACT);
    CHECK(b6neo_input_actions() == B6NEO_ACTION_INTERACT);
    CHECK(update(100, 0, B6NEO_INPUT_PLAYING) == 0);

    /* Enter alternates only on new gameplay presses and can combine with travel. */
    sample_switch(110, B6NEO_BUTTON_UP | B6NEO_BUTTON_ENTER, B6NEO_INPUT_PLAYING);
    CHECK(update(145, B6NEO_BUTTON_UP | B6NEO_BUTTON_ENTER, B6NEO_INPUT_PLAYING) ==
          (B6NEO_ACTION_FORWARD | B6NEO_ACTION_TURN_LEFT));
    CHECK(b6neo_input_turn_hold_ms() == 35);
    CHECK(update(155, B6NEO_BUTTON_UP | B6NEO_BUTTON_ENTER, B6NEO_INPUT_PLAYING) ==
          (B6NEO_ACTION_FORWARD | B6NEO_ACTION_TURN_LEFT));
    sample_switch(270, B6NEO_BUTTON_UP, B6NEO_INPUT_PLAYING);
    sample_switch(290, B6NEO_BUTTON_UP | B6NEO_BUTTON_ENTER, B6NEO_INPUT_PLAYING);
    CHECK(update(320, B6NEO_BUTTON_UP | B6NEO_BUTTON_ENTER, B6NEO_INPUT_PLAYING) ==
          (B6NEO_ACTION_FORWARD | B6NEO_ACTION_TURN_RIGHT));

    /* Chords preserve the leading direction and never turn their releases into taps. */
    start(B6NEO_INPUT_PLAYING);
    const uint8_t movement = B6NEO_BUTTON_UP | B6NEO_BUTTON_DOWN;
    sample_switch(20, B6NEO_BUTTON_UP, B6NEO_INPUT_PLAYING);
    sample_switch(60, movement, B6NEO_INPUT_PLAYING);
    CHECK(update(80, movement, B6NEO_INPUT_PLAYING) == (B6NEO_ACTION_FORWARD | B6NEO_ACTION_JUMP));
    CHECK(update(85, movement, B6NEO_INPUT_PLAYING) == B6NEO_ACTION_FORWARD);
    sample_switch(100, 0, B6NEO_INPUT_PLAYING);
    CHECK(update(120, 0, B6NEO_INPUT_PLAYING) == 0);
    sample_switch(140, B6NEO_BUTTON_DOWN, B6NEO_INPUT_PLAYING);
    sample_switch(170, movement, B6NEO_INPUT_PLAYING);
    sample_switch(190, 0, B6NEO_INPUT_PLAYING);
    CHECK(update(215, 0, B6NEO_INPUT_PLAYING) == (B6NEO_ACTION_BACKWARD | B6NEO_ACTION_JUMP));
    CHECK(update(230, 0, B6NEO_INPUT_PLAYING) == 0);

    /* Slow taps, or a long ordinary Down hold, cannot complete a weapon cycle. */
    start(B6NEO_INPUT_PLAYING);
    for (unsigned tap = 0; tap < 4; ++tap)
    {
        const uint32_t pressed = 20 + tap * 100;
        sample_switch(pressed, B6NEO_BUTTON_DOWN, B6NEO_INPUT_PLAYING);
        CHECK(update(pressed + 20, B6NEO_BUTTON_DOWN, B6NEO_INPUT_PLAYING) == B6NEO_ACTION_BACKWARD);
        sample_switch(pressed + 45, 0, B6NEO_INPUT_PLAYING);
        CHECK(update(pressed + 65, 0, B6NEO_INPUT_PLAYING) == (tap == 2 ? B6NEO_ACTION_NEXT_WEAPON : 0));
    }
    sample_switch(420, B6NEO_BUTTON_DOWN, B6NEO_INPUT_PLAYING);
    sample_switch(620, 0, B6NEO_INPUT_PLAYING);
    CHECK(update(640, 0, B6NEO_INPUT_PLAYING) == 0);
    sample_switch(670, B6NEO_BUTTON_DOWN, B6NEO_INPUT_PLAYING);
    sample_switch(705, 0, B6NEO_INPUT_PLAYING);
    sample_switch(1010, B6NEO_BUTTON_DOWN, B6NEO_INPUT_PLAYING);
    sample_switch(1050, 0, B6NEO_INPUT_PLAYING);
    sample_switch(1100, B6NEO_BUTTON_DOWN, B6NEO_INPUT_PLAYING);
    sample_switch(1150, 0, B6NEO_INPUT_PLAYING);
    CHECK(update(1170, 0, B6NEO_INPUT_PLAYING) == 0);

    /* The all-button hold suppresses motion and fire, and it opens the menu once. */
    start(B6NEO_INPUT_PLAYING);
    CHECK(update(20, ALL_BUTTONS, B6NEO_INPUT_PLAYING) == B6NEO_ACTION_SUPPRESS_AUTOFIRE);
    CHECK(update(35, ALL_BUTTONS, B6NEO_INPUT_PLAYING) == B6NEO_ACTION_SUPPRESS_AUTOFIRE);
    CHECK(update(3034, ALL_BUTTONS, B6NEO_INPUT_PLAYING) == B6NEO_ACTION_SUPPRESS_AUTOFIRE);
    CHECK(update(3035, ALL_BUTTONS, B6NEO_INPUT_PLAYING) == (B6NEO_ACTION_SUPPRESS_AUTOFIRE | B6NEO_ACTION_MENU));
    CHECK(update(3075, ALL_BUTTONS, B6NEO_INPUT_PLAYING) == B6NEO_ACTION_SUPPRESS_AUTOFIRE);
    CHECK(update(3095, ALL_BUTTONS, B6NEO_INPUT_MENU) == B6NEO_ACTION_SUPPRESS_AUTOFIRE);
    sample_switch(3120, B6NEO_BUTTON_ENTER, B6NEO_INPUT_MENU);
    CHECK(update(3900, B6NEO_BUTTON_ENTER, B6NEO_INPUT_MENU) == B6NEO_ACTION_SUPPRESS_AUTOFIRE);
    sample_switch(3920, 0, B6NEO_INPUT_MENU);
    CHECK(update(3960, 0, B6NEO_INPUT_MENU) == 0);
    sample_switch(3980, B6NEO_BUTTON_UP, B6NEO_INPUT_MENU);
    sample_switch(4020, 0, B6NEO_INPUT_MENU);
    CHECK(update(4040, 0, B6NEO_INPUT_MENU) == B6NEO_ACTION_MENU_UP);
    CHECK(update(4050, 0, B6NEO_INPUT_MENU) == 0);
    sample_switch(4080, B6NEO_BUTTON_ENTER, B6NEO_INPUT_MENU);
    sample_switch(4140, 0, B6NEO_INPUT_MENU);
    CHECK(update(4160, 0, B6NEO_INPUT_MENU) == B6NEO_ACTION_MENU_CONFIRM);
    sample_switch(4200, B6NEO_BUTTON_ENTER, B6NEO_INPUT_MENU);
    CHECK(update(4850, B6NEO_BUTTON_ENTER, B6NEO_INPUT_MENU) == B6NEO_ACTION_MENU_BACK);
    CHECK(update(4900, B6NEO_BUTTON_ENTER, B6NEO_INPUT_MENU) == 0);
    sample_switch(4950, 0, B6NEO_INPUT_MENU);
    CHECK(update(5000, 0, B6NEO_INPUT_MENU) == 0);

    /* An aborted chord cannot count toward a tap, even if released one switch at a time. */
    start(B6NEO_INPUT_PLAYING);
    sample_switch(20, ALL_BUTTONS, B6NEO_INPUT_PLAYING);
    sample_switch(60, movement, B6NEO_INPUT_PLAYING);
    sample_switch(100, B6NEO_BUTTON_UP, B6NEO_INPUT_PLAYING);
    sample_switch(140, 0, B6NEO_INPUT_PLAYING);
    CHECK(update(160, 0, B6NEO_INPUT_PLAYING) == 0);
    sample_switch(180, B6NEO_BUTTON_UP, B6NEO_INPUT_PLAYING);
    sample_switch(220, 0, B6NEO_INPUT_PLAYING);
    CHECK(update(240, 0, B6NEO_INPUT_PLAYING) == B6NEO_ACTION_INTERACT);

    /* Two short forward taps within the window request one barrel shot. */
    start(B6NEO_INPUT_PLAYING);
    sample_switch(20, B6NEO_BUTTON_UP, B6NEO_INPUT_PLAYING);
    sample_switch(60, 0, B6NEO_INPUT_PLAYING);
    CHECK(update(80, 0, B6NEO_INPUT_PLAYING) == B6NEO_ACTION_INTERACT);
    sample_switch(410, B6NEO_BUTTON_UP, B6NEO_INPUT_PLAYING);
    sample_switch(610, 0, B6NEO_INPUT_PLAYING);
    CHECK(update(630, 0, B6NEO_INPUT_PLAYING) == B6NEO_ACTION_SHOOT_BARREL);
    CHECK(update(660, 0, B6NEO_INPUT_PLAYING) == 0);
    sample_switch(680, B6NEO_BUTTON_UP, B6NEO_INPUT_PLAYING);
    sample_switch(720, 0, B6NEO_INPUT_PLAYING);
    CHECK(update(740, 0, B6NEO_INPUT_PLAYING) == B6NEO_ACTION_INTERACT);
    sample_switch(1071, B6NEO_BUTTON_UP, B6NEO_INPUT_PLAYING);
    sample_switch(1111, 0, B6NEO_INPUT_PLAYING);
    CHECK(update(1130, 0, B6NEO_INPUT_PLAYING) == 0);
    CHECK(update(1170, 0, B6NEO_INPUT_PLAYING) == B6NEO_ACTION_INTERACT);

    /* Unsigned timestamp differences handle wraparound during a hold. */
    b6neo_input_reset();
    b6neo_input_poll(UINT32_MAX - 100u, 0, B6NEO_INPUT_MENU);
    sample_switch(UINT32_MAX - 30u, B6NEO_BUTTON_ENTER, B6NEO_INPUT_MENU);
    CHECK(update(600, B6NEO_BUTTON_ENTER, B6NEO_INPUT_MENU) == 0);
    CHECK(update(619, B6NEO_BUTTON_ENTER, B6NEO_INPUT_MENU) == B6NEO_ACTION_MENU_BACK);
    return 0;
}
