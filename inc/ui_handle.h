#ifndef B6NEO_UI_HANDLE_H
#define B6NEO_UI_HANDLE_H

#include <stdbool.h>
#include <stdint.h>

#include "b6neo_types.h"
#include "lvgl.h"
#include "misc_io.h"

enum
{
    DC_INPUT_EDITOR_CLOSED = 0,
    DC_INPUT_EDITOR_PROFILE = 1,
    DC_INPUT_EDITOR_POWER_LIMIT = 2,
    DC_INPUT_EDITOR_VOLTAGE_CUTOFF = 3,
};

extern uint8_t dc_input_editor;

/*
 * Input handlers for screen navigation and edits initiated by the user.
 */

struct _lv_obj_t;

typedef enum
{
    TASK_PARAMETERS_ROW_SAFETY_TIMER = 0,
    TASK_PARAMETERS_ROW_CAPACITY,
    TASK_PARAMETERS_ROW_TRICKLE_CHARGE,
    TASK_PARAMETERS_ROW_HOLDING_VOLTAGE,
    TASK_PARAMETERS_ROW_BACK,
    TASK_PARAMETERS_ROW_COUNT,
} task_parameters_row_t;

/* Task Parameters widget state at stock SRAM 0x20002C54. The pending stock
 * event callbacks still reference individual fields in this record. */
typedef struct
{
    struct _lv_obj_t *list;
    struct _lv_obj_t *value_labels[TASK_PARAMETERS_ROW_BACK];
    struct _lv_obj_t *key_target;
    uint8_t editor_id;
    uint8_t unknown_19[11];
    struct _lv_obj_t *previous_selection;
    uint8_t navigation_seeded;
} task_parameters_menu_t;

extern task_parameters_menu_t *const stock_task_parameters_menu;
extern struct _lv_obj_t **const stock_task_parameters_rows;

/* Stock widget slots shared by the screen builders and input handlers. */
typedef enum
{
    CHARGE_SETTING_ROW_BATTERY_TYPE = 0,
    CHARGE_SETTING_ROW_CELL_COUNT,
    CHARGE_SETTING_ROW_TASK_MODE,
    CHARGE_SETTING_ROW_CONDITION,
    CHARGE_SETTING_ROW_CYCLE_COUNT,
    CHARGE_SETTING_ROW_CHARGE_CURRENT,
    CHARGE_SETTING_ROW_DISCHARGE_CURRENT,
    CHARGE_SETTING_ROW_CYCLE_DELAY,
    CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF,
    CHARGE_SETTING_ROW_START,
    CHARGE_SETTING_ROW_BACK,
} charge_setting_row_t;

typedef struct
{
    lv_obj_t *list;
    lv_obj_t *battery_type_label;
    lv_obj_t *cell_count_label;
    lv_obj_t *task_mode_label;
    lv_obj_t *condition_label;
    lv_obj_t *charge_current_label;
    lv_obj_t *discharge_current_label;
    lv_obj_t *cycle_count_label;
    lv_obj_t *cycle_delay_label;
    lv_obj_t *temperature_cutoff_label;
    lv_obj_t *key_target;
    lv_obj_t *start_fault_dialog;
    uint8_t editor_id;
    uint8_t roller_open;
    uint8_t unknown_32[2];
    lv_obj_t *cutoff_warning;
} charge_setting_widgets_t;

typedef struct
{
    uint8_t editor_id;
    uint8_t roller_open;
    lv_obj_t *root;
    lv_obj_t *list;
    lv_obj_t *language_label;
    lv_obj_t *brightness_label;
    lv_obj_t *buzzer_volume_label;
    lv_obj_t *completion_signal_label;
    lv_obj_t *key_target;
    lv_obj_t *startup_warning_label;
    lv_obj_t *previous_selection;
    uint8_t selection_seeded;
} preference_widgets_t;

typedef struct
{
    lv_obj_t *list;
    lv_obj_t *voltage_label;
    lv_obj_t *current_label;
    lv_obj_t *voltage_roller;
    lv_obj_t *current_roller;
    lv_obj_t *key_target;
    lv_obj_t *output_validation_dialog;
    lv_obj_t *battery_warning_dialog;
    uint8_t editor_id;
    uint8_t roller_open;
    uint8_t reserved_22[0x3C - 0x22];
    lv_obj_t *previous_selection;
    uint8_t selection_seeded;
} dc_power_widgets_t;

typedef struct
{
    lv_obj_t *list;
    lv_obj_t *profile_label;
    lv_obj_t *max_power_label;
    lv_obj_t *cutoff_voltage_label;
    lv_obj_t *key_target;
    lv_obj_t *limit_roller;
    uint8_t stock_editor_id;
    uint8_t selection_seeded;
    uint8_t stock_psa100_available;
    uint8_t stock_highest_profile;
    const char *power_limit_options;
    const char *cutoff_voltage_options;
    lv_obj_t *profile_popup;
    lv_obj_t *profile_list;
    lv_obj_t *previous_selection;
} dc_input_widgets_t;

