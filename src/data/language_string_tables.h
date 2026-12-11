#ifndef B6NEO_LANGUAGE_STRING_TABLES_H
#define B6NEO_LANGUAGE_STRING_TABLES_H

#include "screens.h"
#include "ui_handle.h"

#define DISCHARGE_KILL_TASK_LABEL "DisChg/Kill"

enum
{
    TASK_MODE_LABEL_COUNT = LITHIUM_TASK_PARALLEL_CHARGE + 1
};

typedef struct
{
    const char* title;
    const char* threshold_format;
    const char* hazard;
    const char* continue_prompt;
} cutoff_warning_text_t;

enum
{
    FAULT_MESSAGE_COUNT = 24
};

extern const char* const           charger_fault_messages[UI_LANGUAGE_COUNT][FAULT_MESSAGE_COUNT];
extern const char                  calibration_invalid_message[];
extern const char                  factory_calibration_required_message[];
extern const char                  calibration_restored_message[];
extern const char* const           hardware_version_caption[UI_LANGUAGE_COUNT];
extern const char* const           firmware_version_caption[UI_LANGUAGE_COUNT];
extern const char* const           input_source_caption[UI_LANGUAGE_COUNT];
extern const char* const           task_parameters_title[UI_LANGUAGE_COUNT];
extern const char* const           safety_timer_row_title[UI_LANGUAGE_COUNT];
extern const char* const           max_capacity_row_title[UI_LANGUAGE_COUNT];
extern const char* const           trickle_charge_row_title[UI_LANGUAGE_COUNT];
extern const char* const           holding_voltage_row_title[UI_LANGUAGE_COUNT];
extern const char* const           system_settings_title[UI_LANGUAGE_COUNT];
extern const char* const           factory_settings_title[UI_LANGUAGE_COUNT];
extern const char* const           system_info_title[UI_LANGUAGE_COUNT];
extern const char* const           system_upgrade_title[UI_LANGUAGE_COUNT];
extern const char* const           regulatory_title[UI_LANGUAGE_COUNT];
extern const char* const           dc_input_source_title[UI_LANGUAGE_COUNT];
extern const char* const           cell_monitor_titles[UI_LANGUAGE_COUNT][CELL_MONITOR_INPUT_SUPPLY];
extern const char* const           charge_setting_title[UI_LANGUAGE_COUNT];
extern const char* const           dc_power_menu_title[UI_LANGUAGE_COUNT];
extern const char* const           dc_warning_title[UI_LANGUAGE_COUNT];
extern const char* const           dc_warning_message[UI_LANGUAGE_COUNT];
extern const char* const           dashboard_rest_status[UI_LANGUAGE_COUNT];
extern const char* const           dashboard_done_status[UI_LANGUAGE_COUNT];
extern const char* const           input_power_caption[UI_LANGUAGE_COUNT];
extern const char* const           input_cutoff_caption[UI_LANGUAGE_COUNT];
extern const char* const           dashboard_dc_power_titles[UI_LANGUAGE_COUNT];
extern const char* const           dashboard_dc_power_setpoint_captions[UI_LANGUAGE_COUNT];
extern const cutoff_warning_text_t cutoff_warning_text_by_language[UI_LANGUAGE_COUNT];
extern const char* const           stop_question_by_language[UI_LANGUAGE_COUNT];
extern const char* const           press_caption_by_language[UI_LANGUAGE_COUNT];
extern const char* const           dc_power_voltage_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           current_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           back_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           language_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           backlight_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           buzzer_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           completion_signal_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           startup_warning_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           language_names[UI_LANGUAGE_COUNT];
extern const char* const           lithium_task_picker_text[UI_LANGUAGE_COUNT];
extern const char* const           nickel_task_picker_text[UI_LANGUAGE_COUNT];
extern const char* const           lead_acid_task_picker_text[UI_LANGUAGE_COUNT];
extern const char* const           on_off_picker_text[UI_LANGUAGE_COUNT];
extern const char* const           completion_signal_picker_text[UI_LANGUAGE_COUNT];
extern const char* const           start_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           battery_type_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           cell_count_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           task_mode_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           condition_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           charge_current_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           discharge_current_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           cycle_count_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           cycle_delay_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           temperature_cutoff_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           dc_input_profile_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           dc_input_power_limit_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           dc_input_cutoff_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           dc_input_back_row_titles[UI_LANGUAGE_COUNT];
extern const char* const           system_setting_titles[UI_LANGUAGE_COUNT];
extern const char* const           system_setting_row_titles[SYSTEM_SETTING_ROW_COUNT][UI_LANGUAGE_COUNT];
extern const char* const           cell_number_text[B6NEO_MAX_BALANCE_CELLS];
extern const char* const           minute_unit_by_language[UI_LANGUAGE_COUNT];
extern const char* const           battery_meter_titles[UI_LANGUAGE_COUNT];
extern const char* const           battery_meter_test_messages[UI_LANGUAGE_COUNT][BATTERY_METER_TEST_STATUS_COUNT];
extern const char                  language_picker_text[];
extern const char* const           language_names_english[UI_LANGUAGE_COUNT];
extern const char* const           preference_level_labels[UI_LANGUAGE_COUNT][4];
extern const char* const           completion_signal_labels[UI_LANGUAGE_COUNT][2];
extern const char* const           on_off_labels[UI_LANGUAGE_COUNT][2];
extern const char* const           task_limit_disabled_labels[UI_LANGUAGE_COUNT];
extern const char* const           battery_type_names[BATTERY_CHEMISTRY_COUNT];
extern const char* const           factory_reset_question[UI_LANGUAGE_COUNT];
extern const char* const           system_upgrade_question[UI_LANGUAGE_COUNT];
extern const char* const           dc_input_profile_labels[UI_LANGUAGE_COUNT][3];
extern const char* const           task_mode_labels[UI_LANGUAGE_COUNT][BATTERY_CHEMISTRY_COUNT][TASK_MODE_LABEL_COUNT];

