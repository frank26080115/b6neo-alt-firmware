/*
 * Handle user interactions with settings and task menus. Apply edits through
 * the owning modules and use screens.c to build and refresh the UI.
 */

#include "ui_handle.h"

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
        FUN_08024fa8();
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
        FUN_08024fa8();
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
        FUN_08013928();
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
        FUN_08013928();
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
  
  iVar1 = FUN_0802c2f0();
  if (((iVar1 != 0) && (DAT_0801d378[0xb] != '\x02')) && (DAT_0801d378[0xb] != '\x03')) {
    *DAT_0801d37c = '\0';
  }
  if (((byte)DAT_0801d378[2] < 4) || (DAT_0801d378[2] == '\x06')) {
    *DAT_0801d37c = '\0';
  }
  if (*DAT_0801d380 != '\0') {
    *DAT_0801d380 = '\0';
    FUN_080137e8();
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
          iVar1 = FUN_0802c270();
          if (iVar1 != 0) {
            *DAT_0801d37c = *DAT_0801d37c == '\0';
          }
        }
        else {
          FUN_080259bc();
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
          FUN_080259bc();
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
          FUN_0803f76e(DAT_0801d3b4,DAT_0801d3b0,0);
          *DAT_0801d380 = '\x01';
        }
        stop_charger_output_and_clear_mode();
      }
      clear_session_measurements_on_fault();
LAB_0801d352:
      iVar1 = dismiss_dashboard_overlays_on_key();
      if (iVar1 == 1) {
        *DAT_0801d3a0 = 0;
        FUN_080137e8();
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
          FUN_080259bc();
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
          FUN_080259bc();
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

#endif
