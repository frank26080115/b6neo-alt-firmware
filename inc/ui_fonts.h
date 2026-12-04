#ifndef B6NEO_UI_FONTS_H
#define B6NEO_UI_FONTS_H

#include "lvgl.h"

/* Supplement the menu and small Roboto faces with stock UI symbols. */
#if LV_FONT_ROBOTO_12
extern const lv_font_t b6neo_small_font;
#define B6NEO_SMALL_FONT (&b6neo_small_font)
#else
#define B6NEO_SMALL_FONT (LV_FONT_DEFAULT)
#endif

#if LV_FONT_ROBOTO_16
extern const lv_font_t b6neo_menu_font;
#define B6NEO_MENU_FONT (&b6neo_menu_font)
#else
#define B6NEO_MENU_FONT (LV_FONT_DEFAULT)
#endif

#if LV_FONT_ROBOTO_22
#define B6NEO_LARGE_FONT (&lv_font_roboto_22)
#else
#define B6NEO_LARGE_FONT (LV_FONT_DEFAULT)
#endif

#if LV_FONT_ROBOTO_28
#define B6NEO_DISPLAY_FONT (&lv_font_roboto_28)
#else
#define B6NEO_DISPLAY_FONT B6NEO_LARGE_FONT
#endif

#endif /* B6NEO_UI_FONTS_H */
