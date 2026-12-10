#ifndef B6NEO_UI_HANDLE_H
#define B6NEO_UI_HANDLE_H

#include <stdbool.h>
#include <stdint.h>

#include "b6neo_types.h"
#include "lvgl.h"
#include "misc_io.h"
#include "screens.h"

enum
{
    DC_INPUT_EDITOR_CLOSED         = 0,
    DC_INPUT_EDITOR_PROFILE        = 1,
    DC_INPUT_EDITOR_POWER_LIMIT    = 2,
    DC_INPUT_EDITOR_VOLTAGE_CUTOFF = 3,
};

extern uint8_t dc_input_editor;

/*
 * Input handlers for screen navigation and edits initiated by the user.
 */

typedef enum
{
    TASK_PARAMETERS_ROW_SAFETY_TIMER = 0,
    TASK_PARAMETERS_ROW_CAPACITY,
    TASK_PARAMETERS_ROW_TRICKLE_CHARGE,
    TASK_PARAMETERS_ROW_HOLDING_VOLTAGE,
    TASK_PARAMETERS_ROW_BACK,
    TASK_PARAMETERS_ROW_COUNT,
} task_parameters_row_t;

enum
{
    SAFETY_TIMER_MAX_MINUTES       = 720,
    SAFETY_TIMER_HOLD_STEP_MINUTES = 10,
    CAPACITY_MAX_MAH               = 50000,
    CAPACITY_STEP_MAH              = 100,
    CAPACITY_HOLD_STEP_MAH         = 1000,
    DC_INPUT_CUTOFF_MIN_TENTHS_V   = 100,
};

typedef struct
{
    int32_t minimum;
    int32_t maximum;
    int32_t value;
    int32_t step;
    int32_t factory_value;
    bool    delta_peak;
} battery_condition_editor_t;

battery_condition_editor_t get_battery_condition_editor(void);
int32_t                    dc_input_cutoff_max_tenths_v(void);

/* Shared Task Parameters widget and navigation state. */
typedef struct
{
    lv_obj_t* list;
    lv_obj_t* value_labels[TASK_PARAMETERS_ROW_BACK];
    lv_obj_t* key_target;
    lv_obj_t* limit_unit_label;
    uint8_t   editor_id;
    lv_obj_t* previous_selection;
    uint8_t   navigation_seeded;
} task_parameters_menu_t;

extern task_parameters_menu_t task_parameters_menu;
extern lv_obj_t*              task_parameters_rows[TASK_PARAMETERS_ROW_COUNT];

/* Charge Setting menu row order. */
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
    CHARGE_SETTING_ROW_COUNT,
} charge_setting_row_t;

typedef struct
{
    lv_obj_t* message_box;
} confirmation_mbox_t;

typedef struct
{
    lv_obj_t*           list;
    lv_obj_t*           battery_type_label;
    lv_obj_t*           cell_count_label;
    lv_obj_t*           task_mode_label;
    lv_obj_t*           condition_label;
    lv_obj_t*           charge_current_label;
    lv_obj_t*           discharge_current_label;
    lv_obj_t*           cycle_count_label;
    lv_obj_t*           cycle_delay_label;
    lv_obj_t*           temperature_cutoff_label;
    lv_obj_t*           key_target;
    lv_obj_t*           start_fault_dialog;
    confirmation_mbox_t cell_count_confirmation;
    uint8_t             editor_id;
    uint8_t             roller_open;
    lv_obj_t*           cutoff_warning;
    lv_obj_t*           condition_unit_label;
} charge_setting_widgets_t;

typedef struct
{
    uint8_t   editor_id;
    uint8_t   roller_open;
    lv_obj_t* root;
    lv_obj_t* list;
    lv_obj_t* language_label;
    lv_obj_t* brightness_label;
    lv_obj_t* buzzer_volume_label;
    lv_obj_t* completion_signal_label;
    lv_obj_t* key_target;
    lv_obj_t* startup_warning_label;
    lv_obj_t* previous_selection;
    uint8_t   selection_seeded;
} preference_widgets_t;

typedef struct
{
    lv_obj_t* list;
    lv_obj_t* voltage_label;
    lv_obj_t* current_label;
    lv_obj_t* key_target;
    lv_obj_t* output_validation_dialog;
    lv_obj_t* battery_warning_dialog;
    uint8_t   editor_id;
    uint8_t   roller_open;
    uint8_t   last_input_limit_w;
    lv_obj_t* previous_selection;
    uint8_t   selection_seeded;
} dc_power_widgets_t;

