/*
 * LVGL screens and dialogs.
 *
 * Build the screen hierarchy and populate it from charger and settings state.
 * Handle user interactions in ui_handle.c and display transfers in middle/lcd.c.
 * Run LVGL updates from the UI service context.
 */

#include "screens.h"

#include "b6neo_types.h"
#include "charge_mgnt.h"
#include "lv_utils.h"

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
  puVar1[1] = release_screen_manager_tables_ptr_0803f89c;
  puVar1[4] = register_screen_callbacks_ptr_0803f8a0;
  puVar1[5] = clear_screen_registration_ptr_0803f8a4;
  puVar1[6] = push_screen_and_request_transition_ptr_0803f8a8;
  puVar1[7] = pop_screen_and_request_transition_ptr_0803f8ac;
  puVar1[0xf] = pop_two_screens_and_request_transition_ptr_0803f8b0;
  puVar1[8] = request_screen_transition_ptr_0803f8b4;
  puVar1[9] = dispatch_active_screen_event_ptr_0803f8b8;
  puVar1[10] = clear_screen_manager_stack_ptr_0803f8bc;
  puVar1[0xb] = service_screen_manager_ptr_0803f8c0;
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
  
  init_output_validation_fault_dialog_style();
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
  get_dashboard_pack_voltage(&local_c);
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
  register_main_charger_screen(B6NEO_SCREEN_MAIN_CHARGER);
  register_cell_monitor_screen(B6NEO_SCREEN_CELL_MONITOR);
  register_charge_setting_screen(B6NEO_SCREEN_CHARGE_SETTING);
  register_system_setting_screen(B6NEO_SCREEN_SYSTEM_SETTING);
  register_task_parameters_screen(B6NEO_SCREEN_TASK_PARAMETERS);
  register_system_settings_screen(B6NEO_SCREEN_SYSTEM_SETTINGS);
  register_dc_power_screen(B6NEO_SCREEN_DC_POWER);
  register_battery_meter_screen(B6NEO_SCREEN_BATTERY_METER);
  register_factory_settings_screen(B6NEO_SCREEN_FACTORY_SETTINGS);
  register_system_info_screen(B6NEO_SCREEN_SYSTEM_INFO);
  register_system_upgrade_screen(B6NEO_SCREEN_SYSTEM_UPGRADE);
  register_calibrate_screen(B6NEO_SCREEN_CALIBRATE);
  register_voltage_calibration_screen(B6NEO_SCREEN_VOLTAGE_CALIBRATION);
  register_regulatory_screen(B6NEO_SCREEN_REGULATORY);
  register_dc_input_source_screen(B6NEO_SCREEN_DC_INPUT_SOURCE);
  *DAT_0801f2a8 = B6NEO_SCREEN_MAIN_CHARGER;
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
  (**(code **)(DAT_0801ef18 + 0x10))(param_1,initialize_dc_power_screen_ptr_0801ef20,0,clear_dc_power_screen_ptr_0801ef1c,DAT_0801ef14);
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
  refresh_dashboard_battery_gauge(DAT_0801ec20,&local_2c,charger_runtime_ptr_0801ec24[4],param_4,display_current_ma);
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
  init_main_screen_fault_overlay_styles(accent_rgb565,DAT_0801d5d8);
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

void create_screen_containers(void)

{
  undefined4 uVar1;
  undefined4 uVar2;
  int iVar3;
  undefined2 local_18;

  for (iVar3 = 0; iVar3 < 0x10; iVar3 = iVar3 + 1) {
    uVar1 = lv_scr_act();
    uVar1 = lv_cont_create((lv_obj_t *)(uVar1),0);
    *(undefined4 *)(literal_screen_containers_ptr + iVar3 * 0x40) = uVar1;
    uVar1 = get_active_screen_height();
    uVar2 = get_active_screen_width();
    lv_obj_set_size((lv_obj_t *)(*(undefined4 *)(literal_screen_containers_ptr + iVar3 * 0x40)),uVar2,uVar1);
    lv_obj_align((lv_obj_t *)(*(undefined4 *)(literal_screen_containers_ptr + iVar3 * 0x40)),0,0,0,0);
    lv_cont_set_fit4((lv_obj_t *)(*(undefined4 *)(literal_screen_containers_ptr + iVar3 * 0x40)),0,0,0,0);
    copy_memory_bytes(literal_screen_containers_ptr + iVar3 * 0x40 + 4,DAT_0800d094,0x3c);
    local_18 = (undefined2)*DAT_0800d098;
    *(undefined2 *)(literal_screen_containers_ptr + iVar3 * 0x40 + 6) = local_18;
    *(undefined2 *)(literal_screen_containers_ptr + iVar3 * 0x40 + 8) = local_18;
    lv_obj_set_style((lv_obj_t *)(*(undefined4 *)(literal_screen_containers_ptr + iVar3 * 0x40)),literal_screen_containers_ptr + iVar3 * 0x40 + 4);
  }
  return;
}

undefined4 get_screen_container_by_id(int param_1)

{
  undefined4 uVar1;

  if (param_1 < 0x10) {
    uVar1 = *(undefined4 *)(DAT_0800d0b0 + param_1 * 0x40);
  }
  else {
    uVar1 = 0;
  }
  return uVar1;
}

/* 0x0800D14C - Set the active chemistry-by-task name table for the current UI language. */
void select_localized_task_mode_table(void)

{
  switch(*(undefined1 *)*DAT_0800d194) {
  case 0:
    *localized_task_mode_table_slot_0800d19c = DAT_0800d198;
    break;
  case 1:
    *localized_task_mode_table_slot_0800d19c = DAT_0800d1a0;
    break;
  case 2:
    *localized_task_mode_table_slot_0800d19c = DAT_0800d1a4;
    break;
  case 3:
    *localized_task_mode_table_slot_0800d19c = DAT_0800d1a8;
    break;
  case 4:
    *localized_task_mode_table_slot_0800d19c = DAT_0800d1ac;
    break;
  case 5:
    *localized_task_mode_table_slot_0800d19c = DAT_0800d1b0;
  }
  return;
}

void build_charge_setting_screen(lv_obj_t *param_1)

{
  int iVar1;
  lv_obj_t *uVar2;
  lv_obj_t *uVar3;
  lv_obj_t *uVar4;
  uint uVar5;
  undefined2 local_3c;
  undefined2 local_38;
  undefined2 local_34;
  undefined2 local_30;
  undefined2 local_2c;
  undefined2 local_28;
  undefined2 local_24;
  undefined2 local_20;

  lv_style_copy(DAT_0800d6cc,DAT_0800d6c8);
  *(undefined4 *)(DAT_0800d6cc + 0x24) = DAT_0800d6d0;
  iVar1 = DAT_0800d6cc;
  local_20 = (undefined2)*DAT_0800d6d4;
  *(undefined2 *)(DAT_0800d6cc + 0x20) = local_20;
  lv_style_copy(DAT_0800d6d8,iVar1);
  local_24 = (undefined2)DAT_0800d6d4[1];
  *(undefined2 *)(DAT_0800d6d8 + 0x20) = local_24;
  lv_style_copy(DAT_0800d6dc,DAT_0800d6cc);
  local_28 = (undefined2)DAT_0800d6d4[2];
  *(undefined2 *)(DAT_0800d6dc + 0x20) = local_28;
  lv_style_copy(DAT_0800d6e0,DAT_0800d6cc);
  local_2c = (undefined2)DAT_0800d6d4[3];
  *(undefined2 *)(DAT_0800d6e0 + 2) = local_2c;
  iVar1 = DAT_0800d6e0;
  *(undefined2 *)(DAT_0800d6e0 + 4) = *(undefined2 *)(DAT_0800d6e0 + 2);
  *(undefined1 *)(iVar1 + 8) = 0;
  for (uVar5 = 1; uVar5 < 10; uVar5 = uVar5 + 1 & 0xff) {
    lv_style_copy(DAT_0800d6e0 + uVar5 * 0x3c,DAT_0800d6e0);
  }
  lv_style_copy(DAT_0800d6e4,DAT_0800d6c8);
  local_30 = (undefined2)DAT_0800d6d4[4];
  *(undefined2 *)(DAT_0800d6e4 + 2) = local_30;
  iVar1 = DAT_0800d6e4;
  local_34 = (undefined2)DAT_0800d6d4[5];
  *(undefined2 *)(DAT_0800d6e4 + 4) = local_34;
  *(undefined4 *)(iVar1 + 0x24) = DAT_0800d6d0;
  lv_style_copy(DAT_0800d6e8,iVar1);
  local_38 = (undefined2)DAT_0800d6d4[6];
  *(undefined2 *)(DAT_0800d6e8 + 2) = local_38;
  local_3c = (undefined2)DAT_0800d6d4[7];
  *(undefined2 *)(DAT_0800d6e8 + 4) = local_3c;
  initialize_menu_roller_styles(DAT_0800d6d0);
  uVar2 = lv_obj_create(param_1,0);
  lv_obj_set_style(uVar2,DAT_0800d6e4);
  lv_obj_set_size(uVar2,0xa0,0x1a);
  lv_obj_align(uVar2,param_1,1,0,0);
  uVar3 = lv_obj_create(param_1,0);
  lv_obj_set_style(uVar3,DAT_0800d6e8);
  lv_obj_set_size(uVar3,0xa0,100);
  lv_obj_align(uVar3,param_1,5,0,0);
  uVar4 = lv_label_create(uVar2,0);
  lv_obj_set_style_wrapper_4(uVar4,0,DAT_0800d6cc);
  lv_label_set_text(uVar4,*(undefined4 *)(literal_charge_setting_title_table_ptr + (uint)*(byte *)*DAT_0800d6ec * 4));
  lv_obj_align(uVar4,uVar2,7,5,0);
  build_charge_setting_menu(uVar3);
  refresh_charge_setting_row_opacity();
  if ((*DAT_0800d6f4 != 0) && (*DAT_0800d6f4 < 10)) {
    lv_list_set_btn_selected((lv_obj_t *)(*DAT_0800d6fc),*(undefined4 *)(DAT_0800d6f8 + (*DAT_0800d6f4 - 1) * 4));
    *DAT_0800d6f4 = 0;
  }
  return;
}

void refresh_dashboard_battery_gauge(undefined4 *param_1,byte *param_2,int param_3,undefined4 param_4)

{
  if (*(byte *)(DAT_0800d940 + 2) < 4) {
    if (*(char *)(param_1 + 0x61) == '\0') {
      *(undefined1 *)(param_1 + 0x61) = 1;
    }
    else {
      *(undefined1 *)(param_1 + 0x61) = 0;
    }
  }
  else {
    *(undefined1 *)(param_1 + 0x61) = 1;
  }
  if (param_3 != 0) {
    if (param_3 == 1) {
      set_dashboard_battery_gauge_colors(param_1,*DAT_0800d944,1,param_4,1);
    }
    else if (param_3 == 2) {
      set_dashboard_battery_gauge_colors(param_1,DAT_0800d944[1]);
    }
  }
  if (*param_2 == 0) {
    set_object_style_background_opacity((lv_obj_t *)(param_1[1]),param_1 + 0x13,0);
    set_object_style_background_opacity((lv_obj_t *)(param_1[2]),param_1 + 0x22,0);
    set_object_style_background_opacity((lv_obj_t *)(*param_1),param_1 + 4,0);
    if (param_3 == 0) {
      set_object_style_background_opacity((lv_obj_t *)(param_1[3]),param_1 + 0x31,0);
    }
    else if (*(char *)(param_1 + 0x61) == '\0') {
      set_object_style_background_opacity((lv_obj_t *)(param_1[3]),param_1 + 0x31,0);
    }
    else {
      set_object_style_background_opacity((lv_obj_t *)(param_1[3]),param_1 + 0x31,0xff);
    }
  }
  else if (*param_2 < 0x1a) {
    set_object_style_background_opacity((lv_obj_t *)(param_1[1]),param_1 + 0x13,0);
    set_object_style_background_opacity((lv_obj_t *)(param_1[2]),param_1 + 0x22,0);
    set_object_style_background_opacity((lv_obj_t *)(*param_1),param_1 + 4,0);
    if (param_3 == 0) {
      set_object_style_background_opacity((lv_obj_t *)(param_1[3]),param_1 + 0x31,0xff);
    }
    else if (*(char *)(param_1 + 0x61) == '\0') {
      set_object_style_background_opacity((lv_obj_t *)(param_1[3]),param_1 + 0x31,0);
    }
    else {
      set_object_style_background_opacity((lv_obj_t *)(param_1[3]),param_1 + 0x31,0xff);
    }
  }
  else if (*param_2 < 0x33) {
    set_object_style_background_opacity((lv_obj_t *)(param_1[3]),param_1 + 0x31,0xff);
    set_object_style_background_opacity((lv_obj_t *)(param_1[1]),param_1 + 0x13,0);
    set_object_style_background_opacity((lv_obj_t *)(*param_1),param_1 + 4,0);
    if (param_3 == 0) {
      set_object_style_background_opacity((lv_obj_t *)(param_1[2]),param_1 + 0x22,0xff);
    }
    else if (*(char *)(param_1 + 0x61) == '\0') {
      set_object_style_background_opacity((lv_obj_t *)(param_1[2]),param_1 + 0x22,0);
    }
    else {
      set_object_style_background_opacity((lv_obj_t *)(param_1[2]),param_1 + 0x22,0xff);
    }
  }
  else if (*param_2 < 0x4c) {
    set_object_style_background_opacity((lv_obj_t *)(param_1[2]),param_1 + 0x22,0xff);
    set_object_style_background_opacity((lv_obj_t *)(param_1[3]),param_1 + 0x31,0xff);
    set_object_style_background_opacity((lv_obj_t *)(*param_1),param_1 + 4,0);
    if (param_3 == 0) {
      set_object_style_background_opacity((lv_obj_t *)(param_1[1]),param_1 + 0x13,0xff);
    }
    else if (*(char *)(param_1 + 0x61) == '\0') {
      set_object_style_background_opacity((lv_obj_t *)(param_1[1]),param_1 + 0x13,0);
    }
    else {
      set_object_style_background_opacity((lv_obj_t *)(param_1[1]),param_1 + 0x13,0xff);
    }
  }
  else if (*param_2 < 0x65) {
    set_object_style_background_opacity((lv_obj_t *)(param_1[3]),param_1 + 0x31,0xff);
    set_object_style_background_opacity((lv_obj_t *)(param_1[2]),param_1 + 0x22,0xff);
    set_object_style_background_opacity((lv_obj_t *)(param_1[1]),param_1 + 0x13,0xff);
    if (param_3 == 0) {
      set_object_style_background_opacity((lv_obj_t *)(*param_1),param_1 + 4,0xff);
    }
    else if (*(char *)(DAT_0800d948 + 1) == -0x56) {
      set_object_style_background_opacity((lv_obj_t *)(*param_1),param_1 + 4,0xff);
    }
    else if (*(char *)(param_1 + 0x61) == '\0') {
      set_object_style_background_opacity((lv_obj_t *)(*param_1),param_1 + 4,0);
    }
    else {
      set_object_style_background_opacity((lv_obj_t *)(*param_1),param_1 + 4,0xff);
    }
  }
  return;
}

/* 0x0800D94C - Build the localized message box used when Start rejects a battery task. Manual p. 29 lists examples. */
lv_obj_t *build_charge_start_fault_dialog(lv_obj_t *param_1)

{
  lv_obj_t *uVar1;
  uint unaff_r4;

  init_charge_start_fault_dialog_style();
  uVar1 = lv_mbox_create(param_1,0);
  FUN_0803f6bc(uVar1,1);
  if (*DAT_0800d9d0 == 0) {
    if (*DAT_0800d9d4 != 0) {
      unaff_r4 = (uint)*DAT_0800d9d4;
    }
  }
  else {
    unaff_r4 = (uint)*DAT_0800d9d0;
  }
  lv_mbox_set_text(uVar1,*(undefined4 *)
                      (localized_charger_fault_table_addr_0800d9dc + (uint)*(byte *)*DAT_0800d9d8 * 0x60 + (unaff_r4 - 1) * 4));
  lv_obj_set_width(uVar1,0x96);
  lv_obj_set_height(uVar1,100);
  lv_obj_align(uVar1,param_1,0,0,0);
  lv_obj_set_event_cb(uVar1,DAT_0800d9e0);
  lv_mbox_set_style(uVar1,0,DAT_0800d9e4);
  return uVar1;
}

void update_charge_setting_row_visibility(void)

{
  byte bVar1;
  char cVar2;
  uint uVar3;

  bVar1 = *(byte *)(DAT_0800e1a8 + 2);
  cVar2 = *(char *)(DAT_0800e1a8 + 0xb);
  for (uVar3 = 4; uVar3 < 9; uVar3 = uVar3 + 1 & 0xff) {
    *(undefined1 *)(DAT_0800e1ac + uVar3) = 0;
  }
  if (bVar1 < 4) {
    if (cVar2 != '\x03') {
      *(undefined1 *)(DAT_0800e1ac + 5) = 1;
    }
    if ((cVar2 == '\x02') || (cVar2 == '\x03')) {
      *(undefined1 *)(DAT_0800e1ac + 6) = 1;
    }
  }
  else if (bVar1 < 6) {
    if (cVar2 != '\x04') {
      *(undefined1 *)(DAT_0800e1ac + 5) = 1;
    }
    if (((cVar2 == '\x02') || (cVar2 == '\x03')) || (cVar2 == '\x04')) {
      *(undefined1 *)(DAT_0800e1ac + 6) = 1;
    }
    if ((cVar2 == '\x02') || (cVar2 == '\x03')) {
      *(undefined1 *)(DAT_0800e1ac + 4) = 1;
    }
    if (((cVar2 == '\x01') || (cVar2 == '\x02')) || (cVar2 == '\x03')) {
      *(undefined1 *)(DAT_0800e1ac + 7) = 1;
    }
    *(undefined1 *)(DAT_0800e1ac + 8) = 0;
  }
  else if (cVar2 == '\x03') {
    *(undefined1 *)(DAT_0800e1ac + 6) = 1;
  }
  else {
    *(undefined1 *)(DAT_0800e1ac + 5) = 1;
  }
  return;
}

/* Build the idle/charging dashboard with battery header, volts, amps, watts, mAh, Wh and time.
 * The same screen switches to the DC Power readout and Set row. Manual pp. 13 and 23-24. */
void build_main_charger_screen(lv_obj_t *param_1)

{
  undefined4 uVar1;
  lv_obj_t *uVar2;
  lv_obj_t *uVar3;
  int iVar4;
  undefined2 local_30;
  undefined2 local_2c;
  undefined2 local_28;
  undefined2 local_24;
  undefined2 local_20;
  undefined2 local_1c;
  undefined2 local_18;
  undefined2 local_14;

  lv_style_copy(DAT_0800e6c8,DAT_0800e6c4);
  local_14 = (undefined2)*DAT_0800e6cc;
  *(undefined2 *)(DAT_0800e6c8 + 2) = local_14;
  local_18 = (undefined2)DAT_0800e6cc[1];
  *(undefined2 *)(DAT_0800e6c8 + 4) = local_18;
  lv_style_copy(DAT_0800e6d0,DAT_0800e6c4);
  *(undefined4 *)(DAT_0800e6d0 + 0x24) = DAT_0800e6d4;
  local_1c = (undefined2)DAT_0800e6cc[2];
  *(undefined2 *)(DAT_0800e6d0 + 0x20) = local_1c;
  lv_style_copy(DAT_0800e6dc,DAT_0800e6d8);
  *(undefined4 *)(DAT_0800e6dc + 0x24) = DAT_0800e6e0;
  local_20 = (undefined2)DAT_0800e6cc[3];
  *(undefined2 *)(DAT_0800e6dc + 0x20) = local_20;
  lv_style_copy(DAT_0800e6e4,DAT_0800e6d0);
  *(undefined4 *)(DAT_0800e6e4 + 0x24) = DAT_0800e6e8;
  local_24 = (undefined2)DAT_0800e6cc[4];
  *(undefined2 *)(DAT_0800e6e4 + 0x20) = local_24;
  uVar1 = lv_obj_create(param_1,0);
  lv_obj_set_style((lv_obj_t *)(uVar1),DAT_0800e6c8);
  lv_obj_set_size((lv_obj_t *)(uVar1),0xa0,0x1b);
  lv_obj_align((lv_obj_t *)(uVar1),param_1,1,0,0);
  lv_style_copy(dc_power_cc_cv_style_addr_0800e6ec,DAT_0800e6c4);
  iVar4 = dc_power_cc_cv_style_addr_0800e6ec;
  local_28 = (undefined2)DAT_0800e6cc[5];
  *(undefined2 *)(dc_power_cc_cv_style_addr_0800e6ec + 2) = local_28;
  *(undefined2 *)(iVar4 + 4) = *(undefined2 *)(iVar4 + 2);
  *(undefined1 *)(iVar4 + 8) = 0xff;
  *(undefined2 *)(iVar4 + 6) = 4;
  *(undefined2 *)(iVar4 + 0x16) = 3;
  *(undefined2 *)(iVar4 + 0x18) = 3;
  iVar4 = dc_power_cc_cv_style_addr_0800e6ec;
  local_2c = (undefined2)DAT_0800e6cc[6];
  *(undefined2 *)(dc_power_cc_cv_style_addr_0800e6ec + 10) = local_2c;
  *(undefined1 *)(iVar4 + 0xe) = 0xf;
  *(undefined2 *)(iVar4 + 0xc) = 2;
  *(undefined1 *)(iVar4 + 0xf) = 0xff;
  iVar4 = dc_power_cc_cv_style_addr_0800e6ec;
  local_30 = (undefined2)DAT_0800e6cc[7];
  *(undefined2 *)(dc_power_cc_cv_style_addr_0800e6ec + 0x20) = local_30;
  *(undefined4 *)(iVar4 + 0x24) = DAT_0800e6e0;
  uVar2 = lv_label_create((lv_obj_t *)(uVar1),0);
  *dc_power_cc_cv_label_slot_0800e6f0 = uVar2;
  lv_label_set_long_mode((lv_obj_t *)(*dc_power_cc_cv_label_slot_0800e6f0),1);
  lv_obj_set_size((lv_obj_t *)(*dc_power_cc_cv_label_slot_0800e6f0),0x1e,0x12);
  iVar4 = dc_power_cc_cv_style_addr_0800e6ec;
  if (*dc_power_cv_selected_ptr_0800e6f4 == '\0') {
    *(short *)(dc_power_cc_cv_style_addr_0800e6ec + 2) = (short)DAT_0800e6cc[8];
    *(undefined2 *)(iVar4 + 4) = *(undefined2 *)(iVar4 + 2);
    lv_obj_refresh_style((lv_obj_t *)(*dc_power_cc_cv_label_slot_0800e6f0));
    lv_label_set_text((lv_obj_t *)(*dc_power_cc_cv_label_slot_0800e6f0),&DAT_0800e6f8);
  }
  else {
    *(short *)(dc_power_cc_cv_style_addr_0800e6ec + 2) = (short)DAT_0800e6cc[9];
    *(undefined2 *)(iVar4 + 4) = *(undefined2 *)(iVar4 + 2);
    lv_obj_refresh_style((lv_obj_t *)(*dc_power_cc_cv_label_slot_0800e6f0));
    lv_label_set_text((lv_obj_t *)(*dc_power_cc_cv_label_slot_0800e6f0),&DAT_0800e6fc);
  }
  lv_obj_set_style_wrapper_1((lv_obj_t *)(*dc_power_cc_cv_label_slot_0800e6f0),0,dc_power_cc_cv_style_addr_0800e6ec);
  lv_obj_align((lv_obj_t *)(*dc_power_cc_cv_label_slot_0800e6f0),(lv_obj_t *)(uVar1),8,0xfffffffb,0);
  lv_label_set_body_draw((lv_obj_t *)(*dc_power_cc_cv_label_slot_0800e6f0),1);
  lv_label_set_align((lv_obj_t *)(*dc_power_cc_cv_label_slot_0800e6f0),1);
  lv_obj_set_hidden((lv_obj_t *)(*dc_power_cc_cv_label_slot_0800e6f0),1);
  uVar2 = lv_obj_create(param_1,0);
  lv_obj_set_style(uVar2,DAT_0800e6c8);
  lv_obj_set_size(uVar2,0xa0,99);
  lv_obj_align(uVar2,param_1,5,0,0);
  iVar4 = DAT_0800e704;
  *(undefined4 *)(DAT_0800e704 + 0x180) = DAT_0800e700;
  build_main_battery_icon(uVar2,DAT_0800e6cc[10],iVar4);
  uVar3 = lv_label_create((lv_obj_t *)(uVar1),0);
  *main_charger_title_label_slot_0800e708 = uVar3;
  lv_obj_set_style_wrapper_1((lv_obj_t *)(*main_charger_title_label_slot_0800e708),0,DAT_0800e6dc);
  select_localized_task_mode_table();
  lv_label_set_text_fmt((lv_obj_t *)(*main_charger_title_label_slot_0800e708),s__s__dS__s_0800e717 + 1,
               *(undefined4 *)(_DAT_0800e714 + (uint)*(byte *)(DAT_0800e70c + 2) * 4),
               *(undefined1 *)(DAT_0800e70c + 3),
               *(undefined4 *)
                (*DAT_0800e710 + (uint)*(byte *)(DAT_0800e70c + 2) * 0x14 +
                (uint)*(byte *)(DAT_0800e70c + 0xb) * 4));
  if (*(char *)*DAT_0800e724 == '\x02') {
    lv_obj_align((lv_obj_t *)(*main_charger_title_label_slot_0800e708),(lv_obj_t *)(uVar1),7,2,0);
  }
  else {
    lv_obj_align((lv_obj_t *)(*main_charger_title_label_slot_0800e708),(lv_obj_t *)(uVar1),7,10,0);
  }
  *DAT_0800e728 = *(undefined4 *)(DAT_0800e704 + 0x188);
  update_charging_screen(uVar2);
  iVar4 = get_dashboard_output_direction();
  if (iVar4 == 2) {
    set_dashboard_battery_gauge_colors(DAT_0800e704,DAT_0800e6cc[0xb]);
  }
  refresh_main_charger_readouts();
  uVar1 = lv_task_create(main_charger_screen_refresh_task_ptr_0800e72c,0xfa,3,0);
  *DAT_0800e730 = uVar1;
  iVar4 = is_dc_power_mode();
  if (iVar4 != 0) {
    *main_dashboard_dc_view_latched_ptr_0800e734 = 1;
    lv_label_set_text((lv_obj_t *)(*main_charger_title_label_slot_0800e708),*(undefined4 *)(dc_power_title_table_addr_0800e738 + (uint)*(byte *)*DAT_0800e724 * 4));
    set_dashboard_battery_widgets_hidden(DAT_0800e728,DAT_0800e704,1);
    lv_obj_set_hidden((lv_obj_t *)(*dc_power_cc_cv_label_slot_0800e6f0),0);
  }
  *DAT_0800e73c = uVar2;
  return;
}