/* Row order in the System Setting navigation list. */
typedef enum
{
    SYSTEM_SETTING_ROW_DC_INPUT_SOURCE = 0,
    SYSTEM_SETTING_ROW_TASK_PARAMETERS,
    SYSTEM_SETTING_ROW_PREFERENCE,
    SYSTEM_SETTING_ROW_DC_POWER,
    SYSTEM_SETTING_ROW_BATTERY_METER,
    SYSTEM_SETTING_ROW_FACTORY_SETTINGS,
    SYSTEM_SETTING_ROW_SYSTEM_INFO,
    SYSTEM_SETTING_ROW_SYSTEM_UPGRADE,
    SYSTEM_SETTING_ROW_REGULATORY,
    SYSTEM_SETTING_ROW_BACK,
    SYSTEM_SETTING_ROW_COUNT,
} system_setting_row_t;

typedef struct
{
    lv_obj_t *list;
    lv_obj_t *key_target;
    uint8_t last_opened_row; /* system_setting_row_t stored in a stock byte. */
    lv_obj_t *previous_selection;
    uint8_t selection_seeded;
    uint8_t enter_key_row_gate;
} system_setting_widgets_t;

extern charge_setting_widgets_t *const stock_charge_setting_widgets;
extern preference_widgets_t *const stock_preference_widgets;
extern dc_power_widgets_t *const stock_dc_power_widgets;
extern dc_input_widgets_t *const stock_dc_input_widgets;
extern system_setting_widgets_t *const stock_system_setting_widgets;
extern lv_obj_t **const stock_charge_setting_rows;
extern lv_obj_t **const stock_preference_rows;
extern lv_obj_t **const stock_dc_power_rows;
extern lv_obj_t **const stock_dc_input_rows;
extern lv_obj_t **const stock_system_setting_rows;
extern lv_obj_t **const stock_dc_input_profile_buttons;
extern const char *const (*const stock_dc_input_profile_labels)[3];
extern const char *const preference_level_labels[6][4];
extern const char *const completion_signal_labels[6][2];
extern const char *const on_off_labels[6][2];

void handle_task_parameters_input(void);
void handle_system_settings_menu_input(const lv_indev_data_t *keypad_data);
void task_parameters_menu_event_cb(lv_obj_t *widget, lv_event_t event);
void safety_timer_roller_event_cb(lv_obj_t *roller, lv_event_t event);
void capacity_limit_roller_event_cb(lv_obj_t *roller, lv_event_t event);
void trickle_charge_roller_event_cb(lv_obj_t *roller, lv_event_t event);
void holding_voltage_roller_event_cb(lv_obj_t *roller, lv_event_t event);
void refresh_task_parameter_value_label(task_parameters_row_t row);
void handle_charge_setting_keypad(void);
uint32_t handle_main_charger_screen_input(b6neo_keypad_action_t key_action);
uint32_t handle_cell_monitor_input(b6neo_keypad_action_t key_action);

void charge_start_fault_event_cb(lv_obj_t *widget, lv_event_t event);
void charge_setting_menu_event_cb(lv_obj_t *widget, lv_event_t event);
void system_settings_menu_event_cb(lv_obj_t *widget, lv_event_t event);
void preference_menu_event_cb(lv_obj_t *widget, lv_event_t event);
void dc_power_menu_event_cb(lv_obj_t *widget, lv_event_t event);
void dc_input_source_menu_event_cb(lv_obj_t *widget, lv_event_t event);
void factory_settings_confirmation_event_cb(lv_obj_t *widget, lv_event_t event);
void language_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void dc_power_voltage_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void dc_power_current_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void dc_input_max_power_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void lcd_backlight_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void dc_input_cutoff_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void buzzer_volume_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void completion_signal_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void startup_warning_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void temperature_cutoff_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void commit_battery_cell_selection(lv_obj_t *widget, lv_event_t event);
void charge_current_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void condition_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void cycle_count_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void task_mode_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void battery_type_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void discharge_current_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void cycle_delay_roller_event_cb(lv_obj_t *widget, lv_event_t event);
void output_validation_fault_event_cb(lv_obj_t *widget, lv_event_t event);
void system_upgrade_confirmation_event_cb(lv_obj_t *widget, lv_event_t event);
void build_yes_no_confirmation_mbox(lv_obj_t *parent, int prompt_state, const char *question_text,
                                    lv_event_cb_t event_callback);
bool charge_condition_warning_required(battery_chemistry_t chemistry, uint8_t task_mode);
void load_condition_preset_and_update_label(int update_label);

void handle_dc_input_source_menu_input(void);

#endif /* B6NEO_UI_HANDLE_H */
