/*
 * Handle user interactions with settings and task menus. Apply edits through the owning modules and use screens.c
 * to
 * build and refresh the UI.
 */

#include "ui_handle.h"

#if B6NEO_DEBUG
#include "ui_debug.h"
#endif
#include "ui_text.h"
#include "data/language_string_tables.h"

#include <stddef.h>

#include "calibration.h"
#include "charge_mgnt.h"
#include "hw_self_test.h"
#include "init.h"
#include "lv_utils.h"
#include "middle/lcd.h"
#include "nvm_config.h"
#include "screens.h"
#include "main.h"
#include "misc_io.h"

typedef enum
{
    TASK_PARAMETERS_EDITOR_NONE            = 0,
    TASK_PARAMETERS_EDITOR_SAFETY_TIMER    = 1,
    TASK_PARAMETERS_EDITOR_CAPACITY        = 2,
    TASK_PARAMETERS_EDITOR_TRICKLE_CHARGE  = 3,
    TASK_PARAMETERS_EDITOR_HOLDING_VOLTAGE = 4,
} task_parameters_editor_t;

typedef enum
{
    PREFERENCE_EDITOR_NONE              = 0,
    PREFERENCE_EDITOR_LANGUAGE          = 1,
    PREFERENCE_EDITOR_BRIGHTNESS        = 4,
    PREFERENCE_EDITOR_BUZZER_VOLUME     = 5,
    PREFERENCE_EDITOR_COMPLETION_SIGNAL = 6,
    PREFERENCE_EDITOR_STARTUP_WARNING   = 7,
} preference_editor_t;

enum
{
    CHARGE_SETTING_EVENT_ID_LIMIT          = 0x13,
    SYSTEM_SETTING_REPEAT_PRESS_ON_HOLD_ID = SYSTEM_SETTING_ROW_COUNT,
    CELL_COUNT_CONFIRM_DELAY_MS            = 200,
};

typedef struct
{
    lv_obj_t* previous_selection;
    uint8_t   selection_seeded;
} charge_setting_navigation_t;

task_parameters_menu_t task_parameters_menu = {0};
lv_obj_t*              task_parameters_rows[TASK_PARAMETERS_ROW_COUNT];

/* The builders populate widget handles and the key handlers share them. */
charge_setting_widgets_t charge_setting_widgets = {0};
lv_obj_t*                charge_setting_rows[CHARGE_SETTING_ROW_COUNT];
/* Only this handler uses the stock selection slots at 0x20002C30 and 0x20002C34. */
static charge_setting_navigation_t charge_setting_navigation = {0};
static confirmation_mbox_t         cell_count_confirmation;
static uint32_t                    cell_count_changed_ms;
static uint8_t                     observed_series_cells;
static uint8_t                     observed_saved_series_cells;
static battery_chemistry_t         observed_chemistry;
static bool                        cell_count_answered;

preference_widgets_t preference_widgets = {0};
lv_obj_t*            preference_rows[PREFERENCE_ROW_COUNT];
dc_power_widgets_t   dc_power_widgets = {0};
lv_obj_t*            dc_power_rows[DC_POWER_ROW_COUNT];
dc_input_widgets_t   dc_input_widgets = {0};
lv_obj_t*            dc_input_rows[DC_INPUT_ROW_COUNT];

system_setting_widgets_t system_setting_widgets = {0};
lv_obj_t*                system_setting_rows[SYSTEM_SETTING_ROW_COUNT];

/* Buttons for the Adapter, Battery and PSA100 profiles. PSA100 is a SkyRC 20 V power supply. */
lv_obj_t* dc_input_profile_buttons[3];

settings_prompt_t factory_settings_prompt = {0};

static uint16_t            factory_confirmation_choice = 0;
static confirmation_mbox_t resistance_test_confirmation;

/* Stock 0x0805818E. Nickel values are negative delta-peak magnitudes in mV. */
static const uint16_t charge_condition_presets_mv[BATTERY_CHEMISTRY_COUNT][46] = {
    [BATTERY_CHEMISTRY_LIPO]      = {4150, 4160, 4170, 4180, 4190, 4200, 4210, 4220, 4230, 4240, 4250},
    [BATTERY_CHEMISTRY_LI_ION]    = {4050, 4060, 4070, 4080, 4090, 4100, 4110, 4120, 4130, 4140, 4150,
                                     4160, 4170, 4180, 4190, 4200, 4210, 4220, 4230, 4240, 4250},
    [BATTERY_CHEMISTRY_LIFE]      = {3580, 3590, 3600, 3610, 3620, 3630, 3640, 3650, 3660, 3670, 3680, 3690, 3700},
    [BATTERY_CHEMISTRY_LIHV]      = {4250, 4260, 4270, 4280, 4290, 4300, 4310, 4320, 4330, 4340, 4350, 4360, 4370,
                                     4380, 4390, 4400, 4410, 4420, 4430, 4440, 4450, 4460, 4470, 4480, 4490, 4500},
    [BATTERY_CHEMISTRY_NIMH]      = {3, 4, 5, 6, 7, 8, 9, 10, 11, 12},
    [BATTERY_CHEMISTRY_NICD]      = {3, 4, 5, 6, 7, 8, 9, 10, 11, 12},
    [BATTERY_CHEMISTRY_LEAD_ACID] = {2300, 2310, 2320, 2330, 2340, 2350, 2360, 2370, 2380, 2390, 2400, 2410,
                                     2420, 2430, 2440, 2450, 2460, 2470, 2480, 2490, 2500, 2510, 2520, 2530,
                                     2540, 2550, 2560, 2570, 2580, 2590, 2600, 2610, 2620, 2630, 2640, 2650,
                                     2660, 2670, 2680, 2690, 2700, 2710, 2720, 2730, 2740, 2750},
};

/* Stock 0x08058412. Charge conditions use the separate table above. */
static const uint16_t discharge_condition_presets_mv[BATTERY_CHEMISTRY_COUNT][5] = {
    [BATTERY_CHEMISTRY_LIPO]      = {3000, 3100, 3200, 3300, 3400},
    [BATTERY_CHEMISTRY_LI_ION]    = {2900, 3000, 3100, 3200, 3300},
    [BATTERY_CHEMISTRY_LIFE]      = {2600, 2700, 2800, 2900, 3000},
    [BATTERY_CHEMISTRY_LIHV]      = {3100, 3200, 3300, 3400, 3500},
    [BATTERY_CHEMISTRY_NIMH]      = {600, 700, 800, 900, 1000},
    [BATTERY_CHEMISTRY_NICD]      = {600, 700, 800, 900, 1000},
    [BATTERY_CHEMISTRY_LEAD_ACID] = {1800, 1900, 2000},
};

/* Stock DC input popup selection byte at 0x20002DBC. */
uint8_t dc_input_editor = DC_INPUT_EDITOR_CLOSED;

// -----------------------------------------------------------------------------
// Function Prototypes
// -----------------------------------------------------------------------------

static void leave_dc_power_screen(void);
static void leave_dc_input_source_screen(void);
static void handle_numeric_editor_key(lv_obj_t* spinbox, int32_t tap_step, int32_t hold_step, bool confirm_on_hold);
static void close_task_parameter_editor(lv_obj_t* editor, task_parameters_row_t row);
static void close_preference_roller(lv_obj_t* roller);
static void close_dc_power_editor(lv_obj_t* editor);
static void confirm_dc_input_profile(void);
static void close_dc_input_editor(lv_obj_t* roller);
static void request_charge_setting_start(void);
static void set_battery_series_cell_count(uint8_t series_cells);
static void cell_count_confirmation_event_cb(lv_obj_t* message_box, lv_event_t event);
static void handle_yes_no_confirmation_input(lv_obj_t* message_box, b6neo_keypad_action_t action);
static void resistance_test_confirmation_event_cb(lv_obj_t* message_box, lv_event_t event);

/* Stock v2.17 routines retained for porting review. */

// -----------------------------------------------------------------------------
// Main Charger Input
// -----------------------------------------------------------------------------

uint32_t handle_main_charger_screen_input(b6neo_keypad_action_t key_action)

{
    if (startup_splash_is_active())
    {
        return 0;
    }

    battery_task_settings_prefix_t* const task      = &STOCK_PRIMARY_SETTINGS.fields.task;
    charger_runtime_measurements_t* const runtime   = &charger_runtime_state;
    const battery_chemistry_t             chemistry = task->chemistry;
    const bool nickel_selected = chemistry == BATTERY_CHEMISTRY_NIMH || chemistry == BATTERY_CHEMISTRY_NICD;
    if ((nickel_selected && task->task_mode != NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE &&
         task->task_mode != NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE) ||
        chemistry <= BATTERY_CHEMISTRY_LIHV || chemistry == BATTERY_CHEMISTRY_LEAD_ACID)
    {
        dashboard_show_cycle_count = 0;
    }
    if ((active_screen_id == B6NEO_SCREEN_MAIN_CHARGER) && (key_action != B6NEO_KEY_NONE))
    {
        if (startup_warning_active != 0 || main_fault_overlay.active != 0)
        {
            if (main_fault_overlay.active != 0 &&
                charger_input_state.input_voltage_mv < STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv &&
                key_action == B6NEO_KEY_PC15_HOLD)
            {
                dismiss_dashboard_overlays_on_key();
                active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
                push_screen_and_request_transition(active_screen_id);
                return 0;
            }
            goto dismiss_current_overlays;
        }
        if (is_stop_confirmation_open() && (key_action == B6NEO_KEY_PA10_TAP || key_action == B6NEO_KEY_PC15_HOLD ||
                                            key_action == B6NEO_KEY_ALL_THREE_HOLD))
        {
            return 0;
        }
        else
        {
            bool stop_output_requested = false;
            switch (key_action)
            {
            case B6NEO_KEY_PC14_TAP: /* Minus. Idle lithium stays on the dashboard. */
                if (!is_stop_confirmation_open())
                {
                    if (is_nickel_cycle_task_selected())
                    {
                        dashboard_show_cycle_count = dashboard_show_cycle_count == 0;
                    }
                }
                else
                {
                    dismiss_stop_confirmation_dialog();
                }
                break;
            case B6NEO_KEY_PA10_TAP: /* Plus opens Cell Monitor (normally at Cell Voltage). */
                if (runtime->task_status == CHARGER_TASK_STATUS_STOPPED)
                {
                    cell_monitor_error_exit_latched = 1;
                }
                active_screen_id = B6NEO_SCREEN_CELL_MONITOR;
                push_screen_and_request_transition(active_screen_id);
                break;
            case B6NEO_KEY_PC15_TAP: /* Enter */
                if (task->active_mode == BATTERY_TASK_INACTIVE)
                {
                    STOCK_DASHBOARD_CONFIRM_PRESS_COUNT = STOCK_DASHBOARD_CONFIRM_PRESS_COUNT + 1;
                }
                if (!is_stop_confirmation_open())
                {
                    if (runtime->task_status == CHARGER_TASK_STATUS_COMPLETE)
                    {
                        runtime->task_status  = CHARGER_TASK_STATUS_IDLE;
                        task->active_mode     = BATTERY_TASK_INACTIVE;
                        stop_output_requested = true;
                    }
                    else if (task->active_mode == BATTERY_TASK_ACTIVE)
                    {
                        update_stop_confirm_dialog(main_charger_screen_root);
                    }
                    else if (runtime->task_status == CHARGER_TASK_STATUS_STOPPED)
                    {
                        runtime->task_status  = CHARGER_TASK_STATUS_IDLE;
                        task->active_mode     = BATTERY_TASK_INACTIVE;
                        stop_output_requested = true;
                    }
                    else if ((task->active_mode == BATTERY_TASK_INACTIVE) && (1 < STOCK_DASHBOARD_CONFIRM_PRESS_COUNT))
                    {
                        active_screen_id = B6NEO_SCREEN_CHARGE_SETTING;
                        push_screen_and_request_transition(active_screen_id);
                    }
                }
                else
                {
                    STOCK_DASHBOARD_CONFIRM_PRESS_COUNT = 1;
                    dismiss_stop_confirmation_dialog();
                    runtime->task_status  = CHARGER_TASK_STATUS_IDLE;
                    task->active_mode     = BATTERY_TASK_INACTIVE;
                    stop_output_requested = true;
                }
                silence_completion_buzzer_sequence();
                break;
            case B6NEO_KEY_PC15_HOLD:
                active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
                push_screen_and_request_transition(active_screen_id);
                break;
            case B6NEO_KEY_ALL_THREE_HOLD:
                active_screen_id = B6NEO_SCREEN_CALIBRATE;
                push_screen_and_request_transition(B6NEO_SCREEN_CALIBRATE);
                task->active_mode     = BATTERY_TASK_INACTIVE;
                stop_output_requested = true;
                break;
            default:
                break;
            }
            if (stop_output_requested)
            {
                const uint8_t stopped_mode = stop_charger_output_and_clear_mode();
                if (stopped_mode == CHARGER_OUTPUT_DC_POWER)
                {
                    show_dc_output_menu(dc_power_session_mode);
                    clear_session_measurements_on_fault();
                    return 1;
                }
            }
            clear_session_measurements_on_fault();
        dismiss_current_overlays:
            if (dismiss_dashboard_overlays_on_key())
            {
                STOCK_DASHBOARD_CONFIRM_PRESS_COUNT = 0;
                clear_main_charger_screen();
                initialize_main_charger_screen();
                refresh_main_charger_readouts();
            }
            return 1;
        }
    }
    return 0;
}

// -----------------------------------------------------------------------------
// Menu and Screen Input
// -----------------------------------------------------------------------------

