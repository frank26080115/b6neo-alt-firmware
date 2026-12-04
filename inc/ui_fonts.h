#ifndef B6NEO_UI_FONTS_H
#define B6NEO_UI_FONTS_H

#include "lvgl.h"

/* Use fonts linked by the LVGL configuration. */
#if LV_FONT_ROBOTO_12
#define B6NEO_SMALL_FONT (&lv_font_roboto_12)
#else
#define B6NEO_SMALL_FONT (LV_FONT_DEFAULT)
#endif

#if LV_FONT_ROBOTO_16
#define B6NEO_MENU_FONT (&lv_font_roboto_16)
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