void build_calibrate_screen(lv_obj_t *param_1)

{
  undefined4 uVar1;
  lv_obj_t *uVar2;
  lv_obj_t *uVar3;
  undefined2 local_28;
  undefined2 local_24;
  undefined2 local_20;
  undefined2 local_1c;
  undefined2 local_18;

  lv_style_copy(DAT_0800f37c,DAT_0800f378);
  local_18 = (undefined2)*DAT_0800f380;
  *(undefined2 *)(DAT_0800f37c + 2) = local_18;
  local_1c = (undefined2)DAT_0800f380[1];
  *(undefined2 *)(DAT_0800f37c + 4) = local_1c;
  lv_style_copy(DAT_0800f384,DAT_0800f378);
  *(undefined4 *)(DAT_0800f384 + 0x24) = DAT_0800f388;
  local_20 = (undefined2)DAT_0800f380[2];
  *(undefined2 *)(DAT_0800f384 + 0x20) = local_20;
  lv_style_copy(DAT_0800f390,DAT_0800f38c);
  *(undefined4 *)(DAT_0800f390 + 0x24) = DAT_0800f394;
  local_24 = (undefined2)DAT_0800f380[3];
  *(undefined2 *)(DAT_0800f390 + 0x20) = local_24;
  lv_style_copy(_DAT_0800f398,DAT_0800f384);
  *(undefined4 *)(_DAT_0800f398 + 0x24) = DAT_0800f388;
  local_28 = (undefined2)DAT_0800f380[4];
  *(undefined2 *)(_DAT_0800f398 + 0x20) = local_28;
  uVar1 = lv_obj_create(param_1,0);
  lv_obj_set_style((lv_obj_t *)(uVar1),DAT_0800f37c);
  lv_obj_set_size((lv_obj_t *)(uVar1),0xa0,0x14);
  lv_obj_align((lv_obj_t *)(uVar1),param_1,1,0,0);
  uVar2 = lv_obj_create(param_1,0);
  lv_obj_set_style(uVar2,DAT_0800f37c);
  lv_obj_set_size(uVar2,0xa0,0x6a);
  lv_obj_align(uVar2,(lv_obj_t *)(uVar1),0xc,0,2);
  uVar3 = lv_label_create((lv_obj_t *)(uVar1),0);
  lv_obj_set_style_wrapper_2(uVar3,0,DAT_0800f384);
  lv_label_set_text(uVar3,s_Calibrate__0800f39b + 1);
  lv_obj_align(uVar3,(lv_obj_t *)(uVar1),1,4,4);
  uVar1 = lv_label_create((lv_obj_t *)(uVar1),0);
  *DAT_0800f3a8 = uVar1;
  lv_obj_set_style_wrapper_2((lv_obj_t *)(*DAT_0800f3a8),0,_DAT_0800f398);
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_0800f3a8),s_S_d_E_d_0800f3b4,*calibration_step_ptr_0800f3b0,*calibration_status_code_ptr_0800f3ac);
  lv_obj_align((lv_obj_t *)(*DAT_0800f3a8),uVar3,0x13,0x19,0);
  update_calibdiag_screen(uVar2);
  build_calibrate_status_label(uVar2);
  uVar1 = lv_task_create(calibration_display_refresh_task_ptr_0800f3bc,0x32,3,0);
  *DAT_0800f3c0 = uVar1;
  return;
}

/* Update the six values and pack summary on Cell Voltage or Batt IR.
 * This path updates the text. The cell labels keep the styles assigned by update_cellmonitor_screen.
 * The discharge resistors are driven by the separate cell bleed mask at 0x200000A4. */
void refresh_cell_voltage_or_ir_values(undefined4 display_pack_voltage_mv)

{
  undefined4 uVar1;
  uint cell_index;
  uint visible_cell_count;
  undefined8 uVar4;

  visible_cell_count = (uint)*(byte *)(DAT_0800f7b8 + 3);
  if (1 < *cell_monitor_page_ptr_0800f7bc) {
    visible_cell_count = 0;
  }
  if ((visible_cell_count == 0) || (*(char *)(charger_runtime_addr_0800f7c0 + 0x4a) != '\x01')) {
    visible_cell_count = 0;
  }
  else {
    for (cell_index = 0; cell_index < visible_cell_count; cell_index = cell_index + 1 & 0xff) {
      switch(cell_index) {
      case 0:
        if (*cell_monitor_page_ptr_0800f7bc == 1) {
          lv_label_set_text_fmt((lv_obj_t *)(*cell_monitor_value_label_slots_0800f7c4),&DAT_0800f7c8,*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x98));
        }
        else if (*DAT_0800f7d4 == '\x03') {
          uVar1 = uint32_to_float32(*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x14));
          soft_float32_divide(uVar1,DAT_0800f7d8);
          uVar4 = float32_to_float64();
          lv_label_set_text_fmt((lv_obj_t *)(*cell_monitor_value_label_slots_0800f7c4),&DAT_0800f7dc,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        }
        else {
          uVar1 = uint32_to_float32(*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x14));
          soft_float32_divide(uVar1,DAT_0800f7d8);
          uVar4 = float32_to_float64();
          lv_label_set_text_fmt((lv_obj_t *)(*cell_monitor_value_label_slots_0800f7c4),&DAT_0800f7dc,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        }
        break;
      case 1:
        if (*cell_monitor_page_ptr_0800f7bc == 1) {
          lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[1]),&DAT_0800f7e8,*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x9a));
        }
        else if (*DAT_0800f7d4 == '\x03') {
          uVar1 = uint32_to_float32(*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x16));
          soft_float32_divide(uVar1,DAT_0800f7d8);
          uVar4 = float32_to_float64();
          lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[1]),&DAT_0800f7f4,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        }
        else {
          uVar1 = uint32_to_float32(*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x16));
          soft_float32_divide(uVar1,DAT_0800f7d8);
          uVar4 = float32_to_float64();
          lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[1]),&DAT_0800f7f4,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        }
        break;
      case 2:
        if (*cell_monitor_page_ptr_0800f7bc == 1) {
          lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[2]),&DAT_0800f800,*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x9c));
        }
        else if (*DAT_0800f7d4 == '\x03') {
          uVar1 = uint32_to_float32(*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x18));
          soft_float32_divide(uVar1,DAT_0800f7d8);
          uVar4 = float32_to_float64();
          lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[2]),&DAT_0800f80c,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        }
        else {
          uVar1 = uint32_to_float32(*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x18));
          soft_float32_divide(uVar1,DAT_0800f7d8);
          uVar4 = float32_to_float64();
          lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[2]),&DAT_0800f80c,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        }
        break;
      case 3:
        if (*cell_monitor_page_ptr_0800f7bc == 1) {
          lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[3]),&DAT_0800f818,*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x9e));
        }
        else if (*DAT_0800f7d4 == '\x03') {
          uVar1 = uint32_to_float32(*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x1a));
          soft_float32_divide(uVar1,DAT_0800f7d8);
          uVar4 = float32_to_float64();
          lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[3]),&DAT_0800f824,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        }
        else {
          uVar1 = uint32_to_float32(*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x1a));
          soft_float32_divide(uVar1,DAT_0800f7d8);
          uVar4 = float32_to_float64();
          lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[3]),&DAT_0800f824,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        }
        break;
      case 4:
        if (*cell_monitor_page_ptr_0800f7bc == 1) {
          lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[4]),&DAT_0800f830,*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0xa0));
        }
        else if (*DAT_0800f7d4 == '\x03') {
          uVar1 = uint32_to_float32(*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x1c));
          soft_float32_divide(uVar1,DAT_0800f7d8);
          uVar4 = float32_to_float64();
          lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[4]),&DAT_0800f83c,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        }
        else {
          uVar1 = uint32_to_float32(*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x1c));
          soft_float32_divide(uVar1,DAT_0800f7d8);
          uVar4 = float32_to_float64();
          lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[4]),&DAT_0800f83c,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        }
        break;
      case 5:
        if (*cell_monitor_page_ptr_0800f7bc == 1) {
          lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[5]),&DAT_0800f848,*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0xa2));
        }
        else if (*DAT_0800f7d4 == '\x03') {
          uVar1 = uint32_to_float32(*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x1e));
          soft_float32_divide(uVar1,DAT_0800f7d8);
          uVar4 = float32_to_float64();
          lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[5]),&DAT_0800f854,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        }
        else {
          uVar1 = uint32_to_float32(*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x1e));
          soft_float32_divide(uVar1,DAT_0800f7d8);
          uVar4 = float32_to_float64();
          lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[5]),&DAT_0800f854,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        }
      }
    }
  }
  for (; visible_cell_count < 6; visible_cell_count = visible_cell_count + 1 & 0xff) {
    lv_label_set_text((lv_obj_t *)(cell_monitor_value_label_slots_0800f7c4[visible_cell_count]),&DAT_0800f860);
  }
  if (*cell_monitor_page_ptr_0800f7bc == 1) {
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_0800f870),&DAT_0800f864,*(undefined2 *)(charger_runtime_addr_0800f7c0 + 0x96));
  }
  else if (*cell_monitor_page_ptr_0800f7bc == 0) {
    uVar1 = uint32_to_float32(display_pack_voltage_mv);
    soft_float32_divide(uVar1,DAT_0800f7d8);
    uVar4 = float32_to_float64();
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_0800f870),&LAB_0800f874,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20),
                 (uint)*(ushort *)(charger_runtime_addr_0800f7c0 + 0x2c) - (uint)*(ushort *)(charger_runtime_addr_0800f7c0 + 0x2e));
  }
  else if (1 < *cell_monitor_page_ptr_0800f7bc) {
    lv_label_set_text((lv_obj_t *)(*DAT_0800f870),&DAT_0800f860);
  }
  return;
}

/* 0x0800F888 - Display the stored voltage references in volts for cells or the output port. */
void refresh_voltage_calibration_reference_readouts(void)

{
  byte bVar1;
  undefined4 uVar2;
  byte bVar3;
  undefined8 uVar4;

  bVar1 = *(byte *)(DAT_0800f9e4 + 3);
  if (*(char *)(DAT_0800f9e8 + 0xa7) == '\0') {
    for (bVar3 = 0; bVar3 < bVar1; bVar3 = bVar3 + 1) {
      switch(bVar3) {
      case 0:
        uVar2 = uint32_to_float32(*DAT_0800f9ec);
        soft_float32_divide(uVar2,DAT_0800f9f0);
        uVar4 = float32_to_float64();
        lv_label_set_text_fmt((lv_obj_t *)(*DAT_0800f9f4),&DAT_0800f9f8,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        break;
      case 1:
        uVar2 = uint32_to_float32(DAT_0800f9ec[1]);
        soft_float32_divide(uVar2,DAT_0800f9f0);
        uVar4 = float32_to_float64();
        lv_label_set_text_fmt((lv_obj_t *)(DAT_0800f9f4[1]),&DAT_0800fa04,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        break;
      case 2:
        uVar2 = uint32_to_float32(DAT_0800f9ec[2]);
        soft_float32_divide(uVar2,DAT_0800f9f0);
        uVar4 = float32_to_float64();
        lv_label_set_text_fmt((lv_obj_t *)(DAT_0800f9f4[2]),&DAT_0800fa10,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        break;
      case 3:
        uVar2 = uint32_to_float32(DAT_0800f9ec[3]);
        soft_float32_divide(uVar2,DAT_0800f9f0);
        uVar4 = float32_to_float64();
        lv_label_set_text_fmt((lv_obj_t *)(DAT_0800f9f4[3]),&DAT_0800fa1c,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        break;
      case 4:
        uVar2 = uint32_to_float32(DAT_0800f9ec[4]);
        soft_float32_divide(uVar2,DAT_0800f9f0);
        uVar4 = float32_to_float64();
        lv_label_set_text_fmt((lv_obj_t *)(DAT_0800f9f4[4]),&DAT_0800fa28,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
        break;
      case 5:
        uVar2 = uint32_to_float32(DAT_0800f9ec[5]);
        soft_float32_divide(uVar2,DAT_0800f9f0);
        uVar4 = float32_to_float64();
        lv_label_set_text_fmt((lv_obj_t *)(DAT_0800f9f4[5]),&DAT_0800fa34,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
      }
    }
  }
  else if (*(char *)(DAT_0800f9e8 + 0xa7) == '\x01') {
    uVar2 = uint32_to_float32(DAT_0800f9ec[6]);
    soft_float32_divide(uVar2,DAT_0800f9f0);
    uVar4 = float32_to_float64();
    lv_label_set_text_fmt((lv_obj_t *)(DAT_0800f9f4[6]),&DAT_0800fa40,(int)uVar4,(int)((ulonglong)uVar4 >> 0x20));
  }
  return;
}

void update_condition_preset_label_color(void)

{
  char cVar1;
  int iVar2;
  uint uVar3;
  undefined2 local_10;

  cVar1 = *(char *)(DAT_08010030 + 2);
  uVar3 = (uint)*(byte *)(DAT_08010030 + 0xb);
  iVar2 = is_battery_discharge_task_selected();
  if (((iVar2 == 0) && (*DAT_08010034 == 0)) &&
     ((((((cVar1 == '\0' && ((*DAT_08010038 < *(byte *)(DAT_08010030 + 0x66) && (uVar3 != 2)))) ||
         ((cVar1 == '\x01' && ((DAT_08010038[2] < *(byte *)(DAT_08010030 + 0x68) && (uVar3 != 2)))))
         ) || ((cVar1 == '\x02' &&
               ((DAT_08010038[4] < *(byte *)(DAT_08010030 + 0x6a) && (uVar3 != 2)))))) ||
       ((cVar1 == '\x03' && ((DAT_08010038[6] < *(byte *)(DAT_08010030 + 0x6c) && (uVar3 != 2))))))
      || ((((cVar1 == '\x06' &&
            ((DAT_08010038[uVar3 + 0x20] < *(byte *)(DAT_08010030 + 0x86 + uVar3) && (uVar3 != 3))))
           || ((cVar1 == '\x04' &&
               ((DAT_08010038[8] < *(byte *)(DAT_08010030 + 0x6e) && (uVar3 < 4)))))) ||
          ((cVar1 == '\x05' && ((DAT_08010038[10] < *(byte *)(DAT_08010030 + 0x70) && (uVar3 < 4))))
          )))))) {
    local_10 = (undefined2)*DAT_0801003c;
    *(undefined2 *)(DAT_08010040 + 0x20) = local_10;
  }
  else {
    local_10 = (undefined2)DAT_0801003c[1];
    *(undefined2 *)(DAT_08010040 + 0x20) = local_10;
  }
  return;
}

/* 0x0801064C - Create the second confirmation using a recolored YES/NO button matrix. */
void build_yes_no_confirmation_mbox(lv_obj_t *parent,int prompt_state,undefined4 question_text,undefined4 event_callback)

{
  undefined4 *message_box_slot;
  undefined4 widget_handle;

  init_confirmation_mbox_styles(prompt_state);
  widget_handle = lv_mbox_create(parent,0);
  message_box_slot = (undefined4 *)(prompt_state + 0xf0);
  *message_box_slot = widget_handle;
  lv_mbox_set_text((lv_obj_t *)(*message_box_slot),question_text);
  lv_mbox_add_btns((lv_obj_t *)(*message_box_slot),confirmation_yes_no_button_map_addr_080106f8);
  lv_mbox_set_recolor((lv_obj_t *)(*message_box_slot),1);
  lv_obj_set_width((lv_obj_t *)(*message_box_slot),0x96);
  lv_obj_align((lv_obj_t *)(*message_box_slot),parent,0,0,0);
  lv_obj_set_event_cb((lv_obj_t *)(*message_box_slot),event_callback);
  lv_mbox_set_style((lv_obj_t *)(*message_box_slot),0,prompt_state);
  lv_mbox_set_style((lv_obj_t *)(*message_box_slot),1,prompt_state + 0x3c);
  lv_mbox_set_style((lv_obj_t *)(*message_box_slot),2,prompt_state + 0x78);
  lv_mbox_set_style((lv_obj_t *)(*message_box_slot),3,prompt_state + 0xb4);
  widget_handle = lv_mbox_get_btnm((lv_obj_t *)(*message_box_slot));
  *(undefined4 *)(prompt_state + 0xf4) = widget_handle;
  lv_obj_set_size((lv_obj_t *)(*(undefined4 *)(prompt_state + 0xf4)),100,0x19);
  FUN_080303d8((lv_obj_t *)(*(undefined4 *)(prompt_state + 0xf4)),1);
  return;
}

/* 0x080107E0 - Open the picker for a Charge Setting row. Row 1 is Battery Cell. */
/* The right-side picker shown on manual pp. 13-15 and 17-22 includes the Condition cutoff and current options. */
void open_charge_setting_roller(int row_index)

{
  int iVar1;
  lv_obj_t *uVar2;
  int iVar3;
  uint uVar4;
  char cVar5;

  cVar5 = '\0';
  uVar4 = (uint)*(byte *)(DAT_08010be4 + 2);
  iVar1 = is_battery_discharge_task_selected();
  uVar2 = lv_roller_create((lv_obj_t *)(*DAT_08010be8),0);
  *(undefined4 *)(DAT_08010bec + row_index * 4) = uVar2;
  initialize_menu_roller_styles(DAT_08010bf0);
  switch(row_index) {
  case 0:
    *(undefined2 *)(DAT_08010bf4 + 0x1a) = 0xf;
    lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),
                 s_LiPo_Li_ion_LiFe_LiHV_NiMH_NiCd_P_08010bf8,0);
    lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),*(undefined1 *)(DAT_08010be4 + 2),0);
    lv_obj_set_event_cb((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),DAT_08010c1c);
    break;
  case 1:
    *(undefined2 *)(DAT_08010bf4 + 0x1a) = 0x1e;
    if (*(byte *)(DAT_08010be4 + 2) < 4) {
      lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),str_1s_2s_3s_4s_5s_6s_08010c20,0);
    }
    else if (*(byte *)(DAT_08010be4 + 2) < 6) {
      lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),
                   str_1s_2s_3s_4s_5s_6s_7s_8s_9s_10s_11s_12s_13s_14s_15s_08010c34,0);
    }
    else {
      /* PB offers only 3S and 6S. The 12S mapping below has no third entry in this list. */
      lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),lead_acid_cell_count_options_08010c68,0);
    }
    if (*(char *)(DAT_08010c70 + 0x4a) == '\0') {
      *(undefined1 *)(DAT_08010be4 + 3) = *(undefined1 *)(DAT_08010be4 + 4 + uVar4);
    }
    if (*(char *)(DAT_08010be4 + 2) == '\x06') {
      if (*(char *)(DAT_08010be4 + 3) == '\x03') {
        cVar5 = '\0';
      }
      else if (*(char *)(DAT_08010be4 + 3) == '\x06') {
        cVar5 = '\x01';
      }
      else if (*(char *)(DAT_08010be4 + 3) == '\f') {
        cVar5 = '\x02';
      }
    }
    else if (*(char *)(DAT_08010be4 + 3) == '\0') {
      cVar5 = '\0';
    }
    else {
      iVar1 = is_nickel_chemistry_selected();
      if (iVar1 == 0) {
        cVar5 = *(char *)(DAT_08010be4 + 3) + -1;
      }
      else {
        cVar5 = *(char *)(DAT_08010be4 + 3) + -1;
      }
    }
    lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),cVar5,0);
    lv_obj_set_event_cb((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),battery_cell_selection_callback_ptr_08010c74);
    break;
  case 2:
    if (*(char *)*DAT_08010c78 == '\x02') {
      *(undefined2 *)(DAT_08010bf4 + 0x1a) = 0;
    }
    else {
      *(undefined2 *)(DAT_08010bf4 + 0x1a) = 0;
    }
    if (*(byte *)(DAT_08010be4 + 2) < 4) {
      lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),
                   *(undefined4 *)(DAT_08010c7c + (uint)*(byte *)*DAT_08010c78 * 4),0);
    }
    else if (*(byte *)(DAT_08010be4 + 2) < 6) {
      lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),
                   *(undefined4 *)(DAT_08010c80 + (uint)*(byte *)*DAT_08010c78 * 4),0);
    }
    else {
      lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),
                   *(undefined4 *)(DAT_08010c84 + (uint)*(byte *)*DAT_08010c78 * 4),0);
    }
    iVar1 = DAT_08010be4;
    *(undefined1 *)(DAT_08010be4 + 0xb) = *(undefined1 *)(DAT_08010be4 + 0xc + uVar4);
    lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),*(undefined1 *)(iVar1 + 0xb),0);
    lv_obj_set_event_cb((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),DAT_08010c88);
    break;
  case 3:
    *(undefined2 *)(DAT_08010bf4 + 0x1a) = 0;
    lv_roller_set_options_recolor((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + 0xc)),1);
    if ((*(byte *)(DAT_08010be4 + 2) < 4) && (*(char *)(DAT_08010be4 + 0xb) == '\x02')) {
      lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),
                   *(undefined4 *)(DAT_08010c8c + uVar4 * 4),0);
      lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),
                   (int)((uint)*(ushort *)(DAT_08010be4 + 0x7e + uVar4 * 2) -
                        (uint)*(ushort *)(DAT_08010c90 + uVar4 * 0x20)) / 10 & 0xff,0);
    }
    else {
      iVar3 = is_battery_discharge_task_selected();
      if (iVar3 == 0) {
        if (*(char *)(DAT_08010be4 + 2) == '\x06') {
          lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),
                       *(undefined4 *)(DAT_08010c98 + (uint)*(byte *)(DAT_08010be4 + 0xb) * 4),0);
          lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),
                       *(undefined1 *)(DAT_08010be4 + 0x86 + (uint)*(byte *)(DAT_08010be4 + 0xb)),0)
          ;
        }
        else {
          lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),
                       *(undefined4 *)(DAT_08010c9c + uVar4 * 4),0);
          lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),
                       *(undefined1 *)(DAT_08010be4 + 0x66 + uVar4 * 2 + iVar1),0);
        }
      }
      else {
        lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),
                     *(undefined4 *)(DAT_08010c94 + uVar4 * 4),0);
        lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),
                     *(undefined1 *)(DAT_08010be4 + 0x66 + uVar4 * 2 + iVar1),0);
      }
    }
    lv_obj_set_event_cb((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),DAT_08010ca0);
    break;
  case 4:
    *(undefined2 *)(DAT_08010bf4 + 0x1a) = 0x1e;
    lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),str_1_2_3_4_5_08010cb4,0);
    lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),*(byte *)(DAT_08010be4 + 0x14) - 1,0);
    lv_obj_set_event_cb((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),DAT_08010cc0);
    break;
  case 5:
    *(undefined2 *)(DAT_08010bf4 + 0x1a) = 0x1e;
    lv_roller_set_style((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),0,DAT_08010bf4);
    lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),*DAT_08010ca4,0);
    lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),
                 (int)(*(ushort *)(DAT_08010be4 + 0x1e + uVar4 * 2) - 200) / 100 & 0xffff,0);
    lv_obj_set_event_cb((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),DAT_08010ca8);
    break;
  case 6:
    *(undefined2 *)(DAT_08010bf4 + 0x1a) = 0x1e;
    lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),*DAT_08010cac,0);
    lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),
                 (int)(*(ushort *)(DAT_08010be4 + 0x2c + uVar4 * 2) - 100) / 100 & 0xffff,0);
    lv_obj_set_event_cb((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),DAT_08010cb0);
    break;
  case 7:
    *(undefined2 *)(DAT_08010bf4 + 0x1a) = 0x1e;
    lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),*DAT_08010cc4,0);
    lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),*(byte *)(DAT_08010be4 + 0x19) - 10,0);
    lv_obj_set_event_cb((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),DAT_08010cc8);
    break;
  case 8:
    *(undefined2 *)(DAT_08010bf4 + 0x1a) = 0x1e;
    lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),*DAT_08010ccc,0);
    lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_08010bec + row_index * 4)),*(short *)(DAT_08010be4 + 0x1c) + -0x28
                 ,0);
    lv_obj_set_event_cb((lv_obj_t *)(*(undefined4 *)(DAT_08010d6c + row_index * 4)),DAT_08010d70);
  }
  lv_page_set_anim_time((lv_obj_t *)(*(undefined4 *)(DAT_08010d6c + row_index * 4)),0);
  lv_roller_set_style((lv_obj_t *)(*(undefined4 *)(DAT_08010d6c + row_index * 4)),0,DAT_08010d74);
  lv_roller_set_style((lv_obj_t *)(*(undefined4 *)(DAT_08010d6c + row_index * 4)),1,DAT_08010d78);
  lv_roller_set_visible_row_count((lv_obj_t *)(*(undefined4 *)(DAT_08010d6c + row_index * 4)),6);
  FUN_0803201c((lv_obj_t *)(*(undefined4 *)(DAT_08010d6c + row_index * 4)),0x6e);
  FUN_0803e018((lv_obj_t *)(*(undefined4 *)(DAT_08010d6c + row_index * 4)),1);
  lv_obj_align((lv_obj_t *)(*(undefined4 *)(DAT_08010d6c + row_index * 4)),(lv_obj_t *)(*DAT_08010d7c),3,0,0x1d);
  *DAT_08010d80 = *(undefined4 *)(DAT_08010d6c + row_index * 4);
  return;
}

