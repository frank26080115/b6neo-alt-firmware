/*
 * LVGL screens and dialogs.
 *
 * Build the screen hierarchy and populate it from charger and settings state.
 * Handle user interactions in ui_handle.c and display transfers in middle/lcd.c.
 * Run LVGL updates from the UI service context.
 */

#include "screens.h"

/* Stock v2.17 routines retained for porting review. */
#if 0

void initialize_and_register_screens(void)

{
  create_screen_containers();
  register_application_screens();
  return;
}

void initialize_screen_manager(void)

{
  undefined4 *puVar1;

  puVar1 = DAT_0803f898;
  *DAT_0803f898 = allocate_screen_manager_tables_ptr_0803f894;
  puVar1[1] = DAT_0803f89c;
  puVar1[4] = register_screen_callbacks_ptr_0803f8a0;
  puVar1[5] = clear_screen_registration_ptr_0803f8a4;
  puVar1[6] = push_screen_and_request_transition_ptr_0803f8a8;
  puVar1[7] = pop_screen_and_request_transition_ptr_0803f8ac;
  puVar1[0xf] = pop_two_screens_and_request_transition_ptr_0803f8b0;
  puVar1[8] = request_screen_transition_ptr_0803f8b4;
  puVar1[9] = DAT_0803f8b8;
  puVar1[10] = DAT_0803f8bc;
  puVar1[0xb] = DAT_0803f8c0;
  allocate_screen_manager_tables(0x10,0xb);
  return;
}

void refresh_charge_setting_menu_highlight(void)

{
  int iVar1;
  int iVar2;
  undefined2 local_10;
  undefined2 local_c;

  iVar2 = lv_list_get_btn_selected((lv_obj_t *)(*DAT_0803fd68));
  iVar1 = DAT_0803fd74;
  if (*DAT_0803fd6c == '\0') {
    local_c = (undefined2)DAT_0803fd70[2];
    *(undefined2 *)(DAT_0803fd74 + 2) = local_c;
    *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
    iVar1 = DAT_0803fd74;
    if (*(int *)(DAT_0803fd78 + 0x24) == iVar2) {
      local_10 = (undefined2)DAT_0803fd70[3];
      *(undefined2 *)(DAT_0803fd74 + 2) = local_10;
      *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
    }
  }
  else {
    local_c = (undefined2)*DAT_0803fd70;
    *(undefined2 *)(DAT_0803fd74 + 2) = local_c;
    *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
    iVar1 = DAT_0803fd74;
    if (((*(int *)(DAT_0803fd78 + 0x14) == iVar2) || (*(int *)(DAT_0803fd78 + 0x18) == iVar2)) ||
       (*(int *)(DAT_0803fd78 + 0x28) == iVar2)) {
      local_10 = (undefined2)DAT_0803fd70[1];
      *(undefined2 *)(DAT_0803fd74 + 2) = local_10;
      *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
    }
  }
  lv_list_set_style((lv_obj_t *)(*DAT_0803fd68),5,DAT_0803fd74);
  return;
}

/* 0x0803FD7C - Adjust the selected-row background in the Preference list. */
void refresh_preference_menu_highlight(void)

{
  int iVar1;
  undefined2 local_10;

  lv_list_get_btn_selected((lv_obj_t *)(*DAT_0803fdb4));
  iVar1 = DAT_0803fdc0;
  if (*(char *)(DAT_0803fdb8 + 4) != '\0') {
    local_10 = (undefined2)*DAT_0803fdbc;
    *(undefined2 *)(DAT_0803fdc0 + 2) = local_10;
    *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
    lv_list_set_style((lv_obj_t *)(*DAT_0803fdb4),5,iVar1);
  }
  return;
}

/* 0x0802C030 - Draw the battery gauge from a five-point outline, a terminal and four fill bars.
 * The battery icon is visible on the dashboard illustrated on manual p. 13. */
void build_main_battery_icon(lv_obj_t *screen_panel,undefined2 gauge_background_rgb565,undefined4 *gauge_state)

{
  int iVar1;
  lv_obj_t *uVar2;
  undefined4 uVar3;
  undefined2 local_34;
  undefined2 local_30;
  undefined2 local_2c;
  undefined2 local_28;
  undefined2 local_24;

  iVar1 = DAT_0802c210;
  lv_style_copy(DAT_0802c210,DAT_0802c214);
  *(undefined2 *)(iVar1 + 2) = gauge_background_rgb565;
  *(undefined2 *)(iVar1 + 4) = gauge_background_rgb565;
  *(undefined2 *)(iVar1 + 6) = 0x1e;
  uVar2 = lv_obj_create(screen_panel,0);
  gauge_state[0x62] = uVar2;
  uVar3 = gauge_state[0x62];
  lv_obj_set_style((lv_obj_t *)(uVar3),iVar1);
  lv_obj_set_size((lv_obj_t *)(uVar3),0x96,0x3c);
  lv_obj_align((lv_obj_t *)(uVar3),screen_panel,1,0xffffffe2,3);
  uVar2 = lv_obj_create((lv_obj_t *)(uVar3),0);
  gauge_state[0x40] = uVar2;
  uVar2 = lv_line_create((lv_obj_t *)(uVar3),0);
  gauge_state[0x50] = uVar2;
  lv_style_copy(gauge_state + 0x41,DAT_0802c214);
  local_24 = (undefined2)*DAT_0802c218;
  *(undefined2 *)((int)gauge_state + 0x106) = local_24;
  local_28 = (undefined2)DAT_0802c218[1];
  *(undefined2 *)(gauge_state + 0x42) = local_28;
  lv_obj_set_size((lv_obj_t *)(gauge_state[0x40]),0x10,5);
  lv_obj_align((lv_obj_t *)(gauge_state[0x40]),(lv_obj_t *)(uVar3),1,0x30,5);
  lv_obj_set_style((lv_obj_t *)(gauge_state[0x40]),gauge_state + 0x41);
  lv_style_copy(gauge_state + 0x51,DAT_0802c214);
  local_2c = (undefined2)DAT_0802c218[2];
  *(undefined2 *)(gauge_state + 0x5e) = local_2c;
  *(undefined2 *)((int)gauge_state + 0x17a) = 2;
  *(undefined1 *)((int)gauge_state + 0x17d) = 0;
  lv_line_set_points((lv_obj_t *)(gauge_state[0x50]),main_battery_icon_outline_points_0802c21c,5);
  lv_obj_set_style_wrapper_17((lv_obj_t *)(gauge_state[0x50]),0,gauge_state + 0x51);
  uVar2 = lv_obj_create((lv_obj_t *)(uVar3),0);
  *gauge_state = uVar2;
  lv_style_copy(gauge_state + 4,DAT_0802c214);
  local_30 = (undefined2)DAT_0802c218[3];
  *(undefined2 *)((int)gauge_state + 0x12) = local_30;
  local_34 = (undefined2)DAT_0802c218[4];
  *(undefined2 *)(gauge_state + 5) = local_34;
  *(undefined1 *)(gauge_state + 6) = 0xff;
  lv_style_copy(gauge_state + 0x13,gauge_state + 4);
  lv_style_copy(gauge_state + 0x22,gauge_state + 4);
  lv_style_copy(gauge_state + 0x31,gauge_state + 4);
  lv_obj_set_style((lv_obj_t *)(*gauge_state),gauge_state + 4);
  lv_obj_set_size((lv_obj_t *)(*gauge_state),0x18,7);
  lv_obj_align((lv_obj_t *)(*gauge_state),(lv_obj_t *)(gauge_state[0x40]),0xd,0,5);
  uVar2 = lv_obj_create((lv_obj_t *)(uVar3),(lv_obj_t *)(*gauge_state));
  gauge_state[1] = uVar2;
  uVar2 = lv_obj_create((lv_obj_t *)(uVar3),(lv_obj_t *)(*gauge_state));
  gauge_state[2] = uVar2;
  uVar2 = lv_obj_create((lv_obj_t *)(uVar3),(lv_obj_t *)(*gauge_state));
  gauge_state[3] = uVar2;
  lv_obj_align((lv_obj_t *)(gauge_state[1]),(lv_obj_t *)(*gauge_state),0xd,0,3);
  lv_obj_align((lv_obj_t *)(gauge_state[2]),(lv_obj_t *)(gauge_state[1]),0xd,0,3);
  lv_obj_align((lv_obj_t *)(gauge_state[3]),(lv_obj_t *)(gauge_state[2]),0xd,0,3);
  return;
}

/* 0x0802A1D0 - Build the shared fault message box for DC Power startup and Battery Meter checks. */
lv_obj_t *build_output_validation_fault_dialog(lv_obj_t *param_1)

{
  lv_obj_t *uVar1;
  undefined4 uVar2;
  uint unaff_r4;
  undefined1 auStack_e8 [200];
  
  FUN_0802a160();
  uVar1 = lv_mbox_create(param_1,0);
  FUN_0803f6bc(uVar1,1);
  if (*DAT_0802a2c4 != 0) {
    unaff_r4 = (uint)*DAT_0802a2c4;
  }
  if ((int)unaff_r4 < 0x17) {
    lv_mbox_set_text(uVar1,*(undefined4 *)
                        (localized_charger_fault_table_addr_0802a2cc + (uint)*(byte *)*DAT_0802a2c8 * 0x60 + (unaff_r4 - 1) * 4));
  }
  else {
    if (unaff_r4 == 0x17) {
      uVar2 = uint32_to_float32(*(undefined4 *)(DAT_0802a2d0 + 0x14));
      soft_float32_divide(uVar2,DAT_0802a2d4);
      float32_to_float64();
      sprintf_unbounded(auStack_e8,s__s_0_1fV_0802a2d8,
                   *(undefined4 *)(localized_charger_fault_table_addr_0802a2cc + (uint)*(byte *)*DAT_0802a2c8 * 0x60 + 0x58));
    }
    else {
      sprintf_unbounded(auStack_e8,s__s_0_1fV_0802a2d8,
                   *(undefined4 *)
                    (localized_charger_fault_table_addr_0802a2cc + (uint)*(byte *)*DAT_0802a2c8 * 0x60 + (unaff_r4 - 1) * 4));
    }
    lv_mbox_set_text(uVar1,auStack_e8);
  }
  lv_obj_set_width(uVar1,0xa0);
  lv_obj_set_height(uVar1,100);
  lv_obj_align(uVar1,param_1,0,0,0);
  lv_obj_set_event_cb(uVar1,DAT_0802a2e8);
  lv_mbox_set_style(uVar1,0,DAT_0802a2ec);
  return uVar1;
}

/* 0x08029DC8 - Build a warning for the selected cutoff setting. */
lv_obj_t *update_cutoffvoltagewarning_dialog(lv_obj_t *parent,int cutoff_setting)

{
  int style_base;
  undefined4 cutoff_mv_f32;
  undefined8 cutoff_volts_f64;
  undefined4 title_offset_y;
  lv_obj_t *cutoff_threshold_label;
  lv_obj_t *hazard_label;
  lv_obj_t *continue_prompt_label;
  lv_obj_t *ok_button;
  lv_obj_t *ok_label;
  undefined1 cutoff_text [12];
  lv_obj_t *warning_title_label;
  lv_obj_t *dialog;
  undefined4 ok_label_text_rgb565;
  undefined4 ok_button_bg_rgb565;
  undefined4 body_text_rgb565;
  undefined4 title_text_rgb565;
  undefined4 panel_border_rgb565;
  undefined4 panel_bg_rgb565;
  
  lv_style_copy(cutoff_warning_panel_style_addr_0802a064,DAT_0802a060);
  style_base = cutoff_warning_panel_style_addr_0802a064;
  panel_bg_rgb565 = *cutoff_warning_color_table_0802a068;
  *(undefined2 *)(cutoff_warning_panel_style_addr_0802a064 + 2) = (undefined2)panel_bg_rgb565;
  *(undefined2 *)(style_base + 4) = *(undefined2 *)(style_base + 2);
  *(undefined2 *)(style_base + 6) = 0;
  *(undefined2 *)(style_base + 0xc) = 2;
  style_base = cutoff_warning_panel_style_addr_0802a064;
  panel_border_rgb565 = cutoff_warning_color_table_0802a068[1];
  *(undefined2 *)(cutoff_warning_panel_style_addr_0802a064 + 10) = (undefined2)panel_border_rgb565;
  *(undefined2 *)(style_base + 0x10) = *(undefined2 *)(style_base + 10);
  *(undefined2 *)(style_base + 0x12) = 6;
  *(undefined2 *)(style_base + 0x16) = 10;
  *(undefined2 *)(style_base + 0x18) = 0xf;
  *(undefined2 *)(style_base + 0x1e) = 10;
  lv_style_copy(cutoff_warning_title_style_addr_0802a070,DAT_0802a06c);
  *(undefined4 *)(cutoff_warning_title_style_addr_0802a070 + 0x24) = DAT_0802a074;
  title_text_rgb565 = cutoff_warning_color_table_0802a068[2];
  *(undefined2 *)(cutoff_warning_title_style_addr_0802a070 + 0x20) = (undefined2)title_text_rgb565;
  lv_style_copy(cutoff_warning_body_style_addr_0802a078,DAT_0802a06c);
  *(undefined4 *)(cutoff_warning_body_style_addr_0802a078 + 0x24) = DAT_0802a07c;
  body_text_rgb565 = cutoff_warning_color_table_0802a068[3];
  *(undefined2 *)(cutoff_warning_body_style_addr_0802a078 + 0x20) = (undefined2)body_text_rgb565;
  dialog = lv_obj_create(parent,0);
  lv_obj_set_size(dialog,0x9a,100);
  lv_obj_set_style(dialog,cutoff_warning_panel_style_addr_0802a064);
  lv_obj_align(dialog,parent,0,0,0);
  warning_title_label = lv_label_create(dialog,0);
  lv_label_set_text_fmt(warning_title_label,&fmt_string_0802a088,
               *(undefined4 *)(cutoff_warning_title_table_0802a084 + (uint)*(byte *)*language_index_ptr_ptr_0802a080 * 4));
  lv_obj_set_style_wrapper_4(warning_title_label,0,cutoff_warning_title_style_addr_0802a070);
  title_offset_y = 4;
  lv_obj_align(warning_title_label,dialog,2,0,4);
  /* Values through 100 display as "-%dΔmV". Larger settings display as volts. */
  if (cutoff_setting < 0x65) {
    sprintf_unbounded(cutoff_text,&fmt_negative_delta_mv_0802a098,cutoff_setting);
  }
  else {
    cutoff_mv_f32 = int32_to_float32(cutoff_setting);
    soft_float32_divide(cutoff_mv_f32,millivolts_per_volt_f32_0802a08c);
    cutoff_volts_f64 = float32_to_float64();
    sprintf_unbounded(cutoff_text,s__0_2fV_0802a090,(int)cutoff_volts_f64,(int)((ulonglong)cutoff_volts_f64 >> 0x20),title_offset_y,cutoff_mv_f32
                );
  }
  /* Localized "Cutoff above %s risks" with the formatted cutoff. */
  cutoff_threshold_label = lv_label_create(dialog,0);
  lv_obj_set_size(cutoff_threshold_label,0x92,0);
  lv_label_set_align(cutoff_threshold_label,0);
  lv_obj_set_style_wrapper_4(cutoff_threshold_label,0,cutoff_warning_body_style_addr_0802a078);
  lv_label_set_text_fmt(cutoff_threshold_label,*(undefined4 *)(cutoff_threshold_warning_table_0802a0a0 + (uint)*(byte *)*language_index_ptr_ptr_0802a080 * 4),cutoff_text);
  lv_obj_align(cutoff_threshold_label,dialog,1,4,0x16);
  /* Localized "overheating,fire,or explosion." */
  hazard_label = lv_label_create(dialog,0);
  lv_obj_set_size(hazard_label,0x92,0);
  lv_label_set_align(hazard_label,0);
  lv_obj_set_style_wrapper_4(hazard_label,0,cutoff_warning_body_style_addr_0802a078);
  lv_label_set_text_fmt(hazard_label,&fmt_string_0802a088,*(undefined4 *)(cutoff_hazard_text_table_0802a0a4 + (uint)*(byte *)*language_index_ptr_ptr_0802a080 * 4))
  ;
  lv_obj_align(hazard_label,cutoff_threshold_label,0xc,0,0);
  /* Localized "Continue?" prompt. */
  continue_prompt_label = lv_label_create(dialog,0);
  lv_obj_set_size(continue_prompt_label,0x92,0);
  lv_label_set_align(continue_prompt_label,0);
  lv_obj_set_style_wrapper_4(continue_prompt_label,0,cutoff_warning_body_style_addr_0802a078);
  lv_label_set_text_fmt(continue_prompt_label,&fmt_string_0802a088,*(undefined4 *)(cutoff_continue_prompt_table_0802a0a8 + (uint)*(byte *)*language_index_ptr_ptr_0802a080 * 4))
  ;
  lv_obj_align(continue_prompt_label,hazard_label,0xc,0,0);
  lv_style_copy(cutoff_ok_button_style_addr_0802a0ac,DAT_0802a060);
  style_base = cutoff_ok_button_style_addr_0802a0ac;
  ok_button_bg_rgb565 = cutoff_warning_color_table_0802a068[4];
  *(undefined2 *)(cutoff_ok_button_style_addr_0802a0ac + 2) = (undefined2)ok_button_bg_rgb565;
  *(undefined2 *)(style_base + 4) = *(undefined2 *)(style_base + 2);
  *(undefined2 *)(style_base + 6) = 2;
  lv_style_copy(cutoff_ok_label_style_addr_0802a0b0,DAT_0802a060);
  *(undefined4 *)(cutoff_ok_label_style_addr_0802a0b0 + 0x24) = DAT_0802a074;
  ok_label_text_rgb565 = cutoff_warning_color_table_0802a068[5];
  *(undefined2 *)(cutoff_ok_label_style_addr_0802a0b0 + 0x20) = (undefined2)ok_label_text_rgb565;
  ok_button = lv_btn_create(dialog,0);
  lv_obj_set_size(ok_button,0x3c,0x10);
  lv_obj_set_style_wrapper_4(ok_button,0,cutoff_ok_button_style_addr_0802a0ac);
  ok_label = lv_label_create(ok_button,0);
  lv_label_set_text(ok_label,&cutoff_dialog_ok_text_0802a0b4);
  lv_obj_set_style_wrapper_4(ok_label,0,cutoff_ok_label_style_addr_0802a0b0);
  lv_obj_align(ok_button,dialog,5,0,0xfffffffc);
  return dialog;
}

/* 0x0802984C - Highlight the selected reference field or control, with a different color during editing. */
void refresh_voltage_calibration_selection_styles(void)

{
  char cVar1;
  undefined2 local_34;
  undefined2 local_30;
  undefined2 local_2c;
  undefined2 local_28;
  undefined2 local_24;
  undefined2 local_20;
  undefined2 local_1c;
  undefined2 local_18;
  undefined2 local_14;
  undefined2 local_10;
  
  local_10 = (undefined2)*DAT_08029b4c;
  local_14 = (undefined2)DAT_08029b4c[1];
  if (*(char *)(DAT_08029b50 + 0xa7) == '\0') {
    switch(*DAT_08029b54) {
    case '\0':
      if (*DAT_08029b58 == '\0') {
        *(undefined2 *)(DAT_08029b5c + 0x20) = local_10;
      }
      else {
        *(undefined2 *)(DAT_08029b5c + 0x20) = local_14;
      }
      lv_obj_refresh_style((lv_obj_t *)(*DAT_08029b60));
      local_18 = (undefined2)DAT_08029b4c[2];
      *(undefined2 *)(voltage_calibration_back_style_addr_08029b64 + 0x20) = local_18;
      lv_obj_refresh_style((lv_obj_t *)(*voltage_calibration_back_label_slot_08029b68));
      break;
    case '\x01':
      if (*DAT_08029b58 == '\0') {
        *(undefined2 *)(DAT_08029b5c + 0x5c) = local_10;
      }
      else {
        *(undefined2 *)(DAT_08029b5c + 0x5c) = local_14;
      }
      lv_obj_refresh_style((lv_obj_t *)(DAT_08029b60[1]));
      local_1c = (undefined2)DAT_08029b4c[3];
      *(undefined2 *)(DAT_08029b5c + 0x20) = local_1c;
      lv_obj_refresh_style((lv_obj_t *)(*DAT_08029b60));
      break;
    case '\x02':
      if (*DAT_08029b58 == '\0') {
        *(undefined2 *)(DAT_08029b5c + 0x98) = local_10;
      }
      else {
        *(undefined2 *)(DAT_08029b5c + 0x98) = local_14;
      }
      lv_obj_refresh_style((lv_obj_t *)(DAT_08029b60[2]));
      local_20 = (undefined2)DAT_08029b4c[4];
      *(undefined2 *)(DAT_08029b5c + 0x5c) = local_20;
      lv_obj_refresh_style((lv_obj_t *)(DAT_08029b60[1]));
      break;
    case '\x03':
      if (*DAT_08029b58 == '\0') {
        *(undefined2 *)(DAT_08029b5c + 0xd4) = local_10;
      }
      else {
        *(undefined2 *)(DAT_08029b5c + 0xd4) = local_14;
      }
      lv_obj_refresh_style((lv_obj_t *)(DAT_08029b60[3]));
      local_24 = (undefined2)DAT_08029b4c[5];
      *(undefined2 *)(DAT_08029b5c + 0x98) = local_24;
      lv_obj_refresh_style((lv_obj_t *)(DAT_08029b60[2]));
      break;
    case '\x04':
      if (*DAT_08029b58 == '\0') {
        *(undefined2 *)(DAT_08029b5c + 0x110) = local_10;
      }
      else {
        *(undefined2 *)(DAT_08029b5c + 0x110) = local_14;
      }
      lv_obj_refresh_style((lv_obj_t *)(DAT_08029b60[4]));
      local_28 = (undefined2)DAT_08029b4c[6];
      *(undefined2 *)(DAT_08029b5c + 0xd4) = local_28;
      lv_obj_refresh_style((lv_obj_t *)(DAT_08029b60[3]));
      break;
    case '\x05':
      if (*DAT_08029b58 == '\0') {
        *(undefined2 *)(DAT_08029b5c + 0x14c) = local_10;
      }
      else {
        *(undefined2 *)(DAT_08029b5c + 0x14c) = local_14;
      }
      lv_obj_refresh_style((lv_obj_t *)(DAT_08029b60[5]));
      local_2c = (undefined2)DAT_08029b4c[7];
      *(undefined2 *)(DAT_08029b5c + 0x110) = local_2c;
      lv_obj_refresh_style((lv_obj_t *)(DAT_08029b60[4]));
      break;
    case '\x06':
      if (*DAT_08029b58 == '\0') {
        *(undefined2 *)(voltage_calibration_play_style_addr_08029b6c + 0x20) = local_10;
      }
      else {
        *(undefined2 *)(voltage_calibration_play_style_addr_08029b6c + 0x20) = local_14;
      }
      lv_obj_refresh_style((lv_obj_t *)(*voltage_calibration_play_label_slot_08029b70));
      local_30 = (undefined2)DAT_08029b4c[8];
      *(undefined2 *)(DAT_08029b5c + 0x14c) = local_30;
      lv_obj_refresh_style((lv_obj_t *)(DAT_08029b60[5]));
      break;
    case '\a':
      if (*DAT_08029b58 == '\0') {
        *(undefined2 *)(voltage_calibration_back_style_addr_08029b64 + 0x20) = local_10;
      }
      else {
        *(undefined2 *)(voltage_calibration_back_style_addr_08029b64 + 0x20) = local_14;
      }
      lv_obj_refresh_style((lv_obj_t *)(*voltage_calibration_back_label_slot_08029b68));
      local_34 = (undefined2)DAT_08029b4c[9];
      *(undefined2 *)(voltage_calibration_play_style_addr_08029b6c + 0x20) = local_34;
      lv_obj_refresh_style((lv_obj_t *)(*voltage_calibration_play_label_slot_08029b70));
    }
  }
  else if (*(char *)(DAT_08029b50 + 0xa7) == '\x01') {
    cVar1 = *DAT_08029b54;
    if (cVar1 == '\0') {
      if (*DAT_08029b58 == '\0') {
        *(undefined2 *)(DAT_08029b5c + 0x188) = local_10;
      }
      else {
        *(undefined2 *)(DAT_08029b5c + 0x188) = local_14;
      }
      lv_obj_refresh_style((lv_obj_t *)(DAT_08029b60[6]));
      local_18 = (undefined2)DAT_08029b4c[10];
      *(undefined2 *)(voltage_calibration_back_style_addr_08029b64 + 0x20) = local_18;
      lv_obj_refresh_style((lv_obj_t *)(*voltage_calibration_back_label_slot_08029b68));
    }
    else if (cVar1 == '\x01') {
      if (*DAT_08029b58 == '\0') {
        *(undefined2 *)(voltage_calibration_play_style_addr_08029b6c + 0x20) = local_10;
      }
      else {
        *(undefined2 *)(voltage_calibration_play_style_addr_08029b6c + 0x20) = local_14;
      }
      lv_obj_refresh_style((lv_obj_t *)(*voltage_calibration_play_label_slot_08029b70));
      local_1c = (undefined2)DAT_08029b4c[0xb];
      *(undefined2 *)(DAT_08029b5c + 0x188) = local_1c;
      lv_obj_refresh_style((lv_obj_t *)(DAT_08029b60[6]));
    }
    else if (cVar1 == '\x02') {
      if (*DAT_08029b58 == '\0') {
        *(undefined2 *)(voltage_calibration_back_style_addr_08029b64 + 0x20) = local_10;
      }
      else {
        *(undefined2 *)(voltage_calibration_back_style_addr_08029b64 + 0x20) = local_14;
      }
      lv_obj_refresh_style((lv_obj_t *)(*voltage_calibration_back_label_slot_08029b68));
      local_20 = (undefined2)DAT_08029b4c[0xc];
      *(undefined2 *)(voltage_calibration_play_style_addr_08029b6c + 0x20) = local_20;
      lv_obj_refresh_style((lv_obj_t *)(*voltage_calibration_play_label_slot_08029b70));
    }
  }
  return;
}

