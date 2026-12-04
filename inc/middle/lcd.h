#ifndef B6NEO_MIDDLE_LCD_H
#define B6NEO_MIDDLE_LCD_H

#include "lvgl.h"

/*
 * LCD setup and LVGL display bridge interfaces.
 */

extern char lcd_backlight_state;

void lcd_reset_and_init(void);
void lcd_lvgl_flush(lv_disp_drv_t *display_driver, const lv_area_t *area, lv_color_t *pixels);
void lv_port_disp_hardware_init_stub(void);
void lcd_service_backlight(char *backlight_state);

#endif /* B6NEO_MIDDLE_LCD_H */
