/*
 * Application helpers for aligning existing LVGL widgets.
 */

#include "lv_utils.h"
#include "b6neo_config.h"
#include "ui_color.h"
#include "ui_fonts.h"
#include "ui_handle.h"

/* Stock v2.17 routines retained for porting review. */

/* The RGB565 values are the low halfwords of the stock ROM words. */
typedef struct
{
    lv_color_t background;
    lv_color_t text;
    lv_color_t image;
} list_row_palette_t;

/* Stock ROM 0x080584EC. */
static const list_row_palette_t released_menu_row = {
    LV_COLOR_FROM16(B6NEO_UI_BASE_RGB565), LV_COLOR_FROM16(0xffff), LV_COLOR_FROM16(0xffff)};
static const list_row_palette_t pressed_menu_row = {
    LV_COLOR_FROM16(0x3bcc), LV_COLOR_FROM16(0xffff), LV_COLOR_FROM16(0xffff)};
static const lv_color_t menu_background        = LV_COLOR_FROM16(B6NEO_UI_BASE_RGB565);
static const lv_color_t menu_scroll_background = LV_COLOR_FROM16(0x3bcc);

/* Stock ROM 0x080586CC, with zeros supplied by the Thumb initializer. */
static const list_row_palette_t released_popup_row = {
    LV_COLOR_FROM16(0), LV_COLOR_FROM16(0xffff), LV_COLOR_FROM16(0xffff)};
static const list_row_palette_t pressed_popup_row = {LV_COLOR_FROM16(0xffff), LV_COLOR_FROM16(0), LV_COLOR_FROM16(0)};
static const lv_color_t         popup_scroll_background = LV_COLOR_FROM16(0x3bcc);

/* Four zero-initialized styles at 0x2000CCF4, stride 0x3C in stock LVGL. */
menu_list_styles_t shared_menu_list_styles;

lv_style_t main_fault_panel_style;
lv_style_t main_fault_icon_style;
lv_style_t main_fault_text_style;
lv_style_t charge_start_fault_box_style;
lv_style_t output_validation_fault_box_style;

static void initialize_list_row_style(lv_style_t*               style,
                                      const lv_style_t*         base,
                                      const lv_font_t*          font,
                                      const list_row_palette_t* colors,
                                      lv_coord_t                right_padding);
static void initialize_list_area_style(lv_style_t* style, const lv_style_t* base, lv_color_t color);

/* Align the Charge Setting values and captions to their visible list rows. */
void realign_charge_setting_row_labels(void)
{
    lv_obj_t* const values[CHARGE_SETTING_ROW_START] = {
        [CHARGE_SETTING_ROW_BATTERY_TYPE]       = charge_setting_widgets.battery_type_label,
        [CHARGE_SETTING_ROW_CELL_COUNT]         = charge_setting_widgets.cell_count_label,
        [CHARGE_SETTING_ROW_TASK_MODE]          = charge_setting_widgets.task_mode_label,
        [CHARGE_SETTING_ROW_CONDITION]          = charge_setting_widgets.condition_label,
        [CHARGE_SETTING_ROW_CYCLE_COUNT]        = charge_setting_widgets.cycle_count_label,
        [CHARGE_SETTING_ROW_CHARGE_CURRENT]     = charge_setting_widgets.charge_current_label,
        [CHARGE_SETTING_ROW_DISCHARGE_CURRENT]  = charge_setting_widgets.discharge_current_label,
        [CHARGE_SETTING_ROW_CYCLE_DELAY]        = charge_setting_widgets.cycle_delay_label,
        [CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF] = charge_setting_widgets.temperature_cutoff_label,
    };
    for (unsigned row = 0; row < CHARGE_SETTING_ROW_START; ++row)
    {
        if (row <= CHARGE_SETTING_ROW_CONDITION || charge_setting_row_visible[row])
        {
            int inset = row == CHARGE_SETTING_ROW_CELL_COUNT || row == CHARGE_SETTING_ROW_CYCLE_DELAY ? -5 : -10;
            lv_obj_align(values[row], charge_setting_rows[row], LV_ALIGN_IN_RIGHT_MID, inset, 0);
        }
    }
    for (unsigned row = 0; row < CHARGE_SETTING_ROW_BACK; ++row)
    {
        if (charge_setting_row_visible[row] && charge_setting_highlights[row] != NULL)
        {
            lv_obj_align(charge_setting_highlights[row], charge_setting_rows[row], LV_ALIGN_IN_LEFT_MID, 0, 0);
        }
    }
}

/* 0x0801BC94 - Align the safety timer, capacity, trickle charge and holding
 * voltage values to their End of Charge
 * rows. */
void realign_end_of_charge_value_labels(void)
{
    for (uint8_t row = TASK_PARAMETERS_ROW_SAFETY_TIMER; row < TASK_PARAMETERS_ROW_BACK; row++)
    {
        lv_obj_align(task_parameters_menu.value_labels[row], task_parameters_rows[row], LV_ALIGN_IN_RIGHT_MID, 0, 0);
    }
}

