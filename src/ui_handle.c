/*
 * Handle user interactions with settings and task menus. Apply edits through
 * the owning modules and use screens.c to build and refresh the UI.
 */

#include "ui_handle.h"

#include "charge_mgnt.h"
#include "lv_utils.h"
#include "nvm_config.h"
#include "screens.h"

/* Stock v2.17 routines retained for porting review. */
#if 0

/* 0x08026C68 - Dispatch keypad actions for the Task Parameters screen. */
void handle_task_parameters_input(void)

{
  int iVar1;
  int iVar2;
  undefined4 in_r3;
  undefined4 local_18;
  
  local_18 = in_r3;
  iVar1 = lv_list_get_btn_selected((lv_obj_t *)(*DAT_08026e80));
  iVar2 = DAT_08026ea8;
  if ((*DAT_08026e84 == '\a') && (*DAT_08026e88 != '\0')) {
    switch(*DAT_08026e88) {
    case '\x02':
      local_18 = 0x12;
      (**(code **)(*DAT_08026e80 + 0x1c))(*DAT_08026e80,0x11,&local_18);
      if (((DAT_08026e8c[4] == iVar1) && (DAT_08026e8c[4] == *DAT_08026e90)) &&
         (*DAT_08026e80 == *DAT_08026e94)) {
        lv_list_set_btn_selected((lv_obj_t *)(*DAT_08026e94),*DAT_08026e8c);
      }
      break;
    case '\x03':
      local_18 = 0x11;
      (**(code **)(*DAT_08026e80 + 0x1c))(*DAT_08026e80,0x11,&local_18);
      if (*DAT_08026e98 == '\0') {
        *DAT_08026e90 = iVar1;
        *DAT_08026e98 = '\x01';
      }
      if (((*DAT_08026e8c == iVar1) && (*DAT_08026e8c == *DAT_08026e90)) &&
         (*DAT_08026e80 == *DAT_08026e94)) {
        lv_list_set_btn_selected((lv_obj_t *)(*DAT_08026e94),DAT_08026e8c[4]);
      }
      break;
    case '\x04':
      local_18 = 10;
      lv_event_send(*DAT_08026e80,0);
      *DAT_08026e98 = '\0';
      break;
    case '\x05':
      if ((*(ushort *)(DAT_08026ea8 + 0xe) < 50000) && (*DAT_08026e9c == '\x02')) {
        *(short *)(DAT_08026ea8 + 0xe) = *(short *)(DAT_08026ea8 + 0xe) + 1000;
        lv_roller_set_selected((lv_obj_t *)(*DAT_08026e80),*(ushort *)(iVar2 + 0xe) / 100,0);
      }
      else if ((*(ushort *)(DAT_08026ea8 + 0x10) < 0x2d0) && (*DAT_08026e9c == '\x01')) {
        *(short *)(DAT_08026ea8 + 0x10) = *(short *)(DAT_08026ea8 + 0x10) + 10;
        lv_roller_set_selected((lv_obj_t *)(*DAT_08026e80),*(undefined2 *)(iVar2 + 0x10),0);
      }
      *keypad_hold_rearm_request_ptr_08026eac = 1;
      break;
    case '\x06':
      if ((*(short *)(DAT_08026ea8 + 0xe) == 0) || (*DAT_08026e9c != '\x02')) {
        if ((*(short *)(DAT_08026ea8 + 0x10) != 0) && (*DAT_08026e9c == '\x01')) {
          if (*(ushort *)(DAT_08026ea8 + 0x10) < 0xb) {
            *(undefined2 *)(DAT_08026ea8 + 0x10) = 0;
          }
          else {
            *(short *)(DAT_08026ea8 + 0x10) = *(short *)(DAT_08026ea8 + 0x10) + -10;
          }
          lv_roller_set_selected((lv_obj_t *)(*DAT_08026e80),*(undefined2 *)(DAT_08026ea8 + 0x10),0);
        }
      }
      else {
        if (*(ushort *)(DAT_08026ea8 + 0xe) < 0x3e9) {
          *(undefined2 *)(DAT_08026ea8 + 0xe) = 0;
        }
        else {
          *(short *)(DAT_08026ea8 + 0xe) = *(short *)(DAT_08026ea8 + 0xe) + -1000;
        }
        lv_roller_set_selected((lv_obj_t *)(*DAT_08026e80),*(ushort *)(DAT_08026ea8 + 0xe) / 100,0);
      }
      *keypad_hold_rearm_request_ptr_08026eac = 1;
      break;
    case '\a':
      if (*DAT_08026e9c == '\0') {
        (**(code **)(DAT_08026ea0 + 0x1c))();
        *DAT_08026e84 = '\x04';
        *DAT_08026ea4 = 1;
      }
    }
    if ((*DAT_08026e88 == '\x03') || (*DAT_08026e88 == '\x02')) {
      realign_end_of_charge_value_labels(*DAT_08026eb0);
    }
    iVar2 = lv_list_get_btn_selected((lv_obj_t *)(*DAT_08026e94));
    *DAT_08026e90 = iVar2;
  }
  return;
}

/* 0x0802628C - Dispatch keypad actions for screen 4. Wrap selection between the first and last rows. */
void handle_system_settings_menu_input(undefined4 keypad_data)

{
  undefined1 *flag_slot;
  int selected_row;
  undefined4 in_r3;
  int incoming_r4; /* Read before assignment in Thumb. The keypad caller
                      * holds keypad_data in r4 at 0x0802C6B2. */
  uint row_hint;
  undefined4 lv_key;
  
  lv_key = in_r3;
  selected_row = lv_list_get_btn_selected((lv_obj_t *)(*system_settings_active_list_slot_080263e4));
  if ((*active_screen_id_ptr_080263e8 == '\x04') && (*key_action_ptr_080263ec != '\0')) {
    switch(*key_action_ptr_080263ec) {
    case '\x02':
    case '\x05':
      lv_key = 0x12; /* LV_KEY_DOWN via the list control signal. */
      (**(code **)(*system_settings_active_list_slot_080263e4 + 0x1c))(*system_settings_active_list_slot_080263e4,0x11,&lv_key);
      if (((system_settings_row_slots_080263f0[9] == selected_row) && (system_settings_row_slots_080263f0[9] == *system_settings_previous_selection_slot_080263f4)) &&
         (*system_settings_active_list_slot_080263e4 == *system_settings_list_slot_080263f8)) {
        lv_list_set_btn_selected((lv_obj_t *)(*system_settings_list_slot_080263f8),*system_settings_row_slots_080263f0);
      }
      row_hint = incoming_r4 + 1U & 0xff;
      if (9 < row_hint) {
        row_hint = 0;
      }
      refresh_system_settings_menu_highlight(row_hint);
      break;
    case '\x03':
    case '\x06':
      if (incoming_r4 == 0) {
        row_hint = 9;
      }
      else {
        row_hint = incoming_r4 - 1U & 0xff;
      }
      lv_key = 0x11; /* LV_KEY_UP via the list control signal. */
      (**(code **)(*system_settings_active_list_slot_080263e4 + 0x1c))(*system_settings_active_list_slot_080263e4,0x11,&lv_key);
      if (*system_settings_selection_seeded_flag_ptr_080263fc == '\0') {
        *system_settings_previous_selection_slot_080263f4 = selected_row;
        *system_settings_selection_seeded_flag_ptr_080263fc = '\x01';
      }
      if (((*system_settings_row_slots_080263f0 == selected_row) && (*system_settings_row_slots_080263f0 == *system_settings_previous_selection_slot_080263f4)) &&
         (*system_settings_active_list_slot_080263e4 == *system_settings_list_slot_080263f8)) {
        lv_list_set_btn_selected((lv_obj_t *)(*system_settings_list_slot_080263f8),system_settings_row_slots_080263f0[9]);
      }
      refresh_system_settings_menu_highlight(row_hint);
      break;
    case '\x04':
      lv_key = 10;
      lv_event_send(*system_settings_active_list_slot_080263e4,0,0);
      *system_settings_selection_seeded_flag_ptr_080263fc = '\0';
      flag_slot = DAT_08026400;
      *DAT_08026400 = 1;
      if (6 < incoming_r4) {
        *flag_slot = 0;
      }
      break;
    case '\a':
      if (*system_settings_last_opened_row_ptr_08026404 == '\n') {
        lv_event_send(*system_settings_active_list_slot_080263e4,0,0);
      }
      else {
        (**(code **)(screen_manager_ptr_08026408 + 0x1c))();
        *active_screen_id_ptr_080263e8 = '\x01';
        if (*(char *)(screen_manager_ptr_08026408 + 0xb) != '\x01') {
          *(undefined1 *)(screen_manager_ptr_08026408 + 0xb) = 1;
        }
      }
    }
    selected_row = lv_list_get_btn_selected((lv_obj_t *)(*system_settings_list_slot_080263f8));
    *system_settings_previous_selection_slot_080263f4 = selected_row;
  }
  return;
}