/* 0x08026C68 - Navigate the task limits or step the active editor. */
void handle_task_parameters_input(void)
{
    task_parameters_menu_t* const menu      = &task_parameters_menu;
    lv_obj_t* const               first_row = task_parameters_rows[TASK_PARAMETERS_ROW_SAFETY_TIMER];
    lv_obj_t* const               back_row  = task_parameters_rows[TASK_PARAMETERS_ROW_BACK];
    uint8_t                       control_key;

    if (active_screen_id != B6NEO_SCREEN_TASK_PARAMETERS || keypad_action == B6NEO_KEY_NONE)
    {
        return;
    }
    const bool editing_timer = menu->editor_id == TASK_PARAMETERS_EDITOR_SAFETY_TIMER;
    if (editing_timer || menu->editor_id == TASK_PARAMETERS_EDITOR_CAPACITY)
    {
        handle_numeric_editor_key(menu->key_target,
                                  editing_timer ? 1 : CAPACITY_STEP_MAH,
                                  editing_timer ? SAFETY_TIMER_HOLD_STEP_MINUTES : CAPACITY_HOLD_STEP_MAH,
                                  false);
        if (keypad_action == B6NEO_KEY_PC15_TAP)
        {
            menu->navigation_seeded = 0;
        }
        return;
    }

    lv_obj_t* selected_row = menu->key_target == menu->list ? lv_list_get_btn_selected(menu->list) : NULL;

    switch (keypad_action)
    {
    case B6NEO_KEY_PC14_TAP:
        control_key = LV_KEY_DOWN;
        lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
        if (selected_row == back_row && menu->previous_selection == back_row && menu->key_target == menu->list)
        {
            lv_list_set_btn_selected(menu->list, first_row);
        }
        break;
    case B6NEO_KEY_PA10_TAP:
        control_key = LV_KEY_UP;
        lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
        if (menu->navigation_seeded == 0)
        {
            menu->previous_selection = selected_row;
            menu->navigation_seeded  = 1;
        }
        if (selected_row == first_row && menu->previous_selection == first_row && menu->key_target == menu->list)
        {
            lv_list_set_btn_selected(menu->list, back_row);
        }
        break;
    case B6NEO_KEY_PC15_TAP:
        lv_event_send(menu->key_target, LV_EVENT_PRESSED, NULL);
        menu->navigation_seeded = 0;
        break;
    case B6NEO_KEY_PC14_HOLD:
    case B6NEO_KEY_PA10_HOLD:
        keypad_hold_rearm_request = 1;
        break;
    case B6NEO_KEY_PC15_HOLD:
        if (menu->editor_id == TASK_PARAMETERS_EDITOR_NONE)
        {
            pop_screen_and_request_transition();
            active_screen_id      = B6NEO_SCREEN_SYSTEM_SETTING;
            settings_save_pending = 1;
        }
        break;
    default:
        break;
    }

    if (keypad_action == B6NEO_KEY_PC14_TAP || keypad_action == B6NEO_KEY_PA10_TAP)
    {
        realign_end_of_charge_value_labels();
    }
    menu->previous_selection = lv_list_get_btn_selected(menu->list);
}

/* 0x0802628C - Dispatch keypad actions for screen 4. Wrap selection between the first and last rows. */
void handle_system_settings_menu_input(void)

{
    system_setting_widgets_t* const menu         = &system_setting_widgets;
    lv_obj_t*                       selected_row = lv_list_get_btn_selected(menu->key_target);
    uint8_t                         control_key;

    if ((active_screen_id == B6NEO_SCREEN_SYSTEM_SETTING) && (keypad_action != B6NEO_KEY_NONE))
    {
        switch (keypad_action)
        {
        case B6NEO_KEY_PC14_TAP:
        case B6NEO_KEY_PC14_HOLD:
            control_key = LV_KEY_DOWN; /* LV_KEY_DOWN via the list control signal. */
            lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
            if (((system_setting_rows[SYSTEM_SETTING_ROW_BACK] == selected_row) &&
                 (system_setting_rows[SYSTEM_SETTING_ROW_BACK] == menu->previous_selection)) &&
                (menu->key_target == menu->list))
            {
                lv_list_set_btn_selected(menu->list, system_setting_rows[SYSTEM_SETTING_ROW_DC_INPUT_SOURCE]);
            }
            refresh_system_settings_menu_highlight();
            break;
        case B6NEO_KEY_PA10_TAP:
        case B6NEO_KEY_PA10_HOLD:
            control_key = LV_KEY_UP; /* LV_KEY_UP via the list control signal. */
            lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
            if (menu->selection_seeded == 0)
            {
                menu->previous_selection = selected_row;
                menu->selection_seeded   = 1;
            }
            if (((system_setting_rows[SYSTEM_SETTING_ROW_DC_INPUT_SOURCE] == selected_row) &&
                 (system_setting_rows[SYSTEM_SETTING_ROW_DC_INPUT_SOURCE] == menu->previous_selection)) &&
                (menu->key_target == menu->list))
            {
                lv_list_set_btn_selected(menu->list, system_setting_rows[SYSTEM_SETTING_ROW_BACK]);
            }
            refresh_system_settings_menu_highlight();
            break;
        case B6NEO_KEY_PC15_TAP:
            lv_event_send(menu->key_target, LV_EVENT_PRESSED, NULL);
            menu->selection_seeded = 0;
            break;
        case B6NEO_KEY_PC15_HOLD:
            if (menu->last_opened_row == SYSTEM_SETTING_REPEAT_PRESS_ON_HOLD_ID)
            {
                lv_event_send(menu->key_target, LV_EVENT_PRESSED, NULL);
            }
            else
            {
                pop_screen_and_request_transition();
                active_screen_id = B6NEO_SCREEN_MAIN_CHARGER;
                if (get_requested_screen_id() != B6NEO_SCREEN_MAIN_CHARGER)
                {
                    set_requested_screen_id(B6NEO_SCREEN_MAIN_CHARGER);
                }
            }
            break;
        default:
            break;
        }
        selected_row             = lv_list_get_btn_selected(menu->list);
        menu->previous_selection = selected_row;
    }
    return;
}

/* 0x08025024 - Dispatch keypad actions for the DC Input Source screen. */
void handle_dc_input_source_menu_input(void)

{
    dc_input_widgets_t* const          menu         = &dc_input_widgets;
    secondary_settings_record_t* const settings     = &STOCK_SECONDARY_SETTINGS;
    lv_obj_t* const                    selected_row = lv_list_get_btn_selected(menu->list);
    uint8_t                            control_key;
    if ((active_screen_id == B6NEO_SCREEN_DC_INPUT_SOURCE) && (keypad_action != B6NEO_KEY_NONE))
    {
        if (dc_input_editor == DC_INPUT_EDITOR_POWER_LIMIT || dc_input_editor == DC_INPUT_EDITOR_VOLTAGE_CUTOFF)
        {
            const bool editing_power = dc_input_editor == DC_INPUT_EDITOR_POWER_LIMIT;
            if (!editing_power)
            {
                lv_spinbox_set_range(menu->key_target, DC_INPUT_CUTOFF_MIN_TENTHS_V, dc_input_cutoff_max_tenths_v());
                lv_spinbox_set_value(menu->key_target, lv_spinbox_get_value(menu->key_target));
            }
            handle_numeric_editor_key(menu->key_target, editing_power ? 5 : 1, editing_power ? 20 : 5, true);
            return;
        }
        switch (keypad_action)
        {
        case B6NEO_KEY_PC14_TAP:
            if (dc_input_editor == DC_INPUT_EDITOR_PROFILE)
            {
                if (settings->fields.dc_input_profile < highest_selectable_dc_input_profile)
                {
                    settings->fields.dc_input_profile = settings->fields.dc_input_profile + 1;
                }
                lv_list_set_btn_selected(menu->profile_list,
                                         dc_input_profile_buttons[settings->fields.dc_input_profile]);
            }
            else
            {
                control_key = LV_KEY_DOWN;
                lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
                if (((dc_input_rows[DC_INPUT_ROW_BACK] == selected_row) &&
                     (dc_input_rows[DC_INPUT_ROW_BACK] == menu->previous_selection)) &&
                    (menu->key_target == menu->list))
                {
                    lv_list_set_btn_selected(menu->list, dc_input_rows[DC_INPUT_ROW_PROFILE]);
                }
                refresh_dc_input_source_menu_highlight();
            }
            break;
        case B6NEO_KEY_PA10_TAP:
            if (dc_input_editor == DC_INPUT_EDITOR_PROFILE)
            {
                if (settings->fields.dc_input_profile != DC_INPUT_PROFILE_ADAPTER)
                {
                    settings->fields.dc_input_profile = settings->fields.dc_input_profile + -1;
                }
                lv_list_set_btn_selected(menu->profile_list,
                                         dc_input_profile_buttons[settings->fields.dc_input_profile]);
            }
            else
            {
                control_key = LV_KEY_UP;
                lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
                if (menu->selection_seeded == 0)
                {
                    menu->previous_selection = selected_row;
                    menu->selection_seeded   = 1;
                }
                if (((dc_input_rows[DC_INPUT_ROW_PROFILE] == selected_row) &&
                     (dc_input_rows[DC_INPUT_ROW_PROFILE] == menu->previous_selection)) &&
                    (menu->key_target == menu->list))
                {
                    lv_list_set_btn_selected(menu->list, dc_input_rows[DC_INPUT_ROW_BACK]);
                }
                refresh_dc_input_source_menu_highlight();
            }
            break;
        case B6NEO_KEY_PC15_TAP:
            if (dc_input_editor == DC_INPUT_EDITOR_PROFILE)
            {
                confirm_dc_input_profile();
            }
            else
            {
                lv_event_send(menu->key_target, LV_EVENT_PRESSED, NULL);
            }
            break;
        case B6NEO_KEY_PC14_HOLD:
            if (dc_input_editor == DC_INPUT_EDITOR_PROFILE)
            {
                if (settings->fields.dc_input_profile < highest_selectable_dc_input_profile)
                {
                    settings->fields.dc_input_profile = settings->fields.dc_input_profile + 1;
                }
                lv_list_set_btn_selected(menu->profile_list,
                                         dc_input_profile_buttons[settings->fields.dc_input_profile]);
            }
            keypad_hold_rearm_request = 1;
            break;
        case B6NEO_KEY_PA10_HOLD:
            if (dc_input_editor == DC_INPUT_EDITOR_PROFILE)
            {
                if (settings->fields.dc_input_profile != DC_INPUT_PROFILE_ADAPTER)
                {
                    settings->fields.dc_input_profile = settings->fields.dc_input_profile + -1;
                }
                lv_list_set_btn_selected(menu->profile_list,
                                         dc_input_profile_buttons[settings->fields.dc_input_profile]);
            }
            keypad_hold_rearm_request = 1;
            break;
        case B6NEO_KEY_PC15_HOLD:
            if (dc_input_editor == DC_INPUT_EDITOR_PROFILE)
            {
                confirm_dc_input_profile();
            }
            else
            {
                lv_event_send(menu->key_target, LV_EVENT_PRESSED, NULL);
            }
            break;
        default:
            break;
        }
        lv_obj_t* selected_after_key = lv_list_get_btn_selected(menu->list);
        menu->previous_selection     = selected_after_key;
        if ((keypad_action == B6NEO_KEY_PA10_TAP) || (keypad_action == B6NEO_KEY_PC14_TAP))
        {
            lv_obj_align(menu->profile_label, dc_input_rows[DC_INPUT_ROW_PROFILE], LV_ALIGN_IN_RIGHT_MID, -6, 0);
            lv_obj_align(menu->max_power_label, dc_input_rows[DC_INPUT_ROW_POWER_LIMIT], LV_ALIGN_IN_RIGHT_MID, -6, 0);
            if (menu->cutoff_voltage_label != NULL)
            {
                lv_obj_align(menu->cutoff_voltage_label,
                             dc_input_rows[DC_INPUT_ROW_VOLTAGE_CUTOFF],
                             LV_ALIGN_IN_RIGHT_MID,
                             -6,
                             0);
            }
        }
    }
    return;
}

void leave_charge_setting_screen(void)

{
    charge_setting_widgets.roller_open = 0;
    pop_screen_and_request_transition();
    /* The stock OR condition always reselects one of these two destinations. */
    if (get_requested_screen_id() != B6NEO_SCREEN_MAIN_CHARGER ||
        get_requested_screen_id() != B6NEO_SCREEN_CELL_MONITOR)
    {
        if (get_previous_screen_id() == B6NEO_SCREEN_CELL_MONITOR)
        {
            set_requested_screen_id(B6NEO_SCREEN_CELL_MONITOR);
        }
        else
        {
            set_requested_screen_id(B6NEO_SCREEN_MAIN_CHARGER);
        }
    }
    return;
}

/* 0x0801F638 - Dispatch keypad actions for screen 5 and its setting editors. */
void handle_preference_menu_input(void)

{
    uint8_t   control_key;
    lv_obj_t* selected_row = lv_list_get_btn_selected(preference_widgets.list);
    if ((active_screen_id == B6NEO_SCREEN_SYSTEM_SETTINGS) && (keypad_action != B6NEO_KEY_NONE))
    {
        if (preference_widgets.roller_open && (preference_widgets.editor_id == PREFERENCE_EDITOR_BRIGHTNESS ||
                                               preference_widgets.editor_id == PREFERENCE_EDITOR_BUZZER_VOLUME))
        {
            handle_numeric_editor_key(preference_widgets.key_target, 1, 1, false);
            if (keypad_action == B6NEO_KEY_PC15_TAP)
            {
                preference_widgets.selection_seeded = 0;
            }
            return;
        }

        switch (keypad_action)
        {
        case B6NEO_KEY_PC14_TAP:
            control_key = LV_KEY_DOWN;
            lv_signal_send(preference_widgets.key_target, LV_SIGNAL_CONTROL, &control_key);
            if (preference_widgets.roller_open == 0)
            {
                if (((preference_rows[PREFERENCE_ROW_BACK] == selected_row) &&
                     (preference_rows[PREFERENCE_ROW_BACK] == preference_widgets.previous_selection)) &&
                    (preference_widgets.key_target == preference_widgets.list))
                {
                    lv_list_set_btn_selected(preference_widgets.list, preference_rows[PREFERENCE_ROW_LANGUAGE]);
                }
                refresh_preference_menu_highlight();
            }
            break;
        case B6NEO_KEY_PA10_TAP:
            control_key = LV_KEY_UP;
            lv_signal_send(preference_widgets.key_target, LV_SIGNAL_CONTROL, &control_key);
            if (preference_widgets.selection_seeded == 0)
            {
                preference_widgets.previous_selection = selected_row;
                preference_widgets.selection_seeded   = 1;
            }
            if (preference_widgets.roller_open == 0)
            {
                if (((preference_rows[PREFERENCE_ROW_LANGUAGE] == selected_row) &&
                     (preference_rows[PREFERENCE_ROW_LANGUAGE] == preference_widgets.previous_selection)) &&
                    (preference_widgets.key_target == preference_widgets.list))
                {
                    lv_list_set_btn_selected(preference_widgets.list, preference_rows[PREFERENCE_ROW_BACK]);
                }
                refresh_preference_menu_highlight();
            }
            break;
        case B6NEO_KEY_PC15_TAP:
            lv_event_send(preference_widgets.key_target, LV_EVENT_PRESSED, NULL);
            preference_widgets.selection_seeded = 0;
            break;
        case B6NEO_KEY_PC14_HOLD:
            control_key = LV_KEY_DOWN;
            lv_signal_send(preference_widgets.key_target, LV_SIGNAL_CONTROL, &control_key);
            keypad_hold_rearm_request = 1;
            break;
        case B6NEO_KEY_PA10_HOLD:
            control_key = LV_KEY_UP;
            lv_signal_send(preference_widgets.key_target, LV_SIGNAL_CONTROL, &control_key);
            keypad_hold_rearm_request = 1;
            break;
        case B6NEO_KEY_PC15_HOLD:
            if (preference_widgets.roller_open == 0)
            {
                pop_screen_and_request_transition();
                active_screen_id      = B6NEO_SCREEN_SYSTEM_SETTING;
                settings_save_pending = 1;
            }
            break;
        default:
            break;
        }
        if ((keypad_action == B6NEO_KEY_PA10_TAP) || (keypad_action == B6NEO_KEY_PC14_TAP))
        {
            realign_preference_value_labels();
        }
        selected_row                          = lv_list_get_btn_selected(preference_widgets.list);
        preference_widgets.previous_selection = selected_row;
    }
    return;
}

