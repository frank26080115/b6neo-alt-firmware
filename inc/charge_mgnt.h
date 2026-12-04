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
    CHARGER_OUTPUT_IDLE = 0,
    CHARGER_OUTPUT_CHARGE = 1,
    CHARGER_OUTPUT_DISCHARGE = 2,
    CHARGER_OUTPUT_DC_POWER = 3,
    CHARGER_OUTPUT_RESISTANCE_TEST = 5,
} charger_output_mode_t;

/* Terminal values in the stock task-status byte. */
typedef enum
{
    CHARGER_TASK_STATUS_IDLE = 0,
    CHARGER_TASK_STATUS_COMPLETE = 0xAA,
    CHARGER_TASK_STATUS_STOPPED = 0xFE,
} charger_task_status_t;

/* Fault IDs also select stock messages for the display. */
typedef enum
{
    CHARGER_FAULT_NONE = 0,
    CHARGER_FAULT_DC_INPUT_TOO_LOW = 1,
    CHARGER_FAULT_DC_INPUT_TOO_HIGH = 2,
    CHARGER_FAULT_CONNECTION_BREAK = 3,
    CHARGER_FAULT_CAPACITY_LIMIT = 6,
    CHARGER_FAULT_TIME_LIMIT = 7,
    CHARGER_FAULT_INTERNAL_OVERTEMPERATURE = 8,
    CHARGER_FAULT_OUTPUT_OVERLOAD = 10,
    CHARGER_FAULT_MINIMUM_INPUT_VOLTAGE = 0x17,
    CHARGER_FAULT_MAXIMUM_INPUT_VOLTAGE = 0x18,
} charger_fault_code_t;

/* Shared numeric latch for LCD power handling and automatic monitor entry. */
typedef enum
{
    INPUT_TRANSITION_UNOBSERVED = 0,
    INPUT_TRANSITION_MAIN_SUPPLY_PRESENT = 1,
    INPUT_TRANSITION_REQUEST_BALANCE_MONITOR = 2,
    INPUT_TRANSITION_BALANCE_MONITOR_ACTIVE = 3,
    INPUT_TRANSITION_ENTERING_BALANCE_MONITOR = 0xFF,
} input_transition_state_t;

/* Identified prefix of the stock charger runtime at 0x200033E4. */
typedef struct
{
    uint8_t task_state;
    uint8_t task_status;
    uint8_t detected_series_cells;
    uint8_t unknown_03;
    uint8_t output_mode;
    uint8_t unknown_05[3];
    battery_cell_readings_t cells;
    uint16_t output_voltage_mv;
    uint8_t balance_mode;
    uint8_t balance_cell_mask;
    uint16_t charge_current_ma;
    uint16_t discharge_current_ma;
    uint8_t unknown_38[2];
    uint16_t displayed_output_current_ma;
    uint32_t housekeeping_seconds;
    uint32_t elapsed_seconds;
    uint16_t charge_capacity_mah;
    uint16_t discharge_capacity_mah;
    uint16_t displayed_capacity_mah;
    uint8_t balance_connected;
    uint8_t balance_connected_at_start;
    uint16_t cell_voltage_sum_mv;
    uint16_t displayed_pack_voltage_mv;
    uint16_t terminal_pack_voltage_mv;
    uint8_t estimated_charge_percent;
    uint8_t terminal_charge_percent;
    uint8_t unknown_54[4];
    uint32_t temperature_power_derating_mw;
    uint8_t unknown_5c[0x8C - 0x5C];
    uint8_t nickel_cell_count_estimate;
    uint8_t unknown_8d[3];
    uint8_t completed_nickel_cycles;
    uint8_t unknown_91;
    uint16_t nickel_rest_elapsed_seconds;
    uint8_t unknown_94[2];
    uint16_t pack_resistance_mohm;
    uint16_t cell_resistance_mohm[B6NEO_MAX_BALANCE_CELLS];
    uint8_t balance_pwm_threshold_percent;
    uint8_t balance_temperature_penalty;
    uint8_t unknown_a6;
    uint8_t voltage_calibration_mode; /* voltage_calibration_mode_t stored as a byte. */
} charger_runtime_measurements_t;