/* 0x08025024 - Dispatch keypad actions for the DC Input Source screen. */
void handle_dc_input_source_menu_input(undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  int iVar1;
  int iVar2;
  int iVar3;
  undefined4 uVar4;
  undefined4 local_14;
  
  local_14 = param_4;
  iVar3 = lv_list_get_btn_selected((lv_obj_t *)(*DAT_08025418));
  iVar2 = DAT_08025590;
  iVar1 = DAT_08025428;
  if ((*DAT_0802541c == '\x0f') && (*DAT_08025420 != '\0')) {
    switch(*DAT_08025420) {
    case '\x02':
      if (*DAT_08025424 == '\x01') {
        if (*(byte *)(DAT_08025428 + 0x21) < *DAT_0802542c) {
          *(char *)(DAT_08025428 + 0x21) = *(char *)(DAT_08025428 + 0x21) + '\x01';
        }
        lv_list_set_btn_selected((lv_obj_t *)(*DAT_08025434),
                     *(undefined4 *)(DAT_08025430 + (uint)*(byte *)(DAT_08025428 + 0x21) * 4));
      }
      else if (*DAT_08025424 == '\x03') {
        *(int *)(DAT_08025428 + 0x14) = *(int *)(DAT_08025428 + 0x14) + 100;
        if (24000 < *(uint *)(iVar1 + 0x14)) {
          *(undefined4 *)(DAT_08025428 + 0x14) = 24000;
        }
        iVar1 = DAT_08025428;
        if ((uint)*(ushort *)(DAT_08025438 + 8) < *(uint *)(DAT_08025428 + 0x14)) {
          if (*(ushort *)(DAT_08025438 + 8) < 0x2711) {
            *(undefined4 *)(DAT_08025428 + 0x14) = 10000;
          }
          else {
            *(uint *)(DAT_08025428 + 0x14) = *(ushort *)(DAT_08025438 + 8) / 100;
            *(int *)(DAT_08025428 + 0x14) = *(int *)(iVar1 + 0x14) * 100;
          }
        }
        lv_roller_set_selected((lv_obj_t *)(*DAT_0802543c),(*(int *)(DAT_08025428 + 0x14) - 10000U) / 100 & 0xffff,0);
      }
      else {
        local_14 = 0x12;
        (**(code **)(*DAT_08025440 + 0x1c))(*DAT_08025440,0x11,&local_14);
        if (((DAT_08025444[3] == iVar3) && (DAT_08025444[3] == *DAT_08025448)) &&
           (*DAT_08025440 == *DAT_08025418)) {
          lv_list_set_btn_selected((lv_obj_t *)(*DAT_08025418),*DAT_08025444);
        }
        refresh_dc_input_source_menu_highlight();
      }
      break;
    case '\x03':
      if (*DAT_08025424 == '\x01') {
        if (*(char *)(DAT_08025428 + 0x21) != '\0') {
          *(char *)(DAT_08025428 + 0x21) = *(char *)(DAT_08025428 + 0x21) + -1;
        }
        lv_list_set_btn_selected((lv_obj_t *)(*DAT_08025434),
                     *(undefined4 *)(DAT_08025430 + (uint)*(byte *)(DAT_08025428 + 0x21) * 4));
      }
      else if (*DAT_08025424 == '\x03') {
        *(int *)(DAT_08025428 + 0x14) = *(int *)(DAT_08025428 + 0x14) + -100;
        if (*(uint *)(iVar1 + 0x14) < 10000) {
          *(undefined4 *)(DAT_08025428 + 0x14) = 10000;
        }
        lv_roller_set_selected((lv_obj_t *)(*DAT_0802543c),(*(int *)(DAT_08025428 + 0x14) - 10000U) / 100 & 0xffff,0);
      }
      else {
        local_14 = 0x11;
        (**(code **)(*DAT_08025440 + 0x1c))
                  (*DAT_08025440,0x11,&local_14,*(code **)(*DAT_08025440 + 0x1c),param_3);
        if (*DAT_0802544c == '\0') {
          *DAT_08025448 = iVar3;
          *DAT_0802544c = '\x01';
        }
        if (((*DAT_08025444 == iVar3) && (*DAT_08025444 == *DAT_08025448)) &&
           (*DAT_08025440 == *DAT_08025418)) {
          lv_list_set_btn_selected((lv_obj_t *)(*DAT_08025418),DAT_08025444[3]);
        }
        refresh_dc_input_source_menu_highlight();
      }
      break;
    case '\x04':
      if (*DAT_08025424 == '\x01') {
        if (*(char *)(DAT_08025428 + 0x21) == '\0') {
          *(undefined4 *)(DAT_08025428 + 0x14) = 10000;
          *(undefined4 *)(iVar1 + 4) = *(undefined4 *)(secondary_settings_defaults_ptr_08025450 + 4);
        }
        lv_label_set_text_fmt((lv_obj_t *)(*DAT_08025460),&DAT_0802545c,
                     *(undefined4 *)
                      (DAT_08025458 + (uint)*(byte *)*DAT_08025454 * 0xc +
                      (uint)*(byte *)(DAT_08025428 + 0x21) * 4));
        *DAT_08025440 = *DAT_08025418;
        lv_obj_del((lv_obj_t *)(*DAT_08025434));
        *DAT_08025434 = 0;
        *DAT_08025424 = '\0';
        clear_dc_input_source_screen();
        initialize_dc_input_source_screen();
      }
      else {
        lv_event_send(*DAT_08025440,0);
      }
      break;
    case '\x05':
      if (*DAT_08025424 == '\x01') {
        if (*(byte *)(DAT_08025428 + 0x21) < *DAT_0802542c) {
          *(char *)(DAT_08025428 + 0x21) = *(char *)(DAT_08025428 + 0x21) + '\x01';
        }
        lv_list_set_btn_selected((lv_obj_t *)(*DAT_08025434),
                     *(undefined4 *)(DAT_08025430 + (uint)*(byte *)(DAT_08025428 + 0x21) * 4));
      }
      else if (*DAT_08025424 == '\x02') {
        *(int *)(DAT_08025428 + 4) = *(int *)(DAT_08025428 + 4) + 0x14;
        if (200 < *(uint *)(iVar1 + 4)) {
          *(undefined4 *)(iVar1 + 4) = 200;
        }
        lv_roller_set_selected((lv_obj_t *)(*DAT_0802543c),(*(int *)(DAT_08025428 + 4) - 100U) / 5 & 0xffff,0);
      }
      else if (*DAT_08025424 == '\x03') {
        *(int *)(DAT_08025428 + 0x14) = *(int *)(DAT_08025428 + 0x14) + 500;
        if (24000 < *(uint *)(iVar1 + 0x14)) {
          *(undefined4 *)(DAT_08025428 + 0x14) = 24000;
        }
        iVar1 = DAT_08025428;
        if ((uint)*(ushort *)(DAT_08025438 + 8) < *(uint *)(DAT_08025428 + 0x14)) {
          if (*(ushort *)(DAT_08025438 + 8) < 0x2711) {
            *(undefined4 *)(DAT_08025428 + 0x14) = 10000;
          }
          else {
            *(uint *)(DAT_08025428 + 0x14) = *(ushort *)(DAT_08025438 + 8) / 100;
            *(int *)(DAT_08025428 + 0x14) = *(int *)(iVar1 + 0x14) * 100;
          }
        }
        lv_roller_set_selected((lv_obj_t *)(*DAT_0802543c),(*(int *)(DAT_08025428 + 0x14) - 10000U) / 100 & 0xffff,0);
      }
      *keypad_hold_rearm_request_ptr_08025464 = 1;
      break;
    case '\x06':
      if (*DAT_0802558c == '\x01') {
        if (*(char *)(DAT_08025590 + 0x21) != '\0') {
          *(char *)(DAT_08025590 + 0x21) = *(char *)(DAT_08025590 + 0x21) + -1;
        }
        lv_list_set_btn_selected((lv_obj_t *)(*DAT_08025598),
                     *(undefined4 *)(DAT_08025594 + (uint)*(byte *)(DAT_08025590 + 0x21) * 4));
      }
      else if (*DAT_0802558c == '\x02') {
        *(int *)(DAT_08025590 + 4) = *(int *)(DAT_08025590 + 4) + -0x14;
        if (*(uint *)(iVar2 + 4) < 100) {
          *(undefined4 *)(iVar2 + 4) = 100;
        }
        lv_roller_set_selected((lv_obj_t *)(*DAT_0802559c),(*(int *)(DAT_08025590 + 4) - 100U) / 5 & 0xffff,0);
      }
      else if (*DAT_0802558c == '\x03') {
        *(int *)(DAT_08025590 + 0x14) = *(int *)(DAT_08025590 + 0x14) + -500;
        if (*(uint *)(iVar2 + 0x14) < 10000) {
          *(undefined4 *)(DAT_08025590 + 0x14) = 10000;
        }
        lv_roller_set_selected((lv_obj_t *)(*DAT_0802559c),(*(int *)(DAT_08025590 + 0x14) - 10000U) / 100 & 0xffff,0);
      }
      *keypad_hold_rearm_request_ptr_080255a0 = 1;
      break;
    case '\a':
      if (*DAT_08025424 == '\x01') {
        if (*(char *)(DAT_08025428 + 0x21) == '\0') {
          *(undefined4 *)(DAT_08025428 + 0x14) = 10000;
          *(undefined4 *)(iVar1 + 4) = *(undefined4 *)(secondary_settings_defaults_ptr_08025450 + 4);
        }
        lv_label_set_text_fmt((lv_obj_t *)(*DAT_08025460),&DAT_0802545c,
                     *(undefined4 *)
                      (DAT_08025458 + (uint)*(byte *)*DAT_08025454 * 0xc +
                      (uint)*(byte *)(DAT_08025428 + 0x21) * 4));
        *DAT_08025440 = *DAT_08025418;
        lv_obj_del((lv_obj_t *)(*DAT_08025434));
        *DAT_08025434 = 0;
        *DAT_08025424 = '\0';
        clear_dc_input_source_screen();
        initialize_dc_input_source_screen();
      }
      else {
        lv_event_send(*DAT_08025440,0);
      }
    }
    uVar4 = lv_list_get_btn_selected((lv_obj_t *)(*DAT_080255a4));
    *DAT_080255a8 = uVar4;
    if ((*DAT_080255ac == '\x03') || (*DAT_080255ac == '\x02')) {
      lv_obj_align((lv_obj_t *)(*DAT_080255b4),(lv_obj_t *)(*DAT_080255b0),8,0xfffffffa,0);
      lv_obj_align((lv_obj_t *)(*DAT_080255b8),(lv_obj_t *)(DAT_080255b0[1]),8,0xfffffffa,0);
      if (*DAT_080255bc != 0) {
        lv_obj_align((lv_obj_t *)(*DAT_080255bc),(lv_obj_t *)(DAT_080255b0[2]),8,0xfffffffa,0);
      }
    }
  }
  return;
}

void leave_charge_setting_screen(void)

{
  *DAT_08020b74 = 0;
  (**(code **)(DAT_08020b78 + 0x1c))();
  if ((*(char *)(DAT_08020b78 + 0xb) != '\x01') || (*(char *)(DAT_08020b78 + 0xb) != '\x02')) {
    if (*(char *)(DAT_08020b78 + 9) == '\x02') {
      *(undefined1 *)(DAT_08020b78 + 0xb) = 2;
    }
    else {
      *(undefined1 *)(DAT_08020b78 + 0xb) = 1;
    }
  }
  return;
}

/* 0x0801F638 - Dispatch keypad actions for screen 5 and its setting editors. */
void handle_preference_menu_input(void)

{
  int iVar1;
  undefined4 in_r3;
  undefined4 local_18;
  
  local_18 = in_r3;
  iVar1 = lv_list_get_btn_selected((lv_obj_t *)(*DAT_0801f7ac));
  if ((*DAT_0801f7b0 == '\x05') && (*DAT_0801f7b4 != '\0')) {
    switch(*DAT_0801f7b4) {
    case '\x02':
      local_18 = 0x12;
      (**(code **)(*DAT_0801f7ac + 0x1c))(*DAT_0801f7ac,0x11,&local_18);
      if (*DAT_0801f7b8 == '\0') {
        if (((DAT_0801f7bc[5] == iVar1) && (DAT_0801f7bc[5] == *DAT_0801f7c0)) &&
           (*DAT_0801f7ac == *DAT_0801f7c4)) {
          lv_list_set_btn_selected((lv_obj_t *)(*DAT_0801f7c4),*DAT_0801f7bc);
        }
        refresh_preference_menu_highlight();
      }
      break;
    case '\x03':
      local_18 = 0x11;
      (**(code **)(*DAT_0801f7ac + 0x1c))(*DAT_0801f7ac,0x11,&local_18);
      if (*DAT_0801f7c8 == '\0') {
        *DAT_0801f7c0 = iVar1;
        *DAT_0801f7c8 = '\x01';
      }
      if (*DAT_0801f7b8 == '\0') {
        if (((*DAT_0801f7bc == iVar1) && (*DAT_0801f7bc == *DAT_0801f7c0)) &&
           (*DAT_0801f7ac == *DAT_0801f7c4)) {
          lv_list_set_btn_selected((lv_obj_t *)(*DAT_0801f7c4),DAT_0801f7bc[5]);
        }
        refresh_preference_menu_highlight();
      }
      break;
    case '\x04':
      lv_event_send(*DAT_0801f7ac,0);
      *DAT_0801f7c8 = '\0';
      break;
    case '\x05':
      local_18 = 0x12;
      (**(code **)(*DAT_0801f7ac + 0x1c))(*DAT_0801f7ac,0x11,&local_18);
      *keypad_hold_rearm_request_ptr_0801f7d4 = 1;
      break;
    case '\x06':
      local_18 = 0x11;
      (**(code **)(*DAT_0801f7ac + 0x1c))(*DAT_0801f7ac,0x11,&local_18);
      *keypad_hold_rearm_request_ptr_0801f7d4 = 1;
      break;
    case '\a':
      if (*DAT_0801f7b8 == '\0') {
        (**(code **)(DAT_0801f7cc + 0x1c))();
        *DAT_0801f7b0 = '\x04';
        *DAT_0801f7d0 = 1;
      }
    }
    if ((*DAT_0801f7b4 == '\x03') || (*DAT_0801f7b4 == '\x02')) {
      realign_preference_value_labels(*DAT_0801f7d8);
    }
    iVar1 = lv_list_get_btn_selected((lv_obj_t *)(*DAT_0801f7c4));
    *DAT_0801f7c0 = iVar1;
  }
  return;
}

/* Dispatch keypad input on the main charger screen. */
undefined4 handle_main_charger_screen_input(int key_action)

