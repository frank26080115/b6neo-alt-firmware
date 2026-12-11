#include "ui_debug.h"

#if B6NEO_DEBUG
#include <string.h>

#include "calibration.h"
#include "factory_calibration.h"
#include "charge_mgnt.h"
#include "nvm_config.h"
#include "ui_handle.h"

typedef struct
{
    lv_obj_t**         list;
    lv_obj_t**         target;
    lv_obj_t* const*   rows;
    const char* const* names;
    uint8_t            row_count;
    uint8_t            editable_count;
    uint8_t*           editor_id;
    uint8_t*           roller_open;
    lv_obj_t**         unit_label;
} debug_menu_t;

static const char* const charge_rows[] = {"battery-type",
                                          "battery-cell",
                                          "task-mode",
                                          "condition",
                                          "cycle-count",
                                          "charge-current",
                                          "discharge-current",
                                          "cycle-delay",
                                          "temperature-cutoff",
                                          "start",
                                          "back"};
static const char* const system_rows[] = {"dc-input-source",
                                          "task-parameters",
                                          "preferences",
                                          "dc-power",
                                          "smoke-stopper",
                                          "battery-meter",
                                          "factory-settings",
                                          "system-info",
#if B6NEO_DEMO
                                          "demo",
#endif
                                          "system-upgrade",
#if B6NEO_ENABLE_REGULATORY
                                          "regulatory",
#endif
                                          "back"};
static const char* const preference_names[] = {
    "language", "brightness", "buzzer-volume", "completion-signal", "startup-warning", "back"};
static const char* const task_rows[]  = {"safety-timer", "capacity-limit", "trickle-charge", "holding-voltage", "back"};
static const char* const power_rows[] = {"voltage", "current", "start", "back"};
static const char* const input_rows[] = {"profile", "power-limit", "voltage-cutoff", "back"};

static const debug_menu_t menus[B6NEO_SCREEN_COUNT] = {
    [B6NEO_SCREEN_CHARGE_SETTING] =
        {
            .list           = &charge_setting_widgets.list,
            .target         = &charge_setting_widgets.key_target,
            .rows           = charge_setting_rows,
            .names          = charge_rows,
            .row_count      = CHARGE_SETTING_ROW_COUNT,
            .editable_count = CHARGE_SETTING_ROW_START,
            .editor_id      = &charge_setting_widgets.editor_id,
            .roller_open    = &charge_setting_widgets.roller_open,
            .unit_label     = &charge_setting_widgets.condition_unit_label,
        },
    [B6NEO_SCREEN_SYSTEM_SETTING] =
        {
            .list      = &system_setting_widgets.list,
            .rows      = system_setting_rows,
            .names     = system_rows,
            .row_count = SYSTEM_SETTING_ROW_COUNT,
        },
    [B6NEO_SCREEN_SYSTEM_SETTINGS] =
        {
            .list           = &preference_widgets.list,
            .target         = &preference_widgets.key_target,
            .rows           = preference_rows,
            .names          = preference_names,
            .row_count      = PREFERENCE_ROW_COUNT,
            .editable_count = PREFERENCE_ROW_BACK,
            .editor_id      = &preference_widgets.editor_id,
            .roller_open    = &preference_widgets.roller_open,
        },
    [B6NEO_SCREEN_TASK_PARAMETERS] =
        {
            .list           = &task_parameters_menu.list,
            .target         = &task_parameters_menu.key_target,
            .rows           = task_parameters_rows,
            .names          = task_rows,
            .row_count      = TASK_PARAMETERS_ROW_COUNT,
            .editable_count = TASK_PARAMETERS_ROW_BACK,
            .editor_id      = &task_parameters_menu.editor_id,
            .unit_label     = &task_parameters_menu.limit_unit_label,
        },
    [B6NEO_SCREEN_DC_POWER] =
        {
            .list           = &dc_power_widgets.list,
            .target         = &dc_power_widgets.key_target,
            .rows           = dc_power_rows,
            .names          = power_rows,
            .row_count      = DC_POWER_ROW_COUNT,
            .editable_count = DC_POWER_ROW_START,
            .editor_id      = &dc_power_widgets.editor_id,
            .roller_open    = &dc_power_widgets.roller_open,
        },
    [B6NEO_SCREEN_DC_INPUT_SOURCE] =
        {
            .list           = &dc_input_widgets.list,
            .target         = &dc_input_widgets.key_target,
            .rows           = dc_input_rows,
            .names          = input_rows,
            .row_count      = DC_INPUT_ROW_COUNT,
            .editable_count = DC_INPUT_ROW_BACK,
            .editor_id      = &dc_input_editor,
        },
};

