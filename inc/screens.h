#ifndef B6NEO_SCREENS_H
#define B6NEO_SCREENS_H

#include <stdbool.h>
#include <stdint.h>

#include "charge_mgnt.h"
#include "lvgl.h"

#ifndef B6NEO_ENABLE_REGULATORY
#define B6NEO_ENABLE_REGULATORY 0
#endif

/*
 * Screen initialization and UI update interfaces.
 */

/* Stock callback table IDs, also used by keypad dispatch. */
typedef enum
{
    B6NEO_SCREEN_NONE                = 0,
    B6NEO_SCREEN_MAIN_CHARGER        = 1,
    B6NEO_SCREEN_CELL_MONITOR        = 2,
    B6NEO_SCREEN_CHARGE_SETTING      = 3,
    B6NEO_SCREEN_SYSTEM_SETTING      = 4,
    B6NEO_SCREEN_SYSTEM_SETTINGS     = 5,
    B6NEO_SCREEN_SYSTEM_INFO         = 6,
    B6NEO_SCREEN_TASK_PARAMETERS     = 7,
    B6NEO_SCREEN_FACTORY_SETTINGS    = 8,
    B6NEO_SCREEN_CALIBRATE           = 9,
    B6NEO_SCREEN_VOLTAGE_CALIBRATION = 10,
    B6NEO_SCREEN_DC_POWER            = 11,
    B6NEO_SCREEN_BATTERY_METER       = 12,
    B6NEO_SCREEN_SYSTEM_UPGRADE      = 13,
    B6NEO_SCREEN_REGULATORY          = 14,
    B6NEO_SCREEN_DC_INPUT_SOURCE     = 15,
    B6NEO_SCREEN_SMOKE_STOPPER       = 16,
    B6NEO_SCREEN_GAME                = 17,
#if B6NEO_DEMO
    B6NEO_SCREEN_DEMO = 18,
#endif
    B6NEO_SCREEN_COUNT,
} b6neo_screen_id_t;

/* Cell Monitor uses these two pages for voltage/IR or capacity/time,
 * according to the layout chosen on entry. */
enum
{
    CELL_MONITOR_VALUES_PRIMARY   = 0,
    CELL_MONITOR_VALUES_SECONDARY = 1,
    CELL_MONITOR_INPUT_SUPPLY     = 2,
};

enum
{
    BATTERY_METER_VIEW_VOLTAGE    = 0,
    BATTERY_METER_VIEW_RESISTANCE = 1,
};

enum
{
    BATTERY_METER_TEST_IDLE    = 0,
    BATTERY_METER_TEST_RUNNING = 1,
    BATTERY_METER_TEST_ENDED   = 2,
    BATTERY_METER_TEST_STATUS_COUNT,
};

typedef enum
{
    PREFERENCE_ROW_LANGUAGE = 0,
    PREFERENCE_ROW_BRIGHTNESS,
    PREFERENCE_ROW_BUZZER_VOLUME,
    PREFERENCE_ROW_COMPLETION_SIGNAL,
    PREFERENCE_ROW_STARTUP_WARNING,
    PREFERENCE_ROW_BACK,
    PREFERENCE_ROW_COUNT,
} preference_row_t;

typedef enum
{
    DC_POWER_ROW_VOLTAGE = 0,
    DC_POWER_ROW_CURRENT,
    DC_POWER_ROW_START,
    DC_POWER_ROW_BACK,
    DC_POWER_ROW_COUNT,
} dc_power_row_t;

typedef enum
{
    DC_INPUT_ROW_PROFILE = 0,
    DC_INPUT_ROW_POWER_LIMIT,
    DC_INPUT_ROW_VOLTAGE_CUTOFF,
    DC_INPUT_ROW_BACK,
    DC_INPUT_ROW_COUNT,
} dc_input_row_t;