/* 0x08029750 - Refresh the USB-C contract power, voltage and current labels.
 * The current is the reported contract limit. Live current comes from a separate sense path. */
void refresh_usb_pd_contract_display(void)

{
  undefined4 input_value_f32;
  undefined8 display_value_f64;
  const usb_pd_input_status_t *status = usb_pd_decoded_status_ptr_08029838;
  
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_08029814),&DAT_08029818,
               *(undefined4 *)(DAT_08029810 + (uint)*(byte *)*DAT_0802980c * 4));
  lv_label_set_text_fmt((lv_obj_t *)(DAT_08029814[1]),&DAT_08029818,
               *(undefined4 *)(DAT_0802981c + (uint)*(byte *)*DAT_0802980c * 4));
  lv_label_set_text_fmt((lv_obj_t *)(DAT_08029814[2]),&DAT_08029818,
               *(undefined4 *)(DAT_08029820 + (uint)*(byte *)*DAT_0802980c * 4));
  input_value_f32 = uint32_to_float32(*usb_pd_contract_power_mw_ptr_08029824);
  soft_float32_divide(input_value_f32,milliunits_per_unit_f32_08029828);
  display_value_f64 = float32_to_float64();
  lv_label_set_text_fmt((lv_obj_t *)(*usb_pd_power_voltage_current_labels_0802982c),s__0_2fW_08029830,(int)display_value_f64,(int)((ulonglong)display_value_f64 >> 0x20));
  input_value_f32 = uint32_to_float32(status->contract_voltage_mv);
  soft_float32_divide(input_value_f32,milliunits_per_unit_f32_08029828);
  display_value_f64 = float32_to_float64();
  lv_label_set_text_fmt((lv_obj_t *)(usb_pd_power_voltage_current_labels_0802982c[1]),s__0_2fV_0802983c,(int)display_value_f64,(int)((ulonglong)display_value_f64 >> 0x20));
  input_value_f32 = uint32_to_float32(status->contract_current_ma);
  soft_float32_divide(input_value_f32,milliunits_per_unit_f32_08029828);
  display_value_f64 = float32_to_float64();
  lv_label_set_text_fmt((lv_obj_t *)(usb_pd_power_voltage_current_labels_0802982c[2]),s__0_2fA_08029844,(int)display_value_f64,(int)((ulonglong)display_value_f64 >> 0x20));
  return;
}

/* 0x0802704C - LVGL task created with a 50 ms period. Select Calibrate status or the manual Debug readout. */
void calibration_display_refresh_task(void)

{
  if (*output_debug_mode_ptr_08027068 == '\0') {
    refresh_calibration_measurements(0);
  }
  else {
    update_output_debug_screen();
  }
  return;
}

/* 0x08027040 - LVGL callback registered with a period of 100 ms by build_voltage_calibration_screen. */
void voltage_calibration_refresh_task(void)

{
  refresh_voltage_calibration_screen();
  return;
}

/* 0x08027020 - Refresh Battery Meter every 250 ms and service a pending measurement start. */
void battery_meter_refresh_task(void)

{
  refresh_battery_meter_screen();
  if (*battery_meter_start_pending_ptr_0802703c == '\x01') {
    try_start_battery_meter_resistance_test();
    *battery_meter_start_pending_ptr_0802703c = '\0';
  }
  return;
}

/* 0x08026FB8 - LVGL task created with a 250 ms period. Refresh on every second callback, using the layout selected at screen creation. */
void cell_monitor_refresh_task(void)

{
  char *pcVar1;
  byte *pbVar2;
  
  pcVar1 = DAT_0802700c;
  *DAT_0802700c = *DAT_0802700c + '\x01';
  if (*pcVar1 == '\x02') {
    *pcVar1 = '\0';
    if (*cell_monitor_cycle_layout_flag_ptr_08027010 == '\0') {
      refresh_cell_monitor_measurements_or_input_view();
    }
    else {
      refresh_cell_monitor_cycle_or_input_view();
    }
  }
  /* Auto-exit the startup PD preview after 12 nominal 250 ms callbacks. */
  pbVar2 = startup_pd_preview_tick_count_ptr_08027018;
  if ((*startup_pd_preview_active_ptr_08027014 != '\0') && (*startup_pd_preview_tick_count_ptr_08027018 = *startup_pd_preview_tick_count_ptr_08027018 + 1, 0xb < *pbVar2)) {
    *cell_monitor_page_ptr_0802701c = 0;
    *startup_pd_preview_active_ptr_08027014 = '\0';
    return_from_cell_monitor();
  }
  return;
}

/* 0x08026EB4 - Refresh the dashboard on every second 250 ms callback and service its fault overlay. */
void main_charger_screen_refresh_task(void)

{
  char *pcVar1;
  uint uVar2;
  
  pcVar1 = DAT_08026f84;
  *DAT_08026f84 = *DAT_08026f84 + '\x01';
  if (*pcVar1 == '\x02') {
    *pcVar1 = '\0';
    refresh_main_charger_readouts();
  }
  uVar2 = HAL_GetTick();
  /* After the startup warning times out, a valid USB-C PD contract can open
   * a temporary preview of the Cell Monitor input page. */
  if ((4000 < uVar2) && (*startup_warning_active_ptr_08026f88 == '\x01')) {
    lv_obj_del((lv_obj_t *)(*startup_warning_widget_slot_08026f8c));
    *startup_warning_active_ptr_08026f88 = '\0';
    if (*(uint *)(secondary_settings_addr_08026f94 + 0x14) < *(uint *)(input_sense_state_ptr_08026f90 + 8)) {
      *input_fault_code_ptr_08026f98 = '\0';
    }
    if ((((*input_fault_code_ptr_08026f98 == '\0') && (*input_sense_state_ptr_08026f90 == '\0')) && (*usb_pd_source_active_ptr_08026f9c != '\0')) &&
       (((0x1324 < usb_pd_decoded_status_ptr_08026fa0->contract_voltage_mv && (usb_pd_decoded_status_ptr_08026fa0->contract_voltage_mv < 22000))
        && ((999 < usb_pd_decoded_status_ptr_08026fa0->contract_current_ma && (usb_pd_decoded_status_ptr_08026fa0->contract_current_ma < 6000)))))
       ) {
      *startup_pd_preview_active_ptr_08026fa4 = 1;
      *active_screen_id_ptr_08026fa8 = 2;
      (**(code **)(DAT_08026fac + 0x18))(*active_screen_id_ptr_08026fa8);
    }
  }
  show_main_screen_fault_overlay_if_pending((lv_obj_t *)(*DAT_08026fb0));
  /* Independent input transition used for the balance-port-powered meter. */
  if (*DAT_08026fb4 == '\x02') {
    *DAT_08026fb4 = -1;
    *active_screen_id_ptr_08026fa8 = 2;
    (**(code **)(DAT_08026fac + 0x18))(*active_screen_id_ptr_08026fa8);
  }
  return;
}

/* 0x08026948 - Build the end-of-charge settings list and its value labels. */
void update_endofchg_screen(lv_obj_t *screen)

{
  lv_obj_t *new_widget;
  uint row_index;
  
  init_shared_menu_list_styles(DAT_08026bf0);
  new_widget = lv_list_create(screen,0);
  *endofchg_menu_slot_08026bf4 = new_widget;
  lv_obj_set_size((lv_obj_t *)(*endofchg_menu_slot_08026bf4),0xa0,100);
  lv_obj_align((lv_obj_t *)(*endofchg_menu_slot_08026bf4),screen,1,0,0);
  lv_list_set_style((lv_obj_t *)(*endofchg_menu_slot_08026bf4),4,DAT_08026bf8);
  lv_list_set_style((lv_obj_t *)(*endofchg_menu_slot_08026bf4),5,DAT_08026bfc);
  lv_list_set_style((lv_obj_t *)(*endofchg_menu_slot_08026bf4),0,DAT_08026c00);
  lv_list_set_style((lv_obj_t *)(*endofchg_menu_slot_08026bf4),1,DAT_08026c04);
  /* Menu rows in order are "Safety Timer:", "Max.Capacity:", "Trickle Charge:",
   * "Holding Voltage:" and "Back". Titles come from the active language. */
  new_widget = lv_list_add_btn((lv_obj_t *)(*endofchg_menu_slot_08026bf4),0,
                       *(undefined4 *)(safety_timer_title_table_08026c0c + (uint)*(byte *)*language_index_ptr_ptr_08026c08 * 4));
  *endofchg_row_slots_08026c10 = new_widget;
  new_widget = lv_list_add_btn((lv_obj_t *)(*endofchg_menu_slot_08026bf4),0,
                       *(undefined4 *)(max_capacity_title_table_08026c14 + (uint)*(byte *)*language_index_ptr_ptr_08026c08 * 4));
  endofchg_row_slots_08026c10[1] = new_widget;
  new_widget = lv_list_add_btn((lv_obj_t *)(*endofchg_menu_slot_08026bf4),0,
                       *(undefined4 *)(trickle_charge_title_table_08026c18 + (uint)*(byte *)*language_index_ptr_ptr_08026c08 * 4));
  endofchg_row_slots_08026c10[2] = new_widget;
  new_widget = lv_list_add_btn((lv_obj_t *)(*endofchg_menu_slot_08026bf4),0,
                       *(undefined4 *)(holding_voltage_title_table_08026c1c + (uint)*(byte *)*language_index_ptr_ptr_08026c08 * 4));
  endofchg_row_slots_08026c10[3] = new_widget;
  new_widget = lv_list_add_btn((lv_obj_t *)(*endofchg_menu_slot_08026bf4),&back_row_icon_08026c24,
                       *(undefined4 *)(back_title_table_08026c20 + (uint)*(byte *)*language_index_ptr_ptr_08026c08 * 4));
  endofchg_row_slots_08026c10[4] = new_widget;
  new_widget = lv_label_create(screen,0);
  /* Safety Timer shows "OFF" or a duration in minutes. Settings +0x0a enables it. */
  *safety_timer_value_label_slot_08026c28 = new_widget;
  lv_obj_set_style_wrapper_6((lv_obj_t *)(*safety_timer_value_label_slot_08026c28),0,DAT_08026c2c);
  if ((*(short *)(charger_settings_addr_08026c30 + 0x10) == 0) || (*(char *)(charger_settings_addr_08026c30 + 10) == '\0')) {
    lv_label_set_text_fmt((lv_obj_t *)(*safety_timer_value_label_slot_08026c28),&fmt_string_08026c38,
                 *(undefined4 *)(disabled_text_table_08026c34 + (uint)*(byte *)*language_index_ptr_ptr_08026c08 * 4));
  }
  else {
    lv_label_set_text_fmt((lv_obj_t *)(*safety_timer_value_label_slot_08026c28),&fmt_integer_with_unit_08026c40,*(undefined2 *)(charger_settings_addr_08026c30 + 0x10),
                 *(undefined4 *)(minute_unit_table_08026c3c + (uint)*(byte *)*language_index_ptr_ptr_08026c08 * 4));
  }
  lv_obj_align((lv_obj_t *)(*safety_timer_value_label_slot_08026c28),(lv_obj_t *)(*endofchg_row_slots_08026c10),8,0,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*safety_timer_value_label_slot_08026c28),1);
  new_widget = lv_label_create(screen,(lv_obj_t *)(*safety_timer_value_label_slot_08026c28));
  /* Max.Capacity shows "OFF" or a limit in mAh. Settings +0x09 enables it. */
  *max_capacity_value_label_slot_08026c48 = new_widget;
  if ((*(short *)(charger_settings_addr_08026c30 + 0xe) == 0) || (*(char *)(charger_settings_addr_08026c30 + 9) == '\0')) {
    lv_label_set_text_fmt((lv_obj_t *)(*max_capacity_value_label_slot_08026c48),&fmt_string_08026c38,
                 *(undefined4 *)(disabled_text_table_08026c34 + (uint)*(byte *)*language_index_ptr_ptr_08026c08 * 4));
  }
  else {
    lv_label_set_text_fmt((lv_obj_t *)(*max_capacity_value_label_slot_08026c48),s__dmAh_08026c4c,*(undefined2 *)(charger_settings_addr_08026c30 + 0xe));
  }
  lv_obj_align((lv_obj_t *)(*max_capacity_value_label_slot_08026c48),(lv_obj_t *)(endofchg_row_slots_08026c10[1]),8,0,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*max_capacity_value_label_slot_08026c48),1);
  new_widget = lv_label_create(screen,(lv_obj_t *)(*safety_timer_value_label_slot_08026c28));
  /* Trickle Charge shows "OFF" or "ON" from settings +0x0b. */
  *trickle_charge_value_label_slot_08026c54 = new_widget;
  lv_label_set_text_fmt((lv_obj_t *)(*trickle_charge_value_label_slot_08026c54),&fmt_string_08026c38,
               *(undefined4 *)
                (off_on_text_table_08026c58 + (uint)*(byte *)*language_index_ptr_ptr_08026c08 * 8 +
                (uint)(*(char *)(charger_settings_addr_08026c30 + 0xb) != '\0') * 4));
  lv_obj_align((lv_obj_t *)(*trickle_charge_value_label_slot_08026c54),(lv_obj_t *)(endofchg_row_slots_08026c10[2]),8,0,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*trickle_charge_value_label_slot_08026c54),1);
  new_widget = lv_label_create(screen,(lv_obj_t *)(*safety_timer_value_label_slot_08026c28));
  /* Holding Voltage shows "OFF" or "ON" from settings +0x0c. */
  *holding_voltage_value_label_slot_08026c5c = new_widget;
  lv_label_set_text_fmt((lv_obj_t *)(*holding_voltage_value_label_slot_08026c5c),&fmt_string_08026c38,
               *(undefined4 *)
                (off_on_text_table_08026c58 + (uint)*(byte *)*language_index_ptr_ptr_08026c08 * 8 +
                (uint)(*(char *)(charger_settings_addr_08026c30 + 0xc) != '\0') * 4));
  lv_obj_align((lv_obj_t *)(*holding_voltage_value_label_slot_08026c5c),(lv_obj_t *)(endofchg_row_slots_08026c10[3]),8,0,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*holding_voltage_value_label_slot_08026c5c),1);
  /* Select the first row and wire the menu and all five rows to the same event handler. */
  lv_list_set_btn_selected((lv_obj_t *)(*endofchg_menu_slot_08026bf4),*endofchg_row_slots_08026c10);
  lv_page_set_anim_time((lv_obj_t *)(*endofchg_menu_slot_08026bf4),0);
  *active_endofchg_menu_slot_08026c60 = *endofchg_menu_slot_08026bf4;
  lv_obj_set_event_cb((lv_obj_t *)(*endofchg_menu_slot_08026bf4),endofchg_menu_event_cb_ptr_08026c64);
  for (row_index = 0; row_index < 5; row_index = row_index + 1 & 0xff) {
    lv_obj_set_event_cb((lv_obj_t *)(endofchg_row_slots_08026c10[row_index]),endofchg_menu_event_cb_ptr_08026c64);
  }
  return;
}

/* 0x08026494 - Choose the selected-row background and realign the nine chevron labels. */
void refresh_system_settings_menu_highlight(uint unused_row_hint)

{
  int pressed_style;
  undefined1 selected_row_index;
  undefined4 selected_row;
  uint row_index;
  bool use_gray_highlight;
  
  selected_row = lv_list_get_btn_selected((lv_obj_t *)(*system_settings_list_slot_08026580));
  selected_row_index = lv_list_get_btn_index((lv_obj_t *)(*system_settings_list_slot_08026580),(lv_obj_t *)(selected_row));
  pressed_style = menu_row_pressed_style_08026590;
  use_gray_highlight = false;
  /* The firmware queries the actual selection. The incoming row hint
   * is copied to r8, then unused. Gray matches the gated style. */
  switch(selected_row_index) {
  case 0:
    if ((*primary_settings_mode_byte_ptr_08026584 == '\x01') || (*(short *)(secondary_settings_ptr_08026588 + 0x1a) == 2)) {
      use_gray_highlight = true;
    }
    else {
      use_gray_highlight = false;
    }
    break;
  case 1:
  case 2:
  case 6:
  case 8:
  case 10:
    use_gray_highlight = false;
    break;
  case 3:
  case 4:
    use_gray_highlight = *primary_settings_mode_byte_ptr_08026584 == '\x01';
    break;
  case 5:
  case 7:
    if ((*primary_settings_mode_byte_ptr_08026584 == '\x01') || (*primary_settings_mode_byte_ptr_08026584 == '\x01')) {
      use_gray_highlight = true;
    }
    else {
      use_gray_highlight = false;
    }
  }
  if (use_gray_highlight) {
    *(short *)(menu_row_pressed_style_08026590 + 2) = (short)*menu_highlight_rgb565_table_0802658c;
    *(undefined2 *)(pressed_style + 4) = *(undefined2 *)(pressed_style + 2);
  }
  else {
    *(short *)(menu_row_pressed_style_08026590 + 2) = (short)menu_highlight_rgb565_table_0802658c[1];
    *(undefined2 *)(pressed_style + 4) = *(undefined2 *)(pressed_style + 2);
  }
  lv_list_set_style((lv_obj_t *)(*system_settings_list_slot_08026580),5,menu_row_pressed_style_08026590);
  for (row_index = 0; row_index < 9; row_index = row_index + 1 & 0xff) {
    lv_obj_align((lv_obj_t *)(*(undefined4 *)(system_settings_chevron_slots_08026598 + row_index * 4)),(lv_obj_t *)(*(undefined4 *)(system_settings_row_slots_08026594 + row_index * 4))
                 ,8,0xfffffffb,0);
  }
  return;
}

/* 0x08025F98 - Build the 160 x 100 System Setting navigation list. */
void build_system_settings_menu(lv_obj_t *content_parent)