{
  int iVar1;
  undefined4 uVar2;
  bool bVar3;
  
  iVar1 = is_nickel_chemistry_selected();
  if (((iVar1 != 0) && (DAT_0801d378[0xb] != '\x02')) && (DAT_0801d378[0xb] != '\x03')) {
    *DAT_0801d37c = '\0';
  }
  if (((byte)DAT_0801d378[2] < 4) || (DAT_0801d378[2] == '\x06')) {
    *DAT_0801d37c = '\0';
  }
  if (*DAT_0801d380 != '\0') {
    *DAT_0801d380 = '\0';
    clear_main_charger_screen();
    initialize_main_charger_screen();
  }
  if ((*active_screen_id_ptr_0801d384 == '\x01') && (key_action != 0)) {
    bVar3 = *startup_warning_active_ptr_0801d388 == '\0';
    do {
      if (!bVar3) {
        if (((*DAT_0801d38c != '\0') &&
            ((uint)*(ushort *)(DAT_0801d3b8 + 8) < *(uint *)(DAT_0801d3bc + 0x14))) &&
           (key_action == 7)) {
          dismiss_dashboard_overlays_on_key();
          *active_screen_id_ptr_0801d384 = '\x04';
          (**(code **)(DAT_0801d39c + 0x18))(*active_screen_id_ptr_0801d384);
          return 0;
        }
        goto LAB_0801d352;
      }
      bVar3 = *DAT_0801d38c == '\0';
    } while (!bVar3);
    if ((*(char *)(DAT_0801d390 + 0x144) == '\x01') &&
       (((key_action == 3 || (key_action == 7)) || (key_action == 8)))) {
      uVar2 = 0;
    }
    else {
      switch(key_action) {
      case B6NEO_KEY_PC14_TAP: /* Minus. Idle lithium stays on the dashboard. */
        if (*(char *)(DAT_0801d390 + 0x144) == '\0') {
          iVar1 = is_nickel_cycle_task_selected();
          if (iVar1 != 0) {
            *DAT_0801d37c = *DAT_0801d37c == '\0';
          }
        }
        else {
          dismiss_stop_confirmation_dialog();
        }
        break;
      case B6NEO_KEY_PA10_TAP: /* Plus opens Cell Monitor (normally at Cell Voltage). */
        if (*(char *)(DAT_0801d394 + 1) == -2) {
          *DAT_0801d398 = 1;
        }
        *active_screen_id_ptr_0801d384 = '\x02';
        (**(code **)(DAT_0801d39c + 0x18))(*active_screen_id_ptr_0801d384);
        break;
      case B6NEO_KEY_PC15_TAP: /* Enter */
        if (*DAT_0801d378 == '\0') {
          *DAT_0801d3a0 = *DAT_0801d3a0 + 1;
        }
        if (*(char *)(DAT_0801d390 + 0x144) == '\0') {
          if (*(char *)(DAT_0801d394 + 1) == -0x56) {
            *(undefined1 *)(DAT_0801d394 + 1) = 0;
            *DAT_0801d378 = '\0';
            key_action = 1;
          }
          else if ((*(char *)(DAT_0801d394 + 1) == -0x56) || (*DAT_0801d378 == '\x01')) {
            uVar2 = update_stop_confirm_dialog((lv_obj_t *)(*DAT_0801d3a8),*DAT_0801d3a4);
            *(undefined4 *)(DAT_0801d390 + 300) = uVar2;
          }
          else if (*(char *)(DAT_0801d394 + 1) == -2) {
            *(undefined1 *)(DAT_0801d394 + 1) = 0;
            *DAT_0801d378 = '\0';
            key_action = 1;
          }
          else if ((*DAT_0801d378 == '\0') && (1 < *DAT_0801d3a0)) {
            *active_screen_id_ptr_0801d384 = '\x03';
            (**(code **)(DAT_0801d39c + 0x18))(*active_screen_id_ptr_0801d384);
          }
        }
        else {
          *DAT_0801d3a0 = 1;
          dismiss_stop_confirmation_dialog();
          *(undefined1 *)(DAT_0801d394 + 1) = 0;
          *DAT_0801d378 = '\0';
          key_action = 1;
        }
        if (*DAT_0801d3ac < 0xb) {
          *DAT_0801d3ac = 0xb;
        }
        break;
      case 7:
        *active_screen_id_ptr_0801d384 = '\x04';
        (**(code **)(DAT_0801d39c + 0x18))(*active_screen_id_ptr_0801d384);
        break;
      case 8:
        *active_screen_id_ptr_0801d384 = '\t';
        (**(code **)(DAT_0801d39c + 0x18))(9);
        *DAT_0801d378 = '\0';
        key_action = 1;
      }
      if (key_action == 1) {
        iVar1 = is_dc_power_mode();
        if (iVar1 != 0) {
          set_dashboard_battery_widgets_hidden(DAT_0801d3b4,DAT_0801d3b0,0);
          *DAT_0801d380 = '\x01';
        }
        stop_charger_output_and_clear_mode();
      }
      clear_session_measurements_on_fault();
LAB_0801d352:
      iVar1 = dismiss_dashboard_overlays_on_key();
      if (iVar1 == 1) {
        *DAT_0801d3a0 = 0;
        clear_main_charger_screen();
        initialize_main_charger_screen();
        refresh_main_charger_readouts();
      }
      uVar2 = 1;
    }
  }
  else {
    uVar2 = 0;
  }
  return uVar2;
}

/* Handle the Cell Monitor keys. For normal lithium navigation, + advances the page,
 * and - returns to the dashboard. The last + also returns to the dashboard. */
undefined4 handle_cell_monitor_input(int key_action)

{
  bool bVar1;
  byte *page_index;
  undefined4 uVar3;
  
  bVar1 = false;
  if ((*active_screen_id_ptr_0801ccc8 == '\x02') && (key_action != 0)) {
    /* A key ends the automatic startup PD preview and resets the page index. */
    if (*startup_pd_preview_active_ptr_0801cccc != '\0') {
      *cell_monitor_page_ptr_0801ccd0 = 0;
      *startup_pd_preview_active_ptr_0801cccc = '\0';
      return_from_cell_monitor();
    }
    page_index = cell_monitor_page_ptr_0801ccd0;
    if ((*DAT_0801ccd4 == '\0') && (*DAT_0801ccd8 != '\x03')) {
      if ((*(char *)(DAT_0801ccdc + 0x144) == '\x01') &&
         (((key_action == 3 || (key_action == 7)) || (key_action == 9)))) {
        return 0;
      }
      switch(key_action) {
      case B6NEO_KEY_PC14_TAP: /* Minus returns to the dashboard. */
        if (*(char *)(DAT_0801ccdc + 0x144) == '\0') {
          *cell_monitor_page_ptr_0801ccd0 = 0;
          return_from_cell_monitor();
        }
        else {
          dismiss_stop_confirmation_dialog();
        }
        break;
      case B6NEO_KEY_PA10_TAP: /* Plus cycles Cell Voltage, Batt IR and input. */
        *cell_monitor_page_ptr_0801ccd0 = *cell_monitor_page_ptr_0801ccd0 + 1;
        if (2 < *page_index) {
          *page_index = 0;
          return_from_cell_monitor();
        }
        break;
      case B6NEO_KEY_PC15_TAP: /* Enter */
        if (*(char *)(DAT_0801ccdc + 0x144) == '\0') {
          if (*(char *)(DAT_0801cce0 + 1) == -0x56) {
            *(undefined1 *)(DAT_0801cce0 + 1) = 0;
            *DAT_0801cce4 = '\0';
            bVar1 = true;
          }
          else if ((*(char *)(DAT_0801cce0 + 1) == -0x56) || (*DAT_0801cce4 == '\x01')) {
            uVar3 = update_stop_confirm_dialog((lv_obj_t *)(*DAT_0801ccec),*DAT_0801cce8);
            *(undefined4 *)(DAT_0801ccdc + 300) = uVar3;
          }
          else if (*(char *)(DAT_0801cce0 + 1) == -2) {
            *(undefined1 *)(DAT_0801cce0 + 1) = 0;
            *DAT_0801cce4 = '\0';
            bVar1 = true;
          }
          else if (*DAT_0801cce4 == '\0') {
            *active_screen_id_ptr_0801ccc8 = '\x03';
            (**(code **)(DAT_0801ccf0 + 0x18))(*active_screen_id_ptr_0801ccc8);
          }
        }
        else {
          dismiss_stop_confirmation_dialog();
          *(undefined1 *)(DAT_0801cce0 + 1) = 0;
          *DAT_0801cce4 = '\0';
          bVar1 = true;
        }
        if (*DAT_0801ccf4 < 0xb) {
          *DAT_0801ccf4 = 0xb;
        }
        break;
      case 7:
        break;
      case 9:
        if ((*(char *)(DAT_0801cce0 + 0x4a) == '\0') || (*(char *)(DAT_0801cce0 + 2) != '\x06')) {
          if ((*(char *)(DAT_0801cce0 + 2) == '\0') && (0x9c4 < *(ushort *)(DAT_0801cce0 + 0x30))) {
            *active_screen_id_ptr_0801ccc8 = '\n';
            (**(code **)(DAT_0801ccf0 + 0x18))(10);
            *DAT_0801cce4 = '\0';
            bVar1 = true;
            *(undefined1 *)(DAT_0801cce0 + 0xa7) = 1;
            *DAT_0801ccf8 = 2;
          }
        }
        else {
          *active_screen_id_ptr_0801ccc8 = '\n';
          (**(code **)(DAT_0801ccf0 + 0x18))(10);
          *DAT_0801cce4 = '\0';
          bVar1 = true;
          *(undefined1 *)(DAT_0801cce0 + 0xa7) = 0;
          *DAT_0801ccf8 = 7;
        }
      }
      if (bVar1) {
        stop_charger_output_and_clear_mode();
        clear_session_measurements_on_fault();
      }
    }
    dismiss_dashboard_overlays_on_key();
    uVar3 = 1;
  }
  else {
    uVar3 = 0;
  }
  return uVar3;
}

/* 0x0800D1B4 - Dispatch physical keys on Charge Setting (screen 3).
 * Forward navigation to the active list or roller. Wrap at the first and
 * Back rows, commit the active selection on Enter, and dismiss cutoff warnings.
 * Hold actions can move a current picker by 500 mA. */
void handle_charge_setting_keypad(void)

