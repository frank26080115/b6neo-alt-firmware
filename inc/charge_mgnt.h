#ifndef B6NEO_CHARGE_MGNT_H
#define B6NEO_CHARGE_MGNT_H

#include <stdbool.h>

#include "b6neo_types.h"
#include "nvm_config.h"

/*
 * Charger control requests, operating state, measurements, and fault status.
 */

/* Identified values stored in the runtime operating-mode byte. */
typedef enum
{
    CHARGER_OUTPUT_IDLE             = 0,
    CHARGER_OUTPUT_CHARGE           = 1,
    CHARGER_OUTPUT_DISCHARGE        = 2,
    CHARGER_OUTPUT_DC_POWER         = 3,
    CHARGER_OUTPUT_CHARGE_VARIANT_4 = 4,
    CHARGER_OUTPUT_RESISTANCE_TEST  = 5,
} charger_output_mode_t;

/* Terminal values in the stock task-status byte. */
typedef enum
{
    CHARGER_TASK_STATUS_IDLE     = 0,
    CHARGER_TASK_STATUS_COMPLETE = 0xAA,
    CHARGER_TASK_STATUS_STOPPED  = 0xFE,
} charger_task_status_t;

/* Fault IDs also select stock messages for the display. */
typedef enum
{
    CHARGER_FAULT_NONE                           = 0,
    CHARGER_FAULT_DC_INPUT_TOO_LOW               = 1,
    CHARGER_FAULT_DC_INPUT_TOO_HIGH              = 2,
    CHARGER_FAULT_CONNECTION_BREAK               = 3,
    CHARGER_FAULT_CELL_COUNT                     = 4,
    CHARGER_FAULT_BATTERY_TYPE                   = 5,
    CHARGER_FAULT_CAPACITY_LIMIT                 = 6,
    CHARGER_FAULT_TIME_LIMIT                     = 7,
    CHARGER_FAULT_INTERNAL_OVERTEMPERATURE       = 8,
    CHARGER_FAULT_OUTPUT_OVERLOAD                = 10,
    CHARGER_FAULT_REVERSED_POLARITY              = 11,
    CHARGER_FAULT_ALREADY_CHARGED                = 12,
    CHARGER_FAULT_OUTLET_OVERLOAD                = 15,
    CHARGER_FAULT_BALANCE_CONNECTION             = 16,
    CHARGER_FAULT_CELL_VOLTAGE_SPREAD            = 18,
    CHARGER_FAULT_DC_OUTPUT_BALANCE_CONNECTED    = 20,
    CHARGER_FAULT_MINIMUM_INPUT_VOLTAGE          = 0x17,
    CHARGER_FAULT_MAXIMUM_INPUT_VOLTAGE          = 0x18,
    CHARGER_FAULT_INPUT_VOLTAGE_DRIFT            = 30,
    CHARGER_FAULT_ADC_ACQUISITION                = 31,
    CHARGER_FAULT_NO_AVAILABLE_POWER             = 32,
    CHARGER_FAULT_SMOKE_STOPPER_TRIPPED          = 33,
    CHARGER_FAULT_SMOKE_STOPPER_BACKFEED_VOLTAGE = 34,
    CHARGER_FAULT_TEMPERATURE_SENSOR             = 35,
    CHARGER_FAULT_ADC2_TIMEOUT                   = 36,
    CHARGER_FAULT_RESISTANCE_TEST_OUTPUT_BUSY    = 37,
    CHARGER_FAULT_DC_OUTPUT_ZERO_SETPOINT        = 38,
    CHARGER_FAULT_DC_OUTPUT_ABOVE_SETPOINT       = 39,
    CHARGER_FAULT_DC_OUTPUT_VOLTAGE_COLLAPSE     = 40,
    CHARGER_FAULT_BOOT_OUTPUT_SHORT_TEST         = 41,
    CHARGER_FAULT_BOOT_OUTPUT_OVERVOLTAGE        = 42,
    CHARGER_FAULT_BOOT_OUTPUT_NEAR_INPUT         = 43,
    CHARGER_FAULT_CALIBRATION_INVALID            = 44,
} charger_fault_code_t;

/* Shared numeric latch for LCD power handling and automatic monitor entry. */
typedef enum
{
    INPUT_TRANSITION_UNOBSERVED               = 0,
    INPUT_TRANSITION_MAIN_SUPPLY_PRESENT      = 1,
    INPUT_TRANSITION_REQUEST_BALANCE_MONITOR  = 2,
    INPUT_TRANSITION_BALANCE_MONITOR_ACTIVE   = 3,
    INPUT_TRANSITION_ENTERING_BALANCE_MONITOR = 0xFF,
} input_transition_state_t;