/* 0x08010D84 - Open the picker for Safety Timer, Max.Capacity, Trickle Charge or Holding Voltage. Manual p. 30. */
void open_task_parameters_roller(int row_index,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  lv_obj_t *uVar1;

  uVar1 = lv_roller_create((lv_obj_t *)(*DAT_08010f1c),0,param_3,param_4,param_4);
  DAT_08010f20[row_index] = uVar1;
  if (row_index == 0) {
    *(undefined2 *)(DAT_08010f24 + 0x1a) = 0xf;
    lv_roller_set_options((lv_obj_t *)(*DAT_08010f20),*DAT_08010f28,0);
    lv_roller_set_selected((lv_obj_t *)(*DAT_08010f20),*(undefined2 *)(DAT_08010f2c + 0x10),0);
    lv_obj_set_event_cb((lv_obj_t *)(*DAT_08010f20),DAT_08010f30);
  }
  else if (row_index == 1) {
    *(undefined2 *)(DAT_08010f24 + 0x1a) = 0xf;
    lv_roller_set_options((lv_obj_t *)(DAT_08010f20[1]),*DAT_08010f34,0);
    lv_roller_set_selected((lv_obj_t *)(DAT_08010f20[1]),*(ushort *)(DAT_08010f2c + 0xe) / 100,0);
    lv_obj_set_event_cb((lv_obj_t *)(DAT_08010f20[1]),DAT_08010f38);
  }
  else if (row_index == 2) {
    *(undefined2 *)(DAT_08010f24 + 0x1a) = 0x1e;
    lv_roller_set_options((lv_obj_t *)(DAT_08010f20[2]),*(undefined4 *)(DAT_08010f40 + (uint)*(byte *)*DAT_08010f3c * 4),0)
    ;
    lv_roller_set_selected((lv_obj_t *)(DAT_08010f20[2]),*(char *)(DAT_08010f2c + 0xb) != '\0',0);
    lv_obj_set_event_cb((lv_obj_t *)(DAT_08010f20[2]),DAT_08010f44);
  }
  else if (row_index == 3) {
    *(undefined2 *)(DAT_08010f24 + 0x1a) = 0x1e;
    lv_roller_set_options((lv_obj_t *)(DAT_08010f20[3]),*(undefined4 *)(DAT_08010f40 + (uint)*(byte *)*DAT_08010f3c * 4),0)
    ;
    lv_roller_set_selected((lv_obj_t *)(DAT_08010f20[3]),*(char *)(DAT_08010f2c + 0xc) != '\0',0);
    lv_obj_set_event_cb((lv_obj_t *)(DAT_08010f20[3]),DAT_08010f48);
  }
  lv_page_set_anim_time((lv_obj_t *)(DAT_08010f20[row_index]),0);
  lv_roller_set_style((lv_obj_t *)(DAT_08010f20[row_index]),0,DAT_08010f24);
  lv_roller_set_style((lv_obj_t *)(DAT_08010f20[row_index]),1,DAT_08010f4c);
  lv_roller_set_visible_row_count((lv_obj_t *)(DAT_08010f20[row_index]),6);
  FUN_0803201c((lv_obj_t *)(DAT_08010f20[row_index]),0x6e);
  lv_obj_align((lv_obj_t *)(DAT_08010f20[row_index]),(lv_obj_t *)(*DAT_08010f1c),3,0,0x1d);
  *DAT_08010f50 = DAT_08010f20[row_index];
  return;
}

/* 0x08010F54 - Open the picker for Language, Min.Input Voltage, LCD BackLight, Volume or Completion Signal. Manual p. 30. */
void open_system_settings_roller(int row_index,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  int iVar1;
  lv_obj_t *uVar2;

  uVar2 = lv_roller_create((lv_obj_t *)(*DAT_08011118),0,param_3,param_4,param_4);
  *(undefined4 *)(DAT_0801111c + row_index * 4) = uVar2;
  iVar1 = DAT_08011120;
  switch(row_index) {
  case 0:
    *(undefined2 *)(DAT_08011120 + 0x1a) = 0;
    lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),*DAT_08011124,0);
    lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),*(undefined1 *)*DAT_08011128,1);
    lv_obj_set_event_cb((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),DAT_0801112c);
    break;
  case 1:
    *(undefined2 *)(DAT_08011120 + 0x1a) = 0xf;
    lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),
                 *(undefined4 *)(DAT_08011130 + (uint)*(byte *)*DAT_08011128 * 4),0);
    lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),*(undefined1 *)(DAT_08011134 + 0x18),1)
    ;
    lv_obj_set_event_cb((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),DAT_08011138);
    break;
  case 2:
    *(undefined2 *)(DAT_08011120 + 0x1a) = 0xf;
    lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),
                 *(undefined4 *)(DAT_0801113c + (uint)*(byte *)*DAT_08011128 * 4),0);
    lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),*(undefined1 *)(DAT_08011134 + 8),1);
    lv_obj_set_event_cb((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),DAT_08011140);
    break;
  case 3:
    *(undefined2 *)(DAT_08011120 + 0x1a) = 0xf;
    lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),
                 *(undefined4 *)(DAT_08011144 + (uint)*(byte *)*DAT_08011128 * 4),0);
    lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),*(undefined1 *)(DAT_08011134 + 0x1c),1)
    ;
    lv_obj_set_event_cb((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),DAT_08011148);
    break;
  case 4:
    *(undefined2 *)(DAT_08011120 + 0x1a) = 0xf;
    *(undefined2 *)(iVar1 + 0x1a) = 0;
    lv_roller_set_options((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),
                 *(undefined4 *)(DAT_0801114c + (uint)*(byte *)*DAT_08011128 * 4),0);
    lv_roller_set_selected((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),*(undefined1 *)(DAT_08011134 + 0x20),1)
    ;
    lv_obj_set_event_cb((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),DAT_08011150);
  }
  lv_page_set_anim_time((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),0);
  lv_roller_set_style((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),0,DAT_08011120);
  lv_roller_set_style((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),1,DAT_08011154);
  lv_roller_set_visible_row_count((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),6);
  FUN_0803201c((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),0x6e);
  lv_obj_align((lv_obj_t *)(*(undefined4 *)(DAT_0801111c + row_index * 4)),(lv_obj_t *)(*DAT_08011118),3,0,0x1d);
  *DAT_08011158 = *(undefined4 *)(DAT_0801111c + row_index * 4);
  return;
}

/* 0x0801115C - Open the DC Power Voltage or Current picker. Manual p. 24. */
void open_dc_power_setting_roller(int row_index,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  lv_obj_t *uVar1;

  uVar1 = lv_roller_create((lv_obj_t *)(*DAT_08011290),0,param_3,param_4,param_4);
  DAT_08011294[row_index] = uVar1;
  if (row_index == 0) {
    *(undefined2 *)(DAT_08011298 + 0x1a) = 0xf;
    lv_roller_set_options((lv_obj_t *)(*DAT_08011294),*DAT_0801129c,0);
    lv_roller_set_selected((lv_obj_t *)(*DAT_08011294),(int)(*(ushort *)(DAT_080112a0 + 0x46) - 5000) / 100 & 0xffff,0);
    lv_obj_set_event_cb((lv_obj_t *)(*DAT_08011294),DAT_080112a4);
  }
  else if (row_index == 1) {
    *(undefined2 *)(DAT_08011298 + 0x1a) = 0xf;
    lv_roller_set_style((lv_obj_t *)(DAT_08011294[1]),0,DAT_08011298);
    lv_roller_set_options((lv_obj_t *)(DAT_08011294[1]),*DAT_080112a8,0);
    lv_roller_set_selected((lv_obj_t *)(DAT_08011294[1]),(int)(*(ushort *)(DAT_080112a0 + 0x78) - 1000) / 100 & 0xffff,0);
    lv_obj_set_event_cb((lv_obj_t *)(DAT_08011294[1]),DAT_080112ac);
  }
  lv_page_set_anim_time((lv_obj_t *)(DAT_08011294[row_index]),0);
  lv_roller_set_style((lv_obj_t *)(DAT_08011294[row_index]),0,DAT_08011298);
  lv_roller_set_style((lv_obj_t *)(DAT_08011294[row_index]),1,DAT_080112b0);
  lv_roller_set_visible_row_count((lv_obj_t *)(DAT_08011294[row_index]),6);
  FUN_0803201c((lv_obj_t *)(DAT_08011294[row_index]),0x6e);
  FUN_0803e018((lv_obj_t *)(DAT_08011294[row_index]),1);
  lv_obj_align((lv_obj_t *)(DAT_08011294[row_index]),(lv_obj_t *)(*DAT_08011290),3,0,0x1d);
  *DAT_080112b4 = DAT_08011294[row_index];
  return;
}

/* 0x080112B8 (FUN_080112b8) - Open the DC Input Source selector list or one of its two numeric rollers. */
void open_dc_input_source_setting_popup(int param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  int iVar1;
  undefined4 *puVar2;
  lv_obj_t *uVar3;

  if (param_1 != 0) {
    uVar3 = lv_roller_create((lv_obj_t *)(*DAT_08011548),0,param_3,param_4,param_3,param_4);
    *DAT_0801154c = uVar3;
  }
  init_dc_input_source_popup_list_styles(dc_input_source_popup_list_styles_addr_08011554,dc_input_source_popup_font_ptr_08011550);
  iVar1 = DAT_08011584;
  if (param_1 == 0) {
    lv_style_copy(DAT_0801155c,DAT_08011558);
    iVar1 = DAT_0801155c;
    *(undefined2 *)(DAT_0801155c + 2) = 0;
    *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
    uVar3 = lv_obj_create((lv_obj_t *)(*DAT_08011548),0);
    *DAT_08011560 = uVar3;
    lv_obj_set_style((lv_obj_t *)(*DAT_08011560),DAT_0801155c);
    lv_obj_set_size((lv_obj_t *)(*DAT_08011560),0x6e,100);
    lv_obj_align((lv_obj_t *)(*DAT_08011560),(lv_obj_t *)(*DAT_08011548),6,0,0);
    uVar3 = lv_list_create((lv_obj_t *)(*DAT_08011560),0);
    *DAT_08011564 = uVar3;
    lv_obj_set_size((lv_obj_t *)(*DAT_08011564),0x6e,100);
    lv_obj_align((lv_obj_t *)(*DAT_08011564),(lv_obj_t *)(*DAT_08011560),1,0,0);
    lv_list_set_style((lv_obj_t *)(*DAT_08011564),0,dc_input_source_popup_list_styles_addr_08011554 + 0x78);
    lv_list_set_style((lv_obj_t *)(*DAT_08011564),1,dc_input_source_popup_list_styles_addr_08011554 + 0xb4);
    lv_list_set_style((lv_obj_t *)(*DAT_08011564),4,dc_input_source_popup_list_styles_addr_08011554);
    lv_list_set_style((lv_obj_t *)(*DAT_08011564),5,dc_input_source_popup_list_styles_addr_08011554 + 0x3c);
    FUN_0803d17a((lv_obj_t *)(*DAT_08011564),1);
    uVar3 = lv_list_add_btn((lv_obj_t *)(*DAT_08011564),0,
                         *(undefined4 *)(DAT_0801156c + (uint)*(byte *)*DAT_08011568 * 0xc));
    *DAT_08011570 = uVar3;
    uVar3 = lv_list_add_btn((lv_obj_t *)(*DAT_08011564),0,
                         *(undefined4 *)(DAT_0801156c + (uint)*(byte *)*DAT_08011568 * 0xc + 4));
    DAT_08011570[1] = uVar3;
    uVar3 = lv_list_add_btn((lv_obj_t *)(*DAT_08011564),0,
                         *(undefined4 *)(DAT_0801156c + (uint)*(byte *)*DAT_08011568 * 0xc + 8));
    puVar2 = DAT_08011570;
    DAT_08011570[2] = uVar3;
    if (*DAT_08011574 == '\0') {
      lv_obj_set_style((lv_obj_t *)(puVar2[2]),DAT_08011578);
    }
    lv_list_set_btn_selected((lv_obj_t *)(*DAT_08011564),DAT_08011570[*(byte *)(DAT_0801157c + 0x21)]);
    lv_list_set_anim_time((lv_obj_t *)(*DAT_08011560),0);
    *DAT_08011580 = *DAT_08011560;
  }
  else if (param_1 == 1) {
    *(undefined2 *)(DAT_08011584 + 0x1a) = 0xf;
    lv_roller_set_style((lv_obj_t *)(*DAT_0801154c),0,iVar1);
    lv_roller_set_options((lv_obj_t *)(*DAT_0801154c),*DAT_08011588,0);
    lv_roller_set_selected((lv_obj_t *)(*DAT_0801154c),(*(int *)(DAT_0801157c + 4) - 100U) / 5 & 0xffff,0);
    lv_obj_set_event_cb((lv_obj_t *)(*DAT_0801154c),DAT_0801158c);
  }
  else if (param_1 == 2) {
    *(undefined2 *)(DAT_08011584 + 0x1a) = 0xf;
    lv_roller_set_style((lv_obj_t *)(*DAT_0801154c),0,iVar1);
    lv_roller_set_options((lv_obj_t *)(*DAT_0801154c),*DAT_08011590,0);
    lv_roller_set_selected((lv_obj_t *)(*DAT_0801154c),(*(int *)(DAT_0801157c + 0x14) - 10000U) / 100 & 0xffff,0);
    lv_obj_set_event_cb((lv_obj_t *)(*DAT_0801154c),DAT_08011594);
  }
  if (param_1 != 0) {
    lv_page_set_anim_time((lv_obj_t *)(*DAT_0801154c),0);
    lv_roller_set_style((lv_obj_t *)(*DAT_0801154c),0,DAT_08011584);
    lv_roller_set_style((lv_obj_t *)(*DAT_0801154c),1,DAT_08011598);
    lv_roller_set_visible_row_count((lv_obj_t *)(*DAT_0801154c),6);
    FUN_0803201c((lv_obj_t *)(*DAT_0801154c),0x6e);
    FUN_0803e018((lv_obj_t *)(*DAT_0801154c),1);
    lv_obj_align((lv_obj_t *)(*DAT_0801154c),(lv_obj_t *)(*DAT_08011548),3,0,0x1d);
    *DAT_08011580 = *DAT_0801154c;
  }
  *DAT_0801159c = (char)param_1 + '\x01';
  return;
}

/* 0x080115A0 - Create YES at prompt state +0x78 and NO at +0x7C. The initial button state highlights NO. */
void build_yes_no_prompt_buttons(lv_obj_t *param_1,int param_2)

{
  lv_obj_t *uVar1;
  int iVar2;
  undefined4 *puVar3;
  undefined4 *puVar4;
  undefined2 local_38;
  undefined2 local_34;
  undefined2 local_2c;
  undefined2 local_28;

  iVar2 = param_2 + 0x3c;
  puVar3 = (undefined4 *)(param_2 + 0x78);
  puVar4 = (undefined4 *)(param_2 + 0x7c);
  lv_style_copy(param_2,DAT_0801170c);
  local_28 = (undefined2)*DAT_08011710;
  *(undefined2 *)(param_2 + 2) = local_28;
  *(undefined2 *)(param_2 + 4) = *(undefined2 *)(param_2 + 2);
  *(undefined1 *)(param_2 + 8) = 0xff;
  *(undefined2 *)(param_2 + 6) = 5;
  local_2c = (undefined2)DAT_08011710[1];
  *(undefined2 *)(param_2 + 0x10) = local_2c;
  *(undefined1 *)(param_2 + 0x14) = 1;
  *(undefined2 *)(param_2 + 0x12) = 3;
  *(undefined2 *)(param_2 + 0x20) = 0;
  *(undefined2 *)(param_2 + 0x1a) = 5;
  *(undefined2 *)(param_2 + 0x1c) = 5;
  *(undefined4 *)(param_2 + 0x24) = DAT_08011714;
  lv_style_copy(iVar2,DAT_0801170c);
  *(undefined1 *)(param_2 + 0x44) = 0;
  *(undefined2 *)(param_2 + 0x42) = 5;
  local_34 = (undefined2)DAT_08011710[2];
  *(undefined2 *)(param_2 + 0x46) = local_34;
  *(undefined1 *)(param_2 + 0x4a) = 0xf;
  *(undefined2 *)(param_2 + 0x48) = 2;
  *(undefined1 *)(param_2 + 0x4b) = 0xff;
  local_38 = (undefined2)DAT_08011710[3];
  *(undefined2 *)(param_2 + 0x5c) = local_38;
  *(undefined4 *)(param_2 + 0x60) = DAT_08011714;
  *(undefined2 *)(param_2 + 0x56) = 5;
  *(undefined2 *)(param_2 + 0x58) = 5;
  uVar1 = lv_btn_create(param_1,0);
  *puVar3 = uVar1;
  lv_obj_set_size((lv_obj_t *)(*puVar3),0x32,0x19);
  lv_obj_align((lv_obj_t *)(*puVar3),param_1,0,0xffffffdd,10);
  FUN_0802f986((lv_obj_t *)(*puVar3),1);
  lv_btn_set_state((lv_obj_t *)(*puVar3),2);
  lv_btn_set_style((lv_obj_t *)(*puVar3),2,iVar2);
  lv_btn_set_style((lv_obj_t *)(*puVar3),3,iVar2);
  lv_btn_set_style((lv_obj_t *)(*puVar3),0,param_2);
  lv_btn_set_style((lv_obj_t *)(*puVar3),1,param_2);
  uVar1 = lv_label_create((lv_obj_t *)(*puVar3),0);
  *(undefined4 *)(param_2 + 0x80) = uVar1;
  lv_label_set_text((lv_obj_t *)(*(undefined4 *)(param_2 + 0x80)),text_confirmation_yes_08011718);
  uVar1 = lv_btn_create(param_1,(lv_obj_t *)(*puVar3));
  *puVar4 = uVar1;
  lv_obj_align((lv_obj_t *)(*puVar4),param_1,0,0x23,10);
  lv_btn_set_state((lv_obj_t *)(*puVar4),1);
  uVar1 = lv_label_create((lv_obj_t *)(*puVar4),0);
  *(undefined4 *)(param_2 + 0x84) = uVar1;
  lv_label_set_text((lv_obj_t *)(*(undefined4 *)(param_2 + 0x84)),text_confirmation_no_0801171c);
  return;
}

