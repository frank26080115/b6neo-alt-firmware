#ifndef B6NEO_UI_DEMO_H
#define B6NEO_UI_DEMO_H

#if B6NEO_DEMO
#include <stdbool.h>
#include <stdint.h>

#include "b6neo_consts.h"
#include "misc_io.h"

typedef struct
{
    uint16_t pack_mv;
    uint16_t current_ma;
    uint16_t cell_mv[B6NEO_MAX_BALANCE_CELLS];
    uint16_t capacity_mah;
    uint32_t elapsed_s;
    uint8_t  charge_percent;
    uint8_t  bleed_mask;
} ui_charge_demo_t;

void open_demo_menu(void);
void close_demo_menu(void);
void handle_demo_menu_key(b6neo_keypad_action_t action);
bool handle_demo_preview_key(b6neo_keypad_action_t action);
#if B6NEO_DEBUG
bool start_debug_charge_demo(void);
#endif
bool                    stop_debug_charge_demo(void);
const ui_charge_demo_t* get_debug_charge_demo(void);

#if B6NEO_SPLASH
bool show_debug_splash(unsigned image, uint16_t seconds);
bool debug_splash_is_active(void);
#endif
#endif

#endif
