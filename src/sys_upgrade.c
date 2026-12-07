/*
 * Application handoff to the System Upgrade bootloader.
 *
 * Own the upgrade confirmation flow and the bootloader identity record. The stock confirmation callback writes the
 * upgrade marker and requests a reset. The bootloader's interpretation of the record needs verification.
 *
 * Keep PC-side discovery, transfer, and confirmation in tools/flash.py.
 */

#include "sys_upgrade.h"

#include <stdbool.h>
#include <string.h>

#include "b6neo_globals.h"
#include "lvgl.h"
#include "middle/flash_nvm.h"
#include "misc_io.h"
#include "nvm_config.h"
#include "screens.h"
#include "stm32f1xx.h"
#include "ui_handle.h"
#include "ui_text.h"
#include "data/language_string_tables.h"

#define STOCK_IDENTITY_FLASH_ADDRESS 0x0807E800u

typedef union
{
    struct
    {
        uint8_t marker[2];
        uint8_t model_identity[B6NEO_MODEL_IDENTITY_BYTES];
        uint8_t trailing_bytes[2];
    } fields;
    uint16_t halfwords[(2 + B6NEO_MODEL_IDENTITY_BYTES + 2) / sizeof(uint16_t)];
} system_identity_record_t;

_Static_assert(sizeof(system_identity_record_t) == 20, "Stock identity record size");

/* Exact stock template at 0x0804070A. The first six bytes are the model number. */
const uint8_t b6neo_model_identity[B6NEO_MODEL_IDENTITY_BYTES] = {
    0x31,
    0x30,
    0x30,
    0x31,
    0x39,
    0x38,
    0x01,
    0x00,
    0x00,
    0x00,
    0x00,
    0x02,
    0x11,
    0x01,
    0x00,
    0x00,
};

settings_prompt_t system_upgrade_prompt = {0};

static bool write_system_upgrade_request_record(void);

/* 0x08029578 - Dispatch keypad actions for the System Upgrade confirmation. */
void handle_system_upgrade_input(void)