/* 0x080117D4 - Build the localized DC Power warning and OK button. The Start row creates it before output startup. */
lv_obj_t *build_dc_power_battery_warning_dialog(lv_obj_t *parent)

{
  int active_style;
  lv_obj_t *warning_panel;
  lv_obj_t *title_label;
  lv_obj_t *warning_body_label;
  lv_obj_t *ok_button;
  lv_obj_t *ok_text_label;
  undefined2 ok_text_rgb565;
  undefined2 button_rgb565;
  undefined2 body_rgb565;
  undefined2 title_rgb565;
  undefined2 border_rgb565;
  undefined2 background_rgb565;

  lv_style_copy(dc_warning_panel_style_addr_080119b0,DAT_080119ac);
  active_style = dc_warning_panel_style_addr_080119b0;
  background_rgb565 = (undefined2)*dc_warning_color_table_080119b4;
  *(undefined2 *)(dc_warning_panel_style_addr_080119b0 + 2) = background_rgb565;
  *(undefined2 *)(active_style + 4) = *(undefined2 *)(active_style + 2);
  *(undefined2 *)(active_style + 6) = 0;
  *(undefined2 *)(active_style + 0xc) = 2;
  active_style = dc_warning_panel_style_addr_080119b0;
  border_rgb565 = (undefined2)dc_warning_color_table_080119b4[1];
  *(undefined2 *)(dc_warning_panel_style_addr_080119b0 + 10) = border_rgb565;
  *(undefined2 *)(active_style + 0x10) = *(undefined2 *)(active_style + 10);
  *(undefined2 *)(active_style + 0x12) = 6;
  *(undefined2 *)(active_style + 0x16) = 10;
  *(undefined2 *)(active_style + 0x18) = 0xf;
  *(undefined2 *)(active_style + 0x1e) = 10;
  lv_style_copy(dc_warning_title_style_addr_080119bc,DAT_080119b8);
  *(undefined4 *)(dc_warning_title_style_addr_080119bc + 0x24) = dc_warning_font_ptr_080119c0;
  title_rgb565 = (undefined2)dc_warning_color_table_080119b4[2];
  *(undefined2 *)(dc_warning_title_style_addr_080119bc + 0x20) = title_rgb565;
  lv_style_copy(dc_warning_body_style_addr_080119c4,DAT_080119b8);
  *(undefined4 *)(dc_warning_body_style_addr_080119c4 + 0x24) = dc_warning_font_ptr_080119c0;
  body_rgb565 = (undefined2)dc_warning_color_table_080119b4[3];
  *(undefined2 *)(dc_warning_body_style_addr_080119c4 + 0x20) = body_rgb565;
  warning_panel = lv_obj_create(parent,0);
  lv_obj_set_size(warning_panel,0x9a,100);
  lv_obj_set_style(warning_panel,dc_warning_panel_style_addr_080119b0);
  lv_obj_align(warning_panel,parent,0,0,0);
  title_label = lv_label_create(warning_panel,0);
  lv_label_set_text_fmt(title_label,fmt_dc_warning_title_080119d0,*(undefined4 *)(dc_warning_title_table_addr_080119cc + (uint)*(byte *)*ui_language_state_slot_080119c8 * 4))
  ;
  lv_obj_set_style_wrapper_8(title_label,0,dc_warning_title_style_addr_080119bc);
  lv_obj_align(title_label,warning_panel,2,0,4);
  warning_body_label = lv_label_create(warning_panel,0);
  lv_label_set_long_mode(warning_body_label,1);
  lv_obj_set_size(warning_body_label,0x92,0);
  lv_label_set_align(warning_body_label,0);
  lv_obj_set_style_wrapper_8(warning_body_label,0,dc_warning_body_style_addr_080119c4);
  /* English body: "DO NOT use DC mode to charge the battery!" */
  lv_label_set_text_fmt(warning_body_label,*(undefined4 *)(dc_warning_body_table_addr_080119d4 + (uint)*(byte *)*ui_language_state_slot_080119c8 * 4));
  lv_obj_align(warning_body_label,warning_panel,1,4,0x16);
  lv_style_copy(dc_warning_button_style_addr_080119d8,DAT_080119ac);
  active_style = dc_warning_button_style_addr_080119d8;
  button_rgb565 = (undefined2)dc_warning_color_table_080119b4[4];
  *(undefined2 *)(dc_warning_button_style_addr_080119d8 + 2) = button_rgb565;
  *(undefined2 *)(active_style + 4) = *(undefined2 *)(active_style + 2);
  *(undefined2 *)(active_style + 6) = 2;
  lv_style_copy(dc_warning_ok_text_style_addr_080119dc,DAT_080119ac);
  *(undefined4 *)(dc_warning_ok_text_style_addr_080119dc + 0x24) = dc_warning_font_ptr_080119c0;
  ok_text_rgb565 = (undefined2)dc_warning_color_table_080119b4[5];
  *(undefined2 *)(dc_warning_ok_text_style_addr_080119dc + 0x20) = ok_text_rgb565;
  ok_button = lv_btn_create(warning_panel,0);
  lv_obj_set_size(ok_button,0x3c,0x10);
  lv_obj_set_style_wrapper_8(ok_button,0,dc_warning_button_style_addr_080119d8);
  ok_text_label = lv_label_create(ok_button,0);
  lv_label_set_text(ok_text_label,text_dc_warning_ok_080119e0);
  lv_obj_set_style_wrapper_8(ok_text_label,0,dc_warning_ok_text_style_addr_080119dc);
  lv_obj_align(ok_button,warning_panel,5,0,0xfffffffc);
  return warning_panel;
}

/* 0x08011B5C - Build the Voltage, Current, Start and Back rows. */
void build_dc_power_menu(lv_obj_t *param_1)

{
  int iVar1;
  lv_obj_t *uVar2;
  uint uVar3;

  init_shared_menu_list_styles(DAT_08011d98);
  uVar2 = lv_list_create(param_1,0);
  *DAT_08011d9c = uVar2;
  lv_obj_set_size((lv_obj_t *)(*DAT_08011d9c),0xa0,100);
  lv_obj_align((lv_obj_t *)(*DAT_08011d9c),param_1,1,0,0);
  lv_list_set_style((lv_obj_t *)(*DAT_08011d9c),4,DAT_08011da0);
  lv_list_set_style((lv_obj_t *)(*DAT_08011d9c),5,DAT_08011da4);
  lv_list_set_style((lv_obj_t *)(*DAT_08011d9c),0,DAT_08011da8);
  lv_list_set_style((lv_obj_t *)(*DAT_08011d9c),1,DAT_08011dac);
  uVar2 = lv_list_add_btn((lv_obj_t *)(*DAT_08011d9c),0,
                       *(undefined4 *)(DAT_08011db4 + (uint)*(byte *)*DAT_08011db0 * 4));
  *DAT_08011db8 = uVar2;
  uVar2 = lv_list_add_btn((lv_obj_t *)(*DAT_08011d9c),0,
                       *(undefined4 *)(DAT_08011dbc + (uint)*(byte *)*DAT_08011db0 * 4));
  DAT_08011db8[1] = uVar2;
  uVar2 = lv_list_add_btn((lv_obj_t *)(*DAT_08011d9c),&DAT_08011dc4,
                       *(undefined4 *)(DAT_08011dc0 + (uint)*(byte *)*DAT_08011db0 * 4));
  DAT_08011db8[2] = uVar2;
  uVar2 = lv_list_add_btn((lv_obj_t *)(*DAT_08011d9c),&DAT_08011dcc,
                       *(undefined4 *)(DAT_08011dc8 + (uint)*(byte *)*DAT_08011db0 * 4));
  DAT_08011db8[3] = uVar2;
  uVar2 = lv_label_create(param_1,0);
  *DAT_08011dd0 = uVar2;
  lv_obj_set_style_wrapper_8((lv_obj_t *)(*DAT_08011dd0),0,DAT_08011dd4);
  if (*(uint *)(DAT_08011dd8 + 4) != (uint)*DAT_08011ddc) {
    *DAT_08011ddc = *(byte *)(DAT_08011dd8 + 4);
    iVar1 = DAT_08011de0;
    *(undefined2 *)(DAT_08011de0 + 0x46) = 12000;
    *(undefined2 *)(iVar1 + 0x78) = 5000;
  }
  if (27000 < *(ushort *)(DAT_08011de0 + 0x46)) {
    *(undefined2 *)(DAT_08011de0 + 0x46) = 12000;
  }
  clamp_dc_power_settings_to_input_budget();
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_08011dd0),s__d__dV_08011de4,*(ushort *)(DAT_08011de0 + 0x46) / 1000,
               ((uint)*(ushort *)(DAT_08011de0 + 0x46) % 1000) / 100);
  lv_obj_align((lv_obj_t *)(*DAT_08011dd0),(lv_obj_t *)(*DAT_08011db8),8,0xfffffffb,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*DAT_08011dd0),1);
  uVar2 = lv_label_create(param_1,(lv_obj_t *)(*DAT_08011dd0));
  *DAT_08011dec = uVar2;
  if (10000 < *(ushort *)(DAT_08011de0 + 0x78)) {
    *(undefined2 *)(DAT_08011de0 + 0x78) = 5000;
  }
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_08011dec),s__d__dA_08011df0,*(ushort *)(DAT_08011de0 + 0x78) / 1000,
               ((uint)*(ushort *)(DAT_08011de0 + 0x78) % 1000) / 100);
  lv_obj_align((lv_obj_t *)(*DAT_08011dec),(lv_obj_t *)(DAT_08011db8[1]),8,0xfffffffb,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*DAT_08011dec),1);
  lv_list_set_btn_selected((lv_obj_t *)(*DAT_08011d9c),*DAT_08011db8);
  lv_page_set_anim_time((lv_obj_t *)(*DAT_08011d9c),0);
  *DAT_08011df8 = *DAT_08011d9c;
  lv_obj_set_event_cb((lv_obj_t *)(*DAT_08011d9c),DAT_08011dfc);
  for (uVar3 = 0; uVar3 < 4; uVar3 = uVar3 + 1 & 0xff) {
    lv_obj_set_event_cb((lv_obj_t *)(DAT_08011db8[uVar3]),DAT_08011dfc);
  }
  return;
}

/* 0x08012B04 - Refresh the alternate Cell Monitor layout with measured cell values or the input supply readout. */
void refresh_cell_monitor_measurements_or_input_view(undefined4 param_1,undefined4 param_2,undefined4 param_3,uint param_4)

{
  undefined4 uVar1;
  uint uVar2;
  undefined8 uVar3;
  uint local_1c;

  local_1c = param_4;
  get_dashboard_pack_voltage(&local_1c);
  refresh_cell_voltage_or_ir_values(local_1c & 0xffff);
  if (*cell_monitor_page_ptr_08012cd4 < 2) {
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_08012ce4),&DAT_08012ce0,
                 *(undefined4 *)
                  (DAT_08012cdc + (uint)*(byte *)*DAT_08012cd8 * 8 + (uint)*cell_monitor_page_ptr_08012cd4 * 4));
    if (*cell_monitor_page_ptr_08012cd4 == 0) {
      lv_label_set_text((lv_obj_t *)(*DAT_08012cec),&DAT_08012ce8);
    }
    else {
      lv_label_set_text((lv_obj_t *)(*DAT_08012cec),&DAT_08012cf0);
    }
    lv_obj_align((lv_obj_t *)(*DAT_08012cec),(lv_obj_t *)(*DAT_08012cf4),8,0xfffffff6,0);
    for (uVar2 = 0; uVar2 < 3; uVar2 = uVar2 + 1 & 0xff) {
      lv_label_set_text((lv_obj_t *)(DAT_08012cf8[uVar2]),&DAT_08012cfc);
      lv_label_set_text((lv_obj_t *)(DAT_08012d00[uVar2]),&DAT_08012cfc);
    }
  }
  else if (*cell_monitor_page_ptr_08012cd4 == 2) {
    lv_label_set_text((lv_obj_t *)(*DAT_08012cec),&DAT_08012cfc);
    if (*_DAT_08012d04 == '\0') {
      lv_label_set_text_fmt((lv_obj_t *)(*DAT_08012ce4),s_DC__s_08012d24,
                   *(undefined4 *)(_DAT_08012d14 + (uint)*(byte *)*DAT_08012cd8 * 4));
      lv_label_set_text_fmt((lv_obj_t *)(*DAT_08012cf8),&DAT_08012ce0,
                   *(undefined4 *)(DAT_08012d2c + (uint)*(byte *)*DAT_08012cd8 * 4),DAT_08012d2c,
                   param_3);
      lv_label_set_text_fmt((lv_obj_t *)(DAT_08012cf8[1]),&DAT_08012ce0,
                   *(undefined4 *)(DAT_08012d30 + (uint)*(byte *)*DAT_08012cd8 * 4));
      lv_label_set_text((lv_obj_t *)(DAT_08012cf8[2]),&DAT_08012cfc);
      uVar1 = uint32_to_float32(*(undefined2 *)(DAT_08012d34 + 8));
      soft_float32_divide(uVar1,DAT_08012d38);
      uVar3 = float32_to_float64();
      lv_label_set_text_fmt((lv_obj_t *)(*DAT_08012d00),s__0_2fV_08012d3c,(int)uVar3,(int)((ulonglong)uVar3 >> 0x20));
      uVar1 = uint32_to_float32(*(undefined4 *)(DAT_08012d44 + 0x14));
      soft_float32_divide(uVar1,DAT_08012d38);
      uVar3 = float32_to_float64();
      lv_label_set_text_fmt((lv_obj_t *)(DAT_08012d00[1]),s__0_2fV_08012d3c,(int)uVar3,(int)((ulonglong)uVar3 >> 0x20));
      lv_label_set_text((lv_obj_t *)(DAT_08012d00[2]),&DAT_08012cfc);
    }
    else {
      if (*(char *)*DAT_08012cd8 == '\x02') {
        lv_label_set_text_fmt((lv_obj_t *)(*DAT_08012ce4),s_USB_C_PD__08012d07 + 1);
      }
      else {
        lv_label_set_text_fmt((lv_obj_t *)(*DAT_08012ce4),s_USB_C_PD__s_08012d17 + 1,
                     *(undefined4 *)(_DAT_08012d14 + (uint)*(byte *)*DAT_08012cd8 * 4));
      }
      refresh_usb_pd_contract_display();
    }
  }
  if (((*DAT_08012d48 == '\0') || (*DAT_08012d48 == '\x01')) &&
     ((*DAT_08012d34 != '\0' || (*DAT_08012d4c != '\0')))) {
    return_from_cell_monitor();
  }
  if ((*(char *)(DAT_08012d50 + 1) == -2) && (*DAT_08012d54 == '\0')) {
    return_from_cell_monitor();
    *DAT_08012d54 = '\x01';
  }
  if ((*(char *)(DAT_08012d50 + 1) != -2) && (*DAT_08012d54 == '\x01')) {
    *DAT_08012d54 = '\0';
  }
  return;
}

/* 0x08012D58 - Refresh the Cell Monitor layout with five charge/discharge cycle slots or the input supply readout. */
void refresh_cell_monitor_cycle_or_input_view(void)

{
  uint cycle_number;
  uint history_slot;
  uint charge_seconds;
  uint discharge_seconds;
  float measured_input_volts;
  float input_cutoff_volts;

  /* Page 0 shows capacity and page 1 shows time for Cycle-C-D or Cycle-D-C.
   * Settings +0x14 holds the cycle count. Blank unused rows through slot 5. */
  if (*cell_monitor_page_ptr_08013008 == '\0') {
    if ((*(char *)(primary_settings_addr_0801300c + 0xb) == '\x02') || (*(char *)(primary_settings_addr_0801300c + 0xb) == '\x03')) {
      lv_label_set_text((lv_obj_t *)(*cell_monitor_units_label_slot_08013014),text_cycle_capacity_units_08013010);
      for (cycle_number = 1; cycle_number < 6; cycle_number = cycle_number + 1 & 0xff) {
        if (*(byte *)(primary_settings_addr_0801300c + 0x14) < cycle_number) {
          lv_label_set_text((lv_obj_t *)(*(undefined4 *)(cycle_charge_label_slots_addr_0801301c + (cycle_number - 1) * 4)),text_cell_monitor_blank_space_08013038);
          lv_label_set_text((lv_obj_t *)(*(undefined4 *)(cycle_discharge_label_slots_addr_0801302c + (cycle_number - 1) * 4)),text_cell_monitor_blank_space_08013038);
        }
        else {
          lv_label_set_text_fmt((lv_obj_t *)(*(undefined4 *)(cycle_charge_label_slots_addr_0801301c + (cycle_number - 1) * 4)),fmt_cycle_charge_capacity_08013020,cycle_number,
                       *(undefined2 *)(cycle_charge_capacity_mah_addr_08013018 + (cycle_number - 1) * 2));
          lv_label_set_text_fmt((lv_obj_t *)(*(undefined4 *)(cycle_discharge_label_slots_addr_0801302c + (cycle_number - 1) * 4)),fmt_cycle_discharge_capacity_08013030,cycle_number,
                       *(undefined2 *)(cycle_discharge_capacity_mah_addr_08013028 + (cycle_number - 1) * 2));
        }
      }
    }
  }
  else if (*cell_monitor_page_ptr_08013008 == '\x01') {
    if ((*(char *)(primary_settings_addr_0801300c + 0xb) == '\x02') || (*(char *)(primary_settings_addr_0801300c + 0xb) == '\x03')) {
      lv_label_set_text((lv_obj_t *)(*cell_monitor_units_label_slot_08013014),text_cycle_time_units_0801303c);
      for (cycle_number = 1; cycle_number < 6; cycle_number = cycle_number + 1 & 0xff) {
        if (*(byte *)(primary_settings_addr_0801300c + 0x14) < cycle_number) {
          lv_label_set_text((lv_obj_t *)(*(undefined4 *)(cycle_charge_label_slots_addr_0801301c + (cycle_number - 1) * 4)),text_cell_monitor_blank_space_08013038);
          lv_label_set_text((lv_obj_t *)(*(undefined4 *)(cycle_discharge_label_slots_addr_0801302c + (cycle_number - 1) * 4)),text_cell_monitor_blank_space_08013038);
        }
        else {
          history_slot = cycle_number - 1;
          charge_seconds = cycle_charge_time_sec_08013044[history_slot];
          lv_label_set_text_fmt((lv_obj_t *)(*(undefined4 *)(cycle_charge_label_slots_addr_0801301c + history_slot * 4)),fmt_cycle_charge_time_08013047 + 1,
                                cycle_number,charge_seconds / 3600,(charge_seconds % 3600) / 60);
          discharge_seconds = cycle_discharge_time_sec_08013058[history_slot];
          lv_label_set_text_fmt((lv_obj_t *)(*(undefined4 *)(cycle_discharge_label_slots_addr_0801302c + history_slot * 4)),fmt_cycle_discharge_time_0801305b + 1,
                                cycle_number,discharge_seconds / 3600,(discharge_seconds % 3600) / 60);
        }
      }
    }
  }
  else {
    lv_label_set_text((lv_obj_t *)(*cell_monitor_units_label_slot_08013014),text_cell_monitor_blank_space_08013038);
    /* Input page. DC shows Voltage and Cut off. USB-C shows the negotiated
     * power, voltage and current via refresh_usb_pd_contract_display. */
    if (*usb_pd_source_active_ptr_0801306c == '\0') {
      lv_label_set_text_fmt((lv_obj_t *)(*cell_monitor_title_label_slot_08013080),fmt_cell_monitor_dc_input_title_08013094,
                   *(undefined4 *)(input_caption_table_08013084 + (uint)*(byte *)*ui_language_state_slot_08013070 * 4));
      lv_label_set_text_fmt((lv_obj_t *)(*cell_monitor_input_caption_slots_080130a0),fmt_cell_monitor_text_080130a4,
                   *(undefined4 *)(voltage_caption_table_0801309c + (uint)*(byte *)*ui_language_state_slot_08013070 * 4));
      lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_input_caption_slots_080130a0[1]),fmt_cell_monitor_text_080130a4,
                   *(undefined4 *)(cutoff_caption_table_080130a8 + (uint)*(byte *)*ui_language_state_slot_08013070 * 4));
      lv_label_set_text((lv_obj_t *)(cell_monitor_input_caption_slots_080130a0[2]),text_cell_monitor_blank_space_08013038);
      /* PA5/IN5 input measurement and the saved DC low-voltage cutoff. */
      measured_input_volts = *(ushort *)(input_status_addr_080130ac + 8) / 1000.0f;
      lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_input_value_slots_080130b4[0]),fmt_cell_monitor_voltage_080130b8,(double)measured_input_volts);
      input_cutoff_volts = *(uint *)(secondary_settings_addr_080130c0 + 0x14) / 1000.0f;
      lv_label_set_text_fmt((lv_obj_t *)(cell_monitor_input_value_slots_080130b4[1]),fmt_cell_monitor_voltage_080130b8,(double)input_cutoff_volts);
      lv_label_set_text((lv_obj_t *)(cell_monitor_input_value_slots_080130b4[2]),text_cell_monitor_blank_space_08013038);
    }
    else {
      if (*(char *)*ui_language_state_slot_08013070 == '\x02') {
        lv_label_set_text_fmt((lv_obj_t *)(*cell_monitor_title_label_slot_08013080),text_cell_monitor_usb_pd_title_08013073 + 1);
      }
      else {
        lv_label_set_text_fmt((lv_obj_t *)(*cell_monitor_title_label_slot_08013080),fmt_cell_monitor_usb_pd_title_08013087 + 1,
                     *(undefined4 *)(input_caption_table_08013084 + (uint)*(byte *)*ui_language_state_slot_08013070 * 4));
      }
      refresh_usb_pd_contract_display();
    }
    for (cycle_number = 0; cycle_number < 5; cycle_number = cycle_number + 1 & 0xff) {
      lv_label_set_text((lv_obj_t *)(*(undefined4 *)(cycle_charge_label_slots_addr_0801301c + cycle_number * 4)),text_cell_monitor_empty_080130c4);
      lv_label_set_text((lv_obj_t *)(*(undefined4 *)(cycle_discharge_label_slots_addr_0801302c + cycle_number * 4)),text_cell_monitor_empty_080130c4);
    }
  }
  /* Exit back to screen 1 on a qualifying input fault. Runtime +1 ==
   * 0xFE also requests exit once per error using the latch below. */
  if (((*input_transition_state_ptr_080130c8 == '\0') || (*input_transition_state_ptr_080130c8 == '\x01')) &&
     ((*input_status_addr_080130ac != '\0' || (*input_sense_state_ptr_080130cc != '\0')))) {
    return_from_cell_monitor();
  }
  if ((*(char *)(charger_runtime_addr_080130d0 + 1) == -2) && (*cell_monitor_error_exit_latched_ptr_080130d4 == '\0')) {
    return_from_cell_monitor();
    *cell_monitor_error_exit_latched_ptr_080130d4 = '\x01';
  }
  if ((*(char *)(charger_runtime_addr_080130d0 + 1) != -2) && (*cell_monitor_error_exit_latched_ptr_080130d4 == '\x01')) {
    *cell_monitor_error_exit_latched_ptr_080130d4 = '\0';
  }
  return;
}

