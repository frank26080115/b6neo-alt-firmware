#ifndef B6NEO_SCREENS_H
#define B6NEO_SCREENS_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Screen initialization and UI update interfaces.
 */

/* Stock callback table IDs, also used by keypad dispatch. */
typedef enum
{
    B6NEO_SCREEN_NONE = 0,
    B6NEO_SCREEN_MAIN_CHARGER = 1,
    B6NEO_SCREEN_CELL_MONITOR = 2,
    B6NEO_SCREEN_CHARGE_SETTING = 3,
    B6NEO_SCREEN_SYSTEM_SETTING = 4,
    B6NEO_SCREEN_SYSTEM_SETTINGS = 5,
    B6NEO_SCREEN_SYSTEM_INFO = 6,
    B6NEO_SCREEN_TASK_PARAMETERS = 7,
    B6NEO_SCREEN_FACTORY_SETTINGS = 8,
    B6NEO_SCREEN_CALIBRATE = 9,
    B6NEO_SCREEN_VOLTAGE_CALIBRATION = 10,
    B6NEO_SCREEN_DC_POWER = 11,
    B6NEO_SCREEN_BATTERY_METER = 12,
    B6NEO_SCREEN_SYSTEM_UPGRADE = 13,
    B6NEO_SCREEN_REGULATORY = 14,
    B6NEO_SCREEN_DC_INPUT_SOURCE = 15,
    B6NEO_SCREEN_COUNT,
} b6neo_screen_id_t;

/* Cell Monitor uses these two pages for voltage/IR or capacity/time,
 * according to the layout chosen on entry. */
enum
{
    CELL_MONITOR_VALUES_PRIMARY = 0,
    CELL_MONITOR_VALUES_SECONDARY = 1,
    CELL_MONITOR_INPUT_SUPPLY = 2,
};

enum
{
    BATTERY_METER_VIEW_VOLTAGE = 0,
    BATTERY_METER_VIEW_RESISTANCE = 1,
};

enum
{
    BATTERY_METER_TEST_IDLE = 0,
    BATTERY_METER_TEST_RUNNING = 1,
    BATTERY_METER_TEST_ENDED = 2,
    BATTERY_METER_TEST_STATUS_COUNT,
};

enum { BATTERY_METER_FAULT_DIALOG_FOCUSED = 10 };

/* Shared with keypad dispatch and dialogs opened outside screen callbacks. */
extern b6neo_screen_id_t active_screen_id;
extern uint8_t cell_monitor_page;
extern uint8_t battery_meter_start_pending;
extern uint8_t battery_meter_resistance_view;
extern uint8_t battery_meter_test_status;
extern uint8_t psa100_profile_available;
extern uint8_t highest_selectable_dc_input_profile;
extern uint8_t startup_pd_preview_active;

struct _lv_obj_t;

/* Stock widget slots also used by the charger and keypad handlers. */
#define STOCK_DASHBOARD_SHOW_CYCLE_COUNT (*(uint8_t *)(uintptr_t)0x20002B32u)
#define STOCK_CELL_MONITOR_ERROR_EXIT_LATCHED (*(uint8_t *)(uintptr_t)0x20002B82u)
#define STOCK_BATTERY_METER_KEY_TARGET (*(struct _lv_obj_t **)(uintptr_t)0x20002D18u)
#define STOCK_BATTERY_METER_FAULT_DIALOG (*(struct _lv_obj_t **)(uintptr_t)0x20002D1Cu)
#define STOCK_BATTERY_METER_EDITOR_ID (*(uint8_t *)(uintptr_t)0x20002D21u)

extern uint8_t startup_warning_active;
extern struct _lv_obj_t *startup_warning_widget;
extern const uint16_t stop_confirmation_accent_rgb565;

struct _lv_obj_t *build_main_screen_fault_overlay(struct _lv_obj_t *parent,
                                                  uint32_t accent_rgb565, int fault_code);
extern struct _lv_obj_t *main_charger_screen_root;
extern struct _lv_obj_t *cell_monitor_screen_root;
extern struct _lv_obj_t *charge_setting_screen_root;
extern struct _lv_obj_t *dc_power_screen_root;
extern struct _lv_obj_t *battery_meter_screen_root;

struct _lv_obj_t *update_cutoffvoltagewarning_dialog(struct _lv_obj_t *parent, int cutoff_setting);
void update_condition_preset_label_color(void);
void apply_condition_preset_label_style(struct _lv_obj_t *label);
void update_stop_confirm_dialog(struct _lv_obj_t *parent, uint16_t accent_rgb565);
bool is_stop_confirmation_open(void);
void dismiss_stop_confirmation_dialog(void);
void set_dashboard_battery_widgets_hidden(bool hidden);
void refresh_system_settings_menu_highlight(void);
const char *localized_minute_unit(uint8_t language_index);

void initialize_and_register_screens(void);
void service_screen_manager(void);
void open_charge_setting_roller(int row_index);
void open_task_parameters_roller(int row_index);
void open_system_settings_roller(int row_index);
void open_dc_power_setting_roller(int row_index);
void open_dc_input_source_setting_popup(int popup_index);
struct _lv_obj_t *build_dc_power_battery_warning_dialog(struct _lv_obj_t *parent);
struct _lv_obj_t *build_charge_start_fault_dialog(struct _lv_obj_t *parent);
uint32_t push_screen_and_request_transition(b6neo_screen_id_t screen_id);
uint32_t pop_screen_and_request_transition(void);
uint32_t pop_two_screens_and_request_transition(void);
b6neo_screen_id_t get_previous_screen_id(void);
b6neo_screen_id_t get_requested_screen_id(void);
void set_requested_screen_id(b6neo_screen_id_t screen_id);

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