{
  undefined4 *handle_slots;
  lv_obj_t *new_widget;
  uint row_index;
  
  init_shared_menu_list_styles(menu_font_ptr_0802622c);
  new_widget = lv_list_create(content_parent,0);
  *system_settings_list_slot_08026230 = new_widget;
  lv_obj_set_size((lv_obj_t *)(*system_settings_list_slot_08026230),0xa0,100);
  lv_obj_align((lv_obj_t *)(*system_settings_list_slot_08026230),content_parent,1,0,0);
  lv_list_set_style((lv_obj_t *)(*system_settings_list_slot_08026230),4,menu_row_released_style_08026234);
  lv_list_set_style((lv_obj_t *)(*system_settings_list_slot_08026230),5,menu_row_pressed_style_08026238);
  lv_list_set_style((lv_obj_t *)(*system_settings_list_slot_08026230),0,menu_background_style_0802623c);
  lv_list_set_style((lv_obj_t *)(*system_settings_list_slot_08026230),1,menu_scrollable_style_08026240);
  new_widget = lv_list_add_btn((lv_obj_t *)(*system_settings_list_slot_08026230),0,
                       *(undefined4 *)(dc_input_source_row_title_table_08026248 + (uint)*(byte *)*ui_language_state_slot_08026244 * 4));
  *system_settings_row_slots_0802624c = new_widget;
  new_widget = lv_list_add_btn((lv_obj_t *)(*system_settings_list_slot_08026230),0,
                       *(undefined4 *)(task_parameters_row_title_table_08026250 + (uint)*(byte *)*ui_language_state_slot_08026244 * 4));
  system_settings_row_slots_0802624c[1] = new_widget;
  new_widget = lv_list_add_btn((lv_obj_t *)(*system_settings_list_slot_08026230),0,
                       *(undefined4 *)(preference_row_title_table_08026254 + (uint)*(byte *)*ui_language_state_slot_08026244 * 4));
  system_settings_row_slots_0802624c[2] = new_widget;
  new_widget = lv_list_add_btn((lv_obj_t *)(*system_settings_list_slot_08026230),0,
                       *(undefined4 *)(dc_power_row_title_table_08026258 + (uint)*(byte *)*ui_language_state_slot_08026244 * 4));
  system_settings_row_slots_0802624c[3] = new_widget;
  new_widget = lv_list_add_btn((lv_obj_t *)(*system_settings_list_slot_08026230),0,
                       *(undefined4 *)(battery_meter_row_title_table_0802625c + (uint)*(byte *)*ui_language_state_slot_08026244 * 4));
  system_settings_row_slots_0802624c[4] = new_widget;
  new_widget = lv_list_add_btn((lv_obj_t *)(*system_settings_list_slot_08026230),0,
                       *(undefined4 *)(factory_settings_row_title_table_08026260 + (uint)*(byte *)*ui_language_state_slot_08026244 * 4));
  system_settings_row_slots_0802624c[5] = new_widget;
  new_widget = lv_list_add_btn((lv_obj_t *)(*system_settings_list_slot_08026230),0,
                       *(undefined4 *)(system_info_row_title_table_08026264 + (uint)*(byte *)*ui_language_state_slot_08026244 * 4));
  system_settings_row_slots_0802624c[6] = new_widget;
  new_widget = lv_list_add_btn((lv_obj_t *)(*system_settings_list_slot_08026230),0,
                       *(undefined4 *)(system_upgrade_row_title_table_08026268 + (uint)*(byte *)*ui_language_state_slot_08026244 * 4));
  system_settings_row_slots_0802624c[7] = new_widget;
  new_widget = lv_list_add_btn((lv_obj_t *)(*system_settings_list_slot_08026230),0,
                       *(undefined4 *)(regulatory_row_title_table_0802626c + (uint)*(byte *)*ui_language_state_slot_08026244 * 4));
  system_settings_row_slots_0802624c[8] = new_widget;
  new_widget = lv_list_add_btn((lv_obj_t *)(*system_settings_list_slot_08026230),&back_icon_glyph_08026274,
                       *(undefined4 *)(back_row_title_table_08026270 + (uint)*(byte *)*ui_language_state_slot_08026244 * 4));
  handle_slots = system_settings_row_slots_0802624c;
  system_settings_row_slots_0802624c[9] = new_widget;
  lv_list_set_btn_selected((lv_obj_t *)(*system_settings_list_slot_08026230),*handle_slots);
  lv_page_set_anim_time((lv_obj_t *)(*system_settings_list_slot_08026230),0);
  /* Install the same activation callback on the list and all rows. */
  *system_settings_active_list_slot_08026278 = *system_settings_list_slot_08026230;
  lv_obj_set_event_cb((lv_obj_t *)(*system_settings_list_slot_08026230),system_settings_menu_event_cb_ptr_0802627c);
  lv_obj_set_event_cb((lv_obj_t *)(*system_settings_row_slots_0802624c),system_settings_menu_event_cb_ptr_0802627c);
  lv_obj_set_event_cb((lv_obj_t *)(system_settings_row_slots_0802624c[1]),system_settings_menu_event_cb_ptr_0802627c);
  lv_obj_set_event_cb((lv_obj_t *)(system_settings_row_slots_0802624c[2]),system_settings_menu_event_cb_ptr_0802627c);
  lv_obj_set_event_cb((lv_obj_t *)(system_settings_row_slots_0802624c[3]),system_settings_menu_event_cb_ptr_0802627c);
  lv_obj_set_event_cb((lv_obj_t *)(system_settings_row_slots_0802624c[4]),system_settings_menu_event_cb_ptr_0802627c);
  lv_obj_set_event_cb((lv_obj_t *)(system_settings_row_slots_0802624c[5]),system_settings_menu_event_cb_ptr_0802627c);
  lv_obj_set_event_cb((lv_obj_t *)(system_settings_row_slots_0802624c[6]),system_settings_menu_event_cb_ptr_0802627c);
  lv_obj_set_event_cb((lv_obj_t *)(system_settings_row_slots_0802624c[7]),system_settings_menu_event_cb_ptr_0802627c);
  lv_obj_set_event_cb((lv_obj_t *)(system_settings_row_slots_0802624c[8]),system_settings_menu_event_cb_ptr_0802627c);
  lv_obj_set_event_cb((lv_obj_t *)(system_settings_row_slots_0802624c[9]),system_settings_menu_event_cb_ptr_0802627c);
  /* Each submenu gets a right-aligned ">" label. Back has a U+E6BA icon. */
  new_widget = lv_label_create(content_parent,0);
  handle_slots = system_settings_chevron_slots_08026280;
  *system_settings_chevron_slots_08026280 = new_widget;
  lv_obj_set_style_wrapper_5((lv_obj_t *)(*handle_slots),0,system_settings_chevron_style_08026284);
  lv_label_set_text((lv_obj_t *)(*system_settings_chevron_slots_08026280),&submenu_chevron_text_08026288);
  lv_obj_align((lv_obj_t *)(*system_settings_chevron_slots_08026280),(lv_obj_t *)(*system_settings_row_slots_0802624c),8,0xfffffffb,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*system_settings_chevron_slots_08026280),1);
  for (row_index = 1; row_index < 9; row_index = row_index + 1 & 0xff) {
    new_widget = lv_label_create(content_parent,(lv_obj_t *)(*system_settings_chevron_slots_08026280));
    handle_slots = system_settings_chevron_slots_08026280;
    system_settings_chevron_slots_08026280[row_index] = new_widget;
    lv_label_set_text((lv_obj_t *)(handle_slots[row_index]),&submenu_chevron_text_08026288);
    lv_obj_align((lv_obj_t *)(system_settings_chevron_slots_08026280[row_index]),(lv_obj_t *)(system_settings_row_slots_0802624c[row_index]),8,0xfffffffb,0);
    lv_obj_set_auto_realign((lv_obj_t *)(system_settings_chevron_slots_08026280[row_index]),1);
  }
  return;
}

void build_voltage_calibration_screen(lv_obj_t *param_1)

{
  undefined4 uVar1;
  lv_obj_t *uVar2;
  lv_obj_t *uVar3;
  undefined2 local_24;
  undefined2 local_20;
  undefined2 local_1c;
  undefined2 local_18;
  undefined2 local_14;
  
  lv_style_copy(DAT_08025f14,DAT_08025f10);
  local_14 = (undefined2)*DAT_08025f18;
  *(undefined2 *)(DAT_08025f14 + 2) = local_14;
  local_18 = (undefined2)DAT_08025f18[1];
  *(undefined2 *)(DAT_08025f14 + 4) = local_18;
  lv_style_copy(DAT_08025f1c,DAT_08025f10);
  local_1c = (undefined2)DAT_08025f18[2];
  *(undefined2 *)(DAT_08025f1c + 2) = local_1c;
  local_20 = (undefined2)DAT_08025f18[3];
  *(undefined2 *)(DAT_08025f1c + 4) = local_20;
  lv_style_copy(DAT_08025f24,DAT_08025f20);
  *(undefined4 *)(DAT_08025f24 + 0x24) = DAT_08025f28;
  local_24 = (undefined2)DAT_08025f18[4];
  *(undefined2 *)(DAT_08025f24 + 0x20) = local_24;
  uVar1 = lv_obj_create(param_1,0);
  lv_obj_set_style((lv_obj_t *)(uVar1),DAT_08025f14);
  lv_obj_set_size((lv_obj_t *)(uVar1),0xa0,0x1b);
  lv_obj_align((lv_obj_t *)(uVar1),param_1,1,0,0);
  uVar2 = lv_obj_create(param_1,0);
  lv_obj_set_style(uVar2,DAT_08025f14);
  lv_obj_set_size(uVar2,0xa0,99);
  lv_obj_align(uVar2,param_1,5,0,0);
  uVar3 = lv_label_create((lv_obj_t *)(uVar1),0);
  *_DAT_08025f2c = uVar3;
  lv_obj_set_style_wrapper_12((lv_obj_t *)(*_DAT_08025f2c),0,DAT_08025f24);
  select_localized_task_mode_table();
  lv_label_set_text((lv_obj_t *)(*_DAT_08025f2c),str_calibration_08025f2f + 1);
  lv_obj_align((lv_obj_t *)(*_DAT_08025f2c),(lv_obj_t *)(uVar1),7,10,0);
  uVar3 = lv_label_create((lv_obj_t *)(uVar1),(lv_obj_t *)(*_DAT_08025f2c));
  *DAT_08025f40 = uVar3;
  lv_label_set_text((lv_obj_t *)(*DAT_08025f40),&DAT_08025f44);
  lv_obj_align((lv_obj_t *)(*DAT_08025f40),(lv_obj_t *)(uVar1),8,0xfffffff6,0);
  *DAT_08025f48 = uVar1;
  uVar1 = lv_label_create(uVar2,(lv_obj_t *)(*_DAT_08025f2c));
  *_DAT_08025f4c = uVar1;
  lv_label_set_text((lv_obj_t *)(*_DAT_08025f4c),s_Set_Vref__08025f4f + 1);
  lv_obj_align((lv_obj_t *)(*_DAT_08025f4c),uVar2,1,10,0);
  build_voltage_calibration_reference_readouts(uVar2,DAT_08025f5c,(lv_obj_t *)(*_DAT_08025f2c));
  build_voltage_calibration_footer(uVar2);
  uVar1 = lv_task_create(voltage_calibration_refresh_task_ptr_08025f60,100,3,0);
  *DAT_08025f64 = uVar1;
  return;
}

/* 0x08025744 - Build the localized Stop? confirmation dialog. */
lv_obj_t *update_stop_confirm_dialog(lv_obj_t *parent,undefined2 accent_rgb565)

{
  int dialog_storage;
  lv_obj_t *dialog;
  lv_obj_t *stop_question_label;
  lv_obj_t *ok_label;
  lv_obj_t *key_icon_label;
  lv_obj_t *press_label;
  lv_obj_t *back_label;
  int ok_style;
  int question_style;
  int key_icon_style;
  undefined2 key_icon_rgb565;
  undefined2 ok_bg_rgb565;
  undefined2 question_text_rgb565;
  undefined2 question_bg_rgb565;
  undefined2 panel_border_rgb565;
  
  dialog_storage = stop_dialog_style_and_handles_addr_08025980;
  ok_style = stop_dialog_style_and_handles_addr_08025980 + 0x78;
  question_style = stop_dialog_style_and_handles_addr_08025980 + 0x3c;
  key_icon_style = stop_dialog_style_and_handles_addr_08025980 + 0xf0;
  lv_style_copy(stop_dialog_style_and_handles_addr_08025980,DAT_08025984);
  *(undefined2 *)(dialog_storage + 2) = accent_rgb565;
  *(undefined2 *)(dialog_storage + 4) = *(undefined2 *)(dialog_storage + 2);
  *(undefined1 *)(dialog_storage + 8) = 0xff;
  *(undefined2 *)(dialog_storage + 6) = 0;
  panel_border_rgb565 = (undefined2)*stop_dialog_color_table_08025988;
  *(undefined2 *)(dialog_storage + 10) = panel_border_rgb565;
  *(undefined1 *)(dialog_storage + 0xe) = 0xf;
  *(undefined2 *)(dialog_storage + 0xc) = 2;
  *(undefined1 *)(dialog_storage + 0xf) = 0xff;
  lv_style_copy(question_style,DAT_0802598c);
  question_bg_rgb565 = (undefined2)stop_dialog_color_table_08025988[1];
  *(undefined2 *)(dialog_storage + 0x3e) = question_bg_rgb565;
  *(undefined2 *)(dialog_storage + 0x40) = *(undefined2 *)(DAT_08025990 + 2);
  *(undefined4 *)(dialog_storage + 0x60) = DAT_08025994;
  question_text_rgb565 = (undefined2)stop_dialog_color_table_08025988[2];
  *(undefined2 *)(dialog_storage + 0x5c) = question_text_rgb565;
  lv_style_copy(ok_style,DAT_08025984);
  ok_bg_rgb565 = (undefined2)stop_dialog_color_table_08025988[3];
  *(undefined2 *)(dialog_storage + 0x7a) = ok_bg_rgb565;
  *(undefined2 *)(dialog_storage + 0x7c) = *(undefined2 *)(dialog_storage + 0x7a);
  *(undefined1 *)(dialog_storage + 0x80) = 0xff;
  *(undefined2 *)(dialog_storage + 0x7e) = 5;
  *(undefined4 *)(dialog_storage + 0x9c) = DAT_08025998;
  *(undefined2 *)(dialog_storage + 0x98) = accent_rgb565;
  lv_style_copy(key_icon_style,DAT_0802599c);
  *(undefined4 *)(dialog_storage + 0x114) = DAT_080259a0;
  key_icon_rgb565 = (undefined2)stop_dialog_color_table_08025988[4];
  *(undefined2 *)(dialog_storage + 0x110) = key_icon_rgb565;
  /* Centered stop dialog. The caller supplies the accent color. */
  dialog = lv_obj_create(parent,0);
  stop_question_label = lv_label_create(dialog,0);
  lv_obj_set_width(dialog,0x8c);
  lv_obj_set_height(dialog,99);
  lv_obj_set_style(dialog,dialog_storage);
  lv_obj_align(dialog,parent,0,0,0);
  lv_label_set_align(stop_question_label,0);
  lv_obj_set_style_wrapper_13(stop_question_label,0,question_style);
  lv_label_set_text(stop_question_label,*(undefined4 *)(stop_question_table_080259a8 + (uint)*(byte *)*language_index_ptr_ptr_080259a4 * 4));
  lv_obj_align(stop_question_label,dialog,2,0,5);
  ok_label = lv_label_create(dialog,0);
  lv_label_set_long_mode(ok_label,2);
  lv_obj_set_size(ok_label,0x3c,0x18);
  lv_label_set_align(ok_label,1);
  lv_obj_set_style_wrapper_13(ok_label,0,ok_style);
  /* OK is the filled confirmation label. */
  lv_label_set_text(ok_label,&stop_dialog_ok_text_080259ac);
  lv_label_set_body_draw(ok_label,1);
  lv_obj_align(ok_label,stop_question_label,0xd,0,10);
  key_icon_label = lv_label_create(dialog,0);
  lv_obj_set_style_wrapper_13(key_icon_label,0,key_icon_style);
  /* Custom key glyph U+E612, between localized "Press" and "Back" captions. */
  lv_label_set_text(key_icon_label,&stop_dialog_key_icon_080259b0);
  lv_obj_align(key_icon_label,dialog,5,0,0xfffffffb);
  press_label = lv_label_create(dialog,stop_question_label);
  lv_label_set_text(press_label,*(undefined4 *)(press_caption_table_080259b4 + (uint)*(byte *)*language_index_ptr_ptr_080259a4 * 4));
  lv_obj_align(press_label,key_icon_label,0x10,0,0);
  back_label = lv_label_create(dialog,stop_question_label);
  lv_label_set_text(back_label,*(undefined4 *)(back_caption_table_080259b8 + (uint)*(byte *)*language_index_ptr_ptr_080259a4 * 4));
  lv_obj_align(back_label,key_icon_label,0x13,0,0);
  /* Save label handles and set the dialog-active byte. */
  *(undefined4 *)(dialog_storage + 0x130) = stop_question_label;
  *(undefined4 *)(dialog_storage + 0x134) = ok_label;
  *(undefined4 *)(dialog_storage + 0x138) = press_label;
  *(undefined4 *)(dialog_storage + 0x13c) = key_icon_label;
  *(undefined4 *)(dialog_storage + 0x140) = back_label;
  *(undefined1 *)(dialog_storage + 0x144) = 1;
  return dialog;
}

/* Stock screen initializer data. The flash literal addresses and initial RAM
 * bytes describe the original image. Several literals point to shared state
 * or refer to the same RAM address and will need a single owner when ported.
 *
 * The System Info title table literals at 0x08024490 and 0x080244A0 point to
 * 0x200026E8 and 0x20002700 respectively, as read from the stock image.
 * The format strings start at 0x08024494 and 0x080244A4 after the literals.
 */
