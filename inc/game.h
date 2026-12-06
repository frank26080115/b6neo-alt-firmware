#ifndef B6NEO_GAME_H
#define B6NEO_GAME_H

#include "misc_io.h"

bool game_check_entry_gesture(b6neo_keypad_action_t action, bool on_dashboard);
void game_open(void);
void game_update(void);
void game_close(void);
void game_handle_key(b6neo_keypad_action_t action);

#endif /* B6NEO_GAME_H */
