/* Charger and power-supply control. Own the operating state machines, closed-loop voltage and current control, cell
 * balancing, and internal-resistance measurements. Consume calibrated readings and validated settings, and request duty
 * and enable changes through the hardware layer. Route stop conditions and faults through the output shutdown path.
 * Plan Smoke Stopper as a power-supply mode that shuts off immediately at the current limit. Expose state,
 * measurements, and faults for display and diagnostics. */

#include "charge_mgnt.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "b6neo_common.h"
#include "b6neo_config.h"
#include "b6neo_consts.h"
#include "b6neo_hardware.h"
#include "calibration.h"
#include "init.h"
#include "main.h"
#include "middle/adc.h"
#include "middle/board_outputs.h"
#include "middle/pwm.h"
#include "misc_io.h"
#include "misc_utils.h"
#include "nvm_config.h"
#include "screens.h"
#include "usb_pd.h"
#include "ui_handle.h"

enum
{
    BOOT_OUTPUT_TEST_START_BELOW_MV         = 100,
    BOOT_OUTPUT_TEST_TARGET_MV              = 300,
    BOOT_OUTPUT_TEST_PASS_ABOVE_MV          = 200,
    BOOT_OUTPUT_TEST_OVERVOLTAGE_MV         = 400,
    BOOT_OUTPUT_TEST_CURRENT_LIMIT_MA       = 500,
    BOOT_OUTPUT_TEST_RAMP_MS                = 100,
    BOOT_OUTPUT_TEST_HOLD_MS                = 300,
    BOOT_OUTPUT_LEAK_CHECK_DELAY_MS         = 500,
    BOOT_OUTPUT_LEAK_BELOW_INPUT_MV         = 2000,
    BOOT_OUTPUT_LEAK_ABOVE_INPUT_MV         = 500,
    INPUT_POWER_RESERVE_MW                  = 2000,
    DC_INPUT_CURRENT_LIMIT_MA               = 12000,
    DC_POWER_BUDGET_CEILING_MW              = 200000,
    USB_PD_POWER_BUDGET_CEILING_MW          = 100000,
    SMOKE_STOPPER_BACKFEED_MARGIN_MV        = 1000,
    DC_BUCK_MIN_COMPARE_TICKS               = 30,
    DC_OUTPUT_RAMP_MS                       = 200,
    DISCHARGE_KILL_PACK_PRESENT_MINIMUM_MV  = 300,
    INPUT_PROTECTION_MAX_MV                 = 30000,
    INPUT_PROTECTION_STEP_MV                = 4000,
    DC_INPUT_OVERVOLTAGE_SCANS              = 20,
    OUTPUT_PROTECTION_MAX_MV                = 28500,
    DC_OUTPUT_PROTECTION_MAX_MV             = 34000,
    DC_OUTPUT_OVERVOLTAGE_SCANS             = 10,
    NICKEL_VOLTAGE_COLLAPSE_SCANS           = 10,
    INTERNAL_OVERTEMPERATURE_LIMIT_TENTHS_C = 900,
    INTERNAL_OVERTEMPERATURE_SAMPLE_LIMIT   = 40,
    THERMISTOR_MAX_VALID_ADC_COUNT          = 4090,
    BALANCE_DISCHARGE_ADJUSTMENT_LIMIT      = 40,
    BALANCE_DISCHARGE_BOOST_LIMIT           = 56,
    BALANCE_CHARGE_UTILIZATION_LIMIT        = 44,
    BALANCE_THERMAL_PENALTY_LIMIT           = 44,
    BALANCE_THERMAL_START_TENTHS            = 600,
    BALANCE_MIN_PWM_THRESHOLD               = 10,
    BALANCE_MAX_PWM_THRESHOLD               = 90,
    BALANCE_MODE_OFF                        = 0,
    BALANCE_MODE_EQUALIZE                   = 1,
    BALANCE_MODE_ABOVE_TARGET               = 2,
    BALANCE_MODE_OFF_4                      = 4,
    BALANCE_MODE_SCAN_CELL                  = 5,
};

typedef enum
{
    BOOT_OUTPUT_TEST_PENDING,
    BOOT_OUTPUT_TEST_RUNNING,
    BOOT_OUTPUT_TEST_DONE,
    BOOT_OUTPUT_TEST_FAILED,
    BOOT_OUTPUT_TEST_OVERVOLTAGE,
    BOOT_OUTPUT_LEAK_CHECK_WAITING,
    BOOT_OUTPUT_CHECKS_COMPLETE,
    BOOT_OUTPUT_NEAR_INPUT,
} boot_output_test_state_t;

/* These values are shared by feedback control, the PWM driver and dashboard. */
charger_output_request_t   charger_output_request;   /* Stock 0x2000001A-0x20000020. */
charger_session_totals_t   charger_session_totals;   /* Stock 0x20000034-0x20000044 and 0x200000CC. */
dc_power_regulation_mode_t dc_power_regulation_mode; /* Stock 0x2000012E. */
volatile dc_power_mode_t   dc_power_session_mode;
uint16_t                   smoke_stopper_current_limit_ma  = 1000;
uint16_t                   smoke_stopper_output_voltage_mv = SMOKE_STOPPER_PASSTHRU_MV;

typedef enum
{
    BATTERY_CUTOFF_PENDING              = 0,
    BATTERY_CUTOFF_REACHED              = 1,
    BATTERY_CUTOFF_WAIT_FOR_CELL_SPREAD = 2,
} battery_cutoff_result_t;

typedef enum
{
    LITHIUM_SEQUENCE_SELECT = 0,
    LITHIUM_SEQUENCE_INITIAL_CHARGE,
    LITHIUM_SEQUENCE_WAIT_BEFORE_DISCHARGE,
    LITHIUM_SEQUENCE_DISCHARGE,
    LITHIUM_SEQUENCE_WAIT_BEFORE_FINAL_CHARGE,
    LITHIUM_SEQUENCE_FINAL_CHARGE,
} lithium_sequence_state_t;

typedef enum
{
    DC_OUTPUT_START          = 0,
    DC_OUTPUT_WAIT_FOR_RELAY = 1,
    DC_OUTPUT_REGULATE       = 2,
    DC_OUTPUT_RAMP           = 3,
} dc_output_start_state_t;

typedef enum
{
    OUTPUT_FEEDBACK_CURRENT_CONTROL      = 0,
    OUTPUT_FEEDBACK_VOLTAGE_LIMIT        = 1,
    OUTPUT_FEEDBACK_RECOVERY_PROBE       = 2,
    OUTPUT_FEEDBACK_WAIT_FOR_CELL_SPREAD = 5,
} output_feedback_phase_t;

typedef enum
{
    RESISTANCE_TEST_INITIALIZE = 0,
    RESISTANCE_TEST_SAMPLE_UNLOADED,
    RESISTANCE_TEST_RAMP_DISCHARGE,
    RESISTANCE_TEST_SAMPLE_LOADED,
    RESISTANCE_TEST_COMPUTE,
} resistance_test_phase_t;

typedef struct
{
    resistance_test_phase_t phase;
    uint32_t                phase_started_ms;
    uint16_t                starting_output_mv;
    uint16_t                unloaded_pack_mv;
    uint16_t                loaded_pack_mv;
    uint16_t                loaded_current_ma;
    uint16_t                unloaded_cell_mv[B6NEO_MAX_BALANCE_CELLS];
    uint16_t                loaded_cell_mv[B6NEO_MAX_BALANCE_CELLS];
    uint32_t                cell_voltage_sum_mv[B6NEO_MAX_BALANCE_CELLS];
    uint32_t                pack_voltage_sum_mv;
    uint32_t                current_sum_ma;
    uint8_t                 sample_count;
    uint8_t                 low_current_retry;
    uint8_t                 loaded_phase_started;
} resistance_test_t;

/* The original phase and accumulators are at 0x2000020A-0x20000222.
 * The per-cell arrays start at 0x20003F08. */
static resistance_test_t resistance_test;

typedef struct
{
    uint16_t buck_compare;
    uint16_t boost_compare;
    uint8_t  pwm_seeded;
    uint8_t  threshold_sample_count;
    uint8_t  balance_mismatch_count;
    uint8_t  substate;
} holding_voltage_control_t;

static holding_voltage_control_t holding_voltage_control;       /* Stock 0x200000A5, B2-B6, E7-E8. */
static uint8_t                   previous_battery_task_state;   /* Stock 0x20000046. */
static uint16_t                  battery_task_interval_ms = 20; /* Stock 0x20000048. */
static uint32_t                  balance_power_sum_uw;          /* Stock 0x200000AC. */

typedef struct
{
    uint16_t raw_charge_ma;
    uint16_t raw_discharge_ma;
    uint16_t charge_sample_count;
    uint32_t charge_sample_sum_ma;
    uint8_t  overcurrent_sample_count;
} output_current_filter_t;

typedef struct
{
    uint8_t pack_voltage_out_of_range;
    uint8_t pack_voltage_or_disconnect;
    uint8_t detected_balance_count_mismatch;
    uint8_t configured_cell_count_change;
    uint8_t balance_sum_vs_output;
    uint8_t cell_voltage_spread;
    uint8_t unexpected_balance_tap;
    uint8_t nickel_cell_voltage_range;
} task_fault_samples_t;

typedef struct
{
    uint16_t adc_count;
    uint16_t voltage_mv;
    uint8_t  overvoltage_samples;
} fast_output_voltage_guard_t;

typedef struct
{
    uint16_t minimum_output_mv;
    uint8_t  pwm_mode_switch_samples[2];
    uint8_t  regulation_switch_samples;
    uint8_t  overvoltage_or_reverse_current_samples;
    uint8_t  voltage_collapse_samples;
    uint8_t  overcurrent_and_power_samples;
} dc_power_feedback_t;

typedef struct
{
    uint8_t  recheck_voltage_after_probe;
    uint8_t  pack_overvoltage_samples;
    uint8_t  cell_overvoltage_samples;
    uint32_t low_current_started_s;
    uint8_t  low_current_timing;
    uint8_t  idle_current_samples;
    uint8_t  current_above_limit_samples;
    uint8_t  above_target_cell_samples;
    uint8_t  above_target_pack_samples;
    uint8_t  at_output_limit_samples;
    uint8_t  current_request_ramp_samples;
} lithium_regulation_t;

typedef struct
{
    uint8_t peak_sample_index;
    uint8_t high_cell_voltage_samples;
    uint8_t postcharge_limit_seeded;
    uint8_t voltage_rise_samples;
    uint8_t current_request_ramp_samples;
    uint8_t postcharge_voltage_rise_samples;
} nickel_regulation_t;

typedef struct
{
    uint8_t  pack_overvoltage_samples;
    uint32_t low_current_started_s;
    uint8_t  low_current_timing;
    uint8_t  at_output_limit_samples;
    uint8_t  current_above_limit_samples;
    uint8_t  above_target_pack_samples;
    uint8_t  current_request_ramp_samples;
} lead_acid_regulation_t;

static output_current_filter_t     output_current_filter;
static task_fault_samples_t        task_fault_samples;
static fast_output_voltage_guard_t fast_output_voltage_guard;
static dc_power_feedback_t         dc_power_feedback;
static lithium_regulation_t        lithium_regulation;             /* Stock 0x200000D7-0x200000E6. */
static nickel_regulation_t         nickel_regulation;              /* Stock 0x20000104-0x2000010F. */
static lead_acid_regulation_t      lead_acid_regulation;           /* Stock 0x20000118-0x20000124. */
static uint8_t                     discharge_cutoff_sample_count;  /* Stock 0x200000F0. */
static uint8_t                     reverse_polarity_sample_count;  /* Stock 0x2000004C. */
static uint8_t                     low_current_probe_sample_count; /* Stock 0x200000D6. */
/* The stock rise probe saves only the low byte of the output reading. */
static uint16_t                 voltage_rise_baseline_mv;
static uint32_t                 charge_current_limit_ma;                  /* Stock 0x200000A8. */
static lithium_sequence_state_t lithium_sequence_state;                   /* Stock 0x200000C0. */
static uint8_t                  lvgl_tick_divider;                        /* Stock 0x200000A2. */
static uint8_t                  dc_pwm_compare_limit_samples[2];          /* Stock 0x2000004A-0x2000004B. */
uint8_t                         lithium_storage_direction;                /* Stock 0x200000B0. */
uint8_t                         lithium_storage_timer_started;            /* Stock 0x200000B1. */
uint8_t                         dashboard_confirm_press_count    = 1;     /* Stock 0x20002B44. */
uint32_t                        dc_power_output_current_limit_ma = 10000; /* Stock 0x20002CD8. */

/* Stock fault snapshots group a type tag with the reading and limit. */
typedef struct
{
    uint16_t kind;
    uint16_t reading;
    uint16_t limit;
} charger_fault_snapshot_t;

enum
{
    FAULT_SNAPSHOT_NONE                    = 0,
    FAULT_SNAPSHOT_FAST_OUTPUT_OVERVOLTAGE = 2,
    FAULT_SNAPSHOT_OUTPUT_CURRENT_03       = 3,
    FAULT_SNAPSHOT_OUTPUT_CURRENT_04       = 4,
    FAULT_SNAPSHOT_SCAN_OUTPUT_OVERVOLTAGE = 5,
};

/* The controller carries its current error and the two preceding samples. */
static incremental_pid_state_t dc_power_pid = {
    .increment_limit   = 5,
    .proportional_gain = 30,
    .integral_gain     = 15,
    .derivative_gain   = 10,
}; /* Stock 0x20000130. */

/* Stock ROM 0x0804031E. Scan each curve in order for its first match. */
static const uint16_t lithium_voltage_curve_mv[BATTERY_CHEMISTRY_LIHV + 1][101] = {
    [BATTERY_CHEMISTRY_LIPO] =
        {
            3090, 3100, 3200, 3290, 3380, 3460, 3510, 3560, 3610, 3650, 3695, 3700, 3705, 3710, 3720, 3730, 3735,
            3740, 3745, 3750, 3755, 3760, 3764, 3768, 3770, 3774, 3776, 3778, 3780, 3780, 3782, 3784, 3786, 3788,
            3790, 3792, 3794, 3796, 3798, 3800, 3804, 3806, 3808, 3810, 3814, 3818, 3820, 3825, 3830, 3835, 3840,
            3844, 3848, 3850, 3855, 3860, 3865, 3870, 3875, 3880, 3885, 3890, 3895, 3900, 3905, 3910, 3920, 3924,
            3928, 3930, 3935, 3940, 3950, 3955, 3960, 3965, 3970, 3980, 3985, 3990, 4000, 4005, 4010, 4020, 4030,
            4040, 4050, 4055, 4060, 4070, 4080, 4100, 4110, 4120, 4140, 4150, 4160, 4170, 4190, 4195, 4200,
        },
    [BATTERY_CHEMISTRY_LI_ION] =
        {
            3100, 3110, 3200, 3290, 3380, 3460, 3500, 3560, 3610, 3650, 3691, 3700, 3710, 3715, 3720, 3730, 3735,
            3740, 3745, 3750, 3754, 3758, 3760, 3764, 3768, 3770, 3772, 3774, 3760, 3780, 3782, 3784, 3786, 3790,
            3790, 3792, 3794, 3796, 3798, 3800, 3804, 3808, 3810, 3814, 3818, 3820, 3824, 3828, 3830, 3834, 3838,
            3840, 3845, 3850, 3855, 3860, 3865, 3870, 3875, 3880, 3880, 3885, 3890, 3895, 3900, 3905, 3910, 3915,
            3920, 3925, 3930, 3935, 3940, 3950, 3954, 3958, 3960, 3965, 3970, 3975, 3980, 3990, 4000, 4005, 4010,
            4020, 4030, 4035, 4040, 4045, 4050, 4060, 4070, 4075, 4080, 4085, 4090, 4094, 4096, 4098, 4100,
        },
    [BATTERY_CHEMISTRY_LIFE] =
        {
            2230, 2440, 2460, 2680, 2900, 3120, 3140, 3160, 3180, 3200, 3220, 3220, 3222, 3224, 3226, 3228, 3228,
            3228, 3230, 3232, 3234, 3236, 3238, 3240, 3242, 3244, 3246, 3248, 3250, 3250, 3250, 3252, 3254, 3256,
            3258, 3260, 3261, 3262, 3263, 3264, 3265, 3266, 3267, 3268, 3269, 3270, 3270, 3270, 3270, 3271, 3272,
            3273, 3274, 3275, 3276, 3277, 3278, 3279, 3280, 3280, 3281, 3282, 3283, 3284, 3285, 3286, 3287, 3288,
            3289, 3290, 3290, 3290, 3290, 3290, 3290, 3290, 3290, 3290, 3300, 3300, 3302, 3304, 3306, 3308, 3310,
            3312, 3314, 3316, 3318, 3310, 3320, 3350, 3380, 3410, 3440, 3470, 3500, 3530, 3560, 3590, 3600,
        },
    [BATTERY_CHEMISTRY_LIHV] =
        {
            3100, 3110, 3200, 3290, 3380, 3470, 3510, 3560, 3600, 3650, 3700, 3705, 3710, 3715, 3720, 3730, 3735,
            3740, 3750, 3755, 3760, 3764, 3768, 3770, 3775, 3780, 3784, 3788, 3790, 3790, 3790, 3795, 3800, 3800,
            3800, 3805, 3810, 3810, 3810, 3815, 3820, 3820, 3820, 3825, 3830, 3835, 3840, 3845, 3850, 3855, 3860,
            3865, 3870, 3875, 3880, 3885, 3890, 3895, 3900, 3905, 3910, 3920, 3925, 3930, 3935, 3940, 3945, 3950,
            3955, 3960, 3965, 3970, 3980, 3985, 3990, 3995, 4000, 4010, 4015, 4020, 4030, 4040, 4050, 4060, 4070,
            4075, 4080, 4090, 4100, 4110, 4120, 4140, 4170, 4200, 4210, 4240, 4270, 4290, 4320, 4340, 4350,
        },
};

/* Stock ROM 0x08058180, in battery_chemistry_t order. */
const uint16_t nominal_cell_voltage_mv[] = {3700, 3600, 3300, 3800, 1200, 1200, 2400};

/* Stock ROM 0x08040646 and 0x0804064E, in lithium chemistry order. */
static const uint16_t lithium_minimum_cell_mv[] = {2600, 2400, 1800, 2700};
static const uint16_t lithium_maximum_cell_mv[] = {4270, 4200, 3700, 4400};

/* Minimum cell voltage for normal equalization, indexed by chemistry. */
static const uint16_t balance_minimum_cell_mv[] = {
    4000,
    4000,
    3500,
    4000,
    4000,
    4000,
    4000,
}; /* Stock ROM 0x080406FC. */
static uint8_t balance_pwm_phase;           /* Stock 0x200000D4. */
static uint8_t balance_scan_step;           /* Stock 0x200000D5. */
static uint8_t balance_requested_cell_mask; /* Stock 0x200000D0. */
static uint8_t balance_output_cell_mask;    /* Stock 0x200000A4. */

static uint8_t                           balance_timer_tick_count;           /* Stock 0x200000A1. */
static uint8_t                           skip_balance_cell_scan;             /* Stock 0x20000014. */
static uint8_t                           input_overvoltage_scan_count;       /* Stock 0x20000081. */
static uint8_t                           output_overvoltage_scan_count;      /* Stock 0x20000082. */
static uint8_t                           nickel_voltage_collapse_scan_count; /* Stock 0x20000083. */
static uint16_t                          nickel_pre_cycle_output_voltage_mv; /* Stock 0x20000084. */
static charger_fault_snapshot_t          fault_snapshot;                     /* Stock 0x20000068/6A/6C. */
static uint8_t                           overtemperature_sample_count;       /* Stock 0x20000182. */
static volatile bool                     temperature_sensor_fault_latched;
static volatile boot_output_test_state_t boot_output_test_state;
static uint32_t                          boot_output_test_started_ms;
static uint16_t                          boot_output_test_compare;
static output_feedback_phase_t           charge_feedback_phase;   /* Stock 0x20000021. */
static volatile uint32_t                 charger_power_budget_mw; /* Stock 0x20000028. */
static volatile uint16_t                 active_pd_contract_current_ma;
static volatile uint16_t                 active_pd_contract_voltage_mv;
static uint32_t                          power_limited_discharge_current_ma; /* Stock 0x200000BC. */
static uint32_t                          balance_discharge_duty_boost;       /* Stock 0x200000C4. */
static int32_t                           balance_discharge_threshold_trim;   /* Stock 0x200000B8. */
static uint16_t balance_discharge_current_offset_ma; /* Stock 0x200000CA, wraps as a halfword. */
static uint16_t balance_compensated_current_ma;      /* Stock 0x200000C8. */
static uint16_t balance_charge_current_utilization;  /* Stock 0x200000D2. */

int32_t          usb_pd_contract_power_mw; /* Stock 0x2000017C. */
volatile uint8_t input_transition_state;   /* Stock 0x20002B45. */

charger_runtime_measurements_t charger_runtime_state = {0}; /* Stock 0x200033E4. */
/* Bind the sense records before any ADC or timer interrupts can run. */
volatile charger_input_status_t   charger_input_state;   /* Stock 0x200035C8. */
volatile charger_control_status_t charger_control_state; /* Stock 0x2000348C. */

_Static_assert(offsetof(nickel_cycle_history_t, discharge_capacity_mah) == 0x0A,
               "Stock cycle discharge capacity offset");
_Static_assert(offsetof(nickel_cycle_history_t, charge_seconds) == 0x14, "Stock cycle charge time offset");
_Static_assert(offsetof(nickel_cycle_history_t, discharge_seconds) == 0x28, "Stock cycle discharge time offset");

nickel_cycle_history_t nickel_cycle_history = {0}; /* Stock 0x2000358C. */
typedef enum
{
    NICKEL_RECORDING_IDLE = 0,
    NICKEL_RECORDING_CHARGE,
    NICKEL_RECORDING_DISCHARGE,
} nickel_recording_phase_t;

static struct
{
    nickel_recording_phase_t phase;
    uint8_t                  charge_cycle;
    uint8_t                  discharge_cycle;
} nickel_cycle_recording; /* Stock 0x20000100-0x20000102. */

static uint16_t qualified_cell_mv[B6NEO_MAX_BALANCE_CELLS]; /* Stock 0x200034AC. */

/* Millisecond timestamps and counters begin at zero in stock RAM. */
static uint32_t discharge_relay_enabled_ms; /* Stock 0x200000F4. */
static uint32_t low_current_started_ms;     /* Stock 0x20000108. */
static uint32_t dc_output_relay_enabled_ms; /* Stock 0x20000154. */
static uint32_t dc_output_ramp_started_ms;
static uint32_t lithium_storage_started_ms;         /* Stock 0x200000F8. */
static uint32_t lithium_mode_6_settling_started_ms; /* Stock 0x200000FC. */
static uint32_t nickel_repeak_relay_enabled_ms;     /* Stock 0x20000110. */
static uint32_t nickel_cycle_relay_enabled_ms;      /* Stock 0x20000114. */
static uint32_t lead_acid_relay_enabled_ms;         /* Stock 0x20000128. */
static uint32_t last_battery_task_service_ms;       /* Stock 0x20000060. */
static uint32_t last_dc_output_service_ms;          /* Stock 0x20000160. */
static uint32_t last_pack_measurement_ms;           /* Stock 0x20000054. */
static uint32_t lithium_charge_relay_enabled_ms;    /* Stock 0x200000EC. */
static uint32_t last_power_service_ms;              /* Stock 0x2000009C. */
static uint16_t balance_connection_mismatch_ticks = 0;

// -----------------------------------------------------------------------------
// Function Prototypes
// -----------------------------------------------------------------------------

extern void calibrate_output_current_and_dispatch_feedback(void);
extern void dispatch_charger_systick_services(void);
extern void service_power_and_protection_100ms(void);
extern void service_battery_task_control(void);

static bool                 holding_voltage_stop_threshold_reached(charger_runtime_measurements_t*  runtime,
                                                                   const primary_settings_record_t* settings);
static bool                 step_internal_resistance_test(charger_runtime_measurements_t* runtime);
static charger_fault_code_t validate_standalone_resistance_test(void);
static bool                 service_discharge_and_stop_at_cutoff(charger_runtime_measurements_t*  runtime,
                                                                 const primary_settings_record_t* settings);
static bool                 update_discharge_current_request(charger_runtime_measurements_t*  runtime,
                                                             const primary_settings_record_t* settings);
static void                 start_battery_discharge_output(charger_runtime_measurements_t*  runtime,
                                                           const primary_settings_record_t* settings);
static void update_discharge_current_pwm(charger_runtime_measurements_t* runtime, int requested_ma, int measured_ma);
static void update_charge_current_pwm(charger_runtime_measurements_t* runtime,
                                      uint8_t*                        pwm_mode,
                                      int                             requested_ma,
                                      int                             measured_ma);
static void update_charge_pack_voltage_ceiling(charger_runtime_measurements_t*  runtime,
                                               const primary_settings_record_t* settings);
static battery_cutoff_result_t check_battery_voltage_cutoff(charger_runtime_measurements_t*  runtime,
                                                            const primary_settings_record_t* settings,
                                                            battery_condition_direction_t    direction);
static bool                    service_charge_current_recovery_probe(charger_runtime_measurements_t* runtime);
static bool detect_low_current_voltage_rise(charger_runtime_measurements_t* runtime, uint8_t* rise_sample_count);
static void update_dc_power_cc_cv(charger_runtime_measurements_t* runtime, const primary_settings_record_t* settings);
static void service_dc_power_output_5ms(charger_runtime_measurements_t* runtime, primary_settings_record_t* settings);
static void step_dc_power_output(charger_runtime_measurements_t* runtime, primary_settings_record_t* settings);
static charger_fault_code_t get_dc_power_start_fault(charger_runtime_measurements_t*  runtime,
                                                     const primary_settings_record_t* settings,
                                                     dc_power_mode_t                  mode);
static bool                 is_smoke_stopper_mode(void);
static bool                 is_zero_volt_discharge_kill(const primary_settings_record_t* settings);
static charger_fault_code_t smoke_stopper_input_fault(void);
static uint32_t             dc_output_ramp_value(uint32_t start, uint32_t target);
static uint16_t             clamp_dc_buck_compare(int32_t compare_ticks, uint16_t maximum_ticks);
static void                 update_dc_power_startup_feedback(charger_runtime_measurements_t*  runtime,
                                                             const primary_settings_record_t* settings);

static void apply_dc_power_feedback_to_pwm(charger_runtime_measurements_t* runtime, int target, int measured);
static void initialize_battery_output_feedback(charger_runtime_measurements_t*  runtime,
                                               const primary_settings_record_t* settings);
static bool update_lithium_charge_current_request(charger_runtime_measurements_t*  runtime,
                                                  const primary_settings_record_t* settings);
static bool should_check_charge_termination(charger_runtime_measurements_t*  runtime,
                                            const primary_settings_record_t* settings);
static bool update_nickel_charge_current_and_detect_peak(charger_runtime_measurements_t*  runtime,
                                                         const primary_settings_record_t* settings);
static void service_nickel_postcharge_current(charger_runtime_measurements_t* runtime);
static bool service_lead_acid_charge_regulation(charger_runtime_measurements_t*  runtime,
                                                const primary_settings_record_t* settings);

static void                 service_balance_discharge_pwm(void);
static void                 detect_balance_connector_cells(charger_runtime_measurements_t* runtime,
                                                           primary_settings_record_t*      settings);
static charger_fault_code_t check_balance_connection_during_task(charger_runtime_measurements_t* runtime,
                                                                 primary_settings_record_t*      settings);
static void                 update_power_and_protection_state(void);
static void                 check_session_capacity_and_time_limits(volatile charger_input_status_t*      input,
                                                                   const secondary_settings_record_t*    settings,
                                                                   const charger_runtime_measurements_t* runtime);
static void                 check_internal_overtemperature(volatile charger_input_status_t* input);
static void                 update_balance_discharge_duty(const volatile charger_control_status_t* control,
                                                          charger_runtime_measurements_t*          runtime,
                                                          const primary_settings_record_t*         settings);
static void                 update_charger_power_budget(void);
static bool                 can_continue_on_pd_fallback(uint16_t input_mv);
static bool                 task_uses_input_power(const charger_runtime_measurements_t* runtime);
static uint32_t             active_task_power_budget_mw(const charger_runtime_measurements_t* runtime);
static uint32_t available_output_power_mw(uint32_t budget_mw, const charger_runtime_measurements_t* runtime);
static uint32_t power_limited_output_value(uint32_t available_power_mw, uint16_t feedback_value);
static charger_fault_code_t check_battery_task_faults(const charger_runtime_measurements_t* runtime,
                                                      const primary_settings_record_t*      settings,
                                                      bool                                  startup_check);
static uint8_t              update_cell_voltage_extrema_and_sum(charger_runtime_measurements_t* runtime);
static float                calibrated_adc_voltage_mv(adc1_result_slot_t result_slot, unsigned calibration_index);
static void                 service_boot_output_short_test(uint16_t adc2_count);
static void                 service_boot_output_leak_check(void);
static void                 finish_boot_output_short_test(boot_output_test_state_t result);
static void                 update_boot_output_short_test(float measured_ma);
static float                decode_calibration_coefficient(unsigned coefficient_index);
static uint16_t             apply_terminal_voltage_correction(uint16_t voltage_mv);
static void                 service_pack_measurements_20ms(void);
static void                 check_reversed_output_polarity_before_start(void);
static void                 reset_session_elapsed_counters(void);
static void                 dispatch_output_feedback(void);
static void                 dispatch_lithium_task_mode(void);
static void                 dispatch_nickel_task_mode(void);
static void                 dispatch_lead_acid_task_mode(void);
static void                 start_lithium_storage_discharge(void);
static void                 start_nickel_charge_output(int reset_completed_cycles);

// -----------------------------------------------------------------------------
// Charger Service Loop
// -----------------------------------------------------------------------------

/* 0x08017A98 - Run the charger services in SysTick context. Also feed LVGL ticks and monitor the fast ADC2 voltage
 *
 * reading. */
void service_charger_systick(void)

{
    uint8_t  previous_overvoltage_count;
    uint16_t adc_value;
    unsigned overvoltage_limit_mv;

#if B6NEO_DEBUG
    service_hardware_output_test_deadline();
    service_hardware_bleed_test();
#endif
    /* Keep the UI and fault buzzer responsive if the power stage is inhibited. */
    lvgl_tick_divider = lvgl_tick_divider + 1;
    if (4 < lvgl_tick_divider)
    {
        lv_tick_inc(5);
        lvgl_tick_divider = 0;
    }
    if (!temperature_sensor_fault_latched && adc_scan_is_ready() &&
        (adc1_get_scaled_result(ADC1_RESULT_THERMISTOR) >> 4) > THERMISTOR_MAX_VALID_ADC_COUNT)
    {
        const uint32_t interrupt_mask = __get_PRIMASK();
        __disable_irq();
        temperature_sensor_fault_latched = true;
        stop_charger_output_and_clear_mode();
        stop_output_pwm_channels();
        __set_PRIMASK(interrupt_mask);
    }
    if (temperature_sensor_fault_latched)
    {
        charger_control_state.fault_code = CHARGER_FAULT_TEMPERATURE_SENSOR;
        service_buzzer();
        return;
    }
    /* Poll before output control. A simulated ADC2 value cannot satisfy the hardware deadline. */
    adc_value = adc2_get_output_voltage_raw_count();
    if (!service_adc2_watchdog())
    {
        stop_charger_output_and_clear_mode();
        charger_control_state.fault_code = CHARGER_FAULT_ADC2_TIMEOUT;
        service_buzzer();
        return;
    }
    if (!service_adc_scan_watchdog())
    {
        stop_charger_output_and_clear_mode();
        charger_control_state.fault_code = CHARGER_FAULT_ADC_ACQUISITION;
        service_buzzer();
        return;
    }

    if (boot_output_test_state == BOOT_OUTPUT_TEST_RUNNING)
    {
        service_boot_output_short_test(adc_value);
        return;
    }
    if (boot_output_test_state == BOOT_OUTPUT_LEAK_CHECK_WAITING)
    {
        service_boot_output_leak_check();
    }

    if (charger_fault_is_active())
    {
        stop_charger_output_and_clear_mode();
        clear_session_measurements_on_fault();
    }
    dispatch_charger_systick_services();
    if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE && !charger_fault_is_active())
    {
        charger_fault_code_t source_fault = CHARGER_FAULT_NONE;
        if (is_smoke_stopper_mode())
        {
            source_fault = smoke_stopper_input_fault();
        }
        else if (available_output_power_mw(active_task_power_budget_mw(&charger_runtime_state),
                                           &charger_runtime_state) == 0)
        {
            source_fault = CHARGER_FAULT_NO_AVAILABLE_POWER;
        }
        if (source_fault != CHARGER_FAULT_NONE)
        {
            /* An ADC interrupt may have stopped the task and latched a fault during the check. */
            const uint32_t interrupt_mask = __get_PRIMASK();
            __disable_irq();
            if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE && !charger_fault_is_active())
            {
                charger_control_state.fault_code = source_fault;
            }
            __set_PRIMASK(interrupt_mask);
        }
    }
    if (charger_fault_is_active())
    {
        stop_charger_output_and_clear_mode();
    }
    else
    {
        service_dc_power_output_5ms(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
        service_battery_task_control();
        if (charger_fault_is_active())
        {
            stop_charger_output_and_clear_mode();
        }
    }
    /* ADC2 channel 7 is the fast voltage reading used by this guard. */
    fast_output_voltage_guard.adc_count  = adc_value;
    const float sample_mv                = (float)((uint32_t)fast_output_voltage_guard.adc_count << 4) *
                                           decode_calibration_coefficient(ADC_CAL_OUTPUT_VOLTAGE_GAIN);
    fast_output_voltage_guard.voltage_mv = (uint16_t)(uint32_t)sample_mv;
    /* Use 28.5 V normally and 34 V during active DC Power operation. */
    overvoltage_limit_mv = 28500;
    if ((STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE) &&
        (charger_runtime_state.output_mode == CHARGER_OUTPUT_DC_POWER) && dc_power_session_mode == DC_POWER_REGULATED)
    {
        overvoltage_limit_mv = 34000;
    }
    if (overvoltage_limit_mv < fast_output_voltage_guard.voltage_mv)
    {
        previous_overvoltage_count                    = fast_output_voltage_guard.overvoltage_samples;
        fast_output_voltage_guard.overvoltage_samples = fast_output_voltage_guard.overvoltage_samples + 1;
        /* Trip on the 12th consecutive high reading, or on the first reading more than 1500 mV above the threshold. */
        if ((previous_overvoltage_count < 11) &&
            ((unsigned)fast_output_voltage_guard.voltage_mv <= overvoltage_limit_mv + 1500))
        {
            return;
        }
        stop_charger_output_and_clear_mode();
        charger_control_state.fault_code              = CHARGER_FAULT_OUTPUT_OVERLOAD;
        fast_output_voltage_guard.overvoltage_samples = 0;
        if (fault_snapshot.kind == FAULT_SNAPSHOT_NONE)
        {
            fault_snapshot.kind    = FAULT_SNAPSHOT_FAST_OUTPUT_OVERVOLTAGE;
            fault_snapshot.reading = fast_output_voltage_guard.voltage_mv;
            fault_snapshot.limit   = (short)overvoltage_limit_mv;
        }
    }
    else
    {
        fast_output_voltage_guard.overvoltage_samples = 0;
    }
    return;
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef* timer_handle)
{
    /* The 1 ms service timer steps the balance PWM once every ten callbacks. */
    if (timer_handle == &board_service_timer && board_application_ready != 0)
    {
#if B6NEO_DEBUG
        service_hardware_output_test_tick();
#endif
        set_charger_output_enable(OUTPUT_ENABLE_FREQUENCY_TICK);
        balance_timer_tick_count += 1;
        if (balance_timer_tick_count >= 10)
        {
            balance_timer_tick_count = 0;
#if B6NEO_DEBUG
            if (hardware_bleed_test_is_active())
            {
                return;
            }
#endif
            service_balance_discharge_pwm();
        }
    }
}

