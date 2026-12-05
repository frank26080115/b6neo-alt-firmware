#ifndef B6NEO_UI_COLOR_H
#define B6NEO_UI_COLOR_H

#include "lvgl.h"

/* Expand a stock RGB565 constant into the configured LVGL color format.
 * Use a constant in static initializers and a

 * * side-effect-free expression elsewhere. */
#define LV_COLOR_FROM16(rgb565)                                                                                        \
    LV_COLOR_MAKE(((((rgb565) >> 8) & 0xF8u) | (((rgb565) >> 13) & 0x07u)),                                            \
                  ((((rgb565) >> 3) & 0xFCu) | (((rgb565) >> 9) & 0x03u)),                                             \
                  ((((rgb565) & 0x1Fu) << 3) | (((rgb565) >> 2) & 0x07u)))

#endif /* B6NEO_UI_COLOR_H */