/* 0x0801BD00 - Align the five setting values to their respective list rows. */
void realign_preference_value_labels(void)
{
    lv_obj_t* const values[PREFERENCE_ROW_BACK] = {
        [PREFERENCE_ROW_LANGUAGE]          = preference_widgets.language_label,
        [PREFERENCE_ROW_BRIGHTNESS]        = preference_widgets.brightness_label,
        [PREFERENCE_ROW_BUZZER_VOLUME]     = preference_widgets.buzzer_volume_label,
        [PREFERENCE_ROW_COMPLETION_SIGNAL] = preference_widgets.completion_signal_label,
        [PREFERENCE_ROW_STARTUP_WARNING]   = preference_widgets.startup_warning_label,
    };
    for (unsigned row = PREFERENCE_ROW_LANGUAGE; row < PREFERENCE_ROW_BACK; ++row)
    {
        lv_obj_align(values[row], preference_rows[row], LV_ALIGN_IN_RIGHT_MID, 0, 0);
    }
}

lv_coord_t get_active_screen_height(void)

{
    /* The stock Thumb code forwards r0 from lv_scr_act and returns r0. */
    return lv_obj_get_height(lv_scr_act());
}

lv_coord_t get_active_screen_width(void)

{
    /* The stock Thumb code forwards r0 from lv_scr_act and returns r0. */
    return lv_obj_get_width(lv_scr_act());
}

/* 0x0801A888 - Populate the four styles shared by the application menus. */
void init_shared_menu_list_styles(const lv_font_t* menu_font)
{
    initialize_list_row_style(&shared_menu_list_styles.released_row,
                              &lv_style_btn_rel,
                              menu_font,
                              &released_menu_row,
                              0);
    initialize_list_row_style(&shared_menu_list_styles.pressed_row, &lv_style_btn_pr, menu_font, &pressed_menu_row, 5);
    initialize_list_area_style(&shared_menu_list_styles.background, &lv_style_pretty_color, menu_background);
    initialize_list_area_style(&shared_menu_list_styles.scrollable, &lv_style_pretty, menu_scroll_background);
    shared_menu_list_styles.scrollable.body.padding.inner = 0;
}

/* 0x0801A9CC - The input-source popup uses its own palette and style objects. */
void init_dc_input_source_popup_list_styles(menu_list_styles_t* styles, const lv_font_t* menu_font)
{
    initialize_list_row_style(&styles->released_row, &lv_style_btn_rel, menu_font, &released_popup_row, 0);
    initialize_list_row_style(&styles->pressed_row, &lv_style_btn_pr, menu_font, &pressed_popup_row, 5);
    initialize_list_area_style(&styles->background, &lv_style_pretty_color, LV_COLOR_FROM16(0));
    initialize_list_area_style(&styles->scrollable, &lv_style_pretty, popup_scroll_background);
    styles->scrollable.body.padding.inner = 0;
}

void init_main_screen_fault_overlay_styles(lv_color_t accent_color, const lv_font_t* icon_font)
{
    lv_style_copy(&main_fault_panel_style, &lv_style_plain_color);
    main_fault_panel_style.body.main_color      = accent_color;
    main_fault_panel_style.body.grad_color      = main_fault_panel_style.body.main_color;
    lv_style_copy(&main_fault_icon_style, &lv_style_transp);
    main_fault_icon_style.text.font  = icon_font;
    main_fault_icon_style.text.color = LV_COLOR_RED;
    lv_style_copy(&main_fault_text_style, &lv_style_transp);
    main_fault_text_style.text.font  = B6NEO_MENU_FONT;
    main_fault_text_style.text.color = LV_COLOR_WHITE;
}

void init_fault_dialog_style(lv_style_t* style)
{
    lv_style_copy(style, &lv_style_plain_color);
    style->body.main_color      = LV_COLOR_FROM16(0x3BCC);
    style->body.grad_color      = style->body.main_color;
    style->body.radius          = 5;
    style->body.border.color    = LV_COLOR_WHITE;
    style->body.border.part     = LV_BORDER_FULL;
    style->body.border.width    = 2;
    style->body.border.opa      = LV_OPA_COVER;
    style->body.padding.top     = 2;
    style->body.padding.bottom  = 2;
    style->body.padding.left    = 5;
    style->text.color           = LV_COLOR_RED;
    style->text.font            = B6NEO_MENU_FONT;
}

static void initialize_list_row_style(lv_style_t*               style,
                                      const lv_style_t*         base,
                                      const lv_font_t*          font,
                                      const list_row_palette_t* colors,
                                      lv_coord_t                right_padding)
{
    lv_style_copy(style, base);
    style->body.main_color      = colors->background;
    style->body.grad_color      = style->body.main_color;
    style->body.opa             = LV_OPA_COVER;
    style->body.radius          = 0;
    style->text.color           = colors->text;
    style->text.font            = font;
    style->text.line_space      = 0;
    style->body.border.part     = LV_BORDER_NONE;
    style->body.padding.top     = 3;
    style->body.padding.bottom  = 3;
    style->body.padding.left    = 5;
    style->body.padding.right   = right_padding;
    style->image.color          = colors->image;
}

static void initialize_list_area_style(lv_style_t* style, const lv_style_t* base, lv_color_t color)
{
    lv_style_copy(style, base);
    style->body.radius          = 0;
    style->body.main_color      = color;
    style->body.grad_color      = style->body.main_color;
    style->body.padding.top     = 0;
    style->body.padding.bottom  = 0;
    style->body.padding.left    = 0;
    style->body.padding.right   = 0;
    style->body.border.width    = 0;
}