typedef struct
{
    lv_obj_t* list;
    lv_obj_t* profile_label;
    lv_obj_t* max_power_label;
    lv_obj_t* cutoff_voltage_label;
    lv_obj_t* key_target;
    uint8_t   selection_seeded;
    lv_obj_t* profile_popup;
    lv_obj_t* profile_list;
    lv_obj_t* previous_selection;
} dc_input_widgets_t;

/* Row order in the System Setting navigation list. */
typedef enum
{
    SYSTEM_SETTING_ROW_DC_INPUT_SOURCE = 0,
    SYSTEM_SETTING_ROW_TASK_PARAMETERS,
    SYSTEM_SETTING_ROW_PREFERENCE,
    SYSTEM_SETTING_ROW_DC_POWER,
    SYSTEM_SETTING_ROW_SMOKE_STOPPER,
    SYSTEM_SETTING_ROW_BATTERY_METER,
    SYSTEM_SETTING_ROW_FACTORY_SETTINGS,
    SYSTEM_SETTING_ROW_SYSTEM_INFO,
#if B6NEO_DEMO
    SYSTEM_SETTING_ROW_DEMO,
#endif
    SYSTEM_SETTING_ROW_SYSTEM_UPGRADE,
#if B6NEO_ENABLE_REGULATORY
    SYSTEM_SETTING_ROW_REGULATORY,
#endif
    SYSTEM_SETTING_ROW_BACK,
    SYSTEM_SETTING_ROW_COUNT,
} system_setting_row_t;

typedef struct
{
    lv_obj_t* list;
    lv_obj_t* key_target;
    uint8_t   last_opened_row; /* system_setting_row_t */
    lv_obj_t* previous_selection;
    uint8_t   selection_seeded;
} system_setting_widgets_t;

typedef enum
{
    CHARGE_SETTING_EDITOR_NONE               = 0,
    CHARGE_SETTING_EDITOR_BATTERY_TYPE       = 1,
    CHARGE_SETTING_EDITOR_CELL_COUNT         = 2,
    CHARGE_SETTING_EDITOR_TASK_MODE          = 3,
    CHARGE_SETTING_EDITOR_CONDITION          = 4,
    CHARGE_SETTING_EDITOR_CYCLE_COUNT        = 5,
    CHARGE_SETTING_EDITOR_CHARGE_CURRENT     = 6,
    CHARGE_SETTING_EDITOR_DISCHARGE_CURRENT  = 7,
    CHARGE_SETTING_EDITOR_CYCLE_DELAY        = 8,
    CHARGE_SETTING_EDITOR_TEMPERATURE_CUTOFF = 9,
    CHARGE_SETTING_EDITOR_START_FAULT        = 10,
} charge_setting_editor_t;

extern charge_setting_widgets_t charge_setting_widgets;
extern preference_widgets_t     preference_widgets;
typedef enum
{
    DC_POWER_EDITOR_NONE              = 0,
    DC_POWER_EDITOR_VOLTAGE           = 1,
    DC_POWER_EDITOR_CURRENT           = 2,
    DC_POWER_EDITOR_OUTPUT_VALIDATION = 10,
} dc_power_editor_t;

extern dc_power_widgets_t       dc_power_widgets;
extern dc_input_widgets_t       dc_input_widgets;
extern system_setting_widgets_t system_setting_widgets;
extern lv_obj_t*                charge_setting_rows[CHARGE_SETTING_ROW_COUNT];
extern lv_obj_t*                preference_rows[PREFERENCE_ROW_COUNT];
extern lv_obj_t*                dc_power_rows[DC_POWER_ROW_COUNT];
extern lv_obj_t*                dc_input_rows[DC_INPUT_ROW_COUNT];
extern lv_obj_t*                system_setting_rows[SYSTEM_SETTING_ROW_COUNT];
extern lv_obj_t*                dc_input_profile_buttons[3];

