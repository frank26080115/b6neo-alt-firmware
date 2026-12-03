/*
 * Application helpers for aligning existing LVGL widgets.
 */

#include "lv_utils.h"

/* Stock v2.17 routines retained for porting review. */
#if 0

/* Align the Charge Setting values and captions to their visible list rows. */
void realign_charge_setting_row_labels(void)

{
  uint uVar1;
  
  lv_obj_align((lv_obj_t *)(*DAT_0801bc68),(lv_obj_t *)(*DAT_0801bc64),8,0xfffffff6,0);
  lv_obj_align((lv_obj_t *)(*battery_cell_value_label_slot_0801bc6c),(lv_obj_t *)(DAT_0801bc64[1]),8,0xfffffffb,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bc70),(lv_obj_t *)(DAT_0801bc64[2]),8,0xfffffff6,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bc74),(lv_obj_t *)(DAT_0801bc64[3]),8,0xfffffff6,0);
  if (*(char *)(DAT_0801bc78 + 5) != '\0') {
    lv_obj_align((lv_obj_t *)(*DAT_0801bc7c),(lv_obj_t *)(DAT_0801bc64[5]),8,0xfffffff6,0);
  }
  if (*(char *)(DAT_0801bc78 + 6) != '\0') {
    lv_obj_align((lv_obj_t *)(*DAT_0801bc80),(lv_obj_t *)(DAT_0801bc64[6]),8,0xfffffff6,0);
  }
  if (*(char *)(DAT_0801bc78 + 4) != '\0') {
    lv_obj_align((lv_obj_t *)(*DAT_0801bc84),(lv_obj_t *)(DAT_0801bc64[4]),8,0xfffffff6,0);
  }
  if (*(char *)(DAT_0801bc78 + 7) != '\0') {
    lv_obj_align((lv_obj_t *)(*DAT_0801bc88),(lv_obj_t *)(DAT_0801bc64[7]),8,0xfffffffb,0);
  }
  if (*(char *)(DAT_0801bc78 + 8) != '\0') {
    lv_obj_align((lv_obj_t *)(*DAT_0801bc8c),(lv_obj_t *)(DAT_0801bc64[8]),8,0xfffffff6,0);
  }
  for (uVar1 = 0; uVar1 < 10; uVar1 = uVar1 + 1 & 0xff) {
    if (*(char *)(DAT_0801bc78 + uVar1) != '\0') {
      lv_obj_align((lv_obj_t *)(*(undefined4 *)(DAT_0801bc90 + uVar1 * 4)),(lv_obj_t *)(DAT_0801bc64[uVar1]),7,0,0);
    }
  }
  return;
}

/* 0x0801BC94 - Align the safety timer, capacity, trickle charge and holding
 * voltage values to their End of Charge rows. */
void realign_end_of_charge_value_labels(void)

{
  lv_obj_align((lv_obj_t *)(*DAT_0801bcf0),(lv_obj_t *)(*DAT_0801bcec),8,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bcf4),(lv_obj_t *)(DAT_0801bcec[1]),8,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bcf8),(lv_obj_t *)(DAT_0801bcec[2]),8,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bcfc),(lv_obj_t *)(DAT_0801bcec[3]),8,0,0);
  return;
}

/* 0x0801BD00 - Align the five setting values to their respective list rows. */
void realign_preference_value_labels(void)

{
  lv_obj_align((lv_obj_t *)(*DAT_0801bd70),(lv_obj_t *)(*DAT_0801bd6c),8,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bd74),(lv_obj_t *)(DAT_0801bd6c[1]),8,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bd78),(lv_obj_t *)(DAT_0801bd6c[2]),8,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bd7c),(lv_obj_t *)(DAT_0801bd6c[3]),8,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bd80),(lv_obj_t *)(DAT_0801bd6c[4]),8,0,0);
  return;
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

/* 0x080106FC - Prepare styles for the confirmation message box and its buttons. */
undefined8 init_confirmation_mbox_styles(int param_1,undefined2 param_2,undefined4 param_3,undefined4 param_4)