{
  int iVar1;
  undefined4 in_r3;
  uint chemistry_index;
  undefined4 lvgl_key;

  chemistry_index = (uint)*(byte *)(battery_task_settings_addr_0800d4ac + 2);
  lvgl_key = in_r3;
  iVar1 = lv_list_get_btn_selected((lv_obj_t *)(*charge_setting_list_slot_0800d4b0));
  if ((*active_screen_id_ptr_0800d4b4 == '\x03') && (*key_action_ptr_0800d4b8 != '\0')) {
    if (*cutoff_warning_dialog_slot_0800d4bc == 0) {
      switch(*key_action_ptr_0800d4b8) {
      case '\x02':
        lvgl_key = 0x12;
        if (*charge_setting_roller_open_ptr_0800d4c0 == '\0') {
          (**(code **)(*charge_setting_key_target_slot_0800d4c4 + 0x1c))(*charge_setting_key_target_slot_0800d4c4,0x11,&lvgl_key);
          if (((charge_setting_row_slots_0800d4c8[10] == iVar1) && (charge_setting_row_slots_0800d4c8[10] == *charge_setting_previous_selection_slot_0800d4cc)) &&
             (*charge_setting_key_target_slot_0800d4c4 == *charge_setting_list_slot_0800d4b0)) {
            lv_list_set_btn_selected((lv_obj_t *)(*charge_setting_list_slot_0800d4b0),*charge_setting_row_slots_0800d4c8);
          }
          refresh_charge_setting_menu_highlight();
        }
        else {
          (**(code **)(*charge_setting_key_target_slot_0800d4c4 + 0x1c))(*charge_setting_key_target_slot_0800d4c4,0x11,&lvgl_key);
        }
        break;
      case '\x03':
        lvgl_key = 0x11;
        if (*charge_setting_navigation_latched_ptr_0800d4d8 == '\0') {
          *charge_setting_previous_selection_slot_0800d4cc = iVar1;
          *charge_setting_navigation_latched_ptr_0800d4d8 = '\x01';
        }
        if (*charge_setting_roller_open_ptr_0800d4c0 == '\0') {
          (**(code **)(*charge_setting_key_target_slot_0800d4c4 + 0x1c))(*charge_setting_key_target_slot_0800d4c4,0x11,&lvgl_key);
          if (((*charge_setting_row_slots_0800d4c8 == iVar1) && (*charge_setting_row_slots_0800d4c8 == *charge_setting_previous_selection_slot_0800d4cc)) &&
             (*charge_setting_key_target_slot_0800d4c4 == *charge_setting_list_slot_0800d4b0)) {
            lv_list_set_btn_selected((lv_obj_t *)(*charge_setting_list_slot_0800d4b0),charge_setting_row_slots_0800d4c8[10]);
          }
          refresh_charge_setting_menu_highlight();
        }
        else {
          (**(code **)(*charge_setting_key_target_slot_0800d4c4 + 0x1c))(*charge_setting_key_target_slot_0800d4c4,0x11,&lvgl_key);
        }
        break;
      case '\x04':
        lv_event_send(*charge_setting_key_target_slot_0800d4c4,0);
        *charge_setting_navigation_latched_ptr_0800d4d8 = '\0';
        break;
      case '\x05':
        /* This hold adds 500 mA in both current editors. Editor 7 also
         * writes the charge-current array in the Thumb code. */
        if (*charge_setting_roller_open_ptr_0800d4c0 == '\x01') {
          *keypad_hold_rearm_request_ptr_0800d4d0 = 1;
          if (*charge_setting_open_editor_id_ptr_0800d4d4 == '\x06') {
            iVar1 = battery_task_settings_addr_0800d4ac + 0x1e;
            *(short *)(iVar1 + chemistry_index * 2) = *(short *)(battery_task_settings_addr_0800d4ac + 0x1e + chemistry_index * 2) + 500;
            if (10000 < *(ushort *)(iVar1 + chemistry_index * 2)) {
              *(undefined2 *)(battery_task_settings_addr_0800d4ac + 0x1e + chemistry_index * 2) = 10000;
            }
            lv_roller_set_selected((lv_obj_t *)(*charge_setting_key_target_slot_0800d4c4),*(ushort *)(battery_task_settings_addr_0800d4ac + 0x1e + chemistry_index * 2) / 100,0);
          }
          else if (*charge_setting_open_editor_id_ptr_0800d4d4 == '\a') {
            iVar1 = battery_task_settings_addr_0800d4ac + 0x1e;
            *(short *)(iVar1 + chemistry_index * 2) = *(short *)(battery_task_settings_addr_0800d4ac + 0x1e + chemistry_index * 2) + 500;
            if (10000 < *(ushort *)(iVar1 + chemistry_index * 2)) {
              *(undefined2 *)(battery_task_settings_addr_0800d4ac + 0x1e + chemistry_index * 2) = 10000;
            }
            lv_roller_set_selected((lv_obj_t *)(*charge_setting_key_target_slot_0800d4c4),*(ushort *)(battery_task_settings_addr_0800d4ac + 0x1e + chemistry_index * 2) / 100,0);
          }
          else {
            lvgl_key = 0x12;
            (**(code **)(*charge_setting_key_target_slot_0800d4c4 + 0x1c))(*charge_setting_key_target_slot_0800d4c4,0x11,&lvgl_key);
          }
        }
        break;
      case '\x06':
        /* This hold subtracts 500 mA from the current array for the open editor. */
        if (*charge_setting_roller_open_ptr_0800d4c0 == '\x01') {
          *keypad_hold_rearm_request_ptr_0800d4d0 = 1;
          if (*charge_setting_open_editor_id_ptr_0800d4d4 == '\x06') {
            if (*(ushort *)(battery_task_settings_addr_0800d4ac + 0x1e + chemistry_index * 2) < 0x1f5) {
              *(undefined2 *)(battery_task_settings_addr_0800d4ac + 0x1e + chemistry_index * 2) = 0;
            }
            else {
              *(short *)(battery_task_settings_addr_0800d4ac + 0x1e + chemistry_index * 2) =
                   *(short *)(battery_task_settings_addr_0800d4ac + 0x1e + chemistry_index * 2) + -500;
            }
            lv_roller_set_selected((lv_obj_t *)(*charge_setting_key_target_slot_0800d4c4),*(ushort *)(battery_task_settings_addr_0800d4ac + 0x1e + chemistry_index * 2) / 100,0);
          }
          else if (*charge_setting_open_editor_id_ptr_0800d4d4 == '\a') {
            if (*(ushort *)(battery_task_settings_addr_0800d4ac + 0x2c + chemistry_index * 2) < 0x1f5) {
              *(undefined2 *)(battery_task_settings_addr_0800d4ac + 0x2c + chemistry_index * 2) = 0;
            }
            else {
              *(short *)(battery_task_settings_addr_0800d4ac + 0x2c + chemistry_index * 2) =
                   *(short *)(battery_task_settings_addr_0800d4ac + 0x2c + chemistry_index * 2) + -500;
            }
            lv_roller_set_selected((lv_obj_t *)(*charge_setting_key_target_slot_0800d4c4),*(ushort *)(battery_task_settings_addr_0800d4ac + 0x2c + chemistry_index * 2) / 100,0);
          }
          else {
            lvgl_key = 0x11;
            (**(code **)(*charge_setting_key_target_slot_0800d4c4 + 0x1c))(*charge_setting_key_target_slot_0800d4c4,0x11,&lvgl_key);
          }
        }
        break;
      case '\a':
        if (*charge_setting_roller_open_ptr_0800d4c0 == '\0') {
          leave_charge_setting_screen();
        }
      }
      if ((*key_action_ptr_0800d4b8 == '\x03') || (*key_action_ptr_0800d4b8 == '\x02')) {
        realign_charge_setting_row_labels(*charge_setting_screen_slot_0800d4dc);
      }
      iVar1 = lv_list_get_btn_selected((lv_obj_t *)(*charge_setting_list_slot_0800d4b0));
      *charge_setting_previous_selection_slot_0800d4cc = iVar1;
    }
    else {
      lv_obj_del((lv_obj_t *)(*cutoff_warning_dialog_slot_0800d4bc));
      *cutoff_warning_dialog_slot_0800d4bc = 0;
    }
  }
  return;
}

void charge_start_fault_event_cb(lv_obj_t *param_1,int param_2)

{
  if ((param_1 == *DAT_0800da40) && (param_2 == 0)) {
    lv_mbox_start_auto_close(param_1,0);
    *DAT_0800da48 = *DAT_0800da44;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_0800da4c = 0;
    *DAT_0800da50 = 0;
    if (*DAT_0800da54 == '\0') {
      if (*DAT_0800da58 != '\0') {
        *DAT_0800da58 = '\0';
      }
    }
    else {
      *DAT_0800da54 = '\0';
    }
  }
  return;
}

/* 0x0800FC00 - Load the chemistry/task preset. Condition shows volts or a negative delta-peak threshold in mV. */
void load_condition_preset_and_update_label(int param_1)

{
  int iVar1;
  int iVar2;
  uint uVar3;

  uVar3 = (uint)*(byte *)(DAT_0800fe48 + 2);
  iVar1 = is_battery_discharge_task_selected();
  if (6 < uVar3) {
    uVar3 = 0;
  }
  if (iVar1 == 1) {
    *(undefined2 *)(DAT_0800fe48 + uVar3 * 4 + 0x4c) =
         *(undefined2 *)
          (DAT_0800fe4c + uVar3 * 10 + (uint)*(byte *)(DAT_0800fe48 + uVar3 * 2 + 0x67) * 2);
  }
  else if ((uVar3 < 4) && (*(char *)(DAT_0800fe48 + 0xb) == '\x02')) {
    *(undefined2 *)(DAT_0800fe48 + 0x4a + uVar3 * 4 + iVar1 * 2) =
         *(undefined2 *)(DAT_0800fe48 + 0x7e + uVar3 * 2);
  }
  else {
    *(undefined2 *)(DAT_0800fe48 + 0x4a + uVar3 * 4 + iVar1 * 2) =
         *(undefined2 *)
          (DAT_0800fe50 + uVar3 * 0x5c +
          (uint)*(byte *)(DAT_0800fe48 + 0x66 + uVar3 * 2 + iVar1) * 2);
    if (uVar3 == 6) {
      *(undefined2 *)(DAT_0800fe48 + 0x62 + iVar1 * 2) =
           *(undefined2 *)
            (DAT_0800fe50 + 0x228 +
            (uint)*(byte *)(DAT_0800fe48 + 0x86 + (uint)*(byte *)(DAT_0800fe48 + 0xb)) * 2);
    }
  }
  if (iVar1 == 1) {
    if (uVar3 < 4) {
      if (*(ushort *)(DAT_0800fe4c + uVar3 * 10 + 8) < *(ushort *)(DAT_0800fe48 + uVar3 * 4 + 0x4c))
      {
        *(undefined2 *)(DAT_0800fe48 + uVar3 * 4 + 0x4c) =
             *(undefined2 *)(DAT_0800fe4c + uVar3 * 10 + 6);
      }
    }
    else if ((uVar3 == 6) && (*(ushort *)(DAT_0800fe4c + 0x40) < *(ushort *)(DAT_0800fe48 + 100))) {
      *(undefined2 *)(DAT_0800fe48 + 100) = *(undefined2 *)(DAT_0800fe4c + 0x3e);
    }
  }
  else if (uVar3 < 4) {
    if (*(char *)(DAT_0800fe48 + 0xb) != '\x02') {
      if (uVar3 == 0) {
        iVar2 = 10;
      }
      else if (uVar3 == 1) {
        iVar2 = 0x14;
      }
      else if (uVar3 == 2) {
        iVar2 = 0xc;
      }
      else {
        iVar2 = 0x19;
      }
      if (*(ushort *)(DAT_0800fe50 + uVar3 * 0x5c + iVar2 * 2) <
          *(ushort *)(DAT_0800fe48 + 0x4a + uVar3 * 4 + iVar1 * 2)) {
        *(undefined2 *)(DAT_0800fe48 + 0x4a + uVar3 * 4 + iVar1 * 2) =
             *(undefined2 *)(DAT_0800fe50 + uVar3 * 0x5c + 4);
      }
    }
  }
  else if ((uVar3 < 6) &&
          (*(ushort *)(DAT_0800fe50 + uVar3 * 0x5c + 0x12) <
           *(ushort *)(DAT_0800fe48 + 0x4a + uVar3 * 4 + iVar1 * 2))) {
    *(undefined2 *)(DAT_0800fe48 + 0x4a + uVar3 * 4 + iVar1 * 2) =
         *(undefined2 *)(DAT_0800fe50 + uVar3 * 0x5c + 6);
  }
  update_condition_preset_label_color();
  lv_obj_set_style_wrapper_4((lv_obj_t *)(*condition_value_label_slot_0800fe58),0,DAT_0800fe54);
  if (param_1 != 0) {
    iVar2 = is_nickel_chemistry_selected();
    if ((iVar2 == 0) || (iVar1 != 0)) {
      lv_label_set_text_fmt((lv_obj_t *)(*condition_value_label_slot_0800fe58),s__d__02dV_0800fe64,
                   *(ushort *)(DAT_0800fe48 + 0x4a + uVar3 * 4 + iVar1 * 2) / 1000,
                   ((uint)*(ushort *)(DAT_0800fe48 + 0x4a + uVar3 * 4 + iVar1 * 2) % 1000) / 10);
    }
    else {
      lv_label_set_text_fmt((lv_obj_t *)(*condition_value_label_slot_0800fe58),&DAT_0800fe5c,*(undefined2 *)(DAT_0800fe48 + 0x4a + uVar3 * 4));
    }
  }
  return;
}

/* 0x0801230C - Dispatch keypad actions for the DC Power screen. */
void handle_dc_power_menu_input(void)