/* Dispatch keypad input on the main charger screen. */
bool stop_charging_from_console(void)
{
    clear_queued_keypad_actions();

    /* Keep the timer and ADC services out of the output state change. */
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    const bool needs_stop = STOCK_PRIMARY_SETTINGS.fields.task.active_mode != BATTERY_TASK_INACTIVE ||
                            charger_runtime_state.output_mode != CHARGER_OUTPUT_IDLE ||
                            charger_runtime_state.task_status != CHARGER_TASK_STATUS_IDLE ||
                            calibration_workflow.mode != CALIBRATION_MODE_IDLE || output_debug.pwm_enabled ||
                            output_debug.relay_enabled;
    if (needs_stop)
    {
        calibration_workflow.mode         = CALIBRATION_MODE_IDLE;
        output_debug.pwm_enabled          = false;
        output_debug.relay_enabled        = false;
        charger_runtime_state.task_status = CHARGER_TASK_STATUS_IDLE;
        if (battery_meter_test_status == BATTERY_METER_TEST_RUNNING)
        {
            battery_meter_test_status = BATTERY_METER_TEST_ENDED;
        }
    }
    const bool stopped_dc_output = stop_charger_output_and_clear_mode() == CHARGER_OUTPUT_DC_POWER;
    set_balance_discharge_mask(0);
    __set_PRIMASK(interrupt_mask);

    dismiss_stop_confirmation_dialog();
    if (needs_stop)
    {
        silence_completion_buzzer_sequence();
        STOCK_DASHBOARD_CONFIRM_PRESS_COUNT = 1;
        clear_session_measurements_on_fault();
        if (stopped_dc_output)
        {
            show_dc_output_menu(dc_power_session_mode);
        }
        else
        {
            show_idle_charger_dashboard();
        }
    }
    return needs_stop;
}

/* Handle the Cell Monitor keys. For normal lithium navigation, + advances the page, and - returns to the dashboard.
 *
 * The last + also returns to the dashboard. */
uint32_t handle_cell_monitor_input(b6neo_keypad_action_t key_action)

{
    charger_runtime_measurements_t* const runtime               = &charger_runtime_state;
    bool                                  stop_output_requested = false;
    if ((active_screen_id == B6NEO_SCREEN_CELL_MONITOR) && (key_action != B6NEO_KEY_NONE))
    {
        /* A key ends the automatic startup PD preview and resets the page index. */
        if (startup_pd_preview_active != 0)
        {
            cell_monitor_page         = CELL_MONITOR_VALUES_PRIMARY;
            startup_pd_preview_active = 0;
            return_from_cell_monitor();
        }
        if (input_transition_state != INPUT_TRANSITION_BALANCE_MONITOR_ACTIVE)
        {
            if (resistance_test_confirmation.message_box != NULL)
            {
                handle_yes_no_confirmation_input(resistance_test_confirmation.message_box, key_action);
                return 1;
            }
            if (battery_meter_fault_dialog != NULL)
            {
                if (key_action == B6NEO_KEY_PC15_TAP || key_action == B6NEO_KEY_PC14_TAP)
                {
                    lv_event_send(battery_meter_fault_dialog, LV_EVENT_PRESSED, NULL);
                }
                return 1;
            }
            if (is_stop_confirmation_open() && (key_action == B6NEO_KEY_PA10_TAP || key_action == B6NEO_KEY_PC15_HOLD ||
                                                key_action == B6NEO_KEY_PC15_PA10_HOLD))
            {
                return 0;
            }
            switch (key_action)
            {
            case B6NEO_KEY_PC14_TAP: /* Minus returns to the dashboard. */
                if (!is_stop_confirmation_open())
                {
                    cell_monitor_page = CELL_MONITOR_VALUES_PRIMARY;
                    return_from_cell_monitor();
                }
                else
                {
                    dismiss_stop_confirmation_dialog();
                }
                break;
            case B6NEO_KEY_PA10_TAP: /* Plus cycles Cell Voltage, Batt IR and input. */
                cell_monitor_page += 1;
                if (cell_monitor_page > CELL_MONITOR_INPUT_SUPPLY)
                {
                    cell_monitor_page = CELL_MONITOR_VALUES_PRIMARY;
                    return_from_cell_monitor();
                }
                break;
            case B6NEO_KEY_PC15_TAP: /* Enter */
                if (!is_stop_confirmation_open())
                {
                    if (runtime->task_status == CHARGER_TASK_STATUS_COMPLETE)
                    {
                        runtime->task_status                           = CHARGER_TASK_STATUS_IDLE;
                        STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_INACTIVE;
                        stop_output_requested                          = true;
                    }
                    else if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE)
                    {
                        update_stop_confirm_dialog(cell_monitor_screen_root);
                    }
                    else if (runtime->task_status == CHARGER_TASK_STATUS_STOPPED)
                    {
                        runtime->task_status                           = CHARGER_TASK_STATUS_IDLE;
                        STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_INACTIVE;
                        stop_output_requested                          = true;
                    }
                    else if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_INACTIVE)
                    {
                        active_screen_id = B6NEO_SCREEN_CHARGE_SETTING;
                        push_screen_and_request_transition(active_screen_id);
                    }
                }
                else
                {
                    dismiss_stop_confirmation_dialog();
                    runtime->task_status                           = CHARGER_TASK_STATUS_IDLE;
                    STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_INACTIVE;
                    stop_output_requested                          = true;
                }
                silence_completion_buzzer_sequence();
                break;
            case B6NEO_KEY_PC15_HOLD:
                if (cell_monitor_is_showing_resistance())
                {
                    if (!charger_outputs_are_idle())
                    {
                        battery_meter_fault_dialog =
                            build_output_validation_fault_dialog(cell_monitor_screen_root,
                                                                 CHARGER_FAULT_RESISTANCE_TEST_OUTPUT_BUSY);
                        return 1;
                    }
                    build_yes_no_confirmation_mbox(cell_monitor_screen_root,
                                                   &resistance_test_confirmation,
                                                   UI_TEXT(resistance_test_question, ui_selected_language()),
                                                   resistance_test_confirmation_event_cb);
                    return 1;
                }
                break;
            case B6NEO_KEY_PC15_PA10_HOLD:
                if ((runtime->balance_connected == 0) || (runtime->detected_series_cells != B6NEO_MAX_BALANCE_CELLS))
                {
                    if ((runtime->detected_series_cells == 0) && (runtime->output_voltage_mv > 2500))
                    {
                        active_screen_id = B6NEO_SCREEN_VOLTAGE_CALIBRATION;
                        push_screen_and_request_transition(B6NEO_SCREEN_VOLTAGE_CALIBRATION);
                        STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_INACTIVE;
                        stop_output_requested                          = true;
                        runtime->voltage_calibration_mode              = VOLTAGE_CALIBRATION_PACK;
                        voltage_calibration_editor.selected_item       = VOLTAGE_CALIBRATION_PACK_BACK_ROW;
                    }
                }
                else
                {
                    active_screen_id = B6NEO_SCREEN_VOLTAGE_CALIBRATION;
                    push_screen_and_request_transition(B6NEO_SCREEN_VOLTAGE_CALIBRATION);
                    STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_INACTIVE;
                    stop_output_requested                          = true;
                    runtime->voltage_calibration_mode              = VOLTAGE_CALIBRATION_CELLS;
                    voltage_calibration_editor.selected_item       = VOLTAGE_CALIBRATION_CELLS_BACK_ROW;
                }
                break;
            default:
                break;
            }
            if (stop_output_requested)
            {
                if (stop_charger_output_and_clear_mode() == CHARGER_OUTPUT_DC_POWER)
                {
                    show_dc_output_menu(dc_power_session_mode);
                }
                clear_session_measurements_on_fault();
            }
        }
        dismiss_dashboard_overlays_on_key();
        return 1;
    }
    return 0;
}

/* 0x0800D1B4 - Dispatch physical keys on Charge Setting (screen 3). Forward navigation to the active list or roller.
 * Wrap at the first and Back rows, commit the active selection on Enter, and dismiss cutoff warnings. Hold actions can
 * move a current picker by 500 mA. */
void handle_charge_setting_keypad(void)
{
    charge_setting_widgets_t* const focus        = &charge_setting_widgets;
    lv_obj_t* const                 list         = focus->list;
    lv_obj_t* const                 selected_row = lv_list_get_btn_selected(list);
    lv_obj_t* const                 first_row    = charge_setting_rows[CHARGE_SETTING_ROW_BATTERY_TYPE];
    lv_obj_t* const                 back_row     = charge_setting_rows[CHARGE_SETTING_ROW_BACK];
    uint8_t                         control_key;

    if (active_screen_id != B6NEO_SCREEN_CHARGE_SETTING || keypad_action == B6NEO_KEY_NONE)
    {
        return;
    }

    if (focus->cutoff_warning != NULL)
    {
        lv_obj_del(focus->cutoff_warning);
        focus->cutoff_warning = NULL;
        return;
    }

    int32_t step      = 0;
    int32_t hold_step = 1;
    if (focus->roller_open)
    {
        switch (focus->editor_id)
        {
        case CHARGE_SETTING_EDITOR_CELL_COUNT:
            step = STOCK_PRIMARY_SETTINGS.fields.task.chemistry == BATTERY_CHEMISTRY_LEAD_ACID ? 3 : 1;
            break;
        case CHARGE_SETTING_EDITOR_CONDITION:
            step = get_battery_condition_editor().step;
            break;
        case CHARGE_SETTING_EDITOR_CHARGE_CURRENT:
        case CHARGE_SETTING_EDITOR_DISCHARGE_CURRENT:
            step      = 1;
            hold_step = 5;
            break;
        case CHARGE_SETTING_EDITOR_CYCLE_COUNT:
        case CHARGE_SETTING_EDITOR_CYCLE_DELAY:
        case CHARGE_SETTING_EDITOR_TEMPERATURE_CUTOFF:
            step = 1;
            break;
        default:
            break;
        }
    }
    if (step != 0)
    {
        handle_numeric_editor_key(focus->key_target, step, hold_step > step ? hold_step : step, false);
        if (keypad_action == B6NEO_KEY_PC15_TAP)
        {
            charge_setting_navigation.selection_seeded = 0;
        }
        return;
    }

    switch (keypad_action)
    {
    case B6NEO_KEY_PC14_TAP:
        control_key = LV_KEY_DOWN;
        if (focus->roller_open == 0)
        {
            lv_signal_send(focus->key_target, LV_SIGNAL_CONTROL, &control_key);
            if (selected_row == back_row && charge_setting_navigation.previous_selection == back_row &&
                focus->key_target == list)
            {
                lv_list_set_btn_selected(list, first_row);
            }
            refresh_charge_setting_menu_highlight();
        }
        else
        {
            lv_signal_send(focus->key_target, LV_SIGNAL_CONTROL, &control_key);
        }
        break;
    case B6NEO_KEY_PA10_TAP:
        control_key = LV_KEY_UP;
        if (charge_setting_navigation.selection_seeded == 0)
        {
            charge_setting_navigation.previous_selection = selected_row;
            charge_setting_navigation.selection_seeded   = 1;
        }
        if (focus->roller_open == 0)
        {
            lv_signal_send(focus->key_target, LV_SIGNAL_CONTROL, &control_key);
            if (selected_row == first_row && charge_setting_navigation.previous_selection == first_row &&
                focus->key_target == list)
            {
                lv_list_set_btn_selected(list, back_row);
            }
            refresh_charge_setting_menu_highlight();
        }
        else
        {
            lv_signal_send(focus->key_target, LV_SIGNAL_CONTROL, &control_key);
        }
        break;
    case B6NEO_KEY_PC15_TAP:
        lv_event_send(focus->key_target, LV_EVENT_PRESSED, NULL);
        charge_setting_navigation.selection_seeded = 0;
        break;
    case B6NEO_KEY_PC14_HOLD:
    case B6NEO_KEY_PA10_HOLD:
        if (focus->roller_open == 1 && focus->editor_id != CHARGE_SETTING_EDITOR_START_FAULT)
        {
            keypad_hold_rearm_request = 1;
            control_key               = keypad_action == B6NEO_KEY_PA10_HOLD ? LV_KEY_UP : LV_KEY_DOWN;
            lv_signal_send(focus->key_target, LV_SIGNAL_CONTROL, &control_key);
        }
        break;
    case B6NEO_KEY_PC15_HOLD:
        if (focus->roller_open == 0)
        {
            leave_charge_setting_screen();
        }
        break;
    default:
        break;
    }

    if (keypad_action == B6NEO_KEY_PC14_TAP || keypad_action == B6NEO_KEY_PA10_TAP)
    {
        realign_charge_setting_row_labels();
    }
    charge_setting_navigation.previous_selection = lv_list_get_btn_selected(charge_setting_widgets.list);
}

void charge_start_fault_event_cb(lv_obj_t* message_box, lv_event_t event)

{
    if ((message_box == charge_setting_widgets.start_fault_dialog) && (event == LV_EVENT_PRESSED))
    {
        lv_mbox_start_auto_close(message_box, 0);
        charge_setting_widgets.key_target = charge_setting_widgets.list;
        lv_obj_set_event_cb(message_box, NULL);
        lv_obj_del(message_box);
        charge_setting_widgets.roller_open = 0;
        charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_NONE;
        if (charger_input_state.fault_code == CHARGER_FAULT_NONE ||
            charger_control_state.fault_code == CHARGER_FAULT_CALIBRATION_INVALID)
        {
            if (charger_control_state.fault_code != CHARGER_FAULT_NONE)
            {
                charger_control_state.fault_code = CHARGER_FAULT_NONE;
            }
        }
        else
        {
            charger_input_state.fault_code = CHARGER_FAULT_NONE;
        }
    }
    return;
}