/* 0x080130D8 - Refresh cell readings, Battery Meter title and V or mOhm header units. */
void refresh_battery_meter_screen(void)

{
  refresh_battery_meter_readouts();
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_08013134),&DAT_08013130,
               *(undefined4 *)(DAT_0801312c + (uint)*(byte *)*DAT_08013128 * 4));
  if (*battery_meter_resistance_view_ptr_08013138 == '\0') {
    lv_label_set_text((lv_obj_t *)(*DAT_08013140),text_battery_meter_volts_unit_0801313c);
  }
  else {
    lv_label_set_text((lv_obj_t *)(*DAT_08013140),text_battery_meter_milliohms_unit_08013144);
  }
  lv_obj_align((lv_obj_t *)(*DAT_08013140),(lv_obj_t *)(*DAT_08013148),8,0xfffffff6,0);
  return;
}

/* 0x0801314C - Update reference readings, selection colors and the status label on the existing Calibration screen. */
void refresh_voltage_calibration_screen(void)

{
  refresh_voltage_calibration_reference_readouts();
  refresh_voltage_calibration_selection_styles();
  lv_obj_align((lv_obj_t *)(*calibration_header_value_label_slot_0801327c),(lv_obj_t *)(*calibration_header_slot_08013278),8,0xfffffff6,0);
  if (((*previous_calibration_step_ptr_08013280 != *calibration_step_ptr_08013284) || (*previous_calibration_status_code_ptr_08013288 != *calibration_status_code_ptr_0801328c)) ||
     (*previous_calibration_mode_ptr_08013290 != *calibration_mode_ptr_08013294)) {
    /* Keep the branch order found in Thumb at 0x08013194. A stable
     * code 17 goes to the <C%02d> formatter, so it displays <C17>.
     * The nested FAIL comparison remains in the firmware. */
    if (*calibration_status_code_ptr_0801328c < 10) {
      if (*calibration_status_code_ptr_0801328c == 8) {
        *(short *)(calibration_status_style_addr_0801329c + 0x20) = (short)calibration_status_color_table_08013298[1];
        lv_obj_refresh_style((lv_obj_t *)(*calibration_status_label_slot_080132a0));
        lv_label_set_text((lv_obj_t *)(*calibration_status_label_slot_080132a0),text_calibration_success_080132af + 1);
        *calibration_edit_active_ptr_080132ac = 0;
      }
      else if (*calibration_status_code_ptr_0801328c == 0x11) {
        *(short *)(calibration_status_style_addr_0801329c + 0x20) = (short)calibration_status_color_table_08013298[2];
        lv_obj_refresh_style((lv_obj_t *)(*calibration_status_label_slot_080132a0));
        lv_label_set_text((lv_obj_t *)(*calibration_status_label_slot_080132a0),text_calibration_fail_080132bc);
        *calibration_edit_active_ptr_080132ac = 0;
      }
      else if (*calibration_mode_ptr_08013294 == '\0') {
        *(short *)(calibration_status_style_addr_0801329c + 0x20) = (short)calibration_status_color_table_08013298[3];
        lv_obj_refresh_style((lv_obj_t *)(*calibration_status_label_slot_080132a0));
        lv_label_set_text((lv_obj_t *)(*calibration_status_label_slot_080132a0),text_calibration_stop_080132c8);
      }
    }
    else {
      *(short *)(calibration_status_style_addr_0801329c + 0x20) = (short)*calibration_status_color_table_08013298;
      lv_obj_refresh_style((lv_obj_t *)(*calibration_status_label_slot_080132a0));
      lv_label_set_text_fmt((lv_obj_t *)(*calibration_status_label_slot_080132a0),s_<C_02d>_080132a4,*calibration_status_code_ptr_0801328c);
      lv_label_set_anim_speed((lv_obj_t *)(*calibration_status_label_slot_080132a0),0x32);
      *calibration_edit_active_ptr_080132ac = 0;
    }
    *previous_calibration_status_code_ptr_08013288 = *calibration_status_code_ptr_0801328c;
    *previous_calibration_mode_ptr_08013290 = *calibration_mode_ptr_08013294;
  }
  *previous_calibration_step_ptr_08013280 = *calibration_step_ptr_08013284;
  return;
}

/* 0x080134B8 - Refresh screen 9 in manual Debug mode. Highlight the selected output control in red. */
void update_output_debug_screen(void)

{
  float input_volts;
  float output_volts;
  float display_current_amps;
  uint fault_code;
  undefined2 selected_relay_color;
  undefined2 normal_setpoint_color;
  undefined2 selected_pwm_color;
  undefined2 normal_bo_color;
  undefined2 selected_setpoint_color;
  undefined2 normal_bu_color;
  undefined2 selected_bo_color;
  undefined2 normal_relay_color;
  undefined2 selected_bu_color;
  undefined4 off_on_text [2];

  off_on_text[0] = *debug_off_on_and_color_table_0801371c;
  off_on_text[1] = debug_off_on_and_color_table_0801371c[1];
  lv_label_set_text((lv_obj_t *)(*calibration_title_label_slot_08013728),text_output_debug_title_08013720);
  /* Calibrated ADC1 measurements. Vi is PA5/IN5, Vo is PA7/IN7.
   * Read Vi through the input-sense pointer to 0x200035D0. Vo is runtime +0x30.
   * C casts represent the ARM variadic double arguments recovered from Thumb.
   */
  output_volts = *(ushort *)(charger_runtime_addr_0801372c + 0x30) / 1000.0f;
  input_volts = **(ushort **)(input_sense_state_ptr_08013734 + 8) / 1000.0f;
  lv_label_set_text_fmt((lv_obj_t *)(output_debug_label_slots_08013738[0]),fmt_debug_input_and_output_voltage_0801373c,(double)input_volts,(double)output_volts);
  /* Co reads runtime +0x3A. The PA4/IN4 path selects the charge or discharge
   * current magnitude for the operating mode and normally smooths it for display.
   */
  display_current_amps = *(ushort *)(charger_runtime_addr_0801372c + 0x3a) / 1000.0f;
  lv_label_set_text_fmt((lv_obj_t *)(output_debug_label_slots_08013738[1]),fmt_debug_output_current_08013754,(double)display_current_amps);
  /* Bu and Bo are the manual CCR2 and CCR1 values in timer counts. They
   * correspond to the buck/boost controls in the voltage-ratio routine. The
   * display reads their software copies and the PWM/PB5 command flags. */
  lv_label_set_text_fmt((lv_obj_t *)(output_debug_label_slots_08013738[2]),fmt_debug_bu_compare_08013764,*debug_bu_ccr2_value_ptr_08013760);
  lv_label_set_text_fmt((lv_obj_t *)(output_debug_label_slots_08013738[3]),fmt_debug_bo_compare_08013770,*debug_bo_ccr1_value_ptr_0801376c);
  /* Set_Volt is the request passed to the voltage-ratio PWM seeding
   * routine when the operator edits it. Vo above is the measured output. */
  lv_label_set_text_fmt((lv_obj_t *)(output_debug_label_slots_08013738[4]),fmt_debug_voltage_setpoint_0801377b + 1,*debug_voltage_setpoint_mv_08013778);
  lv_label_set_text_fmt((lv_obj_t *)(output_debug_label_slots_08013738[5]),fmt_debug_pwm_enabled_08013790,off_on_text[*debug_pwm_enabled_flag_ptr_0801378c]);
  lv_label_set_text_fmt((lv_obj_t *)(output_debug_label_slots_08013738[6]),fmt_debug_relay_enabled_0801379f + 1,off_on_text[*debug_relay_enabled_flag_0801379c]);
  if ((*input_fault_code_ptr_080137ac == 0) && (*input_sense_state_ptr_08013734 == 0)) {
    lv_label_set_text((lv_obj_t *)(*calibration_status_label_slot_080137b8),text_debug_no_fault_08013750);
  }
  else {
    fault_code = (uint)*input_fault_code_ptr_080137ac;
    if (fault_code == 0) {
      fault_code = (uint)*input_sense_state_ptr_08013734;
    }
    lv_label_set_text((lv_obj_t *)(*calibration_status_label_slot_080137b8),
                 *(undefined4 *)
                  (localized_fault_message_table_080137b4 + (uint)*(byte *)*ui_language_state_slot_080137b0 * 0x60 + (fault_code - 1) * 4));
  }
  /* Highlight the selected control in red (RGB565 0xF800) and reset
   * the previous control to white. The keypad cycles through these five rows. */
  switch(*output_debug_selected_control_ptr_080137bc) {
  case 0: /* Bu / TIM1 CCR2 */
    selected_bu_color = (undefined2)debug_off_on_and_color_table_0801371c[2];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0x98) = selected_bu_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[2]));
    normal_relay_color = (undefined2)debug_off_on_and_color_table_0801371c[3];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0x188) = normal_relay_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[6]));
    break;
  case 1: /* Bo / TIM1 CCR1 */
    selected_bo_color = (undefined2)debug_off_on_and_color_table_0801371c[4];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0xd4) = selected_bo_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[3]));
    normal_bu_color = (undefined2)debug_off_on_and_color_table_0801371c[5];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0x98) = normal_bu_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[2]));
    break;
  case 2: /* Set_Volt / mV */
    selected_setpoint_color = (undefined2)debug_off_on_and_color_table_0801371c[6];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0x110) = selected_setpoint_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[4]));
    normal_bo_color = (undefined2)debug_off_on_and_color_table_0801371c[7];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0xd4) = normal_bo_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[3]));
    break;
  case 3: /* PWM_en / TIM1 channels */
    selected_pwm_color = (undefined2)debug_off_on_and_color_table_0801371c[8];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0x14c) = selected_pwm_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[5]));
    normal_setpoint_color = (undefined2)debug_off_on_and_color_table_0801371c[9];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0x110) = normal_setpoint_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[4]));
    lv_obj_align((lv_obj_t *)(output_debug_label_slots_08013738[6]),(lv_obj_t *)(output_debug_label_slots_08013738[5]),0x13,5,0);
    break;
  case 4: /* Rel_en / PB5 output enable */
    selected_relay_color = (undefined2)debug_off_on_and_color_table_0801371c[10];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0x188) = selected_relay_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[6]));
    *(short *)(output_debug_style_array_addr_080137c0 + 0x14c) = (short)debug_off_on_and_color_table_0801371c[0xb];
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[5]));
    lv_obj_align((lv_obj_t *)(output_debug_label_slots_08013738[6]),(lv_obj_t *)(output_debug_label_slots_08013738[5]),0x13,5,0);
  }
  return;
}

void clear_main_charger_screen(void)

{
  *main_dashboard_dc_view_latched_ptr_08013810 = 0;
  if (*DAT_08013814 != 0) {
    lv_task_del(*DAT_08013814);
    *DAT_08013814 = 0;
  }
  lv_obj_clean((lv_obj_t *)(*DAT_08013818));
  return;
}

void clear_calibrate_screen(void)

{
  lv_task_del(*DAT_08013830);
  lv_obj_clean((lv_obj_t *)(*DAT_08013834));
  return;
}

void clear_cell_monitor_screen(void)

{
  lv_task_del(*DAT_0801384c);
  lv_obj_clean((lv_obj_t *)(*DAT_08013850));
  return;
}

void clear_charge_setting_screen(void)

{
  lv_obj_clean((lv_obj_t *)(*DAT_08013860));
  return;
}

/* 0x08013864 - Delete the children of the System Setting screen container. */
void clear_system_settings_menu_screen(void)

{
  lv_obj_clean((lv_obj_t *)(*system_settings_screen_slot_08013870));
  return;
}

void clear_task_parameters_screen(void)

{
  lv_obj_clean((lv_obj_t *)(*DAT_08013880));
  return;
}

void clear_system_settings_preference_screen(void)

{
  lv_obj_clean((lv_obj_t *)(*DAT_08013890));
  return;
}

/* 0x080138B0 - Remove the Battery Meter update task and widgets. */
void clear_battery_meter_screen(void)

{
  lv_task_del(*DAT_080138c4);
  lv_obj_clean((lv_obj_t *)(*DAT_080138c8));
  return;
}

void clear_system_info_screen(void)

{
  lv_obj_clean((lv_obj_t *)(*DAT_080138d8));
  return;
}

/* 0x080138DC - Delete the Factory Settings screen widgets. */
void clear_factory_settings_screen(void)

{
  lv_obj_clean((lv_obj_t *)(*DAT_080138e8));
  return;
}

/* 0x080138EC - Delete the System Upgrade screen widgets. */
void clear_system_upgrade_screen(void)

{
  lv_obj_clean((lv_obj_t *)(*system_upgrade_screen_slot_080138f8));
  return;
}

void clear_voltage_calibration_screen(void)

{
  lv_task_del(*DAT_08013910);
  lv_obj_clean((lv_obj_t *)(*DAT_08013914));
  return;
}

void clear_regulatory_screen(void)

{
  lv_obj_clean((lv_obj_t *)(*DAT_08013924));
  return;
}

void clear_dc_input_source_screen(void)

{
  uint uVar1;

  if (((*DAT_080139b8 == '\x01') || (*DAT_080139b8 == '\x17')) && (*DAT_080139bc == '\0')) {
    *DAT_080139b8 = '\0';
  }
  for (uVar1 = 0; uVar1 < 4; uVar1 = uVar1 + 1 & 0xff) {
    if (*(int *)(DAT_080139c0 + uVar1 * 4) != 0) {
      lv_obj_set_event_cb((lv_obj_t *)(*(undefined4 *)(DAT_080139c0 + uVar1 * 4)),0);
      lv_obj_del((lv_obj_t *)(*(undefined4 *)(DAT_080139c0 + uVar1 * 4)));
      *(undefined4 *)(DAT_080139c0 + uVar1 * 4) = 0;
    }
  }
  lv_obj_set_event_cb((lv_obj_t *)(*DAT_080139c4),0);
  lv_obj_del((lv_obj_t *)(*DAT_080139c4));
  *DAT_080139c4 = 0;
  if (*DAT_080139c8 != 0) {
    lv_obj_set_event_cb((lv_obj_t *)(*DAT_080139c8),0);
    lv_obj_del((lv_obj_t *)(*DAT_080139c8));
    *DAT_080139c8 = 0;
  }
  lv_obj_clean((lv_obj_t *)(*DAT_080139cc));
  return;
}

/* 0x08013BBC - Build the startup safety warning over the main screen. */
lv_obj_t *build_startup_warning_overlay(lv_obj_t *parent)

{
  int iVar1;
  lv_obj_t *overlay;
  lv_obj_t *notice_panel;
  lv_obj_t *warning_icon_label;
  lv_obj_t *warning_title_label;
  lv_obj_t *supervision_warning_label;
  lv_obj_t *lipo_notice_label;
  lv_obj_t *notice_divider;
  undefined2 local_3c;
  undefined2 icon_rgb565;
  undefined2 local_34;
  undefined2 local_30;
  undefined2 local_2c;
  undefined2 local_28;

  overlay = lv_obj_create(parent,0);
  lv_style_copy(DAT_08013e28,DAT_08013e24);
  local_28 = (undefined2)*DAT_08013e2c;
  *(undefined2 *)(DAT_08013e28 + 2) = local_28;
  local_2c = (undefined2)DAT_08013e2c[1];
  *(undefined2 *)(DAT_08013e28 + 4) = local_2c;
  lv_obj_set_size(overlay,0xa0,0x80);
  lv_obj_set_style(overlay,DAT_08013e28);
  lv_obj_align(overlay,parent,1,0,0);
  notice_panel = lv_obj_create(overlay,0);
  lv_style_copy(DAT_08013e30,DAT_08013e28);
  local_30 = (undefined2)DAT_08013e2c[2];
  *(undefined2 *)(DAT_08013e30 + 2) = local_30;
  local_34 = (undefined2)DAT_08013e2c[3];
  *(undefined2 *)(DAT_08013e30 + 4) = local_34;
  lv_obj_set_size(notice_panel,0xa0,0x3a);
  lv_obj_set_style(notice_panel,DAT_08013e30);
  lv_obj_align(notice_panel,overlay,1,0,0x46);
  warning_icon_label = lv_label_create(overlay,0);
  warning_title_label = lv_label_create(overlay,0);
  supervision_warning_label = lv_label_create(overlay,0);
  lipo_notice_label = lv_label_create(notice_panel,0);
  notice_divider = lv_obj_create(notice_panel,0);
  /* LVGL draws U+E611 as a single glyph in the custom icon font.
   * The 35x31, 2-bpp bitmap is at 0x08051BDF in flash.
   * Glyph descriptor 135 is at 0x08052228. The label style supplies the color.
   */
  lv_style_copy(warning_icon_style_addr_08013e38,DAT_08013e34);
  *(undefined4 *)(warning_icon_style_addr_08013e38 + 0x24) = warning_icon_font_ptr_08013e3c;
  icon_rgb565 = (undefined2)DAT_08013e2c[4];
  *(undefined2 *)(warning_icon_style_addr_08013e38 + 0x20) = icon_rgb565;
  lv_label_set_align(warning_icon_label,0);
  lv_obj_set_style_wrapper_13(warning_icon_label,0,warning_icon_style_addr_08013e38);
  lv_label_set_text(warning_icon_label,&warning_icon_utf8_08013e40);
  lv_obj_align(warning_icon_label,overlay,1,5,0xf);
  lv_style_copy(DAT_08013e44,DAT_08013e34);
  *(undefined4 *)(DAT_08013e44 + 0x24) = _DAT_08013e48;
  iVar1 = DAT_08013e44;
  local_3c = (undefined2)DAT_08013e2c[5];
  *(undefined2 *)(DAT_08013e44 + 0x20) = local_3c;
  lv_obj_set_style_wrapper_13(warning_title_label,0,iVar1);
  lv_label_set_text(warning_title_label,s_WARNING__08013e4b + 1);
  lv_obj_align(warning_title_label,warning_icon_label,0x12,10,0xfffffff1);
  lv_style_copy(DAT_08013e58,DAT_08013e34);
  *(undefined4 *)(DAT_08013e58 + 0x24) = _DAT_08013e5c;
  iVar1 = DAT_08013e58;
  *(undefined2 *)(DAT_08013e58 + 0x20) = 0;
  *(undefined2 *)(iVar1 + 0x2a) = 0xfffc;
  lv_label_set_long_mode(supervision_warning_label,0);
  lv_label_set_align(supervision_warning_label,0);
  lv_obj_set_style_wrapper_13(supervision_warning_label,0,DAT_08013e58);
  lv_label_set_text(supervision_warning_label,str_never_use_the_charger_unsupervised_08013e5f + 1);
  lv_obj_align(supervision_warning_label,warning_title_label,0xc,0xfffffffb,0xfffffffc);
  lv_style_copy(DAT_08013e8c,DAT_08013e88);
  *(undefined2 *)(DAT_08013e8c + 2) = 0;
  *(undefined2 *)(DAT_08013e8c + 4) = 0;
  lv_obj_set_size(notice_divider,0xa0,2);
  lv_obj_set_style(notice_divider,DAT_08013e8c);
  lv_obj_align(notice_divider,notice_panel,1,0,0);
  lv_style_copy(DAT_08013e90,DAT_08013e34);
  *(undefined4 *)(DAT_08013e90 + 0x24) = DAT_08013e94;
  iVar1 = DAT_08013e90;
  *(undefined2 *)(DAT_08013e90 + 0x20) = 0;
  *(undefined2 *)(iVar1 + 0x28) = 0;
  *(undefined2 *)(iVar1 + 0x2a) = 0xfffd;
  lv_label_set_long_mode(lipo_notice_label,1);
  lv_obj_set_size(lipo_notice_label,0x96,0);
  lv_label_set_align(lipo_notice_label,0);
  lv_obj_set_style_wrapper_13(lipo_notice_label,0,DAT_08013e90);
  lv_label_set_text(lipo_notice_label,lipo_safety_notice_text_ptr_08013e98);
  lv_obj_align(lipo_notice_label,notice_divider,0xd,0,0);
  return overlay;
}

/* 0x08019528 - Build the value next to "Battery Cell:" using "%dS(%d.%dV)".
 * Settings +3 holds the working series cell count. With no balance connector,
 * load the remembered count from settings +4 + chemistry_index.
 * PB (chemistry 6) uses 3S = 6.0 V, 6S = 12.0 V, 12S = 24.0 V nominal.
 * An unsupported PB count is replaced with 6S in the working setting.
 * The factory per-chemistry defaults at 0x08040854 also store 6S for PB (+0x0a).
 * Other chemistries multiply the series count by their nominal cell voltage.
 */
void build_battery_cell_value_label(lv_obj_t *menu_panel)

{
  lv_obj_t *value_label;
  uint chemistry_index;
  uint nominal_pack_mv;

  chemistry_index = (uint)*(byte *)(battery_task_settings_addr_08019624 + 2);
  if (6 < chemistry_index) {
    chemistry_index = 0;
  }
  value_label = lv_label_create(menu_panel,0);
  *battery_cell_value_label_slot_08019628 = value_label;
  lv_obj_set_style_wrapper_4((lv_obj_t *)(*battery_cell_value_label_slot_08019628),0,battery_cell_value_style_addr_0801962c);
  if (*(char *)(charger_runtime_addr_08019630 + 0x4a) == '\0') {
    *(undefined1 *)(battery_task_settings_addr_08019624 + 3) = *(undefined1 *)(battery_task_settings_addr_08019624 + 4 + chemistry_index);
  }
  if ((chemistry_index < 4) && (6 < *(byte *)(battery_task_settings_addr_08019624 + 3))) {
    *(undefined1 *)(battery_task_settings_addr_08019624 + 3) = 4;
  }
  else if ((chemistry_index < 6) && (0x10 < *(byte *)(battery_task_settings_addr_08019624 + 3))) {
    *(undefined1 *)(battery_task_settings_addr_08019624 + 3) = 4;
  }
  if (chemistry_index == 6) { /* PB, lead-acid */
    if (*(char *)(battery_task_settings_addr_08019624 + 3) == '\x03') {
      nominal_pack_mv = 6000;
    }
    else if (*(char *)(battery_task_settings_addr_08019624 + 3) == '\x06') {
      nominal_pack_mv = 12000;
    }
    else if (*(char *)(battery_task_settings_addr_08019624 + 3) == '\f') {
      nominal_pack_mv = 24000;
    }
    else {
      *(undefined1 *)(battery_task_settings_addr_08019624 + 3) = 6;
      nominal_pack_mv = 12000;
    }
  }
  else {
    nominal_pack_mv = (uint)(ushort)(*(short *)(nominal_cell_mv_table_addr_08019634 + chemistry_index * 2) *
                          (ushort)*(byte *)(battery_task_settings_addr_08019624 + 3));
  }
  lv_label_set_text_fmt((lv_obj_t *)(*battery_cell_value_label_slot_08019628),format_battery_cell_value_08019638,*(undefined1 *)(battery_task_settings_addr_08019624 + 3),nominal_pack_mv / 1000,
               (nominal_pack_mv % 1000) / 100);
  lv_obj_align((lv_obj_t *)(*battery_cell_value_label_slot_08019628),(lv_obj_t *)(*(undefined4 *)(charge_setting_menu_row_slots_addr_08019644 + 4)),8,0xfffffffb,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*battery_cell_value_label_slot_08019628),1);
  return;
}

