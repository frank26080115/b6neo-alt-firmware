/*
 * Application handoff to the System Upgrade bootloader.
 *
 * Own the upgrade confirmation flow and the bootloader identity record.
 * The stock confirmation callback writes the upgrade marker and requests
 * a reset. The bootloader's interpretation of the record needs verification.
 *
 * Keep PC-side discovery, transfer, and confirmation in tools/flash.py.
 */

#include "sys_upgrade.h"

#include <stdbool.h>

#include "b6neo_globals.h"
#include "lvgl.h"
#include "middle/flash_nvm.h"
#include "misc_io.h"
#include "screens.h"
#include "ui_handle.h"

#define STOCK_IDENTITY_FLASH_ADDRESS 0x0807E800u

typedef struct {
  uint8_t marker[2];
  uint8_t model_identity[B6NEO_MODEL_IDENTITY_BYTES];
  uint8_t trailing_bytes[2];
} system_identity_record_t;

_Static_assert(sizeof(system_identity_record_t) == 20, "Stock identity record size");

/* Exact stock template at 0x0804070A. The first six bytes are the model number. */
const uint8_t b6neo_model_identity[B6NEO_MODEL_IDENTITY_BYTES] = {
  0x31, 0x30, 0x30, 0x31, 0x39, 0x38, 0x01, 0x00,
  0x00, 0x00, 0x00, 0x02, 0x11, 0x01, 0x00, 0x00,
};

/* These popup slots alias the backing structures still used by screens.c. */
typedef struct {
  uint8_t existing_prompt_state[0x78];
  lv_obj_t *yes_button;
  lv_obj_t *no_button;
} first_upgrade_prompt_t;

typedef struct {
  uint8_t existing_prompt_state[0xF0];
  lv_obj_t *message_box;
} second_upgrade_prompt_t;

#define STOCK_FIRST_UPGRADE_PROMPT (*(first_upgrade_prompt_t *)(uintptr_t)0x2000D94Cu)
#define STOCK_SECOND_UPGRADE_PROMPT (*(second_upgrade_prompt_t *)(uintptr_t)0x2000D9D4u)
#define STOCK_UPGRADE_CONTENT (*(lv_obj_t **)(uintptr_t)0x20002D40u)
#define STOCK_UPGRADE_FOCUSED_WIDGET (*(lv_obj_t **)(uintptr_t)0x20002D44u)

/* Stock 0x20002D48. Captured on LV_EVENT_PRESSED and consumed on deletion. */
static uint16_t confirmed_upgrade_button_index;

void write_system_upgrade_request_record(void);

/* Stock v2.17 decompilation copied here for porting review.
 * Both routines address the same identity page. The stock upgrade writer passes
 * 20 halfwords from a 20-byte buffer. The stock confirmation callback requests
 * a reset even if writing the upgrade record fails.
 */

/* 0x08029578 - Dispatch keypad actions for the System Upgrade confirmation. */
void handle_system_upgrade_input(void)

{
  int yes_button_state;
  int no_button_state;
  uint8_t lv_key;

  if (active_screen_id == B6NEO_SCREEN_SYSTEM_UPGRADE) {
    lv_obj_t *yes_button = STOCK_FIRST_UPGRADE_PROMPT.yes_button;
    lv_obj_t *no_button = STOCK_FIRST_UPGRADE_PROMPT.no_button;
    yes_button_state = lv_btn_get_state(yes_button);
    no_button_state = lv_btn_get_state(no_button);
    switch (keypad_action) {
    case B6NEO_KEY_PC14_TAP:
    case B6NEO_KEY_PC14_HOLD:
      if (STOCK_SECOND_UPGRADE_PROMPT.message_box == STOCK_UPGRADE_FOCUSED_WIDGET) {
        lv_key = LV_KEY_DOWN;
        lv_signal_send(STOCK_UPGRADE_FOCUSED_WIDGET, LV_SIGNAL_CONTROL, &lv_key);
      }
      else {
        lv_btn_set_state(no_button, LV_BTN_STATE_TGL_REL);
        if (yes_button_state == 2) {
          lv_btn_set_state(yes_button, LV_BTN_STATE_PR);
        }
      }
      break;
    case B6NEO_KEY_PA10_TAP:
    case B6NEO_KEY_PA10_HOLD:
      if (STOCK_SECOND_UPGRADE_PROMPT.message_box == STOCK_UPGRADE_FOCUSED_WIDGET) {
        lv_key = LV_KEY_UP;
        lv_signal_send(STOCK_UPGRADE_FOCUSED_WIDGET, LV_SIGNAL_CONTROL, &lv_key);
      }
      else {
        lv_btn_set_state(yes_button, LV_BTN_STATE_TGL_REL);
        if (no_button_state == 2) {
          lv_btn_set_state(no_button, LV_BTN_STATE_PR);
        }
      }
      break;
    case B6NEO_KEY_PC15_TAP:
    case B6NEO_KEY_PC15_HOLD:
      /* With the second prompt open, forward confirmation to its callback. */
      if (STOCK_SECOND_UPGRADE_PROMPT.message_box == STOCK_UPGRADE_FOCUSED_WIDGET) {
        lv_event_send(STOCK_UPGRADE_FOCUSED_WIDGET, LV_EVENT_PRESSED, NULL);
      }
      else if (yes_button_state == LV_BTN_STATE_PR) {
        /* YES on screen 13 opens a second "System Upgrade?" prompt. */
        build_yes_no_confirmation_mbox(STOCK_UPGRADE_CONTENT, (int)(uintptr_t)&STOCK_SECOND_UPGRADE_PROMPT,
                     ((const char *const *)(uintptr_t)system_upgrade_question_table_addr_080296ac)
                         [*(const uint8_t *)*ui_language_state_slot_080296a8],
                     system_upgrade_confirmation_event_cb);
        lv_mbox_stop_auto_close(STOCK_SECOND_UPGRADE_PROMPT.message_box);
        STOCK_UPGRADE_FOCUSED_WIDGET = STOCK_SECOND_UPGRADE_PROMPT.message_box;
      }
      else {
        pop_screen_and_request_transition();
        active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
      }
      break;
    default:
      break;
    }
  }
  return;
}