/* Stock input status at 0x200035C8. Startup links the tone and temperature
 * fields to the corresponding fields in the charger control record. */
typedef struct
{
    uint8_t fault_code;
    uint8_t unknown_01[3];
    volatile void *control_field_04;
    uint16_t input_voltage_mv;
    uint16_t unknown_0a;
    uint16_t tone_ticks_remaining;
    uint16_t tone_compare;
    volatile uint16_t *temperature_tenths;
    volatile uint16_t *control_field_0e;
} charger_input_status_t;

/* Stock control record at 0x2000348C. Its fault latch is separate from the
 * input fault at 0x200035C8. The voltage and power limit are linked at boot. */
typedef struct
{
    uint8_t fault_code;
    uint8_t unknown_01[3];
    uint8_t unknown_04[4];
    const volatile uint16_t *input_voltage_mv;
    uint16_t temperature_tenths;
    uint16_t unknown_0e; /* Compared with the configured temperature cutoff in a nickel cycle. */
    uint8_t unknown_10[4];
    uint32_t *input_power_limit_w;
} charger_control_status_t;

extern charger_runtime_measurements_t *const stock_charger_runtime;
extern volatile charger_input_status_t *const stock_charger_input_status;
extern volatile charger_control_status_t *const stock_charger_control;
extern volatile uint8_t input_transition_state;
extern int32_t usb_pd_contract_power_mw;

enum { NICKEL_CYCLE_HISTORY_LENGTH = 5 };

typedef struct
{
    uint16_t charge_capacity_mah[NICKEL_CYCLE_HISTORY_LENGTH];
    uint16_t discharge_capacity_mah[NICKEL_CYCLE_HISTORY_LENGTH];
    uint32_t charge_seconds[NICKEL_CYCLE_HISTORY_LENGTH];
    uint32_t discharge_seconds[NICKEL_CYCLE_HISTORY_LENGTH];
} nickel_cycle_history_t;

extern nickel_cycle_history_t *const stock_nickel_cycle_history;

/* Stock session flags also updated by the Charge Settings Start/Back actions. */
#define STOCK_DASHBOARD_CONFIRM_PRESS_COUNT (*(uint8_t *)(uintptr_t)0x20002B44u)
#define STOCK_LITHIUM_STORAGE_TIMER_STARTED (*(uint8_t *)(uintptr_t)0x200000B1u)

/* Stock limits produced by the power-budget clamp and used by the DC Power editors. */
#define STOCK_DC_OUTPUT_VOLTAGE_LIMIT_MV (*(uint32_t *)(uintptr_t)0x20002CDCu)
#define STOCK_DC_OUTPUT_CURRENT_LIMIT_MA (*(uint32_t *)(uintptr_t)0x20002CD8u)

void service_charger_systick(void);
void process_adc1_scan_and_update_measurements(void);
bool is_battery_discharge_task_selected(void);
bool is_dc_power_mode(void);
bool is_nickel_chemistry_selected(void);
bool is_nickel_cycle_task_selected(void);
bool is_nickel_repeak_task_selected(void);
uint8_t stop_charger_output_and_clear_mode(void);
void clear_session_measurements_on_fault(void);
void adjust_task_power_limit(charger_runtime_measurements_t *runtime);
bool try_start_battery_task(volatile uint8_t *fault_code, charger_runtime_measurements_t *runtime,
                            primary_settings_record_t *settings);
void try_start_battery_meter_resistance_test(int show_fault_dialog);
void reset_battery_task_cycle_history(void);
void clamp_dc_power_settings_to_input_budget(void);

void estimate_lithium_charge_percentage(int runtime_address, int settings_address);

#endif /* B6NEO_CHARGE_MGNT_H */
