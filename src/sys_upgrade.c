/*
 * Application handoff to the System Upgrade bootloader.
 *
 * Own the user-requested upgrade flow. Stop charger activity before writing the upgrade request through
 * middle/flash_nvm.c, then request a reset once the write succeeds. Confirm the identity record layout and
 * reboot behavior against the stock updater and application.
 *
 * Keep PC-side discovery, transfer, and confirmation in tools/flash.py.
 */

#include "sys_upgrade.h"

#include "b6neo_globals.h"
#include "charge_mgnt.h"
#include "middle/flash_nvm.h"

/* Stock v2.17 decompilation copied here for porting review.
 * Both routines address the same identity page. The stock upgrade writer passes
 * 20 halfwords from a 20-byte buffer. The stock confirmation callback requests
 * a reset even if writing the upgrade record fails.
 */
#if 0

/* 0x08029578 - Dispatch keypad actions for the System Upgrade confirmation. */
void handle_system_upgrade_input(void)

{
  int yes_button_state;
  int no_button_state;
  undefined4 in_r3;
  undefined4 lv_key;

  if (*active_screen_id_ptr_08029694 == '\r') {
    lv_key = in_r3;
    yes_button_state = lv_btn_get_state((lv_obj_t *)(*(undefined4 *)(system_upgrade_first_prompt_state_addr_08029698 + 0x78)));
    no_button_state = lv_btn_get_state((lv_obj_t *)(*(undefined4 *)(system_upgrade_first_prompt_state_addr_08029698 + 0x7c)));
    switch(*key_action_ptr_0802969c) {
    case 2:
    case 5:
      if (*(int *)(system_upgrade_second_prompt_state_addr_080296a0 + 0xf0) == *system_upgrade_focused_widget_slot_080296a4) {
        lv_key = 0x12;
        (**(code **)(*system_upgrade_focused_widget_slot_080296a4 + 0x1c))(*system_upgrade_focused_widget_slot_080296a4,0x11,&lv_key);
      }
      else {
        lv_btn_set_state((lv_obj_t *)(*(undefined4 *)(system_upgrade_first_prompt_state_addr_08029698 + 0x7c)),2);
        if (yes_button_state == 2) {
          lv_btn_set_state((lv_obj_t *)(*(undefined4 *)(system_upgrade_first_prompt_state_addr_08029698 + 0x78)),1);
        }
      }
      break;
    case 3:
    case 6:
      if (*(int *)(system_upgrade_second_prompt_state_addr_080296a0 + 0xf0) == *system_upgrade_focused_widget_slot_080296a4) {
        lv_key = 0x11;
        (**(code **)(*system_upgrade_focused_widget_slot_080296a4 + 0x1c))(*system_upgrade_focused_widget_slot_080296a4,0x11,&lv_key);
      }
      else {
        lv_btn_set_state((lv_obj_t *)(*(undefined4 *)(system_upgrade_first_prompt_state_addr_08029698 + 0x78)),2);
        if (no_button_state == 2) {
          lv_btn_set_state((lv_obj_t *)(*(undefined4 *)(system_upgrade_first_prompt_state_addr_08029698 + 0x7c)),1);
        }
      }
      break;
    case 4:
    case 7:
      /* With the second prompt open, forward confirmation to its callback. */
      if (*(int *)(system_upgrade_second_prompt_state_addr_080296a0 + 0xf0) == *system_upgrade_focused_widget_slot_080296a4) {
        lv_key = 10;
        lv_event_send(*system_upgrade_focused_widget_slot_080296a4,0);
      }
      else if (yes_button_state == 1) {
        /* YES on screen 13 opens a second "System Upgrade?" prompt. */
        build_yes_no_confirmation_mbox((lv_obj_t *)(*system_upgrade_content_slot_080296b4),system_upgrade_second_prompt_state_addr_080296a0,
                     *(undefined4 *)(system_upgrade_question_table_addr_080296ac + (uint)*(byte *)*ui_language_state_slot_080296a8 * 4),system_upgrade_confirmation_event_cb_ptr_080296b0);
        lv_mbox_stop_auto_close(*(undefined4 *)(system_upgrade_second_prompt_state_addr_080296a0 + 0xf0));
        *system_upgrade_focused_widget_slot_080296a4 = *(int *)(system_upgrade_second_prompt_state_addr_080296a0 + 0xf0);
      }
      else {
        (**(code **)(screen_manager_addr_080296b8 + 0x1c))();
        *active_screen_id_ptr_08029694 = '\x04';
      }
    }
  }
  return;
}