/* 0x0800FC00 - Load the chemistry/task preset. Condition shows volts or a negative delta-peak threshold in mV. */
void load_condition_preset_and_update_label(int update_label)
{
    primary_settings_record_t*          settings  = &STOCK_PRIMARY_SETTINGS;
    battery_chemistry_t                 chemistry = settings->fields.task.chemistry;
    const uint8_t                       task_mode = settings->fields.task.task_mode;
    const battery_condition_direction_t direction =
        is_battery_discharge_task_selected() ? BATTERY_CONDITION_DISCHARGE : BATTERY_CONDITION_CHARGE;

    if (chemistry > BATTERY_CHEMISTRY_LEAD_ACID)
    {
        chemistry = BATTERY_CHEMISTRY_LIPO;
    }

    uint16_t  displayed_cutoff_mv;
    uint16_t* condition_mv = &settings->fields.condition_mv_by_chemistry[chemistry][direction];
    uint8_t   preset       = settings->fields.condition_preset_index_by_chemistry[chemistry][direction];
    uint8_t default_preset = default_primary_settings.fields.condition_preset_index_by_chemistry[chemistry][direction];

    if (task_mode == BATTERY_TASK_DISCHARGE_KILL)
    {
        displayed_cutoff_mv = discharge_kill_cell_cutoff_mv(chemistry);
        condition_mv        = &displayed_cutoff_mv;
    }
    else if (direction == BATTERY_CONDITION_DISCHARGE)
    {
        const uint16_t* presets_mv = discharge_condition_presets_mv[chemistry];
        if (preset >= sizeof(discharge_condition_presets_mv[0]) / sizeof(presets_mv[0]))
        {
            preset = default_preset;
        }
        *condition_mv = presets_mv[preset];
        if (chemistry <= BATTERY_CHEMISTRY_LIHV && *condition_mv > presets_mv[4])
        {
            *condition_mv = presets_mv[3];
        }
        else if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID && *condition_mv > presets_mv[2])
        {
            *condition_mv = presets_mv[1];
        }
    }
    else if (chemistry <= BATTERY_CHEMISTRY_LIHV && task_mode == LITHIUM_TASK_STORAGE)
    {
        *condition_mv = settings->fields.lithium_storage_voltage_mv[chemistry];
    }
    else
    {
        static const uint8_t last_lithium_charge_preset[] = {10, 20, 12, 25};
        const uint16_t*      presets_mv                   = charge_condition_presets_mv[chemistry];
        if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID && task_mode < LEAD_ACID_TASK_DISCHARGE)
        {
            preset         = settings->fields.lead_acid_charge_preset_index[task_mode];
            default_preset = default_primary_settings.fields.lead_acid_charge_preset_index[task_mode];
        }
        if (preset >= sizeof(charge_condition_presets_mv[0]) / sizeof(presets_mv[0]))
        {
            preset = default_preset;
        }
        *condition_mv = presets_mv[preset];
        if (chemistry <= BATTERY_CHEMISTRY_LIHV && *condition_mv > presets_mv[last_lithium_charge_preset[chemistry]])
        {
            *condition_mv = presets_mv[2];
        }
        else if ((chemistry == BATTERY_CHEMISTRY_NIMH || chemistry == BATTERY_CHEMISTRY_NICD) &&
                 *condition_mv > presets_mv[9])
        {
            *condition_mv = presets_mv[3];
        }
    }

    update_condition_preset_label_color();
    apply_condition_preset_label_style(charge_setting_widgets.condition_label);
    if (update_label)
    {
        if (task_mode == BATTERY_TASK_DISCHARGE_KILL)
        {
            lv_label_set_text_fmt(charge_setting_widgets.condition_label,
                                  "%d.%dV",
                                  *condition_mv / 1000,
                                  (*condition_mv % 1000) / 100);
        }
        else if (!is_nickel_chemistry_selected() || direction == BATTERY_CONDITION_DISCHARGE)
        {
            lv_label_set_text_fmt(charge_setting_widgets.condition_label,
                                  "%d.%02dV",
                                  *condition_mv / 1000,
                                  (*condition_mv % 1000) / 10);
        }
        else
        {
            lv_label_set_text_fmt(charge_setting_widgets.condition_label, "-%d\xCE\x94mV", *condition_mv);
        }
    }
}

/* 0x0801230C - Dispatch keypad actions for the DC Power screen. */
void handle_dc_power_menu_input(void)

{
    dc_power_widgets_t* const menu          = &dc_power_widgets;
    const bool                smoke_stopper = active_screen_id == B6NEO_SCREEN_SMOKE_STOPPER;
    if (menu->list == NULL)
    {
        return;
    }
    lv_obj_t* const first_row    = dc_power_rows[DC_POWER_ROW_VOLTAGE];
    lv_obj_t* const selected_row = lv_list_get_btn_selected(menu->list);
    uint8_t         control_key;

    if (keypad_action != B6NEO_KEY_NONE)
    {
        if (menu->battery_warning_dialog == NULL)
        {
            if (menu->roller_open &&
                (menu->editor_id == DC_POWER_EDITOR_VOLTAGE || menu->editor_id == DC_POWER_EDITOR_CURRENT))
            {
                handle_numeric_editor_key(menu->key_target, 1, 5, false);
                if (keypad_action == B6NEO_KEY_PC15_TAP)
                {
                    menu->selection_seeded = 0;
                }
                return;
            }

            switch (keypad_action)
            {
            case B6NEO_KEY_PC14_TAP:
                control_key = LV_KEY_DOWN;
                lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
                if (!menu->roller_open && dc_power_rows[DC_POWER_ROW_BACK] == selected_row &&
                    dc_power_rows[DC_POWER_ROW_BACK] == menu->previous_selection && menu->key_target == menu->list)
                {
                    lv_list_set_btn_selected(menu->list, first_row);
                }
                break;
            case B6NEO_KEY_PA10_TAP:
                if (menu->selection_seeded == 0)
                {
                    menu->previous_selection = selected_row;
                    menu->selection_seeded   = 1;
                }
                control_key = LV_KEY_UP;
                lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
                if (!menu->roller_open && first_row == selected_row && first_row == menu->previous_selection &&
                    menu->key_target == menu->list)
                {
                    lv_list_set_btn_selected(menu->list, dc_power_rows[DC_POWER_ROW_BACK]);
                }
                break;
            case B6NEO_KEY_PC15_TAP:
                if (menu->editor_id != DC_POWER_EDITOR_OUTPUT_VALIDATION)
                {
                    menu->selection_seeded = 0;
                }
                lv_event_send(menu->key_target, LV_EVENT_PRESSED, NULL);
                break;
            case B6NEO_KEY_PC15_HOLD:
                if (menu->editor_id == DC_POWER_EDITOR_OUTPUT_VALIDATION)
                {
                    lv_event_send(menu->key_target, LV_EVENT_PRESSED, NULL);
                }
                else if (menu->roller_open == 0)
                {
                    leave_dc_power_screen();
                }
                break;
            default:
                break;
            }
            menu->previous_selection = lv_list_get_btn_selected(menu->list);
        }
        else if ((keypad_action == B6NEO_KEY_PC15_TAP) || (keypad_action == B6NEO_KEY_PC15_HOLD))
        {
            lv_obj_del(menu->battery_warning_dialog);
            menu->battery_warning_dialog = NULL;
            if (charger_runtime_state.output_mode == CHARGER_OUTPUT_IDLE)
            {
                request_dc_power_start(true, smoke_stopper ? DC_POWER_SMOKE_STOPPER : DC_POWER_REGULATED);
            }
        }
    }
    return;
}

void charge_setting_menu_event_cb(lv_obj_t* event_target, lv_event_t event)

{
    primary_settings_record_t* const settings = &STOCK_PRIMARY_SETTINGS;

    if (event < CHARGE_SETTING_EVENT_ID_LIMIT)
    {
        if (event_target == charge_setting_widgets.list)
        {
            lv_obj_t* selected_row = lv_list_get_btn_selected(charge_setting_widgets.list);
            lv_event_send(selected_row, LV_EVENT_PRESSED, NULL);
        }
        else if (charge_setting_rows[CHARGE_SETTING_ROW_BATTERY_TYPE] == event_target)
        {
            if (settings->fields.task.active_mode == BATTERY_TASK_INACTIVE)
            {
                if (open_charge_setting_editor(CHARGE_SETTING_ROW_BATTERY_TYPE))
                {
                    charge_setting_widgets.roller_open = 1;
                    charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_BATTERY_TYPE;
                }
            }
        }
        else if (charge_setting_rows[CHARGE_SETTING_ROW_CELL_COUNT] == event_target)
        {
            if (settings->fields.task.active_mode == BATTERY_TASK_INACTIVE)
            {
                if (open_charge_setting_editor(CHARGE_SETTING_ROW_CELL_COUNT))
                {
                    charge_setting_widgets.roller_open = 1;
                    charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_CELL_COUNT;
                }
            }
        }
        else if (charge_setting_rows[CHARGE_SETTING_ROW_TASK_MODE] == event_target)
        {
            if (settings->fields.task.active_mode == BATTERY_TASK_INACTIVE)
            {
                if (open_charge_setting_editor(CHARGE_SETTING_ROW_TASK_MODE))
                {
                    charge_setting_widgets.roller_open = 1;
                    charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_TASK_MODE;
                }
            }
        }
        else if (charge_setting_rows[CHARGE_SETTING_ROW_CONDITION] == event_target)
        {
            if (settings->fields.task.active_mode == BATTERY_TASK_INACTIVE)
            {
                if (open_charge_setting_editor(CHARGE_SETTING_ROW_CONDITION))
                {
                    charge_setting_widgets.roller_open = 1;
                    charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_CONDITION;
                }
            }
        }
        else if (charge_setting_rows[CHARGE_SETTING_ROW_CHARGE_CURRENT] == event_target)
        {
            if (open_charge_setting_editor(CHARGE_SETTING_ROW_CHARGE_CURRENT))
            {
                charge_setting_widgets.roller_open = 1;
                charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_CHARGE_CURRENT;
            }
        }
        else if (charge_setting_rows[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] == event_target)
        {
            if (open_charge_setting_editor(CHARGE_SETTING_ROW_DISCHARGE_CURRENT))
            {
                charge_setting_widgets.roller_open = 1;
                charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_DISCHARGE_CURRENT;
            }
        }
        else if (charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_COUNT] == event_target)
        {
            if ((settings->fields.task.active_mode == BATTERY_TASK_INACTIVE) && is_nickel_cycle_task_selected())
            {
                if (open_charge_setting_editor(CHARGE_SETTING_ROW_CYCLE_COUNT))
                {
                    charge_setting_widgets.roller_open = 1;
                    charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_CYCLE_COUNT;
                }
            }
        }
        else if (charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_DELAY] == event_target)
        {
            if ((settings->fields.task.active_mode == BATTERY_TASK_INACTIVE) &&
                ((is_nickel_cycle_task_selected() || is_nickel_repeak_task_selected())))
            {
                if (open_charge_setting_editor(CHARGE_SETTING_ROW_CYCLE_DELAY))
                {
                    charge_setting_widgets.roller_open = 1;
                    charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_CYCLE_DELAY;
                }
            }
        }
        else if (charge_setting_rows[CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF] == event_target)
        {
            if (settings->fields.task.active_mode == BATTERY_TASK_INACTIVE)
            {
                if (open_charge_setting_editor(CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF))
                {
                    charge_setting_widgets.roller_open = 1;
                    charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_TEMPERATURE_CUTOFF;
                }
            }
        }
        else if (charge_setting_rows[CHARGE_SETTING_ROW_START] == event_target)
        {
            request_charge_setting_start();
        }
        else if (charge_setting_rows[CHARGE_SETTING_ROW_BACK] == event_target)
        {
            leave_charge_setting_screen();
            STOCK_DASHBOARD_CONFIRM_PRESS_COUNT = 1;
        }
    }
    return;
}

static void request_charge_setting_start(void)
{
    if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode != BATTERY_TASK_INACTIVE ||
        cell_count_confirmation.message_box != NULL)
    {
        return;
    }
    if (factory_settings_reset_pending)
    {
        service_pending_settings();
    }
    primary_settings_record_t* const      settings                  = &STOCK_PRIMARY_SETTINGS;
    battery_task_settings_prefix_t* const task                      = &settings->fields.task;
    const uint8_t                         previous_configured_count = task->configured_series_cells;
    load_battery_task_voltage_target(settings, 0, 0, 0);
    STOCK_DASHBOARD_CONFIRM_PRESS_COUNT = 0;
    STOCK_LITHIUM_STORAGE_TIMER_STARTED = 0;
    if (!try_start_battery_task(&charger_control_state.fault_code, &charger_runtime_state, settings, false))
    {
        task->configured_series_cells             = previous_configured_count;
        settings_save_pending                     = 1;
        charge_setting_widgets.start_fault_dialog = build_charge_start_fault_dialog(charge_setting_screen_root);
        lv_mbox_stop_auto_close(charge_setting_widgets.start_fault_dialog);
        charge_setting_widgets.key_target  = charge_setting_widgets.start_fault_dialog;
        charge_setting_widgets.roller_open = 1;
        charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_START_FAULT;
    }
    else
    {
        reset_battery_task_cycle_history();
        leave_charge_setting_screen();
    }
}

/* 0x0801B600 - Open the submenu for the activated row or pop the screen stack for Back. */
void system_settings_menu_event_cb(lv_obj_t* event_target, lv_event_t event)