static const char invalid_value[] = "value is invalid or out of range";

// -----------------------------------------------------------------------------
// Function Prototypes
// -----------------------------------------------------------------------------

static const debug_menu_t* menu_for_screen(b6neo_screen_id_t screen);
static unsigned            selected_row(const debug_menu_t* menu);
static bool                menu_is_obscured(b6neo_screen_id_t screen);
static const char*         prompt_selection(const settings_prompt_t* prompt);
static const char*         voltage_calibration_selection(void);
static bool set_editor_value(b6neo_screen_id_t screen, unsigned row, lv_obj_t* editor, const char* argument);
static void cancel_editor(const debug_menu_t* menu, lv_obj_t* editor, bool dc_profile);
static bool parse_decimal(const char* text, unsigned decimal_places, int32_t* result);
static bool select_roller_value(lv_obj_t* roller, const char* text);
static bool select_dc_profile(const char* text);

// -----------------------------------------------------------------------------
// UI Inspection and Editing
// -----------------------------------------------------------------------------

const char* debug_selected_ui_item(b6neo_screen_id_t screen)
{
    const debug_menu_t* const menu              = menu_for_screen(screen);
    lv_obj_t* const           cell_count_dialog = get_cell_count_confirmation_dialog();
    if (cell_count_dialog != NULL)
    {
        lv_obj_t* const buttons = lv_mbox_get_btnm(cell_count_dialog);
        return lv_btnm_get_pressed_btn(buttons) == 0 ? "detected-cell-count-yes" : "detected-cell-count-no";
    }
    if (charger_fatal_fault() != CHARGER_FAULT_NONE || menu_is_obscured(screen))
    {
        return "none";
    }
    if (menu != NULL)
    {
        unsigned row = selected_row(menu);
        return row < menu->row_count ? menu->names[row] : "none";
    }
    switch (screen)
    {
#ifndef B6NEO_USE_OLD_FACTORY_CALIBRATION
    case B6NEO_SCREEN_CALIBRATE:
        return factory_calibration_selection();
#endif
    case B6NEO_SCREEN_FACTORY_SETTINGS:
        return prompt_selection(&factory_settings_prompt);
    case B6NEO_SCREEN_SYSTEM_UPGRADE:
        return prompt_selection(&system_upgrade_prompt);
    case B6NEO_SCREEN_VOLTAGE_CALIBRATION:
        return voltage_calibration_selection();
    default:
        return "none";
    }
}

