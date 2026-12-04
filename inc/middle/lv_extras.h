#ifndef B6NEO_MIDDLE_LV_EXTRAS_H
#define B6NEO_MIDDLE_LV_EXTRAS_H

#include "lvgl.h"

/* B6neo LVGL driver registration and widget helper interfaces. */

extern lv_style_t menu_roller_background_style;
extern lv_style_t menu_roller_selected_style;

void initialize_menu_roller_styles(const lv_font_t* font);
void lv_roller_set_options_recolor(lv_obj_t* roller, bool recolor);
void lv_port_indev_init(lv_indev_t* additional_keypad);
void lv_port_disp_init(void);
void lv_obj_inset_area_by_border(const lv_obj_t* object, lv_area_t* clip);
bool lv_keypad_read_callback(lv_indev_drv_t* driver, lv_indev_data_t* key_data);

#endif /* B6NEO_MIDDLE_LV_EXTRAS_H */