{
    lv_obj_t* selected_row;

    /* The keypad sends event 0 to the list. Forward LV_EVENT_REFRESH to the selected button to activate its row. */
    if (event_target == system_setting_widgets.list)
    {
        selected_row = lv_list_get_btn_selected(system_setting_widgets.list);
        lv_event_send(selected_row, LV_EVENT_REFRESH, NULL);
    }
    else if (system_setting_rows[SYSTEM_SETTING_ROW_DC_INPUT_SOURCE] == event_target)
    {
        if (((event == LV_EVENT_REFRESH) && (STOCK_PRIMARY_SETTINGS.fields.task.active_mode != BATTERY_TASK_ACTIVE)) &&
            (STOCK_SECONDARY_SETTINGS.fields.input_source_status != INPUT_SOURCE_USB_PD))
        {
            system_setting_widgets.last_opened_row = SYSTEM_SETTING_ROW_DC_INPUT_SOURCE;
            active_screen_id                       = B6NEO_SCREEN_DC_INPUT_SOURCE;
            push_screen_and_request_transition(active_screen_id);
        }
    }
    else if (system_setting_rows[SYSTEM_SETTING_ROW_TASK_PARAMETERS] == event_target)
    {
        if (event == LV_EVENT_REFRESH)
        {
            system_setting_widgets.last_opened_row = SYSTEM_SETTING_ROW_TASK_PARAMETERS;
            active_screen_id                       = B6NEO_SCREEN_TASK_PARAMETERS;
            push_screen_and_request_transition(active_screen_id);
        }
    }
    else if (system_setting_rows[SYSTEM_SETTING_ROW_PREFERENCE] == event_target)
    {
        if (event == LV_EVENT_REFRESH)
        {
            system_setting_widgets.last_opened_row = SYSTEM_SETTING_ROW_PREFERENCE;
            active_screen_id                       = B6NEO_SCREEN_SYSTEM_SETTINGS;
            push_screen_and_request_transition(active_screen_id);
        }
    }
    else if (system_setting_rows[SYSTEM_SETTING_ROW_DC_POWER] == event_target ||
             system_setting_rows[SYSTEM_SETTING_ROW_SMOKE_STOPPER] == event_target)
    {
        if (event == LV_EVENT_REFRESH)
        {
            const bool smoke_stopper          = system_setting_rows[SYSTEM_SETTING_ROW_SMOKE_STOPPER] == event_target;
            const b6neo_screen_id_t screen_id = smoke_stopper ? B6NEO_SCREEN_SMOKE_STOPPER : B6NEO_SCREEN_DC_POWER;
            if (push_screen_and_request_transition(screen_id))
            {
                system_setting_widgets.last_opened_row =
                    smoke_stopper ? SYSTEM_SETTING_ROW_SMOKE_STOPPER : SYSTEM_SETTING_ROW_DC_POWER;
                active_screen_id = screen_id;
            }
        }
    }
    else if (system_setting_rows[SYSTEM_SETTING_ROW_BATTERY_METER] == event_target)
    {
        if ((event == LV_EVENT_REFRESH) && ((charger_runtime_state.output_mode == CHARGER_OUTPUT_IDLE ||
                                             charger_runtime_state.output_mode == CHARGER_OUTPUT_RESISTANCE_TEST)))
        {
            system_setting_widgets.last_opened_row = SYSTEM_SETTING_ROW_BATTERY_METER;
            active_screen_id                       = B6NEO_SCREEN_BATTERY_METER;
            push_screen_and_request_transition(active_screen_id);
        }
    }
    else if (system_setting_rows[SYSTEM_SETTING_ROW_FACTORY_SETTINGS] == event_target)
    {
        if ((event == LV_EVENT_REFRESH) && (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_INACTIVE))
        {
            system_setting_widgets.last_opened_row = SYSTEM_SETTING_ROW_FACTORY_SETTINGS;
            active_screen_id                       = B6NEO_SCREEN_FACTORY_SETTINGS;
            push_screen_and_request_transition(active_screen_id);
        }
    }
    else if (system_setting_rows[SYSTEM_SETTING_ROW_SYSTEM_INFO] == event_target)
    {
        if (event == LV_EVENT_REFRESH)
        {
            active_screen_id = B6NEO_SCREEN_SYSTEM_INFO;
            push_screen_and_request_transition(active_screen_id);
            system_setting_widgets.last_opened_row = SYSTEM_SETTING_ROW_SYSTEM_INFO;
        }
    }
#if B6NEO_DEMO
    else if (system_setting_rows[SYSTEM_SETTING_ROW_DEMO] == event_target)
    {
        if (event == LV_EVENT_REFRESH && push_screen_and_request_transition(B6NEO_SCREEN_DEMO))
        {
            system_setting_widgets.last_opened_row = SYSTEM_SETTING_ROW_DEMO;
        }
    }
#endif
    else if (system_setting_rows[SYSTEM_SETTING_ROW_SYSTEM_UPGRADE] == event_target)
    {
        if ((event == LV_EVENT_REFRESH) && (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_INACTIVE))
        {
            active_screen_id = B6NEO_SCREEN_SYSTEM_UPGRADE;
            push_screen_and_request_transition(active_screen_id);
            system_setting_widgets.last_opened_row = SYSTEM_SETTING_ROW_SYSTEM_UPGRADE;
        }
    }
#if B6NEO_ENABLE_REGULATORY
    else if (system_setting_rows[SYSTEM_SETTING_ROW_REGULATORY] == event_target)
    {
        if (event == LV_EVENT_REFRESH)
        {
            active_screen_id = B6NEO_SCREEN_REGULATORY;
            push_screen_and_request_transition(active_screen_id);
            system_setting_widgets.last_opened_row = SYSTEM_SETTING_ROW_REGULATORY;
        }
    }
#endif
    else if ((system_setting_rows[SYSTEM_SETTING_ROW_BACK] == event_target) && (event == LV_EVENT_REFRESH))
    {
        system_setting_widgets.last_opened_row = SYSTEM_SETTING_ROW_BACK;
        pop_screen_and_request_transition();
        active_screen_id = B6NEO_SCREEN_MAIN_CHARGER;
        if (get_requested_screen_id() != B6NEO_SCREEN_MAIN_CHARGER)
        {
            set_requested_screen_id(B6NEO_SCREEN_MAIN_CHARGER);
        }
    }
    return;
}

/* 0x0801B898 - Open a Preference setting editor or return to the System Setting menu. */
void preference_menu_event_cb(lv_obj_t* event_target, lv_event_t event)

{

    if (event < LV_EVENT_DELETE)
    {
        if (event_target == preference_widgets.list)
        {
            lv_obj_t* selected_row = lv_list_get_btn_selected(preference_widgets.list);
            lv_event_send(selected_row, LV_EVENT_REFRESH, NULL);
        }
        else if (preference_rows[PREFERENCE_ROW_LANGUAGE] == event_target)
        {
            if (open_system_settings_editor(PREFERENCE_ROW_LANGUAGE))
            {
                preference_widgets.editor_id   = PREFERENCE_EDITOR_LANGUAGE;
                preference_widgets.roller_open = 1;
            }
        }
        else if (preference_rows[PREFERENCE_ROW_BRIGHTNESS] == event_target)
        {
            if (open_system_settings_editor(PREFERENCE_ROW_BRIGHTNESS))
            {
                preference_widgets.editor_id   = PREFERENCE_EDITOR_BRIGHTNESS;
                preference_widgets.roller_open = 1;
            }
        }
        else if (preference_rows[PREFERENCE_ROW_BUZZER_VOLUME] == event_target)
        {
            if (open_system_settings_editor(PREFERENCE_ROW_BUZZER_VOLUME))
            {
                preference_widgets.editor_id   = PREFERENCE_EDITOR_BUZZER_VOLUME;
                preference_widgets.roller_open = 1;
            }
        }
        else if (preference_rows[PREFERENCE_ROW_COMPLETION_SIGNAL] == event_target)
        {
            if (open_system_settings_editor(PREFERENCE_ROW_COMPLETION_SIGNAL))
            {
                preference_widgets.editor_id   = PREFERENCE_EDITOR_COMPLETION_SIGNAL;
                preference_widgets.roller_open = 1;
            }
        }
        else if (preference_rows[PREFERENCE_ROW_STARTUP_WARNING] == event_target)
        {
            if (open_system_settings_editor(PREFERENCE_ROW_STARTUP_WARNING))
            {
                preference_widgets.editor_id   = PREFERENCE_EDITOR_STARTUP_WARNING;
                preference_widgets.roller_open = 1;
            }
        }
        else if ((preference_rows[PREFERENCE_ROW_BACK] == event_target) && (event == LV_EVENT_REFRESH))
        {
            pop_screen_and_request_transition();
            active_screen_id      = B6NEO_SCREEN_SYSTEM_SETTING;
            settings_save_pending = 1;
        }
    }
    return;
}

/* 0x0801B984 - Dispatch the Voltage, Current, Start and Back rows. Start opens the battery warning. */
void dc_power_menu_event_cb(lv_obj_t* event_target, lv_event_t event)

{

    if (event < LV_EVENT_DELETE)
    {
        if (event_target == dc_power_widgets.list)
        {
            lv_obj_t* selected_row = lv_list_get_btn_selected(dc_power_widgets.list);
            lv_event_send(selected_row, LV_EVENT_PRESSED, NULL);
        }
        else if (dc_power_rows[DC_POWER_ROW_VOLTAGE] == event_target)
        {
            if (charger_runtime_state.output_mode == CHARGER_OUTPUT_IDLE &&
                open_dc_power_setting_editor(DC_POWER_ROW_VOLTAGE))
            {
                dc_power_widgets.roller_open = 1;
                dc_power_widgets.editor_id   = DC_POWER_EDITOR_VOLTAGE;
            }
        }
        else if (dc_power_rows[DC_POWER_ROW_CURRENT] == event_target)
        {
            if (charger_runtime_state.output_mode == CHARGER_OUTPUT_IDLE &&
                open_dc_power_setting_editor(DC_POWER_ROW_CURRENT))
            {
                dc_power_widgets.roller_open = 1;
                dc_power_widgets.editor_id   = DC_POWER_EDITOR_CURRENT;
            }
        }
        else if (dc_power_rows[DC_POWER_ROW_START] == event_target)
        {
            if ((charger_runtime_state.output_mode == CHARGER_OUTPUT_IDLE) &&
                (dc_power_widgets.battery_warning_dialog == NULL))
            {
                dc_power_widgets.battery_warning_dialog = build_dc_power_battery_warning_dialog(dc_power_screen_root);
            }
        }
        else if (dc_power_rows[DC_POWER_ROW_BACK] == event_target)
        {
            leave_dc_power_screen();
        }
    }
    return;
}

void dc_input_source_menu_event_cb(lv_obj_t* event_target, lv_event_t event)

{
    lv_obj_t* selected_row;

    if (event < LV_EVENT_DELETE)
    {
        if (event_target == dc_input_widgets.list)
        {
            selected_row = lv_list_get_btn_selected(dc_input_widgets.list);
            lv_event_send(selected_row, LV_EVENT_PRESSED, NULL);
        }
        else if (dc_input_rows[DC_INPUT_ROW_PROFILE] == event_target)
        {
            if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_INACTIVE)
            {
                open_dc_input_source_setting_popup(DC_INPUT_ROW_PROFILE);
            }
        }
        else if (dc_input_rows[DC_INPUT_ROW_POWER_LIMIT] == event_target)
        {
            if (((STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_INACTIVE) &&
                 (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile != DC_INPUT_PROFILE_PSA100)) &&
                (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile != DC_INPUT_PROFILE_ADAPTER))
            {
                open_dc_input_source_setting_popup(DC_INPUT_ROW_POWER_LIMIT);
            }
        }
        else if (dc_input_rows[DC_INPUT_ROW_VOLTAGE_CUTOFF] == event_target)
        {
            if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_INACTIVE)
            {
                open_dc_input_source_setting_popup(DC_INPUT_ROW_VOLTAGE_CUTOFF);
            }
        }
        else if (dc_input_rows[DC_INPUT_ROW_BACK] == event_target)
        {
            if (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_ADAPTER)
            {
                STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = 10000;
                STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w =
                    default_secondary_settings.fields.input_power_limit_w;
            }
            else if (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_BATTERY)
            {
                if (24000 < STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv)
                {
                    STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = 24000;
                }
            }
            else if (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_PSA100)
            {
                if (charger_input_state.input_voltage_mv < 18000)
                {
                    STOCK_SECONDARY_SETTINGS.fields.dc_input_profile = DC_INPUT_PROFILE_ADAPTER;
                    STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv  = 10000;
                    STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w =
                        default_secondary_settings.fields.input_power_limit_w;
                }
                else
                {
                    STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv     = charger_input_state.input_voltage_mv - 2000;
                    STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w = 100;
                }
            }
            leave_dc_input_source_screen();
        }
    }
    return;
}

/* Dismiss pending fault, startup warning and other transient widgets during keypad handling. */
bool dismiss_dashboard_overlays_on_key(void)

{
    bool fault_overlay_dismissed = false;
    if (main_fault_overlay.active == 1)
    {
        main_fault_overlay.active = 0;
        if (main_fault_overlay.widget != 0)
        {
            lv_obj_del((lv_obj_t*)(main_fault_overlay.widget));
            main_fault_overlay.widget = 0;
        }
        if (charger_input_state.fault_code == CHARGER_FAULT_NONE ||
            charger_control_state.fault_code == CHARGER_FAULT_CALIBRATION_INVALID)
        {
            if (charger_control_state.fault_code != CHARGER_FAULT_NONE)
            {
                charger_control_state.fault_code = CHARGER_FAULT_NONE;
            }
        }
        else
        {
            charger_input_state.fault_code = CHARGER_FAULT_NONE;
        }
        STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_INACTIVE;
        stop_charger_output_and_clear_mode();
        clear_session_measurements_on_fault();
        fault_overlay_dismissed = true;
    }
    main_fault_overlay.was_active = main_fault_overlay.active;
    if (startup_warning_active == 1)
    {
        lv_obj_del(startup_warning_widget);
        startup_warning_widget = NULL;
        startup_warning_active = 0;
    }
    return fault_overlay_dismissed;
}

void return_to_dashboard_for_dc_power(void)

{
    dc_power_widgets.editor_id   = DC_POWER_EDITOR_NONE;
    dc_power_widgets.roller_open = 0;
    if (pop_screens_and_request_transition(2))
    {
        active_screen_id = B6NEO_SCREEN_MAIN_CHARGER;
    }
    return;
}

void show_dc_power_fault_dialog(void)
{
    dc_power_widgets_t*        menu   = &dc_power_widgets;
    const charger_fault_code_t fault  = charger_input_state.fault_code != CHARGER_FAULT_NONE &&
                                                charger_control_state.fault_code != CHARGER_FAULT_CALIBRATION_INVALID
                                            ? charger_input_state.fault_code
                                            : charger_control_state.fault_code;
    lv_obj_t*                  dialog = build_output_validation_fault_dialog(dc_power_screen_root, fault);
    menu->output_validation_dialog    = dialog;
    lv_mbox_stop_auto_close(dialog);
    menu->key_target  = dialog;
    menu->roller_open = 1;
    menu->editor_id   = DC_POWER_EDITOR_OUTPUT_VALIDATION;
}

/* 0x08020BA8 - Pop the screen stack through the screen manager. On success, set the active screen to 1. */
void return_from_cell_monitor(void)
{
    uint32_t popped = pop_screen_and_request_transition();
    if (popped == 1)
    {
        active_screen_id = B6NEO_SCREEN_MAIN_CHARGER;
        if (get_requested_screen_id() != B6NEO_SCREEN_MAIN_CHARGER)
        {
            set_requested_screen_id(B6NEO_SCREEN_MAIN_CHARGER);
        }
    }
}

static void leave_dc_power_screen(void)

{
    dc_power_widgets.roller_open = 0;
    if (pop_screen_and_request_transition())
    {
        active_screen_id = get_requested_screen_id();
    }
    return;
}

static void leave_dc_input_source_screen(void)

{
    settings_save_pending = 1;
    dc_input_editor       = DC_INPUT_EDITOR_CLOSED;
    pop_screen_and_request_transition();
    active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
    return;
}

#if B6NEO_ENABLE_REGULATORY
/* 0x080215CC - Dispatch keypad actions for the Regulatory screen. */
void handle_regulatory_input(void)

{
    if (((active_screen_id == B6NEO_SCREEN_REGULATORY) && (keypad_action != B6NEO_KEY_NONE)) &&
        ((keypad_action == B6NEO_KEY_PC15_TAP || (keypad_action == B6NEO_KEY_PC15_HOLD))))
    {
        pop_screen_and_request_transition();
        active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
    }
    return;
}
#endif

/* 0x080219C4 - Dispatch keypad actions for the Battery Meter screen. */
uint32_t handle_battery_meter_input(void)

{
    uint32_t action_dispatched;

    if ((active_screen_id == B6NEO_SCREEN_BATTERY_METER) && (keypad_action != B6NEO_KEY_NONE))
    {
        if (keypad_action == B6NEO_KEY_PC14_TAP)
        {
            pop_screen_and_request_transition();
            active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
        }
        else if (keypad_action == B6NEO_KEY_PA10_TAP)
        {
            battery_meter_resistance_view = battery_meter_resistance_view == BATTERY_METER_VIEW_VOLTAGE
                                                ? BATTERY_METER_VIEW_RESISTANCE
                                                : BATTERY_METER_VIEW_VOLTAGE;
        }
        else if (keypad_action == B6NEO_KEY_PC15_TAP)
        {
            if (battery_meter_fault_dialog != NULL)
            {
                lv_event_send(battery_meter_fault_dialog, LV_EVENT_PRESSED, NULL);
            }
            else
            {
                battery_meter_start_pending = 1;
            }
        }
        action_dispatched = 1;
    }
    else
    {
        action_dispatched = 0;
    }
    return action_dispatched;
}