{
  undefined4 uVar1;
  undefined2 uVar2;
  undefined2 uStack_22;

  lv_style_copy(param_1,DAT_080107cc,param_3,param_4,(short)param_1,param_2,param_3,param_4);
  *(short *)(param_1 + 2) = (short)*DAT_080107d0;
  *(undefined2 *)(param_1 + 4) = *(undefined2 *)(param_1 + 2);
  *(undefined2 *)(param_1 + 6) = 10;
  *(undefined2 *)(param_1 + 0xc) = 0;
  *(short *)(param_1 + 10) = (short)DAT_080107d0[1];
  *(undefined2 *)(param_1 + 0x10) = *(undefined2 *)(param_1 + 10);
  *(undefined2 *)(param_1 + 0x12) = 6;
  *(undefined2 *)(param_1 + 0x16) = 5;
  *(undefined2 *)(param_1 + 0x18) = 5;
  *(undefined2 *)(param_1 + 0x1e) = 10;
  uVar2 = (undefined2)DAT_080107d0[2];
  uStack_22 = (undefined2)((uint)DAT_080107d0[2] >> 0x10);
  *(undefined2 *)(param_1 + 0x20) = uVar2;
  *(undefined4 *)(param_1 + 0x24) = DAT_080107d4;
  lv_style_copy(param_1 + 0x3c,DAT_080107d8);
  *(undefined2 *)(param_1 + 0x52) = 0;
  *(undefined2 *)(param_1 + 0x56) = 0;
  *(undefined2 *)(param_1 + 0x58) = 0;
  *(undefined2 *)(param_1 + 0x54) = 0;
  *(undefined2 *)(param_1 + 0x5a) = 0x14;
  *(undefined2 *)(param_1 + 0x42) = 0x7c18;
  lv_style_copy(param_1 + 0x78,DAT_080107dc);
  *(undefined1 *)(param_1 + 0x86) = 0xf;
  *(undefined2 *)(param_1 + 0x84) = 2;
  *(undefined2 *)(param_1 + 0x82) = *(undefined2 *)(param_1 + 10);
  lv_style_copy(param_1 + 0xb4,param_1 + 0x78);
  *(undefined1 *)(param_1 + 0xbc) = 0xff;
  *(undefined1 *)(param_1 + 0xc2) = 0xf;
  uVar1 = DAT_080107d0[3];
  *(short *)(param_1 + 0xb6) = (short)uVar1;
  *(undefined2 *)(param_1 + 0xb8) = *(undefined2 *)(param_1 + 0xb6);
  *(undefined4 *)(param_1 + 0xd8) = DAT_080107d4;
  return CONCAT26(uStack_22,CONCAT24(uVar2,uVar1));
}

/* 0x0801A888 - Prepare the shared list styles using the supplied font. The DC Input Source popup reuses their templates in a private style block. */
void init_shared_menu_list_styles(undefined4 menu_font)