extern const char* const calibration_caption[UI_LANGUAGE_COUNT];
extern const char* const calibration_reference_caption[UI_LANGUAGE_COUNT];
extern const char* const supply_voltage_caption[UI_LANGUAGE_COUNT];
extern const char* const calibrate_caption[UI_LANGUAGE_COUNT];
extern const char* const confirmation_yes[UI_LANGUAGE_COUNT];
extern const char* const confirmation_no[UI_LANGUAGE_COUNT];
extern const char* const confirmation_yes_colored[UI_LANGUAGE_COUNT];
extern const char* const confirmation_no_colored[UI_LANGUAGE_COUNT];
extern const char* const dc_output_follows_input_warning[UI_LANGUAGE_COUNT];
extern const char* const dc_output_battery_warning[UI_LANGUAGE_COUNT];
extern const char* const passthru_caption[UI_LANGUAGE_COUNT];
extern const char* const startup_warning_title[UI_LANGUAGE_COUNT];
extern const char* const startup_supervision_warning[UI_LANGUAGE_COUNT];
extern const char* const startup_battery_warning[UI_LANGUAGE_COUNT];
extern const char* const calibration_idle_caption[UI_LANGUAGE_COUNT];
extern const char* const calibration_busy_caption[UI_LANGUAGE_COUNT];
extern const char* const calibration_success_caption[UI_LANGUAGE_COUNT];
extern const char* const resistance_test_question[UI_LANGUAGE_COUNT];
extern const char* const detected_cell_count_question[UI_LANGUAGE_COUNT];
extern const char* const resistance_test_busy_message[UI_LANGUAGE_COUNT];
extern const char* const adc_fault_message[UI_LANGUAGE_COUNT];
extern const char* const adc2_timeout_message[UI_LANGUAGE_COUNT];
extern const char* const temperature_sensor_fault_message[UI_LANGUAGE_COUNT];
extern const char* const no_available_power_message[UI_LANGUAGE_COUNT];
extern const char* const smoke_stopper_tripped_message[UI_LANGUAGE_COUNT];
extern const char* const smoke_stopper_backfeed_message[UI_LANGUAGE_COUNT];
extern const char* const dc_output_zero_setpoint_message[UI_LANGUAGE_COUNT];
extern const char* const dc_output_above_setpoint_message[UI_LANGUAGE_COUNT];
extern const char* const dc_output_voltage_collapse_message[UI_LANGUAGE_COUNT];
extern const char* const boot_output_short_test_fault_message[UI_LANGUAGE_COUNT];
extern const char* const boot_output_overvoltage_fault_message[UI_LANGUAGE_COUNT];
extern const char* const boot_output_near_input_fault_message[UI_LANGUAGE_COUNT];
extern const char* const upgrade_simulated_message[UI_LANGUAGE_COUNT];
extern const char* const upgrade_write_failed_message[UI_LANGUAGE_COUNT];

#endif /* B6NEO_LANGUAGE_STRING_TABLES_H */