{
  int iVar1;
  int iVar2;
  undefined4 uVar3;
  undefined4 in_r3;
  undefined4 local_18;

  local_18 = in_r3;
  iVar2 = lv_list_get_btn_selected((lv_obj_t *)(*DAT_080126f0));
  iVar1 = DAT_08012704;
  if ((*DAT_080126f4 == '\v') && (*DAT_080126f8 != '\0')) {
    if (*dc_power_warning_dialog_slot_080126fc == 0) {
      switch(*DAT_080126f8) {
      case '\x02':
        if ((*DAT_08012708 == '\x01') && (*DAT_0801270c == '\x01')) {
          *(short *)(DAT_08012704 + 0x46) = *(short *)(DAT_08012704 + 0x46) + 100;
          if (*DAT_08012710 < (uint)*(ushort *)(iVar1 + 0x46)) {
            *(short *)(DAT_08012704 + 0x46) = (short)*DAT_08012710;
          }
          lv_roller_set_selected((lv_obj_t *)(*DAT_08012714),(int)(*(ushort *)(DAT_08012704 + 0x46) - 5000) / 100 & 0xffff,0
                      );
        }
        else if ((*DAT_08012708 == '\x02') && (*DAT_0801270c == '\x01')) {
          *(short *)(DAT_08012704 + 0x78) = *(short *)(DAT_08012704 + 0x78) + 100;
          if (*DAT_08012718 < (uint)*(ushort *)(iVar1 + 0x78)) {
            *(short *)(DAT_08012704 + 0x78) = (short)*DAT_08012718;
          }
          lv_roller_set_selected((lv_obj_t *)(*DAT_08012714),(int)(*(ushort *)(DAT_08012704 + 0x78) - 1000) / 100 & 0xffff,0
                      );
        }
        else {
          local_18 = 0x12;
          (**(code **)(*DAT_08012714 + 0x1c))(*DAT_08012714,0x11,&local_18);
          if ((((*DAT_0801270c == '\0') && (DAT_0801271c[3] == iVar2)) &&
              (DAT_0801271c[3] == *DAT_08012720)) && (*DAT_08012714 == *DAT_080126f0)) {
            lv_list_set_btn_selected((lv_obj_t *)(*DAT_080126f0),*DAT_0801271c);
          }
        }
        break;
      case '\x03':
        if (*DAT_08012724 == '\0') {
          *DAT_08012720 = iVar2;
          *DAT_08012724 = '\x01';
        }
        iVar1 = DAT_08012704;
        if ((*DAT_08012708 == '\x01') && (*DAT_0801270c == '\x01')) {
          *(short *)(DAT_08012704 + 0x46) = *(short *)(DAT_08012704 + 0x46) + -100;
          if (*(ushort *)(iVar1 + 0x46) < 5000) {
            *(undefined2 *)(DAT_08012704 + 0x46) = 5000;
          }
          lv_roller_set_selected((lv_obj_t *)(*DAT_08012714),(int)(*(ushort *)(DAT_08012704 + 0x46) - 5000) / 100 & 0xffff,0
                      );
        }
        else if ((*DAT_08012708 == '\x02') && (*DAT_0801270c == '\x01')) {
          *(short *)(DAT_08012704 + 0x78) = *(short *)(DAT_08012704 + 0x78) + -100;
          if (*(ushort *)(iVar1 + 0x78) < 1000) {
            *(undefined2 *)(iVar1 + 0x78) = 1000;
          }
          lv_roller_set_selected((lv_obj_t *)(*DAT_08012714),(int)(*(ushort *)(DAT_08012704 + 0x78) - 1000) / 100 & 0xffff,0
                      );
        }
        else {
          local_18 = 0x11;
          (**(code **)(*DAT_08012714 + 0x1c))(*DAT_08012714,0x11,&local_18);
          if ((((*DAT_0801270c == '\0') && (*DAT_0801271c == iVar2)) &&
              (*DAT_0801271c == *DAT_08012720)) && (*DAT_08012714 == *DAT_080126f0)) {
            lv_list_set_btn_selected((lv_obj_t *)(*DAT_080126f0),DAT_0801271c[3]);
          }
        }
        break;
      case '\x04':
        if (*DAT_08012708 == '\n') {
          lv_event_send(*DAT_08012714,0);
        }
        else {
          lv_event_send(*DAT_08012714,0);
          *DAT_08012724 = '\0';
        }
        break;
      case '\x05':
        if ((*DAT_08012708 == '\x01') && (*DAT_0801270c == '\x01')) {
          *(short *)(DAT_08012704 + 0x46) = *(short *)(DAT_08012704 + 0x46) + 500;
          if (*DAT_08012710 < (uint)*(ushort *)(iVar1 + 0x46)) {
            *(short *)(DAT_08012704 + 0x46) = (short)*DAT_08012710;
          }
          lv_roller_set_selected((lv_obj_t *)(*DAT_08012714),(int)(*(ushort *)(DAT_08012704 + 0x46) - 5000) / 100 & 0xffff,0
                      );
          *keypad_hold_rearm_request_ptr_08012728 = 1;
        }
        else if ((*DAT_08012708 == '\x02') && (*DAT_0801270c == '\x01')) {
          *(short *)(DAT_08012704 + 0x78) = *(short *)(DAT_08012704 + 0x78) + 500;
          if (*DAT_08012718 < (uint)*(ushort *)(iVar1 + 0x78)) {
            *(short *)(DAT_08012704 + 0x78) = (short)*DAT_08012718;
          }
          lv_roller_set_selected((lv_obj_t *)(*DAT_08012714),(int)(*(ushort *)(DAT_08012704 + 0x78) - 1000) / 100 & 0xffff,0
                      );
          *keypad_hold_rearm_request_ptr_08012728 = 1;
        }
        break;
      case '\x06':
        if ((*DAT_08012708 == '\x01') && (*DAT_0801270c == '\x01')) {
          if (*(ushort *)(DAT_08012704 + 0x46) < 0x157d) {
            *(undefined2 *)(DAT_08012704 + 0x46) = 5000;
          }
          else {
            *(short *)(DAT_08012704 + 0x46) = *(short *)(DAT_08012704 + 0x46) + -500;
          }
          lv_roller_set_selected((lv_obj_t *)(*DAT_08012714),(int)(*(ushort *)(DAT_08012704 + 0x46) - 5000) / 100 & 0xffff,0
                      );
          *keypad_hold_rearm_request_ptr_08012728 = 1;
        }
        else if ((*DAT_080127a0 == '\x02') && (*DAT_080127a4 == '\x01')) {
          if (*(ushort *)(DAT_080127a8 + 0x78) < 0x5dd) {
            *(undefined2 *)(DAT_080127a8 + 0x78) = 1000;
          }
          else {
            *(short *)(DAT_080127a8 + 0x78) = *(short *)(DAT_080127a8 + 0x78) + -500;
          }
          lv_roller_set_selected((lv_obj_t *)(*DAT_080127ac),(int)(*(ushort *)(DAT_080127a8 + 0x78) - 1000) / 100 & 0xffff,0
                      );
          *keypad_hold_rearm_request_ptr_080127b0 = 1;
        }
        break;
      case '\a':
        if (*DAT_08012708 == '\n') {
          lv_event_send(*DAT_08012714,0);
        }
        else if (*DAT_0801270c == '\0') {
          leave_dc_power_screen();
        }
      }
      uVar3 = lv_list_get_btn_selected((lv_obj_t *)(*DAT_080127b4));
      *DAT_080127b8 = uVar3;
    }
    else if ((*DAT_080126f8 == '\x04') || (*DAT_080126f8 == '\a')) {
      lv_obj_del((lv_obj_t *)(*dc_power_warning_dialog_slot_080126fc));
      *dc_power_warning_dialog_slot_080126fc = 0;
      if (*(char *)(DAT_08012700 + 4) == '\0') {
        *(undefined2 *)(DAT_08012704 + 0x48) = 1000;
        request_dc_power_start(1);
      }
    }
  }
  return;
}

void charge_setting_menu_event_cb(int param_1,int param_2)

{
  byte bVar1;
  undefined4 *puVar2;
  undefined4 uVar3;
  int iVar4;
  uint uVar5;

  bVar1 = DAT_0801b5ac[2];
  if (param_2 < 0x13) {
    if (param_1 == *DAT_0801b5b0) {
      uVar3 = lv_list_get_btn_selected((lv_obj_t *)(*DAT_0801b5b0));
      lv_event_send(uVar3,0);
    }
    else if (*DAT_0801b5b4 == param_1) {
      if (*DAT_0801b5ac == '\0') {
        *DAT_0801b5b8 = 1;
        open_charge_setting_roller(0);
        *DAT_0801b5bc = 1;
      }
    }
    else if (DAT_0801b5b4[1] == param_1) {
      if (*DAT_0801b5ac == '\0') {
        *DAT_0801b5b8 = 1;
        open_charge_setting_roller(1);
        *DAT_0801b5bc = 2;
      }
    }
    else if (DAT_0801b5b4[2] == param_1) {
      if (*DAT_0801b5ac == '\0') {
        *DAT_0801b5b8 = 1;
        open_charge_setting_roller(2);
        *DAT_0801b5bc = 3;
      }
    }
    else if (DAT_0801b5b4[3] == param_1) {
      if (*DAT_0801b5ac == '\0') {
        *DAT_0801b5b8 = 1;
        open_charge_setting_roller(3);
        *DAT_0801b5bc = 4;
      }
    }
    else if (DAT_0801b5b4[5] == param_1) {
      *DAT_0801b5b8 = 1;
      open_charge_setting_roller(5);
      *DAT_0801b5bc = 6;
    }
    else if (DAT_0801b5b4[6] == param_1) {
      *DAT_0801b5b8 = 1;
      *DAT_0801b5bc = 7;
      open_charge_setting_roller(6);
    }
    else if (DAT_0801b5b4[4] == param_1) {
      if ((*DAT_0801b5ac == '\0') && (iVar4 = is_nickel_cycle_task_selected(), iVar4 != 0)) {
        *DAT_0801b5b8 = 1;
        *DAT_0801b5bc = 5;
        open_charge_setting_roller(4);
      }
    }
    else if (DAT_0801b5b4[7] == param_1) {
      if ((*DAT_0801b5ac == '\0') &&
         ((iVar4 = is_nickel_cycle_task_selected(), iVar4 != 0 || (iVar4 = is_nickel_repeak_task_selected(), iVar4 != 0)))) {
        *DAT_0801b5b8 = 1;
        open_charge_setting_roller(7);
        *DAT_0801b5bc = 8;
      }
    }
    else if (DAT_0801b5b4[8] == param_1) {
      if (*DAT_0801b5ac == '\0') {
        *DAT_0801b5b8 = 1;
        open_charge_setting_roller(8);
        *DAT_0801b5bc = 9;
      }
    }
    else if (DAT_0801b5b4[9] == param_1) {
      if (*DAT_0801b5ac == '\0') {
        *DAT_0801b5c0 = 0;
        *DAT_0801b5c4 = 0;
        load_battery_task_voltage_target(DAT_0801b5ac,0,0);
        iVar4 = try_start_battery_task(DAT_0801b5cc,DAT_0801b5c8,DAT_0801b5ac);
        if ((iVar4 == 0) || (*DAT_0801b5cc != '\0')) {
          uVar3 = build_charge_start_fault_dialog((lv_obj_t *)(*DAT_0801b5f0));
          puVar2 = DAT_0801b5f4;
          *DAT_0801b5f4 = uVar3;
          lv_mbox_stop_auto_close(*puVar2);
          *DAT_0801b5f8 = *DAT_0801b5f4;
          *DAT_0801b5b8 = 1;
          *DAT_0801b5bc = 10;
        }
        else {
          *DAT_0801b5d0 = 0;
          *DAT_0801b5d4 = 0;
          *DAT_0801b5d8 = 0;
          *DAT_0801b5dc = 0;
          for (uVar5 = 0; uVar5 < 5; uVar5 = uVar5 + 1 & 0xff) {
            *(undefined2 *)(DAT_0801b5e0 + uVar5 * 2) = 0;
            *(undefined2 *)(DAT_0801b5e4 + uVar5 * 2) = 0;
            *(undefined4 *)(DAT_0801b5e8 + uVar5 * 4) = 0;
            *(undefined4 *)(DAT_0801b5ec + uVar5 * 4) = 0;
          }
          leave_charge_setting_screen();
          if (*(char *)(DAT_0801b5c8 + 0x4a) == '\x01') {
            DAT_0801b5ac[bVar1 + 4] = *(char *)(DAT_0801b5c8 + 2);
          }
        }
        *DAT_0801b5fc = 1;
      }
    }
    else if (DAT_0801b5b4[10] == param_1) {
      leave_charge_setting_screen();
      *DAT_0801b5c0 = 1;
    }
  }
  return;
}

/* 0x0801B600 - Open the submenu for the activated row or pop the screen stack for Back. */
void system_settings_menu_event_cb(int event_target,int event_id)