{
  int iVar1;
  undefined2 local_28;
  undefined2 local_24;
  undefined2 local_20;
  undefined2 local_1c;
  undefined2 local_18;
  undefined2 local_14;
  undefined2 local_10;
  undefined2 local_c;

  lv_style_copy(DAT_0801a9ac,DAT_0801a9a8);
  iVar1 = DAT_0801a9ac;
  local_c = (undefined2)*DAT_0801a9b0;
  *(undefined2 *)(DAT_0801a9ac + 2) = local_c;
  *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
  *(undefined1 *)(iVar1 + 8) = 0xff;
  *(undefined2 *)(iVar1 + 6) = 0;
  iVar1 = DAT_0801a9ac;
  local_10 = (undefined2)DAT_0801a9b0[1];
  *(undefined2 *)(DAT_0801a9ac + 0x20) = local_10;
  *(undefined4 *)(iVar1 + 0x24) = menu_font;
  *(undefined2 *)(iVar1 + 0x2a) = 0;
  *(undefined1 *)(iVar1 + 0xe) = 0;
  *(undefined2 *)(iVar1 + 0x16) = 3;
  *(undefined2 *)(iVar1 + 0x18) = 3;
  *(undefined2 *)(iVar1 + 0x1a) = 5;
  *(undefined2 *)(iVar1 + 0x1c) = 0;
  local_14 = (undefined2)DAT_0801a9b0[2];
  *(undefined2 *)(DAT_0801a9ac + 0x30) = local_14;
  lv_style_copy(DAT_0801a9b8,DAT_0801a9b4);
  iVar1 = DAT_0801a9b8;
  local_18 = (undefined2)DAT_0801a9b0[3];
  *(undefined2 *)(DAT_0801a9b8 + 2) = local_18;
  *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
  *(undefined1 *)(iVar1 + 8) = 0xff;
  *(undefined2 *)(iVar1 + 6) = 0;
  iVar1 = DAT_0801a9b8;
  local_1c = (undefined2)DAT_0801a9b0[4];
  *(undefined2 *)(DAT_0801a9b8 + 0x20) = local_1c;
  *(undefined4 *)(iVar1 + 0x24) = menu_font;
  *(undefined2 *)(iVar1 + 0x2a) = 0;
  *(undefined1 *)(iVar1 + 0xe) = 0;
  *(undefined2 *)(iVar1 + 0x16) = 3;
  *(undefined2 *)(iVar1 + 0x18) = 3;
  *(undefined2 *)(iVar1 + 0x1a) = 5;
  *(undefined2 *)(iVar1 + 0x1c) = 5;
  local_20 = (undefined2)DAT_0801a9b0[5];
  *(undefined2 *)(DAT_0801a9b8 + 0x30) = local_20;
  lv_style_copy(DAT_0801a9c0,DAT_0801a9bc);
  *(undefined2 *)(DAT_0801a9c0 + 6) = 0;
  iVar1 = DAT_0801a9c0;
  local_24 = (undefined2)DAT_0801a9b0[6];
  *(undefined2 *)(DAT_0801a9c0 + 2) = local_24;
  *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
  *(undefined2 *)(iVar1 + 0x1a) = 0;
  *(undefined2 *)(iVar1 + 0x1c) = 0;
  *(undefined2 *)(iVar1 + 0x16) = 0;
  *(undefined2 *)(iVar1 + 0x18) = 0;
  *(undefined2 *)(iVar1 + 0xc) = 0;
  lv_style_copy(DAT_0801a9c8,DAT_0801a9c4);
  *(undefined2 *)(DAT_0801a9c8 + 6) = 0;
  iVar1 = DAT_0801a9c8;
  local_28 = (undefined2)DAT_0801a9b0[7];
  *(undefined2 *)(DAT_0801a9c8 + 2) = local_28;
  *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
  *(undefined2 *)(iVar1 + 0x1a) = 0;
  *(undefined2 *)(iVar1 + 0x1c) = 0;
  *(undefined2 *)(iVar1 + 0x16) = 0;
  *(undefined2 *)(iVar1 + 0x18) = 0;
  *(undefined2 *)(iVar1 + 0x1e) = 0;
  *(undefined2 *)(iVar1 + 0xc) = 0;
  return;
}

/* 0x0801A9CC (FUN_0801a9cc) - Initialize the popup list style block using the same four templates as init_shared_menu_list_styles and a separate palette. */
int init_dc_input_source_popup_list_styles(int style_block,undefined4 menu_font)