undefined1 *main_dashboard_dc_view_latched_ptr_08023c94; /* flash 0x08023C94, 20 2b 00 20, LE 0x20002B20 -> 0x20002B20 (SRAM address candidate); initial RAM bytes 00 */
undefined4 *DAT_08023c98; /* flash 0x08023C98, 0c 2b 00 20, LE 0x20002B0C -> 0x20002B0C (SRAM address candidate); initial RAM bytes 00 00 00 00 */
undefined1 *active_screen_id_ptr_08023c9c; /* flash 0x08023C9C, 08 2b 00 20, LE 0x20002B08 -> 0x20002B08 (SRAM address candidate); initial RAM bytes 00 */
char *startup_warning_active_ptr_08023ca0; /* flash 0x08023CA0, 2a 2b 00 20, LE 0x20002B2A -> 0x20002B2A (SRAM address candidate); initial RAM bytes 01 */
byte *DAT_08023ca4; /* flash 0x08023CA4, 45 2b 00 20, LE 0x20002B45 -> 0x20002B45 (SRAM address candidate); initial RAM bytes 00 */
int DAT_08023ca8; /* flash 0x08023CA8, e4 35 00 20, LE 0x200035E4 -> 0x200035E4 (SRAM address candidate) */
undefined4 *startup_warning_widget_slot_08023cac; /* flash 0x08023CAC, 84 2d 00 20, LE 0x20002D84 -> 0x20002D84 (SRAM address candidate); initial RAM bytes 00 00 00 00 */
undefined4 *DAT_08023cd0; /* flash 0x08023CD0, 48 2b 00 20, LE 0x20002B48 -> 0x20002B48 (SRAM address candidate); initial RAM bytes 00 00 00 00 */
undefined1 *output_debug_mode_ptr_08023cd4; /* flash 0x08023CD4, 58 2b 00 20, LE 0x20002B58 -> 0x20002B58 (SRAM address candidate); initial RAM bytes 00 */
int DAT_08023d2c; /* flash 0x08023D2C, 58 33 00 20, LE 0x20003358 -> 0x20003358 (SRAM address candidate) */
char *DAT_08023d30; /* flash 0x08023D30, 45 2b 00 20, LE 0x20002B45 -> 0x20002B45 (SRAM address candidate); initial RAM bytes 00 */
undefined1 *cell_monitor_cycle_layout_flag_ptr_08023d34; /* flash 0x08023D34, 03 01 00 20, LE 0x20000103 -> 0x20000103 (SRAM address candidate); initial RAM bytes 00 */
char *startup_pd_preview_active_ptr_08023d38; /* flash 0x08023D38, 46 2b 00 20, LE 0x20002B46 -> 0x20002B46 (SRAM address candidate); initial RAM bytes 00 */
undefined1 *cell_monitor_page_ptr_08023d3c; /* flash 0x08023D3C, 81 2b 00 20, LE 0x20002B81 -> 0x20002B81 (SRAM address candidate); initial RAM bytes 00 */
undefined4 *DAT_08023d40; /* flash 0x08023D40, 68 2b 00 20, LE 0x20002B68 -> 0x20002B68 (SRAM address candidate); initial RAM bytes 00 00 00 00 */
undefined1 *active_screen_id_ptr_08023d44; /* flash 0x08023D44, 08 2b 00 20, LE 0x20002B08 -> 0x20002B08 (SRAM address candidate); initial RAM bytes 00 */
undefined4 *DAT_08023d5c; /* flash 0x08023D5C, 8c 2b 00 20, LE 0x20002B8C -> 0x20002B8C (SRAM address candidate); initial RAM bytes 00 00 00 00 */
undefined4 *system_settings_screen_slot_08023ed4; /* flash 0x08023ED4, 38 2c 00 20, LE 0x20002C38 -> 0x20002C38 (SRAM address candidate); initial RAM bytes 00 00 00 00 */
undefined4 DAT_08023ed8; /* flash 0x08023ED8, c0 40 00 20, LE 0x200040C0 -> 0x200040C0 (SRAM address candidate) */
int DAT_08023edc; /* flash 0x08023EDC, 7c d2 00 20, LE 0x2000D27C -> 0x2000D27C (SRAM address candidate) */
undefined4 DAT_08023ee0; /* flash 0x08023EE0, f8 1a 00 20, LE 0x20001AF8 -> 0x20001AF8 (SRAM address candidate) */
undefined4 *DAT_08023ee4; /* flash 0x08023EE4, 5c 85 05 08, LE 0x0805855C -> 0x0805855C (in-image address candidate) */
int DAT_08023ee8; /* flash 0x08023EE8, b8 d2 00 20, LE 0x2000D2B8 -> 0x2000D2B8 (SRAM address candidate) */
int DAT_08023eec; /* flash 0x08023EEC, 40 d2 00 20, LE 0x2000D240 -> 0x2000D240 (SRAM address candidate) */
undefined4 *ui_language_state_slot_08023ef0; /* flash 0x08023EF0, 6c 01 00 20, LE 0x2000016C -> 0x2000016C (SRAM address candidate); initial RAM bytes e4 35 00 20 */
int literal_system_setting_title_table_ptr; /* flash 0x08023EF4, b4 23 00 20, LE 0x200023B4 -> 0x200023B4 (SRAM address candidate); startup RAM string table, stored order: 0x0805AC8C "System Setting", 0x08058D3C "系统设置 ", 0x08058A3C "システムセット ", 0x0805B0D0 "Systemeinst", 0x0805AB5C "Réglage système", 0x0805B7DC "Сист.настройки" */
byte *system_settings_last_opened_row_ptr_08023ef8; /* flash 0x08023EF8, 44 2c 00 20, LE 0x20002C44 -> 0x20002C44 (SRAM address candidate); initial RAM bytes 00 */
int system_settings_row_slots_08023efc; /* flash 0x08023EFC, 18 d2 00 20, LE 0x2000D218 -> 0x2000D218 (SRAM address candidate) */
undefined4 *system_settings_list_slot_08023f00; /* flash 0x08023F00, 3c 2c 00 20, LE 0x20002C3C -> 0x20002C3C (SRAM address candidate); initial RAM bytes 00 00 00 00 */
char *primary_settings_mode_byte_ptr_08023f04; /* flash 0x08023F04, 58 33 00 20, LE 0x20003358 -> 0x20003358 (SRAM address candidate) */
int secondary_settings_ptr_08023f08; /* flash 0x08023F08, e4 35 00 20, LE 0x200035E4 -> 0x200035E4 (SRAM address candidate) */
int menu_row_pressed_style_08023f0c; /* flash 0x08023F0C, 30 cd 00 20, LE 0x2000CD30 -> 0x2000CD30 (SRAM address candidate) */
undefined4 *DAT_08024124; /* flash 0x08024124, 88 2c 00 20, LE 0x20002C88 -> 0x20002C88 (SRAM address candidate); initial RAM bytes 00 00 00 00 */
undefined4 DAT_08024128; /* flash 0x08024128, c0 40 00 20, LE 0x200040C0 -> 0x200040C0 (SRAM address candidate) */
int DAT_0802412c; /* flash 0x0802412C, 20 d4 00 20, LE 0x2000D420 -> 0x2000D420 (SRAM address candidate) */
undefined4 DAT_08024130; /* flash 0x08024130, f8 1a 00 20, LE 0x20001AF8 -> 0x20001AF8 (SRAM address candidate) */
undefined4 *DAT_08024134; /* flash 0x08024134, 88 85 05 08, LE 0x08058588 -> 0x08058588 (in-image address candidate) */
int DAT_08024138; /* flash 0x08024138, 5c d4 00 20, LE 0x2000D45C -> 0x2000D45C (SRAM address candidate) */
int DAT_0802413c; /* flash 0x0802413C, e4 d3 00 20, LE 0x2000D3E4 -> 0x2000D3E4 (SRAM address candidate) */
undefined4 *DAT_08024140; /* flash 0x08024140, 6c 01 00 20, LE 0x2000016C -> 0x2000016C (SRAM address candidate); initial RAM bytes e4 35 00 20 */
int literal_system_settings_title_table_ptr; /* flash 0x08024144, b0 25 00 20, LE 0x200025B0 -> 0x200025B0 (SRAM address candidate); startup RAM string table, stored order: 0x0805AFE8 ">System Settings", 0x0805B398 ">系统设置", 0x08058A24 ">システムセット ", 0x08059B4C ">Systemeinst.", 0x0805AB48 ">Réglage système", 0x0805B7BC ">Сист.настройки" */
undefined4 *DAT_08024250; /* flash 0x08024250, b0 2c 00 20, LE 0x20002CB0 -> 0x20002CB0 (SRAM address candidate); initial RAM bytes 00 00 00 00 */
undefined4 DAT_08024254; /* flash 0x08024254, c0 40 00 20, LE 0x200040C0 -> 0x200040C0 (SRAM address candidate) */
int DAT_08024258; /* flash 0x08024258, 5c d5 00 20, LE 0x2000D55C -> 0x2000D55C (SRAM address candidate) */
undefined4 DAT_0802425c; /* flash 0x0802425C, f8 1a 00 20, LE 0x20001AF8 -> 0x20001AF8 (SRAM address candidate) */
undefined4 *DAT_08024260; /* flash 0x08024260, b8 85 05 08, LE 0x080585B8 -> 0x080585B8 (in-image address candidate) */
int DAT_08024264; /* flash 0x08024264, 98 d5 00 20, LE 0x2000D598 -> 0x2000D598 (SRAM address candidate) */
int DAT_08024268; /* flash 0x08024268, 20 d5 00 20, LE 0x2000D520 -> 0x2000D520 (SRAM address candidate) */
undefined4 *DAT_0802426c; /* flash 0x0802426C, 6c 01 00 20, LE 0x2000016C -> 0x2000016C (SRAM address candidate); initial RAM bytes e4 35 00 20 */
int literal_dc_power_title_table_ptr; /* flash 0x08024270, 78 27 00 20, LE 0x20002778 -> 0x20002778 (SRAM address candidate); startup RAM string table, stored order: 0x0805874C ">DC Power  ", 0x08058B68 ">DC电源 ", 0x08058758 ">DCパワー  ", 0x0805873C ">Gleichstrom  ", 0x08058730 ">Puiss DC  ", 0x0805B644 ">DС питание" */
undefined4 *DAT_08024290; /* flash 0x08024290, f8 2c 00 20, LE 0x20002CF8 -> 0x20002CF8 (SRAM address candidate); initial RAM bytes 00 00 00 00 */
undefined1 *battery_meter_start_pending_ptr_08024294; /* flash 0x08024294, 20 2d 00 20, LE 0x20002D20 -> 0x20002D20 (SRAM address candidate); initial RAM bytes 00 */
undefined4 *DAT_08024470; /* flash 0x08024470, 24 2d 00 20, LE 0x20002D24 -> 0x20002D24 (SRAM address candidate); initial RAM bytes 00 00 00 00 */
undefined4 DAT_08024474; /* flash 0x08024474, c0 40 00 20, LE 0x200040C0 -> 0x200040C0 (SRAM address candidate) */
int DAT_08024478; /* flash 0x08024478, dc d6 00 20, LE 0x2000D6DC -> 0x2000D6DC (SRAM address candidate) */
undefined4 DAT_0802447c; /* flash 0x0802447C, f8 1a 00 20, LE 0x20001AF8 -> 0x20001AF8 (SRAM address candidate) */
undefined4 *DAT_08024480; /* flash 0x08024480, dc 85 05 08, LE 0x080585DC -> 0x080585DC (in-image address candidate) */
int DAT_08024484; /* flash 0x08024484, 18 d7 00 20, LE 0x2000D718 -> 0x2000D718 (SRAM address candidate) */
undefined4 *DAT_08024488; /* flash 0x08024488, 6c 01 00 20, LE 0x2000016C -> 0x2000016C (SRAM address candidate); initial RAM bytes e4 35 00 20 */
int literal_system_info_title_table_ptr; /* flash 0x0802448C, d0 26 00 20, LE 0x200026D0 -> 0x200026D0 (SRAM address candidate); startup RAM string table, stored order: 0x08059B18 ">System Info.", 0x0805B3D0 ">系统信息", 0x0805B2E8 ">システムインフォ", 0x0805AEDC ">Sys. Info", 0x0805ABA0 ">Infos système", 0x0805B934 ">Сист.инфо" */
undefined literal_hardware_version_title_table_ptr; /* flash 0x08024490, e8, LE 0xE8 */
undefined literal_firmware_version_title_table_ptr; /* flash 0x080244A0, 00, LE 0x00 */
undefined4 DAT_080244b4; /* flash 0x080244B4, 98 f0 05 08, LE 0x0805F098 -> 0x0805F098 (in-image address candidate) */
int b6neo_identity_template_ptr_080244b0; /* flash 0x080244B0, 0a 07 04 08, LE 0x0804070A -> 0x0804070A (named flash region address); b6neo_identity_template */
static const char str_s_x_02x_08024493[] = " %s: %x.%02x"; /* flash 0x08024493 */
static const char str_s_x_02d_080244a3[] = " %s: %x.%02d"; /* flash 0x080244A3 */
undefined4 *DAT_0802478c; /* flash 0x0802478C, 4c 2d 00 20, LE 0x20002D4C -> 0x20002D4C (SRAM address candidate); initial RAM bytes 00 00 00 00 */
undefined4 *DAT_08024944; /* flash 0x08024944, 9c 2d 00 20, LE 0x20002D9C -> 0x20002D9C (SRAM address candidate); initial RAM bytes 00 00 00 00 */
undefined4 DAT_08024948; /* flash 0x08024948, c0 40 00 20, LE 0x200040C0 -> 0x200040C0 (SRAM address candidate) */
int DAT_0802494c; /* flash 0x0802494C, 60 e2 00 20, LE 0x2000E260 -> 0x2000E260 (SRAM address candidate) */
undefined4 DAT_08024950; /* flash 0x08024950, f8 1a 00 20, LE 0x20001AF8 -> 0x20001AF8 (SRAM address candidate) */
undefined4 *DAT_08024954; /* flash 0x08024954, bc 86 05 08, LE 0x080586BC -> 0x080586BC (in-image address candidate) */
int DAT_08024958; /* flash 0x08024958, d8 e2 00 20, LE 0x2000E2D8 -> 0x2000E2D8 (SRAM address candidate) */
undefined4 *DAT_0802495c; /* flash 0x0802495C, 6c 01 00 20, LE 0x2000016C -> 0x2000016C (SRAM address candidate); initial RAM bytes e4 35 00 20 */
int literal_regulatory_title_table_ptr; /* flash 0x08024960, 18 27 00 20, LE 0x20002718 -> 0x20002718 (SRAM address candidate); startup RAM string table, stored order: 0x0805B128 ">Regulatory", 0x0805B158 ">认证", 0x08058CCC ">規制ラベル ", 0x0805ACE0 ">Zertifizierung", 0x0805AE84 ">Réglementation", 0x0805B26C ">Сертификация" */
int DAT_08024964; /* flash 0x08024964, 9c e2 00 20, LE 0x2000E29C -> 0x2000E29C (SRAM address candidate) */
undefined4 DAT_08024968; /* flash 0x08024968, d4 1b 00 20, LE 0x20001BD4 -> 0x20001BD4 (SRAM address candidate) */
undefined DAT_0802496c; /* flash 0x0802496C, ee, LE 0xEE */
undefined DAT_08024970; /* flash 0x08024970, ee, LE 0xEE */
undefined DAT_08024974; /* flash 0x08024974, ee, LE 0xEE */
undefined DAT_08024978; /* flash 0x08024978, ee, LE 0xEE */
undefined1 *DAT_08024a90; /* flash 0x08024A90, bd 2d 00 20, LE 0x20002DBD -> 0x20002DBD (SRAM address candidate); initial RAM bytes 00 */
undefined4 *DAT_08024a94; /* flash 0x08024A94, a0 2d 00 20, LE 0x20002DA0 -> 0x20002DA0 (SRAM address candidate); initial RAM bytes 00 00 00 00 */
undefined4 DAT_08024a98; /* flash 0x08024A98, c0 40 00 20, LE 0x200040C0 -> 0x200040C0 (SRAM address candidate) */
int DAT_08024a9c; /* flash 0x08024A9C, 14 e3 00 20, LE 0x2000E314 -> 0x2000E314 (SRAM address candidate) */
undefined4 DAT_08024aa0; /* flash 0x08024AA0, f8 1a 00 20, LE 0x20001AF8 -> 0x20001AF8 (SRAM address candidate) */
undefined4 *DAT_08024aa4; /* flash 0x08024AA4, e0 86 05 08, LE 0x080586E0 -> 0x080586E0 (in-image address candidate) */
int DAT_08024aa8; /* flash 0x08024AA8, 50 e3 00 20, LE 0x2000E350 -> 0x2000E350 (SRAM address candidate) */
int DAT_08024aac; /* flash 0x08024AAC, 8c e3 00 20, LE 0x2000E38C -> 0x2000E38C (SRAM address candidate) */
undefined4 *DAT_08024ab0; /* flash 0x08024AB0, 6c 01 00 20, LE 0x2000016C -> 0x2000016C (SRAM address candidate); initial RAM bytes e4 35 00 20 */
int literal_dc_input_source_title_table_ptr; /* flash 0x08024AB4, f0 2a 00 20, LE 0x20002AF0 -> 0x20002AF0 (SRAM address candidate); startup RAM string table, stored order: 0x0805A8E8 "DC Input Source", 0x08058B54 "直流输入源 ", 0x08058FE0 "DC入力ソース ", 0x0805AB24 "DC-Quelle", 0x0805A780 "Source d’entrée CC", 0x0805B40C "Источник DC-входа" */
undefined1 *DAT_08024abc; /* flash 0x08024ABC, bc 2d 00 20, LE 0x20002DBC -> 0x20002DBC (SRAM address candidate); initial RAM bytes 00 */
undefined DAT_08024ab8; /* flash 0x08024AB8, 3e, LE 0x3E */
lv_obj_t **task_parameters_screen_slot_08023ffc; /* flash 0x08023FFC -> 0x20002C50 */
int task_parameters_base_style_addr_08024000; /* flash 0x08024000 -> 0x200040C0 */
int task_parameters_title_style_addr_08024004; /* flash 0x08024004 -> 0x2000D37C */
undefined4 task_parameters_font_ptr_08024008; /* flash 0x08024008 -> 0x20001AF8 */
const uint *task_parameters_color_table_0802400c; /* flash 0x0802400C -> 0x08058570 */
int task_parameters_header_style_addr_08024010; /* flash 0x08024010 -> 0x2000D340 */
byte **task_parameters_language_slot_08024014; /* flash 0x08024014 -> 0x2000016C */
const char **task_parameters_title_table_08024018; /* flash 0x08024018 -> 0x200024A4 */
lv_obj_t **factory_settings_screen_slot_080245e8; /* flash 0x080245E8 -> 0x20002D28 */
int factory_settings_base_style_addr_080245ec; /* flash 0x080245EC -> 0x200040C0 */
int factory_settings_label_style_addr_080245f0; /* flash 0x080245F0 -> 0x2000D8D4 */
undefined4 factory_settings_font_ptr_080245f4; /* flash 0x080245F4 -> 0x20001AF8 */
const uint *factory_settings_color_table_080245f8; /* flash 0x080245F8 -> 0x080585E8 */
int factory_settings_panel_style_addr_080245fc; /* flash 0x080245FC -> 0x2000D910 */
lv_obj_t **factory_settings_content_slot_08024600; /* flash 0x08024600 -> 0x20002D2C */
byte **factory_settings_language_slot_08024604; /* flash 0x08024604 -> 0x2000016C */
const char **factory_settings_title_table_08024608; /* flash 0x08024608 -> 0x20002730 */
const char **factory_settings_question_table_0802460c; /* flash 0x0802460C -> 0x20002748 */
int factory_settings_prompt_state_addr_08024610; /* flash 0x08024610 -> 0x2000D754 */
lv_obj_t **factory_settings_focused_button_slot_08024614; /* flash 0x08024614 -> 0x20002D30 */
undefined4 *system_upgrade_screen_slot_08024748; /* flash 0x08024748 -> 0x20002D3C */
undefined4 base_style_addr_0802474c; /* flash 0x0802474C -> 0x200040C0 */
int system_upgrade_caption_style_addr_08024750; /* flash 0x08024750 -> 0x2000DACC */
undefined4 system_upgrade_font_ptr_08024754; /* flash 0x08024754 -> 0x20001AF8 */
undefined4 *system_upgrade_color_table_08024758; /* flash 0x08024758 -> 0x0805861C */
int system_upgrade_header_style_addr_0802475c; /* flash 0x0802475C -> 0x2000DB08 */
undefined4 *system_upgrade_content_slot_08024760; /* flash 0x08024760 -> 0x20002D40 */
undefined4 *ui_language_state_slot_08024764; /* flash 0x08024764 -> 0x2000016C */
int system_upgrade_title_table_addr_08024768; /* flash 0x08024768 -> 0x200027F0 */
int system_upgrade_question_table_addr_0802476c; /* flash 0x0802476C -> 0x20002808 */
int system_upgrade_first_prompt_state_addr_08024770; /* flash 0x08024770 -> 0x2000D94C */
undefined4 *system_upgrade_focused_widget_slot_08024774; /* flash 0x08024774 -> 0x20002D44 */

void initialize_dc_input_source_screen(void)

{
  int iVar1;
  lv_obj_t *uVar2;
  lv_obj_t *uVar3;
  lv_obj_t *uVar4;
  undefined2 local_20;
  undefined2 local_1c;
  undefined2 local_18;
  undefined2 local_14;
  
  *DAT_08024a90 = 0;
  lv_obj_move_foreground((lv_obj_t *)(*DAT_08024a94));
  lv_style_copy(DAT_08024a9c,DAT_08024a98);
  *(undefined4 *)(DAT_08024a9c + 0x24) = DAT_08024aa0;
  iVar1 = DAT_08024a9c;
  local_14 = (undefined2)*DAT_08024aa4;
  *(undefined2 *)(DAT_08024a9c + 0x20) = local_14;
  lv_style_copy(DAT_08024aa8,iVar1);
  local_18 = (undefined2)DAT_08024aa4[1];
  *(undefined2 *)(DAT_08024aa8 + 0x20) = local_18;
  lv_style_copy(DAT_08024aac,DAT_08024a98);
  local_1c = (undefined2)DAT_08024aa4[2];
  *(undefined2 *)(DAT_08024aac + 2) = local_1c;
  local_20 = (undefined2)DAT_08024aa4[3];
  *(undefined2 *)(DAT_08024aac + 4) = local_20;
  uVar2 = lv_obj_create((lv_obj_t *)(*DAT_08024a94),0);
  lv_obj_set_style(uVar2,DAT_08024aac);
  lv_obj_set_size(uVar2,0xa0,0x1a);
  lv_obj_align(uVar2,(lv_obj_t *)(*DAT_08024a94),1,0,0);
  uVar3 = lv_obj_create((lv_obj_t *)(*DAT_08024a94),uVar2);
  lv_obj_set_size(uVar3,0xa0,100);
  lv_obj_align(uVar3,(lv_obj_t *)(*DAT_08024a94),5,0,0);
  uVar4 = lv_label_create(uVar2,0);
  lv_obj_set_style_wrapper_15(uVar4,0,DAT_08024a9c);
  lv_label_set_text_fmt(uVar4,&DAT_08024ab8,*(undefined4 *)(literal_dc_input_source_title_table_ptr + (uint)*(byte *)*DAT_08024ab0 * 4))
  ;
  lv_obj_align(uVar4,uVar2,7,5,0);
  build_dc_input_source_menu(uVar3);
  initialize_menu_roller_styles(DAT_08024aa0);
  *DAT_08024abc = 0;
  return;
}

void initialize_regulatory_screen(void)

{
  lv_obj_t *uVar1;
  lv_obj_t *uVar2;
  lv_obj_t *uVar3;
  lv_obj_t *uVar4;
  undefined2 local_30;
  undefined2 local_2c;
  undefined2 local_28;
  undefined2 local_24;
  
  lv_obj_move_foreground((lv_obj_t *)(*DAT_08024944));
  lv_style_copy(DAT_0802494c,DAT_08024948);
  *(undefined4 *)(DAT_0802494c + 0x24) = DAT_08024950;
  local_24 = (undefined2)*DAT_08024954;
  *(undefined2 *)(DAT_0802494c + 0x20) = local_24;
  lv_style_copy(DAT_08024958,DAT_08024948);
  local_28 = (undefined2)DAT_08024954[1];
  *(undefined2 *)(DAT_08024958 + 2) = local_28;
  local_2c = (undefined2)DAT_08024954[2];
  *(undefined2 *)(DAT_08024958 + 4) = local_2c;
  uVar1 = lv_obj_create((lv_obj_t *)(*DAT_08024944),0);
  lv_obj_set_style(uVar1,DAT_08024958);
  lv_obj_set_size(uVar1,0xa0,0x1a);
  lv_obj_align(uVar1,(lv_obj_t *)(*DAT_08024944),1,0,0);
  uVar2 = lv_obj_create((lv_obj_t *)(*DAT_08024944),uVar1);
  lv_obj_set_size(uVar2,0xa0,100);
  lv_obj_align(uVar2,(lv_obj_t *)(*DAT_08024944),5,0,0);
  uVar3 = lv_label_create(uVar1,0);
  lv_obj_set_style_wrapper_14(uVar3,0,DAT_0802494c);
  lv_label_set_text(uVar3,*(undefined4 *)(literal_regulatory_title_table_ptr + (uint)*(byte *)*DAT_0802495c * 4));
  lv_obj_align(uVar3,uVar1,7,5,0);
  lv_style_copy(DAT_08024964,DAT_08024948);
  *(undefined4 *)(DAT_08024964 + 0x24) = DAT_08024968;
  local_30 = (undefined2)DAT_08024954[3];
  *(undefined2 *)(DAT_08024964 + 0x20) = local_30;
  uVar1 = lv_label_create(uVar2,0);
  lv_obj_set_style_wrapper_14(uVar1,0,DAT_08024964);
  lv_label_set_text_fmt(uVar1,&DAT_0802496c);
  lv_obj_align(uVar1,uVar2,1,0x28,10);
  uVar3 = lv_label_create(uVar2,0);
  lv_obj_set_style_wrapper_14(uVar3,0,DAT_08024964);
  lv_label_set_text_fmt(uVar3,&DAT_08024970);
  lv_obj_align(uVar3,uVar2,1,0x5a,10);
  uVar4 = lv_label_create(uVar2,0);
  lv_obj_set_style_wrapper_14(uVar4,0,DAT_08024964);
  lv_label_set_text_fmt(uVar4,&DAT_08024974);
  lv_obj_align(uVar4,uVar1,0xc,0,10);
  uVar1 = lv_label_create(uVar2,0);
  lv_obj_set_style_wrapper_14(uVar1,0,DAT_08024964);
  lv_label_set_text_fmt(uVar1,&DAT_08024978);
  lv_obj_align(uVar1,uVar3,0xc,0,10);
  return;
}

void initialize_voltage_calibration_screen(void)

{
  lv_obj_move_foreground((lv_obj_t *)(*DAT_0802478c));
  build_voltage_calibration_screen((lv_obj_t *)(*DAT_0802478c));
  return;
}

/* 0x08024618 - Recovered from Thumb disassembly. Build the first
 * System Upgrade prompt. The English header is ">System Upgrade" and the
 * body is "System Upgrade?". Initially highlight NO in the YES/NO row.
 */
void initialize_system_upgrade_screen(void)

{
  lv_obj_t *screen = (lv_obj_t *)(*system_upgrade_screen_slot_08024748);
  lv_obj_t *header;
  lv_obj_t *title_label;
  lv_obj_t *question_label;

  lv_obj_move_foreground(screen);
  lv_style_copy(system_upgrade_caption_style_addr_08024750,base_style_addr_0802474c);
  *(undefined4 *)(system_upgrade_caption_style_addr_08024750 + 0x24) = system_upgrade_font_ptr_08024754;
  *(ushort *)(system_upgrade_caption_style_addr_08024750 + 0x20) = (ushort)*system_upgrade_color_table_08024758;
  lv_style_copy(system_upgrade_header_style_addr_0802475c,base_style_addr_0802474c);
  *(ushort *)(system_upgrade_header_style_addr_0802475c + 2) = (ushort)system_upgrade_color_table_08024758[1];
  *(ushort *)(system_upgrade_header_style_addr_0802475c + 4) = *(ushort *)(system_upgrade_header_style_addr_0802475c + 2);
  header = lv_obj_create(screen,0);
  lv_obj_set_style(header,system_upgrade_header_style_addr_0802475c);
  lv_obj_set_size(header,160,26);
  lv_obj_align(header,screen,1,0,0);
  *system_upgrade_content_slot_08024760 = lv_obj_create(screen,header);
  lv_obj_set_size((lv_obj_t *)(*system_upgrade_content_slot_08024760),160,100);
  lv_obj_align((lv_obj_t *)(*system_upgrade_content_slot_08024760),screen,5,0,0);
  title_label = lv_label_create(header,0);
  lv_obj_set_style_wrapper_11(title_label,0,system_upgrade_caption_style_addr_08024750);
  lv_label_set_text(title_label,*(undefined4 *)(system_upgrade_title_table_addr_08024768 + (uint)*(byte *)*ui_language_state_slot_08024764 * 4));
  lv_obj_align(title_label,header,7,5,0);
  question_label = lv_label_create((lv_obj_t *)(*system_upgrade_content_slot_08024760),0);
  lv_obj_set_style_wrapper_11(question_label,0,system_upgrade_caption_style_addr_08024750);
  lv_label_set_text(question_label,*(undefined4 *)(system_upgrade_question_table_addr_0802476c + (uint)*(byte *)*ui_language_state_slot_08024764 * 4));
  lv_obj_align(question_label,(lv_obj_t *)(*system_upgrade_content_slot_08024760),2,0,10);
  lv_obj_set_auto_realign(question_label,1);
  build_yes_no_prompt_buttons((lv_obj_t *)(*system_upgrade_content_slot_08024760),system_upgrade_first_prompt_state_addr_08024770);
  *system_upgrade_focused_widget_slot_08024774 = *(undefined4 *)(system_upgrade_first_prompt_state_addr_08024770 + 0x78);
  return;
}

/* 0x080244B8 - Recovered from Thumb. Build >Factory Settings and the
 * localized Restore Factory Settings? prompt. The menu entry is pictured on manual p. 27. */
void initialize_factory_settings_screen(void)

{
  lv_obj_t *screen = *factory_settings_screen_slot_080245e8;
  lv_obj_t *header;
  lv_obj_t *title;
  lv_obj_t *question;

  lv_obj_move_foreground(screen);
  lv_style_copy(factory_settings_label_style_addr_080245f0,factory_settings_base_style_addr_080245ec);
  *(undefined4 *)(factory_settings_label_style_addr_080245f0 + 0x24) = factory_settings_font_ptr_080245f4;
  *(ushort *)(factory_settings_label_style_addr_080245f0 + 0x20) = (ushort)factory_settings_color_table_080245f8[0];
  lv_style_copy(factory_settings_panel_style_addr_080245fc,factory_settings_base_style_addr_080245ec);
  *(ushort *)(factory_settings_panel_style_addr_080245fc + 2) = (ushort)factory_settings_color_table_080245f8[1];
  *(ushort *)(factory_settings_panel_style_addr_080245fc + 4) = *(ushort *)(factory_settings_panel_style_addr_080245fc + 2);
  header = lv_obj_create(screen,0);
  lv_obj_set_style(header,factory_settings_panel_style_addr_080245fc);
  lv_obj_set_size(header,160,26);
  lv_obj_align(header,screen,1,0,0);
  *factory_settings_content_slot_08024600 = lv_obj_create(screen,header);
  lv_obj_set_size(*factory_settings_content_slot_08024600,160,100);
  lv_obj_align(*factory_settings_content_slot_08024600,screen,5,0,0);
  title = lv_label_create(header,0);
  lv_obj_set_style_wrapper_10(title,0,factory_settings_label_style_addr_080245f0);
  lv_label_set_text(title,factory_settings_title_table_08024608[**factory_settings_language_slot_08024604]);
  lv_obj_align(title,header,7,5,0);
  question = lv_label_create(*factory_settings_content_slot_08024600,0);
  lv_obj_set_style_wrapper_10(question,0,factory_settings_label_style_addr_080245f0);
  lv_label_set_text(question,factory_settings_question_table_0802460c[**factory_settings_language_slot_08024604]);
  lv_obj_align(question,*factory_settings_content_slot_08024600,2,0,10);
  lv_obj_set_auto_realign(question,1);
  build_yes_no_prompt_buttons(*factory_settings_content_slot_08024600,factory_settings_prompt_state_addr_08024610);
  *factory_settings_focused_button_slot_08024614 = *(lv_obj_t **)(factory_settings_prompt_state_addr_08024610 + 0x78);
  return;
}

