/*
 * Application helpers for aligning existing LVGL widgets.
 */

#include "lv_utils.h"
#include "ui_handle.h"

/* Stock v2.17 routines retained for porting review. */

/* The RGB565 values are the low halfwords of the stock ROM words. */
typedef struct {
  uint16_t background;
  uint16_t text;
  uint16_t image;
} list_row_palette_t;

/* Stock ROM 0x080584EC. */
static const list_row_palette_t released_menu_row = {0x1187, 0xffff, 0xffff};
static const list_row_palette_t pressed_menu_row = {0x3bcc, 0xffff, 0xffff};
static const uint16_t menu_background = 0x1187;
static const uint16_t menu_scroll_background = 0x3bcc;

/* Stock ROM 0x080586CC, with zeros supplied by the Thumb initializer. */
static const list_row_palette_t released_popup_row = {0, 0xffff, 0xffff};
static const list_row_palette_t pressed_popup_row = {0xffff, 0, 0};
static const uint16_t popup_scroll_background = 0x3bcc;

/* Four zero-initialized styles at 0x2000CCF4, stride 0x3C in stock LVGL. */
menu_list_styles_t shared_menu_list_styles;

static void initialize_list_row_style(lv_style_t *style, const lv_style_t *base,
                                      const lv_font_t *font, const list_row_palette_t *colors,
                                      lv_coord_t right_padding);
static void initialize_list_area_style(lv_style_t *style, const lv_style_t *base, uint16_t color);

/* Align the Charge Setting values and captions to their visible list rows. */
void realign_charge_setting_row_labels(void)

{
  uint8_t row_index;
  
  lv_obj_align((lv_obj_t *)(*DAT_0801bc68),(lv_obj_t *)(*DAT_0801bc64),LV_ALIGN_IN_RIGHT_MID,-10,0);
  lv_obj_align((lv_obj_t *)(*battery_cell_value_label_slot_0801bc6c),(lv_obj_t *)(DAT_0801bc64[1]),LV_ALIGN_IN_RIGHT_MID,-5,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bc70),(lv_obj_t *)(DAT_0801bc64[2]),LV_ALIGN_IN_RIGHT_MID,-10,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bc74),(lv_obj_t *)(DAT_0801bc64[3]),LV_ALIGN_IN_RIGHT_MID,-10,0);
  if (*(char *)(DAT_0801bc78 + 5) != '\0') {
    lv_obj_align((lv_obj_t *)(*DAT_0801bc7c),(lv_obj_t *)(DAT_0801bc64[5]),LV_ALIGN_IN_RIGHT_MID,-10,0);
  }
  if (*(char *)(DAT_0801bc78 + 6) != '\0') {
    lv_obj_align((lv_obj_t *)(*DAT_0801bc80),(lv_obj_t *)(DAT_0801bc64[6]),LV_ALIGN_IN_RIGHT_MID,-10,0);
  }
  if (*(char *)(DAT_0801bc78 + 4) != '\0') {
    lv_obj_align((lv_obj_t *)(*DAT_0801bc84),(lv_obj_t *)(DAT_0801bc64[4]),LV_ALIGN_IN_RIGHT_MID,-10,0);
  }
  if (*(char *)(DAT_0801bc78 + 7) != '\0') {
    lv_obj_align((lv_obj_t *)(*DAT_0801bc88),(lv_obj_t *)(DAT_0801bc64[7]),LV_ALIGN_IN_RIGHT_MID,-5,0);
  }
  if (*(char *)(DAT_0801bc78 + 8) != '\0') {
    lv_obj_align((lv_obj_t *)(*DAT_0801bc8c),(lv_obj_t *)(DAT_0801bc64[8]),LV_ALIGN_IN_RIGHT_MID,-10,0);
  }
  for (row_index = 0; row_index < 10; row_index++) {
    if (*(char *)(DAT_0801bc78 + row_index) != '\0') {
      lv_obj_align((lv_obj_t *)(*(undefined4 *)(DAT_0801bc90 + row_index * 4)),(lv_obj_t *)(DAT_0801bc64[row_index]),LV_ALIGN_IN_LEFT_MID,0,0);
    }
  }
  return;
}