/* 0x08021CA4 - Dispatch keypad actions for the Factory Settings confirmation. */
void handle_factory_settings_input(void)

{
    if (active_screen_id == B6NEO_SCREEN_FACTORY_SETTINGS)
    {
        uint8_t              control_key;
        const lv_btn_state_t reset_button_state = lv_btn_get_state(factory_settings_prompt.choices.yes_button);
        const lv_btn_state_t back_button_state  = lv_btn_get_state(factory_settings_prompt.choices.no_button);
        switch (keypad_action)
        {
        case B6NEO_KEY_PC14_TAP:
        case B6NEO_KEY_PC14_HOLD:
            if (factory_settings_prompt.confirmation.message_box == factory_settings_prompt.focused_widget)
            {
                control_key = LV_KEY_DOWN;
                lv_signal_send(factory_settings_prompt.focused_widget, LV_SIGNAL_CONTROL, &control_key);
            }
            else
            {
                lv_btn_set_state(factory_settings_prompt.choices.no_button, LV_BTN_STATE_TGL_REL);
                if (reset_button_state == LV_BTN_STATE_TGL_REL)
                {
                    lv_btn_set_state(factory_settings_prompt.choices.yes_button, LV_BTN_STATE_PR);
                }
            }
            break;
        case B6NEO_KEY_PA10_TAP:
        case B6NEO_KEY_PA10_HOLD:
            if (factory_settings_prompt.confirmation.message_box == factory_settings_prompt.focused_widget)
            {
                control_key = LV_KEY_UP;
                lv_signal_send(factory_settings_prompt.focused_widget, LV_SIGNAL_CONTROL, &control_key);
            }
            else
            {
                lv_btn_set_state(factory_settings_prompt.choices.yes_button, LV_BTN_STATE_TGL_REL);
                if (back_button_state == LV_BTN_STATE_TGL_REL)
                {
                    lv_btn_set_state(factory_settings_prompt.choices.no_button, LV_BTN_STATE_PR);
                }
            }
            break;
        case B6NEO_KEY_PC15_TAP:
        case B6NEO_KEY_PC15_HOLD:
            if (factory_settings_prompt.confirmation.message_box == factory_settings_prompt.focused_widget)
            {
                lv_event_send(factory_settings_prompt.focused_widget, LV_EVENT_PRESSED, NULL);
            }
            else if (reset_button_state == LV_BTN_STATE_PR)
            {
                build_yes_no_confirmation_mbox(factory_settings_prompt.content,
                                               &factory_settings_prompt.confirmation,
                                               UI_TEXT(factory_reset_question, ui_selected_language()),
                                               factory_settings_confirmation_event_cb);
                lv_mbox_stop_auto_close(factory_settings_prompt.confirmation.message_box);
                factory_settings_prompt.focused_widget = factory_settings_prompt.confirmation.message_box;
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

void factory_settings_confirmation_event_cb(lv_obj_t* message_box, lv_event_t event)
{
    if (factory_settings_prompt.confirmation.message_box != message_box)
    {
        return;
    }

    if (event == LV_EVENT_PRESSED)
    {
        factory_confirmation_choice = lv_mbox_get_active_btn(message_box);
        lv_mbox_start_auto_close(message_box, 0);
    }
    else if (event == LV_EVENT_DELETE)
    {
        factory_settings_prompt.confirmation.message_box = NULL;
        factory_settings_prompt.focused_widget           = factory_settings_prompt.choices.yes_button;
        if (factory_confirmation_choice == 0)
        {
            factory_settings_reset_pending = 1;
            pop_screen_and_request_transition();
            active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
        }
    }
}

void language_roller_event_cb(lv_obj_t* roller, lv_event_t event)
{
    if (event != LV_EVENT_PRESSED)
    {
        return;
    }

    const uint16_t selection = lv_roller_get_selected(roller);
    if (selection >= UI_LANGUAGE_COUNT)
    {
        return;
    }
    STOCK_SECONDARY_SETTINGS.fields.language_index = (uint8_t)selection;
    settings_save_pending                          = 1;
    clear_system_settings_preference_screen();
    initialize_system_settings_screen();
    preference_widgets.editor_id   = PREFERENCE_EDITOR_NONE;
    preference_widgets.roller_open = 0;
}

void dc_power_voltage_spinbox_event_cb(lv_obj_t* spinbox, lv_event_t event)
{
    if (active_screen_id == B6NEO_SCREEN_SMOKE_STOPPER && (event == LV_EVENT_PRESSED || event == LV_EVENT_REFRESH))
    {
        const int32_t voltage_mv = lv_spinbox_get_value(spinbox) * 100;
        const bool    passthru   = voltage_mv < (int32_t)B6NEO_REGULATED_OUTPUT_MINIMUM_MV ||
                                   voltage_mv > (int32_t)B6NEO_REGULATED_OUTPUT_MAXIMUM_MV;
        if (event == LV_EVENT_REFRESH)
        {
            if (passthru)
            {
                lv_ta_set_text(spinbox, UI_TEXT(passthru_caption, ui_selected_language()));
            }
            return;
        }

        smoke_stopper_output_voltage_mv = passthru ? SMOKE_STOPPER_PASSTHRU_MV : (uint16_t)voltage_mv;
        if (passthru)
        {
            lv_label_set_text(dc_power_widgets.voltage_label, UI_TEXT(passthru_caption, ui_selected_language()));
        }
        else
        {
            lv_label_set_text_fmt(dc_power_widgets.voltage_label,
                                  "%u.%uV",
                                  (unsigned)voltage_mv / 1000u,
                                  (unsigned)voltage_mv % 1000u / 100u);
        }
        close_dc_power_editor(spinbox);
        return;
    }
    if (event != LV_EVENT_PRESSED)
    {
        return;
    }

    primary_settings_record_t* const settings = &STOCK_PRIMARY_SETTINGS;
    settings->fields.dc_output_voltage_mv     = (uint16_t)(lv_spinbox_get_value(spinbox) * 100);
    settings->fields.task_charge_current_ma   = settings->fields.dc_output_current_ma;
    clamp_dc_power_settings_to_input_budget();
    settings->fields.requested_dc_output_voltage_mv = settings->fields.dc_output_voltage_mv;

    const uint16_t voltage_mv = settings->fields.dc_output_voltage_mv;
    const uint16_t current_ma = settings->fields.dc_output_current_ma;
    lv_label_set_text_fmt(dc_power_widgets.voltage_label, "%d.%dV ", voltage_mv / 1000, voltage_mv % 1000 / 100);
    lv_label_set_text_fmt(dc_power_widgets.current_label, "%d.%dA ", current_ma / 1000, current_ma % 1000 / 100);
    close_dc_power_editor(spinbox);
}

void dc_power_current_spinbox_event_cb(lv_obj_t* spinbox, lv_event_t event)
{
    if (event != LV_EVENT_PRESSED)
    {
        return;
    }

    const uint16_t selected_current_ma = (uint16_t)(lv_spinbox_get_value(spinbox) * 100);
    if (active_screen_id == B6NEO_SCREEN_SMOKE_STOPPER)
    {
        smoke_stopper_current_limit_ma = selected_current_ma;
        lv_label_set_text_fmt(dc_power_widgets.current_label,
                              "%u.%uA",
                              selected_current_ma / 1000u,
                              selected_current_ma % 1000u / 100u);
        close_dc_power_editor(spinbox);
        return;
    }
    primary_settings_record_t* const settings = &STOCK_PRIMARY_SETTINGS;
    settings->fields.dc_output_current_ma     = selected_current_ma;
    clamp_dc_power_settings_to_input_budget();
    const uint16_t current_ma                       = settings->fields.dc_output_current_ma;
    const uint16_t voltage_mv                       = settings->fields.dc_output_voltage_mv;
    settings->fields.task_charge_current_ma         = current_ma;
    settings->fields.requested_dc_output_voltage_mv = voltage_mv;
    lv_label_set_text_fmt(dc_power_widgets.voltage_label, "%d.%dV ", voltage_mv / 1000, voltage_mv % 1000 / 100);
    lv_label_set_text_fmt(dc_power_widgets.current_label, "%d.%dA ", current_ma / 1000, current_ma % 1000 / 100);
    close_dc_power_editor(spinbox);
}

void dc_input_max_power_spinbox_event_cb(lv_obj_t* spinbox, lv_event_t event)
{
    if (event != LV_EVENT_PRESSED)
    {
        return;
    }

    const uint32_t power_limit_w                        = (uint32_t)lv_spinbox_get_value(spinbox);
    STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w = power_limit_w;
    lv_label_set_text_fmt(dc_input_widgets.max_power_label, "%dW ", (int)power_limit_w);
    close_dc_input_editor(spinbox);
}

void lcd_backlight_spinbox_event_cb(lv_obj_t* editor, lv_event_t event)
{
    if (event == LV_EVENT_REFRESH)
    {
        const int32_t level = lv_spinbox_get_value(editor);
        lv_ta_set_text(editor, UI_TEXT_OPTION(preference_level_labels, ui_selected_language(), level + 1));
        return;
    }
    if (event != LV_EVENT_PRESSED)
    {
        return;
    }

    const uint8_t brightness                       = (uint8_t)lv_spinbox_get_value(editor);
    STOCK_SECONDARY_SETTINGS.fields.lcd_brightness = brightness;
    lv_label_set_text(preference_widgets.brightness_label,
                      UI_TEXT_OPTION(preference_level_labels, ui_selected_language(), brightness + 1));
    close_preference_roller(editor);
    lcd_apply_saved_backlight_brightness();
}

void dc_input_cutoff_spinbox_event_cb(lv_obj_t* spinbox, lv_event_t event)
{
    if (event != LV_EVENT_PRESSED)
    {
        return;
    }

    const int32_t  value     = lv_spinbox_get_value(spinbox);
    const int32_t  maximum   = dc_input_cutoff_max_tenths_v();
    const uint32_t cutoff_mv = (uint32_t)LV_MATH_MAX(DC_INPUT_CUTOFF_MIN_TENTHS_V, LV_MATH_MIN(value, maximum)) * 100;
    STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = cutoff_mv;
    lv_label_set_text_fmt(dc_input_widgets.cutoff_voltage_label,
                          "%d.%dV ",
                          (int)(cutoff_mv / 1000),
                          (int)(cutoff_mv % 1000 / 100));
    close_dc_input_editor(spinbox);
    settings_save_pending = 1;
}

void buzzer_volume_spinbox_event_cb(lv_obj_t* editor, lv_event_t event)
{
    if (event == LV_EVENT_REFRESH)
    {
        const int32_t level = lv_spinbox_get_value(editor);
        lv_ta_set_text(editor, UI_TEXT_OPTION(preference_level_labels, ui_selected_language(), level));
        return;
    }
    if (event != LV_EVENT_PRESSED)
    {
        return;
    }

    const uint8_t volume                          = (uint8_t)lv_spinbox_get_value(editor);
    STOCK_SECONDARY_SETTINGS.fields.buzzer_volume = volume;
    lv_label_set_text(preference_widgets.buzzer_volume_label,
                      UI_TEXT_OPTION(preference_level_labels, ui_selected_language(), volume));
    close_preference_roller(editor);
}

void completion_signal_roller_event_cb(lv_obj_t* roller, lv_event_t event)
{
    if (event != LV_EVENT_PRESSED)
    {
        return;
    }

    const uint8_t signal                                     = (uint8_t)lv_roller_get_selected(roller);
    STOCK_SECONDARY_SETTINGS.fields.repeat_completion_buzzer = signal;
    lv_label_set_text(preference_widgets.completion_signal_label,
                      UI_TEXT_OPTION(completion_signal_labels, ui_selected_language(), signal));
    close_preference_roller(roller);
}

void startup_warning_roller_event_cb(lv_obj_t* roller, lv_event_t event)
{
    if (event != LV_EVENT_PRESSED)
    {
        return;
    }

    const bool warning_enabled                              = lv_roller_get_selected(roller) != 0;
    STOCK_SECONDARY_SETTINGS.fields.startup_warning_enabled = warning_enabled;
    lv_label_set_text(preference_widgets.startup_warning_label,
                      UI_TEXT_OPTION(on_off_labels, ui_selected_language(), warning_enabled));
    close_preference_roller(roller);
}

void temperature_cutoff_spinbox_event_cb(lv_obj_t* spinbox, lv_event_t event)
{
    if (event == LV_EVENT_PRESSED)
    {
        uint16_t temperature_cutoff_c                      = (uint8_t)lv_spinbox_get_value(spinbox);
        STOCK_PRIMARY_SETTINGS.fields.temperature_cutoff_c = temperature_cutoff_c;
        lv_label_set_text_fmt(charge_setting_widgets.temperature_cutoff_label,
                              "%d\342\204\203 ",
                              (int)temperature_cutoff_c);
        charge_setting_widgets.key_target = charge_setting_widgets.list;
        lv_obj_set_event_cb(spinbox, NULL);
        lv_obj_del(spinbox);
        charge_setting_widgets.roller_open = 0;
        charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_NONE;
    }
}

/* 0x08022914 - Save the chosen series count for this chemistry and refresh its label. */
void commit_battery_cell_selection(lv_obj_t* spinbox, lv_event_t event)
{
    if (event != LV_EVENT_PRESSED)
    {
        return;
    }

    set_battery_series_cell_count((uint8_t)lv_spinbox_get_value(spinbox));

    charge_setting_widgets.key_target = charge_setting_widgets.list;
    lv_obj_set_event_cb(spinbox, NULL);
    lv_obj_del(spinbox);
    charge_setting_widgets.roller_open = 0;
    charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_NONE;
}

void charge_current_spinbox_event_cb(lv_obj_t* spinbox, lv_event_t event)
{
    primary_settings_record_t* const settings  = &STOCK_PRIMARY_SETTINGS;
    const battery_chemistry_t        chemistry = settings->fields.task.chemistry;

    if (event == LV_EVENT_PRESSED)
    {
        const uint16_t charge_current_ma                           = (uint16_t)(lv_spinbox_get_value(spinbox) * 100);
        settings->fields.charge_current_by_chemistry_ma[chemistry] = charge_current_ma;
        settings->fields.task_charge_current_ma                    = charge_current_ma;
        lv_label_set_text_fmt(charge_setting_widgets.charge_current_label,
                              "%d.%dA",
                              charge_current_ma / 1000,
                              charge_current_ma % 1000 / 100);
        charge_setting_widgets.key_target = charge_setting_widgets.list;
        lv_obj_set_event_cb(spinbox, NULL);
        lv_obj_del(spinbox);
        charge_setting_widgets.roller_open = 0;
        charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_NONE;
    }
}

/* Use the same preset tables for editing and charging. The spinbox shows centivolts for voltage presets and signed
 *
 * millivolts for nickel delta peak. */
battery_condition_editor_t get_battery_condition_editor(void)
{
    const primary_settings_record_t*    settings  = &STOCK_PRIMARY_SETTINGS;
    const primary_settings_record_t*    defaults  = &default_primary_settings;
    const battery_chemistry_t           chemistry = settings->fields.task.chemistry;
    const uint8_t                       task_mode = settings->fields.task.task_mode;
    const battery_condition_direction_t direction =
        is_battery_discharge_task_selected() ? BATTERY_CONDITION_DISCHARGE : BATTERY_CONDITION_CHARGE;
    if (chemistry >= BATTERY_CHEMISTRY_COUNT)
    {
        return (battery_condition_editor_t){0};
    }

    if (task_mode == BATTERY_TASK_DISCHARGE_KILL)
    {
        return (battery_condition_editor_t){
            .minimum       = 0,
            .maximum       = DISCHARGE_KILL_MAX_CELL_MV / 100,
            .value         = discharge_kill_cell_cutoff_mv(chemistry) / 100,
            .step          = 1,
            .factory_value = defaults->fields.condition_mv_by_chemistry[chemistry][BATTERY_CONDITION_DISCHARGE] / 100,
        };
    }

    const bool discharge  = direction == BATTERY_CONDITION_DISCHARGE;
    const bool storage    = chemistry <= BATTERY_CHEMISTRY_LIHV && task_mode == LITHIUM_TASK_STORAGE;
    const bool delta_peak = !discharge && (chemistry == BATTERY_CHEMISTRY_NIMH || chemistry == BATTERY_CHEMISTRY_NICD);
    const uint16_t* presets =
        discharge ? discharge_condition_presets_mv[chemistry] : charge_condition_presets_mv[chemistry];
    unsigned count    = discharge ? sizeof(discharge_condition_presets_mv[0]) / sizeof(presets[0])
                                  : sizeof(charge_condition_presets_mv[0]) / sizeof(presets[0]);
    unsigned selected = settings->fields.condition_preset_index_by_chemistry[chemistry][direction];
    unsigned factory  = defaults->fields.condition_preset_index_by_chemistry[chemistry][direction];

    if (storage)
    {
        presets                   = lithium_storage_presets_mv[chemistry];
        count                     = LITHIUM_STORAGE_PRESET_COUNT;
        const uint16_t value_mv   = settings->fields.lithium_storage_voltage_mv[chemistry];
        const uint16_t factory_mv = defaults->fields.lithium_storage_voltage_mv[chemistry];
        selected                  = value_mv >= presets[0] ? (unsigned)(value_mv - presets[0]) / 10u : count;
        factory                   = (factory_mv - presets[0]) / 10;
    }
    else if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID && task_mode < LEAD_ACID_TASK_DISCHARGE)
    {
        selected = settings->fields.lead_acid_charge_preset_index[task_mode];
        factory  = defaults->fields.lead_acid_charge_preset_index[task_mode];
    }

    while (count > 0 && presets[count - 1] == 0)
    {
        --count;
    }
    if (count < 2)
    {
        return (battery_condition_editor_t){0};
    }

    factory  = factory < count ? factory : 0;
    selected = selected < count ? selected : factory;
    if (delta_peak)
    {
        return (battery_condition_editor_t){-presets[count - 1],
                                            -presets[0],
                                            -presets[selected],
                                            presets[1] - presets[0],
                                            -presets[factory],
                                            true};
    }
    return (battery_condition_editor_t){presets[0] / 10,
                                        presets[count - 1] / 10,
                                        presets[selected] / 10,
                                        (presets[1] - presets[0]) / 10,
                                        presets[factory] / 10,
                                        false};
}

int32_t dc_input_cutoff_max_tenths_v(void)
{
    const int32_t input_tenths_v = charger_input_state.input_voltage_mv / 100;
    return LV_MATH_MAX(DC_INPUT_CUTOFF_MIN_TENTHS_V, LV_MATH_MIN(input_tenths_v, 240));
}

/* 0x08022AC4 - Commit the selected Condition preset and show a warning if it exceeds the factory setting. */
void condition_spinbox_event_cb(lv_obj_t* spinbox, lv_event_t event)
{
    if (event == LV_EVENT_REFRESH)
    {
        const battery_condition_editor_t editor  = get_battery_condition_editor();
        const bool                       factory = lv_spinbox_get_value(spinbox) == editor.factory_value;
        lv_label_set_text(charge_setting_widgets.condition_unit_label,
                          editor.delta_peak ? (factory ? "?mV *" : "?mV") : (factory ? "V *" : "V"));
        return;
    }
    if (event != LV_EVENT_PRESSED)
    {
        return;
    }

    primary_settings_record_t*          settings         = &STOCK_PRIMARY_SETTINGS;
    const battery_chemistry_t           chemistry        = settings->fields.task.chemistry;
    const uint8_t                       edited_task_mode = settings->fields.task.task_mode;
    const battery_condition_direction_t direction =
        is_battery_discharge_task_selected() ? BATTERY_CONDITION_DISCHARGE : BATTERY_CONDITION_CHARGE;
    const battery_condition_editor_t editor = get_battery_condition_editor();
    if (editor.step == 0)
    {
        return;
    }
    const int32_t  spinbox_value = lv_spinbox_get_value(spinbox);
    const int32_t  value         = LV_MATH_MAX(editor.minimum, LV_MATH_MIN(spinbox_value, editor.maximum));
    const uint16_t selected_preset =
        (uint16_t)((editor.delta_peak ? editor.maximum - value : value - editor.minimum) / editor.step);

    if (edited_task_mode == BATTERY_TASK_DISCHARGE_KILL)
    {
        set_discharge_kill_cell_cutoff_mv(chemistry, (uint16_t)(value * 100));
    }
    else if (chemistry <= BATTERY_CHEMISTRY_LIHV && edited_task_mode == LITHIUM_TASK_STORAGE)
    {
        settings->fields.lithium_storage_voltage_mv[chemistry] = lithium_storage_presets_mv[chemistry][selected_preset];
    }
    else if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID && edited_task_mode < LEAD_ACID_TASK_DISCHARGE)
    {
        settings->fields.lead_acid_charge_preset_index[edited_task_mode] = (uint8_t)selected_preset;
    }
    else if (chemistry <= BATTERY_CHEMISTRY_LEAD_ACID)
    {
        settings->fields.condition_preset_index_by_chemistry[chemistry][direction] = (uint8_t)selected_preset;
    }

    load_condition_preset_and_update_label(1);
    charge_setting_widgets.key_target           = charge_setting_widgets.list;
    charge_setting_widgets.condition_unit_label = NULL;
    lv_obj_set_event_cb(spinbox, NULL);
    lv_obj_del(spinbox);
    charge_setting_widgets.roller_open = 0;
    charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_NONE;

    const uint8_t task_mode = settings->fields.task.task_mode;
    if (charge_condition_warning_required(chemistry, task_mode))
    {
        uint8_t factory_preset =
            default_primary_settings.fields.condition_preset_index_by_chemistry[chemistry][BATTERY_CONDITION_CHARGE];
        if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID && task_mode != LEAD_ACID_TASK_NORMAL_CHARGE)
        {
            /* Stock uses the generic Pb charge row plus five 10 mV steps for AGM and Cold Charge. */
            factory_preset += 5;
        }
        charge_setting_widgets.cutoff_warning =
            update_cutoffvoltagewarning_dialog(charge_setting_screen_root,
                                               charge_condition_presets_mv[chemistry][factory_preset]);
    }
}

bool charge_condition_warning_required(battery_chemistry_t chemistry, uint8_t task_mode)
{
    if (is_battery_discharge_task_selected() || charge_setting_widgets.cutoff_warning != NULL)
    {
        return false;
    }

    const primary_settings_record_t* settings = &STOCK_PRIMARY_SETTINGS;
    if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID)
    {
        return task_mode < LEAD_ACID_TASK_DISCHARGE &&
               settings->fields.lead_acid_charge_preset_index[task_mode] >
                   default_primary_settings.fields.lead_acid_charge_preset_index[task_mode];
    }
    if (chemistry > BATTERY_CHEMISTRY_NICD ||
        (chemistry <= BATTERY_CHEMISTRY_LIHV && task_mode == LITHIUM_TASK_STORAGE) ||
        (chemistry >= BATTERY_CHEMISTRY_NIMH && task_mode >= NICKEL_TASK_DISCHARGE))
    {
        return false;
    }
    return settings->fields.condition_preset_index_by_chemistry[chemistry][BATTERY_CONDITION_CHARGE] >
           default_primary_settings.fields.condition_preset_index_by_chemistry[chemistry][BATTERY_CONDITION_CHARGE];
}