void initialize_system_info_screen(void)

{
  lv_obj_t *uVar1;
  lv_obj_t *uVar2;
  lv_obj_t *uVar3;
  uint uVar4;
  byte bVar5;
  undefined2 local_2c;
  undefined2 local_28;
  undefined2 local_24;
  
  bVar5 = 0;
  lv_obj_move_foreground((lv_obj_t *)(*DAT_08024470));
  lv_style_copy(DAT_08024478,DAT_08024474);
  *(undefined4 *)(DAT_08024478 + 0x24) = DAT_0802447c;
  local_24 = (undefined2)*DAT_08024480;
  *(undefined2 *)(DAT_08024478 + 0x20) = local_24;
  lv_style_copy(DAT_08024484,DAT_08024474);
  local_28 = (undefined2)DAT_08024480[1];
  *(undefined2 *)(DAT_08024484 + 2) = local_28;
  local_2c = (undefined2)DAT_08024480[2];
  *(undefined2 *)(DAT_08024484 + 4) = local_2c;
  uVar1 = lv_obj_create((lv_obj_t *)(*DAT_08024470),0);
  lv_obj_set_style(uVar1,DAT_08024484);
  lv_obj_set_size(uVar1,0xa0,0x1a);
  lv_obj_align(uVar1,(lv_obj_t *)(*DAT_08024470),1,0,0);
  uVar2 = lv_obj_create((lv_obj_t *)(*DAT_08024470),uVar1);
  lv_obj_set_size(uVar2,0xa0,100);
  lv_obj_align(uVar2,(lv_obj_t *)(*DAT_08024470),5,0,0);
  uVar3 = lv_label_create(uVar1,0);
  lv_obj_set_style_wrapper_9(uVar3,0,DAT_08024478);
  lv_label_set_text(uVar3,*(undefined4 *)(literal_system_info_title_table_ptr + (uint)*(byte *)*DAT_08024488 * 4));
  lv_obj_align(uVar3,uVar1,7,5,0);
  uVar1 = lv_label_create(uVar2,0);
  lv_obj_set_style_wrapper_9(uVar1,0,DAT_08024478);
  lv_label_set_text_fmt(uVar1,s__s___x__02x_08024493 + 1,
               *(undefined4 *)(_DAT_08024490 + (uint)*(byte *)*DAT_08024488 * 4),1,0);
  lv_obj_align(uVar1,uVar2,1,3,10);
  uVar3 = lv_label_create(uVar2,uVar1);
  lv_label_set_text_fmt(uVar3,s__s___x__02d_080244a3 + 1,
               *(undefined4 *)(_DAT_080244a0 + (uint)*(byte *)*DAT_08024488 * 4),2,0x11);
  lv_obj_align(uVar3,uVar1,0xc,0,6);
  uVar1 = lv_label_create(uVar2,uVar1);
  lv_obj_set_style_wrapper_9(uVar1,0,DAT_08024478);
  for (uVar4 = 0; uVar4 < 0xf; uVar4 = uVar4 + 1 & 0xff) {
    bVar5 = *(char *)(b6neo_identity_template_ptr_080244b0 + uVar4) + bVar5;
  }
  lv_label_set_text_fmt(uVar1,DAT_080244b4,0x31,0x30,0x30,0x31,0x39,0x38,1,0,0,0,0,2,0x11,1,0,~bVar5 + 1);
  lv_obj_align(uVar1,uVar3,0xc,0,6);
  return;
}

/* 0x08024274 - Bring the Battery Meter screen forward and build its widgets. */
void initialize_battery_meter_screen(void)

{
  lv_obj_move_foreground((lv_obj_t *)(*DAT_08024290));
  build_battery_meter_screen((lv_obj_t *)(*DAT_08024290));
  *battery_meter_start_pending_ptr_08024294 = 1;
  return;
}

void initialize_dc_power_screen(void)

{
  int iVar1;
  lv_obj_t *uVar2;
  lv_obj_t *uVar3;
  lv_obj_t *uVar4;
  undefined2 local_20;
  undefined2 local_1c;
  undefined2 local_18;
  undefined2 local_14;
  
  lv_obj_move_foreground((lv_obj_t *)(*DAT_08024250));
  lv_style_copy(DAT_08024258,DAT_08024254);
  *(undefined4 *)(DAT_08024258 + 0x24) = DAT_0802425c;
  iVar1 = DAT_08024258;
  local_14 = (undefined2)*DAT_08024260;
  *(undefined2 *)(DAT_08024258 + 0x20) = local_14;
  lv_style_copy(DAT_08024264,iVar1);
  local_18 = (undefined2)DAT_08024260[1];
  *(undefined2 *)(DAT_08024264 + 0x20) = local_18;
  lv_style_copy(DAT_08024268,DAT_08024254);
  local_1c = (undefined2)DAT_08024260[2];
  *(undefined2 *)(DAT_08024268 + 2) = local_1c;
  local_20 = (undefined2)DAT_08024260[3];
  *(undefined2 *)(DAT_08024268 + 4) = local_20;
  uVar2 = lv_obj_create((lv_obj_t *)(*DAT_08024250),0);
  lv_obj_set_style(uVar2,DAT_08024268);
  lv_obj_set_size(uVar2,0xa0,0x1a);
  lv_obj_align(uVar2,(lv_obj_t *)(*DAT_08024250),1,0,0);
  uVar3 = lv_obj_create((lv_obj_t *)(*DAT_08024250),uVar2);
  lv_obj_set_size(uVar3,0xa0,100);
  lv_obj_align(uVar3,(lv_obj_t *)(*DAT_08024250),5,0,0);
  uVar4 = lv_label_create(uVar2,0);
  lv_obj_set_style_wrapper_8(uVar4,0,DAT_08024258);
  lv_label_set_text(uVar4,*(undefined4 *)(literal_dc_power_title_table_ptr + (uint)*(byte *)*DAT_0802426c * 4));
  lv_obj_align(uVar4,uVar2,7,5,0);
  build_dc_power_menu(uVar3);
  initialize_menu_roller_styles(DAT_0802425c);
  return;
}

void initialize_system_settings_screen(void)

{
  int iVar1;
  lv_obj_t *uVar2;
  lv_obj_t *uVar3;
  lv_obj_t *uVar4;
  undefined2 local_20;
  undefined2 local_1c;
  undefined2 local_14;
  
  lv_obj_move_foreground((lv_obj_t *)(*DAT_08024124));
  lv_style_copy(DAT_0802412c,DAT_08024128);
  *(undefined4 *)(DAT_0802412c + 0x24) = DAT_08024130;
  iVar1 = DAT_0802412c;
  local_14 = (undefined2)*DAT_08024134;
  *(undefined2 *)(DAT_0802412c + 0x20) = local_14;
  lv_style_copy(DAT_08024138,iVar1);
  *(undefined2 *)(DAT_08024138 + 0x20) = 0;
  lv_style_copy(DAT_0802413c,DAT_08024128);
  local_1c = (undefined2)DAT_08024134[1];
  *(undefined2 *)(DAT_0802413c + 2) = local_1c;
  local_20 = (undefined2)DAT_08024134[2];
  *(undefined2 *)(DAT_0802413c + 4) = local_20;
  uVar2 = lv_obj_create((lv_obj_t *)(*DAT_08024124),0);
  lv_obj_set_style(uVar2,DAT_0802413c);
  lv_obj_set_size(uVar2,0xa0,0x1a);
  lv_obj_align(uVar2,(lv_obj_t *)(*DAT_08024124),1,0,0);
  uVar3 = lv_obj_create((lv_obj_t *)(*DAT_08024124),uVar2);
  lv_obj_set_size(uVar3,0xa0,100);
  lv_obj_align(uVar3,(lv_obj_t *)(*DAT_08024124),5,0,0);
  uVar4 = lv_label_create(uVar2,0);
  lv_obj_set_style_wrapper_7(uVar4,0,DAT_0802412c);
  lv_label_set_text(uVar4,*(undefined4 *)(literal_system_settings_title_table_ptr + (uint)*(byte *)*DAT_08024140 * 4));
  lv_obj_align(uVar4,uVar2,7,5,0);
  initialize_menu_roller_styles(DAT_08024130);
  build_preference_menu(uVar3);
  refresh_preference_menu_highlight();
  return;
}

/* 0x08023F10 - Recovered from Thumb. Build >Task Parameters and the rows
 * illustrated in the manual's System Setting table (p. 30). */
void initialize_task_parameters_screen(void)

{
  lv_obj_t *screen = *task_parameters_screen_slot_08023ffc;
  lv_obj_t *header;
  lv_obj_t *content;
  lv_obj_t *title;

  lv_obj_move_foreground(screen);
  lv_style_copy(task_parameters_title_style_addr_08024004,task_parameters_base_style_addr_08024000);
  *(undefined4 *)(task_parameters_title_style_addr_08024004 + 0x24) = task_parameters_font_ptr_08024008;
  *(ushort *)(task_parameters_title_style_addr_08024004 + 0x20) = (ushort)task_parameters_color_table_0802400c[0];
  lv_style_copy(task_parameters_header_style_addr_08024010,task_parameters_base_style_addr_08024000);
  *(ushort *)(task_parameters_header_style_addr_08024010 + 2) = (ushort)task_parameters_color_table_0802400c[1];
  *(ushort *)(task_parameters_header_style_addr_08024010 + 4) = (ushort)task_parameters_color_table_0802400c[2];
  initialize_menu_roller_styles(task_parameters_font_ptr_08024008);
  header = lv_obj_create(screen,0);
  lv_obj_set_style(header,task_parameters_header_style_addr_08024010);
  lv_obj_set_size(header,160,26);
  lv_obj_align(header,screen,1,0,0);
  content = lv_obj_create(screen,header);
  lv_obj_set_size(content,160,100);
  lv_obj_align(content,screen,5,0,0);
  title = lv_label_create(header,0);
  lv_obj_set_style_wrapper_6(title,0,task_parameters_title_style_addr_08024004);
  lv_label_set_text(title,task_parameters_title_table_08024018[**task_parameters_language_slot_08024014]);
  lv_obj_align(title,header,7,5,0);
  update_endofchg_screen(content);
  return;
}

void initialize_system_setting_screen(void)

{
  int iVar1;
  lv_obj_t *uVar2;
  lv_obj_t *uVar3;
  lv_obj_t *uVar4;
  undefined2 local_24;
  undefined2 local_20;
  undefined2 local_1c;
  undefined2 local_14;
  
  lv_obj_move_foreground((lv_obj_t *)(*system_settings_screen_slot_08023ed4));
  lv_style_copy(DAT_08023edc,DAT_08023ed8);
  *(undefined4 *)(DAT_08023edc + 0x24) = DAT_08023ee0;
  iVar1 = DAT_08023edc;
  local_14 = (undefined2)*DAT_08023ee4;
  *(undefined2 *)(DAT_08023edc + 0x20) = local_14;
  lv_style_copy(DAT_08023ee8,iVar1);
  *(undefined2 *)(DAT_08023ee8 + 0x20) = 0;
  lv_style_copy(DAT_08023eec,DAT_08023edc);
  local_1c = (undefined2)DAT_08023ee4[1];
  *(undefined2 *)(DAT_08023eec + 2) = local_1c;
  local_20 = (undefined2)DAT_08023ee4[2];
  *(undefined2 *)(DAT_08023eec + 4) = local_20;
  uVar2 = lv_obj_create((lv_obj_t *)(*system_settings_screen_slot_08023ed4),0);
  lv_obj_set_style(uVar2,DAT_08023eec);
  lv_obj_set_size(uVar2,0xa0,0x1a);
  lv_obj_align(uVar2,(lv_obj_t *)(*system_settings_screen_slot_08023ed4),1,0,0);
  uVar3 = lv_obj_create((lv_obj_t *)(*system_settings_screen_slot_08023ed4),uVar2);
  lv_obj_set_size(uVar3,0xa0,100);
  lv_obj_align(uVar3,(lv_obj_t *)(*system_settings_screen_slot_08023ed4),5,0,0);
  uVar4 = lv_label_create(uVar2,0);
  lv_obj_set_style_wrapper_5(uVar4,0,DAT_08023edc);
  lv_label_set_text(uVar4,*(undefined4 *)(literal_system_setting_title_table_ptr + (uint)*(byte *)*ui_language_state_slot_08023ef0 * 4));
  lv_obj_align(uVar4,uVar2,7,5,0);
  build_system_settings_menu(uVar3);
  iVar1 = menu_row_pressed_style_08023f0c;
  if ((*system_settings_last_opened_row_ptr_08023ef8 == 0) || (8 < *system_settings_last_opened_row_ptr_08023ef8)) {
    if ((*primary_settings_mode_byte_ptr_08023f04 == '\x01') || (*(short *)(secondary_settings_ptr_08023f08 + 0x1a) == 2)) {
      local_24 = (undefined2)DAT_08023ee4[3];
      *(undefined2 *)(menu_row_pressed_style_08023f0c + 2) = local_24;
      *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
    }
    else {
      local_24 = (undefined2)DAT_08023ee4[4];
      *(undefined2 *)(menu_row_pressed_style_08023f0c + 2) = local_24;
      *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
    }
    lv_list_set_style((lv_obj_t *)(*system_settings_list_slot_08023f00),5,menu_row_pressed_style_08023f0c);
  }
  else {
    lv_list_set_btn_selected((lv_obj_t *)(*system_settings_list_slot_08023f00),*(undefined4 *)(system_settings_row_slots_08023efc + (uint)*system_settings_last_opened_row_ptr_08023ef8 * 4));
    *system_settings_last_opened_row_ptr_08023ef8 = 0;
  }
  return;
}

void initialize_charge_setting_screen(void)

{
  lv_obj_move_foreground((lv_obj_t *)(*DAT_08023d5c));
  build_charge_setting_screen((lv_obj_t *)(*DAT_08023d5c));
  return;
}

void initialize_cell_monitor_screen(void)

{
  if ((((*(char *)(DAT_08023d2c + 2) == '\x04') || (*(char *)(DAT_08023d2c + 2) == '\x05')) ||
      (*(char *)(DAT_08023d2c + 2) == '\x06')) && (*DAT_08023d30 != -1)) {
    *cell_monitor_cycle_layout_flag_ptr_08023d34 = 1;
  }
  else {
    *cell_monitor_cycle_layout_flag_ptr_08023d34 = 0;
  }
  /* Page 2 is the input supply readout. Startup PD preview enters directly here. */
  if (*startup_pd_preview_active_ptr_08023d38 != '\0') {
    *cell_monitor_page_ptr_08023d3c = 2;
  }
  lv_obj_move_foreground((lv_obj_t *)(*DAT_08023d40));
  build_cell_monitor_screen((lv_obj_t *)(*DAT_08023d40));
  *active_screen_id_ptr_08023d44 = 2;
  return;
}

void initialize_calibrate_screen(void)

{
  lv_obj_move_foreground((lv_obj_t *)(*DAT_08023cd0));
  build_calibrate_screen((lv_obj_t *)(*DAT_08023cd0));
  *output_debug_mode_ptr_08023cd4 = 0;
  set_output_pwm_period_profile();
  return;
}

/* Bring the main screen forward, build its widgets and optionally show the startup warning. */
void initialize_main_charger_screen(void)

{
  lv_obj_t *uVar1;
  
  *main_dashboard_dc_view_latched_ptr_08023c94 = 0;
  lv_obj_move_foreground((lv_obj_t *)(*DAT_08023c98));
  build_main_charger_screen((lv_obj_t *)(*DAT_08023c98));
  *active_screen_id_ptr_08023c9c = 1;
  if (((*startup_warning_active_ptr_08023ca0 == '\x01') && (*DAT_08023ca4 < 2)) &&
     (*(char *)(DAT_08023ca8 + 0x20) == '\x01')) {
    uVar1 = build_startup_warning_overlay((lv_obj_t *)(*DAT_08023c98));
    *startup_warning_widget_slot_08023cac = uVar1;
  }
  else {
    *startup_warning_active_ptr_08023ca0 = '\0';
  }
  return;
}

/* 0x08020AA4 - Dispatch to the DC dashboard when DC Power is active or its layout is latched for the current screen. */
void refresh_main_charger_readouts(undefined4 param_1,undefined4 param_2,uint param_3,uint param_4)

{
  uint *puVar1;
  int iVar2;
  undefined4 local_10;
  uint local_c;
  uint local_8;
  
  local_10 = param_2;
  local_c = param_3;
  local_8 = param_4;
  select_localized_task_mode_table();
  local_8 = (uint)*(ushort *)(DAT_08020b30 + 0x3a);
  if (((DAT_08020b30[4] == '\0') || (DAT_08020b30[1] == -0x56)) || (*DAT_08020b30 == '\x05')) {
    local_8 = 0;
  }
  local_10 = *(undefined4 *)(DAT_08020b30 + 0x40);
  FUN_08024ac0(&local_c);
  puVar1 = DAT_08020b38;
  *DAT_08020b38 = (local_8 & 0xffff) * (local_c & 0xffff) + *DAT_08020b34;
  local_8 = *puVar1 / (local_c & 0xffff) & 0xffff;
  *DAT_08020b38 = *DAT_08020b38 / 1000000;
  iVar2 = is_dc_power_mode();
  if ((iVar2 == 0) && (*main_dashboard_dc_view_latched_ptr_08020b3c != '\x01')) {
    refresh_battery_charge_dashboard(&local_10,&local_8,&local_c);
  }
  else {
    refresh_dc_power_dashboard();
  }
  return;
}

/* 0x08020384 - Build six editable cell reference labels in a 2-by-3 grid under Set Vref.
 * The alternate branch builds one pack reference. Both use three decimal places. Manual p. 25. */
void build_voltage_calibration_reference_readouts(lv_obj_t *calibration_panel,undefined4 *reference_label_slots,lv_obj_t *label_template)

{
  undefined4 uVar1;
  uint cell_index;
  undefined8 uVar3;
  
  for (cell_index = 0; cell_index < 6; cell_index = cell_index + 1 & 0xff) {
    lv_style_copy(DAT_080205f4 + cell_index * 0x3c,DAT_080205f8);
    voltage_calibration_reference_mv_08020600[cell_index] = *(undefined2 *)(DAT_080205fc + cell_index * 2);
  }
  voltage_calibration_reference_mv_08020600[6] = *(undefined2 *)(DAT_080205fc + 0x3a);
  if (*(char *)(DAT_080205fc + 0x93) == '\0') {
    uVar1 = lv_label_create(calibration_panel,label_template);
    *reference_label_slots = uVar1;
    lv_obj_set_style_wrapper_12((lv_obj_t *)(*reference_label_slots),0,DAT_080205f4);
    uVar1 = uint32_to_float32(*voltage_calibration_reference_mv_08020600);
    soft_float32_divide(uVar1,DAT_08020604);
    uVar3 = float32_to_float64();
    lv_label_set_text_fmt((lv_obj_t *)(*reference_label_slots),format_calibration_cell_1_reference_volts_08020608,(int)uVar3,(int)((ulonglong)uVar3 >> 0x20));
    lv_obj_align((lv_obj_t *)(*reference_label_slots),calibration_panel,1,10,0x14);
    uVar1 = lv_label_create(calibration_panel,(lv_obj_t *)(*reference_label_slots));
    reference_label_slots[1] = uVar1;
    lv_obj_set_style_wrapper_12((lv_obj_t *)(reference_label_slots[1]),0,DAT_080205f4 + 0x3c);
    uVar1 = uint32_to_float32(voltage_calibration_reference_mv_08020600[1]);
    soft_float32_divide(uVar1,DAT_08020604);
    uVar3 = float32_to_float64();
    lv_label_set_text_fmt((lv_obj_t *)(reference_label_slots[1]),format_calibration_cell_2_reference_volts_08020614,(int)uVar3,(int)((ulonglong)uVar3 >> 0x20));
    lv_obj_align((lv_obj_t *)(reference_label_slots[1]),(lv_obj_t *)(*reference_label_slots),0xc,0,0);
    uVar1 = lv_label_create(calibration_panel,(lv_obj_t *)(*reference_label_slots));
    reference_label_slots[2] = uVar1;
    lv_obj_set_style_wrapper_12((lv_obj_t *)(reference_label_slots[2]),0,DAT_080205f4 + 0x78);
    uVar1 = uint32_to_float32(voltage_calibration_reference_mv_08020600[2]);
    soft_float32_divide(uVar1,DAT_08020604);
    uVar3 = float32_to_float64();
    lv_label_set_text_fmt((lv_obj_t *)(reference_label_slots[2]),format_calibration_cell_3_reference_volts_08020620,(int)uVar3,(int)((ulonglong)uVar3 >> 0x20));
    lv_obj_align((lv_obj_t *)(reference_label_slots[2]),(lv_obj_t *)(reference_label_slots[1]),0xc,0,0);
    uVar1 = lv_label_create(calibration_panel,(lv_obj_t *)(*reference_label_slots));
    reference_label_slots[3] = uVar1;
    lv_obj_set_style_wrapper_12((lv_obj_t *)(reference_label_slots[3]),0,DAT_080205f4 + 0xb4);
    uVar1 = uint32_to_float32(voltage_calibration_reference_mv_08020600[3]);
    soft_float32_divide(uVar1,DAT_08020604);
    uVar3 = float32_to_float64();
    lv_label_set_text_fmt((lv_obj_t *)(reference_label_slots[3]),format_calibration_cell_4_reference_volts_0802062c,(int)uVar3,(int)((ulonglong)uVar3 >> 0x20));
    lv_obj_align((lv_obj_t *)(reference_label_slots[3]),calibration_panel,2,0x1e,0x14);
    uVar1 = lv_label_create(calibration_panel,(lv_obj_t *)(*reference_label_slots));
    reference_label_slots[4] = uVar1;
    lv_obj_set_style_wrapper_12((lv_obj_t *)(reference_label_slots[4]),0,DAT_080205f4 + 0xf0);
    uVar1 = uint32_to_float32(voltage_calibration_reference_mv_08020600[4]);
    soft_float32_divide(uVar1,DAT_08020604);
    uVar3 = float32_to_float64();
    lv_label_set_text_fmt((lv_obj_t *)(reference_label_slots[4]),format_calibration_cell_5_reference_volts_08020638,(int)uVar3,(int)((ulonglong)uVar3 >> 0x20));
    lv_obj_align((lv_obj_t *)(reference_label_slots[4]),(lv_obj_t *)(reference_label_slots[3]),0xc,0,0);
    uVar1 = lv_label_create(calibration_panel,(lv_obj_t *)(*reference_label_slots));
    reference_label_slots[5] = uVar1;
    lv_obj_set_style_wrapper_12((lv_obj_t *)(reference_label_slots[5]),0,DAT_08020644);
    uVar1 = uint32_to_float32(voltage_calibration_reference_mv_08020600[5]);
    soft_float32_divide(uVar1,DAT_08020604);
    uVar3 = float32_to_float64();
    lv_label_set_text_fmt((lv_obj_t *)(reference_label_slots[5]),format_calibration_cell_6_reference_volts_08020648,(int)uVar3,(int)((ulonglong)uVar3 >> 0x20));
    lv_obj_align((lv_obj_t *)(reference_label_slots[5]),(lv_obj_t *)(reference_label_slots[4]),0xc,0,0);
  }
  else if (*(char *)(DAT_080205fc + 0x93) == '\x01') {
    lv_style_copy(DAT_08020644 + 0x3c,DAT_080205f8);
    uVar1 = lv_label_create(calibration_panel,label_template);
    reference_label_slots[6] = uVar1;
    lv_obj_set_style_wrapper_12((lv_obj_t *)(reference_label_slots[6]),0,DAT_08020644 + 0x3c);
    uVar1 = uint32_to_float32(voltage_calibration_reference_mv_08020600[6]);
    soft_float32_divide(uVar1,DAT_08020604);
    uVar3 = float32_to_float64();
    lv_label_set_text_fmt((lv_obj_t *)(reference_label_slots[6]),format_calibration_pack_reference_volts_08020654,(int)uVar3,(int)((ulonglong)uVar3 >> 0x20));
    lv_obj_align((lv_obj_t *)(reference_label_slots[6]),calibration_panel,0,0,0xfffffff6);
  }
  return;
}

