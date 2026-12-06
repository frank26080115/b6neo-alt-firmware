/*
 * B6neo-specific LVGL port setup and widget helpers.
 *
 * Register the display and keypad with LVGL. The LCD
 *
 * module
 * owns panel
 * transfers and the screens module owns navigation and input dispatch.
 */

#include "middle/lv_extras.h"

#include "b6neo_hardware.h"
#include "main.h"
#include "middle/lcd.h"

enum
{
    LCD_DRAW_BUFFER_ROWS = 5
};

/* LVGL renders partial updates into this buffer and reuses it after each LCD flush. */
static lv_color_t    lcd_draw_pixels[B6NEO_LCD_WIDTH_PIXELS * LCD_DRAW_BUFFER_ROWS];
static lv_disp_buf_t lcd_draw_buffer;
static lv_indev_t*   keypad_device; /* Stock 0x20001AD8. */
static lv_group_t*   keypad_group;  /* Stock 0x20001AD4. */

/* Stock v2.17 routines retained for porting review. */

lv_style_t menu_roller_background_style;
lv_style_t menu_roller_selected_style;

// -----------------------------------------------------------------------------
// Function Prototypes
// -----------------------------------------------------------------------------

static void modify_keypad_focus_style(lv_group_t* group, lv_style_t* style);

// -----------------------------------------------------------------------------
// LVGL Driver Setup
// -----------------------------------------------------------------------------

void lv_port_indev_init(lv_indev_t* additional_keypad)
{
    lv_indev_drv_t keypad_driver;
    lv_indev_drv_init(&keypad_driver);
    keypad_driver.type    = LV_INDEV_TYPE_KEYPAD;
    keypad_driver.read_cb = lv_keypad_read_callback;
    keypad_device         = lv_indev_drv_register(&keypad_driver);
    keypad_group          = lv_group_create();
    lv_group_set_editing(keypad_group, false);
    lv_group_set_style_mod_cb(keypad_group, modify_keypad_focus_style);
    lv_indev_set_group(keypad_device, keypad_group);
    if (additional_keypad != NULL)
    {
        lv_indev_set_group(additional_keypad, keypad_group);
    }
}

void lv_port_disp_init(void)
{
    lv_disp_drv_t lcd_driver;

    lv_port_disp_hardware_init_stub();
    lv_disp_buf_init(&lcd_draw_buffer, lcd_draw_pixels, NULL, B6NEO_LCD_WIDTH_PIXELS * LCD_DRAW_BUFFER_ROWS);
    lv_disp_drv_init(&lcd_driver);
    lcd_driver.hor_res  = B6NEO_LCD_WIDTH_PIXELS;
    lcd_driver.ver_res  = B6NEO_LCD_HEIGHT_PIXELS;
    lcd_driver.buffer   = &lcd_draw_buffer;
    lcd_driver.flush_cb = lcd_lvgl_flush;
    lv_disp_drv_register(&lcd_driver);
}

/* 0x0803B848 - Inset the clip along each enabled border side by the current style border width. */
void lv_obj_inset_area_by_border(const lv_obj_t* object, lv_area_t* clip)
{
    const lv_style_t*      style = lv_obj_get_style(object);
    const lv_border_part_t edges = style->body.border.part;
    const lv_coord_t       width = style->body.border.width;

    if (edges & LV_BORDER_LEFT)
    {
        clip->x1 += width;
    }
    if (edges & LV_BORDER_RIGHT)
    {
        clip->x2 -= width;
    }
    if (edges & LV_BORDER_TOP)
    {
        clip->y1 += width;
    }
    if (edges & LV_BORDER_BOTTOM)
    {
        clip->y2 -= width;
    }
}

/* LVGL owns the option label in the dropdown extension. */
void lv_roller_set_options_recolor(lv_obj_t* roller, bool recolor)
{
    const lv_roller_ext_t* extension = lv_obj_get_ext_attr(roller);
    lv_label_set_recolor(extension->ddlist.label, recolor);
}

void initialize_menu_roller_styles(const lv_font_t* font)
{
    lv_style_copy(&menu_roller_background_style, &lv_style_pretty);
    menu_roller_background_style.body.main_color = LV_COLOR_BLACK;
    menu_roller_background_style.body.grad_color = LV_COLOR_BLACK;
    menu_roller_background_style.body.radius     = 0;
    menu_roller_background_style.text.font       = font;
    menu_roller_background_style.text.color      = LV_COLOR_WHITE;

    lv_style_copy(&menu_roller_selected_style, &lv_style_pretty);
    menu_roller_selected_style.body.main_color = LV_COLOR_WHITE;
    menu_roller_selected_style.body.grad_color = LV_COLOR_WHITE;
    menu_roller_selected_style.body.radius     = 0;
    menu_roller_selected_style.text.font       = font;
    menu_roller_selected_style.text.color      = LV_COLOR_BLACK;
}

// -----------------------------------------------------------------------------
// Style Helpers
// -----------------------------------------------------------------------------

static void modify_keypad_focus_style(lv_group_t* group, lv_style_t* style)
{
    (void)group;
    style->body.main_color   = LV_COLOR_RED;
    style->body.grad_color   = LV_COLOR_RED;
    style->body.border.width = 10;
    style->body.border.opa   = LV_OPA_50;
    style->body.border.part  = LV_BORDER_FULL;
    style->body.opa          = LV_OPA_50;
}