void cycle_count_spinbox_event_cb(lv_obj_t* spinbox, lv_event_t event)
{
    if (event == LV_EVENT_PRESSED)
    {
        uint8_t cycle_count                       = (uint8_t)lv_spinbox_get_value(spinbox);
        STOCK_PRIMARY_SETTINGS.fields.cycle_count = cycle_count;
        lv_label_set_text_fmt(charge_setting_widgets.cycle_count_label, "%d", (int)cycle_count);
        charge_setting_widgets.key_target = charge_setting_widgets.list;
        lv_obj_set_event_cb(spinbox, NULL);
        lv_obj_del(spinbox);
        charge_setting_widgets.roller_open = 0;
        charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_NONE;
    }
}

void task_mode_roller_event_cb(lv_obj_t* task_mode_roller, lv_event_t event)
{
    battery_task_settings_prefix_t* const task      = &STOCK_PRIMARY_SETTINGS.fields.task;
    const battery_chemistry_t             chemistry = task->chemistry;

    if (event == LV_EVENT_PRESSED)
    {
        const uint8_t option = (uint8_t)lv_roller_get_selected(task_mode_roller);
        task->task_mode = option == standard_discharge_task_mode(chemistry) + 1 ? BATTERY_TASK_DISCHARGE_KILL : option;
        task->remembered_task_modes[chemistry] = task->task_mode;

        lv_label_set_text_fmt(charge_setting_widgets.task_mode_label,
                              "%s",
                              get_task_mode_label(ui_selected_language(), task->chemistry, task->task_mode));
        charge_setting_widgets.key_target = charge_setting_widgets.list;
        lv_obj_set_event_cb(task_mode_roller, NULL);
        lv_obj_del(task_mode_roller);
        charge_setting_widgets.roller_open = 0;
        refresh_charge_setting_row_opacity();
        load_condition_preset_and_update_label(1);
        clear_charge_setting_screen();
        initialize_charge_setting_screen();
    }
}

void battery_type_roller_event_cb(lv_obj_t* battery_type_roller, lv_event_t event)
{

    if (event == LV_EVENT_PRESSED)
    {
        const battery_chemistry_t chemistry          = (battery_chemistry_t)lv_roller_get_selected(battery_type_roller);
        STOCK_PRIMARY_SETTINGS.fields.task.chemistry = chemistry;
        lv_label_set_text_fmt(charge_setting_widgets.battery_type_label, "%s", battery_type_names[chemistry]);
        charge_setting_widgets.key_target = charge_setting_widgets.list;
        lv_obj_set_event_cb(battery_type_roller, NULL);
        lv_obj_del(battery_type_roller);
        charge_setting_widgets.roller_open = 0;
        charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_NONE;
        clear_charge_setting_screen();
        initialize_charge_setting_screen();
    }
}

void discharge_current_spinbox_event_cb(lv_obj_t* spinbox, lv_event_t event)
{
    primary_settings_record_t* const settings  = &STOCK_PRIMARY_SETTINGS;
    const battery_chemistry_t        chemistry = settings->fields.task.chemistry;

    if (event == LV_EVENT_PRESSED)
    {
        const uint16_t discharge_current_ma                           = (uint16_t)(lv_spinbox_get_value(spinbox) * 100);
        settings->fields.task_discharge_current_ma                    = discharge_current_ma;
        settings->fields.discharge_current_by_chemistry_ma[chemistry] = discharge_current_ma;
        lv_label_set_text_fmt(charge_setting_widgets.discharge_current_label,
                              "%d.%dA",
                              discharge_current_ma / 1000,
                              discharge_current_ma % 1000 / 100);
        charge_setting_widgets.key_target = charge_setting_widgets.list;
        lv_obj_set_event_cb(spinbox, NULL);
        lv_obj_del(spinbox);
        charge_setting_widgets.roller_open = 0;
        charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_NONE;
    }
}

void cycle_delay_spinbox_event_cb(lv_obj_t* spinbox, lv_event_t event)
{
    if (event == LV_EVENT_PRESSED)
    {
        uint8_t cycle_delay_minutes                       = (uint8_t)lv_spinbox_get_value(spinbox);
        STOCK_PRIMARY_SETTINGS.fields.cycle_delay_minutes = cycle_delay_minutes;
        lv_label_set_text_fmt(charge_setting_widgets.cycle_delay_label,
                              "%d %s",
                              (int)cycle_delay_minutes,
                              localized_minute_unit(STOCK_SECONDARY_SETTINGS.fields.language_index));
        charge_setting_widgets.key_target = charge_setting_widgets.list;
        lv_obj_set_event_cb(spinbox, NULL);
        lv_obj_del(spinbox);
        charge_setting_widgets.roller_open = 0;
        charge_setting_widgets.editor_id   = CHARGE_SETTING_EDITOR_NONE;
    }
}

/* 0x08029D8C - Dispatch keypad actions for the System Info screen. */
void handle_system_info_input(void)

{
    if (((active_screen_id == B6NEO_SCREEN_SYSTEM_INFO) && (keypad_action != B6NEO_KEY_NONE)) &&
        ((keypad_action == B6NEO_KEY_PC15_TAP || (keypad_action == B6NEO_KEY_PC15_HOLD))))
    {
        pop_screen_and_request_transition();
        active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
    }
    return;
}

/* Watch the live balance-tap count independently of the Start button. */
void service_cell_count_confirmation(void)
{
    const battery_task_settings_prefix_t* task     = &STOCK_PRIMARY_SETTINGS.fields.task;
    const uint8_t                         detected = battery_task_detected_series_cells();
    const uint32_t                        now_ms   = HAL_GetTick();
    const bool                            changed  = detected != observed_series_cells ||
                                                     task->working_series_cells != observed_saved_series_cells ||
                                                     task->chemistry != observed_chemistry;
    if (changed)
    {
        observed_series_cells       = detected;
        observed_saved_series_cells = task->working_series_cells;
        observed_chemistry          = task->chemistry;
        cell_count_changed_ms       = now_ms;
        cell_count_answered         = false;
    }

    const bool charger_screen = active_screen_id == B6NEO_SCREEN_MAIN_CHARGER ||
                                active_screen_id == B6NEO_SCREEN_CELL_MONITOR ||
                                active_screen_id == B6NEO_SCREEN_CHARGE_SETTING;
    const bool editor_open    = active_screen_id == B6NEO_SCREEN_CHARGE_SETTING &&
                                (charge_setting_widgets.roller_open || charge_setting_widgets.cutoff_warning != NULL);
    const bool can_prompt = charger_screen && !editor_open && !startup_splash_is_active() && !startup_warning_active &&
                            charger_boot_self_tests_passed() && !charger_fault_is_active() &&
                            calibration_data_is_usable() && charger_outputs_are_idle() &&
                            main_fault_overlay.widget == NULL && battery_meter_fault_dialog == NULL &&
                            resistance_test_confirmation.message_box == NULL;
    if (cell_count_confirmation.message_box != NULL && (changed || !can_prompt))
    {
        lv_obj_del(cell_count_confirmation.message_box);
    }
    if (!can_prompt || cell_count_confirmation.message_box != NULL || cell_count_answered || detected == 0 ||
        detected == task->working_series_cells || now_ms - cell_count_changed_ms < CELL_COUNT_CONFIRM_DELAY_MS)
    {
        return;
    }

    char question[112];
    lv_snprintf(question,
                sizeof(question),
                UI_TEXT(detected_cell_count_question, ui_selected_language()),
                (unsigned)task->working_series_cells,
                (unsigned)detected);
    build_yes_no_confirmation_mbox(lv_layer_top(),
                                   &cell_count_confirmation,
                                   question,
                                   cell_count_confirmation_event_cb);
}