/* 0x080296BC - Capture the selected button on press. On deletion, YES requests the upgrade reset and NO returns to the first prompt. */
void system_upgrade_confirmation_event_cb(lv_obj_t *message_box, lv_event_t event_id)

{
  if (STOCK_SECOND_UPGRADE_PROMPT.message_box == message_box) {
    if (event_id == LV_EVENT_PRESSED) {
      confirmed_upgrade_button_index = lv_mbox_get_active_btn(message_box);
      lv_mbox_start_auto_close(message_box,0);
    }
    else if (event_id == LV_EVENT_DELETE) {
      STOCK_UPGRADE_FOCUSED_WIDGET = STOCK_FIRST_UPGRADE_PROMPT.yes_button;
      if (confirmed_upgrade_button_index == 0) { /* Index 0 is YES. */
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
  _Alignas(uint16_t) system_identity_record_t upgrade_record;

  upgrade_record.marker[0] = 0x55;
  upgrade_record.marker[1] = 0xAA;
  for (unsigned identity_index = 0; identity_index < B6NEO_MODEL_IDENTITY_BYTES; ++identity_index) {
    upgrade_record.model_identity[identity_index] = b6neo_model_identity[identity_index];
  }
  /* The Thumb code passes 20 halfwords to the flash writer. This
   * reads 40 bytes from a 20-byte stack buffer with 18 initialized bytes.
   * The ordinary startup identity writer passes 10 halfwords. */
  flash_write_status = write_internal_flash_halfwords(
      (int)(uintptr_t)&upgrade_record, STOCK_IDENTITY_FLASH_ADDRESS, 20);
  return;
}

/* Application startup restores the ordinary FF FF header at the
 * identity address also used by write_system_upgrade_request_record. */
void initialize_flash_identity_record(void)

{
  bool identity_needs_rewrite = false;
  _Alignas(uint16_t) system_identity_record_t current_record;

  copy_flash_halfwords((uint16_t *)&current_record,
                       (const uint16_t *)(uintptr_t)STOCK_IDENTITY_FLASH_ADDRESS,
                       sizeof(current_record));
  if (current_record.marker[0] == UINT8_MAX || current_record.marker[1] == UINT8_MAX) {
    for (unsigned identity_index = 0; identity_index < B6NEO_MODEL_IDENTITY_BYTES; ++identity_index) {
      if (current_record.model_identity[identity_index] != b6neo_model_identity[identity_index]) {
        identity_needs_rewrite = true;
        break;
      }
    }
  }
  else {
    identity_needs_rewrite = true;
  }
  if (identity_needs_rewrite) {
    current_record.marker[0] = UINT8_MAX;
    current_record.marker[1] = UINT8_MAX;
    for (unsigned identity_index = 0; identity_index < B6NEO_MODEL_IDENTITY_BYTES; ++identity_index) {
      current_record.model_identity[identity_index] = b6neo_model_identity[identity_index];
    }
    flash_write_status = write_internal_flash_halfwords(
        (int)(uintptr_t)&current_record, STOCK_IDENTITY_FLASH_ADDRESS,
        sizeof(current_record) / sizeof(uint16_t));
  }
  return;
}
