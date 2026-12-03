/*
 * B6neo-specific LVGL port setup and widget helpers.
 *
 * Register the display and keypad with LVGL. The LCD module owns panel
 * transfers and the screens module owns navigation and input dispatch.
 */

#include "middle/lv_extras.h"

/* Stock v2.17 routines retained for porting review. */
#if 0

void lv_port_indev_init(int param_1)

{
  int iVar1;
  undefined4 uVar2;
  undefined1 local_2c [4];
  undefined4 local_28;
  undefined4 local_10;
  undefined4 local_c;

  lv_indev_drv_init(local_2c);
  local_2c[0] = 2;
  local_28 = literal_lvgl_keypad_read_thumb_ptr;
  uVar2 = lv_indev_drv_register(local_2c);
  *DAT_0803edb0 = uVar2;
  uVar2 = lv_group_create();
  *DAT_0803edb4 = uVar2;
  lv_group_set_editing(*DAT_0803edb4,0);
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
  lv_group_set_style_modifiers(*DAT_0803edb4,iVar1);
  lv_indev_set_group(*DAT_0803edb0,*DAT_0803edb4);
  if (param_1 != 0) {
    lv_indev_set_group(param_1,*DAT_0803edb4);
  }
  return;
}

void lv_port_disp_init(void)

{
  undefined2 local_24;
  undefined2 local_22;
  undefined4 local_20;
  undefined4 local_18;

  lv_port_disp_hardware_init_stub();
  lv_disp_buf_init(literal_lvgl_display_buffer_descriptor,literal_lvgl_display_pixel_buffer,0,0x640);
  lv_disp_drv_init(&local_24);
  local_24 = 0xa0;
  local_22 = 0x80;
  local_18 = literal_lvgl_lcd_flush_thumb_ptr;
  local_20 = literal_lvgl_display_buffer_descriptor;
  lv_disp_drv_register(&local_24);
  return;
}

/* 0x0803B848 - Inset the clip along each enabled border side by the current style border width. */
void lv_obj_inset_area_by_border(lv_obj_t *param_1,short *param_2)

{
  int iVar1;

  iVar1 = lv_obj_get_style(param_1);
  if ((*(byte *)(iVar1 + 0xe) & 4) != 0) {
    *param_2 = *(short *)(iVar1 + 0xc) + *param_2;
  }
  if ((*(byte *)(iVar1 + 0xe) & 8) != 0) {
    param_2[2] = param_2[2] - *(short *)(iVar1 + 0xc);
  }
  if ((*(byte *)(iVar1 + 0xe) & 2) != 0) {
    param_2[1] = *(short *)(iVar1 + 0xc) + param_2[1];
  }
  if ((*(byte *)(iVar1 + 0xe) & 1) != 0) {
    param_2[3] = param_2[3] - *(short *)(iVar1 + 0xc);
  }
  return;
}

/* Apply LVGL recoloring to the options label in the roller extension. */
void lv_roller_set_options_recolor(lv_obj_t *param_1,undefined4 param_2)

{
  int iVar1;
  
  iVar1 = lv_obj_get_ext_attr(param_1);
  lv_label_set_recolor((lv_obj_t *)(*(undefined4 *)(iVar1 + 0x30)),param_2);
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

#endif