/* Shared with keypad dispatch and dialogs opened outside screen callbacks. */
extern b6neo_screen_id_t active_screen_id;
extern uint8_t           cell_monitor_page;
extern uint8_t           battery_meter_start_pending;
extern uint8_t           battery_meter_resistance_view;
extern uint8_t           battery_meter_test_status;
extern uint8_t           psa100_profile_available;
extern uint8_t           highest_selectable_dc_input_profile;
extern uint8_t           startup_pd_preview_active;

struct _lv_obj_t;

/* Stock widget slots also used by the charger and keypad handlers. */
extern uint8_t           dashboard_show_cycle_count;
extern uint8_t           cell_monitor_error_exit_latched;
extern struct _lv_obj_t* battery_meter_fault_dialog;

extern uint8_t           startup_warning_active;
extern struct _lv_obj_t* startup_warning_widget;
bool                     startup_splash_is_active(void);

struct _lv_obj_t* build_main_screen_fault_overlay(struct _lv_obj_t* parent, lv_color_t accent_color, int fault_code);
extern struct _lv_obj_t* main_charger_screen_root;
extern struct _lv_obj_t* cell_monitor_screen_root;
extern struct _lv_obj_t* charge_setting_screen_root;
extern struct _lv_obj_t* dc_power_screen_root;
extern struct _lv_obj_t* battery_meter_screen_root;

struct _lv_obj_t* update_cutoffvoltagewarning_dialog(struct _lv_obj_t* parent, int cutoff_setting);
void              update_condition_preset_label_color(void);
void              apply_condition_preset_label_style(struct _lv_obj_t* label);
void              update_stop_confirm_dialog(struct _lv_obj_t* parent);
bool              is_stop_confirmation_open(void);
void              show_fatal_fault_dialog(charger_fault_code_t fault);
bool              show_calibration_restored_dialog(void);
void              dismiss_stop_confirmation_dialog(void);
void              set_dashboard_battery_widgets_hidden(bool hidden);
void              refresh_system_settings_menu_highlight(void);
void              refresh_main_charger_readouts(void);
void              refresh_charge_setting_menu_highlight(void);
void              refresh_charge_setting_row_opacity(void);
void              refresh_preference_menu_highlight(void);
void              refresh_dc_input_source_menu_highlight(void);
const char*       localized_minute_unit(uint8_t language_index);

void              initialize_and_register_screens(void);
void              service_screen_manager(void);
void              show_idle_charger_dashboard(void);
void              show_dc_output_menu(dc_power_mode_t mode);
void              show_game_screen(void);
bool              open_charge_setting_editor(int row_index);
bool              open_task_parameter_editor(int row_index);
bool              open_system_settings_editor(preference_row_t row_index);
bool              open_dc_power_setting_editor(dc_power_row_t row_index);
void              open_dc_input_source_setting_popup(dc_input_row_t popup_index);
struct _lv_obj_t* build_dc_power_battery_warning_dialog(struct _lv_obj_t* parent);
struct _lv_obj_t* build_charge_start_fault_dialog(struct _lv_obj_t* parent);
struct _lv_obj_t* build_output_validation_fault_dialog(struct _lv_obj_t* parent, charger_fault_code_t fault_code);
bool              cell_monitor_is_showing_resistance(void);
uint32_t          push_screen_and_request_transition(b6neo_screen_id_t screen_id);
uint32_t          pop_screen_and_request_transition(void);
uint32_t          pop_screens_and_request_transition(unsigned count);
b6neo_screen_id_t get_previous_screen_id(void);
b6neo_screen_id_t get_requested_screen_id(void);
void              set_requested_screen_id(b6neo_screen_id_t screen_id);

/* Keypad handlers can rebuild the current screen after editing a setting. */
void initialize_main_charger_screen(void);
void clear_main_charger_screen(void);
void initialize_charge_setting_screen(void);
void clear_charge_setting_screen(void);
void initialize_system_settings_screen(void);
void clear_system_settings_preference_screen(void);
void initialize_dc_input_source_screen(void);
void clear_dc_input_source_screen(void);

#endif /* B6NEO_SCREENS_H */