enum
{
    NICKEL_VOLTAGE_SAMPLE_COUNT = 20
};

/* Live charger measurements and sequencing state, originally at 0x200033E4. */
typedef struct
{
    uint8_t                 task_state;
    uint8_t                 task_status;
    uint8_t                 detected_series_cells;
    uint8_t                 output_mode;
    battery_cell_readings_t cells;
    uint16_t                output_voltage_mv;
    uint8_t                 balance_mode;
    uint8_t                 balance_cell_mask;
    uint16_t                charge_current_ma;
    uint16_t                discharge_current_ma;
    uint16_t                termination_current_ma;
    uint16_t                displayed_output_current_ma;
    uint32_t                housekeeping_seconds;
    uint32_t                elapsed_seconds;
    uint16_t                charge_capacity_mah;
    uint16_t                discharge_capacity_mah;
    uint16_t                displayed_capacity_mah;
    uint8_t                 balance_connected;
    uint8_t                 balance_connected_at_start;
    uint16_t                cell_voltage_sum_mv;
    uint16_t                displayed_pack_voltage_mv;
    uint16_t                terminal_pack_voltage_mv;
    uint8_t                 estimated_charge_percent;
    uint8_t                 terminal_charge_percent;
    uint16_t                output_pwm_compare;
    uint8_t                 charge_termination_sample_count;
    uint32_t                temperature_power_derating_mw;
    uint16_t                nickel_voltage_samples_mv[NICKEL_VOLTAGE_SAMPLE_COUNT];
    uint16_t                nickel_average_voltage_mv;
    uint16_t                nickel_qualification_count;
    uint16_t                nickel_peak_voltage_mv;
    uint8_t                 nickel_cell_count_estimate;
    uint8_t                 completed_nickel_cycles;
    uint16_t                nickel_rest_elapsed_seconds;
    uint16_t                pack_resistance_mohm;
    uint16_t                cell_resistance_mohm[B6NEO_MAX_BALANCE_CELLS];
    uint8_t                 balance_pwm_threshold_percent;
    uint8_t                 balance_temperature_penalty;
    uint8_t                 voltage_calibration_mode; /* voltage_calibration_mode_t stored as a byte. */
} charger_runtime_measurements_t;

/* Input faults and charger faults are separate latches in the stock firmware. */
typedef struct
{
    uint8_t  fault_code;
    uint16_t input_voltage_mv;
    uint16_t tone_ticks_remaining;
    uint16_t tone_compare;
} charger_input_status_t;

typedef struct
{
    uint8_t  fault_code;
    uint16_t board_temperature_tenths_c;
} charger_control_status_t;

/* Battery task phases stored in the runtime state byte. DC Power has separate phases. */
typedef enum
{
    BATTERY_TASK_PHASE_PREPARE                 = 0,
    BATTERY_TASK_PHASE_REGULATE_CHARGE         = 1,
    NICKEL_WAIT_AFTER_CHARGE                   = 2,
    BATTERY_TASK_PHASE_REGULATE_DISCHARGE      = 3,
    NICKEL_WAIT_AFTER_DISCHARGE                = 4,
    BATTERY_TASK_PHASE_MEASURE_RESISTANCE      = 5,
    BATTERY_TASK_PHASE_WAIT_FOR_OUTPUT         = 6,
    BATTERY_TASK_PHASE_START_CHARGE_WITHOUT_IR = 7,
    BATTERY_TASK_PHASE_COMPLETE                = CHARGER_TASK_STATUS_COMPLETE,
    BATTERY_TASK_PHASE_STOPPED                 = CHARGER_TASK_STATUS_STOPPED,
} battery_task_phase_t;

typedef enum
{
    LITHIUM_STORAGE_DIRECTION_UNSELECTED = 0,
    LITHIUM_STORAGE_DIRECTION_DISCHARGE  = 1,
    LITHIUM_STORAGE_DIRECTION_CHARGE     = 2,
} lithium_storage_direction_t;

typedef struct
{
    uint16_t current_ma;
    uint16_t effective_voltage_mv;
    uint16_t pack_voltage_ceiling_mv;
    uint8_t  pwm_mode;
} charger_output_request_t;

typedef struct
{
    float    displayed_energy_wh;
    uint32_t balance_power_adjustment_uw;
    float    capacity_remainder_ma_seconds;
    uint16_t balance_capacity_mah;
    float    balance_capacity_remainder_ma_seconds;
} charger_session_totals_t;

