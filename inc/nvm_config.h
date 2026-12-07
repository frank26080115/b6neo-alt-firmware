#ifndef B6NEO_NVM_CONFIG_H
#define B6NEO_NVM_CONFIG_H

#include "b6neo_types.h"

/*
 * Settings defaults, validation, load, and save interfaces.
 */

enum
{
    PRIMARY_SETTINGS_RECORD_BYTES   = 0x8A,
    SECONDARY_SETTINGS_RECORD_BYTES = 0x24,
    LITHIUM_STORAGE_PRESET_COUNT    = 16,
    DISCHARGE_KILL_MAX_CELL_MV      = 4350,
};

typedef enum
{
    BATTERY_CONDITION_CHARGE    = 0,
    BATTERY_CONDITION_DISCHARGE = 1,
    BATTERY_CONDITION_DIRECTION_COUNT,
} battery_condition_direction_t;

/* Stock values stored in the secondary settings halfword at +0x1A. */
typedef enum
{
    INPUT_SOURCE_DC_OR_UNDETECTED = 0,
    INPUT_SOURCE_USB_PD           = 2,
} input_source_status_t;

/* User-selectable DC settings profiles. Values index the stock option labels. */
typedef enum
{
    DC_INPUT_PROFILE_ADAPTER = 0,
    DC_INPUT_PROFILE_BATTERY = 1,
    DC_INPUT_PROFILE_PSA100  = 2, // SkyRC PSA100 is a dedicated 20V output power supply
} dc_input_profile_t;

/* Unmapped fields retain their stock bytes when a settings record is rewritten. */
typedef union
{
    uint8_t  bytes[PRIMARY_SETTINGS_RECORD_BYTES];
    uint16_t halfwords[PRIMARY_SETTINGS_RECORD_BYTES / sizeof(uint16_t)];
    struct
    {
        battery_task_settings_prefix_t task;
        uint8_t                        unmapped_13;
        uint8_t                        cycle_count;
        uint8_t                        nickel_cycle_first_direction;
        uint8_t                        unmapped_16[2];
        uint8_t                        nickel_setting_18;
        uint8_t                        cycle_delay_minutes;
        uint8_t                        unmapped_1a[2];
        uint16_t                       temperature_cutoff_c;
        uint16_t                       charge_current_by_chemistry_ma[BATTERY_CHEMISTRY_COUNT];
        uint16_t                       discharge_current_by_chemistry_ma[BATTERY_CHEMISTRY_COUNT];
        uint16_t                       task_charge_current_ma;
        uint16_t                       task_discharge_current_ma;
        uint16_t                       task_cell_target_mv;
        uint8_t                        unmapped_40[0x46 - 0x40];
        uint16_t                       dc_output_voltage_mv;
        uint16_t                       saved_dc_current_target_ma;
        /* Nickel charge stores the magnitude of the negative delta peak in mV. */
        uint16_t condition_mv_by_chemistry[BATTERY_CHEMISTRY_COUNT][BATTERY_CONDITION_DIRECTION_COUNT];
        uint8_t  condition_preset_index_by_chemistry[BATTERY_CHEMISTRY_COUNT][BATTERY_CONDITION_DIRECTION_COUNT];
        uint8_t  unmapped_74[2];
        uint8_t  skip_balanced_startup_full_check;
        uint8_t  unmapped_77;
        uint16_t dc_output_current_ma;
        uint16_t requested_dc_output_voltage_mv;
        uint8_t  pd_input_active;
        uint8_t  unmapped_7d;
        uint16_t lithium_storage_voltage_mv[BATTERY_CHEMISTRY_LIHV + 1];
        /* Indexed by Normal, AGM, and Cold Charge. Discharge uses the chemistry pair. */
        uint8_t lead_acid_charge_preset_index[LEAD_ACID_TASK_DISCHARGE];
        uint8_t final_byte;
    } fields;
} primary_settings_record_t;

typedef union
{
    uint8_t  bytes[SECONDARY_SETTINGS_RECORD_BYTES];
    uint16_t halfwords[SECONDARY_SETTINGS_RECORD_BYTES / sizeof(uint16_t)];
    struct
    {
        uint8_t  language_index; /* ui_language_t in the saved record. */
        uint8_t  unmapped_01[3];
        uint32_t input_power_limit_w;
        uint8_t  buzzer_volume;
        uint8_t  capacity_limit_enabled;
        uint8_t  safety_timer_enabled;
        uint8_t  trickle_charge_current_ma;
        uint8_t  holding_voltage_enabled;
        uint8_t  unmapped_0d;
        uint16_t capacity_limit_mah;
        uint16_t safety_timer_minutes;
        uint8_t  unmapped_12[2];
        uint32_t input_cutoff_mv;
        uint8_t  lcd_brightness;
        uint8_t  unmapped_19;
        uint16_t input_source_status; /* input_source_status_t stored as a halfword. */
        uint8_t  repeat_completion_buzzer;
        uint8_t  mirrored_bytes[2];
        uint8_t  unmapped_1f;
        uint8_t  startup_warning_enabled;
        uint8_t  dc_input_profile; /* dc_input_profile_t stored as a byte. */
        uint8_t  unmapped_22[2];
    } fields;
} secondary_settings_record_t;

/* Live RAM records, loaded and saved by the NVM service. */
extern primary_settings_record_t   charger_primary_settings;
extern secondary_settings_record_t charger_secondary_settings;
#define STOCK_PRIMARY_SETTINGS   charger_primary_settings
#define STOCK_SECONDARY_SETTINGS charger_secondary_settings

extern const primary_settings_record_t default_primary_settings;
uint16_t                               discharge_kill_cell_cutoff_mv(battery_chemistry_t chemistry);
void set_discharge_kill_cell_cutoff_mv(battery_chemistry_t chemistry, uint16_t cutoff_mv);
extern const secondary_settings_record_t default_secondary_settings;
extern const uint16_t lithium_storage_presets_mv[BATTERY_CHEMISTRY_LIHV + 1][LITHIUM_STORAGE_PRESET_COUNT];

extern uint8_t settings_save_pending;
extern uint8_t factory_settings_reset_pending;

void load_and_validate_settings(void);
void read_saved_settings_records(primary_settings_record_t* primary, secondary_settings_record_t* secondary);
void service_pending_settings(void);

#endif /* B6NEO_NVM_CONFIG_H */