void handle_task_parameters_input(void);
void handle_system_settings_menu_input(void);
void handle_preference_menu_input(void);
void return_to_dashboard_for_dc_power(void);
void show_dc_power_fault_dialog(void);
void return_from_cell_monitor(void);
void handle_dc_power_menu_input(void);
void handle_system_info_input(void);
void handle_factory_settings_input(void);
#if B6NEO_ENABLE_REGULATORY
void handle_regulatory_input(void);
#endif
uint32_t handle_battery_meter_input(void);
void     task_parameters_menu_event_cb(lv_obj_t* widget, lv_event_t event);
void     task_limit_spinbox_event_cb(lv_obj_t* spinbox, lv_event_t event);
void     trickle_charge_roller_event_cb(lv_obj_t* roller, lv_event_t event);
void     holding_voltage_roller_event_cb(lv_obj_t* roller, lv_event_t event);
void     refresh_task_parameter_value_label(task_parameters_row_t row);
void     handle_charge_setting_keypad(void);
uint32_t handle_main_charger_screen_input(b6neo_keypad_action_t key_action);
bool     stop_charging_from_console(void);
uint32_t handle_cell_monitor_input(b6neo_keypad_action_t key_action);

void charge_start_fault_event_cb(lv_obj_t* widget, lv_event_t event);
void charge_setting_menu_event_cb(lv_obj_t* widget, lv_event_t event);
void system_settings_menu_event_cb(lv_obj_t* widget, lv_event_t event);
void preference_menu_event_cb(lv_obj_t* widget, lv_event_t event);
void dc_power_menu_event_cb(lv_obj_t* widget, lv_event_t event);
void dc_input_source_menu_event_cb(lv_obj_t* widget, lv_event_t event);
void factory_settings_confirmation_event_cb(lv_obj_t* widget, lv_event_t event);
void language_roller_event_cb(lv_obj_t* widget, lv_event_t event);
void dc_power_voltage_spinbox_event_cb(lv_obj_t* widget, lv_event_t event);
void dc_power_current_spinbox_event_cb(lv_obj_t* widget, lv_event_t event);
void dc_input_max_power_spinbox_event_cb(lv_obj_t* widget, lv_event_t event);
void lcd_backlight_spinbox_event_cb(lv_obj_t* widget, lv_event_t event);
void dc_input_cutoff_spinbox_event_cb(lv_obj_t* widget, lv_event_t event);
void buzzer_volume_spinbox_event_cb(lv_obj_t* widget, lv_event_t event);
void completion_signal_roller_event_cb(lv_obj_t* widget, lv_event_t event);
void startup_warning_roller_event_cb(lv_obj_t* widget, lv_event_t event);
void temperature_cutoff_spinbox_event_cb(lv_obj_t* widget, lv_event_t event);
void commit_battery_cell_selection(lv_obj_t* widget, lv_event_t event);
void charge_current_spinbox_event_cb(lv_obj_t* widget, lv_event_t event);
void condition_spinbox_event_cb(lv_obj_t* widget, lv_event_t event);
void cycle_count_spinbox_event_cb(lv_obj_t* widget, lv_event_t event);
void task_mode_roller_event_cb(lv_obj_t* widget, lv_event_t event);
void battery_type_roller_event_cb(lv_obj_t* widget, lv_event_t event);
void discharge_current_spinbox_event_cb(lv_obj_t* widget, lv_event_t event);
void cycle_delay_spinbox_event_cb(lv_obj_t* widget, lv_event_t event);
void output_validation_fault_event_cb(lv_obj_t* widget, lv_event_t event);
void system_upgrade_confirmation_event_cb(lv_obj_t* widget, lv_event_t event);
/* Each dialog owns the styles referenced by its LVGL objects. */
typedef struct
{
    lv_style_t released;
    lv_style_t selected;
    lv_obj_t*  yes_button;
    lv_obj_t*  no_button;
} yes_no_prompt_t;

typedef struct
{
    lv_obj_t*           content;
    lv_obj_t*           focused_widget;
    yes_no_prompt_t     choices;
    confirmation_mbox_t confirmation;
} settings_prompt_t;

extern settings_prompt_t factory_settings_prompt;
extern settings_prompt_t system_upgrade_prompt;

void build_yes_no_confirmation_mbox(lv_obj_t*            parent,
                                    confirmation_mbox_t* confirmation,
                                    const char*          question_text,
                                    lv_event_cb_t        event_callback);
bool charge_condition_warning_required(battery_chemistry_t chemistry, uint8_t task_mode);
void load_condition_preset_and_update_label(int update_label);

void handle_dc_input_source_menu_input(void);

#endif /* B6NEO_UI_HANDLE_H */