/* 0x080276B0 - Called once per SysTick. The helpers mix per-tick work with HAL-time gates and call counters. */
void dispatch_charger_systick_services(void)

{
    int balance_fault_code;

    /* Calls execute serially in interrupt context. HAL-tick gates are checked on entry. Counter gates
     *
     *
     * count actual calls. */
    service_pack_measurements_20ms();
    service_one_second_housekeeping();
    service_active_task_one_second_checks();
    service_buzzer();
    service_power_and_protection_100ms();
    if (!charger_fault_is_active() || calibration_workflow.step == CALIBRATION_STEP_FINISH)
    {
        service_calibration_5ms();
    }
    balance_fault_code = check_balance_connection_during_task(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
    if (balance_fault_code != 0)
    {
        charger_control_state.fault_code = (uint8_t)balance_fault_code;
    }
    return;
}

// -----------------------------------------------------------------------------
// Power and Battery Control
// -----------------------------------------------------------------------------

/* 0x080402DC - Run the input, protection and power-budget service every 100 HAL ticks. */
void service_power_and_protection_100ms(void)

{
    const int32_t elapsed_ms = elapsed_hal_ticks(last_power_service_ms);
    if (elapsed_ms >= 100)
    {
        update_power_and_protection_state();
        last_power_service_ms = HAL_GetTick();
    }
    return;
}

/* 0x0802C8C4 - After completion, restart PWM at a 200 mA request when voltage stays low. Start below target minus 20
 *
 * mV per cell. Stop above target minus 10 mV per cell. With a balance connector, compare the average of the
 *
 *
 * highest and lowest cell. */
void service_lithium_holding_voltage(uint8_t* holding_substate)

{
    uint8_t                               previous_sample_count;
    uint16_t                              voltage_mv;
    charger_runtime_measurements_t* const runtime = &charger_runtime_state;
    uint8_t                               pwm_mode;
    const primary_settings_record_t*      settings = &STOCK_PRIMARY_SETTINGS;
    bool                                  stop_threshold_reached;

    if (charger_runtime_state.balance_connected_at_start == charger_runtime_state.balance_connected)
    {
        holding_voltage_control.balance_mismatch_count = 0;
    }
    else
    {
        previous_sample_count                          = holding_voltage_control.balance_mismatch_count;
        holding_voltage_control.balance_mismatch_count = holding_voltage_control.balance_mismatch_count + 1;
        if (previous_sample_count >= 200)
        {
            holding_voltage_control.balance_mismatch_count = 0;
            disable_pb5_and_clear_output_pwm();
            runtime->task_state              = BATTERY_TASK_PHASE_STOPPED;
            charger_control_state.fault_code = CHARGER_FAULT_BALANCE_CONNECTION;
        }
    }
    if (*holding_substate == 0)
    {
        if (((runtime->balance_connected == 0) && ((int)(unsigned)runtime->displayed_pack_voltage_mv <
                                                   (int)((unsigned)settings->fields.task.configured_series_cells *
                                                         (settings->fields.task_cell_target_mv - 20)))) ||
            ((runtime->balance_connected == 1 &&
              ((int)(((unsigned)runtime->cells.max_mv + (unsigned)runtime->cells.min_mv) / 2) <
               (int)(settings->fields.task_cell_target_mv - 20)))))
        {
            previous_sample_count                          = holding_voltage_control.threshold_sample_count;
            holding_voltage_control.threshold_sample_count = holding_voltage_control.threshold_sample_count + 1;
            if (10 < previous_sample_count)
            {
                if (charger_runtime_state.balance_connected == 1)
                {
                    voltage_mv = (int16_t)runtime->displayed_pack_voltage_mv;
                }
                else
                {
                    voltage_mv = (int16_t)runtime->output_voltage_mv;
                }
                if (holding_voltage_control.pwm_seeded == 0)
                {
                    pwm_mode                        = seed_output_pwm_from_voltage_ratio(voltage_mv + 200,
                                                                                         &runtime->output_pwm_compare,
                                                                                         OUTPUT_PWM_PROFILE_50_KHZ);
                    charger_output_request.pwm_mode = pwm_mode;
                }
                else
                {
                    write_output_pwm_compares(charger_output_request.pwm_mode,
                                              holding_voltage_control.buck_compare,
                                              holding_voltage_control.boost_compare);
                }
                *holding_substate                              = 1;
                charge_feedback_phase                          = OUTPUT_FEEDBACK_VOLTAGE_LIMIT;
                charger_output_request.current_ma              = 200;
                holding_voltage_control.threshold_sample_count = 0;
                start_output_pwm_channels();
            }
        }
        else
        {
            holding_voltage_control.threshold_sample_count = 0;
        }
    }
    else if ((*holding_substate == 1) &&
             (update_lithium_charge_current_request(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS),
              charge_feedback_phase == OUTPUT_FEEDBACK_VOLTAGE_LIMIT))
    {
        stop_threshold_reached = holding_voltage_stop_threshold_reached(runtime, settings);
        if (!stop_threshold_reached)
        {
            holding_voltage_control.threshold_sample_count = 0;
        }
        else
        {
            previous_sample_count                          = holding_voltage_control.threshold_sample_count;
            holding_voltage_control.threshold_sample_count = holding_voltage_control.threshold_sample_count + 1;
            if (10 < previous_sample_count)
            {
                if (charger_output_request.pwm_mode == OUTPUT_PWM_BUCK)
                {
                    holding_voltage_control.buck_compare  = charger_runtime_state.output_pwm_compare;
                    holding_voltage_control.boost_compare = output_pwm_state.compare_limit_ticks;
                }
                else
                {
                    holding_voltage_control.buck_compare  = output_pwm_state.compare_limit_ticks;
                    holding_voltage_control.boost_compare = charger_runtime_state.output_pwm_compare;
                }
                holding_voltage_control.pwm_seeded = 1;
                *holding_substate                  = 0;
                stop_output_pwm_channels();
                holding_voltage_control.threshold_sample_count = 0;
            }
        }
    }
    return;
}

/* 0x0802CA60 - Test the upper Holding Voltage threshold using measured output mV or cell readings. */
static bool holding_voltage_stop_threshold_reached(charger_runtime_measurements_t*  runtime,
                                                   const primary_settings_record_t* settings)
{
    if (runtime->balance_connected == 0)
    {
        if ((int)((unsigned)settings->fields.task.configured_series_cells *
                  (settings->fields.task_cell_target_mv - 10)) < (int)(unsigned)runtime->output_voltage_mv)
        {
            return 1;
        }
    }
    else if ((int)(settings->fields.task_cell_target_mv - 10) <
             (int)(((unsigned)runtime->cells.max_mv + (unsigned)runtime->cells.min_mv) / 2))
    {
        return 1;
    }
    return 0;
}

/* 0x0802C2AC - Return true for charger operating mode 3. */
bool is_dc_power_mode(void)

{
    return charger_runtime_state.output_mode == CHARGER_OUTPUT_DC_POWER;
}

static bool is_smoke_stopper_mode(void)
{
    return is_dc_power_mode() && dc_power_session_mode == DC_POWER_SMOKE_STOPPER;
}

static bool is_zero_volt_discharge_kill(const primary_settings_record_t* settings)
{
    return settings->fields.task.task_mode == BATTERY_TASK_DISCHARGE_KILL &&
           settings->fields.task_cell_target_mv == 0 && !is_dc_power_mode() &&
           charger_runtime_state.output_mode != CHARGER_OUTPUT_RESISTANCE_TEST;
}

/* 0x0802761C - Drop PB5, clear TIM1 PWM compares, select the pulse profile and enter the resistance test state. */
void prepare_internal_resistance_test(void)

{

    update_charge_pack_voltage_ceiling(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
    disable_pb5_and_clear_output_pwm();
    set_output_pwm_period_profile(OUTPUT_PWM_PROFILE_10_KHZ);
    charger_runtime_state.balance_connected_at_start = charger_runtime_state.balance_connected;
    charger_runtime_state.output_pwm_compare         = 0;
    resistance_test.phase                            = RESISTANCE_TEST_INITIALIZE;
    charger_runtime_state.task_status                = CHARGER_TASK_STATUS_IDLE;
    charger_runtime_state.task_state                 = BATTERY_TASK_PHASE_MEASURE_RESISTANCE;
    battery_task_interval_ms                         = 10;
    resistance_test.loaded_phase_started             = 0;
    return;
}

/* 0x080270EC - Sample unloaded voltage, apply a discharge pulse, then measure the loaded voltage and current. Store
 * pack resistance in mOhm at runtime +0x96 and optional cell values at +0x98. Nonzero means the test ended, including
 * an early exit with readings cleared. */
static bool step_internal_resistance_test(charger_runtime_measurements_t* runtime)
{
    int32_t phase_elapsed_ms;
    uint8_t cell_index;

    switch (resistance_test.phase)
    {
    case RESISTANCE_TEST_INITIALIZE:
        for (cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; ++cell_index)
        {
            resistance_test.unloaded_cell_mv[cell_index]    = 0;
            resistance_test.loaded_cell_mv[cell_index]      = 0;
            runtime->cell_resistance_mohm[cell_index]       = 0;
            resistance_test.cell_voltage_sum_mv[cell_index] = 0;
        }
        runtime->pack_resistance_mohm       = 0;
        resistance_test.pack_voltage_sum_mv = 0;
        resistance_test.current_sum_ma      = 0;
        resistance_test.sample_count        = 0;
        enable_output_power_stage();
        resistance_test.phase              = RESISTANCE_TEST_SAMPLE_UNLOADED;
        resistance_test.phase_started_ms   = HAL_GetTick();
        resistance_test.starting_output_mv = runtime->output_voltage_mv;
        break;
    case RESISTANCE_TEST_SAMPLE_UNLOADED:
        phase_elapsed_ms = elapsed_hal_ticks(resistance_test.phase_started_ms);
        if (phase_elapsed_ms >= 200)
        {
            phase_elapsed_ms = elapsed_hal_ticks(resistance_test.phase_started_ms);
            if (phase_elapsed_ms < 1000)
            {
                if (resistance_test.sample_count != UINT8_MAX)
                {
                    resistance_test.sample_count = resistance_test.sample_count + 1;
                    if (runtime->balance_connected == 1)
                    {
                        for (cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; ++cell_index)
                        {
                            resistance_test.cell_voltage_sum_mv[cell_index] =
                                (unsigned)runtime->cells.measured_mv[cell_index] +
                                resistance_test.cell_voltage_sum_mv[cell_index];
                        }
                    }
                    else
                    {
                        resistance_test.pack_voltage_sum_mv =
                            (unsigned)runtime->output_voltage_mv + resistance_test.pack_voltage_sum_mv;
                    }
                }
            }
            else
            {
                if (runtime->balance_connected == 1)
                {
                    for (cell_index = 0; cell_index < runtime->detected_series_cells; ++cell_index)
                    {
                        resistance_test.unloaded_cell_mv[cell_index] =
                            (short)(resistance_test.cell_voltage_sum_mv[cell_index] /
                                    (unsigned)resistance_test.sample_count);
                        if (runtime->cells.measured_mv[cell_index] + B6NEO_IR_SAMPLE_TOLERANCE_MV <
                                resistance_test.unloaded_cell_mv[cell_index] ||
                            resistance_test.unloaded_cell_mv[cell_index] + B6NEO_IR_SAMPLE_TOLERANCE_MV <
                                runtime->cells.measured_mv[cell_index])
                        {
                            resistance_test.unloaded_cell_mv[cell_index] = runtime->cells.measured_mv[cell_index];
                        }
                        resistance_test.unloaded_pack_mv =
                            resistance_test.unloaded_cell_mv[cell_index] + resistance_test.unloaded_pack_mv;
                    }
                }
                else
                {
                    resistance_test.unloaded_pack_mv =
                        (uint16_t)(resistance_test.pack_voltage_sum_mv / (unsigned)resistance_test.sample_count);
                    if (runtime->output_voltage_mv + B6NEO_IR_SAMPLE_TOLERANCE_MV < resistance_test.unloaded_pack_mv ||
                        resistance_test.unloaded_pack_mv + B6NEO_IR_SAMPLE_TOLERANCE_MV < runtime->output_voltage_mv)
                    {
                        resistance_test.unloaded_pack_mv = runtime->output_voltage_mv;
                    }
                }
                for (cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; ++cell_index)
                {
                    resistance_test.cell_voltage_sum_mv[cell_index] = 0;
                }
                resistance_test.pack_voltage_sum_mv = 0;
                resistance_test.sample_count        = 0;
                resistance_test.phase               = RESISTANCE_TEST_RAMP_DISCHARGE;
                resistance_test.phase_started_ms    = HAL_GetTick();
                if (runtime->output_voltage_mv < 16000)
                {
                    runtime->output_pwm_compare = 100;
                }
                else
                {
                    runtime->output_pwm_compare = 50;
                }
                write_output_pwm_compares(OUTPUT_PWM_DIRECT_COMPARE, 0, runtime->output_pwm_compare);
                start_output_pwm_channels();
                charger_output_request.current_ma = 2000;
            }
        }
        break;
    case RESISTANCE_TEST_RAMP_DISCHARGE:
        phase_elapsed_ms = elapsed_hal_ticks(resistance_test.phase_started_ms);
        if ((phase_elapsed_ms > 1500) || (runtime->discharge_current_ma >= 2000))
        {
            resistance_test.phase                = RESISTANCE_TEST_SAMPLE_LOADED;
            resistance_test.loaded_phase_started = 1;
        }
        if ((runtime->output_voltage_mv / 3) * 4 < (unsigned)resistance_test.starting_output_mv)
        {
            disable_pb5_and_clear_output_pwm();
            resistance_test.phase         = RESISTANCE_TEST_INITIALIZE;
            runtime->pack_resistance_mohm = 0;
            if (runtime->balance_connected == 1)
            {
                for (cell_index = 0; cell_index < runtime->detected_series_cells; ++cell_index)
                {
                    runtime->cell_resistance_mohm[cell_index] = 0;
                }
            }
            resistance_test.low_current_retry = 0;
            return true;
        }
        break;
    case RESISTANCE_TEST_SAMPLE_LOADED:
        if ((runtime->output_voltage_mv / 3) * 4 < (unsigned)resistance_test.starting_output_mv)
        {
            disable_pb5_and_clear_output_pwm();
            resistance_test.phase         = RESISTANCE_TEST_INITIALIZE;
            runtime->pack_resistance_mohm = 0;
            if (runtime->balance_connected == 1)
            {
                for (cell_index = 0; cell_index < runtime->detected_series_cells; ++cell_index)
                {
                    runtime->cell_resistance_mohm[cell_index] = 0;
                }
            }
            resistance_test.low_current_retry = 0;
            return true;
        }
        resistance_test.sample_count   = resistance_test.sample_count + 1;
        resistance_test.current_sum_ma = (unsigned)runtime->discharge_current_ma + resistance_test.current_sum_ma;
        if (runtime->balance_connected == 1)
        {
            for (cell_index = 0; cell_index < runtime->detected_series_cells; ++cell_index)
            {
                resistance_test.cell_voltage_sum_mv[cell_index] =
                    (unsigned)runtime->cells.measured_mv[cell_index] + resistance_test.cell_voltage_sum_mv[cell_index];
                resistance_test.pack_voltage_sum_mv =
                    (unsigned)runtime->cells.measured_mv[cell_index] + resistance_test.pack_voltage_sum_mv;
            }
        }
        else
        {
            resistance_test.pack_voltage_sum_mv =
                (unsigned)runtime->output_voltage_mv + resistance_test.pack_voltage_sum_mv;
        }
        if (resistance_test.sample_count >= 25)
        {
            resistance_test.loaded_current_ma =
                (uint16_t)(resistance_test.current_sum_ma / (unsigned)resistance_test.sample_count);
            if (runtime->balance_connected == 1)
            {
                for (cell_index = 0; cell_index < runtime->detected_series_cells; ++cell_index)
                {
                    resistance_test.loaded_cell_mv[cell_index] =
                        (short)(resistance_test.cell_voltage_sum_mv[cell_index] /
                                (unsigned)resistance_test.sample_count);
                    if (runtime->cells.measured_mv[cell_index] + B6NEO_IR_SAMPLE_TOLERANCE_MV <
                            resistance_test.loaded_cell_mv[cell_index] ||
                        resistance_test.loaded_cell_mv[cell_index] + B6NEO_IR_SAMPLE_TOLERANCE_MV <
                            runtime->cells.measured_mv[cell_index])
                    {
                        resistance_test.loaded_cell_mv[cell_index] = runtime->cells.measured_mv[cell_index];
                    }
                }
            }
            resistance_test.loaded_pack_mv =
                (uint16_t)(resistance_test.pack_voltage_sum_mv / (unsigned)resistance_test.sample_count);
            if (runtime->output_voltage_mv + B6NEO_IR_SAMPLE_TOLERANCE_MV < resistance_test.loaded_pack_mv ||
                resistance_test.loaded_pack_mv + B6NEO_IR_SAMPLE_TOLERANCE_MV < runtime->output_voltage_mv)
            {
                resistance_test.loaded_pack_mv = runtime->output_voltage_mv;
            }
            disable_pb5_and_clear_output_pwm();
            resistance_test.phase = RESISTANCE_TEST_COMPUTE;
        }
        break;
    case RESISTANCE_TEST_COMPUTE:
        if (resistance_test.loaded_current_ma > 666)
        {
            if (runtime->balance_connected == 1)
            {
                for (cell_index = 0; cell_index < runtime->detected_series_cells; ++cell_index)
                {
                    if (resistance_test.unloaded_cell_mv[cell_index] < resistance_test.loaded_cell_mv[cell_index])
                    {
                        runtime->cell_resistance_mohm[cell_index] = 1;
                    }
                    else
                    {
                        runtime->cell_resistance_mohm[cell_index] =
                            (short)((((unsigned)resistance_test.unloaded_cell_mv[cell_index] -
                                      (unsigned)resistance_test.loaded_cell_mv[cell_index]) *
                                     1000) /
                                    (unsigned)resistance_test.loaded_current_ma);
                    }
                    if (runtime->cell_resistance_mohm[cell_index] < 2)
                    {
                        runtime->cell_resistance_mohm[cell_index] = 1;
                    }
                    runtime->pack_resistance_mohm =
                        runtime->cell_resistance_mohm[cell_index] + (int16_t)runtime->pack_resistance_mohm;
                }
            }
            else
            {
                if (resistance_test.loaded_pack_mv < resistance_test.unloaded_pack_mv)
                {
                    runtime->pack_resistance_mohm = (short)((int)(((unsigned)resistance_test.unloaded_pack_mv -
                                                                   (unsigned)resistance_test.loaded_pack_mv) *
                                                                  1000) /
                                                            (int)(unsigned)resistance_test.loaded_current_ma);
                }
                else
                {
                    runtime->pack_resistance_mohm = 1;
                }
                if ((int16_t)runtime->pack_resistance_mohm == 0)
                {
                    runtime->pack_resistance_mohm = 1;
                }
            }
            resistance_test.low_current_retry = 0;
            return true;
        }
        if (resistance_test.low_current_retry != 0)
        {
            runtime->pack_resistance_mohm = 0;
            if (runtime->balance_connected == 1)
            {
                for (cell_index = 0; cell_index < runtime->detected_series_cells; ++cell_index)
                {
                    runtime->cell_resistance_mohm[cell_index] = 0;
                }
            }
            resistance_test.low_current_retry = 0;
            return true;
        }
        resistance_test.low_current_retry = 1;
        resistance_test.phase             = RESISTANCE_TEST_INITIALIZE;
    }
    return false;
}

/* 0x0802706C - Run the standalone Battery Meter resistance test (runtime mode 5). Prepare the shared test from idle,
 * then step it in state 5. When it ends or the task reaches terminal state 0xFE, show End and clear the task run state.
 * */
void step_battery_meter_resistance_test(void)

{
    const battery_task_phase_t task_state = (battery_task_phase_t)charger_runtime_state.task_state;
    if (task_state == BATTERY_TASK_PHASE_PREPARE)
    {
        prepare_internal_resistance_test();
        charger_runtime_state.output_mode = CHARGER_OUTPUT_RESISTANCE_TEST;
    }
    else if (task_state == BATTERY_TASK_PHASE_STOPPED || (task_state == BATTERY_TASK_PHASE_MEASURE_RESISTANCE &&
                                                          step_internal_resistance_test(&charger_runtime_state)))
    {
        battery_meter_test_status                      = BATTERY_METER_TEST_ENDED;
        STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_INACTIVE;
        charger_runtime_state.task_state               = BATTERY_TASK_PHASE_PREPARE;
        charger_runtime_state.output_mode              = CHARGER_OUTPUT_IDLE;
    }
    return;
}

/* 0x08026418 - Update input-source status, charge limits, overtemperature, derating and the power budget. */
static void update_power_and_protection_state(void)
{
    volatile charger_input_status_t* input         = &charger_input_state;
    secondary_settings_record_t*     settings      = &STOCK_SECONDARY_SETTINGS;
    charger_runtime_measurements_t*  runtime       = &charger_runtime_state;
    const bool                       was_on_usb_pd = settings->fields.input_source_status == INPUT_SOURCE_USB_PD;

    refresh_input_source_and_voltage_status(input, settings);
    if (was_on_usb_pd && settings->fields.input_source_status != INPUT_SOURCE_USB_PD &&
        !can_continue_on_pd_fallback(input->input_voltage_mv) &&
        STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE && task_uses_input_power(runtime) &&
        !is_smoke_stopper_mode() && !charger_fault_is_active())
    {
        /* Stop the old session even if DC is now available. A new session uses the new source's limits. */
        charger_control_state.fault_code = CHARGER_FAULT_NO_AVAILABLE_POWER;
        stop_charger_output_and_clear_mode();
    }
    check_session_capacity_and_time_limits(input, settings, runtime);
    check_internal_overtemperature(input);
    update_balance_discharge_duty(&charger_control_state, runtime, &STOCK_PRIMARY_SETTINGS);
    update_charger_power_budget();

    /* A balance-connected pack can boot into the monitor without the main supply. */
    if (input->input_voltage_mv < B6NEO_INPUT_ABSENT_THRESHOLD_MV && runtime->balance_connected != 0 &&
        runtime->detected_series_cells > 1 && input_transition_state == INPUT_TRANSITION_UNOBSERVED)
    {
        input_transition_state = INPUT_TRANSITION_REQUEST_BALANCE_MONITOR;
    }
    else if (input->input_voltage_mv > B6NEO_INPUT_PRESENT_THRESHOLD_MV)
    {
        input_transition_state = INPUT_TRANSITION_MAIN_SUPPLY_PRESENT;
    }
}

/* 0x080259D8 - Stop power-stage PWM, clear PB5 and reset charger operation state. */
uint8_t stop_charger_output_and_clear_mode(void)
{
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    const uint8_t previous_output_mode = charger_runtime_state.output_mode;

#if B6NEO_DEBUG
    stop_hardware_output_test();
    stop_hardware_bleed_test();
#endif
    STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_INACTIVE;
    active_pd_contract_current_ma                  = 0;
    active_pd_contract_voltage_mv                  = 0;
    disable_pb5_and_clear_output_pwm();
    if (previous_output_mode == CHARGER_OUTPUT_DC_POWER && dc_power_session_mode == DC_POWER_SMOKE_STOPPER)
    {
        stop_output_pwm_channels();
    }
    charger_runtime_state.balance_mode = BALANCE_MODE_OFF;
    balance_output_cell_mask           = 0;
    set_balance_discharge_mask(0);
    charger_runtime_state.task_state  = BATTERY_TASK_PHASE_PREPARE;
    charger_runtime_state.output_mode = CHARGER_OUTPUT_IDLE;
    __set_PRIMASK(interrupt_mask);
    return previous_output_mode;
}

bool charger_fault_is_active(void)
{
    return charger_fatal_fault() != CHARGER_FAULT_NONE || charger_input_state.fault_code != CHARGER_FAULT_NONE ||
           charger_control_state.fault_code != CHARGER_FAULT_NONE;
}

charger_fault_code_t charger_fatal_fault(void)
{
    if (temperature_sensor_fault_latched)
    {
        return CHARGER_FAULT_TEMPERATURE_SENSOR;
    }
    if (adc2_timeout_is_latched())
    {
        return CHARGER_FAULT_ADC2_TIMEOUT;
    }
    if (boot_output_test_state == BOOT_OUTPUT_TEST_OVERVOLTAGE)
    {
        return CHARGER_FAULT_BOOT_OUTPUT_OVERVOLTAGE;
    }
    if (boot_output_test_state == BOOT_OUTPUT_NEAR_INPUT)
    {
        return CHARGER_FAULT_BOOT_OUTPUT_NEAR_INPUT;
    }
    return boot_output_test_state == BOOT_OUTPUT_TEST_FAILED ? CHARGER_FAULT_BOOT_OUTPUT_SHORT_TEST
                                                             : CHARGER_FAULT_NONE;
}

void run_boot_output_short_test(void)
{
    if (boot_output_test_state != BOOT_OUTPUT_TEST_PENDING)
    {
        return;
    }

    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    if (!adc_scan_is_ready())
    {
        boot_output_test_state = BOOT_OUTPUT_TEST_FAILED;
    }
    else if (!charger_fault_is_active() && charger_outputs_are_idle() &&
             charger_input_state.input_voltage_mv >= B6NEO_INPUT_PRESENT_THRESHOLD_MV &&
             charger_input_state.input_voltage_mv <= B6NEO_DC_INPUT_MAXIMUM_MV &&
             calibrated_adc_voltage_mv(ADC1_RESULT_OUTPUT_VOLTAGE, ADC_CAL_OUTPUT_VOLTAGE_GAIN) <
                 BOOT_OUTPUT_TEST_START_BELOW_MV)
    {
        detect_balance_connector_cells(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
        check_reversed_output_polarity_before_start();
        if (charger_runtime_state.balance_connected == 0 && !charger_fault_is_active())
        {
            set_output_pwm_period_profile(OUTPUT_PWM_PROFILE_50_KHZ);
            write_output_pwm_compares(OUTPUT_PWM_BUCK, 0, 0);
            start_output_pwm_channels();
            boot_output_test_compare    = 0;
            boot_output_test_started_ms = HAL_GetTick();
            boot_output_test_state      = BOOT_OUTPUT_TEST_RUNNING;
            if (!enable_output_power_stage())
            {
                finish_boot_output_short_test(BOOT_OUTPUT_TEST_FAILED);
            }
        }
    }
    if (boot_output_test_state == BOOT_OUTPUT_TEST_PENDING)
    {
        boot_output_test_state = BOOT_OUTPUT_TEST_DONE;
    }
    __set_PRIMASK(interrupt_mask);

    /* SysTick ends the pulse even if the foreground is delayed. DMA can end it on any overcurrent sample. */
    while (boot_output_test_state == BOOT_OUTPUT_TEST_RUNNING)
    {
        if (charger_fault_is_active())
        {
            finish_boot_output_short_test(BOOT_OUTPUT_TEST_FAILED);
        }
        HAL_Delay(1);
    }
}

static void finish_boot_output_short_test(boot_output_test_state_t result)
{
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    if (boot_output_test_state == BOOT_OUTPUT_TEST_RUNNING)
    {
        disable_pb5_and_clear_output_pwm();
        if (result != BOOT_OUTPUT_TEST_DONE)
        {
            stop_output_pwm_channels();
        }
        boot_output_test_state = result;
    }
    __set_PRIMASK(interrupt_mask);
}

static void service_boot_output_short_test(uint16_t adc2_count)
{
    const float fast_output_mv =
        (float)((uint32_t)adc2_count << 4) * decode_calibration_coefficient(ADC_CAL_OUTPUT_VOLTAGE_GAIN);
    if (fast_output_mv > BOOT_OUTPUT_TEST_OVERVOLTAGE_MV)
    {
        finish_boot_output_short_test(BOOT_OUTPUT_TEST_OVERVOLTAGE);
    }
    else if (charger_fault_is_active())
    {
        finish_boot_output_short_test(BOOT_OUTPUT_TEST_FAILED);
    }
    else if (HAL_GetTick() - boot_output_test_started_ms >= BOOT_OUTPUT_TEST_RAMP_MS + BOOT_OUTPUT_TEST_HOLD_MS)
    {
        const float measured_mv = calibrated_adc_voltage_mv(ADC1_RESULT_OUTPUT_VOLTAGE, ADC_CAL_OUTPUT_VOLTAGE_GAIN);
        if (measured_mv > BOOT_OUTPUT_TEST_OVERVOLTAGE_MV)
        {
            finish_boot_output_short_test(BOOT_OUTPUT_TEST_OVERVOLTAGE);
        }
        else
        {
            finish_boot_output_short_test(measured_mv > BOOT_OUTPUT_TEST_PASS_ABOVE_MV ? BOOT_OUTPUT_TEST_DONE
                                                                                       : BOOT_OUTPUT_TEST_FAILED);
        }
    }
}

static void update_boot_output_short_test(float measured_ma)
{
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    if (boot_output_test_state == BOOT_OUTPUT_TEST_RUNNING)
    {
        const uint16_t input_mv    = charger_input_state.input_voltage_mv;
        const float    measured_mv = calibrated_adc_voltage_mv(ADC1_RESULT_OUTPUT_VOLTAGE, ADC_CAL_OUTPUT_VOLTAGE_GAIN);
        if (measured_mv > BOOT_OUTPUT_TEST_OVERVOLTAGE_MV)
        {
            finish_boot_output_short_test(BOOT_OUTPUT_TEST_OVERVOLTAGE);
        }
        else if (measured_ma > BOOT_OUTPUT_TEST_CURRENT_LIMIT_MA ||
                 measured_ma < -(float)BOOT_OUTPUT_TEST_CURRENT_LIMIT_MA ||
                 input_mv < B6NEO_INPUT_PRESENT_THRESHOLD_MV || input_mv > B6NEO_DC_INPUT_MAXIMUM_MV ||
                 charger_fault_is_active())
        {
            finish_boot_output_short_test(BOOT_OUTPUT_TEST_FAILED);
        }
        else
        {
            const uint32_t elapsed_ms = HAL_GetTick() - boot_output_test_started_ms;
            const uint32_t ramp_ms    = elapsed_ms < BOOT_OUTPUT_TEST_RAMP_MS ? elapsed_ms : BOOT_OUTPUT_TEST_RAMP_MS;
            const uint32_t target_mv  = BOOT_OUTPUT_TEST_TARGET_MV * ramp_ms / BOOT_OUTPUT_TEST_RAMP_MS;
            /* Bound the compare to a low duty throughout the test, including if Vout never rises. */
            const uint32_t duty_cap_mv = BOOT_OUTPUT_TEST_OVERVOLTAGE_MV * ramp_ms / BOOT_OUTPUT_TEST_RAMP_MS;
            const uint16_t max_compare = (uint16_t)(duty_cap_mv * output_pwm_state.period_ticks / input_mv);
            if (boot_output_test_compare > max_compare)
            {
                boot_output_test_compare = max_compare;
            }
            else if (measured_mv < target_mv && boot_output_test_compare < max_compare)
            {
                ++boot_output_test_compare;
            }
            else if (measured_mv > target_mv && boot_output_test_compare != 0)
            {
                --boot_output_test_compare;
            }
            write_output_pwm_compares(OUTPUT_PWM_BUCK, boot_output_test_compare, 0);
        }
    }
    __set_PRIMASK(interrupt_mask);
}

void schedule_boot_output_leak_check(void)
{
    if (boot_output_test_state == BOOT_OUTPUT_TEST_DONE)
    {
        disable_pb5_and_clear_output_pwm();
        boot_output_test_started_ms = HAL_GetTick();
        boot_output_test_state      = BOOT_OUTPUT_LEAK_CHECK_WAITING;
    }
}

bool charger_startup_checks_allow_output(void)
{
    return boot_output_test_state == BOOT_OUTPUT_CHECKS_COMPLETE || boot_output_test_state == BOOT_OUTPUT_TEST_RUNNING;
}

static void service_boot_output_leak_check(void)
{
    if (HAL_GetTick() - boot_output_test_started_ms < BOOT_OUTPUT_LEAK_CHECK_DELAY_MS)
    {
        return;
    }

    const float input_mv  = calibrated_adc_voltage_mv(ADC1_RESULT_INPUT_VOLTAGE, ADC_CAL_INPUT_VOLTAGE_GAIN);
    const float output_mv = calibrated_adc_voltage_mv(ADC1_RESULT_OUTPUT_VOLTAGE, ADC_CAL_OUTPUT_VOLTAGE_GAIN);
    if (input_mv >= B6NEO_INPUT_PRESENT_THRESHOLD_MV && output_mv >= input_mv - BOOT_OUTPUT_LEAK_BELOW_INPUT_MV &&
        output_mv <= input_mv + BOOT_OUTPUT_LEAK_ABOVE_INPUT_MV)
    {
        /* A connected pack could produce the same voltage. Keep the output isolated until a fresh boot. */
        boot_output_test_state = BOOT_OUTPUT_NEAR_INPUT;
        stop_output_pwm_channels();
    }
    else
    {
        boot_output_test_state = BOOT_OUTPUT_CHECKS_COMPLETE;
    }
}

bool charger_outputs_are_idle(void)
{
#if B6NEO_DEBUG
    if (hardware_output_test_is_active() || hardware_bleed_test_is_active())
    {
        return false;
    }
#endif
    return STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_INACTIVE &&
           charger_runtime_state.output_mode == CHARGER_OUTPUT_IDLE &&
           charger_runtime_state.balance_mode == BALANCE_MODE_OFF &&
           (calibration_workflow.mode == CALIBRATION_MODE_IDLE ||
            calibration_workflow.step == CALIBRATION_STEP_SAVE_COEFFICIENTS) &&
           !board_output_pin_is_high(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN) &&
           (output_pwm_timer.Instance == NULL ||
            (board_read_pwm_compare(&output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL) == 0 &&
             board_read_pwm_compare(&output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL) == 0));
}

/* 0x080255C0 - Prepare the task and run startup checks before enabling the charge/discharge state machine. */
bool try_start_battery_task(volatile uint8_t*               fault_code,
                            charger_runtime_measurements_t* runtime,
                            primary_settings_record_t*      settings)
{
    battery_task_settings_prefix_t* task = &settings->fields.task;

    if (!adc_scan_is_ready())
    {
        *fault_code = CHARGER_FAULT_ADC_ACQUISITION;
        request_repeating_buzzer_alert();
        return false;
    }
    if (is_nickel_chemistry_selected() != 0)
    {
        charger_runtime_state.nickel_cell_count_estimate = STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells;
    }
    check_reversed_output_polarity_before_start();
    if (*fault_code != CHARGER_FAULT_NONE)
    {
        request_repeating_buzzer_alert();
        return false;
    }

    reset_session_elapsed_counters();
    runtime->charge_capacity_mah           = 0;
    runtime->discharge_capacity_mah        = 0;
    runtime->displayed_capacity_mah        = 0;
    *fault_code                            = CHARGER_FAULT_NONE;
    task->configured_series_cells          = task->working_series_cells;
    runtime->task_status                   = CHARGER_TASK_STATUS_IDLE;
    runtime->temperature_power_derating_mw = 0;
    for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
    {
        runtime->cell_resistance_mohm[cell] = 0;
    }
    runtime->pack_resistance_mohm              = 0;
    input_supply_baseline_mv                   = charger_input_state.input_voltage_mv;
    settings->fields.task_discharge_current_ma = settings->fields.discharge_current_by_chemistry_ma[task->chemistry];
    if (!is_dc_power_mode())
    {
        settings->fields.task_charge_current_ma = settings->fields.charge_current_by_chemistry_ma[task->chemistry];
    }

    /* The stock start path caps repeated checks before it enables the task. */
    for (uint8_t checks_left = 101; *fault_code == CHARGER_FAULT_NONE && checks_left != 0; --checks_left)
    {
        *fault_code = (uint8_t)check_battery_task_faults(runtime, settings, true);
    }
    if (*fault_code != CHARGER_FAULT_NONE || charger_input_state.fault_code != CHARGER_FAULT_NONE)
    {
        request_repeating_buzzer_alert();
        return false;
    }
    request_three_tone_sequence();
    if (!is_dc_power_mode() && usb_pd_reports_input_ready())
    {
        active_pd_contract_voltage_mv = usb_pd_input_status.contract_voltage_mv;
        active_pd_contract_current_ma = usb_pd_input_status.contract_current_ma;
    }
    else
    {
        active_pd_contract_voltage_mv = 0;
        active_pd_contract_current_ma = 0;
    }
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    task->active_mode = BATTERY_TASK_ACTIVE;
    if (is_zero_volt_discharge_kill(settings))
    {
        detect_balance_connector_cells(runtime, settings);
        runtime->balance_connected_at_start = 0;
    }
    __set_PRIMASK(interrupt_mask);
    return true;
}

/* 0x0802385C - Step the per-task power ceiling using the input-sense value at offset 0x0c and the global power budget.
 * */
void adjust_task_power_limit(charger_runtime_measurements_t* runtime)
{
    uint32_t power_budget_mw      = charger_power_budget_mw;
    uint32_t increase_headroom_mw = 5000;
    uint32_t derating_step_mw     = 3000;
    if (runtime->output_mode == CHARGER_OUTPUT_DISCHARGE)
    {
        power_budget_mw      = B6NEO_DISCHARGE_POWER_BUDGET_MW;
        increase_headroom_mw = 3000;
        derating_step_mw     = 1000;
    }

    /* Hysteresis keeps the temperature derating steady between 78.0 and 80.0 C. */
    if (charger_control_state.board_temperature_tenths_c <= B6NEO_THERMAL_DERATE_ABOVE_TENTHS_C)
    {
        if (charger_control_state.board_temperature_tenths_c < B6NEO_THERMAL_RECOVER_BELOW_TENTHS_C)
        {
            if (runtime->temperature_power_derating_mw > increase_headroom_mw - 2000u)
            {
                runtime->temperature_power_derating_mw -= derating_step_mw;
            }
            else
            {
                runtime->temperature_power_derating_mw = 0;
            }
        }
    }
    else if (runtime->temperature_power_derating_mw + increase_headroom_mw < power_budget_mw)
    {
        runtime->temperature_power_derating_mw += derating_step_mw;
    }
}

/* 0x080210D8 - Convert ADC1 samples. PA5 feeds input mV and PA7 feeds output mV. */
void process_adc1_scan_and_update_measurements(void)
{
    adc_scan_progress_t*                  scan    = &adc1_scan_progress;
    charger_runtime_measurements_t*       runtime = &charger_runtime_state;
    volatile charger_input_status_t*      input   = &charger_input_state;
    const battery_task_settings_prefix_t* task    = &STOCK_PRIMARY_SETTINGS.fields.task;

    adc1_finish_current_batch(skip_balance_cell_scan != 1 || scan->entry_index >= ADC1_SCAN_FIRST_NON_CELL_ENTRY);
    if (scan->result_slot == ADC1_RESULT_OUTPUT_CURRENT)
    {
        calibrate_output_current_and_dispatch_feedback();
    }

    ++scan->entry_index;
    if (scan->entry_index < ADC1_SCAN_FIRST_NON_CELL_ENTRY &&
        (skip_balance_cell_scan != 0 ||
         (task->active_mode == BATTERY_TASK_ACTIVE && runtime->output_mode == CHARGER_OUTPUT_DC_POWER)))
    {
        scan->entry_index = ADC1_SCAN_FIRST_NON_CELL_ENTRY;
    }
    if (scan->entry_index >= ADC1_SCAN_ENTRY_COUNT)
    {
        scan->entry_index = 0;
        if (skip_balance_cell_scan != 0 ||
            (task->active_mode == BATTERY_TASK_ACTIVE && runtime->output_mode == CHARGER_OUTPUT_DC_POWER))
        {
            scan->entry_index = ADC1_SCAN_FIRST_NON_CELL_ENTRY;
        }

        /* Cell readings give the old and new samples equal weight. Each term is rounded separately by the stock
         * binary32 operations. */
        for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
        {
            const float previous_half_mv = runtime->cells.measured_mv[cell] * 0.5f;
            const float new_half_mv =
                calibrated_adc_voltage_mv(ADC1_RESULT_CELL_1 + cell, ADC_CAL_CELL_VOLTAGE_GAIN_FIRST + cell) * 0.5f;
            runtime->cells.measured_mv[cell] = (uint16_t)(uint32_t)(new_half_mv + previous_half_mv);
        }
        update_cell_voltage_extrema_and_sum(runtime);

        uint8_t input_overvoltage_limit = 0;
        if (task->active_mode == BATTERY_TASK_ACTIVE && runtime->output_mode == CHARGER_OUTPUT_DC_POWER &&
            dc_power_session_mode == DC_POWER_REGULATED)
        {
            input_overvoltage_limit = DC_INPUT_OVERVOLTAGE_SCANS;
        }
        uint16_t input_voltage_mv =
            (uint16_t)(uint32_t)calibrated_adc_voltage_mv(ADC1_RESULT_INPUT_VOLTAGE, ADC_CAL_INPUT_VOLTAGE_GAIN);
        if (input_voltage_mv <= INPUT_PROTECTION_MAX_MV &&
            input_voltage_mv <= input->input_voltage_mv + INPUT_PROTECTION_STEP_MV)
        {
            if (input_overvoltage_scan_count != 0)
            {
                --input_overvoltage_scan_count;
            }
            if (STOCK_SECONDARY_SETTINGS.fields.input_source_status == INPUT_SOURCE_DC_OR_UNDETECTED &&
                !can_continue_on_pd_fallback(input_voltage_mv))
            {
                board_write_output_pin(B6NEO_INPUT_PATH_CONTROL_PORT, B6NEO_INPUT_PATH_CONTROL_PIN, GPIO_PIN_RESET);
            }
        }
        else
        {
            ++input_overvoltage_scan_count;
            if (input_overvoltage_scan_count >= input_overvoltage_limit)
            {
                if (STOCK_SECONDARY_SETTINGS.fields.input_source_status == INPUT_SOURCE_DC_OR_UNDETECTED)
                {
                    board_write_output_pin(B6NEO_INPUT_PATH_CONTROL_PORT, B6NEO_INPUT_PATH_CONTROL_PIN, GPIO_PIN_SET);
                }
                if (board_application_ready != 0 && task->active_mode != BATTERY_TASK_INACTIVE)
                {
                    input->fault_code = CHARGER_FAULT_DC_INPUT_TOO_HIGH;
                }
                stop_charger_output_and_clear_mode();
            }
        }
        input->input_voltage_mv = input_voltage_mv;
        if (task->active_mode == BATTERY_TASK_ACTIVE &&
            (int32_t)input->input_voltage_mv < (int32_t)input_supply_baseline_mv - INPUT_PROTECTION_STEP_MV)
        {
            charger_control_state.fault_code = CHARGER_FAULT_DC_INPUT_TOO_LOW;
            stop_charger_output_and_clear_mode();
        }

        const float previous_output_mv = runtime->output_voltage_mv * 0.8f;
        const float measured_output_mv =
            calibrated_adc_voltage_mv(ADC1_RESULT_OUTPUT_VOLTAGE, ADC_CAL_OUTPUT_VOLTAGE_GAIN);
        const float new_output_mv  = measured_output_mv * 0.2f;
        runtime->output_voltage_mv = (uint16_t)(uint32_t)(new_output_mv + previous_output_mv);

        uint16_t output_voltage_limit_mv  = OUTPUT_PROTECTION_MAX_MV;
        uint8_t  output_overvoltage_limit = 0;
        if (task->active_mode == BATTERY_TASK_ACTIVE && runtime->output_mode == CHARGER_OUTPUT_DC_POWER &&
            dc_power_session_mode == DC_POWER_REGULATED)
        {
            output_voltage_limit_mv  = DC_OUTPUT_PROTECTION_MAX_MV;
            output_overvoltage_limit = DC_OUTPUT_OVERVOLTAGE_SCANS;
        }

        /* Protection compares the unfiltered conversion with the output limit. */
        if (measured_output_mv > output_voltage_limit_mv)
        {
            ++output_overvoltage_scan_count;
            if (output_overvoltage_scan_count >= output_overvoltage_limit)
            {
                stop_charger_output_and_clear_mode();
                charger_control_state.fault_code = CHARGER_FAULT_OUTPUT_OVERLOAD;
                if (fault_snapshot.kind == FAULT_SNAPSHOT_NONE)
                {
                    fault_snapshot.kind    = FAULT_SNAPSHOT_SCAN_OUTPUT_OVERVOLTAGE;
                    fault_snapshot.reading = (uint16_t)(uint32_t)measured_output_mv;
                    fault_snapshot.limit   = output_voltage_limit_mv;
                }
            }
        }
        else if (output_overvoltage_scan_count != 0)
        {
            --output_overvoltage_scan_count;
        }

        /* Nickel repeak and cycle states watch for loss of the pack under load. */
        if ((task->chemistry == BATTERY_CHEMISTRY_NIMH || task->chemistry == BATTERY_CHEMISTRY_NICD) &&
            (task->task_mode == NICKEL_TASK_REPEAK || task->task_mode == NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE ||
             task->task_mode == NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE) &&
            task->active_mode == BATTERY_TASK_ACTIVE && runtime->output_mode != CHARGER_OUTPUT_DC_POWER)
        {
            if (runtime->task_state == NICKEL_WAIT_AFTER_CHARGE || runtime->task_state == NICKEL_WAIT_AFTER_DISCHARGE)
            {
                if (runtime->output_voltage_mv < nickel_pre_cycle_output_voltage_mv / 2)
                {
                    ++nickel_voltage_collapse_scan_count;
                    if (nickel_voltage_collapse_scan_count >= NICKEL_VOLTAGE_COLLAPSE_SCANS)
                    {
                        input->fault_code = CHARGER_FAULT_CONNECTION_BREAK;
                        stop_charger_output_and_clear_mode();
                    }
                }
                else if (nickel_voltage_collapse_scan_count != 0)
                {
                    --nickel_voltage_collapse_scan_count;
                }
            }
            else
            {
                nickel_voltage_collapse_scan_count = 0;
                nickel_pre_cycle_output_voltage_mv = runtime->output_voltage_mv;
            }
        }
    }
    start_next_adc1_sample();
}

static float calibrated_adc_voltage_mv(adc1_result_slot_t result_slot, unsigned calibration_index)
{
    return (float)adc1_get_scaled_result(result_slot) * decode_calibration_coefficient(calibration_index);
}

static float decode_calibration_coefficient(unsigned coefficient_index)
{
    float coefficient;
    memcpy(&coefficient, &adc_calibration_table.coefficient_bits[coefficient_index], sizeof(coefficient));
    return coefficient;
}

/* 0x08020D94 - Convert PA4 current sense to charge and discharge magnitudes, then prepare the Co readout. */
void calibrate_output_current_and_dispatch_feedback(void)
{
    charger_runtime_measurements_t* runtime           = &charger_runtime_state;
    const float                     adc_count         = (float)adc1_get_scaled_result(ADC1_RESULT_OUTPUT_CURRENT);
    const float                     zero_count        = decode_calibration_coefficient(ADC_CAL_OUTPUT_CURRENT_ZERO);
    const float                     current_gain      = decode_calibration_coefficient(ADC_CAL_OUTPUT_CURRENT_GAIN);
    const bool                      dc_power_mode     = is_dc_power_mode();
    const float                     output_current_ma = (adc_count - zero_count) * current_gain;

    if (boot_output_test_state == BOOT_OUTPUT_TEST_RUNNING)
    {
        update_boot_output_short_test(output_current_ma);
        return;
    }

#if B6NEO_DEBUG
    if (hardware_output_test_is_active() && (output_current_ma > HARDWARE_OUTPUT_TEST_MAX_CURRENT_MA ||
                                             output_current_ma < -HARDWARE_OUTPUT_TEST_MAX_CURRENT_MA))
    {
        charger_control_state.fault_code = CHARGER_FAULT_OUTLET_OVERLOAD;
        stop_hardware_output_test();
    }
#endif

    /* Trip on the first calibrated DMA batch at the limit, before display filtering or feedback. */
    if (is_smoke_stopper_mode() && STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE &&
        (runtime->task_state == DC_OUTPUT_REGULATE || runtime->task_state == DC_OUTPUT_RAMP))
    {
        if (output_current_ma >= charger_output_request.current_ma)
        {
            charger_control_state.fault_code = CHARGER_FAULT_SMOKE_STOPPER_TRIPPED;
            stop_charger_output_and_clear_mode();
            return;
        }
        if (output_current_ma < -200.0f)
        {
            charger_control_state.fault_code = CHARGER_FAULT_OUTLET_OVERLOAD;
            stop_charger_output_and_clear_mode();
            return;
        }
    }

    if (adc_count > zero_count)
    {
        output_current_filter.raw_charge_ma    = (uint16_t)(uint32_t)output_current_ma;
        output_current_filter.raw_discharge_ma = 0;
    }
    else
    {
        float          discharge_gain = 1.0f;
        const uint16_t output_mv      = runtime->output_voltage_mv;
        if (output_mv > 4200)
        {
            const float  volts_above_reference = (output_mv - 4200) / 1000.0f;
            const double discharge_slope       = output_mv <= 9000 ? 0.028 : 0.016;
            discharge_gain                     = (float)(1.0 - discharge_slope * volts_above_reference);
        }
        output_current_filter.raw_charge_ma    = 0;
        const float uncorrected_current_ma     = -output_current_ma;
        output_current_filter.raw_discharge_ma = (uint16_t)(uint32_t)(uncorrected_current_ma * discharge_gain);
    }

    if (!dc_power_mode)
    {
        if ((((runtime->elapsed_seconds < 6) || (STOCK_PRIMARY_SETTINGS.fields.task_charge_current_ma >= 400)) ||
             (STOCK_PRIMARY_SETTINGS.fields.task.active_mode != BATTERY_TASK_ACTIVE)) ||
            (runtime->output_mode != CHARGER_OUTPUT_CHARGE))
        {
            output_current_filter.charge_sample_count  = 0;
            output_current_filter.charge_sample_sum_ma = 0;
            runtime->charge_current_ma =
                (short)(((unsigned)output_current_filter.raw_charge_ma * 5 + (unsigned)runtime->charge_current_ma * 5) /
                        10);
        }
        else
        {
            output_current_filter.charge_sample_sum_ma =
                output_current_filter.charge_sample_sum_ma + (unsigned)output_current_filter.raw_charge_ma;
            output_current_filter.charge_sample_count = output_current_filter.charge_sample_count + 1;
            if (output_current_filter.charge_sample_count > 16)
            {
                output_current_filter.charge_sample_sum_ma = output_current_filter.charge_sample_sum_ma >> 4;
                runtime->charge_current_ma =
                    (short)((output_current_filter.charge_sample_sum_ma + (unsigned)runtime->charge_current_ma * 9) /
                            10);
                output_current_filter.charge_sample_sum_ma = 0;
                output_current_filter.charge_sample_count  = 0;
            }
        }
    }
    else
    {
        runtime->charge_current_ma = output_current_filter.raw_charge_ma;
    }
    runtime->discharge_current_ma =
        (short)(((unsigned)output_current_filter.raw_discharge_ma * 5 + (unsigned)runtime->discharge_current_ma * 5) /
                10);
    if (output_current_filter.charge_sample_count == 0)
    {
        dispatch_output_feedback();
    }
    if ((STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE) &&
        (runtime->output_mode == CHARGER_OUTPUT_DC_POWER))
    {
        /* Co display field at runtime +0x3A. This DC Power path copies charge current directly. The other paths mix 20%
         * of the selected current magnitude with 80% of the old value. */
        runtime->displayed_output_current_ma = runtime->charge_current_ma;
    }
    else
    {
        if ((!is_dc_power_mode() && is_battery_discharge_task_selected()) ||
            (runtime->output_mode == CHARGER_OUTPUT_DISCHARGE))
        {
            runtime->displayed_output_current_ma = (short)(((unsigned)runtime->discharge_current_ma * 2 +
                                                            (unsigned)runtime->displayed_output_current_ma * 8) /
                                                           10);
        }
        else
        {
            runtime->displayed_output_current_ma = (short)(((unsigned)runtime->charge_current_ma * 2 +
                                                            (unsigned)runtime->displayed_output_current_ma * 8) /
                                                           10);
        }
    }
    if ((STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE) &&
        (runtime->output_mode == CHARGER_OUTPUT_DC_POWER))
    {
        if (runtime->displayed_output_current_ma <= 13000)
        {
            if (output_current_filter.overcurrent_sample_count != 0)
            {
                output_current_filter.overcurrent_sample_count = output_current_filter.overcurrent_sample_count - 1;
            }
        }
        else
        {
            output_current_filter.overcurrent_sample_count = output_current_filter.overcurrent_sample_count + 1;
            if (output_current_filter.overcurrent_sample_count >= 100)
            {
                stop_charger_output_and_clear_mode();
                charger_control_state.fault_code = CHARGER_FAULT_OUTPUT_OVERLOAD;
                if (fault_snapshot.kind == FAULT_SNAPSHOT_NONE)
                {
                    fault_snapshot.kind    = FAULT_SNAPSHOT_OUTPUT_CURRENT_03;
                    fault_snapshot.reading = runtime->displayed_output_current_ma;
                    fault_snapshot.limit   = 0;
                }
            }
        }
    }
    else
    {
        output_current_filter.overcurrent_sample_count = 0;
        if (runtime->displayed_output_current_ma > 13000)
        {
            stop_charger_output_and_clear_mode();
            charger_control_state.fault_code = CHARGER_FAULT_OUTPUT_OVERLOAD;
            if (fault_snapshot.kind == FAULT_SNAPSHOT_NONE)
            {
                fault_snapshot.kind    = FAULT_SNAPSHOT_OUTPUT_CURRENT_04;
                fault_snapshot.reading = runtime->displayed_output_current_ma;
                fault_snapshot.limit   = 0;
            }
        }
    }
    return;
}

/* 0x08020D1C - Compare detected balance connection and cell count with the task state on every SysTick. */
static charger_fault_code_t check_balance_connection_during_task(charger_runtime_measurements_t* runtime,
                                                                 primary_settings_record_t*      settings)

{

    detect_balance_connector_cells(runtime, settings);
    if (settings->fields.task.active_mode == BATTERY_TASK_ACTIVE && !is_zero_volt_discharge_kill(settings) &&
        (runtime->balance_connected_at_start != runtime->balance_connected ||
         settings->fields.task.configured_series_cells != settings->fields.task.working_series_cells) &&
        runtime->output_mode != CHARGER_OUTPUT_DC_POWER && runtime->output_mode != CHARGER_OUTPUT_RESISTANCE_TEST)
    {
        uint16_t previous_mismatch_count = balance_connection_mismatch_ticks++;
        /* Post-increment comparison triggers on the 1002nd consecutive mismatch. Fault 0x10 reads "Balance Connection
         * Error!" in English. */
        if (1000 < previous_mismatch_count)
        {
            balance_connection_mismatch_ticks = 0;
            if (runtime->task_status < CHARGER_TASK_STATUS_COMPLETE)
            {
                if (runtime->task_state != BATTERY_TASK_PHASE_PREPARE)
                {
                    disable_pb5_and_clear_output_pwm();
                    return CHARGER_FAULT_BALANCE_CONNECTION;
                }
            }
            else
            {
                disable_pb5_and_clear_output_pwm();
                runtime->task_state = BATTERY_TASK_PHASE_STOPPED;
            }
        }
    }
    else
    {
        balance_connection_mismatch_ticks = 0;
    }
    return CHARGER_FAULT_NONE;
}

/* 0x0801E56C - Run the selected regulator from current measurement processing. */
static void dispatch_output_feedback(void)

{
    const battery_task_settings_prefix_t* task    = &STOCK_PRIMARY_SETTINGS.fields.task;
    charger_runtime_measurements_t*       runtime = &charger_runtime_state;

    if (task->active_mode != BATTERY_TASK_ACTIVE)
    {
        return;
    }

    if (is_smoke_stopper_mode())
    {
        if ((runtime->task_state == DC_OUTPUT_REGULATE || runtime->task_state == DC_OUTPUT_RAMP) &&
            charger_output_request.effective_voltage_mv != SMOKE_STOPPER_PASSTHRU_MV && !charger_fault_is_active())
        {
            const uint16_t target_mv = charger_output_request.effective_voltage_mv;
            const uint16_t ramped_mv =
                runtime->task_state == DC_OUTPUT_RAMP ? dc_output_ramp_value(0, target_mv) : target_mv;
            apply_dc_power_feedback_to_pwm(runtime, ramped_mv, runtime->output_voltage_mv);
        }
        return;
    }

    if (available_output_power_mw(active_task_power_budget_mw(runtime), runtime) == 0)
    {
        return;
    }

    if (is_dc_power_mode())
    {
        if (runtime->task_state == DC_OUTPUT_RAMP)
        {
            update_dc_power_startup_feedback(runtime, &STOCK_PRIMARY_SETTINGS);
        }
        else if (runtime->task_state == DC_OUTPUT_REGULATE)
        {
            update_dc_power_cc_cv(runtime, &STOCK_PRIMARY_SETTINGS);
        }
        return;
    }

    const bool charge_feedback_enabled =
        runtime->task_state == BATTERY_TASK_PHASE_REGULATE_CHARGE ||
        (runtime->task_state == BATTERY_TASK_PHASE_COMPLETE &&
         (!holding_voltage_control.pwm_seeded || task->chemistry > BATTERY_CHEMISTRY_LIHV));
    if (!is_battery_discharge_task_selected() && charge_feedback_enabled)
    {
        if (charge_feedback_phase <= OUTPUT_FEEDBACK_RECOVERY_PROBE || is_nickel_chemistry_selected())
        {
            update_charge_current_pwm(runtime,
                                      &charger_output_request.pwm_mode,
                                      charger_output_request.current_ma,
                                      runtime->charge_current_ma);
        }
    }
    else if ((runtime->task_state == BATTERY_TASK_PHASE_MEASURE_RESISTANCE &&
              resistance_test.phase == RESISTANCE_TEST_RAMP_DISCHARGE) ||
             runtime->task_state == BATTERY_TASK_PHASE_REGULATE_DISCHARGE)
    {
        update_discharge_current_pwm(runtime, charger_output_request.current_ma, runtime->discharge_current_ma);
    }
}

/* 0x0801E058 - Reserve 2 W for the charger, then scale and cap the output budget. */
static void update_charger_power_budget(void)
{
    const bool pd_ready           = usb_pd_reports_input_ready();
    const bool battery_uses_input = STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE &&
                                    !is_dc_power_mode() && task_uses_input_power(&charger_runtime_state);
    if (!battery_uses_input)
    {
        active_pd_contract_current_ma = 0;
        active_pd_contract_voltage_mv = 0;
    }
    else if (pd_ready)
    {
        active_pd_contract_voltage_mv = usb_pd_input_status.contract_voltage_mv;
        active_pd_contract_current_ma = usb_pd_input_status.contract_current_ma;
    }

    const uint16_t input_mv = charger_input_state.input_voltage_mv;
    if (pd_ready || can_continue_on_pd_fallback(input_mv))
    {
        uint16_t budget_voltage_mv = usb_pd_input_status.contract_voltage_mv;
        uint16_t budget_current_ma = usb_pd_input_status.contract_current_ma;
        if (!pd_ready)
        {
            /* Keep the existing battery task on its last verified current limit, scaled down if input voltage drops. */
            budget_voltage_mv = active_pd_contract_voltage_mv;
            budget_current_ma = active_pd_contract_current_ma;
            if (input_mv < budget_voltage_mv)
            {
                budget_voltage_mv = input_mv;
            }
        }
        const int32_t input_power_mw       = (int32_t)((uint32_t)budget_voltage_mv * budget_current_ma / 1000u);
        usb_pd_contract_power_mw           = pd_ready ? input_power_mw : 0;
        const int32_t  net_input_mw        = input_power_mw - INPUT_POWER_RESERVE_MW;
        const uint32_t candidate_budget_mw = net_input_mw > 0 ? (uint32_t)((float)net_input_mw * 0.8f) : 0;
        charger_power_budget_mw =
            candidate_budget_mw > USB_PD_POWER_BUDGET_CEILING_MW ? USB_PD_POWER_BUDGET_CEILING_MW : candidate_budget_mw;
        return;
    }

    usb_pd_contract_power_mw = 0;
    if (input_mv < B6NEO_INPUT_PRESENT_THRESHOLD_MV || input_mv < STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv ||
        input_mv > B6NEO_DC_INPUT_MAXIMUM_MV || !usb_pd_can_use_dc_power_budget())
    {
        charger_power_budget_mw = 0;
        return;
    }
    const int32_t  net_input_mw = ((int32_t)input_mv * DC_INPUT_CURRENT_LIMIT_MA) / 1000 - INPUT_POWER_RESERVE_MW;
    const uint32_t candidate_budget_mw = net_input_mw > 0 ? (uint32_t)((double)net_input_mw * 0.98) : 0;
    const uint32_t dc_limit_mw         = STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w * 1000u;
    const uint32_t limited_budget_mw   = candidate_budget_mw > dc_limit_mw ? dc_limit_mw : candidate_budget_mw;
    charger_power_budget_mw =
        limited_budget_mw > DC_POWER_BUDGET_CEILING_MW ? DC_POWER_BUDGET_CEILING_MW : limited_budget_mw;
}

static bool can_continue_on_pd_fallback(uint16_t input_mv)
{
    return active_pd_contract_current_ma != 0 &&
           STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE && !is_dc_power_mode() &&
           task_uses_input_power(&charger_runtime_state) && input_mv >= B6NEO_INPUT_PRESENT_THRESHOLD_MV &&
           input_mv >= STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv && input_mv <= B6NEO_DC_INPUT_MAXIMUM_MV;
}

static uint32_t active_task_power_budget_mw(const charger_runtime_measurements_t* runtime)
{
    return task_uses_input_power(runtime) ? charger_power_budget_mw : B6NEO_DISCHARGE_POWER_BUDGET_MW;
}

static bool task_uses_input_power(const charger_runtime_measurements_t* runtime)
{
    return runtime->output_mode != CHARGER_OUTPUT_DISCHARGE &&
           (runtime->output_mode != CHARGER_OUTPUT_IDLE || !is_battery_discharge_task_selected());
}

static uint32_t available_output_power_mw(uint32_t budget_mw, const charger_runtime_measurements_t* runtime)
{
    const uint32_t derating_mw = runtime->temperature_power_derating_mw;
    return budget_mw > derating_mw ? budget_mw - derating_mw : 0;
}

/* Convert mW / mV to mA, or mW / mA to mV. */
static uint32_t power_limited_output_value(uint32_t available_power_mw, uint16_t feedback_value)
{
    return feedback_value != 0 ? (available_power_mw * 1000u) / feedback_value : 0;
}

bool charger_output_is_power_limited(void)
{
    const charger_runtime_measurements_t* runtime  = &charger_runtime_state;
    const primary_settings_record_t*      settings = &STOCK_PRIMARY_SETTINGS;
    if (settings->fields.task.active_mode != BATTERY_TASK_ACTIVE || charger_fault_is_active())
    {
        return false;
    }

    const uint32_t available_mw = available_output_power_mw(active_task_power_budget_mw(runtime), runtime);
    const bool     dc_power     = is_dc_power_mode();
    uint16_t       voltage_mv   = runtime->output_voltage_mv;
    uint16_t       requested_ma;
    uint16_t       measured_ma;

    if (dc_power)
    {
        if (is_smoke_stopper_mode() ||
            (runtime->task_state != DC_OUTPUT_RAMP && runtime->task_state != DC_OUTPUT_REGULATE))
        {
            return false;
        }
        voltage_mv  = settings->fields.dc_output_voltage_mv;
        measured_ma = runtime->charge_current_ma;
        if (runtime->task_state == DC_OUTPUT_REGULATE && dc_power_regulation_mode == DC_POWER_CONSTANT_VOLTAGE)
        {
            /* Regulated DC applies its power ceiling to voltage in CV, except at or below 500 mA. */
            return runtime->balance_connected != 1 && measured_ma > B6NEO_DC_CV_POWER_LIMIT_ABOVE_MA &&
                   power_limited_output_value(available_mw, measured_ma) < voltage_mv;
        }
        requested_ma = settings->fields.saved_dc_current_target_ma;
    }
    else if (runtime->output_mode == CHARGER_OUTPUT_DISCHARGE &&
             runtime->task_state == BATTERY_TASK_PHASE_REGULATE_DISCHARGE)
    {
        requested_ma = settings->fields.task_discharge_current_ma;
        measured_ma  = runtime->discharge_current_ma;
    }
    else if (runtime->output_mode == CHARGER_OUTPUT_CHARGE &&
             runtime->task_state == BATTERY_TASK_PHASE_REGULATE_CHARGE &&
             (charge_feedback_phase == OUTPUT_FEEDBACK_CURRENT_CONTROL ||
              charge_feedback_phase == OUTPUT_FEEDBACK_VOLTAGE_LIMIT))
    {
        requested_ma = is_nickel_chemistry_selected() && charge_feedback_phase == OUTPUT_FEEDBACK_CURRENT_CONTROL
                           ? 200
                           : settings->fields.task_charge_current_ma;
        measured_ma  = runtime->charge_current_ma;
    }
    else
    {
        return false;
    }

    const uint32_t limit_ma = power_limited_output_value(available_mw, voltage_mv);
    /* Allow 5% for measurement and regulation tolerance. During a voltage taper the current request can fall further. */
    const uint32_t near_limit_ma = limit_ma - limit_ma / 20u;
    return limit_ma != 0 && limit_ma < requested_ma && measured_ma >= near_limit_ma &&
           (dc_power || charger_output_request.current_ma >= near_limit_ma);
}

bool charger_output_is_thermally_derated(void)
{
    return STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE &&
           charger_runtime_state.temperature_power_derating_mw != 0 &&
           charger_runtime_state.output_mode != CHARGER_OUTPUT_IDLE && !is_smoke_stopper_mode() &&
           !charger_fault_is_active();
}

/* 0x0801DE1C - Start the discharge leg of a NiMH/NiCd cycle. Select the 10 kHz PWM profile, reset discharge feedback
 * state, start TIM1, assert PB5 (B6NEO_OUTPUT_ENABLE_PIN) and set a 10 ms service interval. The caller supplies the
 * cutoff and moves the runtime state to 3. */
void start_nickel_cycle_discharge(void)

{

    set_output_pwm_period_profile(OUTPUT_PWM_PROFILE_10_KHZ);
    charger_runtime_state.output_pwm_compare            = 0;
    charger_runtime_state.temperature_power_derating_mw = 0;
    charger_runtime_state.charge_capacity_mah           = 0;
    charger_runtime_state.discharge_capacity_mah        = 0;
    charger_runtime_state.balance_connected_at_start    = charger_runtime_state.balance_connected;
    charge_feedback_phase                               = OUTPUT_FEEDBACK_CURRENT_CONTROL;
    update_charge_pack_voltage_ceiling(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
    charger_runtime_state.output_mode = CHARGER_OUTPUT_DISCHARGE;
    charger_runtime_state.task_status = CHARGER_TASK_STATUS_IDLE;
    start_output_pwm_channels();
    enable_output_power_stage();
    battery_task_interval_ms = 10;
    return;
}

static bool service_discharge_and_stop_at_cutoff(charger_runtime_measurements_t*  runtime,
                                                 const primary_settings_record_t* settings)
{
    int cutoff_reached;

    cutoff_reached = update_discharge_current_request(runtime, settings);
    if (cutoff_reached != 0)
    {
        disable_pb5_and_clear_output_pwm();
        runtime->task_state = BATTERY_TASK_PHASE_STOPPED;
    }
    return cutoff_reached != 0;
}

void step_battery_discharge_task(void)

{
    battery_task_phase_t discharge_state;
    int                  resistance_test_ended;

    discharge_state = (battery_task_phase_t)charger_runtime_state.task_state;
    if (discharge_state == BATTERY_TASK_PHASE_MEASURE_RESISTANCE)
    {
        resistance_test_ended = step_internal_resistance_test(&charger_runtime_state);
        if (resistance_test_ended != 0)
        {
            charger_runtime_state.task_state = BATTERY_TASK_PHASE_WAIT_FOR_OUTPUT;
            discharge_relay_enabled_ms       = HAL_GetTick();
            enable_output_power_stage();
        }
    }
    else if (discharge_state < BATTERY_TASK_PHASE_WAIT_FOR_OUTPUT)
    {
        if (discharge_state == BATTERY_TASK_PHASE_PREPARE)
        {
            const primary_settings_record_t* settings = &STOCK_PRIMARY_SETTINGS;
            charger_runtime_measurements_t*  runtime  = &charger_runtime_state;
            if (settings->fields.task.task_mode == BATTERY_TASK_DISCHARGE_KILL &&
                settings->fields.task_cell_target_mv != 0)
            {
                update_charge_pack_voltage_ceiling(runtime, settings);
                const bool at_cutoff =
                    runtime->balance_connected
                        ? runtime->cells.max_mv <= settings->fields.task_cell_target_mv
                        : runtime->output_voltage_mv <= charger_output_request.pack_voltage_ceiling_mv;
                if (at_cutoff)
                {
                    runtime->task_state = BATTERY_TASK_PHASE_STOPPED;
                    return;
                }
            }
            prepare_internal_resistance_test();
            charger_runtime_state.output_mode = CHARGER_OUTPUT_DISCHARGE;
        }
        else if (discharge_state == BATTERY_TASK_PHASE_REGULATE_DISCHARGE)
        {
            service_discharge_and_stop_at_cutoff(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
        }
    }
    else if (discharge_state == BATTERY_TASK_PHASE_WAIT_FOR_OUTPUT)
    {
        const int32_t relay_settling_ms = elapsed_hal_ticks(discharge_relay_enabled_ms);
        if (400 < relay_settling_ms)
        {
            start_battery_discharge_output(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
            charger_runtime_state.task_state = BATTERY_TASK_PHASE_REGULATE_DISCHARGE;
        }
    }
    else if (discharge_state == BATTERY_TASK_PHASE_STOPPED)
    {
        STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_INACTIVE;
    }
    return;
}

static bool update_discharge_current_request(charger_runtime_measurements_t*  runtime,
                                             const primary_settings_record_t* settings)
{
    uint16_t cutoff_voltage_mv;
    uint16_t measured_voltage_mv;
    uint8_t  cutoff_sample_count;
    int      cutoff_result;
    unsigned budget_current_ma;
    unsigned target_current_ma;

    if (runtime->balance_connected == 1)
    {
        runtime->balance_mode = BALANCE_MODE_ABOVE_TARGET;
    }
    else
    {
        runtime->balance_mode = BALANCE_MODE_OFF;
    }
    budget_current_ma = power_limited_output_value(available_output_power_mw(B6NEO_DISCHARGE_POWER_BUDGET_MW, runtime),
                                                   runtime->output_voltage_mv);
    if (budget_current_ma < settings->fields.task_discharge_current_ma)
    {
        target_current_ma = (uint16_t)budget_current_ma;
    }
    else
    {
        target_current_ma = (unsigned)settings->fields.task_discharge_current_ma;
    }
    power_limited_discharge_current_ma = target_current_ma;
    const bool kill_mode               = settings->fields.task.task_mode == BATTERY_TASK_DISCHARGE_KILL;
    if (is_zero_volt_discharge_kill(settings))
    {
        /* The 0 V setting uses only main-terminal current and the discharge power limit. */
        charger_output_request.current_ma = (uint16_t)target_current_ma;
        return false;
    }
    if (charge_feedback_phase == OUTPUT_FEEDBACK_CURRENT_CONTROL)
    {
        charger_output_request.current_ma = (uint16_t)target_current_ma;
        if (runtime->balance_connected == 0)
        {
            const int taper_threshold_mv = (int)charger_output_request.pack_voltage_ceiling_mv -
                                           (kill_mode ? 0 : settings->fields.task.configured_series_cells * 10);
            if ((int)runtime->output_voltage_mv < taper_threshold_mv)
            {
                cutoff_sample_count           = discharge_cutoff_sample_count;
                discharge_cutoff_sample_count = discharge_cutoff_sample_count + 1;
                if (4 < cutoff_sample_count)
                {
                    charge_feedback_phase = OUTPUT_FEEDBACK_VOLTAGE_LIMIT;
                }
            }
            else
            {
                discharge_cutoff_sample_count = 0;
            }
        }
        else if (runtime->cells.min_mv < settings->fields.task_cell_target_mv)
        {
            cutoff_sample_count           = discharge_cutoff_sample_count;
            discharge_cutoff_sample_count = discharge_cutoff_sample_count + 1;
            if (4 < cutoff_sample_count)
            {
                charge_feedback_phase = OUTPUT_FEEDBACK_VOLTAGE_LIMIT;
            }
        }
        else
        {
            discharge_cutoff_sample_count = 0;
        }
    }
    else if (charge_feedback_phase == OUTPUT_FEEDBACK_VOLTAGE_LIMIT)
    {
        if (runtime->balance_connected == 0)
        {
            cutoff_voltage_mv   = charger_output_request.pack_voltage_ceiling_mv;
            measured_voltage_mv = runtime->output_voltage_mv;
        }
        else
        {
            cutoff_voltage_mv   = settings->fields.task_cell_target_mv;
            measured_voltage_mv = runtime->cells.min_mv;
        }
        if (cutoff_voltage_mv < measured_voltage_mv)
        {
            charger_output_request.current_ma = charger_output_request.current_ma + 10;
        }
        else if ((measured_voltage_mv < cutoff_voltage_mv) && (charger_output_request.current_ma > 50))
        {
            charger_output_request.current_ma = charger_output_request.current_ma - 20;
        }
        if (budget_current_ma < settings->fields.task_discharge_current_ma)
        {
            if (budget_current_ma < runtime->discharge_current_ma)
            {
                charge_feedback_phase = OUTPUT_FEEDBACK_CURRENT_CONTROL;
            }
        }
        else if (settings->fields.task_discharge_current_ma < runtime->discharge_current_ma)
        {
            charge_feedback_phase = OUTPUT_FEEDBACK_CURRENT_CONTROL;
        }
        if (runtime->elapsed_seconds < 5)
        {
            return 0;
        }
        if (runtime->discharge_current_ma < 200)
        {
            cutoff_result = check_battery_voltage_cutoff(runtime, settings, BATTERY_CONDITION_DISCHARGE);
            if (cutoff_result == BATTERY_CUTOFF_PENDING)
            {
                if (runtime->charge_termination_sample_count != 0)
                {
                    runtime->charge_termination_sample_count = runtime->charge_termination_sample_count + -1;
                }
            }
            else
            {
                cutoff_sample_count                      = runtime->charge_termination_sample_count + 1;
                runtime->charge_termination_sample_count = cutoff_sample_count;
                if (100 < cutoff_sample_count)
                {
                    runtime->charge_termination_sample_count = 0;
                    return 1;
                }
            }
        }
    }
    return 0;
}

static void start_battery_discharge_output(charger_runtime_measurements_t*  runtime,
                                           const primary_settings_record_t* settings)
{

    initialize_battery_output_feedback(runtime, settings);
    charger_output_request.current_ma = 100;
    charger_runtime_state.output_mode = CHARGER_OUTPUT_DISCHARGE;
    charger_runtime_state.task_status = CHARGER_TASK_STATUS_IDLE;
    start_output_pwm_channels();
    enable_output_power_stage();
    battery_task_interval_ms = 10;
    return;
}

/* 0x0800DA5C - Validate and arm one standalone resistance measurement. */
void try_start_battery_meter_resistance_test(lv_obj_t* parent, bool report_missing_pack)
{
    if (!charger_outputs_are_idle())
    {
        if (report_missing_pack)
        {
            battery_meter_fault_dialog =
                build_output_validation_fault_dialog(parent, CHARGER_FAULT_RESISTANCE_TEST_OUTPUT_BUSY);
        }
        return;
    }

    check_reversed_output_polarity_before_start();
    const charger_fault_code_t fault = validate_standalone_resistance_test();
    if (fault != CHARGER_FAULT_NONE)
    {
        if (report_missing_pack || charger_runtime_state.output_voltage_mv > 800)
        {
            battery_meter_fault_dialog = build_output_validation_fault_dialog(parent, fault);
            lv_mbox_stop_auto_close(battery_meter_fault_dialog);
        }
        return;
    }

    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    if (charger_outputs_are_idle() && !charger_fault_is_active())
    {
        stop_charger_output_and_clear_mode();
        input_supply_baseline_mv                       = charger_input_state.input_voltage_mv;
        charger_runtime_state.task_status              = CHARGER_TASK_STATUS_IDLE;
        charger_runtime_state.output_mode              = CHARGER_OUTPUT_RESISTANCE_TEST;
        battery_meter_test_status                      = BATTERY_METER_TEST_RUNNING;
        STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_ACTIVE;
        request_three_tone_sequence();
    }
    __set_PRIMASK(interrupt_mask);
}

static charger_fault_code_t validate_standalone_resistance_test(void)
{
    const charger_fault_code_t fatal_fault = charger_fatal_fault();
    if (fatal_fault != CHARGER_FAULT_NONE)
    {
        return fatal_fault;
    }
    if (charger_input_state.fault_code != CHARGER_FAULT_NONE)
    {
        return charger_input_state.fault_code;
    }
    if (charger_control_state.fault_code != CHARGER_FAULT_NONE)
    {
        return charger_control_state.fault_code;
    }
    if (!adc_scan_is_ready())
    {
        return CHARGER_FAULT_ADC_ACQUISITION;
    }

    const uint16_t pack_mv = charger_runtime_state.output_voltage_mv;
    if (pack_mv < 3500 || (charger_runtime_state.detected_series_cells != 0 &&
                           abs((int)charger_runtime_state.cell_voltage_sum_mv - pack_mv) > 1000))
    {
        return CHARGER_FAULT_CONNECTION_BREAK;
    }
    if (pack_mv > B6NEO_BATTERY_PACK_MAXIMUM_MV)
    {
        return CHARGER_FAULT_BATTERY_TYPE;
    }

    const uint16_t input_mv = charger_input_state.input_voltage_mv;
    if (input_mv > B6NEO_DC_INPUT_MAXIMUM_MV)
    {
        return CHARGER_FAULT_MAXIMUM_INPUT_VOLTAGE;
    }
    if (!usb_pd_reports_input_ready() && input_mv < STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv)
    {
        return CHARGER_FAULT_MINIMUM_INPUT_VOLTAGE;
    }
    if (charger_power_budget_mw == 0)
    {
        return CHARGER_FAULT_NO_AVAILABLE_POWER;
    }
    return CHARGER_FAULT_NONE;
}

static void service_balance_discharge_pwm(void)

{
    uint32_t cell_index;
    uint32_t selected_cell_voltage_sum_mv;
    uint32_t selected_cell_count;

    if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE &&
        is_zero_volt_discharge_kill(&STOCK_PRIMARY_SETTINGS))
    {
        charger_runtime_state.balance_mode = BALANCE_MODE_OFF;
    }
    balance_pwm_phase = balance_pwm_phase + 1;
    if (balance_pwm_phase >= 100)
    {
        balance_pwm_phase = 0;
        balance_scan_step = balance_scan_step + 1;
        if (balance_scan_step >= 12)
        {
            balance_scan_step = 0;
        }
        charger_session_totals.balance_power_adjustment_uw = balance_power_sum_uw / 100;
        balance_power_sum_uw                               = 0;
    }
    if (charger_runtime_state.balance_mode == BALANCE_MODE_OFF_4)
    {
        skip_balance_cell_scan = 1;
    }
    else if (charger_runtime_state.balance_pwm_threshold_percent < balance_pwm_phase)
    {
        if (charger_runtime_state.balance_mode == BALANCE_MODE_OFF)
        {
            skip_balance_cell_scan   = 0;
            balance_output_cell_mask = 0;
        }
        else
        {
            skip_balance_cell_scan = 1;
            if ((charger_runtime_state.balance_cell_mask != 0) &&
                (charger_runtime_state.balance_mode == BALANCE_MODE_ABOVE_TARGET))
            {
                const float midpoint_cell_mv =
                    (charger_runtime_state.cells.max_mv + charger_runtime_state.cells.min_mv) / 2.0f;
                const float balance_current_ma          = midpoint_cell_mv / 7.5f;
                const float charge_per_tick_ma_seconds  = balance_current_ma * 0.01f;
                const float effective_charge_ma_seconds = (float)(charge_per_tick_ma_seconds * 0.7);
                charger_session_totals.balance_capacity_remainder_ma_seconds += effective_charge_ma_seconds;
                charger_session_totals.capacity_remainder_ma_seconds += effective_charge_ma_seconds;
                selected_cell_voltage_sum_mv = 0;
                selected_cell_count          = 0;
                for (cell_index = 0; cell_index < charger_runtime_state.detected_series_cells; ++cell_index)
                {
                    if (((unsigned)charger_runtime_state.balance_cell_mask & 1 << cell_index) != 0)
                    {
                        selected_cell_voltage_sum_mv = (uint16_t)(selected_cell_voltage_sum_mv +
                                                                  charger_runtime_state.cells.measured_mv[cell_index]);
                        ++selected_cell_count;
                    }
                }
                if (selected_cell_count != 0)
                {
                    const uint32_t mean_cell_mv            = selected_cell_voltage_sum_mv / selected_cell_count;
                    const float    mean_balance_current_ma = mean_cell_mv / 7.5f;
                    const float    balance_power_uw        = mean_balance_current_ma * selected_cell_voltage_sum_mv;
                    balance_power_sum_uw                   = (uint32_t)(balance_power_sum_uw + balance_power_uw);
                }
            }
            balance_output_cell_mask = charger_runtime_state.balance_cell_mask;
        }
    }
    else
    {
        balance_output_cell_mask = 0;
        if (charger_runtime_state.balance_mode == BALANCE_MODE_OFF)
        {
            charger_runtime_state.balance_cell_mask = 0;
        }
        else if (charger_runtime_state.balance_mode == BALANCE_MODE_EQUALIZE)
        {
            const battery_task_settings_prefix_t* task      = &STOCK_PRIMARY_SETTINGS.fields.task;
            const lithium_task_mode_t             task_mode = (lithium_task_mode_t)task->task_mode;
            balance_requested_cell_mask                     = 0;
            for (cell_index = 0; cell_index < charger_runtime_state.detected_series_cells; ++cell_index)
            {
                if (balance_minimum_cell_mv[task->chemistry] < charger_runtime_state.cells.measured_mv[cell_index] ||
                    task_mode == LITHIUM_TASK_STORAGE || task_mode == LITHIUM_TASK_DISCHARGE ||
                    task->task_mode == BATTERY_TASK_DISCHARGE_KILL)
                {
                    if ((charger_runtime_state.cells.min_mv + B6NEO_BALANCE_CELL_START_ABOVE_MIN_MV <
                         (unsigned)charger_runtime_state.cells.measured_mv[cell_index]) ||
                        (STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv + B6NEO_BALANCE_CELL_ABOVE_TARGET_MV <
                         (unsigned)charger_runtime_state.cells.measured_mv[cell_index]))
                    {
                        balance_requested_cell_mask |= (uint8_t)(1u << cell_index);
                    }
                    else if ((unsigned)charger_runtime_state.cells.measured_mv[cell_index] <
                             charger_runtime_state.cells.min_mv + B6NEO_BALANCE_CELL_STOP_ABOVE_MIN_MV)
                    {
                        balance_requested_cell_mask &= (uint8_t)~(1u << cell_index);
                    }
                }
                else
                {
                    balance_requested_cell_mask &= (uint8_t)~(1u << cell_index);
                }
            }
            for (cell_index = (unsigned)charger_runtime_state.detected_series_cells; cell_index < 6; ++cell_index)
            {
                balance_requested_cell_mask &= (uint8_t)~(1u << cell_index);
            }
            charger_runtime_state.balance_cell_mask = balance_requested_cell_mask;
        }
        else if (charger_runtime_state.balance_mode == BALANCE_MODE_ABOVE_TARGET)
        {
            balance_requested_cell_mask = 0;
            for (cell_index = 0; cell_index < charger_runtime_state.detected_series_cells; ++cell_index)
            {
                if (STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv <
                    charger_runtime_state.cells.measured_mv[cell_index])
                {
                    balance_requested_cell_mask |= (uint8_t)(1u << cell_index);
                }
                else if ((int)(unsigned)charger_runtime_state.cells.measured_mv[cell_index] <
                         (int)(STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv - 4))
                {
                    balance_requested_cell_mask &= (uint8_t)~(1u << cell_index);
                }
            }
            for (cell_index = (unsigned)charger_runtime_state.detected_series_cells; cell_index < 6; ++cell_index)
            {
                balance_requested_cell_mask &= (uint8_t)~(1u << cell_index);
            }
            charger_runtime_state.balance_cell_mask = balance_requested_cell_mask;
        }
        else if (charger_runtime_state.balance_mode == BALANCE_MODE_SCAN_CELL)
        {
            charger_runtime_state.balance_cell_mask = (uint8_t)(1u << (balance_scan_step >> 1));
        }
        skip_balance_cell_scan = 0;
    }
    set_balance_discharge_mask(balance_output_cell_mask);
}

/* 0x0800DEDC - Set the inverse PWM threshold used by the balance bleed service. */
static void update_balance_discharge_duty(const volatile charger_control_status_t* control,
                                          charger_runtime_measurements_t*          runtime,
                                          const primary_settings_record_t*         settings)
{
    if (settings->fields.task.active_mode == BATTERY_TASK_INACTIVE)
    {
        balance_discharge_duty_boost        = 0;
        balance_discharge_threshold_trim    = 0;
        balance_discharge_current_offset_ma = 0;
    }

    if (runtime->output_mode == CHARGER_OUTPUT_DISCHARGE)
    {
        uint16_t requested_current_ma = settings->fields.task_discharge_current_ma;
        if ((requested_current_ma > power_limited_discharge_current_ma && runtime->housekeeping_seconds > 3 &&
             runtime->discharge_current_ma > 100) ||
            charge_feedback_phase == OUTPUT_FEEDBACK_VOLTAGE_LIMIT)
        {
            /* Use the current lost to the power limit, then trim against measured current. */
            uint32_t current_shortfall_ma = requested_current_ma - power_limited_discharge_current_ma;
            balance_discharge_duty_boost  = (uint32_t)((double)current_shortfall_ma * 0.1);
            if (balance_discharge_duty_boost > BALANCE_DISCHARGE_BOOST_LIMIT)
            {
                balance_discharge_duty_boost = BALANCE_DISCHARGE_BOOST_LIMIT;
            }
            runtime->balance_pwm_threshold_percent = (uint8_t)(100u - balance_discharge_duty_boost);
            balance_compensated_current_ma =
                (uint16_t)(runtime->discharge_current_ma + balance_discharge_current_offset_ma);

            if (balance_compensated_current_ma < requested_current_ma)
            {
                if (--balance_discharge_threshold_trim < -BALANCE_DISCHARGE_ADJUSTMENT_LIMIT)
                {
                    balance_discharge_threshold_trim = -BALANCE_DISCHARGE_ADJUSTMENT_LIMIT;
                }
                balance_discharge_current_offset_ma += 10;
            }
            else
            {
                balance_discharge_current_offset_ma -= 10;
                if (++balance_discharge_threshold_trim > BALANCE_DISCHARGE_ADJUSTMENT_LIMIT)
                {
                    balance_discharge_threshold_trim = BALANCE_DISCHARGE_ADJUSTMENT_LIMIT;
                }
            }
            runtime->balance_pwm_threshold_percent += (uint8_t)balance_discharge_threshold_trim;
        }
        else
        {
            runtime->balance_pwm_threshold_percent = 100;
        }
    }
    else
    {
        uint16_t max_cell_mv = runtime->cells.max_mv;
        /* The stock soft-float divide returns zero for a zero divisor. */
        float utilization = 0.0f;
        if (max_cell_mv != 0)
        {
            float reference_current_ma = (float)max_cell_mv / 7.5f;
            utilization                = ((float)runtime->charge_current_ma / reference_current_ma) * 100.0f;
        }
        balance_charge_current_utilization = (uint16_t)(uint32_t)utilization;
        if (balance_charge_current_utilization > BALANCE_CHARGE_UTILIZATION_LIMIT)
        {
            balance_charge_current_utilization = BALANCE_CHARGE_UTILIZATION_LIMIT;
        }
        runtime->balance_pwm_threshold_percent = 0;
        if ((int32_t)max_cell_mv - runtime->cells.min_mv <= 30)
        {
            runtime->balance_pwm_threshold_percent = (uint8_t)(100u - balance_charge_current_utilization);
        }
    }

    runtime->balance_temperature_penalty = 0;
    if (control->board_temperature_tenths_c > BALANCE_THERMAL_START_TENTHS)
    {
        runtime->balance_temperature_penalty =
            (uint8_t)((control->board_temperature_tenths_c - BALANCE_THERMAL_START_TENTHS) / 3);
        if (runtime->balance_temperature_penalty > BALANCE_THERMAL_PENALTY_LIMIT)
        {
            runtime->balance_temperature_penalty = BALANCE_THERMAL_PENALTY_LIMIT;
        }
    }
    /* Stock adds the penalty in an eight-bit field before clamping the result. */
    runtime->balance_pwm_threshold_percent += runtime->balance_temperature_penalty;
    if (runtime->balance_pwm_threshold_percent < BALANCE_MIN_PWM_THRESHOLD)
    {
        runtime->balance_pwm_threshold_percent = BALANCE_MIN_PWM_THRESHOLD;
    }
    if (runtime->balance_pwm_threshold_percent > BALANCE_MAX_PWM_THRESHOLD)
    {
        runtime->balance_pwm_threshold_percent = BALANCE_MAX_PWM_THRESHOLD;
    }
}

static void update_discharge_current_pwm(charger_runtime_measurements_t* runtime, int requested_ma, int measured_ma)
{
    if (runtime->output_voltage_mv == 0 && is_zero_volt_discharge_kill(&STOCK_PRIMARY_SETTINGS))
    {
        /* Leave the task armed without winding up the current controller against a zero reading. */
        if (runtime->output_pwm_compare != 0)
        {
            runtime->output_pwm_compare = 0;
            clear_output_pwm_compares();
        }
        return;
    }
    if (measured_ma < requested_ma - 10)
    {
        if (runtime->task_state == BATTERY_TASK_PHASE_MEASURE_RESISTANCE)
        {
            if (runtime->output_voltage_mv < 16000)
            {
                runtime->output_pwm_compare = (int16_t)runtime->output_pwm_compare + 10;
            }
            else
            {
                runtime->output_pwm_compare = (int16_t)runtime->output_pwm_compare + 5;
            }
        }
        else
        {
            runtime->output_pwm_compare = (int16_t)runtime->output_pwm_compare + 1;
        }
    }
    else if ((measured_ma > requested_ma + 50) && ((int16_t)runtime->output_pwm_compare != 0))
    {
        runtime->output_pwm_compare = (int16_t)runtime->output_pwm_compare + -1;
    }
    if (output_pwm_state.compare_limit_ticks < runtime->output_pwm_compare)
    {
        runtime->output_pwm_compare = output_pwm_state.compare_limit_ticks;
    }
    else if (runtime->output_pwm_compare < 30)
    {
        runtime->output_pwm_compare = 30;
    }
    write_output_pwm_compares(OUTPUT_PWM_DIRECT_COMPARE, 0, runtime->output_pwm_compare);
    return;
}

/* 0x0800E244 - Use measured current to adjust the PWM command and update TIM1 compares. Called via
 *
 * dispatch_output_feedback after ADC current calibration. */
static void
update_charge_current_pwm(charger_runtime_measurements_t* runtime, uint8_t* pwm_mode, int requested_ma, int measured_ma)
{
    uint8_t* compare_limit_samples;
    int      dc_power_mode;
    uint16_t boost_compare;
    uint16_t buck_compare;

    buck_compare  = 0;
    boost_compare = 0;
    if ((measured_ma < requested_ma - 10) && (runtime->output_pwm_compare <= output_pwm_state.compare_limit_ticks))
    {
        runtime->output_pwm_compare = (int16_t)runtime->output_pwm_compare + 1;
    }
    else if ((measured_ma > requested_ma + 50) && (runtime->output_pwm_compare > 30))
    {
        runtime->output_pwm_compare = (int16_t)runtime->output_pwm_compare + -1;
    }
    compare_limit_samples = dc_pwm_compare_limit_samples;
    if (output_pwm_state.compare_limit_ticks < runtime->output_pwm_compare)
    {
        dc_pwm_compare_limit_samples[1] = 0;
        runtime->output_pwm_compare     = output_pwm_state.compare_limit_ticks;
        *compare_limit_samples          = *compare_limit_samples + 1;
        if ((*compare_limit_samples > 20) && (*pwm_mode == OUTPUT_PWM_BUCK))
        {
            dc_power_mode = is_dc_power_mode();
            if ((dc_power_mode == 0) || ((unsigned)STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv <=
                                         ((unsigned)charger_input_state.input_voltage_mv * 12) / 10))
            {
                *pwm_mode = OUTPUT_PWM_BOOST;
            }
            else
            {
                *pwm_mode = OUTPUT_PWM_BOOST;
            }
            runtime->output_pwm_compare = 30;
        }
    }
    else if (*pwm_mode == OUTPUT_PWM_BUCK)
    {
        if (runtime->output_pwm_compare <= 30)
        {
            dc_pwm_compare_limit_samples[0] = 0;
            compare_limit_samples[1]        = 0;
            runtime->output_pwm_compare     = 30;
        }
    }
    else if (*pwm_mode == OUTPUT_PWM_BOOST)
    {
        if (runtime->output_pwm_compare <= 30)
        {
            dc_pwm_compare_limit_samples[0] = 0;
            runtime->output_pwm_compare     = 30;
            compare_limit_samples[1]        = compare_limit_samples[1] + 1;
            if (1 < compare_limit_samples[1])
            {
                *pwm_mode                   = OUTPUT_PWM_BUCK;
                runtime->output_pwm_compare = output_pwm_state.compare_limit_ticks;
            }
        }
        else if ((int16_t)runtime->output_pwm_compare == 0)
        {
            dc_pwm_compare_limit_samples[0] = 0;
            runtime->output_pwm_compare     = 0;
            compare_limit_samples[1]        = compare_limit_samples[1] + 1;
            if (1 < compare_limit_samples[1])
            {
                *pwm_mode                   = OUTPUT_PWM_BUCK;
                runtime->output_pwm_compare = output_pwm_state.compare_limit_ticks;
            }
        }
    }
    else
    {
        dc_pwm_compare_limit_samples[1] = 0;
        compare_limit_samples[1]        = 0;
    }
    if (*pwm_mode == OUTPUT_PWM_BUCK)
    {
        buck_compare = runtime->output_pwm_compare;
    }
    else
    {
        boost_compare = runtime->output_pwm_compare;
    }
    if ((charge_feedback_phase == OUTPUT_FEEDBACK_RECOVERY_PROBE) && (100 < boost_compare))
    {
        boost_compare = 100;
    }
    write_output_pwm_compares(*pwm_mode, buck_compare, boost_compare);
    return;
}

/* 0x0800E740 - Compute the pack voltage ceiling from the cell target and configured count. Add 5 mV per cell, or 10 mV
 * per cell for a multi-cell pack without balance feedback. */
static void update_charge_pack_voltage_ceiling(charger_runtime_measurements_t*  runtime,
                                               const primary_settings_record_t* settings)
{
    if (settings->fields.task.task_mode == BATTERY_TASK_DISCHARGE_KILL)
    {
        const uint32_t cutoff_mv =
            (uint32_t)settings->fields.task.configured_series_cells * settings->fields.task_cell_target_mv;
        charger_output_request.pack_voltage_ceiling_mv = cutoff_mv > UINT16_MAX ? UINT16_MAX : (uint16_t)cutoff_mv;
        return;
    }
    if (runtime->balance_connected == 0)
    {
        if (settings->fields.task.configured_series_cells == 1)
        {
            charger_output_request.pack_voltage_ceiling_mv = (int16_t)settings->fields.task_cell_target_mv + 5;
        }
        else
        {
            charger_output_request.pack_voltage_ceiling_mv = (uint16_t)settings->fields.task.configured_series_cells *
                                                             ((int16_t)settings->fields.task_cell_target_mv + 10);
        }
    }
    else
    {
        charger_output_request.pack_voltage_ceiling_mv = (uint16_t)settings->fields.task.configured_series_cells *
                                                         ((int16_t)settings->fields.task_cell_target_mv + 5);
    }
    return;
}

/* 0x0800F400 - Set fault 6 for Capacity Limit or 7 for Time Limit when enabled. */
static void check_session_capacity_and_time_limits(volatile charger_input_status_t*      input,
                                                   const secondary_settings_record_t*    settings,
                                                   const charger_runtime_measurements_t* runtime)
{
    if (runtime->task_state != BATTERY_TASK_PHASE_PREPARE && input->fault_code == CHARGER_FAULT_NONE)
    {
        if ((runtime->charge_capacity_mah >= settings->fields.capacity_limit_mah ||
             runtime->discharge_capacity_mah >= settings->fields.capacity_limit_mah) &&
            settings->fields.capacity_limit_enabled != 0)
        {
            input->fault_code = CHARGER_FAULT_CAPACITY_LIMIT;
        }
        /* The timer fault takes precedence when both limits are reached on one tick. */
        if (settings->fields.safety_timer_enabled != 0 &&
            runtime->elapsed_seconds >= settings->fields.safety_timer_minutes * 60u)
        {
            input->fault_code = CHARGER_FAULT_TIME_LIMIT;
        }
    }
}

/* 0x0800FA4C - Process charge/discharge status transitions into complete (0xAA) or terminal (0xFE). Latch the status
 * and snapshot the final pack/cell voltages. Terminal state also requests output shutdown. The standalone Battery Meter
 * test handles its own completion in step_battery_meter_resistance_test. */
static void service_battery_task_completion(charger_output_mode_t output_mode)

{
    uint16_t terminal_cell_sum_mv;
    unsigned cell_index;

    terminal_cell_sum_mv = 0;
    if ((charger_runtime_state.task_state == BATTERY_TASK_PHASE_STOPPED) ||
        ((charger_runtime_state.task_state == BATTERY_TASK_PHASE_COMPLETE &&
          (previous_battery_task_state != BATTERY_TASK_PHASE_COMPLETE))))
    {
        charger_runtime_state.task_status = charger_runtime_state.task_state;
        if (charger_runtime_state.task_state == BATTERY_TASK_PHASE_STOPPED)
        {
            output_mode = stop_charger_output_and_clear_mode();
        }
        if (previous_battery_task_state != BATTERY_TASK_PHASE_COMPLETE)
        {
            request_completion_buzzer_sequence();
        }
        if ((STOCK_PRIMARY_SETTINGS.fields.task.chemistry <= BATTERY_CHEMISTRY_LIHV) &&
            (STOCK_PRIMARY_SETTINGS.fields.task.task_mode == LITHIUM_TASK_STORAGE))
        {
            charger_runtime_state.terminal_charge_percent = charger_runtime_state.estimated_charge_percent;
        }
        else if (output_mode == CHARGER_OUTPUT_CHARGE)
        {
            charger_runtime_state.terminal_charge_percent = 100;
        }
        else if (output_mode == CHARGER_OUTPUT_DISCHARGE)
        {
            charger_runtime_state.terminal_charge_percent = 0;
        }
        charger_runtime_state.terminal_pack_voltage_mv = charger_runtime_state.displayed_pack_voltage_mv;
        for (cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; ++cell_index)
        {
            charger_runtime_state.cells.terminal_snapshot_mv[cell_index] =
                charger_runtime_state.cells.measured_mv[cell_index];
        }
        if ((output_mode == CHARGER_OUTPUT_CHARGE) || (output_mode == CHARGER_OUTPUT_CHARGE_VARIANT_4))
        {
            if (charger_runtime_state.balance_connected == 1)
            {
                for (cell_index = 0; cell_index < (uint8_t)charger_runtime_state.detected_series_cells; ++cell_index)
                {
                    if (STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv <
                        charger_runtime_state.cells.terminal_snapshot_mv[cell_index])
                    {
                        charger_runtime_state.cells.terminal_snapshot_mv[cell_index] =
                            STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv;
                    }
                    terminal_cell_sum_mv =
                        charger_runtime_state.cells.terminal_snapshot_mv[cell_index] + terminal_cell_sum_mv;
                }
                charger_runtime_state.terminal_pack_voltage_mv = terminal_cell_sum_mv;
            }
            else if (!is_nickel_chemistry_selected() &&
                     (charger_output_request.pack_voltage_ceiling_mv < charger_runtime_state.terminal_pack_voltage_mv))
            {
                charger_runtime_state.terminal_pack_voltage_mv = charger_output_request.pack_voltage_ceiling_mv;
            }
        }
        else if (output_mode == CHARGER_OUTPUT_DISCHARGE)
        {
            if (charger_runtime_state.balance_connected == 1)
            {
                for (cell_index = 0; cell_index < (uint8_t)charger_runtime_state.detected_series_cells; ++cell_index)
                {
                    if (charger_runtime_state.cells.terminal_snapshot_mv[cell_index] <
                        STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv)
                    {
                        charger_runtime_state.cells.terminal_snapshot_mv[cell_index] =
                            STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv;
                    }
                    terminal_cell_sum_mv =
                        charger_runtime_state.cells.terminal_snapshot_mv[cell_index] + terminal_cell_sum_mv;
                }
                charger_runtime_state.terminal_pack_voltage_mv = terminal_cell_sum_mv;
            }
            else if (!is_nickel_chemistry_selected() &&
                     (charger_runtime_state.terminal_pack_voltage_mv < charger_output_request.pack_voltage_ceiling_mv))
            {
                charger_runtime_state.terminal_pack_voltage_mv =
                    (uint16_t)STOCK_PRIMARY_SETTINGS.fields.task.configured_series_cells *
                    (int16_t)STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv;
            }
        }
    }
    previous_battery_task_state = charger_runtime_state.task_state;
    return;
}

/* 0x0800FE70 - Check faults, then advance the chemistry-specific battery task. */
void step_battery_charge_discharge(void)

{
    const battery_task_settings_prefix_t* settings = &STOCK_PRIMARY_SETTINGS.fields.task;
    int                                   fault_code;

    fault_code = check_battery_task_faults(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS, false);
    if (fault_code != 0)
    {
        const bool task_completed = charger_runtime_state.task_status >= CHARGER_TASK_STATUS_COMPLETE;
        if (!task_completed)
        {
            charger_control_state.fault_code = (uint8_t)fault_code;
        }
        stop_charger_output_and_clear_mode();
        if (task_completed)
        {
            charger_runtime_state.task_state = BATTERY_TASK_PHASE_STOPPED;
        }
        return;
    }
    switch ((battery_chemistry_t)settings->chemistry)
    {
    case BATTERY_CHEMISTRY_LIPO:
    case BATTERY_CHEMISTRY_LI_ION:
    case BATTERY_CHEMISTRY_LIFE:
    case BATTERY_CHEMISTRY_LIHV:
        dispatch_lithium_task_mode();
        break;
    case BATTERY_CHEMISTRY_NIMH:
    case BATTERY_CHEMISTRY_NICD:
        dispatch_nickel_task_mode();
        break;
    case BATTERY_CHEMISTRY_LEAD_ACID:
        dispatch_lead_acid_task_mode();
    }
    return;
}

/* 0x0800FEE0 - Rate-limit battery task state updates using the configurable HAL-tick interval. */
void service_battery_task_control(void)

{

    if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE)
    {
        const int32_t task_service_elapsed_ms = elapsed_hal_ticks(last_battery_task_service_ms);
        /* Startup interval is 20 ms. Task state machines can change it. */
        if ((int)(unsigned)battery_task_interval_ms <= task_service_elapsed_ms)
        {
            last_battery_task_service_ms = HAL_GetTick();
            if (!is_dc_power_mode())
            {
                if (charger_runtime_state.output_mode == CHARGER_OUTPUT_RESISTANCE_TEST)
                {
                    /* Mode 5 is the standalone Battery Meter measurement. */
                    step_battery_meter_resistance_test();
                }
                else
                {
                    step_battery_charge_discharge();
                }
            }
        }
    }
    else
    {
        last_battery_task_service_ms = HAL_GetTick();
    }
    /* The stock caller leaves r0 implicit on several branches. Pass the output mode explicitly because the snapshot
     * selects charge or discharge. */
    service_battery_task_completion(charger_runtime_state.output_mode);
    return;
}

static battery_cutoff_result_t check_battery_voltage_cutoff(charger_runtime_measurements_t*  runtime,
                                                            const primary_settings_record_t* settings,
                                                            battery_condition_direction_t    direction)
{
    if (direction == BATTERY_CONDITION_CHARGE)
    {
        if (runtime->balance_connected == 0)
        {
            if (settings->fields.task.configured_series_cells == 1)
            {
                if (settings->fields.task_cell_target_mv < runtime->output_voltage_mv)
                {
                    return BATTERY_CUTOFF_REACHED;
                }
            }
            else if ((unsigned)settings->fields.task.configured_series_cells *
                         (settings->fields.task_cell_target_mv + 10) <
                     (unsigned)runtime->output_voltage_mv)
            {
                return BATTERY_CUTOFF_REACHED;
            }
        }
        else if (settings->fields.task.configured_series_cells == 1)
        {
            if (settings->fields.task_cell_target_mv < runtime->cells.min_mv)
            {
                return BATTERY_CUTOFF_REACHED;
            }
        }
        else if (settings->fields.task_cell_target_mv < runtime->cells.min_mv)
        {
            if ((unsigned)runtime->cells.max_mv <
                settings->fields.task_cell_target_mv + B6NEO_BALANCED_CUTOFF_SPREAD_MV)
            {
                return BATTERY_CUTOFF_REACHED;
            }
            return BATTERY_CUTOFF_WAIT_FOR_CELL_SPREAD;
        }
    }
    else if (runtime->balance_connected == 0)
    {
        if (runtime->output_voltage_mv <= charger_output_request.pack_voltage_ceiling_mv)
        {
            if ((unsigned)charger_output_request.pack_voltage_ceiling_mv * 3 >> 2 <
                (unsigned)runtime->output_voltage_mv)
            {
                return BATTERY_CUTOFF_REACHED;
            }
            charger_control_state.fault_code = CHARGER_FAULT_CONNECTION_BREAK;
        }
    }
    else if (runtime->cells.max_mv <= settings->fields.task_cell_target_mv)
    {
        return BATTERY_CUTOFF_REACHED;
    }
    return BATTERY_CUTOFF_PENDING;
}

/* 0x08010120 - Validate cell count, balance readings and pack voltage during startup and while running. */
static charger_fault_code_t check_battery_task_faults(const charger_runtime_measurements_t* runtime,
                                                      const primary_settings_record_t*      settings,
                                                      bool                                  startup_check)

{
    bool          skip_startup_check;
    const bool    kill_mode      = settings->fields.task.task_mode == BATTERY_TASK_DISCHARGE_KILL;
    const bool    terminal_only  = is_zero_volt_discharge_kill(settings);
    const uint8_t detected_cells = terminal_only ? 0 : runtime->detected_series_cells;

    /* Settings +2 is chemistry and +3 is the working cell count; +1 holds the count captured at task start. Runtime +2
     * is the detected balance count, +0x30 output mV and +0x4C summed cell mV. Persistent checks increment on a bad
     * reading and decrement toward zero on a good reading. Most trip at count 101. */
    if (settings->fields.task.chemistry <= BATTERY_CHEMISTRY_LIHV)
    { /* LiPo, Li-ion, LiFe, LiHV */
        if (detected_cells == 0 || detected_cells == settings->fields.task.working_series_cells)
        {
            if (task_fault_samples.detected_balance_count_mismatch != 0)
            {
                task_fault_samples.detected_balance_count_mismatch =
                    task_fault_samples.detected_balance_count_mismatch - 1;
            }
        }
        else
        {
            task_fault_samples.detected_balance_count_mismatch = task_fault_samples.detected_balance_count_mismatch + 1;
        }
        if (100 < task_fault_samples.detected_balance_count_mismatch)
        {
            task_fault_samples.detected_balance_count_mismatch = 0;
            return CHARGER_FAULT_CELL_COUNT;
        }
        if (settings->fields.task.configured_series_cells == settings->fields.task.working_series_cells)
        {
            if (task_fault_samples.configured_cell_count_change != 0)
            {
                task_fault_samples.configured_cell_count_change = task_fault_samples.configured_cell_count_change - 1;
            }
        }
        else
        {
            task_fault_samples.configured_cell_count_change = task_fault_samples.configured_cell_count_change + 1;
        }
        if (100 < task_fault_samples.configured_cell_count_change)
        {
            task_fault_samples.configured_cell_count_change = 0;
            return CHARGER_FAULT_CELL_COUNT;
        }
        const int pack_voltage_error_mv = (int)runtime->cell_voltage_sum_mv - runtime->output_voltage_mv;
        if (abs(pack_voltage_error_mv) <= 1500 || detected_cells == 0)
        {
            if (task_fault_samples.balance_sum_vs_output != 0)
            {
                task_fault_samples.balance_sum_vs_output = task_fault_samples.balance_sum_vs_output - 1;
            }
        }
        else
        {
            task_fault_samples.balance_sum_vs_output = task_fault_samples.balance_sum_vs_output + 1;
        }
        if (100 < task_fault_samples.balance_sum_vs_output)
        {
            task_fault_samples.balance_sum_vs_output = 0;
            return CHARGER_FAULT_CELL_COUNT;
        }
        if (detected_cells == 0 || abs((int)runtime->cells.max_mv - runtime->cells.min_mv) <= 600)
        {
            if (task_fault_samples.cell_voltage_spread != 0)
            {
                task_fault_samples.cell_voltage_spread = task_fault_samples.cell_voltage_spread - 1;
            }
        }
        else
        {
            task_fault_samples.cell_voltage_spread = task_fault_samples.cell_voltage_spread + 1;
        }
        if ((100 < task_fault_samples.cell_voltage_spread) && (runtime->output_mode != CHARGER_OUTPUT_DISCHARGE))
        {
            task_fault_samples.cell_voltage_spread = 0;
            return CHARGER_FAULT_CELL_VOLTAGE_SPREAD;
        }
        const unsigned minimum_pack_mv = kill_mode ? DISCHARGE_KILL_PACK_PRESENT_MINIMUM_MV
                                                   : (unsigned)settings->fields.task.working_series_cells *
                                                         lithium_minimum_cell_mv[settings->fields.task.chemistry];
        if (!terminal_only && runtime->output_voltage_mv < minimum_pack_mv)
        {
            task_fault_samples.pack_voltage_out_of_range = task_fault_samples.pack_voltage_out_of_range + 1;
        }
        else if (task_fault_samples.pack_voltage_out_of_range != 0)
        {
            task_fault_samples.pack_voltage_out_of_range = task_fault_samples.pack_voltage_out_of_range - 1;
        }
        if (100 < task_fault_samples.pack_voltage_out_of_range)
        {
            task_fault_samples.pack_voltage_out_of_range = 0;
            return CHARGER_FAULT_CONNECTION_BREAK;
        }
        if (!terminal_only && detected_cells == 0 &&
            ((((runtime->cells.measured_mv[5] > 2500 || (runtime->cells.measured_mv[4] > 2500)) ||
               (runtime->cells.measured_mv[3] > 2500)) ||
              ((runtime->cells.measured_mv[2] > 2500 || (runtime->cells.measured_mv[1] > 2500))))))
        {
            task_fault_samples.unexpected_balance_tap = task_fault_samples.unexpected_balance_tap + 1;
        }
        else if (task_fault_samples.unexpected_balance_tap != 0)
        {
            task_fault_samples.unexpected_balance_tap = task_fault_samples.unexpected_balance_tap - 1;
        }
        if (100 < task_fault_samples.unexpected_balance_tap)
        {
            task_fault_samples.unexpected_balance_tap = 0;
            return CHARGER_FAULT_CELL_COUNT;
        }
        if ((((unsigned)lithium_maximum_cell_mv[settings->fields.task.chemistry] *
                      (unsigned)settings->fields.task.working_series_cells +
                  1000 <
              (unsigned)runtime->output_voltage_mv) &&
             (1 < settings->fields.task.working_series_cells)) ||
            (((unsigned)lithium_maximum_cell_mv[settings->fields.task.chemistry] *
                          (unsigned)settings->fields.task.working_series_cells +
                      500 <
                  (unsigned)runtime->output_voltage_mv &&
              (settings->fields.task.working_series_cells == 1))))
        {
            task_fault_samples.pack_voltage_or_disconnect = task_fault_samples.pack_voltage_or_disconnect + 1;
        }
        else if (task_fault_samples.pack_voltage_or_disconnect != 0)
        {
            task_fault_samples.pack_voltage_or_disconnect = task_fault_samples.pack_voltage_or_disconnect - 1;
        }
        if (100 < task_fault_samples.pack_voltage_or_disconnect)
        {
            task_fault_samples.pack_voltage_or_disconnect = 0;
            return CHARGER_FAULT_BATTERY_TYPE;
        }
        /* At task start, also check task-specific voltage/cell conditions. */
        skip_startup_check = !startup_check || kill_mode;
        do
        {
            while (true)
            {
                if (skip_startup_check)
                {
                    return CHARGER_FAULT_NONE;
                }
                if (detected_cells == 0)
                {
                    break;
                }
                skip_startup_check = settings->fields.task.task_mode == LITHIUM_TASK_DISCHARGE;
                if ((!skip_startup_check) &&
                    (skip_startup_check = settings->fields.task.task_mode == LITHIUM_TASK_STORAGE, !skip_startup_check))
                {
                    if (((settings->fields.task.task_mode == LITHIUM_TASK_BALANCE_CHARGE) ||
                         (settings->fields.task.task_mode == LITHIUM_TASK_PARALLEL_CHARGE)) &&
                        (settings->fields.skip_balanced_startup_full_check != 0))
                    {
                        return CHARGER_FAULT_NONE;
                    }
                    if ((int)(settings->fields.task_cell_target_mv - 10) < (int)(unsigned)runtime->cells.min_mv)
                    {
                        return CHARGER_FAULT_ALREADY_CHARGED;
                    }
                    return CHARGER_FAULT_NONE;
                }
            }
            if (settings->fields.task.task_mode == LITHIUM_TASK_BALANCE_CHARGE)
            {
                return CHARGER_FAULT_CELL_COUNT;
            }
            skip_startup_check = true;
        } while ((settings->fields.task.task_mode == LITHIUM_TASK_DISCHARGE) ||
                 (skip_startup_check = true, settings->fields.task.task_mode == LITHIUM_TASK_STORAGE));
        if ((int)((settings->fields.task_cell_target_mv - 20) * (unsigned)settings->fields.task.working_series_cells) <
            (int)(unsigned)runtime->output_voltage_mv)
        {
            return CHARGER_FAULT_ALREADY_CHARGED;
        }
    }
    else if (settings->fields.task.chemistry < BATTERY_CHEMISTRY_LEAD_ACID)
    { /* NiMH / NiCd */
        if (runtime->output_voltage_mv <= B6NEO_BATTERY_PACK_MAXIMUM_MV)
        {
            if (task_fault_samples.pack_voltage_out_of_range != 0)
            {
                task_fault_samples.pack_voltage_out_of_range = task_fault_samples.pack_voltage_out_of_range - 1;
            }
        }
        else
        {
            task_fault_samples.pack_voltage_out_of_range = task_fault_samples.pack_voltage_out_of_range + 1;
        }
        if (100 < task_fault_samples.pack_voltage_out_of_range)
        {
            task_fault_samples.pack_voltage_out_of_range = 0;
            return CHARGER_FAULT_BATTERY_TYPE;
        }
        if (!terminal_only && runtime->output_voltage_mv < DISCHARGE_KILL_PACK_PRESENT_MINIMUM_MV)
        {
            task_fault_samples.pack_voltage_or_disconnect = task_fault_samples.pack_voltage_or_disconnect + 1;
        }
        else if (task_fault_samples.pack_voltage_or_disconnect != 0)
        {
            task_fault_samples.pack_voltage_or_disconnect = task_fault_samples.pack_voltage_or_disconnect - 1;
        }
        if (100 < task_fault_samples.pack_voltage_or_disconnect)
        {
            task_fault_samples.pack_voltage_or_disconnect = 0;
            return CHARGER_FAULT_CONNECTION_BREAK;
        }
        if (detected_cells == 0)
        {
            if (task_fault_samples.detected_balance_count_mismatch != 0)
            {
                task_fault_samples.detected_balance_count_mismatch =
                    task_fault_samples.detected_balance_count_mismatch - 1;
            }
        }
        else
        {
            task_fault_samples.detected_balance_count_mismatch = task_fault_samples.detected_balance_count_mismatch + 1;
        }
        if (100 < task_fault_samples.detected_balance_count_mismatch)
        {
            task_fault_samples.detected_balance_count_mismatch = 0;
            return CHARGER_FAULT_BATTERY_TYPE;
        }
        if ((!kill_mode &&
             (unsigned)runtime->output_voltage_mv < (unsigned)settings->fields.task.working_series_cells * 500) ||
            ((unsigned)settings->fields.task.working_series_cells * 2000 < (unsigned)runtime->output_voltage_mv))
        {
            task_fault_samples.nickel_cell_voltage_range = task_fault_samples.nickel_cell_voltage_range + 1;
        }
        else if (task_fault_samples.nickel_cell_voltage_range != 0)
        {
            task_fault_samples.nickel_cell_voltage_range = task_fault_samples.nickel_cell_voltage_range - 1;
        }
        if (100 < task_fault_samples.nickel_cell_voltage_range)
        {
            task_fault_samples.nickel_cell_voltage_range = 0;
            return CHARGER_FAULT_BATTERY_TYPE;
        }
    }
    else
    { /* Lead acid. Some voltage checks return immediately. */
        if (runtime->task_state < BATTERY_TASK_PHASE_COMPLETE)
        {
            const unsigned minimum_pack_mv = kill_mode ? DISCHARGE_KILL_PACK_PRESENT_MINIMUM_MV
                                                       : (unsigned)settings->fields.task.working_series_cells * 1500;
            if (!terminal_only && runtime->output_voltage_mv < minimum_pack_mv)
            {
                return CHARGER_FAULT_CONNECTION_BREAK;
            }
            if (((unsigned)settings->fields.task_cell_target_mv * (unsigned)settings->fields.task.working_series_cells +
                     700 <
                 (unsigned)runtime->output_voltage_mv) &&
                (settings->fields.task.task_mode != LEAD_ACID_TASK_DISCHARGE) && !kill_mode)
            {
                return CHARGER_FAULT_BATTERY_TYPE;
            }
        }
        if (detected_cells == 0)
        {
            if (task_fault_samples.detected_balance_count_mismatch != 0)
            {
                task_fault_samples.detected_balance_count_mismatch =
                    task_fault_samples.detected_balance_count_mismatch - 1;
            }
        }
        else
        {
            task_fault_samples.detected_balance_count_mismatch = task_fault_samples.detected_balance_count_mismatch + 1;
        }
        if (100 < task_fault_samples.detected_balance_count_mismatch)
        {
            task_fault_samples.detected_balance_count_mismatch = 0;
            return CHARGER_FAULT_BATTERY_TYPE;
        }
        if (startup_check && !kill_mode)
        {
            if (settings->fields.task.task_mode == LEAD_ACID_TASK_DISCHARGE)
            {
                if ((unsigned)runtime->output_voltage_mv < (unsigned)settings->fields.task_cell_target_mv *
                                                               (unsigned)settings->fields.task.working_series_cells)
                {
                    return CHARGER_FAULT_BATTERY_TYPE;
                }
            }
            else if ((int)((settings->fields.task_cell_target_mv - 20) *
                           (unsigned)settings->fields.task.working_series_cells) <
                     (int)(unsigned)runtime->output_voltage_mv)
            {
                return CHARGER_FAULT_ALREADY_CHARGED;
            }
        }
    }
    return CHARGER_FAULT_NONE;
}

/* 0x08010544 - Check for reversed battery polarity before a task or meter test starts. Compare scaled ADC1 slot 13
 * (IN10, PC0) against slot 7 (output sense, IN7, PA7) plus 20000 raw units. With output below 2000 mV and both fault
 * bytes clear, latch charger fault 11 ("Reversed Polarity!"). The PC0 circuit is unverified. */
static void check_reversed_output_polarity_before_start(void)

{
    if (adc1_get_scaled_result(ADC1_RESULT_OUTPUT_VOLTAGE) + 20000U <
        adc1_get_scaled_result(ADC1_RESULT_POLARITY_SENSE))
    {
        if (((charger_control_state.fault_code == CHARGER_FAULT_NONE) &&
             (charger_input_state.fault_code == CHARGER_FAULT_NONE)) &&
            (charger_runtime_state.output_voltage_mv < 2000))
        {
            charger_control_state.fault_code = CHARGER_FAULT_REVERSED_POLARITY;
            reverse_polarity_sample_count    = 0;
        }
    }
    else if (reverse_polarity_sample_count != 0)
    {
        reverse_polarity_sample_count = reverse_polarity_sample_count + -1;
    }
    return;
}

static void reset_session_elapsed_counters(void)

{

    active_session_systick_count               = 0;
    charger_runtime_state.elapsed_seconds      = 0;
    charger_runtime_state.housekeeping_seconds = 0;
    return;
}

/* 0x080105F4 - Reset capacity and session counters if the reset flag allows it. The caller checks the fault bytes. */
void clear_session_measurements_on_fault(void)

{
    unsigned cell_index;

    if (STOCK_DASHBOARD_CONFIRM_PRESS_COUNT != 0)
    {
        reset_session_elapsed_counters();
        charger_runtime_state.charge_capacity_mah    = 0;
        charger_runtime_state.discharge_capacity_mah = 0;
        charger_runtime_state.displayed_capacity_mah = 0;
        charger_session_totals.balance_capacity_mah  = 0;
        charger_session_totals.displayed_energy_wh   = 0;
        for (cell_index = 0; cell_index < 6; ++cell_index)
        {
            charger_runtime_state.cell_resistance_mohm[cell_index] = 0;
        }
        charger_runtime_state.pack_resistance_mohm = 0;
    }
    return;
}

static bool service_charge_current_recovery_probe(charger_runtime_measurements_t* runtime)
{
    uint8_t  previous_low_current_samples;
    uint8_t* probe_sample_count;
    uint32_t probe_finished;

    charger_output_request.current_ma = 50;
    probe_sample_count                = &low_current_probe_sample_count;
    if (runtime->charge_current_ma <= 50)
    {
        previous_low_current_samples   = low_current_probe_sample_count;
        low_current_probe_sample_count = previous_low_current_samples + 1;
        if ((uint8_t)(previous_low_current_samples + 1) > 50)
        {
            *probe_sample_count = 0;
            if (runtime->task_state == BATTERY_TASK_PHASE_REGULATE_CHARGE)
            {
                charger_control_state.fault_code = CHARGER_FAULT_CONNECTION_BREAK;
            }
            else
            {
                runtime->task_state = BATTERY_TASK_PHASE_STOPPED;
            }
        }
        probe_finished = 0;
    }
    else
    {
        probe_finished = 1;
    }
    return probe_finished;
}

/* Keep the full pack voltage when measuring a low-current voltage rise. */
static bool detect_low_current_voltage_rise(charger_runtime_measurements_t* runtime, uint8_t* rise_sample_count)
{
    uint8_t previous_sample_count;

    if (runtime->charge_current_ma < 90)
    {
        if (*rise_sample_count == 0)
        {
            voltage_rise_baseline_mv = runtime->output_voltage_mv;
            low_current_started_ms   = HAL_GetTick();
        }
        previous_sample_count = *rise_sample_count;
        *rise_sample_count    = previous_sample_count + 1;
        if (((1 < previous_sample_count) && elapsed_hal_ticks(low_current_started_ms) >= 100) &&
            ((uint32_t)voltage_rise_baseline_mv + 500u < runtime->output_voltage_mv))
        {
            *rise_sample_count = 0;
            return 1;
        }
    }
    else if (*rise_sample_count != 0)
    {
        *rise_sample_count = *rise_sample_count - 1;
    }
    return 0;
}

/* 0x08011E00 - Debounce three output faults in DC Power mode. Each trip clears PB5 and PWM compares and sets Outlet
 *
 * Overload (0x0F). */
void check_dc_power_output_protection(void)

{
    uint8_t* fault_count;
    uint16_t minimum_output_mv;
    float    overcurrent_ratio;
    float    overcurrent_threshold_ma;

    fault_count = &dc_power_feedback.overvoltage_or_reverse_current_samples;
    if (charger_runtime_state.output_mode == CHARGER_OUTPUT_DC_POWER)
    {
        /* Trip on the 251st consecutive check with Vout > request + 1000 mV or reverse/discharge current > 200 mA. */
        if ((STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv + B6NEO_DC_OUTPUT_OVERVOLTAGE_MARGIN_MV <
             (unsigned)charger_runtime_state.output_voltage_mv) ||
            (charger_runtime_state.discharge_current_ma > B6NEO_DC_OUTPUT_REVERSE_CURRENT_LIMIT_MA))
        {
            dc_power_feedback.overvoltage_or_reverse_current_samples =
                dc_power_feedback.overvoltage_or_reverse_current_samples + 1;
            if (*fault_count > 250)
            {
                disable_pb5_and_clear_output_pwm();
                STOCK_PRIMARY_SETTINGS.fields.task.active_mode           = BATTERY_TASK_INACTIVE;
                charger_runtime_state.output_mode                        = CHARGER_OUTPUT_IDLE;
                charger_control_state.fault_code                         = CHARGER_FAULT_OUTLET_OVERLOAD;
                dc_power_feedback.overvoltage_or_reverse_current_samples = 0;
            }
        }
        else
        {
            dc_power_feedback.overvoltage_or_reverse_current_samples = 0;
        }
        /* Detect output collapse. The 201st accumulated low reading trips. Each in-range sample decrements the counter
         * by one. */
        if (STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv <= 6000)
        {
            minimum_output_mv = (uint16_t)((double)STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv / 1.18);
        }
        else if (STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv <= 10000)
        {
            minimum_output_mv = (uint16_t)((double)STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv / 2.4);
        }
        else
        {
            minimum_output_mv = (uint16_t)((double)STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv / 5.5);
        }
        dc_power_feedback.minimum_output_mv = minimum_output_mv;
        fault_count                         = &dc_power_feedback.voltage_collapse_samples;
        if (charger_runtime_state.task_state == DC_OUTPUT_RAMP)
        {
            *fault_count = 0;
        }
        else if (charger_runtime_state.output_voltage_mv < dc_power_feedback.minimum_output_mv)
        {
            dc_power_feedback.voltage_collapse_samples = dc_power_feedback.voltage_collapse_samples + 1;
            if (200 < *fault_count)
            {
                disable_pb5_and_clear_output_pwm();
                STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_INACTIVE;
                charger_runtime_state.output_mode              = CHARGER_OUTPUT_IDLE;
                charger_control_state.fault_code               = CHARGER_FAULT_DC_OUTPUT_VOLTAGE_COLLAPSE;
                dc_power_feedback.voltage_collapse_samples     = 0;
            }
        }
        else if (dc_power_feedback.voltage_collapse_samples != 0)
        {
            dc_power_feedback.voltage_collapse_samples = dc_power_feedback.voltage_collapse_samples - 1;
        }
        /* A current-dependent tolerance is paired with a power test. At 0x08011FAC the soft-float
         *
         *
         * carry skips the fault path for Iout <= threshold. Compare mV mA on both sides, in microwatts. */
        if (STOCK_PRIMARY_SETTINGS.fields.saved_dc_current_target_ma < 2000)
        {
            overcurrent_ratio = 1.20f;
        }
        else if (STOCK_PRIMARY_SETTINGS.fields.saved_dc_current_target_ma < 4000)
        {
            overcurrent_ratio = 1.15f;
        }
        else if (STOCK_PRIMARY_SETTINGS.fields.saved_dc_current_target_ma < 8000)
        {
            overcurrent_ratio = 1.10f;
        }
        else
        {
            overcurrent_ratio = 1.05f;
        }
        overcurrent_threshold_ma = (float)STOCK_PRIMARY_SETTINGS.fields.saved_dc_current_target_ma * overcurrent_ratio;
        fault_count              = &dc_power_feedback.overcurrent_and_power_samples;
        if (((float)charger_runtime_state.charge_current_ma > overcurrent_threshold_ma) &&
            ((int)((unsigned)STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv *
                   (unsigned)STOCK_PRIMARY_SETTINGS.fields.saved_dc_current_target_ma) <
             (int)((unsigned)charger_runtime_state.output_voltage_mv *
                   (unsigned)charger_runtime_state.charge_current_ma)))
        {
            dc_power_feedback.overcurrent_and_power_samples = dc_power_feedback.overcurrent_and_power_samples + 1;
            if (200 < *fault_count)
            {
                disable_pb5_and_clear_output_pwm();
                STOCK_PRIMARY_SETTINGS.fields.task.active_mode  = BATTERY_TASK_INACTIVE;
                charger_runtime_state.output_mode               = CHARGER_OUTPUT_IDLE;
                charger_control_state.fault_code                = CHARGER_FAULT_OUTLET_OVERLOAD;
                dc_power_feedback.overcurrent_and_power_samples = 0;
            }
        }
        else if (dc_power_feedback.overcurrent_and_power_samples != 0)
        {
            dc_power_feedback.overcurrent_and_power_samples = dc_power_feedback.overcurrent_and_power_samples - 1;
        }
    }
    return;
}

static void update_dc_power_startup_feedback(charger_runtime_measurements_t*  runtime,
                                             const primary_settings_record_t* settings)
{
    check_dc_power_output_protection();
    if (charger_fault_is_active())
    {
        return;
    }

    const uint32_t available_power_mw  = available_output_power_mw(charger_power_budget_mw, runtime);
    const uint32_t voltage_mv          = settings->fields.dc_output_voltage_mv;
    const uint32_t budget_current_ma   = power_limited_output_value(available_power_mw, voltage_mv);
    const uint16_t configured_limit_ma = settings->fields.saved_dc_current_target_ma;
    const uint32_t current_limit_ma = budget_current_ma < configured_limit_ma ? budget_current_ma : configured_limit_ma;
    if (runtime->charge_current_ma >= current_limit_ma)
    {
        apply_dc_power_feedback_to_pwm(runtime, (int)current_limit_ma, runtime->charge_current_ma);
    }
    else
    {
        apply_dc_power_feedback_to_pwm(runtime, (int)dc_output_ramp_value(0, voltage_mv), runtime->output_voltage_mv);
    }
}

/* 0x08012048 - Check protection and select current or voltage as feedback to the shared output PWM controller. */
static void update_dc_power_cc_cv(charger_runtime_measurements_t* runtime, const primary_settings_record_t* settings)
{
    uint8_t        previous_switch_count;
    bool           switched_to_cc;
    bool           switched_to_cv;
    unsigned       power_limited_target;
    const uint32_t available_power_mw = available_output_power_mw(charger_power_budget_mw, runtime);

    switched_to_cc = false;
    switched_to_cv = false;
    /* Settings +0x46 is requested mV and +0x48 is requested mA. Runtime +0x30 and +0x34 carry measured mV and charge
     * mA. Runtime +0x58 is the derating to subtract from the available mW. */
    check_dc_power_output_protection();
    if (runtime->balance_connected != 1)
    {
        /* CC. Switch to CV on check seven above Vreq + 100 mV, or immediately below Vreq - 200 mV if Iout is within
         * +/-100 mA of Ireq. While in CC, current ceiling in mA is available mW / requested V. */
        if (dc_power_regulation_mode == DC_POWER_CONSTANT_CURRENT)
        {
            if (settings->fields.dc_output_voltage_mv + B6NEO_DC_CC_OVERSHOOT_TO_CV_MV <
                (unsigned)runtime->output_voltage_mv)
            {
                previous_switch_count                       = dc_power_feedback.regulation_switch_samples;
                dc_power_feedback.regulation_switch_samples = dc_power_feedback.regulation_switch_samples + 1;
                if (5 < previous_switch_count)
                {
                    /* Intentionally keep the requested voltage at or below 500 mA, even with a reduced budget. */
                    if (runtime->charge_current_ma <= B6NEO_DC_CV_POWER_LIMIT_ABOVE_MA)
                    {
                        power_limited_target = (unsigned)settings->fields.dc_output_voltage_mv;
                    }
                    else
                    {
                        power_limited_target =
                            power_limited_output_value(available_power_mw, runtime->charge_current_ma);
                    }
                    if (power_limited_target < settings->fields.dc_output_voltage_mv)
                    {
                        charger_output_request.effective_voltage_mv = (short)power_limited_target;
                    }
                    else
                    {
                        charger_output_request.effective_voltage_mv = settings->fields.dc_output_voltage_mv;
                    }
                    apply_dc_power_feedback_to_pwm(&charger_runtime_state,
                                                   charger_output_request.effective_voltage_mv,
                                                   charger_runtime_state.output_voltage_mv);
                    dc_power_regulation_mode                    = DC_POWER_CONSTANT_VOLTAGE;
                    dc_power_feedback.regulation_switch_samples = 0;
                    switched_to_cv                              = true;
                }
            }
            else
            {
                dc_power_feedback.regulation_switch_samples = 0;
                if (runtime->output_voltage_mv + B6NEO_DC_CC_UNDERSHOOT_TO_CV_MV <
                        settings->fields.dc_output_voltage_mv &&
                    settings->fields.saved_dc_current_target_ma <
                        runtime->charge_current_ma + B6NEO_DC_CC_TO_CV_CURRENT_TOLERANCE_MA &&
                    runtime->charge_current_ma <
                        settings->fields.saved_dc_current_target_ma + B6NEO_DC_CC_TO_CV_CURRENT_TOLERANCE_MA)
                {
                    /* Intentionally keep the requested voltage at or below 500 mA, even with a reduced budget. */
                    if (runtime->charge_current_ma <= B6NEO_DC_CV_POWER_LIMIT_ABOVE_MA)
                    {
                        power_limited_target = (unsigned)settings->fields.dc_output_voltage_mv;
                    }
                    else
                    {
                        power_limited_target =
                            power_limited_output_value(available_power_mw, runtime->charge_current_ma);
                    }
                    if (power_limited_target < settings->fields.dc_output_voltage_mv)
                    {
                        charger_output_request.effective_voltage_mv = (short)power_limited_target;
                    }
                    else
                    {
                        charger_output_request.effective_voltage_mv = settings->fields.dc_output_voltage_mv;
                    }
                    apply_dc_power_feedback_to_pwm(&charger_runtime_state,
                                                   charger_output_request.effective_voltage_mv,
                                                   charger_runtime_state.output_voltage_mv);
                    dc_power_regulation_mode                    = DC_POWER_CONSTANT_VOLTAGE;
                    dc_power_feedback.regulation_switch_samples = 0;
                    switched_to_cv                              = true;
                }
            }
            if (!switched_to_cv)
            {
                power_limited_target =
                    power_limited_output_value(available_power_mw, settings->fields.dc_output_voltage_mv);
                if (power_limited_target < settings->fields.saved_dc_current_target_ma)
                {
                    charger_output_request.current_ma = (short)power_limited_target;
                }
                else
                {
                    charger_output_request.current_ma = settings->fields.saved_dc_current_target_ma;
                }
                apply_dc_power_feedback_to_pwm(&charger_runtime_state,
                                               charger_output_request.current_ma,
                                               runtime->charge_current_ma);
            }
        }
        /* CV. Switch to CC on check three above Ireq + 50 mA. While in CV, voltage ceiling in mV is available mW /
         * measured A. At 500 mA or less, keep the requested voltage. */
        else if (dc_power_regulation_mode == DC_POWER_CONSTANT_VOLTAGE)
        {
            if (settings->fields.saved_dc_current_target_ma + B6NEO_DC_CV_TO_CC_CURRENT_MARGIN_MA <
                (unsigned)runtime->charge_current_ma)
            {
                previous_switch_count                       = dc_power_feedback.regulation_switch_samples;
                dc_power_feedback.regulation_switch_samples = dc_power_feedback.regulation_switch_samples + 1;
                if (1 < previous_switch_count)
                {
                    power_limited_target =
                        power_limited_output_value(available_power_mw, settings->fields.dc_output_voltage_mv);
                    if (power_limited_target < settings->fields.saved_dc_current_target_ma)
                    {
                        charger_output_request.current_ma = (short)power_limited_target;
                    }
                    else
                    {
                        charger_output_request.current_ma = settings->fields.saved_dc_current_target_ma;
                    }
                    apply_dc_power_feedback_to_pwm(&charger_runtime_state,
                                                   charger_output_request.current_ma,
                                                   runtime->charge_current_ma);
                    dc_power_regulation_mode                    = DC_POWER_CONSTANT_CURRENT;
                    dc_power_feedback.regulation_switch_samples = 0;
                    switched_to_cc                              = true;
                }
            }
            else
            {
                dc_power_feedback.regulation_switch_samples = 0;
            }
            if (!switched_to_cc)
            {
                /* Intentionally keep the requested voltage at or below 500 mA, even with a reduced budget. */
                if (runtime->charge_current_ma <= B6NEO_DC_CV_POWER_LIMIT_ABOVE_MA)
                {
                    power_limited_target = (unsigned)settings->fields.dc_output_voltage_mv;
                }
                else
                {
                    power_limited_target = power_limited_output_value(available_power_mw, runtime->charge_current_ma);
                }
                if (power_limited_target < settings->fields.dc_output_voltage_mv)
                {
                    charger_output_request.effective_voltage_mv = (short)power_limited_target;
                }
                else
                {
                    charger_output_request.effective_voltage_mv = settings->fields.dc_output_voltage_mv;
                }
                apply_dc_power_feedback_to_pwm(&charger_runtime_state,
                                               charger_output_request.effective_voltage_mv,
                                               charger_runtime_state.output_voltage_mv);
            }
        }
    }
}

/* 0x080127BC - Step the DC Power state machine every five HAL ticks while active. */
static void service_dc_power_output_5ms(charger_runtime_measurements_t* runtime, primary_settings_record_t* settings)
{

    if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE)
    {
        if (!is_dc_power_mode())
        {
            last_dc_output_service_ms = HAL_GetTick();
        }
        else
        {
            const int32_t dc_service_elapsed_ms = elapsed_hal_ticks(last_dc_output_service_ms);
            if (dc_service_elapsed_ms >= 5)
            {
                step_dc_power_output(runtime, settings);
                last_dc_output_service_ms = HAL_GetTick();
            }
        }
    }
    return;
}

/* 0x08012800 - Advance DC Power startup and stop transitions. */
static void step_dc_power_output(charger_runtime_measurements_t* runtime, primary_settings_record_t* settings)
{
    const dc_output_start_state_t output_start_state = (dc_output_start_state_t)runtime->task_state;
    if (output_start_state == DC_OUTPUT_START)
    {
        clear_output_pwm_compares();
        set_output_pwm_period_profile(OUTPUT_PWM_PROFILE_50_KHZ);
        charger_output_request.pwm_mode = OUTPUT_PWM_BUCK;
        dc_power_regulation_mode        = DC_POWER_CONSTANT_VOLTAGE;
        dc_power_feedback               = (dc_power_feedback_t){0};
        dc_power_pid.previous_error     = 0;
        dc_power_pid.older_error        = 0;
        runtime->output_pwm_compare     = DC_BUCK_MIN_COMPARE_TICKS;
        write_output_pwm_compares(OUTPUT_PWM_BUCK, runtime->output_pwm_compare, 0);
        start_output_pwm_channels();
        runtime->output_mode       = CHARGER_OUTPUT_DC_POWER;
        runtime->task_state        = DC_OUTPUT_WAIT_FOR_RELAY;
        runtime->task_status       = CHARGER_TASK_STATUS_IDLE;
        dc_output_relay_enabled_ms = HAL_GetTick();
    }
    else if (output_start_state == DC_OUTPUT_WAIT_FOR_RELAY)
    {
        const int32_t relay_settling_ms = elapsed_hal_ticks(dc_output_relay_enabled_ms);
        if (relay_settling_ms >= 500)
        {
            /* Publish the live state together with PB5 so the ADC IRQ can protect the first loaded sample. */
            const uint32_t interrupt_mask = __get_PRIMASK();
            __disable_irq();
            if (enable_output_power_stage())
            {
                dc_output_ramp_started_ms = HAL_GetTick();
                runtime->task_state       = DC_OUTPUT_RAMP;
            }
            __set_PRIMASK(interrupt_mask);
        }
    }
    else if (output_start_state == DC_OUTPUT_RAMP)
    {
        const uint32_t interrupt_mask = __get_PRIMASK();
        __disable_irq();
        if (settings->fields.task.active_mode == BATTERY_TASK_ACTIVE && !charger_fault_is_active())
        {
            if (is_smoke_stopper_mode() && charger_output_request.effective_voltage_mv == SMOKE_STOPPER_PASSTHRU_MV)
            {
                runtime->output_pwm_compare =
                    dc_output_ramp_value(DC_BUCK_MIN_COMPARE_TICKS, output_pwm_state.compare_limit_ticks);
                write_output_pwm_compares(OUTPUT_PWM_BUCK, runtime->output_pwm_compare, 0);
            }
            if (HAL_GetTick() - dc_output_ramp_started_ms >= DC_OUTPUT_RAMP_MS)
            {
                runtime->task_state = DC_OUTPUT_REGULATE;
            }
        }
        __set_PRIMASK(interrupt_mask);
    }
#if B6NEO_SMOKE_STOPPER_STATIC_PWM
    else if (output_start_state == DC_OUTPUT_REGULATE && is_smoke_stopper_mode() &&
             charger_output_request.effective_voltage_mv == SMOKE_STOPPER_PASSTHRU_MV &&
             runtime->output_pwm_compare == output_pwm_state.compare_limit_ticks)
    {
        /* Allow a full service interval of switching with PB5 on before attempting static drive. */
        const uint32_t interrupt_mask = __get_PRIMASK();
        __disable_irq();
        if (settings->fields.task.active_mode == BATTERY_TASK_ACTIVE && !charger_fault_is_active())
        {
            runtime->output_pwm_compare = set_smoke_stopper_static_pwm();
        }
        __set_PRIMASK(interrupt_mask);
    }
#endif
    else if (runtime->task_state == BATTERY_TASK_PHASE_STOPPED)
    {
        disable_pb5_and_clear_output_pwm();
        settings->fields.task.active_mode = BATTERY_TASK_INACTIVE;
    }
    return;
}

/* 0x08012870 - Validate output startup, copy the configured current request and arm DC Power mode. */
bool request_dc_power_start(bool show_result_on_screen, dc_power_mode_t mode)
{
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    input_supply_baseline_mv = charger_input_state.input_voltage_mv;
    /* Stock also copied this sample to 0x20002CE0. No consumer of that duplicate has been identified. */
    const charger_fault_code_t fault = get_dc_power_start_fault(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS, mode);
    charger_control_state.fault_code = fault;
    fault_snapshot.kind              = FAULT_SNAPSHOT_NONE;

    if (fault == CHARGER_FAULT_NONE)
    {
        stop_charger_output_and_clear_mode();
        charger_runtime_state.temperature_power_derating_mw = 0;
        dc_power_session_mode                               = mode;
        if (mode == DC_POWER_SMOKE_STOPPER)
        {
            charger_output_request.current_ma           = smoke_stopper_current_limit_ma;
            charger_output_request.effective_voltage_mv = smoke_stopper_output_voltage_mv;
        }
        else
        {
            STOCK_PRIMARY_SETTINGS.fields.saved_dc_current_target_ma =
                STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma;
            settings_save_pending = 1;
        }
        charger_runtime_state.output_mode              = CHARGER_OUTPUT_DC_POWER;
        STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_ACTIVE;
        __set_PRIMASK(interrupt_mask);
        if (show_result_on_screen)
        {
            return_to_dashboard_for_dc_power();
        }
        return true;
    }
    __set_PRIMASK(interrupt_mask);
    if (show_result_on_screen)
    {
        show_dc_power_fault_dialog();
    }
    return false;
}

static charger_fault_code_t get_dc_power_start_fault(charger_runtime_measurements_t*  runtime,
                                                     const primary_settings_record_t* settings,
                                                     dc_power_mode_t                  mode)
{
    charger_fault_code_t fault_code;
    if (!adc_scan_is_ready())
    {
        return CHARGER_FAULT_ADC_ACQUISITION;
    }

    const uint16_t setpoint_mv =
        mode == DC_POWER_SMOKE_STOPPER ? smoke_stopper_output_voltage_mv : settings->fields.dc_output_voltage_mv;
    if (setpoint_mv == 0)
    {
        return CHARGER_FAULT_DC_OUTPUT_ZERO_SETPOINT;
    }

    if (charger_input_state.fault_code == CHARGER_FAULT_NONE)
    {
        if (mode == DC_POWER_SMOKE_STOPPER)
        {
            if (runtime->balance_connected == 1)
            {
                return CHARGER_FAULT_DC_OUTPUT_BALANCE_CONNECTED;
            }
            const charger_fault_code_t input_fault = smoke_stopper_input_fault();
            if (input_fault != CHARGER_FAULT_NONE)
            {
                return input_fault;
            }
            /* A charged output capacitor is normal on a retry. Check for voltage that could backfeed the input. */
            const float output_mv = calibrated_adc_voltage_mv(ADC1_RESULT_OUTPUT_VOLTAGE, ADC_CAL_OUTPUT_VOLTAGE_GAIN);
            if (output_mv > charger_input_state.input_voltage_mv + SMOKE_STOPPER_BACKFEED_MARGIN_MV)
            {
                return CHARGER_FAULT_SMOKE_STOPPER_BACKFEED_VOLTAGE;
            }
            if (smoke_stopper_output_voltage_mv != SMOKE_STOPPER_PASSTHRU_MV &&
                output_mv > smoke_stopper_output_voltage_mv + 500u)
            {
                return CHARGER_FAULT_DC_OUTPUT_ABOVE_SETPOINT;
            }
            return CHARGER_FAULT_NONE;
        }
        /* Keep the full backfeed margin above 1 V and scale it to half the setpoint below 1 V.
         * This leaves room for residual voltage and ADC offset at low setpoints. */
        const uint16_t startup_margin_mv = setpoint_mv >= 1000u ? 500u : setpoint_mv / 2u;
        if (runtime->balance_connected == 1)
        {
            fault_code = CHARGER_FAULT_DC_OUTPUT_BALANCE_CONNECTED;
        }
        /* Use the ADC measurement. The idle battery display adds a pack-voltage correction even at 0 V. */
        else if (runtime->output_voltage_mv > setpoint_mv - startup_margin_mv)
        {
            fault_code = CHARGER_FAULT_DC_OUTPUT_ABOVE_SETPOINT;
        }
        else
        {
            fault_code = CHARGER_FAULT_NONE;
        }
    }
    else
    {
        fault_code = charger_input_state.fault_code;
    }
    return fault_code;
}

static charger_fault_code_t smoke_stopper_input_fault(void)
{
    const uint16_t input_mv = charger_input_state.input_voltage_mv;
    if (input_mv < B6NEO_INPUT_ABSENT_THRESHOLD_MV)
    {
        return CHARGER_FAULT_DC_INPUT_TOO_LOW;
    }
    if (input_mv > B6NEO_DC_INPUT_MAXIMUM_MV)
    {
        return CHARGER_FAULT_DC_INPUT_TOO_HIGH;
    }
    return CHARGER_FAULT_NONE;
}

static uint32_t dc_output_ramp_value(uint32_t start, uint32_t target)
{
    const uint32_t elapsed_ms = HAL_GetTick() - dc_output_ramp_started_ms;
    if (elapsed_ms >= DC_OUTPUT_RAMP_MS)
    {
        return target;
    }
    return start + (target - start) * elapsed_ms / DC_OUTPUT_RAMP_MS;
}

static uint16_t clamp_dc_buck_compare(int32_t compare_ticks, uint16_t maximum_ticks)
{
    if (compare_ticks < DC_BUCK_MIN_COMPARE_TICKS)
    {
        return DC_BUCK_MIN_COMPARE_TICKS;
    }
    if (compare_ticks > maximum_ticks)
    {
        return maximum_ticks;
    }
    return (uint16_t)compare_ticks;
}

/* 0x08012964 - Adjust the signed PWM command at runtime +0x54, switch converter modes at the limits and write TIM1. */
static void apply_dc_power_feedback_to_pwm(charger_runtime_measurements_t* runtime, int target, int measured)
{
    uint8_t* mode_switch_counts;
    short    compare_step;
    uint16_t mode_1_command;
    uint16_t mode_0_command;

    mode_0_command = 0;
    mode_1_command = 0;
    /* target and measured share units (mA in CC, mV in CV). The incremental PID uses coefficients 30, 15, 10, scaled by
     * 1024, and limits each update to +/-5 timer counts. */
    dc_power_pid.increment_limit   = 5;
    dc_power_pid.proportional_gain = 30;
    dc_power_pid.integral_gain     = 15;
    dc_power_pid.derivative_gain   = 10;
    dc_power_pid.measured          = measured;
    dc_power_pid.target            = target;
    const bool ramping             = runtime->task_state == DC_OUTPUT_RAMP;
    if (is_smoke_stopper_mode() || ramping)
    {
        const int32_t  compare_ticks = runtime->output_pwm_compare + compute_incremental_pid_step(&dc_power_pid);
        const uint16_t maximum_ticks =
            ramping ? dc_output_ramp_value(DC_BUCK_MIN_COMPARE_TICKS, output_pwm_state.compare_limit_ticks)
                    : output_pwm_state.compare_limit_ticks;
        runtime->output_pwm_compare = clamp_dc_buck_compare(compare_ticks, maximum_ticks);
        write_output_pwm_compares(OUTPUT_PWM_BUCK, runtime->output_pwm_compare, 0);
        return;
    }
    /* With active DC Power in CC, adjust by one count. Below target decrements the command. Other cases use the
     *
     * incremental PID. */
    if (((STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE) &&
         (charger_runtime_state.output_mode == CHARGER_OUTPUT_DC_POWER)) &&
        (dc_power_regulation_mode == DC_POWER_CONSTANT_CURRENT))
    {
        if (measured < target)
        {
            runtime->output_pwm_compare = (int16_t)runtime->output_pwm_compare + -1;
        }
        else
        {
            runtime->output_pwm_compare = (int16_t)runtime->output_pwm_compare + 1;
        }
    }
    else
    {
        compare_step                = compute_incremental_pid_step(&dc_power_pid);
        runtime->output_pwm_compare = compare_step + (int16_t)runtime->output_pwm_compare;
    }
    if ((int16_t)runtime->output_pwm_compare < 0)
    {
        runtime->output_pwm_compare = 30;
    }
    mode_switch_counts = dc_power_feedback.pwm_mode_switch_samples;
    if (output_pwm_state.compare_limit_ticks < runtime->output_pwm_compare)
    {
        dc_power_feedback.pwm_mode_switch_samples[1] = 0;
        runtime->output_pwm_compare                  = output_pwm_state.compare_limit_ticks;
        *mode_switch_counts                          = *mode_switch_counts + 1;
        if ((1 < *mode_switch_counts) && (charger_output_request.pwm_mode == OUTPUT_PWM_BUCK))
        {
            charger_output_request.pwm_mode = OUTPUT_PWM_BOOST;
            runtime->output_pwm_compare     = 0;
        }
    }
    else if (charger_output_request.pwm_mode == OUTPUT_PWM_BUCK)
    {
        if ((int16_t)runtime->output_pwm_compare == 30)
        {
            dc_power_feedback.pwm_mode_switch_samples[0] = 0;
            mode_switch_counts[1]                        = 0;
            runtime->output_pwm_compare                  = 30;
        }
    }
    else if (charger_output_request.pwm_mode == OUTPUT_PWM_BOOST)
    {
        if ((int16_t)runtime->output_pwm_compare == 0)
        {
            dc_power_feedback.pwm_mode_switch_samples[0] = 0;
            runtime->output_pwm_compare                  = 0;
            mode_switch_counts[1]                        = mode_switch_counts[1] + 1;
            if (1 < mode_switch_counts[1])
            {
                charger_output_request.pwm_mode = OUTPUT_PWM_BUCK;
                runtime->output_pwm_compare     = output_pwm_state.compare_limit_ticks;
            }
        }
    }
    else
    {
        dc_power_feedback.pwm_mode_switch_samples[1] = 0;
        mode_switch_counts[1]                        = 0;
    }
    if (charger_output_request.pwm_mode == OUTPUT_PWM_BUCK)
    {
        mode_0_command = runtime->output_pwm_compare;
    }
    else
    {
        mode_1_command = runtime->output_pwm_compare;
    }
    if ((dc_power_regulation_mode == DC_POWER_REGULATION_2) && (100 < mode_1_command))
    {
        mode_1_command = 100;
    }
    write_output_pwm_compares(charger_output_request.pwm_mode, mode_0_command, mode_1_command);
    return;
}

/* 0x08013E9C - Count consecutive balance channels above 2499 mV and update the detected cell count and presence flag.
 * */
static void detect_balance_connector_cells(charger_runtime_measurements_t* runtime, primary_settings_record_t* settings)

{
    if (settings->fields.task.active_mode == BATTERY_TASK_ACTIVE && is_zero_volt_discharge_kill(settings))
    {
        runtime->detected_series_cells = 0;
        runtime->balance_connected     = 0;
        return;
    }
    uint8_t detected_cells = 0;

    while (detected_cells < B6NEO_MAX_BALANCE_CELLS && runtime->cells.measured_mv[detected_cells] >= 2500)
    {
        detected_cells++;
    }
    runtime->detected_series_cells = detected_cells;
    if (detected_cells != 0)
    {
        /* Retain the previous task cell count when the connector disappears. */
        settings->fields.task.working_series_cells = detected_cells;
    }
    runtime->balance_connected = detected_cells != 0;
}

void estimate_lithium_charge_percentage(charger_runtime_measurements_t*  runtime,
                                        const primary_settings_record_t* settings)
{
    const battery_chemistry_t chemistry = settings->fields.task.chemistry;
    const uint8_t             series_cells =
        runtime->balance_connected == 1 ? runtime->detected_series_cells : settings->fields.task.working_series_cells;
    if (chemistry > BATTERY_CHEMISTRY_LIHV || series_cells == 0)
    {
        return;
    }

    uint16_t pack_mv = runtime->displayed_pack_voltage_mv;
    if (runtime->balance_connected == 1)
    {
        pack_mv = 0;
        for (unsigned cell = 0; cell < series_cells; ++cell)
        {
            pack_mv += runtime->cells.measured_mv[cell];
        }
    }
    const uint16_t  cell_mv       = pack_mv / series_cells;
    const uint16_t* voltage_curve = lithium_voltage_curve_mv[chemistry];
    for (uint8_t percentage = 0; percentage <= 100; ++percentage)
    {
        if (cell_mv <= voltage_curve[percentage])
        {
            runtime->estimated_charge_percent = percentage == 0 ? 0 : percentage - 1;
            return;
        }
    }
    runtime->estimated_charge_percent = 100;
}

static uint8_t update_cell_voltage_extrema_and_sum(charger_runtime_measurements_t* runtime)
{
    uint8_t  lowest_cell_index = 0;
    uint16_t minimum_cell_mv   = UINT16_MAX;
    uint16_t maximum_cell_mv   = 0;

    runtime->cell_voltage_sum_mv = 0;
    for (uint8_t cell_index = 0; cell_index < runtime->detected_series_cells; cell_index++)
    {
        uint16_t cell_mv = runtime->cells.measured_mv[cell_index];
        runtime->cell_voltage_sum_mv += cell_mv;
        if (maximum_cell_mv < cell_mv)
        {
            maximum_cell_mv = cell_mv;
        }
        if (cell_mv < minimum_cell_mv)
        {
            minimum_cell_mv   = cell_mv;
            lowest_cell_index = cell_index;
        }
    }
    if (minimum_cell_mv == UINT16_MAX)
    {
        minimum_cell_mv = 0;
    }
    runtime->cells.max_mv = maximum_cell_mv;
    runtime->cells.min_mv = minimum_cell_mv;
    return lowest_cell_index;
}

/* 0x08013FFC - Refresh cell presence, choose a pack voltage estimate and copy the cell readings. */
static void refresh_pack_and_cell_voltage_estimates(charger_runtime_measurements_t* runtime,
                                                    primary_settings_record_t*      settings)

{
    uint8_t cell_index;

    detect_balance_connector_cells(runtime, settings);
    /* The stock terminal-only correction uses the board runtime. */
    if (charger_runtime_state.balance_connected == 1)
    {
        runtime->displayed_pack_voltage_mv = runtime->cell_voltage_sum_mv;
    }
    else if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_INACTIVE)
    {
        charger_runtime_state.displayed_pack_voltage_mv =
            apply_terminal_voltage_correction(charger_runtime_state.output_voltage_mv);
    }
    else
    {
        runtime->displayed_pack_voltage_mv = runtime->output_voltage_mv;
    }
    for (cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; cell_index++)
    {
        qualified_cell_mv[cell_index] = runtime->cells.measured_mv[cell_index];
    }
    for (cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; cell_index++)
    {
        if (qualified_cell_mv[cell_index] < 2500)
        {
            qualified_cell_mv[cell_index] = 0;
        }
    }
    return;
}

/* 0x0801416C - Refresh pack and cell voltage estimates every 20 HAL ticks. DC Power mode uses the raw output reading.
 * */
static void service_pack_measurements_20ms(void)

{

    const int32_t measurement_elapsed_ms = elapsed_hal_ticks(last_pack_measurement_ms);
    if (measurement_elapsed_ms >= 20)
    {
        if (!is_dc_power_mode())
        {
            refresh_pack_and_cell_voltage_estimates(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
        }
        else
        {
            charger_runtime_state.displayed_pack_voltage_mv = charger_runtime_state.output_voltage_mv;
        }
        last_pack_measurement_ms = HAL_GetTick();
    }
    return;
}

/* 0x080141AC - Update elapsed seconds and integrate current in mA into capacity in mAh. */
void accumulate_session_time_and_capacity(charger_runtime_measurements_t*  runtime,
                                          const primary_settings_record_t* settings)
{
    if (settings->fields.task.active_mode == BATTERY_TASK_INACTIVE)
    {
        charger_session_totals.displayed_energy_wh           = 0;
        charger_session_totals.capacity_remainder_ma_seconds = 0;
        return;
    }
    if (runtime->task_state >= BATTERY_TASK_PHASE_COMPLETE)
    {
        return;
    }

    const battery_chemistry_t chemistry = settings->fields.task.chemistry;
    const bool                nickel    = chemistry == BATTERY_CHEMISTRY_NIMH || chemistry == BATTERY_CHEMISTRY_NICD;
    const bool                charge    = runtime->output_mode == CHARGER_OUTPUT_CHARGE;
    const bool                discharge = runtime->output_mode == CHARGER_OUTPUT_DISCHARGE;
    if (charge || discharge)
    {
        ++runtime->elapsed_seconds;
        if (nickel && settings->fields.task.task_mode == NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE &&
            (runtime->task_state == NICKEL_WAIT_AFTER_CHARGE || runtime->task_state == NICKEL_WAIT_AFTER_DISCHARGE))
        {
            return;
        }

        const uint16_t current_ma   = charge ? runtime->charge_current_ma : runtime->discharge_current_ma;
        uint16_t*      capacity_mah = charge ? &runtime->charge_capacity_mah : &runtime->discharge_capacity_mah;
        charger_session_totals.capacity_remainder_ma_seconds += current_ma;
        const float capacity_increment_mah = charger_session_totals.capacity_remainder_ma_seconds / 3600.0f;
        *capacity_mah                      = (uint16_t)(uint32_t)(*capacity_mah + capacity_increment_mah);
        charger_session_totals.capacity_remainder_ma_seconds =
            (uint16_t)(uint32_t)charger_session_totals.capacity_remainder_ma_seconds % 3600;
        runtime->displayed_capacity_mah = *capacity_mah;

        if (nickel && nickel_cycle_recording.phase != NICKEL_RECORDING_IDLE)
        {
            if (charge && nickel_cycle_recording.charge_cycle >= 1 &&
                nickel_cycle_recording.charge_cycle <= NICKEL_CYCLE_HISTORY_LENGTH)
            {
                const unsigned cycle_index                            = nickel_cycle_recording.charge_cycle - 1;
                nickel_cycle_history.charge_capacity_mah[cycle_index] = *capacity_mah;
                ++nickel_cycle_history.charge_seconds[cycle_index];
            }
            else if (discharge && nickel_cycle_recording.discharge_cycle >= 1 &&
                     nickel_cycle_recording.discharge_cycle <= NICKEL_CYCLE_HISTORY_LENGTH)
            {
                const unsigned cycle_index                               = nickel_cycle_recording.discharge_cycle - 1;
                nickel_cycle_history.discharge_capacity_mah[cycle_index] = *capacity_mah;
                ++nickel_cycle_history.discharge_seconds[cycle_index];
            }
        }

        if (discharge)
        {
            const float balance_increment_mah = charger_session_totals.balance_capacity_remainder_ma_seconds / 3600.0f;
            charger_session_totals.balance_capacity_mah =
                (uint16_t)(uint32_t)(charger_session_totals.balance_capacity_mah + balance_increment_mah);
            charger_session_totals.balance_capacity_remainder_ma_seconds =
                (uint16_t)(uint32_t)charger_session_totals.balance_capacity_remainder_ma_seconds % 3600;
        }
    }

    if (chemistry <= BATTERY_CHEMISTRY_LEAD_ACID)
    {
        const uint8_t series_cells =
            nickel ? runtime->nickel_cell_count_estimate : settings->fields.task.configured_series_cells;
        const float cell_energy = (float)runtime->displayed_capacity_mah * nominal_cell_voltage_mv[chemistry];
        charger_session_totals.displayed_energy_wh = (cell_energy * series_cells / 1000.0f) / 1000.0f;
    }
}

static uint16_t average_nickel_peak_voltage_samples(void)
{
    uint32_t voltage_sum_mv = 0;
    for (unsigned sample = 0; sample < NICKEL_VOLTAGE_SAMPLE_COUNT; ++sample)
    {
        voltage_sum_mv += charger_runtime_state.nickel_voltage_samples_mv[sample];
    }
    return (uint16_t)(voltage_sum_mv / NICKEL_VOLTAGE_SAMPLE_COUNT);
}

/* 0x08018DDC - Reset battery feedback and seed charge PWM from measured voltage + 200 mV. The discharge path selects
 *
 * the low-frequency PWM profile and starts at command 50. */
static void initialize_battery_output_feedback(charger_runtime_measurements_t*  runtime,
                                               const primary_settings_record_t* settings)
{
    short   measured_voltage_mv;
    uint8_t startup_pwm_mode;
    int     discharge_selected;

    runtime->nickel_peak_voltage_mv      = 0;
    runtime->nickel_qualification_count  = 0;
    runtime->nickel_rest_elapsed_seconds = 0;
    update_charge_pack_voltage_ceiling(runtime, settings);
    discharge_selected = is_battery_discharge_task_selected();
    if (discharge_selected == 0)
    {
        if (charger_runtime_state.balance_connected == 1)
        {
            measured_voltage_mv = (int16_t)runtime->displayed_pack_voltage_mv;
        }
        else
        {
            measured_voltage_mv = (int16_t)runtime->output_voltage_mv;
        }
        startup_pwm_mode                = seed_output_pwm_from_voltage_ratio(measured_voltage_mv + 200,
                                                                             &runtime->output_pwm_compare,
                                                                             OUTPUT_PWM_PROFILE_50_KHZ);
        charger_output_request.pwm_mode = startup_pwm_mode;
    }
    else
    {
        set_output_pwm_period_profile(OUTPUT_PWM_PROFILE_10_KHZ);
        runtime->output_pwm_compare = 50;
    }
    runtime->temperature_power_derating_mw = 0;
    runtime->charge_capacity_mah           = 0;
    runtime->discharge_capacity_mah        = 0;
    runtime->balance_connected_at_start    = runtime->balance_connected;
    charge_feedback_phase                  = OUTPUT_FEEDBACK_CURRENT_CONTROL;
    charge_current_limit_ma                = (unsigned)settings->fields.task_charge_current_ma;
    return;
}

/* 0x08018F5C - Debounce the internal temperature limit and set fault 8. */
static void check_internal_overtemperature(volatile charger_input_status_t* input)
{
    if (charger_control_state.board_temperature_tenths_c <= INTERNAL_OVERTEMPERATURE_LIMIT_TENTHS_C)
    {
        overtemperature_sample_count = 0;
    }
    else
    {
        ++overtemperature_sample_count;
        if (overtemperature_sample_count > INTERNAL_OVERTEMPERATURE_SAMPLE_LIMIT)
        {
            input->fault_code            = CHARGER_FAULT_INTERNAL_OVERTEMPERATURE;
            overtemperature_sample_count = 0;
        }
    }
}

/* 0x08019CF0 - Advance the lithium charge output from startup through completion. */
void step_lithium_charge_state_machine(void)

{
    battery_task_phase_t charge_state;
    int                  task_step_result;

    charge_state = (battery_task_phase_t)charger_runtime_state.task_state;
    /* PB5 is already high. Wait more than 400 ms, then seed and start TIM1. */
    if (charge_state == BATTERY_TASK_PHASE_WAIT_FOR_OUTPUT)
    {
        const int32_t relay_settling_ms = elapsed_hal_ticks(lithium_charge_relay_enabled_ms);
        if (400 < relay_settling_ms)
        {
            initialize_battery_output_feedback(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
            start_output_pwm_channels();
            charger_runtime_state.output_mode = CHARGER_OUTPUT_CHARGE;
            charger_runtime_state.task_state  = BATTERY_TASK_PHASE_REGULATE_CHARGE;
            charger_runtime_state.task_status = CHARGER_TASK_STATUS_IDLE;
            /* Start the current request at 200 mA and service this task every 10 ms. */
            charger_output_request.current_ma = 200;
            enable_output_power_stage();
            battery_task_interval_ms = 10;
        }
    }
    else if (charge_state < BATTERY_TASK_PHASE_START_CHARGE_WITHOUT_IR)
    {
        if (charge_state == BATTERY_TASK_PHASE_PREPARE)
        {
            prepare_internal_resistance_test();
            charger_runtime_state.output_mode = CHARGER_OUTPUT_CHARGE;
        }
        /* The CC/CV logic updates the request. ADC feedback drives the PWM compares. */
        else if (charge_state == BATTERY_TASK_PHASE_REGULATE_CHARGE)
        {
            task_step_result = update_lithium_charge_current_request(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
            if ((task_step_result != 0) && (charger_runtime_state.task_state = BATTERY_TASK_PHASE_COMPLETE,
                                            STOCK_SECONDARY_SETTINGS.fields.holding_voltage_enabled != 0))
            {
                /* Holding Voltage (secondary settings +0x0c) starts with PWM stopped. */
                charge_feedback_phase            = OUTPUT_FEEDBACK_VOLTAGE_LIMIT;
                holding_voltage_control.substate = 0;
                clear_output_pwm_compares();
                stop_output_pwm_channels();
            }
        }
        else if ((charge_state == BATTERY_TASK_PHASE_MEASURE_RESISTANCE) &&
                 (task_step_result = step_internal_resistance_test(&charger_runtime_state), task_step_result != 0))
        {
            /* The resistance pulse has ended. Record when PB5 is reasserted. */
            charger_runtime_state.task_state = BATTERY_TASK_PHASE_WAIT_FOR_OUTPUT;
            lithium_charge_relay_enabled_ms  = HAL_GetTick();
            enable_output_power_stage();
        }
    }
    /* Storage can enter here to charge a low pack without an IR pulse. */
    else if (charge_state == BATTERY_TASK_PHASE_START_CHARGE_WITHOUT_IR)
    {
        charger_runtime_state.task_state = BATTERY_TASK_PHASE_WAIT_FOR_OUTPUT;
        lithium_charge_relay_enabled_ms  = HAL_GetTick();
        enable_output_power_stage();
    }
    else if (charge_state == BATTERY_TASK_PHASE_COMPLETE)
    {
        if (STOCK_SECONDARY_SETTINGS.fields.holding_voltage_enabled == 0)
        {
            /* The outer battery task finalizer stops the power stage in state 0xFE. */
            charger_runtime_state.task_state = BATTERY_TASK_PHASE_STOPPED;
        }
        else
        {
            service_lithium_holding_voltage(&holding_voltage_control.substate);
        }
    }
    else if (charge_state == BATTERY_TASK_PHASE_STOPPED)
    {
        /* Clear the battery task run flag. */
        STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_INACTIVE;
    }
    return;
}

/* 0x08019E04 - Ramp the CC request within the configured current and power limits. In CV, adjust that same current
 *
 * request using pack and cell voltages. Return nonzero at charge completion. */
static bool update_lithium_charge_current_request(charger_runtime_measurements_t*  runtime,
                                                  const primary_settings_record_t* settings)
{
    uint8_t  previous_sample_count;
    uint16_t regulation_value;
    uint8_t* sample_count;
    int      cutoff_result;
    unsigned regulation_limit;

    if (runtime->balance_connected == 1)
    {
        runtime->balance_mode = BALANCE_MODE_EQUALIZE;
    }
    else
    {
        runtime->balance_mode = BALANCE_MODE_OFF;
    }
    if ((unsigned)settings->fields.task.configured_series_cells * (settings->fields.task_cell_target_mv + 500) <
        (unsigned)runtime->output_voltage_mv)
    {
        previous_sample_count                       = lithium_regulation.pack_overvoltage_samples;
        lithium_regulation.pack_overvoltage_samples = lithium_regulation.pack_overvoltage_samples + 1;
        if (previous_sample_count >= 150)
        {
            charger_control_state.fault_code = CHARGER_FAULT_OUTLET_OVERLOAD;
        }
    }
    else
    {
        lithium_regulation.pack_overvoltage_samples = 0;
    }
    if ((settings->fields.task_cell_target_mv + B6NEO_LITHIUM_LOW_CELL_OVERVOLTAGE_MARGIN_MV < runtime->cells.min_mv) ||
        (settings->fields.task_cell_target_mv + B6NEO_LITHIUM_HIGH_CELL_OVERVOLTAGE_MARGIN_MV < runtime->cells.max_mv))
    {
        previous_sample_count                       = lithium_regulation.cell_overvoltage_samples;
        lithium_regulation.cell_overvoltage_samples = lithium_regulation.cell_overvoltage_samples + 1;
        if (previous_sample_count >= 150)
        {
            charger_control_state.fault_code = CHARGER_FAULT_OUTLET_OVERLOAD;
        }
    }
    else
    {
        lithium_regulation.cell_overvoltage_samples = 0;
    }
    const output_feedback_phase_t feedback_phase = charge_feedback_phase;
    if (feedback_phase == OUTPUT_FEEDBACK_CURRENT_CONTROL)
    {
        if (runtime->task_state == BATTERY_TASK_PHASE_COMPLETE)
        {
            charge_current_limit_ma = 500;
        }
        else
        {
            charge_current_limit_ma =
                power_limited_output_value(available_output_power_mw(charger_power_budget_mw, runtime),
                                           runtime->output_voltage_mv);
        }
        if (charge_current_limit_ma < (unsigned)settings->fields.task_charge_current_ma)
        {
            regulation_value = (uint16_t)charge_current_limit_ma;
        }
        else
        {
            regulation_value = settings->fields.task_charge_current_ma;
        }
        if ((int)(unsigned)charger_output_request.current_ma < (int)(regulation_value - 10))
        {
            previous_sample_count                           = lithium_regulation.current_request_ramp_samples;
            lithium_regulation.current_request_ramp_samples = lithium_regulation.current_request_ramp_samples + 1;
            if (10 < previous_sample_count)
            {
                charger_output_request.current_ma = charger_output_request.current_ma + 5;
            }
        }
        else
        {
            lithium_regulation.current_request_ramp_samples = 0;
            if ((regulation_value + B6NEO_LITHIUM_CC_CURRENT_REDUCTION_MARGIN_MA < charger_output_request.current_ma) &&
                (100 < charger_output_request.current_ma))
            {
                charger_output_request.current_ma = charger_output_request.current_ma - 10;
            }
        }
        if (runtime->balance_connected != 0)
        {
            if (settings->fields.task_cell_target_mv + B6NEO_LITHIUM_CV_ENTRY_MARGIN_MV < runtime->cells.max_mv)
            {
                previous_sample_count                        = lithium_regulation.above_target_cell_samples;
                lithium_regulation.above_target_cell_samples = lithium_regulation.above_target_cell_samples + 1;
                if (10 < previous_sample_count)
                {
                    charge_feedback_phase = OUTPUT_FEEDBACK_VOLTAGE_LIMIT;
                }
            }
            else if (lithium_regulation.above_target_cell_samples != 0)
            {
                lithium_regulation.above_target_cell_samples = lithium_regulation.above_target_cell_samples - 1;
            }
        }
        if (charger_output_request.pack_voltage_ceiling_mv < runtime->output_voltage_mv)
        {
            previous_sample_count                        = lithium_regulation.above_target_pack_samples;
            lithium_regulation.above_target_pack_samples = lithium_regulation.above_target_pack_samples + 1;
            if (10 < previous_sample_count)
            {
                charge_feedback_phase = OUTPUT_FEEDBACK_VOLTAGE_LIMIT;
            }
        }
        else if (lithium_regulation.above_target_pack_samples != 0)
        {
            lithium_regulation.above_target_pack_samples = lithium_regulation.above_target_pack_samples - 1;
        }
        sample_count = &lithium_regulation.idle_current_samples;
        if (((charger_output_request.pack_voltage_ceiling_mv < runtime->output_voltage_mv) ||
             ((int16_t)runtime->output_pwm_compare == (int16_t)output_pwm_state.compare_limit_ticks)) &&
            (runtime->charge_current_ma < 50))
        {
            previous_sample_count                   = lithium_regulation.idle_current_samples;
            lithium_regulation.idle_current_samples = lithium_regulation.idle_current_samples + 1;
            if (2 < previous_sample_count)
            {
                charge_feedback_phase                          = OUTPUT_FEEDBACK_RECOVERY_PROBE;
                lithium_regulation.recheck_voltage_after_probe = 0;
                *sample_count                                  = 0;
            }
        }
        else if (lithium_regulation.idle_current_samples != 0)
        {
            lithium_regulation.idle_current_samples = lithium_regulation.idle_current_samples - 1;
        }
    }
    else if (feedback_phase == OUTPUT_FEEDBACK_VOLTAGE_LIMIT)
    {
        if (runtime->balance_connected == 0)
        {
            regulation_limit = (unsigned)charger_output_request.pack_voltage_ceiling_mv;
            regulation_value = runtime->output_voltage_mv;
            if ((regulation_value < regulation_limit) &&
                (charger_output_request.current_ma < settings->fields.task_charge_current_ma))
            {
                previous_sample_count                           = lithium_regulation.current_request_ramp_samples;
                lithium_regulation.current_request_ramp_samples = lithium_regulation.current_request_ramp_samples + 1;
                if (10 < previous_sample_count)
                {
                    charger_output_request.current_ma = charger_output_request.current_ma + 5;
                }
            }
            else
            {
                lithium_regulation.current_request_ramp_samples = 0;
                if ((regulation_limit + 10 < (unsigned)regulation_value) && (charger_output_request.current_ma > 150))
                {
                    charger_output_request.current_ma = charger_output_request.current_ma - 20;
                }
            }
        }
        else
        {
            regulation_limit = (unsigned)(uint16_t)((int16_t)settings->fields.task_cell_target_mv + 5);
            regulation_value = runtime->cells.max_mv;
            if ((regulation_value < regulation_limit) &&
                (charger_output_request.current_ma < settings->fields.task_charge_current_ma))
            {
                previous_sample_count                           = lithium_regulation.current_request_ramp_samples;
                lithium_regulation.current_request_ramp_samples = lithium_regulation.current_request_ramp_samples + 1;
                if (10 < previous_sample_count)
                {
                    charger_output_request.current_ma = charger_output_request.current_ma + 5;
                }
            }
            else
            {
                lithium_regulation.current_request_ramp_samples = 0;
                if ((regulation_limit + 5 < (unsigned)regulation_value) && (charger_output_request.current_ma > 150))
                {
                    charger_output_request.current_ma = charger_output_request.current_ma - 20;
                }
            }
        }
        if (runtime->task_state == BATTERY_TASK_PHASE_COMPLETE)
        {
            charge_current_limit_ma = 500;
            if (charge_current_limit_ma < (unsigned)runtime->charge_current_ma)
            {
                regulation_limit = (unsigned)(uint16_t)charge_current_limit_ma;
            }
        }
        else if (runtime->task_state == BATTERY_TASK_PHASE_REGULATE_CHARGE)
        {
            charge_current_limit_ma =
                power_limited_output_value(available_output_power_mw(charger_power_budget_mw, runtime),
                                           runtime->output_voltage_mv);
            if (charge_current_limit_ma < (unsigned)settings->fields.task_charge_current_ma)
            {
                regulation_value = (uint16_t)charge_current_limit_ma;
            }
            else
            {
                regulation_value = settings->fields.task_charge_current_ma;
            }
            regulation_limit = (unsigned)regulation_value;
            cutoff_result    = should_check_charge_termination(runtime, settings);
            if (cutoff_result == BATTERY_CUTOFF_REACHED)
            {
                cutoff_result = check_battery_voltage_cutoff(runtime, settings, BATTERY_CONDITION_CHARGE);
                sample_count  = &lithium_regulation.at_output_limit_samples;
                if (cutoff_result == BATTERY_CUTOFF_REACHED)
                {
                    lithium_regulation.at_output_limit_samples = 0;
                    const uint8_t previous_termination_count   = runtime->charge_termination_sample_count;
                    runtime->charge_termination_sample_count   = previous_termination_count + 1U;
                    if ((uint8_t)(previous_termination_count + 1U) > 50)
                    {
                        runtime->charge_termination_sample_count = 0;
                        return 1;
                    }
                }
                else if ((cutoff_result == BATTERY_CUTOFF_WAIT_FOR_CELL_SPREAD) &&
                         (previous_sample_count                      = lithium_regulation.at_output_limit_samples,
                          lithium_regulation.at_output_limit_samples = lithium_regulation.at_output_limit_samples + 1,
                          previous_sample_count > 50))
                {
                    runtime->charge_termination_sample_count = 0;
                    *sample_count                            = 0;
                    charge_feedback_phase                    = OUTPUT_FEEDBACK_WAIT_FOR_CELL_SPREAD;
                }
                else if (settings->fields.task.configured_series_cells == 1)
                {
                    runtime->charge_termination_sample_count = 0;
                }
                if (((runtime->charge_current_ma < 200) && (runtime->balance_connected == 1)) ||
                    (runtime->balance_connected == 0))
                {
                    if (lithium_regulation.low_current_timing == 0)
                    {
                        lithium_regulation.low_current_started_s = (int32_t)charger_runtime_state.elapsed_seconds;
                        lithium_regulation.low_current_timing    = 1;
                    }
                    if (((runtime->balance_connected == 1) &&
                         ((unsigned)((int32_t)runtime->elapsed_seconds - lithium_regulation.low_current_started_s) >=
                          60)) ||
                        ((runtime->balance_connected == 0 &&
                          ((unsigned)((int32_t)runtime->elapsed_seconds - lithium_regulation.low_current_started_s) >=
                           60))))
                    {
                        lithium_regulation.low_current_timing    = 0;
                        runtime->charge_termination_sample_count = 0;
                        return 1;
                    }
                }
                else
                {
                    lithium_regulation.low_current_timing = 0;
                }
            }
            else
            {
                lithium_regulation.low_current_timing = 0;
                if (lithium_regulation.at_output_limit_samples != 0)
                {
                    lithium_regulation.at_output_limit_samples = lithium_regulation.at_output_limit_samples - 1;
                }
                if (runtime->charge_termination_sample_count != 0)
                {
                    runtime->charge_termination_sample_count = runtime->charge_termination_sample_count + -1;
                }
            }
        }
        if (regulation_limit < runtime->charge_current_ma)
        {
            previous_sample_count                          = lithium_regulation.current_above_limit_samples;
            lithium_regulation.current_above_limit_samples = lithium_regulation.current_above_limit_samples + 1;
            if (2 < previous_sample_count)
            {
                charge_feedback_phase             = OUTPUT_FEEDBACK_CURRENT_CONTROL;
                charger_output_request.current_ma = (uint16_t)regulation_limit;
            }
        }
        else if (lithium_regulation.current_above_limit_samples != 0)
        {
            lithium_regulation.current_above_limit_samples = lithium_regulation.current_above_limit_samples - 1;
        }
        sample_count = &lithium_regulation.idle_current_samples;
        if (((charger_output_request.pack_voltage_ceiling_mv < runtime->output_voltage_mv) ||
             ((int16_t)runtime->output_pwm_compare == (int16_t)output_pwm_state.compare_limit_ticks)) &&
            (runtime->charge_current_ma < 50))
        {
            previous_sample_count                   = lithium_regulation.idle_current_samples;
            lithium_regulation.idle_current_samples = lithium_regulation.idle_current_samples + 1;
            if (2 < previous_sample_count)
            {
                charge_feedback_phase                          = OUTPUT_FEEDBACK_RECOVERY_PROBE;
                lithium_regulation.recheck_voltage_after_probe = 0;
                *sample_count                                  = 0;
            }
        }
        else if (lithium_regulation.idle_current_samples != 0)
        {
            lithium_regulation.idle_current_samples = lithium_regulation.idle_current_samples + -1;
        }
    }
    else if (feedback_phase == OUTPUT_FEEDBACK_RECOVERY_PROBE)
    {
        charger_output_request.current_ma = 50;
        if (charger_runtime_state.charge_current_ma > 50)
        {
            charge_feedback_phase = OUTPUT_FEEDBACK_CURRENT_CONTROL;
        }
        sample_count                                   = &lithium_regulation.recheck_voltage_after_probe;
        previous_sample_count                          = lithium_regulation.recheck_voltage_after_probe;
        lithium_regulation.recheck_voltage_after_probe = previous_sample_count + 1;
        if ((uint8_t)(previous_sample_count + 1) > 50)
        {
            *sample_count = 0;
            if (runtime->task_state == BATTERY_TASK_PHASE_REGULATE_CHARGE)
            {
                charger_control_state.fault_code = CHARGER_FAULT_CONNECTION_BREAK;
            }
            else
            {
                runtime->task_state = BATTERY_TASK_PHASE_STOPPED;
            }
        }
    }
    else if (feedback_phase == OUTPUT_FEEDBACK_WAIT_FOR_CELL_SPREAD)
    {
        clear_output_pwm_compares();
        charger_output_request.current_ma = 0;
        cutoff_result                     = check_battery_voltage_cutoff(runtime, settings, BATTERY_CONDITION_CHARGE);
        sample_count                      = &lithium_regulation.at_output_limit_samples;
        if (cutoff_result == BATTERY_CUTOFF_REACHED)
        {
            const uint8_t previous_termination_count = runtime->charge_termination_sample_count;
            runtime->charge_termination_sample_count = previous_termination_count + 1U;
            if ((uint8_t)(previous_termination_count + 1U) > 50)
            {
                lithium_regulation.at_output_limit_samples = 0;
                runtime->charge_termination_sample_count   = 0;
                return 1;
            }
        }
        else if (cutoff_result == BATTERY_CUTOFF_PENDING)
        {
            previous_sample_count                      = lithium_regulation.at_output_limit_samples;
            lithium_regulation.at_output_limit_samples = previous_sample_count + 1;
            if ((uint8_t)(previous_sample_count + 1) > 50)
            {
                runtime->charge_termination_sample_count = 0;
                *sample_count                            = 0;
                charger_output_request.current_ma        = 150;
                charge_feedback_phase                    = OUTPUT_FEEDBACK_VOLTAGE_LIMIT;
            }
        }
        else
        {
            if (runtime->charge_termination_sample_count != 0)
            {
                runtime->charge_termination_sample_count = runtime->charge_termination_sample_count + -1;
            }
            if (lithium_regulation.at_output_limit_samples != 0)
            {
                lithium_regulation.at_output_limit_samples = lithium_regulation.at_output_limit_samples - 1;
            }
        }
    }
    return 0;
}

static bool should_check_charge_termination(charger_runtime_measurements_t*  runtime,
                                            const primary_settings_record_t* settings)
{
    if (runtime->charge_current_ma < runtime->termination_current_ma)
    {
        return 1;
    }
    if (runtime->charge_current_ma < 400)
    {
        if ((runtime->balance_connected == 1) &&
            (settings->fields.task_cell_target_mv + B6NEO_TERMINATION_LOW_CELL_MARGIN_MV < runtime->cells.min_mv))
        {
            return 1;
        }
        if ((runtime->balance_connected == 1) &&
            (settings->fields.task_cell_target_mv + B6NEO_TERMINATION_HIGH_CELL_MARGIN_MV < runtime->cells.max_mv))
        {
            return 1;
        }
        if ((runtime->balance_connected == 0) &&
            ((unsigned)settings->fields.task.configured_series_cells * (settings->fields.task_cell_target_mv + 10) <
             (unsigned)runtime->output_voltage_mv))
        {
            return 1;
        }
        if ((settings->fields.task.configured_series_cells == 1) && (runtime->charge_current_ma < 300))
        {
            return 1;
        }
        if ((runtime->output_voltage_mv <
             charger_input_state.input_voltage_mv + B6NEO_TERMINATION_INPUT_OUTPUT_TOLERANCE_MV) &&
            (charger_input_state.input_voltage_mv <
             runtime->output_voltage_mv + B6NEO_TERMINATION_INPUT_OUTPUT_TOLERANCE_MV))
        {
            return 1;
        }
    }
    return 0;
}

/* 0x0801A454 - Compare pack or cell voltage with the storage target and choose the charge or discharge path. */
void step_lithium_storage_task(void)

{
    if (STOCK_LITHIUM_STORAGE_TIMER_STARTED == 0)
    {
        STOCK_LITHIUM_STORAGE_TIMER_STARTED = 1;
        lithium_storage_started_ms          = HAL_GetTick();
    }
    else
    {
        const int32_t storage_settling_ms = elapsed_hal_ticks(lithium_storage_started_ms);
        if (storage_settling_ms > 250)
        {
            if (charger_runtime_state.task_state == BATTERY_TASK_PHASE_PREPARE)
            {
                int voltage_error_mv;
                int tolerance_mv;
                if (charger_runtime_state.balance_connected == 0)
                {
                    const uint16_t corrected_pack_mv =
                        apply_terminal_voltage_correction(charger_runtime_state.displayed_pack_voltage_mv);
                    const int pack_target_mv = STOCK_PRIMARY_SETTINGS.fields.task.configured_series_cells *
                                               (int16_t)STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv;
                    voltage_error_mv         = corrected_pack_mv - pack_target_mv;
                    tolerance_mv             = 10;
                }
                else
                {
                    voltage_error_mv =
                        (int)charger_runtime_state.cells.min_mv - STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv;
                    tolerance_mv = 0;
                }
                if (abs(voltage_error_mv) <= tolerance_mv)
                {
                    charger_runtime_state.task_state  = BATTERY_TASK_PHASE_STOPPED;
                    lithium_storage_direction         = LITHIUM_STORAGE_DIRECTION_CHARGE;
                    charger_runtime_state.output_mode = CHARGER_OUTPUT_CHARGE;
                }
                else if (voltage_error_mv > tolerance_mv)
                {
                    lithium_storage_direction = LITHIUM_STORAGE_DIRECTION_DISCHARGE;
                    start_lithium_storage_discharge();
                    charger_runtime_state.task_state = BATTERY_TASK_PHASE_REGULATE_DISCHARGE;
                }
                else
                {
                    charger_runtime_state.task_state = BATTERY_TASK_PHASE_START_CHARGE_WITHOUT_IR;
                    lithium_storage_direction        = LITHIUM_STORAGE_DIRECTION_CHARGE;
                }
                charger_runtime_state.balance_connected_at_start = charger_runtime_state.balance_connected;
            }
            else if (lithium_storage_direction == LITHIUM_STORAGE_DIRECTION_DISCHARGE)
            {
                step_battery_discharge_task();
            }
            else if (lithium_storage_direction == LITHIUM_STORAGE_DIRECTION_CHARGE)
            {
                step_lithium_charge_state_machine();
            }
        }
    }
    return;
}

static void start_lithium_storage_discharge(void)

{

    disable_pb5_and_clear_output_pwm();
    if (charger_runtime_state.balance_connected == 0)
    {
        if (STOCK_PRIMARY_SETTINGS.fields.task.configured_series_cells == 1)
        {
            charger_output_request.pack_voltage_ceiling_mv =
                (int16_t)STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv + 15;
        }
        else
        {
            charger_output_request.pack_voltage_ceiling_mv =
                (uint16_t)STOCK_PRIMARY_SETTINGS.fields.task.configured_series_cells *
                ((int16_t)STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv + 20);
        }
    }
    else
    {
        charger_output_request.pack_voltage_ceiling_mv =
            (uint16_t)STOCK_PRIMARY_SETTINGS.fields.task.configured_series_cells *
            ((int16_t)STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv + 5);
    }
    set_output_pwm_period_profile(OUTPUT_PWM_PROFILE_10_KHZ);
    charger_runtime_state.output_pwm_compare            = 0;
    charger_runtime_state.temperature_power_derating_mw = 0;
    charger_runtime_state.charge_capacity_mah           = 0;
    charger_runtime_state.discharge_capacity_mah        = 0;
    charger_runtime_state.balance_connected_at_start    = charger_runtime_state.balance_connected;
    charge_feedback_phase                               = OUTPUT_FEEDBACK_CURRENT_CONTROL;
    charger_runtime_state.output_mode                   = CHARGER_OUTPUT_DISCHARGE;
    charger_runtime_state.task_status                   = CHARGER_TASK_STATUS_IDLE;
    start_output_pwm_channels();
    enable_output_power_stage();
    battery_task_interval_ms = 10;
    return;
}

/* 0x0801A69C - Dispatch lithium Balance CHG, Charge, Storage, Discharge and the separate mode-6 sequence. */
static void dispatch_lithium_task_mode(void)

{

    switch (STOCK_PRIMARY_SETTINGS.fields.task.task_mode)
    {
    case LITHIUM_TASK_BALANCE_CHARGE:
    case LITHIUM_TASK_CHARGE:
        charger_runtime_state.termination_current_ma = 200;
        step_lithium_charge_state_machine();
        break;
    case LITHIUM_TASK_STORAGE:
        charger_runtime_state.termination_current_ma = STOCK_PRIMARY_SETTINGS.fields.task_charge_current_ma / 5;
        if (500 < charger_runtime_state.termination_current_ma)
        {
            charger_runtime_state.termination_current_ma = 500;
        }
        if (charger_runtime_state.termination_current_ma < 300)
        {
            charger_runtime_state.termination_current_ma = 300;
        }
        step_lithium_storage_task();
        break;
    case LITHIUM_TASK_DISCHARGE:
    case BATTERY_TASK_DISCHARGE_KILL:
        step_battery_discharge_task();
        break;
    case LITHIUM_TASK_SEQUENCE_6:
        if (lithium_sequence_state == LITHIUM_SEQUENCE_SELECT)
        {
            if ((int)((unsigned)STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv *
                          (unsigned)(uint8_t)STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells +
                      -50) < (int)(unsigned)charger_runtime_state.output_voltage_mv)
            {
                lithium_sequence_state = LITHIUM_SEQUENCE_WAIT_BEFORE_DISCHARGE;
                STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv =
                    STOCK_PRIMARY_SETTINGS.fields
                        .condition_mv_by_chemistry[STOCK_PRIMARY_SETTINGS.fields.task.chemistry]
                                                  [BATTERY_CONDITION_DISCHARGE];
                lithium_mode_6_settling_started_ms = HAL_GetTick();
            }
            else
            {
                charger_runtime_state.termination_current_ma = 200;
                lithium_sequence_state                       = LITHIUM_SEQUENCE_INITIAL_CHARGE;
            }
        }
        else if (lithium_sequence_state == LITHIUM_SEQUENCE_INITIAL_CHARGE)
        {
            if ((charger_runtime_state.task_state == BATTERY_TASK_PHASE_COMPLETE) ||
                (charger_runtime_state.task_state == BATTERY_TASK_PHASE_STOPPED))
            {
                disable_pb5_and_clear_output_pwm();
                charger_runtime_state.task_state   = BATTERY_TASK_PHASE_PREPARE;
                lithium_mode_6_settling_started_ms = HAL_GetTick();
                lithium_sequence_state             = LITHIUM_SEQUENCE_WAIT_BEFORE_DISCHARGE;
            }
            else
            {
                step_lithium_charge_state_machine();
            }
        }
        else if (lithium_sequence_state == LITHIUM_SEQUENCE_WAIT_BEFORE_DISCHARGE)
        {
            const int32_t mode_6_settling_ms = elapsed_hal_ticks(lithium_mode_6_settling_started_ms);
            if (1000 < mode_6_settling_ms)
            {
                lithium_sequence_state                       = LITHIUM_SEQUENCE_DISCHARGE;
                charger_runtime_state.charge_capacity_mah    = 0;
                charger_runtime_state.discharge_capacity_mah = 0;
                charger_runtime_state.displayed_capacity_mah = 0;
                charger_session_totals.displayed_energy_wh   = 0;
                charger_control_state.fault_code             = CHARGER_FAULT_NONE;
                STOCK_PRIMARY_SETTINGS.fields.task.configured_series_cells =
                    STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells;
                charger_runtime_state.task_status                   = CHARGER_TASK_STATUS_IDLE;
                charger_runtime_state.temperature_power_derating_mw = 0;
                charger_runtime_state.task_state                    = BATTERY_TASK_PHASE_PREPARE;
                charger_runtime_state.task_status                   = CHARGER_TASK_STATUS_IDLE;
                STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv =
                    STOCK_PRIMARY_SETTINGS.fields
                        .condition_mv_by_chemistry[STOCK_PRIMARY_SETTINGS.fields.task.chemistry]
                                                  [BATTERY_CONDITION_DISCHARGE];
                start_lithium_storage_discharge();
            }
        }
        else if (lithium_sequence_state == LITHIUM_SEQUENCE_DISCHARGE)
        {
            step_battery_discharge_task();
            if (charger_runtime_state.task_state == BATTERY_TASK_PHASE_STOPPED)
            {
                disable_pb5_and_clear_output_pwm();
                charger_runtime_state.charge_capacity_mah = 0;
                charger_control_state.fault_code          = CHARGER_FAULT_NONE;
                STOCK_PRIMARY_SETTINGS.fields.task.configured_series_cells =
                    STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells;
                charger_runtime_state.task_status                   = CHARGER_TASK_STATUS_IDLE;
                charger_runtime_state.temperature_power_derating_mw = 0;
                charger_runtime_state.task_state                    = BATTERY_TASK_PHASE_PREPARE;
                lithium_mode_6_settling_started_ms                  = HAL_GetTick();
                lithium_sequence_state                              = LITHIUM_SEQUENCE_WAIT_BEFORE_FINAL_CHARGE;
                STOCK_PRIMARY_SETTINGS.fields.task.active_mode      = BATTERY_TASK_ACTIVE;
            }
        }
        else if (lithium_sequence_state == LITHIUM_SEQUENCE_WAIT_BEFORE_FINAL_CHARGE)
        {
            const int32_t mode_6_settling_ms = elapsed_hal_ticks(lithium_mode_6_settling_started_ms);
            if (1000 < mode_6_settling_ms)
            {
                lithium_sequence_state                              = LITHIUM_SEQUENCE_FINAL_CHARGE;
                charger_runtime_state.termination_current_ma        = 200;
                charger_runtime_state.temperature_power_derating_mw = 0;
                STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv =
                    STOCK_PRIMARY_SETTINGS.fields
                        .lithium_storage_voltage_mv[STOCK_PRIMARY_SETTINGS.fields.task.chemistry];
            }
        }
        else if (lithium_sequence_state == LITHIUM_SEQUENCE_FINAL_CHARGE)
        {
            step_lithium_charge_state_machine();
        }
    }
    return;
}

void step_nickel_charge_and_repeak(void)

{
    battery_task_phase_t task_state;
    int                  phase_finished;

    bool waiting_between_peaks;

    task_state = (battery_task_phase_t)charger_runtime_state.task_state;
    if (task_state == BATTERY_TASK_PHASE_MEASURE_RESISTANCE)
    {
        nickel_cycle_recording.phase = NICKEL_RECORDING_IDLE;
        phase_finished               = step_internal_resistance_test(&charger_runtime_state);
        if (phase_finished != 0)
        {
            charger_runtime_state.task_state = BATTERY_TASK_PHASE_WAIT_FOR_OUTPUT;
            nickel_repeak_relay_enabled_ms   = HAL_GetTick();
            enable_output_power_stage();
        }
        goto service_nickel_elapsed_seconds;
    }
    if (task_state < BATTERY_TASK_PHASE_WAIT_FOR_OUTPUT)
    {
        if (task_state == BATTERY_TASK_PHASE_PREPARE)
        {
            prepare_internal_resistance_test();
            charger_runtime_state.output_mode = CHARGER_OUTPUT_CHARGE;
            goto service_nickel_elapsed_seconds;
        }
        if (task_state == BATTERY_TASK_PHASE_REGULATE_CHARGE)
        {
            if ((nickel_cycle_recording.phase != NICKEL_RECORDING_CHARGE) && (nickel_cycle_recording.charge_cycle < 6))
            {
                nickel_cycle_recording.charge_cycle = nickel_cycle_recording.charge_cycle + 1;
            }
            nickel_cycle_recording.phase = NICKEL_RECORDING_CHARGE;
            phase_finished =
                update_nickel_charge_current_and_detect_peak(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
            if (phase_finished != 0)
            {
                if ((STOCK_PRIMARY_SETTINGS.fields.task.task_mode == NICKEL_TASK_REPEAK) &&
                    (charger_runtime_state.completed_nickel_cycles == 0))
                {
                    charger_runtime_state.task_state = NICKEL_WAIT_AFTER_CHARGE;
                    ++charger_runtime_state.completed_nickel_cycles;
                    charger_runtime_state.nickel_rest_elapsed_seconds = 0;
                    set_buzzer_tone(2700, 100, 1);
                    clear_output_pwm_compares();
                    enable_output_power_stage();
                }
                else
                {
                    charger_runtime_state.task_state = BATTERY_TASK_PHASE_COMPLETE;
                }
            }
            goto service_nickel_elapsed_seconds;
        }
        waiting_between_peaks = task_state == NICKEL_WAIT_AFTER_CHARGE;
    }
    else
    {
        if (task_state == BATTERY_TASK_PHASE_WAIT_FOR_OUTPUT)
        {
            nickel_cycle_recording.phase    = NICKEL_RECORDING_IDLE;
            const int32_t relay_settling_ms = elapsed_hal_ticks(nickel_repeak_relay_enabled_ms);
            if (400 < relay_settling_ms)
            {
                start_nickel_charge_output(1);
            }
            goto service_nickel_elapsed_seconds;
        }
        if (task_state == BATTERY_TASK_PHASE_COMPLETE)
        {
            if (STOCK_SECONDARY_SETTINGS.fields.trickle_charge_current_ma < 50)
            {
                charger_runtime_state.task_state = BATTERY_TASK_PHASE_STOPPED;
            }
            else
            {
                service_nickel_postcharge_current(&charger_runtime_state);
            }
            if (24000 < charger_runtime_state.output_voltage_mv)
            {
                charger_runtime_state.task_state = BATTERY_TASK_PHASE_STOPPED;
            }
            goto service_nickel_elapsed_seconds;
        }
        waiting_between_peaks = false;
        if (task_state == BATTERY_TASK_PHASE_STOPPED)
        {
            STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_INACTIVE;
            goto service_nickel_elapsed_seconds;
        }
    }
    if (waiting_between_peaks)
    {
        nickel_cycle_recording.phase = NICKEL_RECORDING_IDLE;
        if (charger_second_pending != 0)
        {
            charger_second_pending = 0;
            charger_runtime_state.nickel_rest_elapsed_seconds =
                (int16_t)charger_runtime_state.nickel_rest_elapsed_seconds + 1;
        }
        if (charger_runtime_state.nickel_rest_elapsed_seconds <
            (uint16_t)(STOCK_PRIMARY_SETTINGS.fields.cycle_delay_minutes * 60u))
        {
            charger_runtime_state.nickel_average_voltage_mv = charger_runtime_state.output_voltage_mv;
        }
        else
        {
            start_nickel_charge_output(0);
            STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_ACTIVE;
        }
    }
service_nickel_elapsed_seconds:
    /* Thumb 0x0801D8F2 returns with pop {r4, pc}. */

    return;
}

static bool update_nickel_charge_current_and_detect_peak(charger_runtime_measurements_t*  runtime,
                                                         const primary_settings_record_t* settings)
{
    uint16_t* average_voltage_mv;
    uint8_t   sample_index_or_count;
    uint16_t  voltage_sample_mv;
    uint8_t*  peak_sample_index;
    uint16_t  current_or_voltage_sample;
    int       probe_result;
    unsigned  target_current_ma;

    charge_current_limit_ma = power_limited_output_value(available_output_power_mw(charger_power_budget_mw, runtime),
                                                         runtime->output_voltage_mv);
    const output_feedback_phase_t feedback_phase = charge_feedback_phase;
    if (feedback_phase == OUTPUT_FEEDBACK_CURRENT_CONTROL)
    {
        if (charge_current_limit_ma < 200)
        {
            target_current_ma = (unsigned)(uint16_t)charge_current_limit_ma;
        }
        else
        {
            target_current_ma = 200;
        }
        if ((runtime->charge_current_ma < target_current_ma) && (charger_output_request.current_ma < target_current_ma))
        {
            charger_output_request.current_ma = charger_output_request.current_ma + 5;
        }
        else if ((target_current_ma + 100 < (unsigned)runtime->charge_current_ma) &&
                 (100 < charger_output_request.current_ma))
        {
            charger_output_request.current_ma = charger_output_request.current_ma - 10;
        }
        if ((5 < runtime->nickel_rest_elapsed_seconds) &&
            (probe_result = detect_low_current_voltage_rise(runtime, &nickel_regulation.voltage_rise_samples),
             probe_result == 1))
        {
            charge_feedback_phase = OUTPUT_FEEDBACK_RECOVERY_PROBE;
        }
        if (charger_second_pending != 0)
        {
            charger_second_pending               = 0;
            runtime->nickel_rest_elapsed_seconds = (int16_t)runtime->nickel_rest_elapsed_seconds + 1;
        }
        if (runtime->nickel_rest_elapsed_seconds >= 60)
        {
            runtime->nickel_rest_elapsed_seconds        = 0;
            runtime->nickel_cell_count_estimate         = (uint8_t)(runtime->output_voltage_mv / 1500) + 1;
            charge_feedback_phase                       = OUTPUT_FEEDBACK_VOLTAGE_LIMIT;
            nickel_regulation.peak_sample_index         = 0;
            runtime->nickel_qualification_count         = (int16_t)runtime->nickel_qualification_count + 1;
            nickel_regulation.high_cell_voltage_samples = 0;
            nickel_regulation.voltage_rise_samples      = 0;
        }
    }
    else if (feedback_phase == OUTPUT_FEEDBACK_VOLTAGE_LIMIT)
    {
        if (charge_current_limit_ma < (unsigned)settings->fields.task_charge_current_ma)
        {
            current_or_voltage_sample = (uint16_t)charge_current_limit_ma;
        }
        else
        {
            current_or_voltage_sample = settings->fields.task_charge_current_ma;
        }
        target_current_ma         = (unsigned)current_or_voltage_sample;
        current_or_voltage_sample = runtime->charge_current_ma;
        if ((current_or_voltage_sample < target_current_ma) && (charger_output_request.current_ma < target_current_ma))
        {
            sample_index_or_count                          = nickel_regulation.current_request_ramp_samples;
            nickel_regulation.current_request_ramp_samples = nickel_regulation.current_request_ramp_samples + 1;
            if (10 < sample_index_or_count)
            {
                charger_output_request.current_ma = charger_output_request.current_ma + 5;
            }
        }
        else
        {
            nickel_regulation.current_request_ramp_samples = 0;
            if ((target_current_ma + 10 < (unsigned)current_or_voltage_sample) &&
                (100 < charger_output_request.current_ma))
            {
                charger_output_request.current_ma = charger_output_request.current_ma - 10;
            }
        }
        probe_result = detect_low_current_voltage_rise(runtime, &nickel_regulation.voltage_rise_samples);
        if (probe_result == 1)
        {
            charge_feedback_phase = OUTPUT_FEEDBACK_RECOVERY_PROBE;
        }
        if ((unsigned)runtime->nickel_cell_count_estimate * 1800 < (unsigned)runtime->output_voltage_mv)
        {
            sample_index_or_count                       = nickel_regulation.high_cell_voltage_samples;
            nickel_regulation.high_cell_voltage_samples = sample_index_or_count + 1;
            if ((uint8_t)(sample_index_or_count + 1) <= 100)
            {
                if (nickel_regulation.high_cell_voltage_samples != 0)
                {
                    nickel_regulation.high_cell_voltage_samples = nickel_regulation.high_cell_voltage_samples - 1;
                }
            }
            else
            {
                charge_feedback_phase                  = OUTPUT_FEEDBACK_CURRENT_CONTROL;
                nickel_regulation.voltage_rise_samples = 0;
            }
        }
        if (charger_second_pending != 0)
        {
            charger_second_pending                                    = 0;
            peak_sample_index                                         = &nickel_regulation.peak_sample_index;
            voltage_sample_mv                                         = runtime->output_voltage_mv;
            sample_index_or_count                                     = nickel_regulation.peak_sample_index;
            nickel_regulation.peak_sample_index                       = nickel_regulation.peak_sample_index + 1;
            runtime->nickel_voltage_samples_mv[sample_index_or_count] = voltage_sample_mv;
            if (*peak_sample_index >= 20)
            {
                *peak_sample_index        = 0;
                current_or_voltage_sample = average_nickel_peak_voltage_samples();
                average_voltage_mv        = &runtime->nickel_average_voltage_mv;
                *average_voltage_mv       = current_or_voltage_sample;
                if (runtime->nickel_peak_voltage_mv < *average_voltage_mv)
                {
                    runtime->nickel_peak_voltage_mv = *average_voltage_mv;
                }
                if ((unsigned)settings->fields
                            .condition_mv_by_chemistry[BATTERY_CHEMISTRY_NIMH][BATTERY_CONDITION_CHARGE] +
                        (unsigned)*average_voltage_mv <=
                    (unsigned)runtime->nickel_peak_voltage_mv)
                {
                    return 1;
                }
            }
        }
        /* The stock whole-degree slot has no identified writer. Use the board thermistor reading, converted to the
         * units of the configured cutoff. */
        if (charger_control_state.board_temperature_tenths_c / 10u >= settings->fields.temperature_cutoff_c)
        {
            return 1;
        }
    }
    else if (feedback_phase == OUTPUT_FEEDBACK_RECOVERY_PROBE)
    {
        probe_result = service_charge_current_recovery_probe(runtime);
        if (probe_result == 1)
        {
            charge_feedback_phase = OUTPUT_FEEDBACK_VOLTAGE_LIMIT;
        }
        nickel_regulation.voltage_rise_samples = 0;
    }
    return 0;
}

static void start_nickel_charge_output(int reset_completed_cycles)

{

    initialize_battery_output_feedback(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
    charger_runtime_state.output_mode = CHARGER_OUTPUT_CHARGE;
    charger_runtime_state.task_state  = BATTERY_TASK_PHASE_REGULATE_CHARGE;
    charger_runtime_state.task_status = CHARGER_TASK_STATUS_IDLE;
    charger_output_request.current_ma = 200;
    enable_output_power_stage();
    charger_runtime_state.nickel_average_voltage_mv = charger_runtime_state.output_voltage_mv;
    charger_runtime_state.nickel_cell_count_estimate =
        (uint8_t)(charger_runtime_state.nickel_average_voltage_mv / 1500) + 1;
    if (reset_completed_cycles == 1)
    {
        charger_runtime_state.completed_nickel_cycles = 0;
    }
    battery_task_interval_ms = 10;
    return;
}

void step_nickel_charge_discharge_cycle(battery_condition_direction_t first_direction)

{
    battery_task_phase_t task_state;
    int                  phase_finished;
    bool                 discharging;

    task_state = (battery_task_phase_t)charger_runtime_state.task_state;
    if (task_state == NICKEL_WAIT_AFTER_DISCHARGE)
    {
    test_cycle_rest_timer:
        nickel_cycle_recording.phase = NICKEL_RECORDING_IDLE;
        clear_output_pwm_compares();
        if ((uint8_t)STOCK_PRIMARY_SETTINGS.fields.cycle_count <= charger_runtime_state.completed_nickel_cycles)
        {
            charger_runtime_state.task_state = BATTERY_TASK_PHASE_COMPLETE;
            return;
        }
        if (charger_second_pending != 0)
        {
            charger_second_pending = 0;
            charger_runtime_state.nickel_rest_elapsed_seconds =
                (int16_t)charger_runtime_state.nickel_rest_elapsed_seconds + 1;
        }
        if (charger_runtime_state.nickel_rest_elapsed_seconds <
            (uint16_t)(STOCK_PRIMARY_SETTINGS.fields.cycle_delay_minutes * 60u))
        {
            charger_runtime_state.nickel_average_voltage_mv = charger_runtime_state.output_voltage_mv;
            return;
        }
        if (charger_runtime_state.task_state == NICKEL_WAIT_AFTER_CHARGE)
        {
            STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv = 900;
            start_nickel_cycle_discharge();
            charger_runtime_state.task_state  = BATTERY_TASK_PHASE_REGULATE_DISCHARGE;
            charger_runtime_state.output_mode = CHARGER_OUTPUT_DISCHARGE;
        }
        else
        {
            STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv = 1800;
            start_nickel_charge_output(0);
        }
        STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_ACTIVE;
        return;
    }
    if (task_state < BATTERY_TASK_PHASE_MEASURE_RESISTANCE)
    {
        if (task_state == BATTERY_TASK_PHASE_PREPARE)
        {
            STOCK_PRIMARY_SETTINGS.fields.nickel_cycle_first_direction = (uint8_t)first_direction;
            charger_runtime_state.nickel_average_voltage_mv            = charger_runtime_state.output_voltage_mv;
            charger_runtime_state.nickel_cell_count_estimate =
                (uint8_t)(charger_runtime_state.nickel_average_voltage_mv / 1500) + 1;
            charger_runtime_state.completed_nickel_cycles = 0;
            if (STOCK_PRIMARY_SETTINGS.fields.nickel_cycle_first_direction == BATTERY_CONDITION_CHARGE)
            {
                charger_runtime_state.task_state = BATTERY_TASK_PHASE_WAIT_FOR_OUTPUT;
                nickel_cycle_relay_enabled_ms    = HAL_GetTick();
                enable_output_power_stage();
            }
            else
            {
                STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv =
                    STOCK_PRIMARY_SETTINGS.fields
                        .condition_mv_by_chemistry[STOCK_PRIMARY_SETTINGS.fields.task.chemistry]
                                                  [BATTERY_CONDITION_DISCHARGE];
                start_nickel_cycle_discharge();
                charger_runtime_state.task_state  = BATTERY_TASK_PHASE_REGULATE_DISCHARGE;
                charger_runtime_state.output_mode = CHARGER_OUTPUT_DISCHARGE;
            }
            nickel_cycle_recording.phase = NICKEL_RECORDING_IDLE;
            return;
        }
        if (task_state == BATTERY_TASK_PHASE_REGULATE_CHARGE)
        {
            if ((nickel_cycle_recording.phase != NICKEL_RECORDING_CHARGE) && (nickel_cycle_recording.charge_cycle < 6))
            {
                nickel_cycle_recording.charge_cycle = nickel_cycle_recording.charge_cycle + 1;
            }
            nickel_cycle_recording.phase                      = NICKEL_RECORDING_CHARGE;
            STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv = 1800;
            phase_finished =
                update_nickel_charge_current_and_detect_peak(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
            if (phase_finished == 0)
            {
                return;
            }
            charger_runtime_state.task_state = NICKEL_WAIT_AFTER_CHARGE;
            if (STOCK_PRIMARY_SETTINGS.fields.nickel_cycle_first_direction == BATTERY_CONDITION_DISCHARGE)
            {
                ++charger_runtime_state.completed_nickel_cycles;
            }
            charger_runtime_state.nickel_rest_elapsed_seconds = 0;
            set_buzzer_tone(2700, 100, 1);
            enable_output_power_stage();
            return;
        }
        if (task_state == NICKEL_WAIT_AFTER_CHARGE)
        {
            goto test_cycle_rest_timer;
        }
        discharging = task_state == BATTERY_TASK_PHASE_REGULATE_DISCHARGE;
    }
    else
    {
        if (task_state == BATTERY_TASK_PHASE_WAIT_FOR_OUTPUT)
        {
            nickel_cycle_recording.phase    = NICKEL_RECORDING_IDLE;
            const int32_t relay_settling_ms = elapsed_hal_ticks(nickel_cycle_relay_enabled_ms);
            if (relay_settling_ms <= 400)
            {
                return;
            }
            start_nickel_charge_output(1);
            return;
        }
        if (task_state == BATTERY_TASK_PHASE_COMPLETE)
        {
            charger_runtime_state.task_state = BATTERY_TASK_PHASE_STOPPED;
            return;
        }
        discharging = false;
        if (task_state == BATTERY_TASK_PHASE_STOPPED)
        {
            goto check_cycle_discharge_cutoff;
        }
    }
    if (discharging)
    {
        if ((nickel_cycle_recording.phase != NICKEL_RECORDING_DISCHARGE) &&
            (nickel_cycle_recording.discharge_cycle < 6))
        {
            nickel_cycle_recording.discharge_cycle = nickel_cycle_recording.discharge_cycle + 1;
        }
        nickel_cycle_recording.phase = NICKEL_RECORDING_DISCHARGE;
        phase_finished = update_discharge_current_request(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
        if (phase_finished == 0)
        {
            return;
        }
        charger_runtime_state.task_state = NICKEL_WAIT_AFTER_DISCHARGE;
        if (STOCK_PRIMARY_SETTINGS.fields.nickel_cycle_first_direction == BATTERY_CONDITION_CHARGE)
        {
            ++charger_runtime_state.completed_nickel_cycles;
        }
        charger_runtime_state.nickel_rest_elapsed_seconds = 0;
        set_buzzer_tone(2700, 100, 1);
        enable_output_power_stage();
        return;
    }
check_cycle_discharge_cutoff:
    STOCK_PRIMARY_SETTINGS.fields.task.active_mode = BATTERY_TASK_INACTIVE;
    return;
}

static void service_nickel_postcharge_current(charger_runtime_measurements_t* runtime)
{
    int      probe_result;
    unsigned target_current_ma;

    if (nickel_regulation.postcharge_limit_seeded == 0)
    {
        charge_current_limit_ma =
            power_limited_output_value(available_output_power_mw(charger_power_budget_mw, runtime),
                                       runtime->output_voltage_mv);
        if (charge_current_limit_ma < 200)
        {
            target_current_ma = (unsigned)(uint16_t)charge_current_limit_ma;
        }
        else
        {
            target_current_ma = 200;
        }
        if ((runtime->charge_current_ma < target_current_ma) && (charger_output_request.current_ma < target_current_ma))
        {
            charger_output_request.current_ma = charger_output_request.current_ma + 5;
        }
        else if ((target_current_ma + 100 < (unsigned)runtime->charge_current_ma) &&
                 (100 < charger_output_request.current_ma))
        {
            charger_output_request.current_ma = charger_output_request.current_ma - 10;
        }
        probe_result = detect_low_current_voltage_rise(runtime, &nickel_regulation.postcharge_voltage_rise_samples);
        if (probe_result == 1)
        {
            nickel_regulation.postcharge_limit_seeded = 2;
        }
    }
    else if (nickel_regulation.postcharge_limit_seeded == 2)
    {
        probe_result = service_charge_current_recovery_probe(runtime);
        if (probe_result == 1)
        {
            charge_feedback_phase = OUTPUT_FEEDBACK_CURRENT_CONTROL;
        }
        nickel_regulation.postcharge_voltage_rise_samples = 0;
    }
    return;
}

/* 0x0801DF40 (FUN_0801df40) - Dispatch NiMH/NiCd task modes from settings +0x0B. */
static void dispatch_nickel_task_mode(void)

{
    const battery_task_settings_prefix_t* settings = &STOCK_PRIMARY_SETTINGS.fields.task;

    charger_runtime_state.balance_mode = BALANCE_MODE_OFF;
    switch (settings->task_mode)
    {
    case NICKEL_TASK_CHARGE:
    case NICKEL_TASK_REPEAK:
        step_nickel_charge_and_repeak();
        break;
    case NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE:
        step_nickel_charge_discharge_cycle(BATTERY_CONDITION_CHARGE);
        break;
    case NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE:
        step_nickel_charge_discharge_cycle(BATTERY_CONDITION_DISCHARGE);
        break;
    case NICKEL_TASK_DISCHARGE:
    case BATTERY_TASK_DISCHARGE_KILL:
        if ((nickel_cycle_recording.phase != NICKEL_RECORDING_DISCHARGE) &&
            (nickel_cycle_recording.discharge_cycle < 6))
        {
            nickel_cycle_recording.discharge_cycle = nickel_cycle_recording.discharge_cycle + 1;
        }
        nickel_cycle_recording.phase = NICKEL_RECORDING_DISCHARGE;
        step_battery_discharge_task();
    }
    return;
}

/* 0x08020660 (FUN_08020660) - Lead-acid charge sequencing around the initial internal-resistance test. */
void step_lead_acid_charge_state_machine(void)

{
    battery_task_phase_t task_state;
    int                  phase_finished;

    task_state = (battery_task_phase_t)charger_runtime_state.task_state;
    if (task_state == BATTERY_TASK_PHASE_MEASURE_RESISTANCE)
    {
        phase_finished = step_internal_resistance_test(&charger_runtime_state);
        if (phase_finished != 0)
        {
            charger_runtime_state.task_state = BATTERY_TASK_PHASE_WAIT_FOR_OUTPUT;
            lead_acid_relay_enabled_ms       = HAL_GetTick(); /* Begin the post-test settling interval. */
            enable_output_power_stage();
        }
    }
    else if (task_state < BATTERY_TASK_PHASE_WAIT_FOR_OUTPUT)
    {
        if (task_state == BATTERY_TASK_PHASE_PREPARE)
        {
            prepare_internal_resistance_test();
            charger_runtime_state.output_mode = CHARGER_OUTPUT_CHARGE;
        }
        else if ((task_state == BATTERY_TASK_PHASE_REGULATE_CHARGE) &&
                 (phase_finished = service_lead_acid_charge_regulation(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS),
                  phase_finished != 0))
        {
            charger_runtime_state.task_state = BATTERY_TASK_PHASE_STOPPED;
        }
    }
    else if (task_state == BATTERY_TASK_PHASE_WAIT_FOR_OUTPUT)
    {
        const int32_t relay_settling_ms = elapsed_hal_ticks(lead_acid_relay_enabled_ms);
        if (400 < relay_settling_ms)
        { /* Start regulation once more than 400 ms have elapsed. */
            initialize_battery_output_feedback(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
            charger_runtime_state.output_mode = CHARGER_OUTPUT_CHARGE;
            charger_runtime_state.task_state  = BATTERY_TASK_PHASE_REGULATE_CHARGE;
            charger_runtime_state.task_status = CHARGER_TASK_STATUS_IDLE;
            charger_output_request.current_ma = 200;
            enable_output_power_stage();
            battery_task_interval_ms = 10;
        }
    }
    else if (task_state == BATTERY_TASK_PHASE_STOPPED)
    {
        STOCK_PRIMARY_SETTINGS.fields.task.active_mode =
            BATTERY_TASK_INACTIVE; /* Clear the active task mode byte on terminal state 0xFE. */
    }
    return;
}

/* 0x08020718 (FUN_08020718) - Adjust the current request using measured voltage, task limits and the power budget.
 *
 * Return 1 on charge termination. */
static bool service_lead_acid_charge_regulation(charger_runtime_measurements_t*  runtime,
                                                const primary_settings_record_t* settings)
{
    uint8_t  previous_sample_count;
    uint16_t regulation_value;
    uint16_t measured_output_mv;
    uint8_t* sample_count;
    int      cutoff_result;
    unsigned target_current_ma;

    runtime->balance_mode = BALANCE_MODE_OFF;
    if ((unsigned)settings->fields.task.configured_series_cells * (settings->fields.task_cell_target_mv + 300) <
        (unsigned)runtime->output_voltage_mv)
    {
        previous_sample_count                         = lead_acid_regulation.pack_overvoltage_samples;
        lead_acid_regulation.pack_overvoltage_samples = lead_acid_regulation.pack_overvoltage_samples + 1;
        if (previous_sample_count >= 100)
        {
            charger_control_state.fault_code = CHARGER_FAULT_OUTLET_OVERLOAD;
        }
    }
    else
    {
        lead_acid_regulation.pack_overvoltage_samples = 0;
    }
    const output_feedback_phase_t feedback_phase = charge_feedback_phase;
    if (feedback_phase == OUTPUT_FEEDBACK_CURRENT_CONTROL)
    {
        if (runtime->task_state == BATTERY_TASK_PHASE_COMPLETE)
        {
            charge_current_limit_ma = 1000;
        }
        else
        {
            charge_current_limit_ma =
                power_limited_output_value(available_output_power_mw(charger_power_budget_mw, runtime),
                                           runtime->output_voltage_mv);
        }
        if (charge_current_limit_ma < (unsigned)settings->fields.task_charge_current_ma)
        {
            regulation_value = (uint16_t)charge_current_limit_ma;
        }
        else
        {
            regulation_value = settings->fields.task_charge_current_ma;
        }
        target_current_ma = (unsigned)regulation_value;
        regulation_value  = runtime->charge_current_ma;
        if ((regulation_value < target_current_ma) && (charger_output_request.current_ma < target_current_ma))
        {
            previous_sample_count                             = lead_acid_regulation.current_request_ramp_samples;
            lead_acid_regulation.current_request_ramp_samples = lead_acid_regulation.current_request_ramp_samples + 1;
            if (previous_sample_count > 30)
            {
                charger_output_request.current_ma = charger_output_request.current_ma + 1;
            }
        }
        else
        {
            lead_acid_regulation.current_request_ramp_samples = 0;
            if ((target_current_ma + 10 < (unsigned)regulation_value) && (100 < charger_output_request.current_ma))
            {
                charger_output_request.current_ma = charger_output_request.current_ma - 20;
            }
        }
        if (charger_output_request.pack_voltage_ceiling_mv + B6NEO_LEAD_ACID_CV_ENTRY_MARGIN_MV <
            runtime->output_voltage_mv)
        {
            previous_sample_count                          = lead_acid_regulation.above_target_pack_samples;
            lead_acid_regulation.above_target_pack_samples = lead_acid_regulation.above_target_pack_samples + 1;
            if (5 < previous_sample_count)
            {
                charge_feedback_phase = OUTPUT_FEEDBACK_VOLTAGE_LIMIT;
            }
        }
        else if (lead_acid_regulation.above_target_pack_samples != 0)
        {
            lead_acid_regulation.above_target_pack_samples = lead_acid_regulation.above_target_pack_samples - 1;
        }
        sample_count = &lead_acid_regulation.at_output_limit_samples;
        if ((charger_output_request.pack_voltage_ceiling_mv + B6NEO_LEAD_ACID_AT_VOLTAGE_LIMIT_MARGIN_MV <
             runtime->output_voltage_mv) &&
            (runtime->charge_current_ma < 50))
        {
            previous_sample_count                        = lead_acid_regulation.at_output_limit_samples;
            lead_acid_regulation.at_output_limit_samples = lead_acid_regulation.at_output_limit_samples + 1;
            if (2 < previous_sample_count)
            {
                charge_feedback_phase = OUTPUT_FEEDBACK_RECOVERY_PROBE;
                *sample_count         = 0;
            }
        }
        else if (lead_acid_regulation.at_output_limit_samples != 0)
        {
            lead_acid_regulation.at_output_limit_samples = lead_acid_regulation.at_output_limit_samples - 1;
        }
    }
    else if (feedback_phase == OUTPUT_FEEDBACK_VOLTAGE_LIMIT)
    {
        regulation_value   = charger_output_request.pack_voltage_ceiling_mv;
        measured_output_mv = runtime->output_voltage_mv;
        if (((unsigned)measured_output_mv < (unsigned)regulation_value) &&
            (charger_output_request.current_ma < settings->fields.task_charge_current_ma))
        {
            previous_sample_count                             = lead_acid_regulation.current_request_ramp_samples;
            lead_acid_regulation.current_request_ramp_samples = lead_acid_regulation.current_request_ramp_samples + 1;
            if (previous_sample_count > 20)
            {
                charger_output_request.current_ma = charger_output_request.current_ma + 1;
            }
        }
        else
        {
            lead_acid_regulation.current_request_ramp_samples = 0;
            if ((regulation_value + B6NEO_LEAD_ACID_CV_CURRENT_REDUCTION_MARGIN_MV < measured_output_mv) &&
                (charger_output_request.current_ma > 150))
            {
                charger_output_request.current_ma = charger_output_request.current_ma - 20;
            }
        }
        if (runtime->task_state == BATTERY_TASK_PHASE_REGULATE_CHARGE)
        {
            cutoff_result = should_check_charge_termination(runtime, settings);
            if (cutoff_result == BATTERY_CUTOFF_REACHED)
            {
                cutoff_result = check_battery_voltage_cutoff(runtime, settings, BATTERY_CONDITION_CHARGE);
                if (cutoff_result == BATTERY_CUTOFF_PENDING)
                {
                    if (runtime->charge_termination_sample_count != 0)
                    {
                        runtime->charge_termination_sample_count = runtime->charge_termination_sample_count + -1;
                    }
                }
                else
                {
                    const uint8_t previous_termination_count = runtime->charge_termination_sample_count;
                    runtime->charge_termination_sample_count = previous_termination_count + 1U;
                    if ((uint8_t)(previous_termination_count + 1U) > 50)
                    {
                        runtime->charge_termination_sample_count = 0;
                        return 1;
                    }
                }
                if (lead_acid_regulation.low_current_timing == 0)
                {
                    lead_acid_regulation.low_current_started_s = (int32_t)charger_runtime_state.elapsed_seconds;
                    lead_acid_regulation.low_current_timing    = 1;
                }
                if ((unsigned)((int32_t)runtime->elapsed_seconds - lead_acid_regulation.low_current_started_s) >= 180)
                {
                    lead_acid_regulation.low_current_timing  = 0;
                    runtime->charge_termination_sample_count = 0;
                    return 1;
                }
            }
            else
            {
                lead_acid_regulation.low_current_timing = 0;
                if (runtime->charge_termination_sample_count != 0)
                {
                    runtime->charge_termination_sample_count = runtime->charge_termination_sample_count + -1;
                }
            }
        }
        charge_current_limit_ma =
            power_limited_output_value(available_output_power_mw(charger_power_budget_mw, runtime),
                                       runtime->output_voltage_mv);
        if (charge_current_limit_ma < (unsigned)settings->fields.task_charge_current_ma)
        {
            regulation_value = (uint16_t)charge_current_limit_ma;
        }
        else
        {
            regulation_value = settings->fields.task_charge_current_ma;
        }
        if (regulation_value < runtime->charge_current_ma)
        {
            previous_sample_count                            = lead_acid_regulation.current_above_limit_samples;
            lead_acid_regulation.current_above_limit_samples = lead_acid_regulation.current_above_limit_samples + 1;
            if (2 < previous_sample_count)
            {
                charge_feedback_phase             = OUTPUT_FEEDBACK_CURRENT_CONTROL;
                charger_output_request.current_ma = regulation_value;
            }
        }
        else if (lead_acid_regulation.current_above_limit_samples != 0)
        {
            lead_acid_regulation.current_above_limit_samples = lead_acid_regulation.current_above_limit_samples - 1;
        }
        sample_count = &lead_acid_regulation.at_output_limit_samples;
        if (((charger_output_request.pack_voltage_ceiling_mv < runtime->output_voltage_mv) ||
             ((int16_t)runtime->output_pwm_compare == (int16_t)output_pwm_state.compare_limit_ticks)) &&
            (runtime->charge_current_ma < 50))
        {
            previous_sample_count                        = lead_acid_regulation.at_output_limit_samples;
            lead_acid_regulation.at_output_limit_samples = lead_acid_regulation.at_output_limit_samples + 1;
            if (10 < previous_sample_count)
            {
                charge_feedback_phase = OUTPUT_FEEDBACK_RECOVERY_PROBE;
                *sample_count         = 0;
            }
        }
        else if (lead_acid_regulation.at_output_limit_samples != 0)
        {
            lead_acid_regulation.at_output_limit_samples = lead_acid_regulation.at_output_limit_samples - 1;
        }
    }
    else if ((feedback_phase == OUTPUT_FEEDBACK_RECOVERY_PROBE) &&
             (cutoff_result = service_charge_current_recovery_probe(runtime), cutoff_result == BATTERY_CUTOFF_REACHED))
    {
        charge_feedback_phase = OUTPUT_FEEDBACK_CURRENT_CONTROL;
    }
    return 0;
}

/* 0x08020A4C (FUN_08020a4c) - Dispatch Normal, AGM and Cold Charge modes (0-2) or shared discharge (3). */
static void dispatch_lead_acid_task_mode(void)

{
    const uint8_t task_mode            = STOCK_PRIMARY_SETTINGS.fields.task.task_mode;
    charger_runtime_state.balance_mode = BALANCE_MODE_OFF;
    if (task_mode == LEAD_ACID_TASK_NORMAL_CHARGE || task_mode == LEAD_ACID_TASK_AGM_CHARGE ||
        task_mode == LEAD_ACID_TASK_COLD_CHARGE)
    {
        charger_runtime_state.termination_current_ma = STOCK_PRIMARY_SETTINGS.fields.task_charge_current_ma / 10;
        if (charger_runtime_state.termination_current_ma < 200)
        {
            charger_runtime_state.termination_current_ma = 200;
        }
        step_lead_acid_charge_state_machine();
    }
    else if (task_mode == LEAD_ACID_TASK_DISCHARGE || task_mode == BATTERY_TASK_DISCHARGE_KILL)
    {
        step_battery_discharge_task();
    }
    return;
}

void clamp_dc_power_settings_to_input_budget(void)
{
    primary_settings_record_t* const settings = &STOCK_PRIMARY_SETTINGS;
    if (settings->fields.dc_output_voltage_mv > B6NEO_REGULATED_OUTPUT_MAXIMUM_MV)
    {
        settings->fields.dc_output_voltage_mv = B6NEO_REGULATED_OUTPUT_MAXIMUM_MV;
    }
    else if (settings->fields.dc_output_voltage_mv < B6NEO_REGULATED_OUTPUT_MINIMUM_MV)
    {
        settings->fields.dc_output_voltage_mv = B6NEO_REGULATED_OUTPUT_MINIMUM_MV;
    }

    const uint16_t voltage_mv = settings->fields.dc_output_voltage_mv;
    STOCK_DC_OUTPUT_CURRENT_LIMIT_MA =
        (int)(power_limited_output_value(charger_power_budget_mw, voltage_mv) / 100u * 100u) - 100;
    if (STOCK_DC_OUTPUT_CURRENT_LIMIT_MA < 1000)
    {
        STOCK_DC_OUTPUT_CURRENT_LIMIT_MA = 1000;
    }
    if (STOCK_DC_OUTPUT_CURRENT_LIMIT_MA > 10000)
    {
        STOCK_DC_OUTPUT_CURRENT_LIMIT_MA = 10000;
    }
    if (settings->fields.dc_output_current_ma > STOCK_DC_OUTPUT_CURRENT_LIMIT_MA)
    {
        settings->fields.task_charge_current_ma = (uint16_t)STOCK_DC_OUTPUT_CURRENT_LIMIT_MA;
        settings->fields.dc_output_current_ma   = settings->fields.task_charge_current_ma;
    }
}

void load_battery_task_voltage_target(primary_settings_record_t* settings,
                                      int                        use_default_voltage,
                                      int                        direction_override,
                                      int                        override_direction)
{
    static const uint16_t lithium_default_target_mv[BATTERY_CHEMISTRY_LIHV + 1][BATTERY_CONDITION_DIRECTION_COUNT] = {
        [BATTERY_CHEMISTRY_LIPO]   = {4200, 3300},
        [BATTERY_CHEMISTRY_LI_ION] = {4100, 3200},
        [BATTERY_CHEMISTRY_LIFE]   = {3650, 2900},
        [BATTERY_CHEMISTRY_LIHV]   = {4350, 3400},
    };
    const battery_chemistry_t           chemistry = settings->fields.task.chemistry;
    const uint8_t                       task_mode = settings->fields.task.task_mode;
    const battery_condition_direction_t direction =
        override_direction == 1
            ? direction_override
            : (is_battery_discharge_task_selected() ? BATTERY_CONDITION_DISCHARGE : BATTERY_CONDITION_CHARGE);
    uint16_t* const target_mv = &settings->fields.task_cell_target_mv;

    if (task_mode == BATTERY_TASK_DISCHARGE_KILL && !override_direction)
    {
        *target_mv = discharge_kill_cell_cutoff_mv(chemistry);
    }
    else if (chemistry <= BATTERY_CHEMISTRY_LIHV)
    {
        if (override_direction == 1 && use_default_voltage == 1)
        {
            *target_mv = lithium_default_target_mv[chemistry][direction];
        }
        else if (task_mode == LITHIUM_TASK_STORAGE)
        {
            *target_mv =
                STOCK_PRIMARY_SETTINGS.fields.lithium_storage_voltage_mv[STOCK_PRIMARY_SETTINGS.fields.task.chemistry];
        }
        else
        {
            *target_mv = settings->fields.condition_mv_by_chemistry[chemistry][direction];
        }
    }
    else if (chemistry == BATTERY_CHEMISTRY_NIMH || chemistry == BATTERY_CHEMISTRY_NICD)
    {
        *target_mv                         = task_mode == NICKEL_TASK_DISCHARGE
                                                 ? settings->fields.condition_mv_by_chemistry[chemistry][direction]
                                                 : 1800;
        settings->fields.nickel_setting_18 = 5;
    }
    else if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID)
    {
        *target_mv = task_mode == LEAD_ACID_TASK_NORMAL_CHARGE || task_mode == LEAD_ACID_TASK_DISCHARGE
                         ? settings->fields.condition_mv_by_chemistry[chemistry][direction]
                         : 2450;
    }
}

/* Nickel chemistry with a charge/discharge cycle task mode (2 or 3). */
bool is_nickel_cycle_task_selected(void)
{
    const uint8_t task_mode = STOCK_PRIMARY_SETTINGS.fields.task.task_mode;
    return is_nickel_chemistry_selected() && (task_mode == NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE ||
                                              task_mode == NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE);
}

/* Nickel chemistry with the Re-Peak task mode (1). */
bool is_nickel_repeak_task_selected(void)
{
    const uint8_t task_mode = STOCK_PRIMARY_SETTINGS.fields.task.task_mode;
    return is_nickel_chemistry_selected() && task_mode == NICKEL_TASK_REPEAK;
}

/* Recognize the Discharge mode index for each chemistry family. */
bool is_battery_discharge_task_selected(void)
{
    const battery_task_settings_prefix_t* task      = &STOCK_PRIMARY_SETTINGS.fields.task;
    const battery_chemistry_t             chemistry = task->chemistry;
    const uint8_t                         task_mode = task->task_mode;

    return chemistry < BATTERY_CHEMISTRY_COUNT &&
           (task_mode == standard_discharge_task_mode(chemistry) || task_mode == BATTERY_TASK_DISCHARGE_KILL);
}

/* The stock Battery Type indices 4 and 5 are NiMH and NiCd. */
bool is_nickel_chemistry_selected(void)
{
    const battery_chemistry_t chemistry = STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
    return chemistry == BATTERY_CHEMISTRY_NIMH || chemistry == BATTERY_CHEMISTRY_NICD;
}

void reset_battery_task_cycle_history(void)
{
    holding_voltage_control.pwm_seeded     = 0;
    nickel_cycle_recording.phase           = NICKEL_RECORDING_IDLE;
    nickel_cycle_recording.charge_cycle    = 0;
    nickel_cycle_recording.discharge_cycle = 0;
    for (unsigned i = 0; i < NICKEL_CYCLE_HISTORY_LENGTH; ++i)
    {
        nickel_cycle_history.charge_capacity_mah[i]    = 0;
        nickel_cycle_history.discharge_capacity_mah[i] = 0;
        nickel_cycle_history.charge_seconds[i]         = 0;
        nickel_cycle_history.discharge_seconds[i]      = 0;
    }
}

/* The stock terminal-only correction changes slope above 4200 mV. */
static uint16_t apply_terminal_voltage_correction(uint16_t voltage_mv)
{
    const double delta_mv      = (int32_t)voltage_mv - 4200;
    const double slope         = voltage_mv <= 4200 ? 0.00285 : 0.002;
    const double correction_mv = 420.0 + delta_mv * slope;
    return (uint16_t)(uint32_t)(voltage_mv + correction_mv);
}