{
  undefined4 selected_row;

  /* The keypad sends event 0 to the list. Forward firmware event 0x10
   * to the selected button to activate its row. */
  if (event_target == *system_settings_list_slot_0801b7c0) {
    selected_row = lv_list_get_btn_selected((lv_obj_t *)(*system_settings_list_slot_0801b7c0));
    lv_event_send(selected_row,0x10,0);
  }
  else if (*system_settings_row_slots_0801b7c4 == event_target) {
    if (((event_id == 0x10) && (*primary_settings_mode_byte_ptr_0801b7c8 != '\x01')) && (*(short *)(secondary_settings_ptr_0801b7cc + 0x1a) != 2))
    {
      *system_settings_last_opened_row_ptr_0801b7d0 = 0; /* DC Input Source opens screen 0x0F. */
      *active_screen_id_ptr_0801b7d4 = 0xf;
      (**(code **)(screen_manager_ptr_0801b7d8 + 0x18))(*active_screen_id_ptr_0801b7d4);
    }
  }
  else if (system_settings_row_slots_0801b7c4[1] == event_target) {
    if (event_id == 0x10) {
      *system_settings_last_opened_row_ptr_0801b7d0 = 1; /* Task Parameters opens screen 0x07. */
      *active_screen_id_ptr_0801b7d4 = 7;
      (**(code **)(screen_manager_ptr_0801b7d8 + 0x18))(*active_screen_id_ptr_0801b7d4);
    }
  }
  else if (system_settings_row_slots_0801b7c4[2] == event_target) {
    if (event_id == 0x10) {
      *system_settings_last_opened_row_ptr_0801b7d0 = 2; /* Preference opens screen 0x05. */
      *active_screen_id_ptr_0801b7d4 = 5;
      (**(code **)(screen_manager_ptr_0801b7d8 + 0x18))(*active_screen_id_ptr_0801b7d4);
    }
  }
  else if (system_settings_row_slots_0801b7c4[3] == event_target) {
    if (event_id == 0x10) {
      *system_settings_last_opened_row_ptr_0801b7d0 = 3; /* DC Power opens screen 0x0B. */
      *active_screen_id_ptr_0801b7d4 = 0xb;
      (**(code **)(screen_manager_ptr_0801b7d8 + 0x18))(*active_screen_id_ptr_0801b7d4);
    }
  }
  else if (system_settings_row_slots_0801b7c4[4] == event_target) {
    if ((event_id == 0x10) &&
       ((*(char *)(DAT_0801b7dc + 4) == '\0' || (*(char *)(DAT_0801b7dc + 4) == '\x05')))) {
      *system_settings_last_opened_row_ptr_0801b7d0 = 4; /* Battery Meter opens screen 0x0C. */
      *active_screen_id_ptr_0801b7d4 = 0xc;
      (**(code **)(screen_manager_ptr_0801b7d8 + 0x18))(*active_screen_id_ptr_0801b7d4);
    }
  }
  else if (system_settings_row_slots_0801b7c4[5] == event_target) {
    if ((event_id == 0x10) && (*primary_settings_mode_byte_ptr_0801b7c8 == '\0')) {
      *system_settings_last_opened_row_ptr_0801b7d0 = 5; /* Factory Settings opens screen 0x08. */
      *active_screen_id_ptr_0801b7d4 = 8;
      (**(code **)(screen_manager_ptr_0801b7d8 + 0x18))(*active_screen_id_ptr_0801b7d4);
    }
  }
  else if (system_settings_row_slots_0801b7c4[6] == event_target) {
    if (event_id == 0x10) {
      *active_screen_id_ptr_0801b7d4 = 6;
      (**(code **)(screen_manager_ptr_0801b7d8 + 0x18))(*active_screen_id_ptr_0801b7d4);
      *system_settings_last_opened_row_ptr_0801b7d0 = 6; /* System Info opens screen 0x06. */
    }
  }
  else if (system_settings_row_slots_0801b7c4[7] == event_target) {
    if ((event_id == 0x10) && (*primary_settings_mode_byte_ptr_0801b7c8 == '\0')) {
      *active_screen_id_ptr_0801b7d4 = 0xd;
      (**(code **)(screen_manager_ptr_0801b7d8 + 0x18))(*active_screen_id_ptr_0801b7d4);
      *system_settings_last_opened_row_ptr_0801b7d0 = 7; /* System Upgrade opens the first YES/NO prompt on screen 0x0D. */
    }
  }
  else if (system_settings_row_slots_0801b7c4[8] == event_target) {
    if (event_id == 0x10) {
      *active_screen_id_ptr_0801b7d4 = 0xe;
      (**(code **)(screen_manager_ptr_0801b7d8 + 0x18))(*active_screen_id_ptr_0801b7d4);
      *system_settings_last_opened_row_ptr_0801b7d0 = 8; /* Regulatory opens screen 0x0E. */
    }
  }
  else if ((system_settings_row_slots_0801b7c4[9] == event_target) && (event_id == 0x10)) {
    *system_settings_last_opened_row_ptr_0801b7d0 = 9; /* Back pops the screen stack and returns to screen 1 here. */
    (**(code **)(screen_manager_ptr_0801b7d8 + 0x1c))();
    *active_screen_id_ptr_0801b7d4 = 1;
    if (*(char *)(screen_manager_ptr_0801b7d8 + 0xb) != '\x01') {
      *(undefined1 *)(screen_manager_ptr_0801b7d8 + 0xb) = 1;
    }
  }
  return;
}

/* 0x0801B898 - Open a Preference setting editor or return to the System Setting menu. */
void preference_menu_event_cb(int param_1,int param_2)

{
  undefined4 uVar1;

  if (param_2 < 0x13) {
    if (param_1 == *DAT_0801b968) {
      uVar1 = lv_list_get_btn_selected((lv_obj_t *)(*DAT_0801b968));
      lv_event_send(uVar1,0x10,0);
    }
    else if (*DAT_0801b96c == param_1) {
      open_system_settings_roller(0);
      *DAT_0801b970 = 1;
      *DAT_0801b974 = 1;
    }
    else if (DAT_0801b96c[1] == param_1) {
      open_system_settings_roller(1);
      *DAT_0801b970 = 4;
      *DAT_0801b974 = 1;
    }
    else if (DAT_0801b96c[2] == param_1) {
      open_system_settings_roller(2);
      *DAT_0801b970 = 5;
      *DAT_0801b974 = 1;
    }
    else if (DAT_0801b96c[3] == param_1) {
      open_system_settings_roller(3);
      *DAT_0801b970 = 6;
      *DAT_0801b974 = 1;
    }
    else if (DAT_0801b96c[4] == param_1) {
      open_system_settings_roller(4);
      *DAT_0801b970 = 7;
      *DAT_0801b974 = 1;
    }
    else if ((DAT_0801b96c[5] == param_1) && (param_2 == 0x10)) {
      (**(code **)(DAT_0801b978 + 0x1c))();
      *DAT_0801b97c = 4;
      *DAT_0801b980 = 1;
    }
  }
  return;
}

/* 0x0801B984 - Dispatch the Voltage, Current, Start and Back rows. Start opens the battery warning. */
void dc_power_menu_event_cb(int param_1,int param_2)

{
  undefined4 uVar1;
  lv_obj_t *iVar2;

  if (param_2 < 0x13) {
    if (param_1 == *DAT_0801ba1c) {
      uVar1 = lv_list_get_btn_selected((lv_obj_t *)(*DAT_0801ba1c));
      lv_event_send(uVar1,0);
    }
    else if (*DAT_0801ba20 == param_1) {
      if (*(char *)(DAT_0801ba24 + 4) == '\0') {
        *DAT_0801ba28 = 1;
        open_dc_power_setting_roller(0);
        *DAT_0801ba2c = 1;
      }
    }
    else if (DAT_0801ba20[1] == param_1) {
      if (*(char *)(DAT_0801ba24 + 4) == '\0') {
        *DAT_0801ba28 = 1;
        open_dc_power_setting_roller();
        *DAT_0801ba2c = 2;
      }
    }
    else if (DAT_0801ba20[2] == param_1) {
      if ((*(char *)(DAT_0801ba24 + 4) == '\0') && (*dc_power_warning_dialog_slot_0801ba30 == 0)) {
        iVar2 = build_dc_power_battery_warning_dialog((lv_obj_t *)(*dc_power_screen_slot_0801ba34));
        *dc_power_warning_dialog_slot_0801ba30 = iVar2;
      }
    }
    else if (DAT_0801ba20[3] == param_1) {
      leave_dc_power_screen();
    }
  }
  return;
}

void dc_input_source_menu_event_cb(int param_1,int param_2)

{
  int iVar1;
  undefined4 uVar2;

  iVar1 = DAT_0801bb44;
  if (param_2 < 0x13) {
    if (param_1 == *DAT_0801bb38) {
      uVar2 = lv_list_get_btn_selected((lv_obj_t *)(*DAT_0801bb38));
      lv_event_send(uVar2,0);
    }
    else if (*DAT_0801bb3c == param_1) {
      if (*DAT_0801bb40 == '\0') {
        open_dc_input_source_setting_popup();
      }
    }
    else if (DAT_0801bb3c[1] == param_1) {
      if (((*DAT_0801bb40 == '\0') && (*(char *)(DAT_0801bb44 + 0x21) != '\x02')) &&
         (*(char *)(DAT_0801bb44 + 0x21) != '\0')) {
        open_dc_input_source_setting_popup(1);
      }
    }
    else if (DAT_0801bb3c[2] == param_1) {
      if (*DAT_0801bb40 == '\0') {
        open_dc_input_source_setting_popup(2);
      }
    }
    else if (DAT_0801bb3c[3] == param_1) {
      if (*(char *)(DAT_0801bb44 + 0x21) == '\0') {
        *(undefined4 *)(DAT_0801bb44 + 0x14) = 10000;
        *(undefined4 *)(iVar1 + 4) = *(undefined4 *)(secondary_settings_defaults_ptr_0801bb48 + 4);
      }
      else if (*(char *)(DAT_0801bb44 + 0x21) == '\x01') {
        if (24000 < *(uint *)(DAT_0801bb44 + 0x14)) {
          *(undefined4 *)(DAT_0801bb44 + 0x14) = 24000;
        }
      }
      else if (*(char *)(DAT_0801bb44 + 0x21) == '\x02') {
        if (*(ushort *)(DAT_0801bb4c + 8) < 18000) {
          *(undefined1 *)(DAT_0801bb44 + 0x21) = 0;
          *(undefined4 *)(iVar1 + 0x14) = 10000;
          *(undefined4 *)(iVar1 + 4) = *(undefined4 *)(secondary_settings_defaults_ptr_0801bb48 + 4);
        }
        else {
          *(uint *)(DAT_0801bb44 + 0x14) = *(ushort *)(DAT_0801bb4c + 8) - 2000;
          *(undefined4 *)(iVar1 + 4) = 100;
        }
      }
      leave_dc_input_source_screen();
    }
  }
  return;
}

/* Dismiss pending fault, startup warning and other transient widgets during keypad handling. */
undefined4 dismiss_dashboard_overlays_on_key(void)

{
  undefined4 uVar1;

  uVar1 = 0;
  if (*DAT_0801d750 == '\x01') {
    *DAT_0801d750 = '\0';
    if (*DAT_0801d754 != 0) {
      lv_obj_del((lv_obj_t *)(*DAT_0801d754));
      *DAT_0801d754 = 0;
    }
    if (*DAT_0801d758 == '\0') {
      if (*DAT_0801d75c != '\0') {
        *DAT_0801d75c = '\0';
      }
    }
    else {
      *DAT_0801d758 = '\0';
    }
    *DAT_0801d760 = 0;
    stop_charger_output_and_clear_mode();
    clear_session_measurements_on_fault();
    uVar1 = 1;
  }
  *DAT_0801d764 = *DAT_0801d750;
  if (*startup_warning_active_ptr_0801d768 == '\x01') {
    lv_obj_del((lv_obj_t *)(*startup_warning_widget_slot_0801d76c));
    *startup_warning_active_ptr_0801d768 = '\0';
  }
  if (*DAT_0801d770 != 0) {
    *DAT_0801d774 = 1;
    lv_obj_del((lv_obj_t *)(*DAT_0801d770));
    *DAT_0801d770 = 0;
  }
  return uVar1;
}

void return_to_dashboard_for_dc_power(void)

{
  *DAT_08020b98 = 0;
  *DAT_08020b9c = 0;
  (**(code **)(screen_manager_addr_08020ba0 + 0x3c))();
  *DAT_08020ba4 = 1;
  return;
}

/* 0x08020BA8 - Pop the screen stack through the screen manager. On success, set the active screen to 1. */
void return_from_cell_monitor(void)

