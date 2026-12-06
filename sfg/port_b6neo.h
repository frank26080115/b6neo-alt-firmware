#ifndef B6NEO_GAME_PORT_H
#define B6NEO_GAME_PORT_H

#include <stdint.h>

#include "b6neo_input.h"

enum
{
    B6NEO_BUTTON_UP_MASK    = 1u << 0,
    B6NEO_BUTTON_ENTER_MASK = 1u << 1,
    B6NEO_BUTTON_DOWN_MASK  = 1u << 2,
};

/* Called by Reset_Handler before C runtime initialization. */
void     b6neo_early_safe_outputs(void);
void     b6neo_fatal_halt(void) __attribute__((noreturn));
void     b6neo_board_init(void);
uint32_t b6neo_millis(void);
void     b6neo_watchdog_service(void);
uint8_t  b6neo_buttons_raw(void);
void     b6neo_set_game_input_mode(b6neo_input_mode_t mode);
uint16_t b6neo_sample_game_actions(b6neo_input_mode_t mode);

/* Scale 1 consumes 160x128 indexed pixels. Scale 2 consumes 80x64. */
void b6neo_lcd_present(const uint8_t* pixels, const uint16_t* palette, unsigned scale);

#endif