/* 0x08019648 - Attach the value label to the Condition row, then load and format its preset. Manual pp. 14, 18 and 21. */
void build_condition_value_label(lv_obj_t *menu_panel)

{
  lv_obj_t *condition_value_label;

  is_battery_discharge_task_selected();
  condition_value_label = lv_label_create(menu_panel,0);
  *condition_value_label_slot_08019694 = condition_value_label;
  lv_obj_set_style_wrapper_4((lv_obj_t *)(*condition_value_label_slot_08019694),0,DAT_08019698);
  load_condition_preset_and_update_label(1);
  lv_obj_align((lv_obj_t *)(*condition_value_label_slot_08019694),(lv_obj_t *)(*(undefined4 *)(DAT_0801969c + 0xc)),8,0xfffffff6,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*condition_value_label_slot_08019694),1);
  return;
}

/* 0x080196A0 - Create and seed the calibration diagnostics labels. */
undefined8 update_calibdiag_screen(lv_obj_t *diagnostic_panel,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  undefined4 *label_slots;
  lv_obj_t *input_output_label;
  lv_obj_t *new_label;
  uint style_index;
  uint cell_4_mv;
  uint diagnostic_row;

  for (style_index = 2; style_index < 7; style_index = style_index + 1 & 0xff) {
    lv_style_copy(calibdiag_row_styles_addr_08019854 + style_index * 0x3c,calibdiag_base_label_style_08019858);
  }
  input_output_label = lv_label_create(diagnostic_panel,0);
  label_slots = calibdiag_label_slots_0801985c;
  /* Vi and Vo are input and output voltage in mV. */
  *calibdiag_label_slots_0801985c = input_output_label;
  lv_obj_set_style_wrapper_2((lv_obj_t *)(*label_slots),0,calibdiag_base_label_style_08019858);
  lv_label_set_text_fmt((lv_obj_t *)(*calibdiag_label_slots_0801985c),s_Vi__05dmV_Vo__05dmV_08019868,**(undefined2 **)(input_sense_state_addr_08019864 + 8),
               *(undefined2 *)(charge_measurements_addr_08019860 + 0x30),diagnostic_panel,param_2,param_3,param_4);
  lv_label_set_align((lv_obj_t *)(*calibdiag_label_slots_0801985c),0);
  lv_obj_align((lv_obj_t *)(*calibdiag_label_slots_0801985c),diagnostic_panel,1,2,0);
  new_label = lv_label_create(diagnostic_panel,0);
  label_slots = calibdiag_label_slots_0801985c;
  /* Six numbered cell readings in mV, two per line. */
  calibdiag_label_slots_0801985c[1] = new_label;
  lv_obj_set_style_wrapper_2((lv_obj_t *)(label_slots[1]),0,calibdiag_base_label_style_08019858);
  lv_label_set_align((lv_obj_t *)(calibdiag_label_slots_0801985c[1]),0);
  cell_4_mv = (uint)*(ushort *)(charge_measurements_addr_08019860 + 0xe);
  lv_label_set_text_fmt((lv_obj_t *)(calibdiag_label_slots_0801985c[1]),s_1__04dmV_2__04dmV_3__04dmV_4__04_08019880,
               *(undefined2 *)(charge_measurements_addr_08019860 + 8),*(undefined2 *)(charge_measurements_addr_08019860 + 10),
               *(undefined2 *)(charge_measurements_addr_08019860 + 0xc),cell_4_mv,*(undefined2 *)(charge_measurements_addr_08019860 + 0x10),
               *(undefined2 *)(charge_measurements_addr_08019860 + 0x12));
  lv_obj_align((lv_obj_t *)(calibdiag_label_slots_0801985c[1]),(lv_obj_t *)(*calibdiag_label_slots_0801985c),0xc,0,0);
  lv_obj_set_auto_realign((lv_obj_t *)(calibdiag_label_slots_0801985c[1]),1);
  new_label = lv_label_create(diagnostic_panel,(lv_obj_t *)(calibdiag_label_slots_0801985c[1]));
  label_slots = calibdiag_label_slots_0801985c;
  /* Co and midC are current fields in mA. Setup seeds both from state +0x34. */
  calibdiag_label_slots_0801985c[2] = new_label;
  lv_obj_set_style_wrapper_2((lv_obj_t *)(label_slots[2]),0,calibdiag_row_styles_addr_08019854 + 0x78);
  lv_label_set_text_fmt((lv_obj_t *)(calibdiag_label_slots_0801985c[2]),s_Co__dmA_midC__dmA_080198b8,*(undefined2 *)(charge_measurements_addr_08019860 + 0x34),
               *(undefined2 *)(charge_measurements_addr_08019860 + 0x34));
  lv_label_set_align((lv_obj_t *)(calibdiag_label_slots_0801985c[2]),0);
  lv_obj_align((lv_obj_t *)(calibdiag_label_slots_0801985c[2]),(lv_obj_t *)(calibdiag_label_slots_0801985c[1]),0xc,0,0);
  /* Blank slots 3-5. The manual PWM diagnostic view uses them for Bo, Set Volt and PWM en. */
  for (diagnostic_row = 3; diagnostic_row < 6; diagnostic_row = diagnostic_row + 1 & 0xff) {
    new_label = lv_label_create(diagnostic_panel,(lv_obj_t *)(calibdiag_label_slots_0801985c[1]));
    calibdiag_label_slots_0801985c[diagnostic_row] = new_label;
    lv_obj_set_style_wrapper_2((lv_obj_t *)(calibdiag_label_slots_0801985c[diagnostic_row]),0,calibdiag_row_styles_addr_08019854 + diagnostic_row * 0x3c);
    lv_label_set_text((lv_obj_t *)(calibdiag_label_slots_0801985c[diagnostic_row]),&calibdiag_blank_text_080198cc);
    lv_label_set_align((lv_obj_t *)(calibdiag_label_slots_0801985c[diagnostic_row]),0);
    lv_obj_align((lv_obj_t *)(calibdiag_label_slots_0801985c[diagnostic_row]),(lv_obj_t *)(calibdiag_label_slots_0801985c[diagnostic_row - 1]),0xc,0,0);
  }
  new_label = lv_label_create(diagnostic_panel,(lv_obj_t *)(calibdiag_label_slots_0801985c[1]));
  label_slots = calibdiag_label_slots_0801985c;
  /* Blank final slot. The manual PWM diagnostic view uses it for Rel en. */
  calibdiag_label_slots_0801985c[6] = new_label;
  lv_obj_set_style_wrapper_2((lv_obj_t *)(label_slots[6]),0,calibdiag_last_label_style_080198d0);
  lv_label_set_text((lv_obj_t *)(calibdiag_label_slots_0801985c[6]),&calibdiag_blank_text_080198cc);
  lv_label_set_align((lv_obj_t *)(calibdiag_label_slots_0801985c[6]),0);
  lv_obj_align((lv_obj_t *)(calibdiag_label_slots_0801985c[6]),(lv_obj_t *)(calibdiag_label_slots_0801985c[5]),0x13,5);
  return CONCAT44(cell_4_mv,0);
}

/* 0x080198D4 - Show the configured Charge Current for the selected chemistry.
 * Settings +0x1e is a per-chemistry array in mA. A value above 10000 is reset to 5000.
 * Format whole amps and the tenths digit with "%d.%dA", truncating finer precision. */
void build_charge_current_value_label(lv_obj_t *menu_panel,lv_obj_t *charge_current_row)

{
  lv_obj_t *value_label;
  uint chemistry_index;

  chemistry_index = (uint)*(byte *)(battery_task_settings_addr_08019968 + 2);
  if (6 < chemistry_index) {
    chemistry_index = 0;
  }
  value_label = lv_label_create(menu_panel,(lv_obj_t *)(*battery_type_value_label_slot_0801996c));
  *charge_current_value_label_slot_08019970 = value_label;
  if (10000 < *(ushort *)(battery_task_settings_addr_08019968 + 0x1e + chemistry_index * 2)) {
    *(undefined2 *)(battery_task_settings_addr_08019968 + 0x1e + chemistry_index * 2) = 5000;
  }
  lv_label_set_text_fmt((lv_obj_t *)(*charge_current_value_label_slot_08019970),format_charge_current_amps_08019974,*(ushort *)(battery_task_settings_addr_08019968 + 0x1e + chemistry_index * 2) / 1000,
               ((uint)*(ushort *)(battery_task_settings_addr_08019968 + 0x1e + chemistry_index * 2) % 1000) / 100);
  lv_obj_align((lv_obj_t *)(*charge_current_value_label_slot_08019970),charge_current_row,8,0xfffffff6,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*charge_current_value_label_slot_08019970),1);
  return;
}

/* 0x0801997C - Show the configured Discharge Current for the selected chemistry.
 * Settings +0x2c is a per-chemistry array in mA. Values above 2000 are clamped to 2000.
 * Format whole amps and the tenths digit with "%d.%dA", truncating finer precision. */
void build_discharge_current_value_label(lv_obj_t *menu_panel,lv_obj_t *discharge_current_row)

{
  lv_obj_t *value_label;
  uint chemistry_index;

  chemistry_index = (uint)*(byte *)(battery_task_settings_addr_08019a0c + 2);
  value_label = lv_label_create(menu_panel,(lv_obj_t *)(*battery_type_value_label_slot_08019a10));
  *discharge_current_value_label_slot_08019a14 = value_label;
  if (2000 < *(ushort *)(battery_task_settings_addr_08019a0c + 0x2c + chemistry_index * 2)) {
    *(undefined2 *)(battery_task_settings_addr_08019a0c + 0x2c + chemistry_index * 2) = 2000;
  }
  lv_label_set_text_fmt((lv_obj_t *)(*discharge_current_value_label_slot_08019a14),format_discharge_current_amps_08019a18,*(ushort *)(battery_task_settings_addr_08019a0c + 0x2c + chemistry_index * 2) / 1000,
               ((uint)*(ushort *)(battery_task_settings_addr_08019a0c + 0x2c + chemistry_index * 2) % 1000) / 100);
  lv_obj_align((lv_obj_t *)(*discharge_current_value_label_slot_08019a14),discharge_current_row,8,0xfffffff6,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*discharge_current_value_label_slot_08019a14),1);
  return;
}

/* 0x08019A20 - Show the localized value alongside the "Task:" row in Charge Setting.
 * Settings +0x0b receives the saved mode from +0x0c[chemistry]. The selected language
 * table has five pointer slots per chemistry. "%s" displays the chosen string.
 * English lithium row: Balance CHG, Charge, Storage, Discharge, Parallel.
 * English NiMH/NiCd row: Charge, Re-Peak, Cycle_C_D, Cycle_D_C, Discharge.
 * English lead-acid row: Normal, AGM Charge, Cold Charge, Discharge, NULL. */
void build_task_mode_value_label(lv_obj_t *menu_panel)

{
  lv_obj_t *value_label;
  uint chemistry_index;

  chemistry_index = (uint)*(byte *)(battery_task_settings_addr_08019a9c + 2);
  if (6 < chemistry_index) {
    chemistry_index = 0;
  }
  value_label = lv_label_create(menu_panel,(lv_obj_t *)(*battery_type_value_label_slot_08019aa0));
  *task_mode_value_label_slot_08019aa4 = value_label;
  lv_obj_set_style_wrapper_4((lv_obj_t *)(*task_mode_value_label_slot_08019aa4),0,task_mode_value_style_addr_08019aa8);
  *(undefined1 *)(battery_task_settings_addr_08019a9c + 0xb) = *(undefined1 *)(battery_task_settings_addr_08019a9c + 0xc + chemistry_index);
  select_localized_task_mode_table();
  lv_label_set_text_fmt((lv_obj_t *)(*task_mode_value_label_slot_08019aa4),format_task_mode_name_08019ab0,
               *(undefined4 *)
                (*localized_task_mode_table_slot_08019aac + (uint)*(byte *)(battery_task_settings_addr_08019a9c + 2) * 0x14 +
                (uint)*(byte *)(battery_task_settings_addr_08019a9c + 0xb) * 4));
  lv_obj_align((lv_obj_t *)(*task_mode_value_label_slot_08019aa4),(lv_obj_t *)(*(undefined4 *)(charge_setting_menu_row_slots_addr_08019ab4 + 8)),8,0xfffffff6,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*task_mode_value_label_slot_08019aa4),1);
  return;
}

/* 0x08019AB8 - Add the bottom-center "< Stop >" status label to the Calibrate diagnostics screen.
 * refresh_calibration_measurements later updates this label as calibration progresses. */
void build_calibrate_status_label(lv_obj_t *calibration_panel)

{
  lv_obj_t *new_label;

  lv_style_copy(calibrate_status_style_addr_08019b34,calibrate_title_style_addr_08019b30);
  *(undefined4 *)(calibrate_status_style_addr_08019b34 + 0x24) = calibrate_status_font_ptr_08019b38;
  *(short *)(calibrate_status_style_addr_08019b34 + 0x20) = (short)*calibrate_status_initial_color_ptr_08019b3c;
  new_label = lv_label_create(calibration_panel,0);
  *calibrate_status_label_slot_08019b40 = new_label;
  lv_obj_set_style_wrapper_2((lv_obj_t *)(*calibrate_status_label_slot_08019b40),0,calibrate_status_style_addr_08019b34);
  lv_label_set_long_mode((lv_obj_t *)(*calibrate_status_label_slot_08019b40),4);
  lv_obj_set_size((lv_obj_t *)(*calibrate_status_label_slot_08019b40),0x8c,0x12);
  lv_label_set_align((lv_obj_t *)(*calibrate_status_label_slot_08019b40),1);
  lv_label_set_text((lv_obj_t *)(*calibrate_status_label_slot_08019b40),text_calibrate_stop_08019b44);
  lv_obj_align((lv_obj_t *)(*calibrate_status_label_slot_08019b40),calibration_panel,5,0,0);
  return;
}

/* 0x08019B50 - Build three labels for the voltage Calibration screen footer.
 * Left: U+E6BA curved back arrow. Center: "< Stop >" status. Right: U+EC61 circled play triangle.
 * Both icons are bitmaps in the font at 0x20001AF8, inherited from the title style.
 * The keypad handler exits when Back is selected or starts calibration on Play. */
void build_voltage_calibration_footer(lv_obj_t *calibration_panel)

{
  lv_obj_t *new_label;

  lv_style_copy(voltage_calibration_status_style_addr_08019c44,voltage_calibration_title_style_addr_08019c40);
  *(undefined4 *)(voltage_calibration_status_style_addr_08019c44 + 0x24) = voltage_calibration_font_ptr_08019c48;
  *(short *)(voltage_calibration_status_style_addr_08019c44 + 0x20) = (short)*voltage_calibration_status_initial_color_ptr_08019c4c;
  new_label = lv_label_create(calibration_panel,0);
  *voltage_calibration_status_label_slot_08019c50 = new_label;
  lv_obj_set_style_wrapper_12((lv_obj_t *)(*voltage_calibration_status_label_slot_08019c50),0,voltage_calibration_status_style_addr_08019c44);
  lv_label_set_long_mode((lv_obj_t *)(*voltage_calibration_status_label_slot_08019c50),4);
  lv_obj_set_size((lv_obj_t *)(*voltage_calibration_status_label_slot_08019c50),100,0x14);
  lv_label_set_align((lv_obj_t *)(*voltage_calibration_status_label_slot_08019c50),1);
  lv_label_set_text((lv_obj_t *)(*voltage_calibration_status_label_slot_08019c50),text_voltage_calibration_stop_08019c54);
  lv_obj_align((lv_obj_t *)(*voltage_calibration_status_label_slot_08019c50),calibration_panel,5,0,0);
  lv_style_copy(voltage_calibration_play_style_addr_08019c60,voltage_calibration_title_style_addr_08019c40);
  new_label = lv_label_create(calibration_panel,0);
  *voltage_calibration_play_label_slot_08019c64 = new_label;
  lv_obj_set_style_wrapper_12((lv_obj_t *)(*voltage_calibration_play_label_slot_08019c64),0,voltage_calibration_play_style_addr_08019c60);
  lv_label_set_text((lv_obj_t *)(*voltage_calibration_play_label_slot_08019c64),text_voltage_calibration_play_icon_08019c68);
  lv_obj_align((lv_obj_t *)(*voltage_calibration_play_label_slot_08019c64),calibration_panel,6,0xfffffffb,0);
  lv_style_copy(voltage_calibration_back_style_addr_08019c6c,voltage_calibration_title_style_addr_08019c40);
  new_label = lv_label_create(calibration_panel,0);
  *voltage_calibration_back_label_slot_08019c70 = new_label;
  lv_obj_set_style_wrapper_12((lv_obj_t *)(*voltage_calibration_back_label_slot_08019c70),0,voltage_calibration_back_style_addr_08019c6c);
  lv_label_set_text((lv_obj_t *)(*voltage_calibration_back_label_slot_08019c70),text_voltage_calibration_back_icon_08019c74);
  lv_obj_align((lv_obj_t *)(*voltage_calibration_back_label_slot_08019c70),calibration_panel,4,5,0);
  return;
}

/* 0x08019C78 - Fill the Battery Type row from the chemistry name table. Manual pp. 13, 17 and 20. */
void build_battery_type_value_label(lv_obj_t *menu_panel,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  lv_obj_t *value_label;

  value_label = lv_label_create(menu_panel,0,param_3,param_4,param_4);
  *battery_type_value_label_slot_08019cd8 = value_label;
  lv_obj_set_style_wrapper_4((lv_obj_t *)(*battery_type_value_label_slot_08019cd8),0,DAT_08019cdc);
  if (6 < *(byte *)(DAT_08019ce0 + 2)) {
    *(undefined1 *)(DAT_08019ce0 + 2) = 0;
  }
  lv_label_set_text_fmt((lv_obj_t *)(*battery_type_value_label_slot_08019cd8),format_battery_type_value_08019ce8,
               *(undefined4 *)(battery_chemistry_name_table_addr_08019ce4 + (uint)*(byte *)(DAT_08019ce0 + 2) * 4));
  lv_obj_align((lv_obj_t *)(*battery_type_value_label_slot_08019cd8),(lv_obj_t *)(*DAT_08019cec),8,0xfffffff6,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*battery_type_value_label_slot_08019cd8),1);
  return;
}

undefined1 get_dashboard_output_direction(void)

{
  undefined1 uVar1;

  uVar1 = *(undefined1 *)(DAT_0801a44c + 4);
  if (((*(byte *)(DAT_0801a448 + 2) < 4) && (*(char *)(DAT_0801a448 + 0xb) == '\x02')) &&
     (0xa9 < *(byte *)(DAT_0801a44c + 1))) {
    if (*DAT_0801a450 == '\x01') {
      uVar1 = 2;
    }
    else if (*DAT_0801a450 == '\x02') {
      uVar1 = 1;
    }
  }
  return uVar1;
}

/* 0x0801AB24 - Build the Charge Setting list and its value labels. Task mode selects which current rows appear. */
void build_charge_setting_menu(lv_obj_t *param_1)

