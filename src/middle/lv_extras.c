/*
 * B6neo-specific LVGL port setup and widget helpers.
 *
 * Register the display and keypad with LVGL. The LCD module owns panel
 * transfers and the screens module owns navigation and input dispatch.
 */

#include "middle/lv_extras.h"

#include "b6neo_hardware.h"
#include "main.h"
#include "middle/lcd.h"

enum { LCD_DRAW_BUFFER_ROWS = 10 };

/* The stock display uses one 1,600-pixel buffer (0x2000B31C) and
 * a separate LVGL descriptor (0x2000B300). LVGL owns buffer reuse. */
static lv_color_t lcd_draw_pixels[B6NEO_LCD_WIDTH_PIXELS * LCD_DRAW_BUFFER_ROWS];
static lv_disp_buf_t lcd_draw_buffer;
static lv_indev_t *keypad_device; /* Stock 0x20001AD8. */
static lv_group_t *keypad_group;  /* Stock 0x20001AD4. */

/* Stock v2.17 routines retained for porting review. */

void lv_port_indev_init(lv_indev_t *additional_keypad)

{
  int iVar1;
  lv_indev_drv_t keypad_driver;
  undefined4 local_10;
  undefined4 local_c;

  lv_indev_drv_init(&keypad_driver);
  keypad_driver.type = LV_INDEV_TYPE_KEYPAD;
  keypad_driver.read_cb = lv_keypad_read_callback;
  keypad_device = lv_indev_drv_register(&keypad_driver);
  keypad_group = lv_group_create();
  /* Keep the stock focus-style setup below for comparison with LVGL's
   * group style callbacks. */
  lv_group_set_editing(keypad_group,0);
  lv_style_copy(DAT_0803edbc,DAT_0803edb8);
  local_c = *DAT_0803edc0;
  *(undefined2 *)(DAT_0803edbc + 2) = (undefined2)local_c;
  iVar1 = DAT_0803edbc;
  local_10 = DAT_0803edc0[1];
  *(undefined2 *)(DAT_0803edbc + 4) = (undefined2)local_10;
  *(undefined2 *)(iVar1 + 0xc) = 10;
  *(undefined1 *)(iVar1 + 0xf) = 0x80;
  *(undefined1 *)(iVar1 + 0xe) = 0xf;
  *(undefined1 *)(iVar1 + 8) = 0x7f;
  lv_group_set_style_modifiers(keypad_group,iVar1);
  lv_indev_set_group(keypad_device,keypad_group);
  if (additional_keypad != NULL) {
    lv_indev_set_group(additional_keypad,keypad_group);
  }
  return;
}

void lv_port_disp_init(void)
{
  lv_disp_drv_t lcd_driver;

  lv_port_disp_hardware_init_stub();
  lv_disp_buf_init(&lcd_draw_buffer, lcd_draw_pixels, NULL,
                   B6NEO_LCD_WIDTH_PIXELS * LCD_DRAW_BUFFER_ROWS);
  lv_disp_drv_init(&lcd_driver);
  lcd_driver.hor_res = B6NEO_LCD_WIDTH_PIXELS;
  lcd_driver.ver_res = B6NEO_LCD_HEIGHT_PIXELS;
  lcd_driver.buffer = &lcd_draw_buffer;
  lcd_driver.flush_cb = lcd_lvgl_flush;
  lv_disp_drv_register(&lcd_driver);
}

/* 0x0803B848 - Inset the clip along each enabled border side by the current style border width. */
void lv_obj_inset_area_by_border(const lv_obj_t *object, lv_area_t *clip)
{
  const lv_style_t *style = lv_obj_get_style(object);
  const lv_border_part_t edges = style->body.border.part;
  const lv_coord_t width = style->body.border.width;

  if (edges & LV_BORDER_LEFT) {
    clip->x1 += width;
  }
  if (edges & LV_BORDER_RIGHT) {
    clip->x2 -= width;
  }
  if (edges & LV_BORDER_TOP) {
    clip->y1 += width;
  }
  if (edges & LV_BORDER_BOTTOM) {
    clip->y2 -= width;
  }
}

/* Apply LVGL recoloring to the options label in the roller extension. */
void lv_roller_set_options_recolor(lv_obj_t *param_1,undefined4 param_2)

{
  const uint8_t *roller_extension = lv_obj_get_ext_attr(param_1);
  /* The stock roller extension stores the options label at +0x30. */
  lv_obj_t *options_label = *(lv_obj_t *const *)(roller_extension + 0x30);
  lv_label_set_recolor(options_label, param_2);
  return;
}

/* Copy the base style to the menu roller background and selected styles.
 * Both use the supplied font. The palette supplies the foreground and
 * selection colors. Keep the inferred signature for porting review. */
longlong initialize_menu_roller_styles(undefined4 param_1,undefined2 param_2,undefined4 param_3,undefined4 param_4)

{
  int iVar1;
  uint uVar2;
  
  lv_style_copy(DAT_08022fa8,DAT_08022fa4,param_3,param_4,(short)param_1,param_2,param_3,param_4);
  iVar1 = DAT_08022fa8;
  *(undefined2 *)(DAT_08022fa8 + 2) = 0;
  *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
  *(undefined2 *)(iVar1 + 6) = 0;
  *(undefined4 *)(iVar1 + 0x24) = param_1;
  *(short *)(DAT_08022fa8 + 0x20) = (short)*DAT_08022fac;
  lv_style_copy(DAT_08022fb0,DAT_08022fa4);
  iVar1 = DAT_08022fb0;
  uVar2 = DAT_08022fac[1];
  *(short *)(DAT_08022fb0 + 2) = (short)uVar2;
  *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
  *(undefined2 *)(iVar1 + 6) = 0;
  *(undefined4 *)(iVar1 + 0x24) = param_1;
  *(undefined2 *)(DAT_08022fb0 + 0x20) = 0;
  return (ulonglong)uVar2 << 0x20;
}