{
  undefined4 uVar1;
  undefined2 local_2c;
  undefined2 local_24;
  undefined2 local_20;
  undefined2 local_1c;

  uVar1 = *dc_input_source_popup_list_palette_0801ab10;
  lv_style_copy(style_block,menu_released_style_template_addr_0801ab14); /* +0x00, released list row */
  *(undefined2 *)(style_block + 2) = 0;
  *(undefined2 *)(style_block + 4) = *(undefined2 *)(style_block + 2);
  *(undefined1 *)(style_block + 8) = 0xff;
  *(undefined2 *)(style_block + 6) = 0;
  local_1c = (undefined2)dc_input_source_popup_list_palette_0801ab10[1];
  *(undefined2 *)(style_block + 0x20) = local_1c;
  *(undefined4 *)(style_block + 0x24) = menu_font;
  *(undefined2 *)(style_block + 0x2a) = 0;
  *(undefined1 *)(style_block + 0xe) = 0;
  *(undefined2 *)(style_block + 0x16) = 3;
  *(undefined2 *)(style_block + 0x18) = 3;
  *(undefined2 *)(style_block + 0x1a) = 5;
  *(undefined2 *)(style_block + 0x1c) = 0;
  local_20 = (undefined2)dc_input_source_popup_list_palette_0801ab10[2];
  *(undefined2 *)(style_block + 0x30) = local_20;
  lv_style_copy(style_block + 0x3c,menu_pressed_style_template_addr_0801ab18); /* +0x3C, pressed list row */
  local_2c = (undefined2)uVar1;
  *(undefined2 *)(style_block + 0x3e) = local_2c;
  *(undefined2 *)(style_block + 0x40) = *(undefined2 *)(style_block + 0x3e);
  *(undefined1 *)(style_block + 0x44) = 0xff;
  *(undefined2 *)(style_block + 0x42) = 0;
  *(undefined2 *)(style_block + 0x5c) = 0;
  *(undefined4 *)(style_block + 0x60) = menu_font;
  *(undefined2 *)(style_block + 0x66) = 0;
  *(undefined1 *)(style_block + 0x4a) = 0;
  *(undefined2 *)(style_block + 0x52) = 3;
  *(undefined2 *)(style_block + 0x54) = 3;
  *(undefined2 *)(style_block + 0x56) = 5;
  *(undefined2 *)(style_block + 0x58) = 5;
  *(undefined2 *)(style_block + 0x6c) = 0;
  lv_style_copy(style_block + 0x78,menu_background_style_template_addr_0801ab1c); /* +0x78, list background */
  *(undefined2 *)(style_block + 0x7e) = 0;
  *(undefined2 *)(style_block + 0x7a) = 0;
  *(undefined2 *)(style_block + 0x7c) = *(undefined2 *)(style_block + 0x7a);
  *(undefined2 *)(style_block + 0x92) = 0;
  *(undefined2 *)(style_block + 0x94) = 0;
  *(undefined2 *)(style_block + 0x8e) = 0;
  *(undefined2 *)(style_block + 0x90) = 0;
  *(undefined2 *)(style_block + 0x84) = 0;
  lv_style_copy(style_block + 0xb4,menu_scrollable_style_template_addr_0801ab20); /* +0xB4, scrollable area */
  *(undefined2 *)(style_block + 0xba) = 0;
  local_24 = (undefined2)dc_input_source_popup_list_palette_0801ab10[3];
  *(undefined2 *)(style_block + 0xb6) = local_24;
  *(undefined2 *)(style_block + 0xb8) = *(undefined2 *)(style_block + 0xb6);
  *(undefined2 *)(style_block + 0xce) = 0;
  *(undefined2 *)(style_block + 0xd0) = 0;
  *(undefined2 *)(style_block + 0xca) = 0;
  *(undefined2 *)(style_block + 0xcc) = 0;
  *(undefined2 *)(style_block + 0xd2) = 0;
  *(undefined2 *)(style_block + 0xc0) = 0;
  return style_block + 0xb4; /* Inferred return value, ignored by the popup builder. */
}

void init_main_screen_fault_overlay_styles(undefined2 param_1,undefined4 param_2)

{
  int iVar1;
  undefined2 local_1c;
  undefined2 local_18;
  undefined2 local_14;

  lv_style_copy(DAT_0801d6a4,DAT_0801d6a0);
  iVar1 = DAT_0801d6a4;
  *(undefined2 *)(DAT_0801d6a4 + 2) = param_1;
  *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
  lv_style_copy(DAT_0801d6ac,DAT_0801d6a8);
  *(undefined4 *)(DAT_0801d6ac + 0x24) = param_2;
  local_14 = (undefined2)*DAT_0801d6b0;
  *(undefined2 *)(DAT_0801d6ac + 0x20) = local_14;
  lv_style_copy(DAT_0801d6b4,DAT_0801d6a8);
  *(undefined4 *)(DAT_0801d6b4 + 0x24) = DAT_0801d6b8;
  local_18 = (undefined2)DAT_0801d6b0[1];
  *(undefined2 *)(DAT_0801d6b4 + 0x20) = local_18;
  lv_style_copy(DAT_0801d6c0,DAT_0801d6bc);
  *(undefined4 *)(DAT_0801d6c0 + 0x24) = DAT_0801d6b8;
  local_1c = (undefined2)DAT_0801d6b0[2];
  *(undefined2 *)(DAT_0801d6c0 + 0x20) = local_1c;
  return;
}