/* 0x0802010C - Build the Battery Meter grid with cells 1-3 on the left and 4-6 on the right.
 * Initially display volts to two decimal places and pack voltage on the Sigma row.
 * The refresh path can reuse the labels for milliohms. Manual p. 27. */
void build_battery_meter_cell_readouts(lv_obj_t *meter_panel,undefined4 *cell_label_slots,lv_obj_t *label_template,undefined4 param_4)

{
  undefined4 uVar1;
  undefined8 uVar2;
  
  uVar1 = lv_label_create(meter_panel,label_template,label_template,param_4,param_4);
  *cell_label_slots = uVar1;
  lv_label_set_text_fmt((lv_obj_t *)(*cell_label_slots),format_battery_meter_cell_1_volts_08020324,*(ushort *)(charger_runtime_addr_08020320 + 8) / 1000,
               ((uint)*(ushort *)(charger_runtime_addr_08020320 + 8) % 1000) / 10);
  lv_obj_align((lv_obj_t *)(*cell_label_slots),meter_panel,1,10,5);
  uVar1 = lv_label_create(meter_panel,(lv_obj_t *)(*cell_label_slots));
  cell_label_slots[1] = uVar1;
  lv_label_set_text_fmt((lv_obj_t *)(cell_label_slots[1]),format_battery_meter_cell_2_volts_08020330,*(ushort *)(charger_runtime_addr_08020320 + 10) / 1000,
               ((uint)*(ushort *)(charger_runtime_addr_08020320 + 10) % 1000) / 10);
  lv_obj_align((lv_obj_t *)(cell_label_slots[1]),(lv_obj_t *)(*cell_label_slots),0xc,0,5);
  uVar1 = lv_label_create(meter_panel,(lv_obj_t *)(*cell_label_slots));
  cell_label_slots[2] = uVar1;
  lv_label_set_text_fmt((lv_obj_t *)(cell_label_slots[2]),format_battery_meter_cell_3_volts_0802033c,*(ushort *)(charger_runtime_addr_08020320 + 0xc) / 1000,
               ((uint)*(ushort *)(charger_runtime_addr_08020320 + 0xc) % 1000) / 10);
  lv_obj_align((lv_obj_t *)(cell_label_slots[2]),(lv_obj_t *)(cell_label_slots[1]),0xc,0,5);
  uVar1 = lv_label_create(meter_panel,(lv_obj_t *)(*cell_label_slots));
  cell_label_slots[3] = uVar1;
  lv_label_set_text_fmt((lv_obj_t *)(cell_label_slots[3]),format_battery_meter_cell_4_volts_08020348,*(ushort *)(charger_runtime_addr_08020320 + 0xe) / 1000,
               ((uint)*(ushort *)(charger_runtime_addr_08020320 + 0xe) % 1000) / 10);
  lv_obj_align((lv_obj_t *)(cell_label_slots[3]),meter_panel,2,0x1e,5);
  uVar1 = lv_label_create(meter_panel,(lv_obj_t *)(*cell_label_slots));
  cell_label_slots[4] = uVar1;
  lv_label_set_text_fmt((lv_obj_t *)(cell_label_slots[4]),format_battery_meter_cell_5_volts_08020354,*(ushort *)(charger_runtime_addr_08020320 + 0x10) / 1000,
               ((uint)*(ushort *)(charger_runtime_addr_08020320 + 0x10) % 1000) / 10);
  lv_obj_align((lv_obj_t *)(cell_label_slots[4]),(lv_obj_t *)(cell_label_slots[3]),0xc,0,5);
  uVar1 = lv_label_create(meter_panel,(lv_obj_t *)(*cell_label_slots));
  cell_label_slots[5] = uVar1;
  lv_label_set_text_fmt((lv_obj_t *)(cell_label_slots[5]),format_battery_meter_cell_6_volts_08020360,*(ushort *)(charger_runtime_addr_08020320 + 0x12) / 1000,
               ((uint)*(ushort *)(charger_runtime_addr_08020320 + 0x12) % 1000) / 10);
  lv_obj_align((lv_obj_t *)(cell_label_slots[5]),(lv_obj_t *)(cell_label_slots[4]),0xc,0,5);
  uVar1 = lv_label_create(meter_panel,(lv_obj_t *)(*cell_label_slots));
  *battery_meter_total_label_slot_0802036c = uVar1;
  uVar1 = uint32_to_float32(*(undefined2 *)(charger_runtime_addr_08020320 + 0x4e));
  soft_float32_divide(uVar1,DAT_08020370);
  uVar2 = float32_to_float64();
  lv_label_set_text_fmt((lv_obj_t *)(*battery_meter_total_label_slot_0802036c),format_battery_meter_total_volts_08020374,(int)uVar2,(int)((ulonglong)uVar2 >> 0x20));
  lv_obj_align((lv_obj_t *)(*battery_meter_total_label_slot_0802036c),meter_panel,4,10,0xfffffffb);
  uVar1 = lv_label_create(meter_panel,(lv_obj_t *)(*cell_label_slots));
  *battery_meter_status_label_slot_08020380 = uVar1;
  return;
}

/* 0x0801FE94 - Create six cell-voltage labels and the pack total/spread label. */
void update_cellmonitor_screen(lv_obj_t *cell_panel,undefined4 *cell_label_slots,lv_obj_t *label_template,undefined4 param_4)

{
  undefined4 new_label;
  undefined4 pack_mv_f32;
  undefined8 pack_volts_f64;
  
  new_label = lv_label_create(cell_panel,label_template,label_template,param_4,param_4);
  /* Cells 1-6 each display a custom glyph and volts with two decimal places.
   * The source is six consecutive mV readings from measurement state +0x08. */
  *cell_label_slots = new_label;
  lv_label_set_text_fmt((lv_obj_t *)(*cell_label_slots),&fmt_cell_1_volts_080200a8,*(ushort *)(charge_measurements_addr_080200a4 + 8) / 1000,
               ((uint)*(ushort *)(charge_measurements_addr_080200a4 + 8) % 1000) / 10);
  lv_obj_align((lv_obj_t *)(*cell_label_slots),cell_panel,1,10,5);
  new_label = lv_label_create(cell_panel,(lv_obj_t *)(*cell_label_slots));
  cell_label_slots[1] = new_label;
  lv_label_set_text_fmt((lv_obj_t *)(cell_label_slots[1]),&fmt_cell_2_volts_080200b4,*(ushort *)(charge_measurements_addr_080200a4 + 10) / 1000,
               ((uint)*(ushort *)(charge_measurements_addr_080200a4 + 10) % 1000) / 10);
  lv_obj_align((lv_obj_t *)(cell_label_slots[1]),(lv_obj_t *)(*cell_label_slots),0xc,0,5);
  new_label = lv_label_create(cell_panel,(lv_obj_t *)(*cell_label_slots));
  cell_label_slots[2] = new_label;
  lv_label_set_text_fmt((lv_obj_t *)(cell_label_slots[2]),&fmt_cell_3_volts_080200c0,*(ushort *)(charge_measurements_addr_080200a4 + 0xc) / 1000,
               ((uint)*(ushort *)(charge_measurements_addr_080200a4 + 0xc) % 1000) / 10);
  lv_obj_align((lv_obj_t *)(cell_label_slots[2]),(lv_obj_t *)(cell_label_slots[1]),0xc,0,5);
  new_label = lv_label_create(cell_panel,(lv_obj_t *)(*cell_label_slots));
  cell_label_slots[3] = new_label;
  lv_label_set_text_fmt((lv_obj_t *)(cell_label_slots[3]),&fmt_cell_4_volts_080200cc,*(ushort *)(charge_measurements_addr_080200a4 + 0xe) / 1000,
               ((uint)*(ushort *)(charge_measurements_addr_080200a4 + 0xe) % 1000) / 10);
  lv_obj_align((lv_obj_t *)(cell_label_slots[3]),cell_panel,2,0x1e,5);
  new_label = lv_label_create(cell_panel,(lv_obj_t *)(*cell_label_slots));
  cell_label_slots[4] = new_label;
  lv_label_set_text_fmt((lv_obj_t *)(cell_label_slots[4]),&fmt_cell_5_volts_080200d8,*(ushort *)(charge_measurements_addr_080200a4 + 0x10) / 1000,
               ((uint)*(ushort *)(charge_measurements_addr_080200a4 + 0x10) % 1000) / 10);
  lv_obj_align((lv_obj_t *)(cell_label_slots[4]),(lv_obj_t *)(cell_label_slots[3]),0xc,0,5);
  new_label = lv_label_create(cell_panel,(lv_obj_t *)(*cell_label_slots));
  cell_label_slots[5] = new_label;
  lv_label_set_text_fmt((lv_obj_t *)(cell_label_slots[5]),&fmt_cell_6_volts_080200e4,*(ushort *)(charge_measurements_addr_080200a4 + 0x12) / 1000,
               ((uint)*(ushort *)(charge_measurements_addr_080200a4 + 0x12) % 1000) / 10);
  lv_obj_align((lv_obj_t *)(cell_label_slots[5]),(lv_obj_t *)(cell_label_slots[4]),0xc,0,5);
  new_label = lv_label_create(cell_panel,(lv_obj_t *)(*cell_label_slots));
  /* Summary shows Σ (pack voltage in V) and Δ (highest minus lowest cell in mV). */
  *cell_total_spread_label_slot_080200f0 = new_label;
  pack_mv_f32 = uint32_to_float32(*(undefined2 *)(charge_measurements_addr_080200a4 + 0x4e));
  soft_float32_divide(pack_mv_f32,millivolts_per_volt_f32_080200f4);
  pack_volts_f64 = float32_to_float64();
  lv_label_set_text_fmt((lv_obj_t *)(*cell_total_spread_label_slot_080200f0),&fmt_cell_total_and_spread_080200f8,(int)pack_volts_f64,(int)((ulonglong)pack_volts_f64 >> 0x20),
               (uint)*(ushort *)(charge_measurements_addr_080200a4 + 0x2c) - (uint)*(ushort *)(charge_measurements_addr_080200a4 + 0x2e));
  lv_obj_align((lv_obj_t *)(*cell_total_spread_label_slot_080200f0),(lv_obj_t *)(cell_label_slots[2]),0xc,0,3);
  return;
}

/* 0x0801FAF4 - Create and seed the charging screen readouts.
 * Slot 0 is the existing voltage/current panel. The periodic display
 * refresh reuses the label handles created here.
 */
void update_charging_screen(lv_obj_t *charging_panel,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  undefined4 *charging_labels;
  undefined4 new_label;
  lv_obj_t *voltage_current_panel;
  undefined4 initial_energy_wh;
  
  voltage_current_panel = (lv_obj_t *)*charging_screen_label_slots_0801fe38;
  /* Voltage readout and its "V" unit. The numeric label is in slot 3. */
  new_label = lv_label_create(voltage_current_panel,0,param_3,param_4,param_4);
  charging_labels = charging_screen_label_slots_0801fe38;
  charging_screen_label_slots_0801fe38[4] = new_label;
  lv_obj_set_style_wrapper_1((lv_obj_t *)(charging_labels[4]),0,DAT_0801fe3c);
  lv_label_set_text((lv_obj_t *)(charging_screen_label_slots_0801fe38[4]),&DAT_0801fe40);
  lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801fe38[4]),voltage_current_panel,8,0xfffffff1,0xfffffff5);
  new_label = lv_label_create(voltage_current_panel,0);
  charging_labels = charging_screen_label_slots_0801fe38;
  charging_screen_label_slots_0801fe38[3] = new_label;
  lv_obj_set_style_wrapper_1((lv_obj_t *)(charging_labels[3]),0,DAT_0801fe44);
  lv_label_set_text_fmt((lv_obj_t *)(charging_screen_label_slots_0801fe38[3]),s__02d__02d_0801fe4c,*initial_charging_voltage_mv_ptr_0801fe48 / 1000,*initial_charging_voltage_mv_ptr_0801fe48 % 1000);
  lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801fe38[3]),(lv_obj_t *)(charging_screen_label_slots_0801fe38[4]),0x11,0,1);
  /* Current readout and its "A" unit. The numeric label is in slot 1. */
  new_label = lv_label_create(voltage_current_panel,(lv_obj_t *)(charging_screen_label_slots_0801fe38[4]));
  charging_labels = charging_screen_label_slots_0801fe38;
  charging_screen_label_slots_0801fe38[2] = new_label;
  lv_label_set_text((lv_obj_t *)(charging_labels[2]),&DAT_0801fe58);
  lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801fe38[2]),voltage_current_panel,8,0xfffffff1,0xb);
  new_label = lv_label_create(voltage_current_panel,(lv_obj_t *)(charging_screen_label_slots_0801fe38[3]));
  charging_labels = charging_screen_label_slots_0801fe38;
  charging_screen_label_slots_0801fe38[1] = new_label;
  lv_obj_set_style_wrapper_1((lv_obj_t *)(charging_labels[1]),0,DAT_0801fe44);
  lv_label_set_text_fmt((lv_obj_t *)(charging_screen_label_slots_0801fe38[1]),s__02d__02d_0801fe4c,*initial_charging_current_ma_ptr_0801fe5c / 1000,*initial_charging_current_ma_ptr_0801fe5c % 1000);
  lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801fe38[1]),(lv_obj_t *)(charging_screen_label_slots_0801fe38[2]),0x11,0,1);
  /* Accumulated charge in mAh. Setup seeds this label from the voltage word.
   * The periodic display refresh supplies the actual charge reading. */
  new_label = lv_label_create(charging_panel,0);
  charging_labels = charging_screen_label_slots_0801fe38;
  charging_screen_label_slots_0801fe38[5] = new_label;
  lv_obj_set_height((lv_obj_t *)(charging_labels[5]),0x16);
  lv_obj_set_style_wrapper_1((lv_obj_t *)(charging_screen_label_slots_0801fe38[5]),0,DAT_0801fe44);
  lv_label_set_text_fmt((lv_obj_t *)(charging_screen_label_slots_0801fe38[5]),&DAT_0801fe60,*initial_charging_voltage_mv_ptr_0801fe48);
  lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801fe38[5]),charging_panel,4,5,0xfffffffb);
  /* The "mAh" unit goes next to the accumulated charge label. */
  new_label = lv_label_create(charging_panel,(lv_obj_t *)(charging_screen_label_slots_0801fe38[5]));
  charging_labels = charging_screen_label_slots_0801fe38;
  charging_screen_label_slots_0801fe38[6] = new_label;
  lv_obj_set_style_wrapper_1((lv_obj_t *)(charging_labels[6]),0,DAT_0801fe3c);
  lv_label_set_text((lv_obj_t *)(charging_screen_label_slots_0801fe38[6]),&DAT_0801fe64);
  lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801fe38[6]),(lv_obj_t *)(charging_screen_label_slots_0801fe38[5]),0x14,2,0xfffffffe);
  /* Power in W, from the initial voltage and current words. */
  new_label = lv_label_create(charging_panel,0);
  charging_labels = charging_screen_label_slots_0801fe38;
  charging_screen_label_slots_0801fe38[7] = new_label;
  lv_obj_set_height((lv_obj_t *)(charging_labels[7]),0x16);
  lv_obj_set_style_wrapper_1((lv_obj_t *)(charging_screen_label_slots_0801fe38[7]),0,DAT_0801fe44);
  lv_label_set_text_fmt((lv_obj_t *)(charging_screen_label_slots_0801fe38[7]),&DAT_0801fe60,(*initial_charging_current_ma_ptr_0801fe5c * *initial_charging_voltage_mv_ptr_0801fe48) / 1000000);
  lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801fe38[7]),charging_panel,3,0xfffffffb,10);
  /* The "W" unit goes next to the power label. */
  new_label = lv_label_create(charging_panel,(lv_obj_t *)(charging_screen_label_slots_0801fe38[6]));
  charging_labels = charging_screen_label_slots_0801fe38;
  charging_screen_label_slots_0801fe38[8] = new_label;
  lv_label_set_text((lv_obj_t *)(charging_labels[8]),&DAT_0801fe68);
  lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801fe38[8]),(lv_obj_t *)(charging_screen_label_slots_0801fe38[7]),0xe,0,0);
  /* Accumulated energy in Wh. Setup formats it as an integer. */
  new_label = lv_label_create(charging_panel,0);
  charging_labels = charging_screen_label_slots_0801fe38;
  charging_screen_label_slots_0801fe38[0xc] = new_label;
  lv_obj_set_height((lv_obj_t *)(charging_labels[0xc]),0x10);
  lv_obj_set_style_wrapper_1((lv_obj_t *)(charging_screen_label_slots_0801fe38[0xc]),0,DAT_0801fe3c);
  initial_energy_wh = float32_to_uint32(*DAT_0801fe6c);
  lv_label_set_text_fmt((lv_obj_t *)(charging_screen_label_slots_0801fe38[0xc]),&DAT_0801fe70,initial_energy_wh);
  lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801fe38[0xc]),charging_panel,6,0xfffffffb,0xffffffef);
  /* Elapsed time starts at "00:00:00". */
  new_label = lv_label_create(charging_panel,0);
  charging_labels = charging_screen_label_slots_0801fe38;
  charging_screen_label_slots_0801fe38[9] = new_label;
  lv_label_set_text((lv_obj_t *)(charging_labels[9]),s_00_00_00_0801fe78);
  lv_obj_set_style_wrapper_1((lv_obj_t *)(charging_screen_label_slots_0801fe38[9]),0,DAT_0801fe3c);
  lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801fe38[9]),(lv_obj_t *)(charging_screen_label_slots_0801fe38[0xc]),0xe,0,0xfffffffe);
  lv_obj_set_auto_realign((lv_obj_t *)(charging_screen_label_slots_0801fe38[9]),1);
  lv_obj_set_auto_realign((lv_obj_t *)(charging_screen_label_slots_0801fe38[1]),1);
  lv_obj_set_auto_realign((lv_obj_t *)(charging_screen_label_slots_0801fe38[3]),1);
  lv_obj_set_auto_realign((lv_obj_t *)(charging_screen_label_slots_0801fe38[5]),1);
  lv_obj_set_auto_realign((lv_obj_t *)(charging_screen_label_slots_0801fe38[7]),1);
  lv_obj_set_auto_realign((lv_obj_t *)(charging_screen_label_slots_0801fe38[0xc]),1);
  /* Localized status text. The English entry is "Rest" and starts hidden. */
  new_label = lv_label_create(charging_panel,0);
  charging_labels = charging_screen_label_slots_0801fe38;
  charging_screen_label_slots_0801fe38[10] = new_label;
  lv_obj_set_style_wrapper_1((lv_obj_t *)(charging_labels[10]),0,DAT_0801fe84);
  lv_label_set_text((lv_obj_t *)(charging_screen_label_slots_0801fe38[10]),*(undefined4 *)(DAT_0801fe8c + (uint)*(byte *)*DAT_0801fe88 * 4));
  lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801fe38[10]),voltage_current_panel,8,0xfffffff1,0);
  lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801fe38[10]),1);
  /* Rest countdown starts blank and hidden. */
  new_label = lv_label_create(charging_panel,0);
  *rest_countdown_label_slot_0801fe90 = new_label;
  lv_obj_set_style_wrapper_1((lv_obj_t *)(*rest_countdown_label_slot_0801fe90),0,DAT_0801fe3c);
  lv_label_set_text((lv_obj_t *)(*rest_countdown_label_slot_0801fe90),&DAT_0801fe74);
  lv_obj_align((lv_obj_t *)(*rest_countdown_label_slot_0801fe90),(lv_obj_t *)(charging_screen_label_slots_0801fe38[10]),0xc,0,0xfffffff8);
  lv_obj_set_hidden((lv_obj_t *)(*rest_countdown_label_slot_0801fe90),1);
  return;
}

/* 0x0801F97C - Create five charge labels and five discharge labels. The task order determines which column is on the left. */
void build_cell_monitor_cycle_columns(lv_obj_t *param_1,undefined4 *param_2,undefined4 *param_3,lv_obj_t *param_4)

{
  lv_obj_t *uVar1;
  uint uVar2;
  
  if (((*(char *)(DAT_0801fae8 + 0xb) == '\x02') || (*(char *)(DAT_0801fae8 + 0xb) == '\x01')) ||
     (*(char *)(DAT_0801fae8 + 0xb) == '\0')) {
    for (uVar2 = 0; uVar2 < 5; uVar2 = uVar2 + 1 & 0xff) {
      if (uVar2 == 0) {
        uVar1 = lv_label_create(param_1,param_4);
        *param_2 = uVar1;
      }
      else {
        uVar1 = lv_label_create(param_1,(lv_obj_t *)(*param_2));
        param_2[uVar2] = uVar1;
      }
      lv_label_set_text((lv_obj_t *)(param_2[uVar2]),str_literal_0801faec);
      if (uVar2 == 0) {
        lv_obj_align((lv_obj_t *)(*param_2),param_1,1,10,0);
      }
      else {
        lv_obj_align((lv_obj_t *)(param_2[uVar2]),(lv_obj_t *)(param_2[uVar2 - 1]),0xc,0,0);
      }
      uVar1 = lv_label_create(param_1,(lv_obj_t *)(*param_2));
      param_3[uVar2] = uVar1;
      lv_label_set_text((lv_obj_t *)(param_3[uVar2]),str_literal_0801faec);
      if (uVar2 == 0) {
        lv_obj_align((lv_obj_t *)(*param_3),param_1,2,0x1a,0);
      }
      else {
        lv_obj_align((lv_obj_t *)(param_3[uVar2]),(lv_obj_t *)(param_3[uVar2 - 1]),0xc,0,0);
      }
    }
  }
  else {
    for (uVar2 = 0; uVar2 < 5; uVar2 = uVar2 + 1 & 0xff) {
      if (uVar2 == 0) {
        uVar1 = lv_label_create(param_1,param_4);
        *param_3 = uVar1;
      }
      else {
        uVar1 = lv_label_create(param_1,(lv_obj_t *)(*param_3));
        param_3[uVar2] = uVar1;
      }
      lv_label_set_text((lv_obj_t *)(param_3[uVar2]),str_literal_0801faec);
      if (uVar2 == 0) {
        lv_obj_align((lv_obj_t *)(*param_3),param_1,1,10,0);
      }
      else {
        lv_obj_align((lv_obj_t *)(param_3[uVar2]),(lv_obj_t *)(param_3[uVar2 - 1]),0xc,0,0);
      }
      uVar1 = lv_label_create(param_1,(lv_obj_t *)(*param_3));
      param_2[uVar2] = uVar1;
      lv_label_set_text((lv_obj_t *)(param_2[uVar2]),str_literal_0801faec);
      if (uVar2 == 0) {
        lv_obj_align((lv_obj_t *)(*param_2),param_1,2,0x1a,0);
      }
      else {
        lv_obj_align((lv_obj_t *)(param_2[uVar2]),(lv_obj_t *)(param_2[uVar2 - 1]),0xc,0,0);
      }
    }
  }
  return;
}