{
  int iVar1;

  iVar1 = (**(code **)(DAT_08020bc8 + 0x1c))();
  if ((iVar1 == 1) && (*DAT_08020bcc = 1, *(char *)(DAT_08020bc8 + 0xb) != '\x01')) {
    *(undefined1 *)(DAT_08020bc8 + 0xb) = 1;
  }
  return;
}

void leave_dc_power_screen(void)

{
  *DAT_08020be8 = 0;
  (**(code **)(DAT_08020bec + 0x1c))();
  *DAT_08020bf0 = 4;
  return;
}

void leave_dc_input_source_screen(void)

{
  *DAT_08020c10 = 1;
  *DAT_08020c14 = 0;
  (**(code **)(DAT_08020c18 + 0x1c))();
  *DAT_08020c1c = 4;
  return;
}

/* 0x080215CC - Dispatch keypad actions for the Regulatory screen. */
void handle_regulatory_input(void)

{
  if (((*DAT_080215fc == '\x0e') && (*DAT_08021600 != '\0')) &&
     ((*DAT_08021600 == '\x04' || (*DAT_08021600 == '\a')))) {
    (**(code **)(DAT_08021604 + 0x1c))();
    *DAT_080215fc = '\x04';
  }
  return;
}

/* 0x080219C4 - Dispatch keypad actions for the Battery Meter screen. */
undefined4 handle_battery_meter_input(void)

{
  char cVar1;
  undefined4 uVar2;

  if ((*DAT_08021a38 == '\f') && (*DAT_08021a3c != '\0')) {
    cVar1 = *DAT_08021a3c;
    if (cVar1 == '\x02') {
      (**(code **)(DAT_08021a40 + 0x1c))();
      *DAT_08021a38 = '\x04';
    }
    else if (cVar1 == '\x03') {
      *battery_meter_resistance_view_ptr_08021a44 = *battery_meter_resistance_view_ptr_08021a44 == '\0'; /* Toggle V / mOhm display. */
    }
    else if (cVar1 == '\x04') {
      if (*DAT_08021a48 == '\n') {
        lv_event_send(*DAT_08021a4c,0);
        *DAT_08021a48 = '\0';
      }
      else {
        *battery_meter_start_pending_ptr_08021a50 = 1;
      }
    }
    uVar2 = 1;
  }
  else {
    uVar2 = 0;
  }
  return uVar2;
}

/* 0x08021CA4 - Dispatch keypad actions for the Factory Settings confirmation. */
void handle_factory_settings_input(void)

{
  int iVar1;
  int iVar2;
  undefined4 in_r3;
  undefined4 local_18;

  if (*DAT_08021dc0 == '\b') {
    local_18 = in_r3;
    iVar1 = lv_btn_get_state((lv_obj_t *)(*(undefined4 *)(DAT_08021dc4 + 0x78)));
    iVar2 = lv_btn_get_state((lv_obj_t *)(*(undefined4 *)(DAT_08021dc4 + 0x7c)));
    switch(*DAT_08021dc8) {
    case 2:
    case 5:
      if (*(int *)(DAT_08021dcc + 0xf0) == *DAT_08021dd0) {
        local_18 = 0x12;
        (**(code **)(*DAT_08021dd0 + 0x1c))(*DAT_08021dd0,0x11,&local_18);
      }
      else {
        lv_btn_set_state((lv_obj_t *)(*(undefined4 *)(DAT_08021dc4 + 0x7c)),2);
        if (iVar1 == 2) {
          lv_btn_set_state((lv_obj_t *)(*(undefined4 *)(DAT_08021dc4 + 0x78)),1);
        }
      }
      break;
    case 3:
    case 6:
      if (*(int *)(DAT_08021dcc + 0xf0) == *DAT_08021dd0) {
        local_18 = 0x11;
        (**(code **)(*DAT_08021dd0 + 0x1c))(*DAT_08021dd0,0x11,&local_18);
      }
      else {
        lv_btn_set_state((lv_obj_t *)(*(undefined4 *)(DAT_08021dc4 + 0x78)),2);
        if (iVar2 == 2) {
          lv_btn_set_state((lv_obj_t *)(*(undefined4 *)(DAT_08021dc4 + 0x7c)),1);
        }
      }
      break;
    case 4:
    case 7:
      if (*(int *)(DAT_08021dcc + 0xf0) == *DAT_08021dd0) {
        local_18 = 10;
        lv_event_send(*DAT_08021dd0,0);
      }
      else if (iVar1 == 1) {
        build_yes_no_confirmation_mbox((lv_obj_t *)(*DAT_08021de0),DAT_08021dcc,
                     *(undefined4 *)(DAT_08021dd8 + (uint)*(byte *)*DAT_08021dd4 * 4),DAT_08021ddc);
        lv_mbox_stop_auto_close(*(undefined4 *)(DAT_08021dcc + 0xf0));
        *DAT_08021dd0 = *(int *)(DAT_08021dcc + 0xf0);
      }
      else {
        (**(code **)(DAT_08021de4 + 0x1c))();
        *DAT_08021dc0 = '\x04';
      }
    }
  }
  return;
}

void factory_settings_confirmation_event_cb(lv_obj_t *param_1,int param_2)

{
  short sVar1;

  if (*(int *)(DAT_08021e38 + 0xf0) == param_1) {
    if (param_2 == 0) {
      sVar1 = lv_mbox_get_active_btn(param_1);
      *DAT_08021e3c = sVar1;
      lv_mbox_start_auto_close(param_1,0);
    }
    else if ((param_2 == 0x13) &&
            (*DAT_08021e44 = *(undefined4 *)(DAT_08021e40 + 0x78), *DAT_08021e3c == 0)) {
      *DAT_08021e48 = 1;
      save_pending_settings();
      (**(code **)(DAT_08021e4c + 0x1c))();
      *DAT_08021e50 = 4;
    }
  }
  return;
}

void language_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  undefined1 uVar1;

  if (param_2 == 0) {
    uVar1 = lv_roller_get_selected(param_1);
    *(undefined1 *)*DAT_08022294 = uVar1;
    clear_system_settings_preference_screen();
    initialize_system_settings_screen();
    *DAT_08022298 = 0;
    *DAT_0802229c = 0;
  }
  return;
}

void dc_power_voltage_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  int iVar1;
  short sVar2;

  if (param_2 == 0) {
    sVar2 = lv_roller_get_selected(param_1);
    iVar1 = DAT_08022414;
    *(short *)(DAT_08022414 + 0x46) = sVar2 * 100 + 5000;
    *(undefined2 *)(iVar1 + 0x7a) = *(undefined2 *)(iVar1 + 0x46);
    *(undefined2 *)(iVar1 + 0x3a) = *(undefined2 *)(iVar1 + 0x78);
    clamp_dc_power_settings_to_input_budget();
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_08022420),s__d__dV_08022418,*(ushort *)(DAT_08022414 + 0x46) / 1000,
                 ((uint)*(ushort *)(DAT_08022414 + 0x46) % 1000) / 100);
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_0802242c),s__d__dA_08022424,*(ushort *)(DAT_08022414 + 0x78) / 1000,
                 ((uint)*(ushort *)(DAT_08022414 + 0x78) % 1000) / 100);
    *DAT_08022434 = *DAT_08022430;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_08022438 = 0;
    *DAT_0802243c = 0;
  }
  return;
}

void dc_power_current_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  int iVar1;
  short sVar2;

  if (param_2 == 0) {
    sVar2 = lv_roller_get_selected(param_1);
    iVar1 = DAT_0802253c;
    *(short *)(DAT_0802253c + 0x3a) = sVar2 * 100 + 1000;
    *(undefined2 *)(iVar1 + 0x78) = *(undefined2 *)(iVar1 + 0x3a);
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_08022548),s__d__dA_08022540,*(ushort *)(DAT_0802253c + 0x78) / 1000,
                 ((uint)*(ushort *)(iVar1 + 0x78) % 1000) / 100);
    *DAT_08022550 = *DAT_0802254c;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_08022554 = 0;
    *DAT_08022558 = 0;
  }
  return;
}

void dc_input_max_power_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  int iVar1;
  int iVar2;

  if (param_2 == 0) {
    iVar2 = lv_roller_get_selected(param_1);
    iVar1 = DAT_080225a0;
    *(int *)(DAT_080225a0 + 4) = iVar2 * 5 + 100;
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_080225ac),&DAT_080225a4,*(undefined4 *)(iVar1 + 4));
    *DAT_080225b4 = *DAT_080225b0;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_080225b8 = 0;
  }
  return;
}

void lcd_backlight_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  undefined1 uVar1;

  if (param_2 == 0) {
    uVar1 = lv_roller_get_selected(param_1);
    *(undefined1 *)(DAT_0802268c + 0x18) = uVar1;
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_0802269c),&DAT_08022698,
                 *(undefined4 *)
                  (DAT_08022694 + (uint)*(byte *)*DAT_08022690 * 0x10 +
                  (*(byte *)(DAT_0802268c + 0x18) + 1) * 4));
    *DAT_080226a4 = *DAT_080226a0;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_080226a8 = 0;
    *DAT_080226ac = 0;
    lcd_apply_saved_backlight_brightness();
  }
  return;
}

void dc_input_cutoff_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  int iVar1;
  int iVar2;

  if (param_2 == 0) {
    iVar2 = lv_roller_get_selected(param_1);
    iVar1 = DAT_08022728;
    *(int *)(DAT_08022728 + 0x14) = iVar2 * 100 + 10000;
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_08022734),s__d__dV_0802272c,*(uint *)(DAT_08022728 + 0x14) / 1000,
                 (*(uint *)(iVar1 + 0x14) % 1000) / 100);
    *DAT_0802273c = *DAT_08022738;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_08022740 = 0;
    *DAT_08022744 = 1;
  }
  return;
}

void buzzer_volume_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  undefined1 uVar1;

  if (param_2 == 0) {
    uVar1 = lv_roller_get_selected(param_1);
    *(undefined1 *)(DAT_08022798 + 8) = uVar1;
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_080227a8),&DAT_080227a4,
                 *(undefined4 *)
                  (DAT_080227a0 + (uint)*(byte *)*DAT_0802279c * 0x10 +
                  (uint)*(byte *)(DAT_08022798 + 8) * 4));
    *DAT_080227b0 = *DAT_080227ac;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_080227b4 = 0;
    *DAT_080227b8 = 0;
  }
  return;
}

void completion_signal_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  undefined1 uVar1;

  if (param_2 == 0) {
    uVar1 = lv_roller_get_selected(param_1);
    *(undefined1 *)(DAT_0802280c + 0x1c) = uVar1;
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_0802281c),&DAT_08022818,
                 *(undefined4 *)
                  (DAT_08022814 + (uint)*(byte *)*DAT_08022810 * 8 +
                  (uint)*(byte *)(DAT_0802280c + 0x1c) * 4));
    *DAT_08022824 = *DAT_08022820;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_08022828 = 0;
    *DAT_0802282c = 0;
  }
  return;
}

void startup_warning_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  int iVar1;

  if (param_2 == 0) {
    iVar1 = lv_roller_get_selected(param_1);
    *(bool *)(DAT_0802288c + 0x20) = iVar1 != 0;
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_0802289c),&DAT_08022898,
                 *(undefined4 *)
                  (DAT_08022894 + (uint)*(byte *)*DAT_08022890 * 8 +
                  (uint)*(byte *)(DAT_0802288c + 0x20) * 4));
    *DAT_080228a4 = *DAT_080228a0;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_080228a8 = 0;
    *DAT_080228ac = 0;
  }
  return;
}

void temperature_cutoff_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  int iVar1;
  short sVar2;

  if (param_2 == 0) {
    sVar2 = lv_roller_get_selected(param_1);
    iVar1 = DAT_080228f4;
    *(short *)(DAT_080228f4 + 0x1c) = sVar2 + 0x28;
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_08022900),&DAT_080228f8,*(undefined2 *)(iVar1 + 0x1c));
    *DAT_08022908 = *DAT_08022904;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_0802290c = 0;
    *DAT_08022910 = 0;
  }
  return;
}

/* 0x08022914 - Save the chosen series count for this chemistry and refresh its label.
 * The PB mapping handles a third index for 12S, though the current picker offers two. */
void commit_battery_cell_selection(lv_obj_t *cell_count_roller,int event)

