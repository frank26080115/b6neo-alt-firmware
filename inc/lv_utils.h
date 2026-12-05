#ifndef B6NEO_LV_UTILS_H
#define B6NEO_LV_UTILS_H

#include "lvgl.h"
#include "ui_handle.h"

/* Four LVGL styles used by stock application menus and the input-source popup. */
typedef struct
{
    lv_style_t released_row;
    lv_style_t pressed_row;
    lv_style_t background;
    lv_style_t scrollable;
} menu_list_styles_t;

extern menu_list_styles_t shared_menu_list_styles;
extern lv_style_t         main_fault_panel_style;
extern lv_style_t         main_fault_icon_style;
extern lv_style_t         main_fault_text_style;
extern lv_style_t         charge_start_fault_box_style;
extern lv_style_t         output_validation_fault_box_style;
extern lv_obj_t*          charge_setting_highlights[CHARGE_SETTING_ROW_BACK];
extern uint8_t            charge_setting_row_visible[CHARGE_SETTING_ROW_BACK];

void init_main_screen_fault_overlay_styles(lv_color_t accent_color, const lv_font_t* icon_font);
void init_fault_dialog_style(lv_style_t* style);

void       realign_charge_setting_row_labels(void);
void       realign_end_of_charge_value_labels(void);
void       realign_preference_value_labels(void);
lv_coord_t get_active_screen_height(void);
lv_coord_t get_active_screen_width(void);
void       init_shared_menu_list_styles(const lv_font_t* menu_font);
void       init_dc_input_source_popup_list_styles(menu_list_styles_t* styles, const lv_font_t* menu_font);

#endif /* B6NEO_LV_UTILS_H */
