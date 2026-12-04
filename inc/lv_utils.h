#ifndef B6NEO_LV_UTILS_H
#define B6NEO_LV_UTILS_H

#include "lvgl.h"

/* Four LVGL styles used by stock application menus and the input-source popup. */
typedef struct {
    lv_style_t released_row;
    lv_style_t pressed_row;
    lv_style_t background;
    lv_style_t scrollable;
} menu_list_styles_t;

extern menu_list_styles_t shared_menu_list_styles;

void realign_charge_setting_row_labels(void);
void realign_end_of_charge_value_labels(void);
void realign_preference_value_labels(void);
lv_coord_t get_active_screen_height(void);
lv_coord_t get_active_screen_width(void);
void init_shared_menu_list_styles(const lv_font_t *menu_font);
void init_dc_input_source_popup_list_styles(menu_list_styles_t *styles, const lv_font_t *menu_font);

#endif /* B6NEO_LV_UTILS_H */