/* 0x0801BC94 - Align the safety timer, capacity, trickle charge and holding
 * voltage values to their End of Charge rows. */
void realign_end_of_charge_value_labels(void)
{
  for (uint8_t row = TASK_PARAMETERS_ROW_SAFETY_TIMER; row < TASK_PARAMETERS_ROW_BACK; row++) {
    lv_obj_align(stock_task_parameters_menu->value_labels[row], stock_task_parameters_rows[row],
                 LV_ALIGN_IN_RIGHT_MID, 0, 0);
  }
}

/* 0x0801BD00 - Align the five setting values to their respective list rows. */
void realign_preference_value_labels(void)

{
  lv_obj_align((lv_obj_t *)(*DAT_0801bd70),(lv_obj_t *)(*DAT_0801bd6c),LV_ALIGN_IN_RIGHT_MID,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bd74),(lv_obj_t *)(DAT_0801bd6c[1]),LV_ALIGN_IN_RIGHT_MID,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bd78),(lv_obj_t *)(DAT_0801bd6c[2]),LV_ALIGN_IN_RIGHT_MID,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bd7c),(lv_obj_t *)(DAT_0801bd6c[3]),LV_ALIGN_IN_RIGHT_MID,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bd80),(lv_obj_t *)(DAT_0801bd6c[4]),LV_ALIGN_IN_RIGHT_MID,0,0);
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

/* 0x0801A888 - Populate the four styles shared by the application menus. */
void init_shared_menu_list_styles(const lv_font_t *menu_font)
{
  initialize_list_row_style(&shared_menu_list_styles.released_row, &lv_style_btn_rel,
                            menu_font, &released_menu_row, 0);
  initialize_list_row_style(&shared_menu_list_styles.pressed_row, &lv_style_btn_pr,
                            menu_font, &pressed_menu_row, 5);
  initialize_list_area_style(&shared_menu_list_styles.background, &lv_style_pretty_color,
                             menu_background);
  initialize_list_area_style(&shared_menu_list_styles.scrollable, &lv_style_pretty,
                             menu_scroll_background);
  shared_menu_list_styles.scrollable.body.padding.inner = 0;
}

/* 0x0801A9CC - The input-source popup uses its own palette and style objects. */
void init_dc_input_source_popup_list_styles(menu_list_styles_t *styles, const lv_font_t *menu_font)
{
  initialize_list_row_style(&styles->released_row, &lv_style_btn_rel, menu_font,
                            &released_popup_row, 0);
  initialize_list_row_style(&styles->pressed_row, &lv_style_btn_pr, menu_font,
                            &pressed_popup_row, 5);
  initialize_list_area_style(&styles->background, &lv_style_pretty_color, 0);
  initialize_list_area_style(&styles->scrollable, &lv_style_pretty, popup_scroll_background);
  styles->scrollable.body.padding.inner = 0;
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

/* These fields match the RGB565 lv_style_t offsets in the stock initializer. */
static void initialize_list_row_style(lv_style_t *style, const lv_style_t *base,
                                      const lv_font_t *font, const list_row_palette_t *colors,
                                      lv_coord_t right_padding)
{
  lv_style_copy(style, base);
  style->body.main_color.full = colors->background;
  style->body.grad_color = style->body.main_color;
  style->body.opa = LV_OPA_COVER;
  style->body.radius = 0;
  style->text.color.full = colors->text;
  style->text.font = font;
  style->text.line_space = 0;
  style->body.border.part = LV_BORDER_NONE;
  style->body.padding.top = 3;
  style->body.padding.bottom = 3;
  style->body.padding.left = 5;
  style->body.padding.right = right_padding;
  style->image.color.full = colors->image;
}

static void initialize_list_area_style(lv_style_t *style, const lv_style_t *base, uint16_t color)
{
  lv_style_copy(style, base);
  style->body.radius = 0;
  style->body.main_color.full = color;
  style->body.grad_color = style->body.main_color;
  style->body.padding.top = 0;
  style->body.padding.bottom = 0;
  style->body.padding.left = 0;
  style->body.padding.right = 0;
  style->body.border.width = 0;
}