const char* debug_set_selected_ui_value(const char* argument)
{
    const b6neo_screen_id_t screen = debug_displayed_screen();
    if (charger_fatal_fault() != CHARGER_FAULT_NONE || screen != active_screen_id ||
        screen != get_requested_screen_id() || menu_is_obscured(screen))
    {
        return "another screen or dialog has focus";
    }
#ifndef B6NEO_USE_OLD_FACTORY_CALIBRATION
    if (screen == B6NEO_SCREEN_CALIBRATE)
    {
        int32_t millivolts;
        return parse_decimal(argument, 3, &millivolts) && factory_calibration_set_reference(millivolts) ? NULL
                                                                                                        : invalid_value;
    }
#endif
    if (screen == B6NEO_SCREEN_VOLTAGE_CALIBRATION)
    {
        const char* selection = voltage_calibration_selection();
        if (strstr(selection, "reference") == NULL)
        {
            return "selected item is not adjustable";
        }
        int32_t millivolts;
        return parse_decimal(argument, 3, &millivolts) && debug_set_voltage_calibration_reference(millivolts)
                   ? NULL
                   : invalid_value;
    }

    const debug_menu_t* const menu = menu_for_screen(screen);
    const unsigned            row  = selected_row(menu);
    if (menu == NULL || row >= menu->editable_count)
    {
        return "selected item is not adjustable";
    }

    const bool     opening_editor       = *menu->target == *menu->list;
    const bool     dc_profile           = screen == B6NEO_SCREEN_DC_INPUT_SOURCE && row == DC_INPUT_ROW_PROFILE;
    const bool     dc_power             = screen == B6NEO_SCREEN_DC_POWER;
    const uint8_t  saved_task_mode      = STOCK_PRIMARY_SETTINGS.fields.task.task_mode;
    const uint16_t saved_voltage        = STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv;
    const uint16_t saved_current        = STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma;
    const uint16_t saved_charge_current = STOCK_PRIMARY_SETTINGS.fields.task_charge_current_ma;
    const uint32_t saved_current_limit  = STOCK_DC_OUTPUT_CURRENT_LIMIT_MA;
    if (opening_editor)
    {
        /* Only adjustable rows reach this event. Start, Back, and submenu rows are never activated. */
        lv_event_send(menu->rows[row], LV_EVENT_PRESSED, NULL);
    }
    lv_obj_t* const editor       = *menu->target;
    const bool      editor_ready = editor != NULL && editor != *menu->list;
    if (editor_ready)
    {
        if (dc_profile ? select_dc_profile(argument) : set_editor_value(screen, row, editor, argument))
        {
            return NULL;
        }
        if (opening_editor)
        {
            cancel_editor(menu, editor, dc_profile);
        }
    }
    if (opening_editor && screen == B6NEO_SCREEN_CHARGE_SETTING && row == CHARGE_SETTING_ROW_TASK_MODE)
    {
        STOCK_PRIMARY_SETTINGS.fields.task.task_mode = saved_task_mode;
    }
    if (opening_editor && dc_power)
    {
        /* Opening the native DC editor can clamp its existing setpoints to the live input budget. */
        STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv   = saved_voltage;
        STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma   = saved_current;
        STOCK_PRIMARY_SETTINGS.fields.task_charge_current_ma = saved_charge_current;
        STOCK_DC_OUTPUT_CURRENT_LIMIT_MA                     = saved_current_limit;
    }
    return editor_ready ? invalid_value : "selected item cannot be edited now";
}

