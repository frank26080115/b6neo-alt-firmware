#ifndef B6NEO_MIDDLE_LCD_H
#define B6NEO_MIDDLE_LCD_H

#include "lvgl.h"

/*
 * LCD setup and LVGL display bridge interfaces.
 */

typedef enum
{
    LCD_BACKLIGHT_WAITING = 0,
    LCD_BACKLIGHT_LIT,
    LCD_BACKLIGHT_DIMMED,
} lcd_backlight_state_t;

extern lcd_backlight_state_t lcd_backlight_state;

void lcd_reset_and_init(void);
bool lcd_debug_redraw(void);
void lcd_lvgl_flush(lv_disp_drv_t* display_driver, const lv_area_t* area, lv_color_t* pixels);
void lv_port_disp_hardware_init_stub(void);
void lcd_service_backlight(lcd_backlight_state_t* backlight_state);
void lcd_apply_saved_backlight_brightness(void);
void lcd_set_backlight_duty_percent(uint32_t duty_percent);

#endif /* B6NEO_MIDDLE_LCD_H */