{
  byte chemistry_index;
  char selected_index;
  int iVar3;
  uint nominal_pack_mv;

  nominal_pack_mv = 0;
  chemistry_index = *(byte *)(battery_task_settings_addr_080229f4 + 2);
  if (event == 0) {
    iVar3 = is_nickel_chemistry_selected();
    if (iVar3 == 0) {
      selected_index = lv_roller_get_selected(cell_count_roller);
      *(char *)(battery_task_settings_addr_080229f4 + 3) = selected_index + '\x01';
    }
    else {
      selected_index = lv_roller_get_selected(cell_count_roller);
      *(char *)(battery_task_settings_addr_080229f4 + 3) = selected_index + '\x01';
    }
    if (*(char *)(battery_task_settings_addr_080229f4 + 2) == '\x06') {
      if (*(char *)(battery_task_settings_addr_080229f4 + 3) == '\x01') {
        *(undefined1 *)(battery_task_settings_addr_080229f4 + 3) = 3;
        nominal_pack_mv = 6000;
      }
      else if (*(char *)(battery_task_settings_addr_080229f4 + 3) == '\x02') {
        *(undefined1 *)(battery_task_settings_addr_080229f4 + 3) = 6;
        nominal_pack_mv = 12000;
      }
      else if (*(char *)(battery_task_settings_addr_080229f4 + 3) == '\x03') {
        *(undefined1 *)(battery_task_settings_addr_080229f4 + 3) = 0xc;
        nominal_pack_mv = 24000;
      }
    }
    else {
      nominal_pack_mv = (uint)(ushort)(*(short *)(nominal_cell_mv_table_addr_080229f8 + (uint)*(byte *)(battery_task_settings_addr_080229f4 + 2) * 2) *
                            (ushort)*(byte *)(battery_task_settings_addr_080229f4 + 3));
    }
    *(undefined1 *)(battery_task_settings_addr_080229f4 + 4 + (uint)chemistry_index) = *(undefined1 *)(battery_task_settings_addr_080229f4 + 3);
    lv_label_set_text_fmt((lv_obj_t *)(*battery_cell_value_label_slot_08022a08),format_battery_cell_value_080229fc,*(undefined1 *)(battery_task_settings_addr_080229f4 + 3),nominal_pack_mv / 1000
                 ,(nominal_pack_mv % 1000) / 100);
    *DAT_08022a10 = *DAT_08022a0c;
    cell_count_roller->event_cb = 0;
    lv_obj_del(cell_count_roller);
    *DAT_08022a14 = 0;
    *DAT_08022a18 = 0;
  }
  return;
}

void charge_current_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  byte bVar1;
  int iVar2;
  short sVar3;
  int iVar4;

  bVar1 = *(byte *)(DAT_08022aa4 + 2);
  if (param_2 == 0) {
    sVar3 = lv_roller_get_selected(param_1);
    iVar4 = DAT_08022aa4 + 0x1e;
    *(short *)(iVar4 + (uint)bVar1 * 2) = sVar3 * 100 + 200;
    iVar2 = DAT_08022aa4;
    *(undefined2 *)(DAT_08022aa4 + 0x3a) = *(undefined2 *)(iVar4 + (uint)bVar1 * 2);
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_08022ab0),s__d__dA_08022aa8,*(ushort *)(DAT_08022aa4 + 0x3a) / 1000,
                 ((uint)*(ushort *)(iVar2 + 0x3a) % 1000) / 100);
    *DAT_08022ab8 = *DAT_08022ab4;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_08022abc = 0;
    *DAT_08022ac0 = 0;
  }
  return;
}

void condition_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  undefined1 uVar1;
  int iVar2;
  uint uVar3;
  uint uVar4;

  uVar3 = (uint)*(byte *)(DAT_08022c80 + 2);
  iVar2 = is_battery_discharge_task_selected();
  if (param_2 == 0) {
    if ((uVar3 < 4) && (*(char *)(DAT_08022c80 + 0xb) == '\x02')) {
      iVar2 = lv_roller_get_selected(param_1);
      *(undefined2 *)(DAT_08022c80 + 0x7e + uVar3 * 2) =
           *(undefined2 *)(DAT_08022c84 + uVar3 * 0x20 + iVar2 * 2);
    }
    else if ((uVar3 == 6) && (*(char *)(DAT_08022c80 + 0xb) != '\x03')) {
      uVar1 = lv_roller_get_selected(param_1);
      *(undefined1 *)(DAT_08022c80 + 0x86 + (uint)*(byte *)(DAT_08022c80 + 0xb)) = uVar1;
    }
    else {
      uVar1 = lv_roller_get_selected(param_1);
      *(undefined1 *)(DAT_08022c80 + 0x66 + uVar3 * 2 + iVar2) = uVar1;
    }
    load_condition_preset_and_update_label(1);
    *DAT_08022c8c = *DAT_08022c88;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_08022c90 = 0;
    *DAT_08022c94 = 0;
    uVar4 = (uint)*(byte *)(DAT_08022c80 + 0xb);
    iVar2 = is_battery_discharge_task_selected();
    if (((iVar2 == 0) && (*cutoff_warning_dialog_slot_08022c98 == 0)) &&
       ((((((uVar3 == 0 && ((*DAT_08022c9c < *(byte *)(DAT_08022c80 + 0x66) && (uVar4 != 2)))) ||
           ((uVar3 == 1 && ((DAT_08022c9c[2] < *(byte *)(DAT_08022c80 + 0x68) && (uVar4 != 2))))))
          || ((uVar3 == 2 && ((DAT_08022c9c[4] < *(byte *)(DAT_08022c80 + 0x6a) && (uVar4 != 2))))))
         || ((uVar3 == 3 && ((DAT_08022c9c[6] < *(byte *)(DAT_08022c80 + 0x6c) && (uVar4 != 2))))))
        || ((((uVar3 == 6 &&
              ((DAT_08022c9c[uVar4 + 0x20] < *(byte *)(DAT_08022c80 + 0x86 + uVar4) && (uVar4 != 3))
              )) || ((uVar3 == 4 &&
                     ((DAT_08022c9c[8] < *(byte *)(DAT_08022c80 + 0x6e) && (uVar4 < 4)))))) ||
            ((uVar3 == 5 && ((DAT_08022c9c[10] < *(byte *)(DAT_08022c80 + 0x70) && (uVar4 < 4)))))))
        ))) {
      if ((uVar3 == 6) && (uVar4 != 0)) {
        iVar2 = update_cutoffvoltagewarning_dialog((lv_obj_t *)(*DAT_08022ca4),
                             *(undefined2 *)(DAT_08022ca0 + 0x228 + (DAT_08022c9c[0xc] + 5) * 2));
        *cutoff_warning_dialog_slot_08022c98 = iVar2;
      }
      else {
        iVar2 = update_cutoffvoltagewarning_dialog((lv_obj_t *)(*DAT_08022ca4),
                             *(undefined2 *)
                              (DAT_08022ca0 + uVar3 * 0x5c + (uint)DAT_08022c9c[uVar3 * 2] * 2));
        *cutoff_warning_dialog_slot_08022c98 = iVar2;
      }
    }
  }
  return;
}

void cycle_count_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  int iVar1;
  char cVar2;

  if (param_2 == 0) {
    cVar2 = lv_roller_get_selected(param_1);
    iVar1 = DAT_08022cec;
    *(char *)(DAT_08022cec + 0x14) = cVar2 + '\x01';
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_08022cf4),&DAT_08022cf0,*(undefined1 *)(iVar1 + 0x14));
    *DAT_08022cfc = *DAT_08022cf8;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_08022d00 = 0;
    *DAT_08022d04 = 0;
  }
  return;
}

void task_mode_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  byte bVar1;
  int iVar2;
  undefined1 uVar3;

  bVar1 = *(byte *)(DAT_08022d7c + 2);
  if (param_2 == 0) {
    uVar3 = lv_roller_get_selected(param_1);
    iVar2 = DAT_08022d7c;
    *(undefined1 *)(DAT_08022d7c + 0xb) = uVar3;
    *(undefined1 *)(iVar2 + 0xc + (uint)bVar1) = *(undefined1 *)(iVar2 + 0xb);
    select_localized_task_mode_table();
    lv_label_set_text_fmt((lv_obj_t *)(*task_mode_value_label_slot_08022d88),&DAT_08022d84,
                 *(undefined4 *)
                  (*localized_task_mode_table_slot_08022d80 + (uint)*(byte *)(DAT_08022d7c + 2) * 0x14 +
                  (uint)*(byte *)(DAT_08022d7c + 0xb) * 4));
    *DAT_08022d90 = *DAT_08022d8c;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_08022d94 = 0;
    refresh_charge_setting_row_opacity();
    load_condition_preset_and_update_label(1);
    clear_charge_setting_screen();
    initialize_charge_setting_screen();
  }
  return;
}

void battery_type_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  int iVar1;
  undefined1 uVar2;

  if (param_2 == 0) {
    uVar2 = lv_roller_get_selected(param_1);
    iVar1 = DAT_08022de8;
    *(undefined1 *)(DAT_08022de8 + 2) = uVar2;
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_08022df4),&DAT_08022df0,
                 *(undefined4 *)(DAT_08022dec + (uint)*(byte *)(iVar1 + 2) * 4));
    *DAT_08022dfc = *DAT_08022df8;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_08022e00 = 0;
    *DAT_08022e04 = 0;
    clear_charge_setting_screen();
    initialize_charge_setting_screen();
  }
  return;
}

void discharge_current_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  int iVar1;
  short sVar2;
  int iVar3;
  uint uVar4;

  uVar4 = (uint)*(byte *)(DAT_08022ea8 + 2);
  if (param_2 == 0) {
    sVar2 = lv_roller_get_selected(param_1);
    iVar1 = DAT_08022ea8;
    *(short *)(DAT_08022ea8 + 0x3c) = sVar2 * 100 + 100;
    iVar3 = iVar1 + 0x2c;
    *(undefined2 *)(iVar3 + uVar4 * 2) = *(undefined2 *)(iVar1 + 0x3c);
    if (2000 < *(ushort *)(iVar3 + uVar4 * 2)) {
      *(undefined2 *)(DAT_08022ea8 + 0x2c + uVar4 * 2) = 2000;
      *(undefined2 *)(DAT_08022ea8 + 0x3c) = 2000;
    }
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_08022eb4),s__d__dA_08022eac,*(ushort *)(DAT_08022ea8 + 0x3c) / 1000,
                 ((uint)*(ushort *)(DAT_08022ea8 + 0x3c) % 1000) / 100);
    *DAT_08022ebc = *DAT_08022eb8;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_08022ec0 = 0;
    *DAT_08022ec4 = 0;
  }
  return;
}

void cycle_delay_roller_event_cb(lv_obj_t *param_1,int param_2)

{
  char cVar1;

  if (param_2 == 0) {
    cVar1 = lv_roller_get_selected(param_1);
    *(char *)(DAT_08022f18 + 0x19) = cVar1 + '\n';
    lv_label_set_text_fmt((lv_obj_t *)(*DAT_08022f2c),s__d__s_08022f23 + 1,*(undefined1 *)(DAT_08022f18 + 0x19),
                 *(undefined4 *)(_DAT_08022f20 + (uint)*(byte *)*DAT_08022f1c * 4));
    *DAT_08022f34 = *DAT_08022f30;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_08022f38 = 0;
    *DAT_08022f3c = 0;
  }
  return;
}

/* 0x08029D8C - Dispatch keypad actions for the System Info screen. */
void handle_system_info_input(void)

{
  if (((*DAT_08029dbc == '\x06') && (*DAT_08029dc0 != '\0')) &&
     ((*DAT_08029dc0 == '\x04' || (*DAT_08029dc0 == '\a')))) {
    (**(code **)(DAT_08029dc4 + 0x1c))();
    *DAT_08029dbc = '\x04';
  }
  return;
}

void output_validation_fault_event_cb(lv_obj_t *param_1,int param_2)

{
  if ((param_1 == *DAT_0802a338) && (param_2 == 0)) {
    lv_mbox_start_auto_close(param_1,0);
    *DAT_0802a340 = *DAT_0802a33c;
    param_1->event_cb = 0;
    lv_obj_del(param_1);
    *DAT_0802a344 = 0;
    *DAT_0802a348 = 0;
    if (*DAT_0802a34c != '\0') {
      *DAT_0802a34c = '\0';
    }
  }
  return;
}

#endif