{
  undefined4 *puVar1;
  undefined1 uVar2;
  lv_obj_t *uVar3;
  uint uVar4;

  init_shared_menu_list_styles(DAT_0801aef8);
  uVar3 = lv_list_create(param_1,0);
  *DAT_0801aefc = uVar3;
  lv_obj_set_size((lv_obj_t *)(*DAT_0801aefc),0xa0,100);
  lv_obj_align((lv_obj_t *)(*DAT_0801aefc),param_1,1,0,0);
  lv_list_set_style((lv_obj_t *)(*DAT_0801aefc),0,DAT_0801af00);
  lv_list_set_style((lv_obj_t *)(*DAT_0801aefc),1,DAT_0801af04);
  lv_list_set_style((lv_obj_t *)(*DAT_0801aefc),4,DAT_0801af08);
  lv_list_set_style((lv_obj_t *)(*DAT_0801aefc),5,DAT_0801af0c);
  for (uVar4 = 0; uVar4 < 0xb; uVar4 = uVar4 + 1 & 0xff) {
    DAT_0801af10[uVar4] = 0;
    if ((uVar4 < 4) || (uVar4 == 9)) {
      *(undefined1 *)(DAT_0801af14 + uVar4) = 1;
    }
    else {
      *(undefined1 *)(DAT_0801af14 + uVar4) = 0;
    }
  }
  uVar3 = lv_list_add_btn((lv_obj_t *)(*DAT_0801aefc),0,
                       *(undefined4 *)(DAT_0801af1c + (uint)*(byte *)*DAT_0801af18 * 4));
  puVar1 = DAT_0801af10;
  *DAT_0801af10 = uVar3;
  uVar3 = lv_list_get_btn_label((lv_obj_t *)(*puVar1));
  lv_label_set_long_mode(uVar3,5);
  uVar3 = lv_list_add_btn((lv_obj_t *)(*DAT_0801aefc),0,
                       *(undefined4 *)(DAT_0801af20 + (uint)*(byte *)*DAT_0801af18 * 4));
  DAT_0801af10[1] = uVar3;
  uVar3 = lv_list_add_btn((lv_obj_t *)(*DAT_0801aefc),0,
                       *(undefined4 *)(task_row_title_table_addr_0801af24 + (uint)*(byte *)*DAT_0801af18 * 4));
  DAT_0801af10[2] = uVar3;
  uVar3 = lv_list_add_btn((lv_obj_t *)(*DAT_0801aefc),0,
                       *(undefined4 *)(DAT_0801af28 + (uint)*(byte *)*DAT_0801af18 * 4));
  DAT_0801af10[3] = uVar3;
  build_battery_type_value_label(param_1);
  build_battery_cell_value_label(param_1);
  build_task_mode_value_label(param_1);
  build_condition_value_label(param_1);
  lv_obj_set_event_cb((lv_obj_t *)(*DAT_0801aefc),charge_setting_menu_event_cb_ptr_0801af2c);
  lv_obj_set_event_cb((lv_obj_t *)(*DAT_0801af10),charge_setting_menu_event_cb_ptr_0801af2c);
  lv_obj_set_event_cb((lv_obj_t *)(DAT_0801af10[1]),charge_setting_menu_event_cb_ptr_0801af2c);
  lv_obj_set_event_cb((lv_obj_t *)(DAT_0801af10[2]),charge_setting_menu_event_cb_ptr_0801af2c);
  lv_obj_set_event_cb((lv_obj_t *)(DAT_0801af10[3]),charge_setting_menu_event_cb_ptr_0801af2c);
  update_charge_setting_row_visibility();
  if (*(char *)(DAT_0801af14 + 5) == '\x01') {
    uVar3 = lv_list_add_btn((lv_obj_t *)(*DAT_0801aefc),0,
                         *(undefined4 *)(charge_current_row_title_table_addr_0801af30 + (uint)*(byte *)*DAT_0801af18 * 4));
    puVar1 = DAT_0801af10;
    DAT_0801af10[5] = uVar3;
    build_charge_current_value_label(param_1,(lv_obj_t *)(puVar1[5]));
    lv_obj_set_event_cb((lv_obj_t *)(DAT_0801af10[5]),charge_setting_menu_event_cb_ptr_0801af2c);
  }
  if (*(char *)(DAT_0801af14 + 6) == '\x01') {
    uVar3 = lv_list_add_btn((lv_obj_t *)(*DAT_0801aefc),0,
                         *(undefined4 *)(discharge_current_row_title_table_addr_0801af34 + (uint)*(byte *)*DAT_0801af18 * 4));
    puVar1 = DAT_0801af10;
    DAT_0801af10[6] = uVar3;
    build_discharge_current_value_label(param_1,(lv_obj_t *)(puVar1[6]));
    lv_obj_set_event_cb((lv_obj_t *)(DAT_0801af10[6]),charge_setting_menu_event_cb_ptr_0801af2c);
  }
  if (*(char *)(DAT_0801af14 + 4) == '\x01') {
    uVar3 = lv_list_add_btn((lv_obj_t *)(*DAT_0801aefc),0,
                         *(undefined4 *)(DAT_0801af38 + (uint)*(byte *)*DAT_0801af18 * 4));
    DAT_0801af10[4] = uVar3;
    uVar3 = lv_label_create(param_1,(lv_obj_t *)(*DAT_0801af3c));
    *DAT_0801af40 = uVar3;
    if (5 < *(byte *)(DAT_0801af44 + 0x14)) {
      *(undefined1 *)(DAT_0801af44 + 0x14) = 1;
    }
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801af40),&DAT_0801af48,*(undefined1 *)(DAT_0801af44 + 0x14));
    lv_obj_align((lv_obj_t *)(*DAT_0801af40),(lv_obj_t *)(DAT_0801af10[4]),8,0xffffffec,0);
    lv_obj_set_auto_realign((lv_obj_t *)(*DAT_0801af40),1);
    lv_obj_set_event_cb((lv_obj_t *)(DAT_0801af10[4]),charge_setting_menu_event_cb_ptr_0801af2c);
  }
  if (*(char *)(DAT_0801af14 + 7) == '\x01') {
    uVar3 = lv_list_add_btn((lv_obj_t *)(*DAT_0801aefc),0,
                         *(undefined4 *)(DAT_0801af4c + (uint)*(byte *)*DAT_0801af18 * 4));
    DAT_0801af10[7] = uVar3;
    uVar3 = lv_label_create(param_1,(lv_obj_t *)(*DAT_0801af3c));
    *DAT_0801af50 = uVar3;
    if (0x78 < *(byte *)(DAT_0801af44 + 0x19)) {
      *(undefined1 *)(DAT_0801af44 + 0x19) = 10;
    }
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801af50),s__d__s_0801af57 + 1,*(undefined1 *)(DAT_0801af44 + 0x19),
                 *(undefined4 *)(_DAT_0801af54 + (uint)*(byte *)*DAT_0801af18 * 4));
    lv_obj_align((lv_obj_t *)(*DAT_0801af50),(lv_obj_t *)(DAT_0801af10[7]),8,0xfffffff6,0);
    lv_obj_set_auto_realign((lv_obj_t *)(*DAT_0801af50),1);
    lv_obj_set_event_cb((lv_obj_t *)(DAT_0801af10[7]),charge_setting_menu_event_cb_ptr_0801af2c);
  }
  if (*(char *)(DAT_0801af14 + 8) == '\x01') {
    uVar3 = lv_list_add_btn((lv_obj_t *)(*DAT_0801aefc),0,
                         *(undefined4 *)(DAT_0801af60 + (uint)*(byte *)*DAT_0801af18 * 4));
    DAT_0801af10[8] = uVar3;
    uVar3 = lv_label_create(param_1,(lv_obj_t *)(*DAT_0801af3c));
    *DAT_0801af64 = uVar3;
    if (0x41 < *(ushort *)(DAT_0801af44 + 0x1c)) {
      *(undefined2 *)(DAT_0801af44 + 0x1c) = 0x32;
    }
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801af64),&DAT_0801af68,*(undefined2 *)(DAT_0801af44 + 0x1c));
    lv_obj_align((lv_obj_t *)(*DAT_0801af64),(lv_obj_t *)(DAT_0801af10[8]),8,0xffffffec,0);
    lv_obj_set_auto_realign((lv_obj_t *)(*DAT_0801af64),1);
    lv_obj_set_event_cb((lv_obj_t *)(DAT_0801af10[8]),charge_setting_menu_event_cb_ptr_0801af2c);
  }
  uVar3 = lv_list_add_btn((lv_obj_t *)(*DAT_0801aefc),&DAT_0801af74,
                       *(undefined4 *)(DAT_0801af70 + (uint)*(byte *)*DAT_0801af18 * 4));
  DAT_0801af10[9] = uVar3;
  uVar3 = lv_list_add_btn((lv_obj_t *)(*DAT_0801aefc),&DAT_0801af7c,
                       *(undefined4 *)(DAT_0801af78 + (uint)*(byte *)*DAT_0801af18 * 4));
  puVar1 = DAT_0801af10;
  DAT_0801af10[10] = uVar3;
  lv_obj_set_event_cb((lv_obj_t *)(puVar1[9]),charge_setting_menu_event_cb_ptr_0801af2c);
  lv_obj_set_event_cb((lv_obj_t *)(DAT_0801af10[10]),charge_setting_menu_event_cb_ptr_0801af2c);
  for (uVar4 = 0; uVar4 < 0xb; uVar4 = uVar4 + 1 & 0xff) {
    if (*(char *)(DAT_0801af14 + uVar4) == '\x01') {
      create_charge_setting_row_highlight(param_1,uVar4,uVar4);
    }
  }
  lv_list_set_btn_selected((lv_obj_t *)(*DAT_0801aefc),*DAT_0801af10);
  lv_page_set_anim_time((lv_obj_t *)(*DAT_0801aefc),0);
  uVar2 = lv_list_get_size((lv_obj_t *)(*DAT_0801aefc));
  *DAT_0801af80 = uVar2;
  *DAT_0801af84 = 0;
  *DAT_0801af88 = *DAT_0801aefc;
  refresh_charge_setting_menu_highlight();
  *DAT_0801af8c = 0;
  return;
}

/* 0x0801AF90 - Build the DC Input, Max Power, Cut-off Voltage and Back rows. */
void build_dc_input_source_menu(lv_obj_t *param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  int iVar1;
  lv_obj_t *uVar2;
  uint uVar3;

  if ((*(ushort *)(DAT_0801b2e0 + 8) < 0x4651) || (21999 < *(ushort *)(DAT_0801b2e0 + 8))) {
    *DAT_0801b2e4 = '\0';
    *DAT_0801b2e8 = 1;
  }
  else {
    *DAT_0801b2e4 = '\x01';
    *DAT_0801b2e8 = 2;
  }
  iVar1 = DAT_0801b2ec;
  if ((*DAT_0801b2e4 == '\0') || (*(char *)(DAT_0801b2ec + 0x21) != '\x02')) {
    if ((*DAT_0801b2e4 == '\0') && (*(char *)(DAT_0801b2ec + 0x21) == '\x02')) {
      *(undefined1 *)(DAT_0801b2ec + 0x21) = 0;
      *(undefined4 *)(iVar1 + 4) = *(undefined4 *)(secondary_settings_defaults_ptr_0801b2f0 + 4);
    }
    else if ((*(char *)(DAT_0801b2ec + 0x21) == '\x01') && (24000 < *(uint *)(DAT_0801b2ec + 0x14)))
    {
      *(undefined4 *)(DAT_0801b2ec + 0x14) = 24000;
    }
  }
  else {
    *(undefined4 *)(DAT_0801b2ec + 4) = 100;
  }
  iVar1 = DAT_0801b2ec;
  if (((uint)*(ushort *)(DAT_0801b2e0 + 8) < *(uint *)(DAT_0801b2ec + 0x14)) &&
     (*(char *)(DAT_0801b2ec + 0x21) == '\x01')) {
    if (*(ushort *)(DAT_0801b2e0 + 8) < 0x2711) {
      *(undefined4 *)(DAT_0801b2ec + 0x14) = 10000;
    }
    else {
      *(uint *)(DAT_0801b2ec + 0x14) = *(ushort *)(DAT_0801b2e0 + 8) / 100;
      *(int *)(DAT_0801b2ec + 0x14) = *(int *)(iVar1 + 0x14) * 100;
    }
  }
  init_shared_menu_list_styles(DAT_0801b2f4);
  uVar2 = lv_list_create(param_1,0);
  *DAT_0801b2f8 = uVar2;
  lv_obj_set_size((lv_obj_t *)(*DAT_0801b2f8),0xa0,100);
  lv_obj_align((lv_obj_t *)(*DAT_0801b2f8),param_1,1,0,0,param_4);
  lv_list_set_style((lv_obj_t *)(*DAT_0801b2f8),4,DAT_0801b2fc);
  lv_list_set_style((lv_obj_t *)(*DAT_0801b2f8),5,DAT_0801b300);
  lv_list_set_style((lv_obj_t *)(*DAT_0801b2f8),0,DAT_0801b304);
  lv_list_set_style((lv_obj_t *)(*DAT_0801b2f8),1,DAT_0801b308);
  uVar2 = lv_list_add_btn((lv_obj_t *)(*DAT_0801b2f8),0,
                       *(undefined4 *)(DAT_0801b310 + (uint)*(byte *)*DAT_0801b30c * 4));
  *DAT_0801b314 = uVar2;
  uVar2 = lv_list_add_btn((lv_obj_t *)(*DAT_0801b2f8),0,
                       *(undefined4 *)(DAT_0801b318 + (uint)*(byte *)*DAT_0801b30c * 4));
  DAT_0801b314[1] = uVar2;
  if (*(char *)(DAT_0801b2ec + 0x21) == '\x01') {
    uVar2 = lv_list_add_btn((lv_obj_t *)(*DAT_0801b2f8),0,
                         *(undefined4 *)(DAT_0801b31c + (uint)*(byte *)*DAT_0801b30c * 4));
    DAT_0801b314[2] = uVar2;
  }
  uVar2 = lv_list_add_btn((lv_obj_t *)(*DAT_0801b2f8),&DAT_0801b324,
                       *(undefined4 *)(DAT_0801b320 + (uint)*(byte *)*DAT_0801b30c * 4));
  DAT_0801b314[3] = uVar2;
  uVar2 = lv_label_create(param_1,0);
  *DAT_0801b328 = uVar2;
  lv_obj_set_style_wrapper_15((lv_obj_t *)(*DAT_0801b328),0,DAT_0801b32c);
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801b328),&DAT_0801b334,
               *(undefined4 *)
                (DAT_0801b330 + (uint)*(byte *)*DAT_0801b30c * 0xc +
                (uint)*(byte *)(DAT_0801b2ec + 0x21) * 4));
  lv_obj_align((lv_obj_t *)(*DAT_0801b328),(lv_obj_t *)(*DAT_0801b314),8,0xfffffffa,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*DAT_0801b328),1);
  uVar2 = lv_label_create(param_1,(lv_obj_t *)(*DAT_0801b328));
  *DAT_0801b338 = uVar2;
  if ((200 < *(uint *)(DAT_0801b2ec + 4)) || (*(uint *)(DAT_0801b2ec + 4) < 100)) {
    *(undefined4 *)(DAT_0801b2ec + 4) = *(undefined4 *)(secondary_settings_defaults_ptr_0801b2f0 + 4);
  }
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801b338),&DAT_0801b33c,*(undefined4 *)(DAT_0801b2ec + 4));
  lv_obj_align((lv_obj_t *)(*DAT_0801b338),(lv_obj_t *)(DAT_0801b314[1]),8,0xfffffffa,0);
  lv_obj_set_auto_realign((lv_obj_t *)(*DAT_0801b338),1);
  if (*(char *)(DAT_0801b2ec + 0x21) == '\x01') {
    uVar2 = lv_label_create(param_1,(lv_obj_t *)(*DAT_0801b328));
    *DAT_0801b344 = uVar2;
    if ((*(uint *)(DAT_0801b2ec + 0x14) < 10000) || (28000 < *(uint *)(DAT_0801b2ec + 0x14))) {
      *(undefined4 *)(DAT_0801b2ec + 0x14) = *(undefined4 *)(secondary_settings_defaults_ptr_0801b2f0 + 0x14);
    }
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_0801b344),s__d__dV_0801b348,*(uint *)(DAT_0801b2ec + 0x14) / 1000,
                 (*(uint *)(DAT_0801b2ec + 0x14) % 1000) / 100);
    lv_obj_align((lv_obj_t *)(*DAT_0801b344),(lv_obj_t *)(DAT_0801b314[2]),8,0xfffffffa,0);
    lv_obj_set_auto_realign((lv_obj_t *)(*DAT_0801b344),1);
  }
  lv_style_copy(DAT_0801b354,DAT_0801b350);
  iVar1 = DAT_0801b354;
  *(undefined2 *)(DAT_0801b354 + 2) = *(undefined2 *)(DAT_0801b358 + 2);
  *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(DAT_0801b358 + 4);
  *(short *)(DAT_0801b354 + 0x20) = (short)*DAT_0801b35c;
  lv_list_set_anim_time((lv_obj_t *)(*DAT_0801b2f8),0);
  lv_obj_set_event_cb((lv_obj_t *)(*DAT_0801b2f8),DAT_0801b360);
  for (uVar3 = 0; uVar3 < 4; uVar3 = uVar3 + 1 & 0xff) {
    if ((uVar3 != 2) || (*(char *)(DAT_0801b2ec + 0x21) == '\x01')) {
      lv_obj_set_event_cb((lv_obj_t *)(DAT_0801b314[uVar3]),DAT_0801b360);
    }
  }
  *DAT_0801b364 = *DAT_0801b2f8;
  lv_list_set_btn_selected((lv_obj_t *)(*DAT_0801b2f8),*DAT_0801b314);
  return;
}

void refresh_charge_setting_row_opacity(void)

{
  uint uVar1;

  if (*DAT_0801be04 == '\0') {
    for (uVar1 = 0; uVar1 < 0xb; uVar1 = uVar1 + 1 & 0xff) {
      if (*(char *)(DAT_0801be08 + uVar1) != '\0') {
        *(undefined1 *)(DAT_0801be0c + uVar1 * 0x3c + 8) = 0;
      }
    }
  }
  else {
    for (uVar1 = 0; uVar1 < 10; uVar1 = uVar1 + 1 & 0xff) {
      *(undefined1 *)(DAT_0801be0c + uVar1 * 0x3c + 8) = 0x80;
    }
    if (*(char *)(DAT_0801be08 + 5) != '\0') {
      *(undefined1 *)(DAT_0801be0c + 0x134) = 0;
    }
    if (*(char *)(DAT_0801be08 + 6) != '\0') {
      *(undefined1 *)(DAT_0801be0c + 0x170) = 0;
    }
  }
  for (uVar1 = 0; uVar1 < 0xb; uVar1 = uVar1 + 1 & 0xff) {
    if (*(char *)(DAT_0801be08 + uVar1) != '\0') {
      lv_obj_refresh_style((lv_obj_t *)(*(undefined4 *)(DAT_0801be10 + uVar1 * 4)));
    }
  }
  return;
}

void request_screen_transition(int param_1)

{
  int iVar1;

  iVar1 = DAT_0801e694;
  if ((param_1 < (int)(uint)*(byte *)(DAT_0801e694 + 0x3a)) &&
     (*(char *)(DAT_0801e694 + 0x3b) == '\0')) {
    *(char *)(DAT_0801e694 + 0xb) = (char)param_1;
    *(char *)(iVar1 + 10) = (char)param_1;
    *(undefined1 *)(DAT_0801e694 + 0x3b) = 1;
  }
  return;
}

bool clear_screen_registration(int param_1)

{
  bool bVar1;

  bVar1 = param_1 < (int)(uint)*(byte *)(DAT_0801e6d8 + 0x3a);
  if (bVar1) {
    *(undefined4 *)(*(int *)(DAT_0801e6d8 + 0x30) + param_1 * 0x10) = 0;
    *(undefined4 *)(*(int *)(DAT_0801e6d8 + 0x30) + param_1 * 0x10 + 4) = 0;
    *(undefined4 *)(*(int *)(DAT_0801e6d8 + 0x30) + param_1 * 0x10 + 8) = 0;
    *(undefined4 *)(*(int *)(DAT_0801e6d8 + 0x30) + param_1 * 0x10 + 0xc) = 0;
  }
  return bVar1;
}

/* 0x0801E6DC (FUN_0801e6dc) - Refresh the main dashboard in its DC Power layout, including the CC/CV badge and configured setpoints.
 * The caller ignores the inferred return value. */
undefined8 refresh_dc_power_dashboard(void)

{
  int iVar1;
  uint display_power_w;
  undefined4 uVar3;
  uint display_current_ma;
  uint display_voltage_mv;
  undefined8 uVar6;
  undefined8 uVar7;
  undefined4 uVar8;

  iVar1 = dc_power_cc_cv_style_addr_0801e840;
  display_voltage_mv = (uint)*(ushort *)(charger_runtime_addr_0801e830 + 0x4e);
  display_current_ma = (uint)*(ushort *)(charger_runtime_addr_0801e830 + 0x3a);
  if (*(char *)(charger_runtime_addr_0801e830 + 4) == '\0') { /* Output inactive. */
    display_voltage_mv = 0;
    display_current_ma = 0;
  }
  if (display_current_ma < 0x50) { /* Suppress readings below 80 mA before calculating watts. */
    display_current_ma = 0;
  }
  display_power_w = (int)(display_voltage_mv * display_current_ma) / dc_power_milliunits_per_watt_0801e834;
  if (*dc_power_cv_selected_ptr_0801e838 == '\0') {
    *(short *)(dc_power_cc_cv_style_addr_0801e840 + 2) = (short)*dc_power_cc_cv_color_table_0801e83c;
    *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
    lv_obj_refresh_style((lv_obj_t *)(*dc_power_cc_cv_label_slot_0801e844));
    lv_label_set_text((lv_obj_t *)(*dc_power_cc_cv_label_slot_0801e844),text_dc_power_cc_0801e848);
  }
  else {
    *(short *)(dc_power_cc_cv_style_addr_0801e840 + 2) = (short)dc_power_cc_cv_color_table_0801e83c[1];
    *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
    lv_obj_refresh_style((lv_obj_t *)(*dc_power_cc_cv_label_slot_0801e844));
    lv_label_set_text((lv_obj_t *)(*dc_power_cc_cv_label_slot_0801e844),text_dc_power_cv_0801e84c);
  }
  lv_label_set_text((lv_obj_t *)(*main_charger_title_label_slot_0801e858),*(undefined4 *)(dc_power_title_table_addr_0801e854 + (uint)*(byte *)*ui_language_state_slot_0801e850 * 4));
  uVar3 = uint32_to_float32(display_voltage_mv);
  soft_float32_divide(uVar3,dc_power_milliunits_per_unit_f32_0801e85c);
  uVar6 = float32_to_float64();
  lv_label_set_text_fmt((lv_obj_t *)(*(undefined4 *)(charging_screen_label_slots_addr_0801e860 + 0xc)),format_dc_power_readout_0801e864,(int)uVar6,
               (int)((ulonglong)uVar6 >> 0x20));
  uVar3 = uint32_to_float32(display_current_ma);
  soft_float32_divide(uVar3,dc_power_milliunits_per_unit_f32_0801e85c);
  uVar6 = float32_to_float64();
  lv_label_set_text_fmt((lv_obj_t *)(*(undefined4 *)(charging_screen_label_slots_addr_0801e860 + 4)),format_dc_power_readout_0801e864,(int)uVar6,
               (int)((ulonglong)uVar6 >> 0x20));
  lv_label_set_text_fmt((lv_obj_t *)(*(undefined4 *)(charging_screen_label_slots_addr_0801e860 + 0x1c)),format_dc_power_watts_0801e86c,display_power_w & 0xffff);
  uVar3 = uint32_to_float32(*(undefined2 *)(primary_settings_addr_0801e870 + 0x78)); /* Menu current setting in mA. */
  soft_float32_divide(uVar3,dc_power_milliunits_per_unit_f32_0801e85c);
  uVar6 = float32_to_float64();
  uVar3 = uint32_to_float32(*(undefined2 *)(primary_settings_addr_0801e870 + 0x46)); /* Requested voltage in mV. */
  soft_float32_divide(uVar3,dc_power_milliunits_per_unit_f32_0801e85c);
  uVar7 = float32_to_float64();
  uVar3 = (undefined4)((ulonglong)uVar7 >> 0x20);
  lv_label_set_text_fmt((lv_obj_t *)(*(undefined4 *)(charging_screen_label_slots_addr_0801e860 + 0x24)),format_dc_power_setpoints_0801e878,
               *(undefined4 *)(dc_power_setpoint_caption_table_addr_0801e874 + (uint)*(byte *)*ui_language_state_slot_0801e850 * 4),dc_power_setpoint_caption_table_addr_0801e874,uVar7
               ,uVar6);
  uVar8 = 0xfffffff6;
  lv_obj_align((lv_obj_t *)(*(undefined4 *)(charging_screen_label_slots_addr_0801e860 + 0x24)),(lv_obj_t *)(*main_charger_screen_slot_0801e88c),5,0);
  return CONCAT44(uVar3,uVar8);
}

void dispatch_active_screen_event(undefined4 param_1,undefined4 param_2)

{
  if (*(int *)(*(int *)(DAT_0801ecd4 + 0x30) + (uint)*(byte *)(DAT_0801ecd4 + 8) * 0x10 + 0xc) != 0)
  {
    (**(code **)(*(int *)(DAT_0801ecd4 + 0x30) + (uint)*(byte *)(DAT_0801ecd4 + 8) * 0x10 + 0xc))
              (param_1,param_2);
  }
  return;
}

/* 0x0801EE38 - Write the four callbacks for a screen ID into the screen manager table. */
bool register_screen_callbacks(int param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4,
                 undefined4 param_5)

{
  bool bVar1;

  bVar1 = param_1 < (int)(uint)*(byte *)(DAT_0801ee78 + 0x3a);
  if (bVar1) {
    *(undefined4 *)(*(int *)(DAT_0801ee78 + 0x30) + param_1 * 0x10) = param_2;
    *(undefined4 *)(*(int *)(DAT_0801ee78 + 0x30) + param_1 * 0x10 + 4) = param_3;
    *(undefined4 *)(*(int *)(DAT_0801ee78 + 0x30) + param_1 * 0x10 + 8) = param_4;
    *(undefined4 *)(*(int *)(DAT_0801ee78 + 0x30) + param_1 * 0x10 + 0xc) = param_5;
  }
  return bVar1;
}

/* 0x08021608 (FUN_08021608) - Refresh the six Battery Meter cell labels, the Sigma total and localized test status. */
void refresh_battery_meter_readouts(void)