typedef enum
{
    DC_POWER_CONSTANT_CURRENT = 0,
    DC_POWER_CONSTANT_VOLTAGE = 1,
    DC_POWER_REGULATION_2     = 2,
} dc_power_regulation_mode_t;

typedef enum
{
    DC_POWER_REGULATED,
    DC_POWER_SMOKE_STOPPER,
} dc_power_mode_t;

enum
{
    SMOKE_STOPPER_MIN_CURRENT_MA = 100,
    SMOKE_STOPPER_MAX_CURRENT_MA = 10000,
    SMOKE_STOPPER_PASSTHRU_MV    = UINT16_MAX,
};

extern const uint16_t nominal_cell_voltage_mv[BATTERY_CHEMISTRY_COUNT];

extern charger_output_request_t   charger_output_request;
extern charger_session_totals_t   charger_session_totals;
extern dc_power_regulation_mode_t dc_power_regulation_mode;
extern volatile dc_power_mode_t   dc_power_session_mode;
extern uint16_t                   smoke_stopper_current_limit_ma;
extern uint16_t                   smoke_stopper_output_voltage_mv;

extern charger_runtime_measurements_t    charger_runtime_state;
extern volatile charger_input_status_t   charger_input_state;
extern volatile charger_control_status_t charger_control_state;
extern volatile uint8_t                  input_transition_state;
extern int32_t                           usb_pd_contract_power_mw;

enum
{
    NICKEL_CYCLE_HISTORY_LENGTH = 5
};

typedef struct
{
    uint16_t charge_capacity_mah[NICKEL_CYCLE_HISTORY_LENGTH];
    uint16_t discharge_capacity_mah[NICKEL_CYCLE_HISTORY_LENGTH];
    uint32_t charge_seconds[NICKEL_CYCLE_HISTORY_LENGTH];
    uint32_t discharge_seconds[NICKEL_CYCLE_HISTORY_LENGTH];
} nickel_cycle_history_t;

extern nickel_cycle_history_t nickel_cycle_history;

/* Stock session flags also updated by the Charge Settings Start/Back actions. */
extern uint8_t dashboard_confirm_press_count;
extern uint8_t lithium_storage_direction;
extern uint8_t lithium_storage_timer_started;
#define STOCK_DASHBOARD_CONFIRM_PRESS_COUNT dashboard_confirm_press_count
#define STOCK_LITHIUM_STORAGE_TIMER_STARTED lithium_storage_timer_started

/* Stock limits produced by the power-budget clamp and used by the DC Power editors. */
extern uint32_t dc_power_output_current_limit_ma;
#define STOCK_DC_OUTPUT_CURRENT_LIMIT_MA dc_power_output_current_limit_ma

void                 service_charger_systick(void);
void                 process_adc1_scan_and_update_measurements(void);
bool                 is_battery_discharge_task_selected(void);
bool                 is_dc_power_mode(void);
bool                 charger_output_is_power_limited(void);
bool                 charger_output_is_thermally_derated(void);
bool                 is_nickel_chemistry_selected(void);
bool                 is_nickel_cycle_task_selected(void);
bool                 is_nickel_repeak_task_selected(void);
uint8_t              stop_charger_output_and_clear_mode(void);
bool                 charger_fault_is_active(void);
bool                 charger_boot_output_probe_allowed(void);
charger_fault_code_t charger_fatal_fault(void);
bool                 charger_outputs_are_idle(void);
void                 clear_session_measurements_on_fault(void);
void                 adjust_task_power_limit(charger_runtime_measurements_t* runtime);
bool                 try_start_battery_task(volatile uint8_t*               fault_code,
                                            charger_runtime_measurements_t* runtime,
                                            primary_settings_record_t*      settings,
                                            bool                            require_detected_cells);
uint8_t              battery_task_detected_series_cells(void);
struct _lv_obj_t;
void try_start_battery_meter_resistance_test(struct _lv_obj_t* parent, bool report_missing_pack);
void reset_battery_task_cycle_history(void);
void clamp_dc_power_settings_to_input_budget(void);
bool request_dc_power_start(bool show_result_on_screen, dc_power_mode_t mode);

void estimate_lithium_charge_percentage(charger_runtime_measurements_t*  runtime,
                                        const primary_settings_record_t* settings);
void accumulate_session_time_and_capacity(charger_runtime_measurements_t*  runtime,
                                          const primary_settings_record_t* settings);
void load_battery_task_voltage_target(primary_settings_record_t* settings,
                                      int                        use_default_voltage,
                                      int                        direction_override,
                                      int                        override_direction);

#endif /* B6NEO_CHARGE_MGNT_H */