lv_obj_t* get_cell_count_confirmation_dialog(void)
{
    return cell_count_confirmation.message_box;
}

bool handle_cell_count_confirmation_input(b6neo_keypad_action_t action)
{
    if (cell_count_confirmation.message_box == NULL)
    {
        return false;
    }
    handle_yes_no_confirmation_input(cell_count_confirmation.message_box, action);
    return true;
}

static void set_battery_series_cell_count(uint8_t series_cells)
{
    battery_task_settings_prefix_t* const task      = &STOCK_PRIMARY_SETTINGS.fields.task;
    const battery_chemistry_t             chemistry = task->chemistry;
    task->working_series_cells                      = series_cells;
    task->remembered_series_cells[chemistry]        = series_cells;
    if (chemistry == observed_chemistry)
    {
        observed_saved_series_cells = series_cells;
        cell_count_answered         = true;
    }
    if (active_screen_id == B6NEO_SCREEN_CHARGE_SETTING && charge_setting_widgets.cell_count_label != NULL)
    {
        const uint16_t nominal_cell_mv =
            chemistry == BATTERY_CHEMISTRY_LEAD_ACID ? 2000 : nominal_cell_voltage_mv[chemistry];
        const uint32_t nominal_pack_mv = nominal_cell_mv * series_cells;
        lv_label_set_text_fmt(charge_setting_widgets.cell_count_label,
                              "%dS(%d.%dV)",
                              (int)series_cells,
                              (int)(nominal_pack_mv / 1000),
                              (int)(nominal_pack_mv % 1000 / 100));
    }
}

static void cell_count_confirmation_event_cb(lv_obj_t* message_box, lv_event_t event)
{
    if (event == LV_EVENT_DELETE)
    {
        cell_count_confirmation.message_box = NULL;
    }
    else if (event == LV_EVENT_PRESSED)
    {
        const bool                            confirmed = lv_btnm_get_pressed_btn(lv_mbox_get_btnm(message_box)) == 0;
        const battery_task_settings_prefix_t* task      = &STOCK_PRIMARY_SETTINGS.fields.task;
        const bool still_matches                        = task->chemistry == observed_chemistry &&
                                                          task->working_series_cells == observed_saved_series_cells &&
                                                          battery_task_detected_series_cells() == observed_series_cells;
        lv_obj_del(message_box);
        if (still_matches && charger_outputs_are_idle() && !charger_fault_is_active())
        {
            cell_count_answered = true;
            if (confirmed)
            {
                set_battery_series_cell_count(observed_series_cells);
                settings_save_pending = 1;
            }
        }
    }
}

static void handle_yes_no_confirmation_input(lv_obj_t* message_box, b6neo_keypad_action_t action)
{
    if (action == B6NEO_KEY_PA10_TAP || action == B6NEO_KEY_PC14_TAP)
    {
        char key = action == B6NEO_KEY_PA10_TAP ? LV_KEY_LEFT : LV_KEY_RIGHT;
        lv_signal_send(lv_mbox_get_btnm(message_box), LV_SIGNAL_CONTROL, &key);
    }
    else if (action == B6NEO_KEY_PC15_TAP)
    {
        lv_event_send(message_box, LV_EVENT_PRESSED, NULL);
    }
}

static void resistance_test_confirmation_event_cb(lv_obj_t* message_box, lv_event_t event)
{
    if (event == LV_EVENT_DELETE)
    {
        resistance_test_confirmation.message_box = NULL;
    }
    else if (event == LV_EVENT_PRESSED)
    {
        const bool confirmed = lv_mbox_get_active_btn(message_box) == 0;
        lv_obj_del(message_box);
        if (confirmed && active_screen_id == B6NEO_SCREEN_CELL_MONITOR && cell_monitor_is_showing_resistance())
        {
            try_start_battery_meter_resistance_test(cell_monitor_screen_root, true);
        }
    }
}

void output_validation_fault_event_cb(lv_obj_t* message_box, lv_event_t event)
{
    if (message_box == battery_meter_fault_dialog)
    {
        if (event == LV_EVENT_PRESSED)
        {
            lv_mbox_start_auto_close(message_box, 0);
        }
        else if (event == LV_EVENT_DELETE)
        {
            battery_meter_fault_dialog = NULL;
        }
        return;
    }

    if (event != LV_EVENT_PRESSED)
    {
        return;
    }

    if (message_box == dc_power_widgets.output_validation_dialog)
    {
        dc_power_widgets.output_validation_dialog = NULL;
        lv_mbox_start_auto_close(message_box, 0);
        close_dc_power_editor(message_box);
        if (charger_control_state.fault_code != CHARGER_FAULT_NONE)
        {
            charger_control_state.fault_code = CHARGER_FAULT_NONE;
        }
    }
}

/* 0x0801B7E0 - Forward selection to its row, open an editor, or leave the menu. */
void task_parameters_menu_event_cb(lv_obj_t* widget, lv_event_t event)
{
    task_parameters_menu_t* const menu = &task_parameters_menu;
    if (event >= LV_EVENT_DELETE)
    {
        return;
    }
    if (widget == menu->list)
    {
        lv_event_send(lv_list_get_btn_selected(menu->list), LV_EVENT_REFRESH, NULL);
        return;
    }
    for (task_parameters_row_t row = TASK_PARAMETERS_ROW_SAFETY_TIMER; row < TASK_PARAMETERS_ROW_BACK; ++row)
    {
        if (widget == task_parameters_rows[row])
        {
            if (open_task_parameter_editor(row))
            {
                menu->editor_id = (uint8_t)row + 1;
            }
            return;
        }
    }
    if (widget == task_parameters_rows[TASK_PARAMETERS_ROW_BACK] && event == LV_EVENT_REFRESH)
    {
        pop_screen_and_request_transition();
        active_screen_id      = B6NEO_SCREEN_SYSTEM_SETTING;
        settings_save_pending = 1;
    }
}

/* Both numeric limits use zero to disable the limit. */
void task_limit_spinbox_event_cb(lv_obj_t* spinbox, lv_event_t event)
{
    if (event != LV_EVENT_REFRESH && event != LV_EVENT_PRESSED)
    {
        return;
    }

    const uint16_t value = (uint16_t)lv_spinbox_get_value(spinbox);
    if (event == LV_EVENT_REFRESH)
    {
        lv_obj_set_hidden(task_parameters_menu.limit_unit_label, value == 0);
        if (value == 0)
        {
            lv_ta_set_text(spinbox, UI_TEXT(task_limit_disabled_labels, ui_selected_language()));
        }
    }
    else if (task_parameters_menu.editor_id == TASK_PARAMETERS_EDITOR_SAFETY_TIMER)
    {
        STOCK_SECONDARY_SETTINGS.fields.safety_timer_minutes = value;
        STOCK_SECONDARY_SETTINGS.fields.safety_timer_enabled = value != 0;
        close_task_parameter_editor(spinbox, TASK_PARAMETERS_ROW_SAFETY_TIMER);
    }
    else if (task_parameters_menu.editor_id == TASK_PARAMETERS_EDITOR_CAPACITY)
    {
        STOCK_SECONDARY_SETTINGS.fields.capacity_limit_mah     = value;
        STOCK_SECONDARY_SETTINGS.fields.capacity_limit_enabled = value != 0;
        close_task_parameter_editor(spinbox, TASK_PARAMETERS_ROW_CAPACITY);
    }
}

/* 0x08022440 - Trickle Charge On selects a fixed 100 mA. */
void trickle_charge_roller_event_cb(lv_obj_t* roller, lv_event_t event)
{
    if (event == LV_EVENT_PRESSED)
    {
        STOCK_SECONDARY_SETTINGS.fields.trickle_charge_current_ma = lv_roller_get_selected(roller) ? 100 : 0;
        close_task_parameter_editor(roller, TASK_PARAMETERS_ROW_TRICKLE_CHARGE);
    }
}

/* 0x080225BC - Save the Holding Voltage toggle. */
void holding_voltage_roller_event_cb(lv_obj_t* roller, lv_event_t event)
{
    if (event == LV_EVENT_PRESSED)
    {
        STOCK_SECONDARY_SETTINGS.fields.holding_voltage_enabled = lv_roller_get_selected(roller) != 0;
        close_task_parameter_editor(roller, TASK_PARAMETERS_ROW_HOLDING_VOLTAGE);
    }
}

void refresh_task_parameter_value_label(task_parameters_row_t row)
{
    if ((unsigned)row >= TASK_PARAMETERS_ROW_BACK)
    {
        return;
    }
    const secondary_settings_record_t* const settings = &STOCK_SECONDARY_SETTINGS;
    const uint8_t                            language = ui_selected_language();
    lv_obj_t* const                          label    = task_parameters_menu.value_labels[row];

    switch (row)
    {
    case TASK_PARAMETERS_ROW_SAFETY_TIMER:
        if (settings->fields.safety_timer_minutes && settings->fields.safety_timer_enabled)
        {
            lv_label_set_text_fmt(label,
                                  "%d%s",
                                  (int)settings->fields.safety_timer_minutes,
                                  localized_minute_unit(language));
        }
        else
        {
            lv_label_set_text(label, UI_TEXT(task_limit_disabled_labels, language));
        }
        break;
    case TASK_PARAMETERS_ROW_CAPACITY:
        if (settings->fields.capacity_limit_mah && settings->fields.capacity_limit_enabled)
        {
            lv_label_set_text_fmt(label, "%dmAh ", (int)settings->fields.capacity_limit_mah);
        }
        else
        {
            lv_label_set_text(label, UI_TEXT(task_limit_disabled_labels, language));
        }
        break;
    case TASK_PARAMETERS_ROW_TRICKLE_CHARGE:
        lv_label_set_text(label,
                          UI_TEXT_OPTION(on_off_labels, language, settings->fields.trickle_charge_current_ma != 0));
        break;
    case TASK_PARAMETERS_ROW_HOLDING_VOLTAGE:
        lv_label_set_text(label,
                          UI_TEXT_OPTION(on_off_labels, language, settings->fields.holding_voltage_enabled != 0));
        break;
    default:
        break;
    }
}

static void close_task_parameter_editor(lv_obj_t* editor, task_parameters_row_t row)
{
    refresh_task_parameter_value_label(row);
    task_parameters_menu.key_target       = task_parameters_menu.list;
    task_parameters_menu.limit_unit_label = NULL;
    lv_obj_set_event_cb(editor, NULL);
    lv_obj_del(editor);
    task_parameters_menu.editor_id = TASK_PARAMETERS_EDITOR_NONE;
}

static void close_preference_roller(lv_obj_t* roller)
{
    preference_widgets.key_target = preference_widgets.list;
    lv_obj_set_event_cb(roller, NULL);
    lv_obj_del(roller);
    preference_widgets.editor_id   = PREFERENCE_EDITOR_NONE;
    preference_widgets.roller_open = 0;
}

static void close_dc_power_editor(lv_obj_t* editor)
{
    dc_power_widgets.key_target = dc_power_widgets.list;
    lv_obj_set_event_cb(editor, NULL);
    lv_obj_del(editor);
    dc_power_widgets.roller_open = 0;
    dc_power_widgets.editor_id   = DC_POWER_EDITOR_NONE;
}

#if B6NEO_DEBUG
void debug_confirm_dc_input_profile(uint8_t profile)
{
    STOCK_SECONDARY_SETTINGS.fields.dc_input_profile = profile;
    confirm_dc_input_profile();
}
#endif

static void confirm_dc_input_profile(void)
{
    dc_input_widgets_t* const          menu     = &dc_input_widgets;
    secondary_settings_record_t* const settings = &STOCK_SECONDARY_SETTINGS;
    if (settings->fields.dc_input_profile == DC_INPUT_PROFILE_ADAPTER)
    {
        settings->fields.input_cutoff_mv     = 10000;
        settings->fields.input_power_limit_w = default_secondary_settings.fields.input_power_limit_w;
    }
    lv_label_set_text(
        menu->profile_label,
        UI_TEXT_OPTION(dc_input_profile_labels, ui_selected_language(), settings->fields.dc_input_profile));
    menu->key_target = menu->list;
    lv_obj_del(menu->profile_list);
    menu->profile_list = NULL;
    dc_input_editor    = DC_INPUT_EDITOR_CLOSED;
    clear_dc_input_source_screen();
    initialize_dc_input_source_screen();
}

static void close_dc_input_editor(lv_obj_t* roller)
{
    dc_input_widgets.key_target = dc_input_widgets.list;
    lv_obj_set_event_cb(roller, NULL);
    lv_obj_del(roller);
    dc_input_editor = DC_INPUT_EDITOR_CLOSED;
}

static void handle_numeric_editor_key(lv_obj_t* spinbox, int32_t tap_step, int32_t hold_step, bool confirm_on_hold)
{
    switch (keypad_action)
    {
    case B6NEO_KEY_PA10_TAP:
    case B6NEO_KEY_PC14_TAP:
    case B6NEO_KEY_PA10_HOLD:
    case B6NEO_KEY_PC14_HOLD:
    {
        const bool    holding       = keypad_action == B6NEO_KEY_PA10_HOLD || keypad_action == B6NEO_KEY_PC14_HOLD;
        const bool    pressing_plus = keypad_action == B6NEO_KEY_PA10_TAP || keypad_action == B6NEO_KEY_PA10_HOLD;
        const int32_t step          = holding ? hold_step : tap_step;
        lv_spinbox_set_value(spinbox, lv_spinbox_get_value(spinbox) + (pressing_plus ? step : -step));
        lv_event_send(spinbox, LV_EVENT_REFRESH, NULL);
        if (holding)
        {
            keypad_hold_rearm_request = 1;
        }
        break;
    }
    case B6NEO_KEY_PC15_HOLD:
        if (!confirm_on_hold)
        {
            break;
        }
        /* fall through */
    case B6NEO_KEY_PC15_TAP:
        lv_event_send(spinbox, LV_EVENT_PRESSED, NULL);
        break;
    default:
        break;
    }
}