static bool set_editor_value(b6neo_screen_id_t screen, unsigned row, lv_obj_t* editor, const char* argument)
{
    /* Only these rows open rollers. The other editable rows use the shared numeric editor. */
    const bool roller = (screen == B6NEO_SCREEN_CHARGE_SETTING &&
                         (row == CHARGE_SETTING_ROW_BATTERY_TYPE || row == CHARGE_SETTING_ROW_TASK_MODE)) ||
                        (screen == B6NEO_SCREEN_SYSTEM_SETTINGS && row != PREFERENCE_ROW_BRIGHTNESS &&
                         row != PREFERENCE_ROW_BUZZER_VOLUME) ||
                        (screen == B6NEO_SCREEN_TASK_PARAMETERS && row >= TASK_PARAMETERS_ROW_TRICKLE_CHARGE);
    if (roller)
    {
        return select_roller_value(editor, argument);
    }

    const lv_spinbox_ext_t* const spinbox = lv_obj_get_ext_attr(editor);
    const unsigned decimals   = spinbox->dec_point_pos == 0 ? 0 : spinbox->digit_count - spinbox->dec_point_pos;
    const bool     passthru   = screen == B6NEO_SCREEN_SMOKE_STOPPER && row == DC_POWER_ROW_VOLTAGE;
    const bool     task_limit = screen == B6NEO_SCREEN_TASK_PARAMETERS;
    int32_t        minimum    = spinbox->range_min;
    int32_t        maximum    = spinbox->range_max;
    int32_t        step       = 1;
    if (screen == B6NEO_SCREEN_CHARGE_SETTING && row == CHARGE_SETTING_ROW_CONDITION)
    {
        step = get_battery_condition_editor().step;
    }
    if (screen == B6NEO_SCREEN_CHARGE_SETTING && row == CHARGE_SETTING_ROW_CELL_COUNT &&
        STOCK_PRIMARY_SETTINGS.fields.task.chemistry == BATTERY_CHEMISTRY_LEAD_ACID)
    {
        step = 3;
    }
    if (screen == B6NEO_SCREEN_DC_INPUT_SOURCE)
    {
        if (row == DC_INPUT_ROW_POWER_LIMIT)
        {
            step = 5;
        }
        else
        {
            maximum = dc_input_cutoff_max_tenths_v();
        }
    }
    if (task_limit && row == TASK_PARAMETERS_ROW_CAPACITY)
    {
        step = CAPACITY_STEP_MAH;
    }

    int32_t value;
    if (passthru && strcmp(argument, "Passthru") == 0)
    {
        value = minimum;
    }
    else if (task_limit && strcmp(argument, "off") == 0)
    {
        value = 0;
    }
    else
    {
        minimum += passthru;
        maximum -= passthru;
        if (!parse_decimal(argument, decimals, &value) || value < minimum || value > maximum || step <= 0 ||
            (value - minimum) % step != 0)
        {
            return false;
        }
    }
    if (screen == B6NEO_SCREEN_DC_INPUT_SOURCE && row == DC_INPUT_ROW_VOLTAGE_CUTOFF)
    {
        lv_spinbox_set_range(editor, minimum, maximum);
    }
    lv_spinbox_set_value(editor, value);
    lv_event_send(editor, LV_EVENT_PRESSED, NULL);
    return true;
}

static bool select_roller_value(lv_obj_t* roller, const char* text)
{
    const char*  option      = lv_roller_get_options(roller);
    const size_t text_length = strlen(text);
    int32_t      index;
    const bool   numeric = parse_decimal(text, 0, &index);
    for (unsigned i = 0; option != NULL; ++i)
    {
        const char*  end    = strchr(option, '\n');
        const size_t length = end == NULL ? strlen(option) : (size_t)(end - option);
        if ((numeric && index == (int32_t)i) || (text_length == length && strncmp(option, text, length) == 0))
        {
            lv_roller_set_selected(roller, i, LV_ANIM_OFF);
            lv_event_send(roller, LV_EVENT_PRESSED, NULL);
            return true;
        }
        option = end == NULL ? NULL : end + 1;
    }
    return false;
}

static bool select_dc_profile(const char* text)
{
    int32_t    index;
    const bool numeric = parse_decimal(text, 0, &index);
    for (unsigned i = 0; i <= highest_selectable_dc_input_profile &&
                         i < sizeof(dc_input_profile_buttons) / sizeof(dc_input_profile_buttons[0]);
         ++i)
    {
        const char* label = lv_list_get_btn_text(dc_input_profile_buttons[i]);
        if ((numeric && index == (int32_t)i) || (label != NULL && strcmp(text, label) == 0))
        {
            debug_confirm_dc_input_profile((uint8_t)i);
            return true;
        }
    }
    return false;
}

static void cancel_editor(const debug_menu_t* menu, lv_obj_t* editor, bool dc_profile)
{
    *menu->target    = *menu->list;
    *menu->editor_id = 0;
    if (menu->roller_open != NULL)
    {
        *menu->roller_open = 0;
    }
    if (menu->unit_label != NULL)
    {
        *menu->unit_label = NULL;
    }
    if (dc_profile)
    {
        dc_input_widgets.profile_list  = NULL;
        dc_input_widgets.profile_popup = NULL;
    }
    lv_obj_set_event_cb(editor, NULL);
    lv_obj_del(editor);
}

static const debug_menu_t* menu_for_screen(b6neo_screen_id_t screen)
{
    if (screen == B6NEO_SCREEN_SMOKE_STOPPER)
    {
        screen = B6NEO_SCREEN_DC_POWER;
    }
    return (unsigned)screen < B6NEO_SCREEN_COUNT && menus[screen].list != NULL ? &menus[screen] : NULL;
}