/* 0x0801F7DC - Create three caption/value pairs for the DC/USB-C input page of Cell Monitor. */
void build_cell_monitor_input_supply_labels(lv_obj_t *monitor_panel,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  undefined4 *puVar1;
  lv_obj_t *new_label;
  
  new_label = lv_label_create(monitor_panel,0,param_3,param_4,param_4);
  puVar1 = cell_monitor_input_caption_slots_0801f968;
  *cell_monitor_input_caption_slots_0801f968 = new_label;
  lv_label_set_long_mode((lv_obj_t *)(*puVar1),5);
  if (*(char *)*DAT_0801f96c == '\x02') {
    lv_obj_set_size((lv_obj_t *)(*cell_monitor_input_caption_slots_0801f968),0x5a,0x16);
  }
  else if (*(char *)*DAT_0801f96c == '\x05') {
    lv_obj_set_size((lv_obj_t *)(*cell_monitor_input_caption_slots_0801f968),0x62,0x16);
  }
  else {
    lv_obj_set_size((lv_obj_t *)(*cell_monitor_input_caption_slots_0801f968),0x46,0x16);
  }
  lv_obj_set_style_wrapper_3((lv_obj_t *)(*cell_monitor_input_caption_slots_0801f968),0,DAT_0801f970);
  lv_label_set_text((lv_obj_t *)(*cell_monitor_input_caption_slots_0801f968),text_cell_monitor_input_label_blank_0801f974);
  lv_label_set_align((lv_obj_t *)(*cell_monitor_input_caption_slots_0801f968),2);
  lv_obj_align((lv_obj_t *)(*cell_monitor_input_caption_slots_0801f968),monitor_panel,1,0,10);
  new_label = lv_label_create(monitor_panel,(lv_obj_t *)(*cell_monitor_input_caption_slots_0801f968));
  puVar1 = cell_monitor_input_caption_slots_0801f968;
  cell_monitor_input_caption_slots_0801f968[1] = new_label;
  lv_label_set_text((lv_obj_t *)(puVar1[1]),text_cell_monitor_input_label_blank_0801f974);
  lv_obj_align((lv_obj_t *)(cell_monitor_input_caption_slots_0801f968[1]),(lv_obj_t *)(*cell_monitor_input_caption_slots_0801f968),0xe,0,0);
  new_label = lv_label_create(monitor_panel,(lv_obj_t *)(*cell_monitor_input_caption_slots_0801f968));
  puVar1 = cell_monitor_input_caption_slots_0801f968;
  cell_monitor_input_caption_slots_0801f968[2] = new_label;
  lv_label_set_text((lv_obj_t *)(puVar1[2]),text_cell_monitor_input_label_blank_0801f974);
  lv_obj_align((lv_obj_t *)(cell_monitor_input_caption_slots_0801f968[2]),(lv_obj_t *)(cell_monitor_input_caption_slots_0801f968[1]),0xe,0,0);
  new_label = lv_label_create(monitor_panel,(lv_obj_t *)(*cell_monitor_input_caption_slots_0801f968));
  puVar1 = cell_monitor_input_value_slots_0801f978;
  *cell_monitor_input_value_slots_0801f978 = new_label;
  lv_obj_set_size((lv_obj_t *)(*puVar1),0x50,0x16);
  lv_obj_set_style_wrapper_3((lv_obj_t *)(*cell_monitor_input_value_slots_0801f978),0,DAT_0801f970);
  lv_label_set_text((lv_obj_t *)(*cell_monitor_input_value_slots_0801f978),text_cell_monitor_input_label_blank_0801f974);
  lv_label_set_align((lv_obj_t *)(*cell_monitor_input_value_slots_0801f978),0);
  lv_obj_align((lv_obj_t *)(*cell_monitor_input_value_slots_0801f978),(lv_obj_t *)(*cell_monitor_input_caption_slots_0801f968),0x13,10,0);
  new_label = lv_label_create(monitor_panel,(lv_obj_t *)(*cell_monitor_input_value_slots_0801f978));
  puVar1 = cell_monitor_input_value_slots_0801f978;
  cell_monitor_input_value_slots_0801f978[1] = new_label;
  lv_label_set_text((lv_obj_t *)(puVar1[1]),text_cell_monitor_input_label_blank_0801f974);
  lv_label_set_align((lv_obj_t *)(cell_monitor_input_value_slots_0801f978[1]),0);
  lv_obj_align((lv_obj_t *)(cell_monitor_input_value_slots_0801f978[1]),(lv_obj_t *)(cell_monitor_input_caption_slots_0801f968[1]),0x13,10,0);
  new_label = lv_label_create(monitor_panel,(lv_obj_t *)(*cell_monitor_input_value_slots_0801f978));
  puVar1 = cell_monitor_input_value_slots_0801f978;
  cell_monitor_input_value_slots_0801f978[2] = new_label;
  lv_label_set_text((lv_obj_t *)(puVar1[2]),text_cell_monitor_input_label_blank_0801f974);
  lv_label_set_align((lv_obj_t *)(cell_monitor_input_value_slots_0801f978[2]),0);
  lv_obj_align((lv_obj_t *)(cell_monitor_input_value_slots_0801f978[2]),(lv_obj_t *)(cell_monitor_input_caption_slots_0801f968[2]),0x13,10,0);
  return;
}

/* 0x0801F2B0 - Build the Preference list and its current-value labels. */
void build_preference_menu(lv_obj_t *param_1)

{
  lv_obj_t *uVar1;
  
  init_shared_menu_list_styles(DAT_0801f5c4);
  uVar1 = lv_list_create(param_1,0);
  *DAT_0801f5c8 = uVar1;
  lv_obj_set_size((lv_obj_t *)(*DAT_0801f5c8),0xa0,100);
  lv_obj_align((lv_obj_t *)(*DAT_0801f5c8),param_1,1,0,0);
  lv_list_set_style((lv_obj_t *)(*DAT_0801f5c8),4,DAT_0801f5cc);
  lv_list_set_style((lv_obj_t *)(*DAT_0801f5c8),5,DAT_0801f5d0);
  lv_list_set_style((lv_obj_t *)(*DAT_0801f5c8),0,DAT_0801f5d4);
  lv_list_set_style((lv_obj_t *)(*DAT_0801f5c8),1,DAT_0801f5d8);
  uVar1 = lv_list_add_btn((lv_obj_t *)(*DAT_0801f5c8),0,
                       *(undefined4 *)(DAT_0801f5e0 + (uint)*(byte *)*DAT_0801f5dc * 4));
  *DAT_0801f5e4 = uVar1;
  uVar1 = lv_list_add_btn((lv_obj_t *)(*DAT_0801f5c8),0,
                       *(undefined4 *)(DAT_0801f5e8 + (uint)*(byte *)*DAT_0801f5dc * 4));
  DAT_0801f5e4[1] = uVar1;
  uVar1 = lv_list_add_btn((lv_obj_t *)(*DAT_0801f5c8),0,
                       *(undefined4 *)(DAT_0801f5ec + (uint)*(byte *)*DAT_0801f5dc * 4));
  DAT_0801f5e4[2] = uVar1;
  uVar1 = lv_list_add_btn((lv_obj_t *)(*DAT_0801f5c8),0,
                       *(undefined4 *)(DAT_0801f5f0 + (uint)*(byte *)*DAT_0801f5dc * 4));
  DAT_0801f5e4[3] = uVar1;
  uVar1 = lv_list_add_btn((lv_obj_t *)(*DAT_0801f5c8),0,
                       *(undefined4 *)(DAT_0801f5f4 + (uint)*(byte *)*DAT_0801f5dc * 4));
  DAT_0801f5e4[4] = uVar1;
  uVar1 = lv_list_add_btn((lv_obj_t *)(*DAT_0801f5c8),&DAT_0801f5fc,
                       *(undefined4 *)(DAT_0801f5f8 + (uint)*(byte *)*DAT_0801f5dc * 4));
  DAT_0801f5e4[5] = uVar1;
  uVar1 = lv_label_create(param_1,0);
  *DAT_0801f600 = uVar1;
  lv_obj_set_style_wrapper_7((lv_obj_t *)(*DAT_0801f600),0,DAT_0801f604);
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801f600),&DAT_0801f60c,
               *(undefined4 *)(DAT_0801f608 + (uint)*(byte *)*DAT_0801f5dc * 4));
  lv_obj_align((lv_obj_t *)(*DAT_0801f600),(lv_obj_t *)(*DAT_0801f5e4),8,0,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*DAT_0801f600),1);
  uVar1 = lv_label_create(param_1,(lv_obj_t *)(*DAT_0801f600));
  *DAT_0801f610 = uVar1;
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801f610),&DAT_0801f60c,
               *(undefined4 *)
                (DAT_0801f614 + (uint)*(byte *)*DAT_0801f5dc * 0x10 +
                (*(byte *)(DAT_0801f618 + 0x18) + 1) * 4));
  lv_obj_align((lv_obj_t *)(*DAT_0801f610),(lv_obj_t *)(DAT_0801f5e4[1]),8,0,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*DAT_0801f610),1);
  uVar1 = lv_label_create(param_1,(lv_obj_t *)(*DAT_0801f600));
  *DAT_0801f61c = uVar1;
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801f61c),&DAT_0801f60c,
               *(undefined4 *)
                (DAT_0801f614 + (uint)*(byte *)*DAT_0801f5dc * 0x10 +
                (uint)*(byte *)(DAT_0801f618 + 8) * 4));
  lv_obj_align((lv_obj_t *)(*DAT_0801f61c),(lv_obj_t *)(DAT_0801f5e4[2]),8,0,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*DAT_0801f61c),1);
  uVar1 = lv_label_create(param_1,(lv_obj_t *)(*DAT_0801f600));
  *DAT_0801f620 = uVar1;
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801f620),
               *(undefined4 *)
                (DAT_0801f624 + (uint)*(byte *)*DAT_0801f5dc * 8 +
                (uint)*(byte *)(DAT_0801f618 + 0x1c) * 4));
  lv_obj_align((lv_obj_t *)(*DAT_0801f620),(lv_obj_t *)(DAT_0801f5e4[3]),8,0,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*DAT_0801f620),1);
  uVar1 = lv_label_create(param_1,(lv_obj_t *)(*DAT_0801f600));
  *DAT_0801f628 = uVar1;
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801f628),&DAT_0801f60c,
               *(undefined4 *)
                (DAT_0801f62c + (uint)*(byte *)*DAT_0801f5dc * 8 +
                (uint)*(byte *)(DAT_0801f618 + 0x20) * 4));
  lv_obj_align((lv_obj_t *)(*DAT_0801f628),(lv_obj_t *)(DAT_0801f5e4[4]),8,0,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*DAT_0801f628),1);
  lv_label_set_align((lv_obj_t *)(*DAT_0801f628),2);
  lv_obj_set_event_cb((lv_obj_t *)(DAT_0801f5e4[4]),preference_menu_event_cb_ptr_0801f630);
  lv_label_set_align((lv_obj_t *)(*DAT_0801f600),2);
  lv_label_set_align((lv_obj_t *)(*DAT_0801f610),2);
  lv_label_set_align((lv_obj_t *)(*DAT_0801f61c),2);
  lv_label_set_align((lv_obj_t *)(*DAT_0801f620),2);
  lv_list_set_btn_selected((lv_obj_t *)(*DAT_0801f5c8),*DAT_0801f5e4);
  lv_page_set_anim_time((lv_obj_t *)(*DAT_0801f5c8),0);
  *DAT_0801f634 = *DAT_0801f5c8;
  lv_obj_set_event_cb((lv_obj_t *)(*DAT_0801f5c8),preference_menu_event_cb_ptr_0801f630);
  lv_obj_set_event_cb((lv_obj_t *)(*DAT_0801f5e4),preference_menu_event_cb_ptr_0801f630);
  lv_obj_set_event_cb((lv_obj_t *)(DAT_0801f5e4[1]),preference_menu_event_cb_ptr_0801f630);
  lv_obj_set_event_cb((lv_obj_t *)(DAT_0801f5e4[2]),preference_menu_event_cb_ptr_0801f630);
  lv_obj_set_event_cb((lv_obj_t *)(DAT_0801f5e4[3]),preference_menu_event_cb_ptr_0801f630);
  lv_obj_set_event_cb((lv_obj_t *)(DAT_0801f5e4[5]),preference_menu_event_cb_ptr_0801f630);
  return;
}

/* Screen 4 is titled "System Setting". Screen 5, reached through
 * its Preference row, is titled ">System Settings". */
void register_application_screens(void)

{
  initialize_screen_manager();
  register_main_charger_screen(1);
  register_cell_monitor_screen(2);
  register_charge_setting_screen(3);
  register_system_setting_screen(4);
  register_task_parameters_screen(7);
  register_system_settings_screen(5);
  register_dc_power_screen(0xb);
  register_battery_meter_screen(0xc);
  register_factory_settings_screen(8);
  register_system_info_screen(6);
  register_system_upgrade_screen(0xd);
  register_calibrate_screen(9);
  register_voltage_calibration_screen(10);
  register_regulatory_screen(0xe);
  register_dc_input_source_screen(0xf);
  *DAT_0801f2a8 = 1;
  (**(code **)(DAT_0801f2ac + 0x18))(*DAT_0801f2a8);
  return;
}

void register_charge_setting_screen(undefined4 param_1)

{
  undefined4 uVar1;
  
  uVar1 = get_screen_container_by_id(param_1);
  *DAT_0801eea0 = uVar1;
  (**(code **)(DAT_0801eea8 + 0x10))(param_1,initialize_charge_setting_screen_ptr_0801eeb0,0,DAT_0801eeac,DAT_0801eea4);
  return;
}

void register_calibrate_screen(undefined4 param_1)

{
  undefined4 uVar1;
  
  uVar1 = get_screen_container_by_id(param_1);
  *DAT_0801eed8 = uVar1;
  (**(code **)(DAT_0801eee0 + 0x10))(param_1,initialize_calibrate_screen_ptr_0801eee8,0,DAT_0801eee4,DAT_0801eedc);
  return;
}

void register_dc_power_screen(undefined4 param_1)

{
  undefined4 uVar1;
  
  uVar1 = get_screen_container_by_id(param_1);
  *DAT_0801ef10 = uVar1;
  (**(code **)(DAT_0801ef18 + 0x10))(param_1,initialize_dc_power_screen_ptr_0801ef20,0,DAT_0801ef1c,DAT_0801ef14);
  return;
}

/* Register the main charger dashboard as screen 1. */
void register_main_charger_screen(undefined4 param_1)

{
  undefined4 uVar1;
  
  uVar1 = get_screen_container_by_id(param_1);
  *DAT_0801ef48 = uVar1;
  (**(code **)(DAT_0801ef50 + 0x10))(param_1,initialize_main_charger_screen_ptr_0801ef58,0,DAT_0801ef54,DAT_0801ef4c);
  return;
}

void register_cell_monitor_screen(undefined4 param_1)

{
  undefined4 uVar1;
  
  uVar1 = get_screen_container_by_id(param_1);
  *DAT_0801ef80 = uVar1;
  (**(code **)(DAT_0801ef88 + 0x10))(param_1,initialize_cell_monitor_screen_ptr_0801ef90,0,DAT_0801ef8c,DAT_0801ef84);
  return;
}

void register_system_settings_screen(undefined4 param_1)

{
  undefined4 uVar1;
  
  uVar1 = get_screen_container_by_id(param_1);
  *DAT_0801efb8 = uVar1;
  (**(code **)(DAT_0801efc0 + 0x10))(param_1,initialize_system_settings_screen_ptr_0801efc8,0,DAT_0801efc4,DAT_0801efbc);
  return;
}

void register_regulatory_screen(undefined4 param_1)

{
  undefined4 uVar1;
  
  uVar1 = get_screen_container_by_id(param_1);
  *DAT_0801eff0 = uVar1;
  (**(code **)(DAT_0801eff8 + 0x10))(param_1,initialize_regulatory_screen_ptr_0801f000,0,DAT_0801effc,DAT_0801eff4);
  return;
}

/* 0x0801F004 - Register screen 12 and its callbacks. */
void register_battery_meter_screen(undefined4 param_1)

{
  undefined4 uVar1;
  
  uVar1 = get_screen_container_by_id(param_1);
  *DAT_0801f028 = uVar1;
  (**(code **)(DAT_0801f030 + 0x10))(param_1,initialize_battery_meter_screen_ptr_0801f038,0,clear_battery_meter_screen_ptr_0801f034,DAT_0801f02c);
  return;
}

/* 0x0801F03C - Register screen 8 and its callbacks. */
void register_factory_settings_screen(undefined4 param_1)

{
  undefined4 uVar1;
  
  uVar1 = get_screen_container_by_id(param_1);
  *DAT_0801f060 = uVar1;
  (**(code **)(DAT_0801f068 + 0x10))(param_1,initialize_factory_settings_screen_ptr_0801f070,0,clear_factory_settings_screen_ptr_0801f06c,DAT_0801f064);
  return;
}

void register_dc_input_source_screen(undefined4 param_1)

{
  undefined4 uVar1;
  
  uVar1 = get_screen_container_by_id(param_1);
  *DAT_0801f098 = uVar1;
  (**(code **)(DAT_0801f0a0 + 0x10))(param_1,initialize_dc_input_source_screen_ptr_0801f0a8,0,DAT_0801f0a4,DAT_0801f09c);
  return;
}

void register_voltage_calibration_screen(undefined4 param_1)

{
  undefined4 uVar1;
  
  uVar1 = get_screen_container_by_id(param_1);
  *DAT_0801f0d0 = uVar1;
  (**(code **)(DAT_0801f0d8 + 0x10))(param_1,initialize_voltage_calibration_screen_ptr_0801f0e0,0,DAT_0801f0dc,DAT_0801f0d4);
  return;
}

void register_system_setting_screen(undefined4 param_1)

{
  undefined4 uVar1;
  
  uVar1 = get_screen_container_by_id(param_1);
  *DAT_0801f108 = uVar1;
  (**(code **)(DAT_0801f110 + 0x10))(param_1,initialize_system_setting_screen_ptr_0801f118,0,clear_system_settings_menu_screen_ptr_0801f114,DAT_0801f10c);
  return;
}

/* 0x0801F11C - Register screen 7 and its callbacks. */
void register_task_parameters_screen(undefined4 param_1)

{
  undefined4 uVar1;
  
  uVar1 = get_screen_container_by_id(param_1);
  *DAT_0801f140 = uVar1;
  (**(code **)(DAT_0801f148 + 0x10))(param_1,initialize_task_parameters_screen_ptr_0801f150,0,DAT_0801f14c,DAT_0801f144);
  return;
}

/* 0x0801F154 - Register screen 13 and its callbacks. */
void register_system_upgrade_screen(undefined4 param_1)

{
  undefined4 uVar1;
  
  uVar1 = get_screen_container_by_id(param_1);
  *system_upgrade_screen_slot_0801f178 = uVar1;
  (**(code **)(screen_manager_addr_0801f180 + 0x10))(param_1,initialize_system_upgrade_screen_ptr_0801f188,0,clear_system_upgrade_screen_ptr_0801f184,system_upgrade_noop_hook_ptr_0801f17c);
  return;
}

void register_system_info_screen(undefined4 param_1)

{
  undefined4 uVar1;
  
  uVar1 = get_screen_container_by_id(param_1);
  *DAT_0801f1b0 = uVar1;
  (**(code **)(DAT_0801f1b8 + 0x10))(param_1,initialize_system_info_screen_ptr_0801f1c0,0,DAT_0801f1bc,DAT_0801f1b4);
  return;
}

undefined4 push_screen_and_request_transition(uint param_1)

{
  int iVar1;
  undefined4 uVar2;
  
  iVar1 = DAT_0801ee34;
  if ((int)param_1 < (int)(uint)*(byte *)(DAT_0801ee34 + 0x3a)) {
    if (*(char *)(DAT_0801ee34 + 0x3b) == '\0') {
      if ((int)(uint)*(byte *)(DAT_0801ee34 + 0x39) < (int)(*(byte *)(DAT_0801ee34 + 0x38) - 1)) {
        if (*(byte *)(*(int *)(DAT_0801ee34 + 0x34) + (uint)*(byte *)(DAT_0801ee34 + 0x39)) ==
            param_1) {
          uVar2 = 0;
        }
        else {
          *(char *)(DAT_0801ee34 + 0x39) = *(char *)(DAT_0801ee34 + 0x39) + '\x01';
          *(char *)(*(int *)(iVar1 + 0x34) + (uint)*(byte *)(iVar1 + 0x39)) = (char)param_1;
          request_screen_transition(*(undefined1 *)
                        (*(int *)(DAT_0801ee34 + 0x34) + (uint)*(byte *)(DAT_0801ee34 + 0x39)));
          uVar2 = 1;
        }
      }
      else {
        uVar2 = 0;
      }
    }
    else {
      uVar2 = 0;
    }
  }
  else {
    uVar2 = 0;
  }
  return uVar2;
}

undefined4 pop_screen_and_request_transition(void)

{
  int iVar1;
  undefined4 uVar2;
  
  if (*(char *)(DAT_0801ed70 + 0x3b) == '\0') {
    if (*(char *)(DAT_0801ed70 + 0x39) == '\0') {
      uVar2 = 0;
    }
    else {
      *(undefined1 *)(*(int *)(DAT_0801ed70 + 0x34) + (uint)*(byte *)(DAT_0801ed70 + 0x39)) = 0;
      iVar1 = DAT_0801ed70;
      *(char *)(DAT_0801ed70 + 0x39) = *(char *)(DAT_0801ed70 + 0x39) + -1;
      request_screen_transition(*(undefined1 *)(*(int *)(iVar1 + 0x34) + (uint)*(byte *)(DAT_0801ed70 + 0x39)));
      uVar2 = 1;
    }
  }
  else {
    uVar2 = 0;
  }
  return uVar2;
}

/* 0x0801ED74 - Clear the top stack slot and request the screen two entries back.
 * The Thumb code checks for depth zero only. At depth one the byte index
 * wraps to 255. Preserve that stock behavior here for porting review. */
undefined4 pop_two_screens_and_request_transition(void)