{
    lv_btn_state_t yes_button_state;
    lv_btn_state_t no_button_state;
    uint8_t        lv_key;

    if (active_screen_id == B6NEO_SCREEN_SYSTEM_UPGRADE)
    {
        lv_obj_t* yes_button = system_upgrade_prompt.choices.yes_button;
        lv_obj_t* no_button  = system_upgrade_prompt.choices.no_button;
        yes_button_state     = lv_btn_get_state(yes_button);
        no_button_state      = lv_btn_get_state(no_button);
        switch (keypad_action)
        {
        case B6NEO_KEY_PC14_TAP:
        case B6NEO_KEY_PC14_HOLD:
            if (system_upgrade_prompt.confirmation.message_box == system_upgrade_prompt.focused_widget)
            {
                lv_key = LV_KEY_DOWN;
                lv_signal_send(system_upgrade_prompt.focused_widget, LV_SIGNAL_CONTROL, &lv_key);
            }
            else
            {
                lv_btn_set_state(no_button, LV_BTN_STATE_TGL_REL);
                if (yes_button_state == LV_BTN_STATE_TGL_REL)
                {
                    lv_btn_set_state(yes_button, LV_BTN_STATE_PR);
                }
            }
            break;
        case B6NEO_KEY_PA10_TAP:
        case B6NEO_KEY_PA10_HOLD:
            if (system_upgrade_prompt.confirmation.message_box == system_upgrade_prompt.focused_widget)
            {
                lv_key = LV_KEY_UP;
                lv_signal_send(system_upgrade_prompt.focused_widget, LV_SIGNAL_CONTROL, &lv_key);
            }
            else
            {
                lv_btn_set_state(yes_button, LV_BTN_STATE_TGL_REL);
                if (no_button_state == LV_BTN_STATE_TGL_REL)
                {
                    lv_btn_set_state(no_button, LV_BTN_STATE_PR);
                }
            }
            break;
        case B6NEO_KEY_PC15_TAP:
        case B6NEO_KEY_PC15_HOLD:
            /* With the second prompt open, forward confirmation to its callback. */
            if (system_upgrade_prompt.confirmation.message_box == system_upgrade_prompt.focused_widget)
            {
                lv_event_send(system_upgrade_prompt.focused_widget, LV_EVENT_PRESSED, NULL);
            }
            else if (yes_button_state == LV_BTN_STATE_PR)
            {
                /* YES on screen 13 opens a second "System Upgrade?" prompt. */
                build_yes_no_confirmation_mbox(system_upgrade_prompt.content,
                                               &system_upgrade_prompt.confirmation,
                                               UI_TEXT(system_upgrade_question, ui_selected_language()),
                                               system_upgrade_confirmation_event_cb);
                lv_mbox_stop_auto_close(system_upgrade_prompt.confirmation.message_box);
                system_upgrade_prompt.focused_widget = system_upgrade_prompt.confirmation.message_box;
            }
            else
            {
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

/* Confirm the handoff only on an explicit YES press and a verified write. */
void system_upgrade_confirmation_event_cb(lv_obj_t* message_box, lv_event_t event_id)
{
    if (system_upgrade_prompt.confirmation.message_box == message_box)
    {
        if (event_id == LV_EVENT_PRESSED)
        {
            if (lv_mbox_get_active_btn(message_box) == 0)
            {
                if (write_system_upgrade_request_record())
                {
#if B6NEO_DEBUG
                    if (internal_flash_is_frozen())
                    {
                        lv_mbox_set_text(message_box, UI_TEXT(upgrade_simulated_message, ui_selected_language()));
                        lv_mbox_start_auto_close(message_box, 1500);
                        return;
                    }
#endif
                    NVIC_SystemReset();
                }
                lv_mbox_set_text(message_box, UI_TEXT(upgrade_write_failed_message, ui_selected_language()));
                request_repeating_buzzer_alert();
            }
            else
            {
                lv_mbox_start_auto_close(message_box, 0);
            }
        }
        else if (event_id == LV_EVENT_DELETE)
        {
            system_upgrade_prompt.confirmation.message_box = NULL;
            system_upgrade_prompt.focused_widget           = system_upgrade_prompt.choices.yes_button;
        }
    }
    return;
}

/* Application startup restores the ordinary FF FF header at the
 * identity address also used by
 *
 *
 *
 * write_system_upgrade_request_record. */
void initialize_flash_identity_record(void)

{
    bool                     identity_needs_rewrite = false;
    system_identity_record_t current_record;

    copy_flash_halfwords(current_record.halfwords,
                         (const uint16_t*)(uintptr_t)STOCK_IDENTITY_FLASH_ADDRESS,
                         sizeof(current_record));
    if (current_record.fields.marker[0] == UINT8_MAX || current_record.fields.marker[1] == UINT8_MAX)
    {
        for (unsigned identity_index = 0; identity_index < B6NEO_MODEL_IDENTITY_BYTES; ++identity_index)
        {
            if (current_record.fields.model_identity[identity_index] != b6neo_model_identity[identity_index])
            {
                identity_needs_rewrite = true;
                break;
            }
        }
    }
    else
    {
        identity_needs_rewrite = true;
    }
    if (identity_needs_rewrite)
    {
        current_record.fields.marker[0] = UINT8_MAX;
        current_record.fields.marker[1] = UINT8_MAX;
        for (unsigned identity_index = 0; identity_index < B6NEO_MODEL_IDENTITY_BYTES; ++identity_index)
        {
            current_record.fields.model_identity[identity_index] = b6neo_model_identity[identity_index];
        }
        flash_write_status = write_internal_flash_halfwords(current_record.halfwords,
                                                            STOCK_IDENTITY_FLASH_ADDRESS,
                                                            sizeof(current_record) / sizeof(uint16_t));
    }
    return;
}
/* 0x080239B4 - Write the upgrade marker and model identity to the same flash record used by startup. */
static bool write_system_upgrade_request_record(void)
{
    const uint16_t*          flash_record = (const uint16_t*)(uintptr_t)STOCK_IDENTITY_FLASH_ADDRESS;
    system_identity_record_t upgrade_record;

    copy_flash_halfwords(upgrade_record.halfwords, flash_record, sizeof(upgrade_record));
    upgrade_record.fields.marker[0] = 0x55;
    upgrade_record.fields.marker[1] = 0xAA;
    memcpy(upgrade_record.fields.model_identity, b6neo_model_identity, sizeof(upgrade_record.fields.model_identity));
    flash_write_status =
        write_internal_flash_halfwords(upgrade_record.halfwords,
                                       STOCK_IDENTITY_FLASH_ADDRESS,
                                       sizeof(upgrade_record.halfwords) / sizeof(upgrade_record.halfwords[0]));
#if B6NEO_DEBUG
    if (internal_flash_is_frozen())
    {
        return flash_write_status == HAL_OK;
    }
#endif
    if (flash_write_status == HAL_OK && memcmp(flash_record, upgrade_record.halfwords, sizeof(upgrade_record)) != 0)
    {
        flash_write_status = HAL_ERROR;
    }
    return flash_write_status == HAL_OK;
}

/* Match the stock display by replacing the last byte with the additive checksum. */
void format_b6neo_product_identity(char text[B6NEO_PRODUCT_ID_HEX_LENGTH + 1])
{
    static const char hex_digits[] = "0123456789abcdef";
    uint8_t           checksum     = 0;

    for (unsigned index = 0; index < B6NEO_MODEL_IDENTITY_BYTES; ++index)
    {
        const uint8_t byte = index == B6NEO_MODEL_IDENTITY_BYTES - 1 ? (uint8_t)-checksum : b6neo_model_identity[index];
        text[index * 2]    = hex_digits[byte >> 4];
        text[index * 2 + 1] = hex_digits[byte & 0x0Fu];
        checksum += byte;
    }
    text[B6NEO_PRODUCT_ID_HEX_LENGTH] = '\0';
}