static unsigned selected_row(const debug_menu_t* menu)
{
    if (menu != NULL && *menu->list != NULL)
    {
        const lv_obj_t* selected = lv_list_get_btn_selected(*menu->list);
        if (selected != NULL && !lv_obj_get_hidden(selected))
        {
            for (unsigned row = 0; row < menu->row_count; ++row)
            {
                if (menu->rows[row] == selected)
                {
                    return row;
                }
            }
        }
    }
    return UINT8_MAX;
}

static bool menu_is_obscured(b6neo_screen_id_t screen)
{
    if (get_cell_count_confirmation_dialog() != NULL)
    {
        return true;
    }
    switch (screen)
    {
    case B6NEO_SCREEN_CHARGE_SETTING:
        return charge_setting_widgets.cutoff_warning != NULL ||
               charge_setting_widgets.editor_id == CHARGE_SETTING_EDITOR_START_FAULT;
    case B6NEO_SCREEN_DC_POWER:
    case B6NEO_SCREEN_SMOKE_STOPPER:
        return dc_power_widgets.output_validation_dialog != NULL || dc_power_widgets.battery_warning_dialog != NULL;
    default:
        return false;
    }
}

static const char* prompt_selection(const settings_prompt_t* prompt)
{
    if (prompt->focused_widget == NULL)
    {
        return "none";
    }
    if (prompt->focused_widget == prompt->confirmation.message_box)
    {
        const unsigned button = lv_mbox_get_active_btn(prompt->confirmation.message_box);
        return button == 0 ? "confirm-yes" : button == 1 ? "confirm-no" : "none";
    }
    return prompt->focused_widget == prompt->choices.yes_button ? "yes" : "no";
}

static const char* voltage_calibration_selection(void)
{
    static const char* const cells[] = {"cell-1-reference",
                                        "cell-2-reference",
                                        "cell-3-reference",
                                        "cell-4-reference",
                                        "cell-5-reference",
                                        "cell-6-reference",
                                        "start",
                                        "back"};
    static const char* const pack[]  = {"pack-reference", "start", "back"};
    const unsigned           row     = voltage_calibration_editor.selected_item;
    switch (charger_runtime_state.voltage_calibration_mode)
    {
    case VOLTAGE_CALIBRATION_CELLS:
        return row < sizeof(cells) / sizeof(cells[0]) ? cells[row] : "none";
    case VOLTAGE_CALIBRATION_PACK:
        return row < sizeof(pack) / sizeof(pack[0]) ? pack[row] : "none";
    default:
        return "none";
    }
}

/* Parse a decimal exactly in the editor's displayed units. Extra trailing zeroes are harmless. */
static bool parse_decimal(const char* text, unsigned decimal_places, int32_t* result)
{
    const bool negative = *text == '-';
    if (negative || *text == '+')
    {
        ++text;
    }
    const uint32_t limit      = (uint32_t)INT32_MAX + negative;
    uint32_t       value      = 0;
    bool           have_digit = false;
    bool           fraction   = false;
    for (; *text != '\0'; ++text)
    {
        if (*text == '.' && !fraction)
        {
            fraction = true;
            continue;
        }
        if (*text < '0' || *text > '9')
        {
            return false;
        }
        have_digit           = true;
        const uint32_t digit = (uint32_t)(*text - '0');
        if (fraction && decimal_places == 0)
        {
            if (digit != 0)
            {
                return false;
            }
            continue;
        }
        if (value > (limit - digit) / 10u)
        {
            return false;
        }
        value = value * 10u + digit;
        decimal_places -= fraction;
    }
    for (; decimal_places > 0 && value <= limit / 10u; --decimal_places)
    {
        value *= 10u;
    }
    if (!have_digit || decimal_places != 0)
    {
        return false;
    }
    *result = negative ? (int32_t)(-(int64_t)value) : (int32_t)value;
    return true;
}
#endif
