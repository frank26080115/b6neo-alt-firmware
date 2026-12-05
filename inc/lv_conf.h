#ifndef B6NEO_LV_CONF_H
#define B6NEO_LV_CONF_H

#include <stdint.h>

#include "b6neo_hardware.h"

#define LV_HOR_RES_MAX B6NEO_LCD_WIDTH_PIXELS
#define LV_VER_RES_MAX B6NEO_LCD_HEIGHT_PIXELS
/* LVGL can render in RGB565 (16) or RGB332 (8). The panel always receives RGB565. */
#ifndef LV_COLOR_DEPTH
#define LV_COLOR_DEPTH 8
#endif

typedef int16_t lv_coord_t;

/* The board uses the CPU renderer and the bundled Roboto fonts. */
#define LV_USE_GPU        0
#define LV_FONT_ROBOTO_12 1
#define LV_FONT_ROBOTO_16 1
#define LV_FONT_ROBOTO_22 1
#define LV_FONT_ROBOTO_28 1

/* LVGL fills the remaining options from lv_conf_checker.h. */
#include "src/lv_conf_checker.h"

#endif /* B6NEO_LV_CONF_H */