void init_output_validation_fault_dialog_style(undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  int iVar1;

  lv_style_copy(DAT_0802a1c4,DAT_0802a1c0,param_3,param_4,param_2,param_3,param_4);
  iVar1 = DAT_0802a1c4;
  *(short *)(DAT_0802a1c4 + 2) = (short)*DAT_0802a1c8;
  *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
  *(undefined2 *)(iVar1 + 6) = 5;
  iVar1 = DAT_0802a1c4;
  *(short *)(DAT_0802a1c4 + 10) = (short)DAT_0802a1c8[1];
  *(undefined1 *)(iVar1 + 0xe) = 0xf;
  *(undefined2 *)(iVar1 + 0xc) = 2;
  *(undefined1 *)(iVar1 + 0xf) = 0xff;
  *(undefined2 *)(iVar1 + 0x16) = 2;
  *(undefined2 *)(iVar1 + 0x18) = 2;
  *(undefined2 *)(iVar1 + 0x1a) = 5;
  *(undefined2 *)(iVar1 + 0x1a) = 5;
  iVar1 = DAT_0802a1c4;
  *(short *)(DAT_0802a1c4 + 0x20) = (short)DAT_0802a1c8[2];
  *(undefined4 *)(iVar1 + 0x24) = DAT_0802a1cc;
  return;
}

void set_object_style_line_color(lv_obj_t *param_1,int param_2,undefined2 param_3,undefined4 param_4)

{
  *(undefined2 *)(param_2 + 0x34) = param_3;
  lv_obj_set_style_wrapper_17(param_1,0,param_2,param_4,param_1,param_2);
  return;
}

void init_charge_start_fault_dialog_style(undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  int iVar1;

  lv_style_copy(DAT_0803a9fc,DAT_0803a9f8,param_3,param_4,param_2,param_3,param_4);
  iVar1 = DAT_0803a9fc;
  *(short *)(DAT_0803a9fc + 2) = (short)*DAT_0803aa00;
  *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
  *(undefined2 *)(iVar1 + 6) = 5;
  iVar1 = DAT_0803a9fc;
  *(short *)(DAT_0803a9fc + 10) = (short)DAT_0803aa00[1];
  *(undefined1 *)(iVar1 + 0xe) = 0xf;
  *(undefined2 *)(iVar1 + 0xc) = 2;
  *(undefined1 *)(iVar1 + 0xf) = 0xff;
  *(undefined2 *)(iVar1 + 0x16) = 2;
  *(undefined2 *)(iVar1 + 0x18) = 2;
  *(undefined2 *)(iVar1 + 0x1a) = 5;
  *(undefined2 *)(iVar1 + 0x1a) = 5;
  iVar1 = DAT_0803a9fc;
  *(short *)(DAT_0803a9fc + 0x20) = (short)DAT_0803aa00[2];
  *(undefined4 *)(iVar1 + 0x24) = DAT_0803aa04;
  return;
}

void set_object_style_background_color(lv_obj_t *param_1,int param_2,undefined4 param_3,undefined4 param_4)

{
  undefined2 local_10;

  local_10 = (undefined2)param_3;
  *(undefined2 *)(param_2 + 2) = local_10;
  *(undefined2 *)(param_2 + 4) = local_10;
  lv_obj_set_style(param_1,param_2,param_3,param_4,param_1,param_2);
  return;
}

void set_object_style_background_opacity(lv_obj_t *param_1,int param_2,undefined1 param_3)

{
  *(undefined1 *)(param_2 + 8) = param_3;
  lv_obj_set_style(param_1,param_2);
  return;
}

#endif