{
  int iVar1;
  undefined4 uVar2;
  
  if (*(char *)(screen_manager_addr_0801edbc + 0x3b) == '\0') {
    if (*(char *)(screen_manager_addr_0801edbc + 0x39) == '\0') {
      uVar2 = 0;
    }
    else {
      *(undefined1 *)(*(int *)(screen_manager_addr_0801edbc + 0x34) + (uint)*(byte *)(screen_manager_addr_0801edbc + 0x39)) = 0;
      iVar1 = screen_manager_addr_0801edbc;
      *(char *)(screen_manager_addr_0801edbc + 0x39) = *(char *)(screen_manager_addr_0801edbc + 0x39) + -2;
      request_screen_transition(*(undefined1 *)(*(int *)(iVar1 + 0x34) + (uint)*(byte *)(screen_manager_addr_0801edbc + 0x39)));
      uVar2 = 1;
    }
  }
  else {
    uVar2 = 0;
  }
  return uVar2;
}

void allocate_screen_manager_tables(int param_1,undefined4 param_2)

{
  int iVar1;
  undefined4 uVar2;
  uint uVar3;
  int extraout_r3;
  
  *(char *)(DAT_0801ed24 + 0x3a) = (char)param_1;
  iVar1 = DAT_0801ed24;
  *(undefined1 *)(DAT_0801ed24 + 0xb) = 0;
  *(undefined1 *)(iVar1 + 0xc) = 0;
  *(undefined1 *)(iVar1 + 0x3b) = 0;
  uVar2 = lv_mem_alloc(param_1 << 4);
  *(undefined4 *)(DAT_0801ed24 + 0x30) = uVar2;
  uVar3 = 0;
  while ((int)uVar3 < param_1) {
    clear_screen_registration(uVar3);
    uVar3 = extraout_r3 + 1U & 0xff;
  }
  *(char *)(DAT_0801ed24 + 0x38) = (char)param_2;
  uVar2 = allocate_aligned_heap_block(param_2);
  iVar1 = DAT_0801ed24;
  *(undefined4 *)(DAT_0801ed24 + 0x34) = uVar2;
  (**(code **)(iVar1 + 0x28))();
  return;
}

/* Refresh the battery task dashboard. The Done status replaces both large readouts. */
void refresh_battery_charge_dashboard(uint *elapsed_seconds,undefined2 *display_current_ma,undefined2 *display_voltage_mv,undefined4 param_4)

{
  char task_mode;
  char chemistry;
  undefined4 uVar3;
  bool bVar4;
  undefined8 uVar5;
  uint local_2c;
  undefined4 local_28;
  
  chemistry = *(char *)(DAT_0801ec18 + 2);
  task_mode = *(char *)(DAT_0801ec18 + 0xb);
  local_2c = (uint)*DAT_0801ec1c;
  local_28 = DAT_0801ec20;
  FUN_0800d700(DAT_0801ec20,&local_2c,charger_runtime_ptr_0801ec24[4],param_4,display_current_ma);
  if ((byte)charger_runtime_ptr_0801ec24[1] < 0xaa) {
    uVar3 = uint32_to_float32(*display_current_ma);
    soft_float32_divide(uVar3,DAT_0801ec28);
    uVar5 = float32_to_float64();
    lv_label_set_text_fmt((lv_obj_t *)(charging_screen_label_slots_0801ec2c[1]),s__0_2f_0801ec30,(int)uVar5,(int)((ulonglong)uVar5 >> 0x20),uVar3);
    uVar3 = uint32_to_float32(*display_voltage_mv);
    soft_float32_divide(uVar3,DAT_0801ec28);
    uVar5 = float32_to_float64();
    lv_label_set_text_fmt((lv_obj_t *)(charging_screen_label_slots_0801ec2c[3]),s__0_2f_0801ec30,(int)uVar5,(int)((ulonglong)uVar5 >> 0x20),uVar3);
    lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801ec2c[1]),(lv_obj_t *)(charging_screen_label_slots_0801ec2c[2]),0x11,0xfffffffe,4);
    lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801ec2c[3]),(lv_obj_t *)(charging_screen_label_slots_0801ec2c[4]),0x11,0xfffffffe,4);
    lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801ec2c[1]),0);
    lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801ec2c[3]),0);
    lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801ec2c[2]),0);
    lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801ec2c[4]),0);
    lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801ec2c[10]),1);
    lv_obj_set_hidden((lv_obj_t *)(*DAT_0801ec38),1);
    if (chemistry == '\x04') goto LAB_0801e97e;
    bVar4 = chemistry == '\x05';
    do {
      if (!bVar4) goto LAB_0801eb40;
LAB_0801e97e:
    } while ((((task_mode != '\x02') && (task_mode != '\x03')) && (bVar4 = task_mode == '\x01', !bVar4)) ||
            ((*charger_runtime_ptr_0801ec24 != '\x02' && (bVar4 = *charger_runtime_ptr_0801ec24 == '\x04', !bVar4))));
    lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801ec2c[1]),1);
    lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801ec2c[3]),1);
    lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801ec2c[2]),1);
    lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801ec2c[4]),1);
    lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801ec2c[10]),0);
    if (*(byte *)*DAT_0801ec3c < 5) {
      lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801ec2c[10]),(lv_obj_t *)(*charging_screen_label_slots_0801ec2c),8,0xfffffff1,0xfffffffe);
      lv_label_set_text((lv_obj_t *)(charging_screen_label_slots_0801ec2c[10]),*(undefined4 *)(localized_rest_status_table_addr_0801ec40 + (uint)*(byte *)*DAT_0801ec3c * 4)
                  );
    }
    else if (*(char *)*DAT_0801ec3c == '\x05') {
      lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801ec2c[10]),(lv_obj_t *)(*charging_screen_label_slots_0801ec2c),8,0xfffffffc,0xfffffffe);
      lv_label_set_text((lv_obj_t *)(charging_screen_label_slots_0801ec2c[10]),*(undefined4 *)(localized_rest_status_table_addr_0801ec40 + (uint)*(byte *)*DAT_0801ec3c * 4)
                  );
    }
    lv_obj_set_hidden((lv_obj_t *)(*DAT_0801ec38),0);
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801ec38),s__02d__02d_0801ec44,
                 (int)((uint)*(byte *)(DAT_0801ec18 + 0x19) * 0x3c -
                      (uint)*(ushort *)(charger_runtime_ptr_0801ec24 + 0x92)) / 0x3c,
                 (int)((uint)*(byte *)(DAT_0801ec18 + 0x19) * 0x3c -
                      (uint)*(ushort *)(charger_runtime_ptr_0801ec24 + 0x92)) % 0x3c);
  }
  /* Terminal display state. Hide the V and A numbers and their unit labels.
   * Show the localized Done label in slot 10 in their place.
   * The footer values and task header continue through the common update below. */
  else if (0xa9 < (byte)charger_runtime_ptr_0801ec24[1]) {
    lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801ec2c[1]),1);
    lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801ec2c[3]),1);
    lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801ec2c[2]),1);
    lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801ec2c[4]),1);
    lv_obj_set_hidden((lv_obj_t *)(charging_screen_label_slots_0801ec2c[10]),0);
    if (*(byte *)*DAT_0801ec3c < 5) {
      lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801ec2c[10]),(lv_obj_t *)(*charging_screen_label_slots_0801ec2c),8,0xfffffff1,0);
      lv_label_set_text((lv_obj_t *)(charging_screen_label_slots_0801ec2c[10]),*(undefined4 *)(localized_done_status_table_addr_0801ec50 + (uint)*(byte *)*DAT_0801ec3c * 4)
                  );
    }
    else if (*(char *)*DAT_0801ec3c == '\x05') {
      lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801ec2c[10]),(lv_obj_t *)(*charging_screen_label_slots_0801ec2c),8,0xfffffff8,0);
      lv_obj_set_style_wrapper_1((lv_obj_t *)(charging_screen_label_slots_0801ec2c[10]),0,DAT_0801ec54);
      lv_label_set_text((lv_obj_t *)(charging_screen_label_slots_0801ec2c[10]),*(undefined4 *)(localized_done_status_table_addr_0801ec50 + (uint)*(byte *)*DAT_0801ec3c * 4)
                  );
    }
    lv_obj_set_hidden((lv_obj_t *)(*DAT_0801ec38),1);
  }
LAB_0801eb40:
  lv_label_set_text_fmt((lv_obj_t *)(charging_screen_label_slots_0801ec2c[5]),&DAT_0801ec58,*(undefined2 *)(charger_runtime_ptr_0801ec24 + 0x48));
  lv_obj_align((lv_obj_t *)(charging_screen_label_slots_0801ec2c[6]),(lv_obj_t *)(charging_screen_label_slots_0801ec2c[5]),0x14,2,0xfffffffe);
  lv_label_set_text_fmt((lv_obj_t *)(charging_screen_label_slots_0801ec2c[7]),&DAT_0801ec58,*DAT_0801ec5c);
  uVar5 = float32_to_float64(*DAT_0801ec60);
  lv_label_set_text_fmt((lv_obj_t *)(charging_screen_label_slots_0801ec2c[0xc]),s__0_1fWh_0801ec64,(int)uVar5,(int)((ulonglong)uVar5 >> 0x20));
  if (*DAT_0801ec6c == '\0') {
    lv_label_set_text_fmt((lv_obj_t *)(charging_screen_label_slots_0801ec2c[9]),s__02d__02d__02d_0801ec70,*elapsed_seconds / 0xe10,
                 (*elapsed_seconds % 0xe10) / 0x3c,*elapsed_seconds % 0x3c);
  }
  else {
    lv_label_set_text_fmt((lv_obj_t *)(charging_screen_label_slots_0801ec2c[9]),s_Cycle__d___d_0801ec80,*(undefined1 *)(DAT_0801ec18 + 0x14),
                 charger_runtime_ptr_0801ec24[0x90]);
  }
  select_localized_task_mode_table();
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801eca4),s__s__dS__s_0801ec97 + 1,
               *(undefined4 *)(_DAT_0801ec94 + (uint)*(byte *)(DAT_0801ec18 + 2) * 4),
               *(undefined1 *)(DAT_0801ec18 + 3),
               *(undefined4 *)
                (*DAT_0801ec90 + (uint)*(byte *)(DAT_0801ec18 + 2) * 0x14 +
                (uint)*(byte *)(DAT_0801ec18 + 0xb) * 4));
  return;
}

/* 0x0801D3C0 - Draw a warning glyph and localized fault text over the dashboard.
 * Uses the same error table as charge start. Includes input-voltage messages. Manual p. 29. */
lv_obj_t *build_main_screen_fault_overlay(lv_obj_t *parent,undefined4 accent_rgb565,int fault_code)

{
  lv_obj_t *fault_overlay;
  undefined4 uVar2;
  
  fault_overlay = lv_obj_create(parent,0);
  uVar2 = lv_label_create(fault_overlay,0);
  *DAT_0801d5d0 = uVar2;
  uVar2 = lv_label_create(fault_overlay,0);
  *DAT_0801d5d4 = uVar2;
  FUN_0801d628(accent_rgb565,DAT_0801d5d8);
  lv_obj_set_width(fault_overlay,0xa0);
  lv_obj_set_height(fault_overlay,99);
  lv_obj_set_style(fault_overlay,DAT_0801d5dc);
  lv_obj_align(fault_overlay,parent,0,0,0);
  lv_label_set_align((lv_obj_t *)(*DAT_0801d5d0),0);
  lv_obj_set_style_wrapper_13((lv_obj_t *)(*DAT_0801d5d0),0,DAT_0801d5e0);
  lv_label_set_text((lv_obj_t *)(*DAT_0801d5d0),main_fault_icon_glyph_0801d5e4);
  lv_obj_align((lv_obj_t *)(*DAT_0801d5d0),fault_overlay,2,0,10);
  lv_label_set_long_mode((lv_obj_t *)(*DAT_0801d5d4),1);
  lv_obj_set_size((lv_obj_t *)(*DAT_0801d5d4),0x8c,0);
  lv_label_set_align((lv_obj_t *)(*DAT_0801d5d4),1);
  lv_obj_set_style_wrapper_13((lv_obj_t *)(*DAT_0801d5d4),0,DAT_0801d5e8);
  if (fault_code < 0x1e) {
    if (fault_code < 0x17) {
      lv_label_set_text((lv_obj_t *)(*DAT_0801d5d4),
                   *(undefined4 *)
                    (localized_charger_fault_table_addr_0801d5f0 + (uint)*(byte *)*DAT_0801d5ec * 0x60 + (fault_code + -1) * 4));
    }
    else if (fault_code == 0x17) {
      if (*(char *)*DAT_0801d5ec == '\0') {
        uVar2 = uint32_to_float32(*(undefined4 *)(DAT_0801d5f4 + 0x14));
        soft_float32_divide(uVar2,DAT_0801d5f8);
        float32_to_float64();
        lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801d5d4),s__s__0_1fV_0801d5fc,
                     *(undefined4 *)(localized_charger_fault_table_addr_0801d5f0 + (uint)*(byte *)*DAT_0801d5ec * 0x60 + 0x58));
      }
      else {
        uVar2 = uint32_to_float32(*(undefined4 *)(DAT_0801d5f4 + 0x14));
        soft_float32_divide(uVar2,DAT_0801d5f8);
        float32_to_float64();
        lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801d5d4),s__s_0_1fV_0801d608,
                     *(undefined4 *)(localized_charger_fault_table_addr_0801d5f0 + (uint)*(byte *)*DAT_0801d5ec * 0x60 + 0x58));
      }
    }
    else if (((*(char *)*DAT_0801d5ec == '\0') || (*(char *)*DAT_0801d5ec == '\x04')) ||
            (*(char *)*DAT_0801d5ec == '\x05')) {
      lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801d5d4),s__s__0_1fV_0801d5fc,
                   *(undefined4 *)
                    (localized_charger_fault_table_addr_0801d5f0 + (uint)*(byte *)*DAT_0801d5ec * 0x60 + (fault_code + -1) * 4));
    }
    else {
      lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801d5d4),s__s_0_1fV_0801d608,
                   *(undefined4 *)
                    (localized_charger_fault_table_addr_0801d5f0 + (uint)*(byte *)*DAT_0801d5ec * 0x60 + (fault_code + -1) * 4));
    }
  }
  else if (fault_code == 0x1e) {
    lv_label_set_text((lv_obj_t *)(*DAT_0801d5d4),s_<_Supply_Voltage__0801d616 + 2);
  }
  lv_obj_align((lv_obj_t *)(*DAT_0801d5d4),fault_overlay,1,8,0x32);
  lv_obj_set_auto_realign((lv_obj_t *)(*DAT_0801d5d4),1);
  return fault_overlay;
}

/* The Batt IR page pictured on manual p. 25 is part of this screen. It shares the cell grid with voltage mode. */
void build_cell_monitor_screen(lv_obj_t *param_1)

{
  undefined4 uVar1;
  lv_obj_t *uVar2;
  lv_obj_t *uVar3;
  int iVar4;
  uint uVar5;
  undefined8 uVar6;
  undefined2 local_34;
  undefined2 local_30;
  undefined2 local_2c;
  undefined2 local_28;
  undefined2 local_24;
  
  lv_style_copy(DAT_0801d07c,DAT_0801d078);
  local_24 = (undefined2)*DAT_0801d080;
  *(undefined2 *)(DAT_0801d07c + 2) = local_24;
  local_28 = (undefined2)DAT_0801d080[1];
  *(undefined2 *)(DAT_0801d07c + 4) = local_28;
  lv_style_copy(DAT_0801d084,DAT_0801d078);
  local_2c = (undefined2)DAT_0801d080[2];
  *(undefined2 *)(DAT_0801d084 + 2) = local_2c;
  local_30 = (undefined2)DAT_0801d080[3];
  *(undefined2 *)(DAT_0801d084 + 4) = local_30;
  lv_style_copy(DAT_0801d08c,DAT_0801d088);
  *(undefined4 *)(DAT_0801d08c + 0x24) = DAT_0801d090;
  local_34 = (undefined2)DAT_0801d080[4];
  *(undefined2 *)(DAT_0801d08c + 0x20) = local_34;
  uVar1 = lv_obj_create(param_1,0);
  lv_obj_set_style((lv_obj_t *)(uVar1),DAT_0801d07c);
  lv_obj_set_size((lv_obj_t *)(uVar1),0xa0,0x1b);
  lv_obj_align((lv_obj_t *)(uVar1),param_1,1,0,0);
  uVar2 = lv_obj_create(param_1,0);
  lv_obj_set_style(uVar2,DAT_0801d07c);
  lv_obj_set_size(uVar2,0xa0,99);
  lv_obj_align(uVar2,param_1,5,0,0);
  uVar3 = lv_label_create((lv_obj_t *)(uVar1),0);
  *DAT_0801d094 = uVar3;
  lv_obj_set_style_wrapper_3((lv_obj_t *)(*DAT_0801d094),0,DAT_0801d08c);
  select_localized_task_mode_table();
  if (*cell_monitor_cycle_layout_flag_ptr_0801d098 == '\0') {
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801d094),&DAT_0801d0a8,
                 *(undefined4 *)
                  (literal_cell_monitor_title_table_ptr + (uint)*(byte *)*DAT_0801d09c * 8 + (uint)*cell_monitor_page_ptr_0801d0a4 * 4));
    lv_obj_align((lv_obj_t *)(*DAT_0801d094),(lv_obj_t *)(uVar1),7,10,0);
    uVar3 = lv_label_create((lv_obj_t *)(uVar1),(lv_obj_t *)(*DAT_0801d094));
    *DAT_0801d0ac = uVar3;
    if (*cell_monitor_page_ptr_0801d0a4 == 0) {
      lv_label_set_text((lv_obj_t *)(*DAT_0801d0ac),&DAT_0801d0b0);
    }
    else {
      lv_label_set_text((lv_obj_t *)(*DAT_0801d0ac),&DAT_0801d0b4);
    }
    lv_obj_align((lv_obj_t *)(*DAT_0801d0ac),(lv_obj_t *)(uVar1),8,0xfffffff6,0);
    *DAT_0801d0b8 = uVar1;
    update_cellmonitor_screen(uVar2,cell_monitor_value_label_slots_addr_0801d0bc,(lv_obj_t *)(*DAT_0801d094));
  }
  else {
    lv_label_set_text((lv_obj_t *)(*DAT_0801d094),&DAT_0801d0c0);
    lv_obj_align((lv_obj_t *)(*DAT_0801d094),(lv_obj_t *)(uVar1),7,10,0);
    uVar3 = lv_label_create((lv_obj_t *)(uVar1),(lv_obj_t *)(*DAT_0801d094));
    *DAT_0801d0ac = uVar3;
    if (*cell_monitor_page_ptr_0801d0a4 == 0) {
      lv_label_set_text((lv_obj_t *)(*DAT_0801d0ac),&DAT_0801d0c4);
    }
    else {
      lv_label_set_text((lv_obj_t *)(*DAT_0801d0ac),s_HH_MM_0801d0c8);
    }
    lv_obj_align((lv_obj_t *)(*DAT_0801d0ac),(lv_obj_t *)(uVar1),8,0xffffffea,0);
    *DAT_0801d0b8 = uVar1;
    build_cell_monitor_cycle_columns(uVar2,cycle_charge_label_slots_addr_0801d0d4,cycle_discharge_label_slots_addr_0801d0d0,(lv_obj_t *)(*DAT_0801d094));
  }
  build_cell_monitor_input_supply_labels(uVar2);
  if (*DAT_0801d0d8 == -1) {
    *cell_monitor_cycle_layout_flag_ptr_0801d098 = '\0';
    *cell_monitor_page_ptr_0801d0a4 = 0;
    *DAT_0801d0d8 = '\x03';
  }
  else if (((((*(char *)(DAT_0801d0dc + 2) == '\x04') || (*(char *)(DAT_0801d0dc + 2) == '\x05')) &&
            (*(char *)(DAT_0801d0dc + 0xb) != '\x02')) && (*(char *)(DAT_0801d0dc + 0xb) != '\x03'))
          || (*(char *)(DAT_0801d0dc + 2) == '\x06')) {
    *cell_monitor_page_ptr_0801d0a4 = 2;
    for (uVar5 = 0; uVar5 < 5; uVar5 = uVar5 + 1 & 0xff) {
      lv_label_set_text((lv_obj_t *)(*(undefined4 *)(cycle_charge_label_slots_addr_0801d0d4 + uVar5 * 4)),&DAT_0801d0c0);
      lv_label_set_text((lv_obj_t *)(*(undefined4 *)(cycle_discharge_label_slots_addr_0801d0d0 + uVar5 * 4)),&DAT_0801d0c0);
    }
    lv_label_set_text((lv_obj_t *)(*DAT_0801d0ac),&DAT_0801d0e0);
    if (*_DAT_0801d0e4 == '\0') {
      lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801d094),s_DC__s_0801d104,
                   *(undefined4 *)(_DAT_0801d0f4 + (uint)*(byte *)*DAT_0801d09c * 4));
      lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801d110),&DAT_0801d0a8,
                   *(undefined4 *)(DAT_0801d10c + (uint)*(byte *)*DAT_0801d09c * 4));
      lv_label_set_text_fmt((lv_obj_t *)(DAT_0801d110[1]),&DAT_0801d0a8,
                   *(undefined4 *)(DAT_0801d114 + (uint)*(byte *)*DAT_0801d09c * 4));
      lv_label_set_text((lv_obj_t *)(DAT_0801d110[2]),&DAT_0801d0e0);
      uVar1 = uint32_to_float32(*(undefined2 *)(DAT_0801d118 + 8));
      soft_float32_divide(uVar1,DAT_0801d11c);
      uVar6 = float32_to_float64();
      lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801d120),s__0_2fV_0801d124,(int)uVar6,(int)((ulonglong)uVar6 >> 0x20));
      uVar1 = uint32_to_float32(*(undefined4 *)(DAT_0801d12c + 0x14));
      soft_float32_divide(uVar1,DAT_0801d11c);
      uVar6 = float32_to_float64();
      lv_label_set_text_fmt((lv_obj_t *)(DAT_0801d120[1]),s__0_2fV_0801d124,(int)uVar6,(int)((ulonglong)uVar6 >> 0x20));
      lv_label_set_text((lv_obj_t *)(DAT_0801d120[2]),&DAT_0801d0e0);
    }
    else {
      if (*(char *)*DAT_0801d09c == '\x02') {
        lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801d094),s_USB_C_PD__0801d0e7 + 1);
      }
      else {
        lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801d094),s_USB_C_PD__s_0801d0f7 + 1,
                     *(undefined4 *)(_DAT_0801d0f4 + (uint)*(byte *)*DAT_0801d09c * 4));
      }
      refresh_usb_pd_contract_display();
    }
  }
  iVar4 = is_dc_power_mode();
  if (iVar4 != 0) {
    *cell_monitor_page_ptr_0801d0a4 = 2;
    if (*cell_monitor_cycle_layout_flag_ptr_0801d098 == '\0') {
      refresh_cell_monitor_measurements_or_input_view();
    }
    else {
      refresh_cell_monitor_cycle_or_input_view();
    }
  }
  uVar1 = lv_task_create(cell_monitor_refresh_task_ptr_0801d130,0xfa,3,0);
  *DAT_0801d134 = uVar1;
  if (*cell_monitor_cycle_layout_flag_ptr_0801d098 == '\0') {
    refresh_cell_monitor_measurements_or_input_view();
  }
  else {
    refresh_cell_monitor_cycle_or_input_view();
  }
  return;
}

#endif