/* 0x080296BC - Capture the selected button on press. On deletion, YES requests the upgrade reset and NO returns to the first prompt. */
void system_upgrade_confirmation_event_cb(lv_obj_t *message_box,int event_id)

{
  short selected_button_index;

  if (*(int *)(system_upgrade_second_prompt_state_addr_08029738 + 0xf0) == message_box) {
    if (event_id == 0) {
      selected_button_index = lv_mbox_get_active_btn(message_box);
      *system_upgrade_selected_button_index_ptr_0802973c = selected_button_index;
      lv_mbox_start_auto_close(message_box,0);
    }
    else if (event_id == 0x13) { /* LV_EVENT_DELETE after auto-close. */
      *system_upgrade_focused_widget_slot_08029744 = *(undefined4 *)(system_upgrade_first_prompt_state_addr_08029740 + 0x78);
      if (*system_upgrade_selected_button_index_ptr_0802973c == 0) { /* Index 0 is YES. */
        /* The write result is latched by the helper. This path requests
         * SYSRESETREQ regardless of that result. Boot handling is outside this image. */
        write_system_upgrade_request_record();
        DataSynchronizationBarrier(0xf);
        *scb_aircr_addr_08029748 = (*scb_aircr_addr_08029748 & 0x700 | aircr_vectkey_0802974c) + 4;
        DataSynchronizationBarrier(0xf);
        do {
                    // WARNING: Do nothing block with infinite loop
        } while( true );
      }
    }
  }
  return;
}

/* 0x080239B4 - Write the upgrade marker and model identity to the same flash record used by startup. */
void write_system_upgrade_request_record(void)

{
  undefined1 flash_status;
  uint record_offset;
  undefined1 upgrade_record [20];

  upgrade_record[0] = 0x55;
  upgrade_record[1] = 0xaa;
  for (record_offset = 2; record_offset < 0x12; record_offset = record_offset + 1 & 0xff) {
    upgrade_record[record_offset] = *(undefined1 *)(b6neo_identity_template_ptr_080239ec + (record_offset - 2));
  }
  /* The Thumb code passes 20 halfwords to the flash writer. This
   * reads 40 bytes from a 20-byte stack buffer with 18 initialized bytes.
   * The ordinary startup identity writer passes 10 halfwords. */
  flash_status = write_internal_flash_halfwords(upgrade_record,upgrade_identity_record_flash_addr_080239f0,0x14);
  *flash_write_status_ptr_080239f4 = flash_status;
  return;
}

/* Application startup restores the ordinary FF FF header at the
 * identity address also used by write_system_upgrade_request_record. */
void initialize_flash_identity_record(void)

{
  bool bVar1;
  undefined1 uVar2;
  uint uVar3;
  char local_1c [20];

  bVar1 = false;
  copy_flash_halfwords(local_1c,identity_record_flash_address,0x14);
  if ((local_1c[0] == -1) || (local_1c[1] == -1)) {
    for (uVar3 = 2; uVar3 < 0x12; uVar3 = uVar3 + 1 & 0xff) {
      if (local_1c[uVar3] != *(char *)(model_version_template_ptr + (uVar3 - 2))) {
        bVar1 = true;
        break;
      }
    }
  }
  else {
    bVar1 = true;
  }
  if (bVar1) {
    local_1c[0] = -1;
    local_1c[1] = 0xff;
    for (uVar3 = 2; uVar3 < 0x12; uVar3 = uVar3 + 1 & 0xff) {
      local_1c[uVar3] = *(char *)(model_version_template_ptr + (uVar3 - 2));
    }
    uVar2 = write_internal_flash_halfwords(local_1c,identity_record_flash_address,10);
    *DAT_0802c388 = uVar2;
  }
  return;
}

#endif