{
  const battery_task_settings_prefix_t *settings =
      (const battery_task_settings_prefix_t *)(uintptr_t)battery_task_settings_addr_080218ec;
  battery_cell_readings_t *cell_readings =
      (battery_cell_readings_t *)(uintptr_t)runtime_cell_voltage_array_addr_080218f0;
  undefined4 uVar1;
  undefined4 in_r3;
  uint uVar2;
  uint uVar3;
  ushort uVar4;
  undefined8 uVar5;
  uVar3 = settings->working_series_cells;
  for (uVar2 = 0; uVar2 < B6NEO_MAX_BALANCE_CELLS; ++uVar2) {
    cell_readings->displayed_mv[uVar2] = cell_readings->measured_mv[uVar2];
  }
  /* The voltage array starts at runtime +8. Array base +0x42 is runtime +0x4A, the balance connector presence flag. */
  if ((uVar3 == 0) || (*(char *)(runtime_cell_voltage_array_addr_080218f0 + 0x42) != '\x01')) {
    uVar3 = 0;
  }
  else {
    for (uVar2 = 0; uVar2 < uVar3; uVar2 = uVar2 + 1 & 0xff) {
      switch(uVar2) {
      case 0:
        if (*battery_meter_resistance_view_ptr_080218f4 == '\x01') {
          lv_label_set_text_fmt((lv_obj_t *)(*battery_meter_cell_label_slots_080218f8),format_battery_meter_cell_1_milliohms_080218fc,*(undefined2 *)(runtime_cell_voltage_array_addr_080218f0 + 0x90));
        }
        else {
          lv_label_set_text_fmt((lv_obj_t *)(*battery_meter_cell_label_slots_080218f8),format_battery_meter_cell_1_volts_08021908,*(ushort *)(runtime_cell_voltage_array_addr_080218f0 + 0xc) / 1000,
                       ((uint)*(ushort *)(runtime_cell_voltage_array_addr_080218f0 + 0xc) % 1000) / 10,in_r3);
        }
        break;
      case 1:
        if (*battery_meter_resistance_view_ptr_080218f4 == '\x01') {
          lv_label_set_text_fmt((lv_obj_t *)(battery_meter_cell_label_slots_080218f8[1]),format_battery_meter_cell_2_milliohms_08021914,*(undefined2 *)(runtime_cell_voltage_array_addr_080218f0 + 0x92));
        }
        else {
          lv_label_set_text_fmt((lv_obj_t *)(battery_meter_cell_label_slots_080218f8[1]),format_battery_meter_cell_2_volts_08021920,*(ushort *)(runtime_cell_voltage_array_addr_080218f0 + 0xe) / 1000,
                       ((uint)*(ushort *)(runtime_cell_voltage_array_addr_080218f0 + 0xe) % 1000) / 10,in_r3);
        }
        break;
      case 2:
        if (*battery_meter_resistance_view_ptr_080218f4 == '\x01') {
          lv_label_set_text_fmt((lv_obj_t *)(battery_meter_cell_label_slots_080218f8[2]),format_battery_meter_cell_3_milliohms_0802192c,*(undefined2 *)(runtime_cell_voltage_array_addr_080218f0 + 0x94));
        }
        else {
          lv_label_set_text_fmt((lv_obj_t *)(battery_meter_cell_label_slots_080218f8[2]),format_battery_meter_cell_3_volts_08021938,*(ushort *)(runtime_cell_voltage_array_addr_080218f0 + 0x10) / 1000,
                       ((uint)*(ushort *)(runtime_cell_voltage_array_addr_080218f0 + 0x10) % 1000) / 10,in_r3);
        }
        break;
      case 3:
        if (*battery_meter_resistance_view_ptr_080218f4 == '\x01') {
          lv_label_set_text_fmt((lv_obj_t *)(battery_meter_cell_label_slots_080218f8[3]),format_battery_meter_cell_4_milliohms_08021944,*(undefined2 *)(runtime_cell_voltage_array_addr_080218f0 + 0x96));
        }
        else {
          lv_label_set_text_fmt((lv_obj_t *)(battery_meter_cell_label_slots_080218f8[3]),format_battery_meter_cell_4_volts_08021950,*(ushort *)(runtime_cell_voltage_array_addr_080218f0 + 0x12) / 1000,
                       ((uint)*(ushort *)(runtime_cell_voltage_array_addr_080218f0 + 0x12) % 1000) / 10,in_r3);
        }
        break;
      case 4:
        if (*battery_meter_resistance_view_ptr_080218f4 == '\x01') {
          lv_label_set_text_fmt((lv_obj_t *)(battery_meter_cell_label_slots_080218f8[4]),format_battery_meter_cell_5_milliohms_0802195c,*(undefined2 *)(runtime_cell_voltage_array_addr_080218f0 + 0x98));
        }
        else {
          lv_label_set_text_fmt((lv_obj_t *)(battery_meter_cell_label_slots_080218f8[4]),format_battery_meter_cell_5_volts_08021968,*(ushort *)(runtime_cell_voltage_array_addr_080218f0 + 0x14) / 1000,
                       ((uint)*(ushort *)(runtime_cell_voltage_array_addr_080218f0 + 0x14) % 1000) / 10,in_r3);
        }
        break;
      case 5:
        if (*battery_meter_resistance_view_ptr_080218f4 == '\x01') {
          lv_label_set_text_fmt((lv_obj_t *)(battery_meter_cell_label_slots_080218f8[5]),format_battery_meter_cell_6_milliohms_08021974,*(undefined2 *)(runtime_cell_voltage_array_addr_080218f0 + 0x9a));
        }
        else {
          lv_label_set_text_fmt((lv_obj_t *)(battery_meter_cell_label_slots_080218f8[5]),format_battery_meter_cell_6_volts_08021980,*(ushort *)(runtime_cell_voltage_array_addr_080218f0 + 0x16) / 1000,
                       ((uint)*(ushort *)(runtime_cell_voltage_array_addr_080218f0 + 0x16) % 1000) / 10,in_r3);
        }
      }
    }
  }
  for (; uVar3 < 6; uVar3 = uVar3 + 1 & 0xff) {
    lv_label_set_text((lv_obj_t *)(battery_meter_cell_label_slots_080218f8[uVar3]),text_battery_meter_unused_cell_0802198c);
  }
  if (*battery_meter_resistance_view_ptr_080218f4 == '\x01') {
    lv_label_set_text_fmt((lv_obj_t *)(*battery_meter_total_label_slot_0802199c),format_battery_meter_total_milliohms_08021990,*(undefined2 *)(runtime_cell_voltage_array_addr_080218f0 + 0x8e));
  }
  else {
    uVar4 = *(ushort *)(runtime_cell_voltage_array_addr_080218f0 + 0x46); /* Pack voltage at runtime +0x4E, in mV. */
    if (uVar4 < 0x226) { /* Display 0.00 V below 550 mV. */
      uVar4 = 0;
    }
    uVar1 = uint32_to_float32(uVar4);
    soft_float32_divide(uVar1,battery_meter_mv_per_volt_f32_080219a0);
    uVar5 = float32_to_float64();
    lv_label_set_text_fmt((lv_obj_t *)(*battery_meter_total_label_slot_0802199c),format_battery_meter_total_volts_080219a4,(int)uVar5,(int)((ulonglong)uVar5 >> 0x20));
  }
  lv_label_set_text((lv_obj_t *)(*battery_meter_status_label_slot_080219bc),
               *(undefined4 *)
                (localized_battery_meter_status_table_addr_080219b4 + (uint)*(byte *)*ui_language_state_slot_080219b0 * 0xc + (uint)*battery_meter_status_ptr_080219b8 * 4));
  lv_obj_align((lv_obj_t *)(*battery_meter_status_label_slot_080219bc),(lv_obj_t *)(*battery_meter_panel_slot_080219c0),6,0xfffffffb,0xfffffffb);
  return;
}

/* 0x08021A54 - Create the Battery Meter widgets and their periodic update task. */
/* The separate >Battery Meter screen pictured on manual p. 27, with V/mOhm units and a Sigma summary. */
void build_battery_meter_screen(lv_obj_t *param_1)

{
  undefined4 *puVar1;
  undefined4 uVar2;
  lv_obj_t *uVar3;
  undefined2 local_28;
  undefined2 local_24;
  undefined2 local_20;
  undefined2 local_1c;
  undefined2 local_18;

  lv_style_copy(DAT_08021bd8,DAT_08021bd4);
  local_18 = (undefined2)*DAT_08021bdc;
  *(undefined2 *)(DAT_08021bd8 + 2) = local_18;
  local_1c = (undefined2)DAT_08021bdc[1];
  *(undefined2 *)(DAT_08021bd8 + 4) = local_1c;
  lv_style_copy(DAT_08021be0,DAT_08021bd4);
  local_20 = (undefined2)DAT_08021bdc[2];
  *(undefined2 *)(DAT_08021be0 + 2) = local_20;
  local_24 = (undefined2)DAT_08021bdc[3];
  *(undefined2 *)(DAT_08021be0 + 4) = local_24;
  lv_style_copy(DAT_08021be8,DAT_08021be4);
  *(undefined4 *)(DAT_08021be8 + 0x24) = DAT_08021bec;
  local_28 = (undefined2)DAT_08021bdc[4];
  *(undefined2 *)(DAT_08021be8 + 0x20) = local_28;
  uVar2 = lv_obj_create(param_1,0);
  lv_obj_set_style((lv_obj_t *)(uVar2),DAT_08021bd8);
  lv_obj_set_size((lv_obj_t *)(uVar2),0xa0,0x1b);
  lv_obj_align((lv_obj_t *)(uVar2),param_1,1,0,0);
  uVar3 = lv_obj_create(param_1,0);
  *battery_meter_panel_slot_08021bf0 = uVar3;
  lv_obj_set_style((lv_obj_t *)(*battery_meter_panel_slot_08021bf0),DAT_08021bd8);
  lv_obj_set_size((lv_obj_t *)(*battery_meter_panel_slot_08021bf0),0xa0,99);
  lv_obj_align((lv_obj_t *)(*battery_meter_panel_slot_08021bf0),param_1,5,0,0);
  uVar3 = lv_label_create((lv_obj_t *)(uVar2),0);
  puVar1 = DAT_08021bf4;
  *DAT_08021bf4 = uVar3;
  lv_obj_set_style((lv_obj_t *)(*puVar1),DAT_08021be8);
  select_localized_task_mode_table();
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_08021bf4),&DAT_08021c00,
               *(undefined4 *)(DAT_08021bfc + (uint)*(byte *)*DAT_08021bf8 * 4));
  lv_obj_align((lv_obj_t *)(*DAT_08021bf4),(lv_obj_t *)(uVar2),7,10,0);
  uVar3 = lv_label_create((lv_obj_t *)(uVar2),(lv_obj_t *)(*DAT_08021bf4));
  *DAT_08021c04 = uVar3;
  if (*battery_meter_resistance_view_ptr_08021c08 == '\0') {
    lv_label_set_text((lv_obj_t *)(*DAT_08021c04),text_battery_meter_volts_unit_08021c0c);
  }
  else {
    lv_label_set_text((lv_obj_t *)(*DAT_08021c04),text_battery_meter_milliohms_unit_08021c10);
  }
  lv_obj_align((lv_obj_t *)(*DAT_08021c04),(lv_obj_t *)(uVar2),8,0xfffffff6,0);
  *DAT_08021c14 = uVar2;
  build_battery_meter_cell_readouts((lv_obj_t *)(*battery_meter_panel_slot_08021bf0),battery_meter_cell_label_slots_08021c18,(lv_obj_t *)(*DAT_08021bf4));
  uVar2 = lv_task_create(battery_meter_refresh_task_ptr_08021c1c,0xfa,3,0);
  *DAT_08021c20 = uVar2;
  return;
}

void set_dashboard_battery_gauge_colors(undefined4 *param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  set_object_style_background_color((lv_obj_t *)(param_1[0x40]),param_1 + 0x41,param_2,param_4,param_1);
  set_object_style_line_color((lv_obj_t *)(param_1[0x50]),param_1 + 0x51,param_2);
  set_object_style_background_color((lv_obj_t *)(*param_1),param_1 + 4,param_2);
  set_object_style_background_color((lv_obj_t *)(param_1[1]),param_1 + 0x13,param_2);
  set_object_style_background_color((lv_obj_t *)(param_1[2]),param_1 + 0x22,param_2);
  set_object_style_background_color((lv_obj_t *)(param_1[3]),param_1 + 0x31,param_2);
  return;
}

void get_dashboard_pack_voltage(undefined4 param_1)

{
  refresh_dashboard_battery_values(0,DAT_08024ad0,param_1);
  return;
}

void refresh_dashboard_battery_values(undefined4 param_1,byte *param_2,ushort *param_3)

{
  ushort uVar1;
  int iVar2;
  uint uVar3;

  uVar1 = 0;
  if (DAT_08024d40[1] == -2) {
    if (*(byte *)(DAT_08024d44 + 2) < 4) {
      if ((byte)DAT_08024d40[0x52] < 0x60) {
        *param_2 = DAT_08024d40[0x53];
      }
      else {
        *param_2 = 100;
      }
    }
    else {
      *param_2 = DAT_08024d40[0x53];
    }
    *param_3 = *(ushort *)(DAT_08024d40 + 0x50);
    for (uVar3 = 0; uVar3 < (byte)DAT_08024d40[2]; uVar3 = uVar3 + 1 & 0xff) {
      *(undefined2 *)(DAT_08024d40 + uVar3 * 2 + 0x14) =
           *(undefined2 *)(DAT_08024d40 + uVar3 * 2 + 0x20);
    }
  }
  else if (DAT_08024d40[1] == -0x56) {
    *param_2 = 100;
    *param_3 = *(ushort *)(DAT_08024d40 + 0x50);
    if (((*(char *)(DAT_08024d44 + 2) != '\x04') && (*(char *)(DAT_08024d44 + 2) != '\x05')) &&
       (*DAT_08024d48 < *param_3)) {
      *param_3 = *DAT_08024d48;
    }
  }
  else {
    if (*(byte *)(DAT_08024d44 + 2) < 4) {
      estimate_lithium_charge_percentage(DAT_08024d40,DAT_08024d44);
      *param_2 = DAT_08024d40[0x52];
    }
    else if (DAT_08024d40[4] == '\x01') {
      iVar2 = is_nickel_cycle_task_selected();
      if (((iVar2 == 0) && (iVar2 = is_nickel_repeak_task_selected(), iVar2 == 0)) ||
         ((*DAT_08024d40 != '\x02' && (*DAT_08024d40 != '\x04')))) {
        if (*param_2 < 0x65) {
          *param_2 = *param_2 + 0x19;
        }
        else {
          *param_2 = 0;
        }
      }
      else {
        *param_2 = 0;
      }
    }
    else if (DAT_08024d40[4] == '\x02') {
      iVar2 = is_nickel_cycle_task_selected();
      if ((iVar2 == 0) || ((*DAT_08024d40 != '\x02' && (*DAT_08024d40 != '\x04')))) {
        if (*param_2 < 0x19) {
          *param_2 = 100;
        }
        else {
          *param_2 = *param_2 - 0x19;
        }
      }
      else {
        *param_2 = 0;
      }
    }
    if (*(ushort *)(DAT_08024d40 + 0x4e) < 0x226) {
      *param_3 = 0;
    }
    else {
      *param_3 = *(ushort *)(DAT_08024d40 + 0x4e);
    }
    for (uVar3 = 0; uVar3 < (byte)DAT_08024d40[2]; uVar3 = uVar3 + 1 & 0xff) {
      *(undefined2 *)(DAT_08024d40 + uVar3 * 2 + 0x14) =
           *(undefined2 *)(DAT_08024d40 + uVar3 * 2 + 8);
    }
    if ((3 < *(byte *)(DAT_08024d44 + 2)) || (*(char *)(DAT_08024d44 + 0xb) != '\x02')) {
      if ((DAT_08024d40[4] == '\x01') || (DAT_08024d40[4] == '\x04')) {
        if (DAT_08024d40[0x4a] == '\x01') {
          for (uVar3 = 0; uVar3 < (byte)DAT_08024d40[2]; uVar3 = uVar3 + 1 & 0xff) {
            if (*(ushort *)(DAT_08024d44 + 0x3e) < *(ushort *)(DAT_08024d40 + uVar3 * 2 + 0x14)) {
              *(undefined2 *)(DAT_08024d40 + uVar3 * 2 + 0x14) =
                   *(undefined2 *)(DAT_08024d44 + 0x3e);
            }
            uVar1 = *(short *)(DAT_08024d40 + uVar3 * 2 + 0x14) + uVar1;
          }
          *param_3 = uVar1;
        }
        else if (((*(char *)(DAT_08024d44 + 2) != '\x04') && (*(char *)(DAT_08024d44 + 2) != '\x05')
                 ) && (*DAT_08024d48 < *param_3)) {
          *param_3 = *DAT_08024d48;
        }
      }
      else if ((DAT_08024d40[4] == '\x02') && (*DAT_08024d40 == '\x03')) {
        if (DAT_08024d40[0x4a] == '\x01') {
          for (uVar3 = 0; uVar3 < (byte)DAT_08024d40[2]; uVar3 = uVar3 + 1 & 0xff) {
            if (*(ushort *)(DAT_08024d40 + uVar3 * 2 + 0x14) < *(ushort *)(DAT_08024d44 + 0x3e)) {
              *(undefined2 *)(DAT_08024d40 + uVar3 * 2 + 0x14) =
                   *(undefined2 *)(DAT_08024d44 + 0x3e);
            }
            uVar1 = *(short *)(DAT_08024d40 + uVar3 * 2 + 0x14) + uVar1;
          }
          *param_3 = uVar1;
        }
        else if (((*(char *)(DAT_08024d44 + 2) != '\x04') && (*(char *)(DAT_08024d44 + 2) != '\x05')
                 ) && (*param_3 < *DAT_08024d48)) {
          *param_3 = (ushort)*(byte *)(DAT_08024d44 + 3) * *(short *)(DAT_08024d44 + 0x3e);
        }
      }
    }
  }
  return;
}

void refresh_dc_input_source_menu_highlight(void)

{
  int iVar1;
  char cVar2;
  undefined4 uVar3;
  undefined2 local_10;

  uVar3 = lv_list_get_btn_selected((lv_obj_t *)(*DAT_08025014));
  cVar2 = lv_list_get_btn_index((lv_obj_t *)(*DAT_08025014),(lv_obj_t *)(uVar3));
  iVar1 = DAT_08025020;
  if (((*(char *)(DAT_08025018 + 0x21) == '\x02') || (*(char *)(DAT_08025018 + 0x21) == '\0')) &&
     (cVar2 == '\x01')) {
    local_10 = (undefined2)*DAT_0802501c;
    *(undefined2 *)(DAT_08025020 + 2) = local_10;
    *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
  }
  else {
    local_10 = (undefined2)DAT_0802501c[1];
    *(undefined2 *)(DAT_08025020 + 2) = local_10;
    *(undefined2 *)(iVar1 + 4) = *(undefined2 *)(iVar1 + 2);
  }
  lv_list_set_style((lv_obj_t *)(*DAT_08025014),5,DAT_08025020);
  return;
}

void dismiss_stop_confirmation_dialog(void)

{
  lv_obj_del((lv_obj_t *)(*(undefined4 *)(DAT_080259d4 + 300)));
  *(undefined1 *)(DAT_080259d4 + 0x144) = 0;
  return;
}

void release_screen_manager_tables(void)

{
  release_aligned_heap_block(*(undefined4 *)(DAT_0802a364 + 0x30));
  release_aligned_heap_block(*(undefined4 *)(DAT_0802a364 + 0x34));
  return;
}

void create_charge_setting_row_highlight(lv_obj_t *param_1,int param_2,int param_3,undefined4 param_4)

{
  lv_obj_t *uVar1;

  uVar1 = lv_obj_create(param_1,0,param_3,param_4,param_4);
  *(undefined4 *)(DAT_0802e1c0 + param_2 * 4) = uVar1;
  lv_obj_set_style((lv_obj_t *)(*(undefined4 *)(DAT_0802e1c0 + param_2 * 4)),DAT_0802e1c4 + param_2 * 0x3c);
  lv_obj_set_size((lv_obj_t *)(*(undefined4 *)(DAT_0802e1c0 + param_2 * 4)),0xa0,0x14);
  lv_obj_align((lv_obj_t *)(*(undefined4 *)(DAT_0802e1c0 + param_2 * 4)),
               (lv_obj_t *)(*(undefined4 *)(DAT_0802e1c8 + param_3 * 4)),7,0,0);
  return;
}

void set_dashboard_battery_widgets_hidden(int param_1,undefined4 *param_2,undefined4 param_3)

{
  lv_obj_set_hidden((lv_obj_t *)(*(undefined4 *)(param_1 + 0x14)),param_3);
  lv_obj_set_hidden((lv_obj_t *)(*(undefined4 *)(param_1 + 0x18)),param_3);
  lv_obj_set_hidden((lv_obj_t *)(*(undefined4 *)(param_1 + 0x30)),param_3);
  lv_obj_set_hidden((lv_obj_t *)(*(undefined4 *)(param_1 + 0x18)),param_3);
  lv_obj_set_hidden((lv_obj_t *)(param_2[0x40]),param_3);
  lv_obj_set_hidden((lv_obj_t *)(param_2[0x50]),param_3);
  lv_obj_set_hidden((lv_obj_t *)(*param_2),param_3);
  lv_obj_set_hidden((lv_obj_t *)(param_2[1]),param_3);
  lv_obj_set_hidden((lv_obj_t *)(param_2[2]),param_3);
  lv_obj_set_hidden((lv_obj_t *)(param_2[3]),param_3);
  return;
}

/* 0x0801F1C4 - Recovered from Thumb. Clear the allocated screen stack and reset
 * its depth when no transition is in progress. Literal 0x0801F1F4 is 0x2000C3D8. */
void clear_screen_manager_stack(void)

{
  byte *manager = (byte *)0x2000c3d8;
  uint i;

  if (manager[0x3b] != 0) {
    return;
  }
  for (i = 0; i < manager[0x38]; i = (i + 1) & 0xff) {
    (*(byte **)(manager + 0x34))[i] = 0;
  }
  manager[0x39] = 0;
  return;
}

/* 0x08023084 - Recovered from Thumb. Tear down the old screen and initialize
 * the requested one on a transition, or service the current screen's refresh
 * callback. Literal 0x08023140 is 0x2000C3D8. */
void service_screen_manager(void)

{
  byte *manager = (byte *)0x2000c3d8;
  void (*callback)(void);

  if (manager[0xb] != manager[0xc]) {
    manager[0x3b] = 1;
    callback = *(void (**)(void))(*(int *)(manager + 0x30) + manager[0xc] * 0x10 + 8);
    if (callback != 0 && manager[0xc] < manager[0x3a]) {
      callback();
    }
    manager[9] = manager[0xc];
    manager[8] = manager[0xb];
    callback = *(void (**)(void))(*(int *)(manager + 0x30) + manager[0xb] * 0x10);
    if (callback != 0 && manager[0xb] < manager[0x3a]) {
      callback();
    }
    manager[0xc] = manager[0xb];
  }
  else {
    manager[0x3b] = 0;
    callback = *(void (**)(void))(*(int *)(manager + 0x30) + manager[8] * 0x10 + 4);
    if (callback != 0 && manager[8] < manager[0x3a]) {
      callback();
    }
  }
  return;
}

/* 0x08013894 - Recovered from Thumb. Clear the DC Power warning slot, then
 * delete the screen container's children. */
void clear_dc_power_screen(void)

{
  *dc_power_warning_dialog_slot_080126fc = 0;
  lv_obj_clean((lv_obj_t *)(*dc_power_screen_slot_0801ba34));
  return;
}

#endif
