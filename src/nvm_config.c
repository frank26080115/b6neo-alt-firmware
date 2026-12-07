/* Persistent user settings. Own settings defaults, record decoding and validation, version handling, and save timing.
 * Coordinate recovery from interrupted writes through middle/flash_nvm.c. Preserve the primary and secondary records
 * together when working with their shared erase page. See docs/flash-memory-map.md. */

#include "nvm_config.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "calibration.h"
#include "charge_mgnt.h"
#include "middle/flash_nvm.h"
#include "middle/lcd.h"

#define STOCK_PRIMARY_SETTINGS_FLASH_ADDRESS   0x0807F000u
#define STOCK_SECONDARY_SETTINGS_FLASH_ADDRESS 0x0807F200u

enum
{
    PRIMARY_SETTINGS_COMPARED_BYTES   = PRIMARY_SETTINGS_RECORD_BYTES - 1,
    SECONDARY_SETTINGS_COMPARED_BYTES = SECONDARY_SETTINGS_RECORD_BYTES - 1,
};

_Static_assert(sizeof(primary_settings_record_t) == PRIMARY_SETTINGS_RECORD_BYTES, "Stock primary settings size");
_Static_assert(offsetof(primary_settings_record_t, fields.condition_mv_by_chemistry) == 0x4A,
               "Stock condition value offset");
_Static_assert(offsetof(primary_settings_record_t, fields.condition_preset_index_by_chemistry) == 0x66,
               "Stock condition preset index offset");
_Static_assert(offsetof(primary_settings_record_t, fields.lithium_storage_voltage_mv) == 0x7E, "Stock preset offset");
_Static_assert(offsetof(primary_settings_record_t, fields.lead_acid_charge_preset_index) == 0x86,
               "Stock lead-acid preset index offset");
_Static_assert(sizeof(secondary_settings_record_t) == SECONDARY_SETTINGS_RECORD_BYTES, "Stock secondary settings size");
_Static_assert(offsetof(primary_settings_record_t, fields.cycle_count) == 0x14, "Stock cycle count offset");
_Static_assert(offsetof(primary_settings_record_t, fields.nickel_cycle_first_direction) == 0x15,
               "Stock nickel cycle direction offset");
_Static_assert(offsetof(primary_settings_record_t, fields.nickel_setting_18) == 0x18, "Stock nickel setting offset");
_Static_assert(offsetof(primary_settings_record_t, fields.skip_balanced_startup_full_check) == 0x76,
               "Stock startup check setting offset");
_Static_assert(offsetof(primary_settings_record_t, fields.cycle_delay_minutes) == 0x19, "Stock cycle delay offset");
_Static_assert(offsetof(primary_settings_record_t, fields.temperature_cutoff_c) == 0x1C,
               "Stock temperature cutoff offset");
_Static_assert(offsetof(primary_settings_record_t, fields.charge_current_by_chemistry_ma) == 0x1E,
               "Stock charge presets offset");
_Static_assert(offsetof(primary_settings_record_t, fields.discharge_current_by_chemistry_ma) == 0x2C,
               "Stock discharge presets offset");
_Static_assert(offsetof(primary_settings_record_t, fields.task_discharge_current_ma) == 0x3C,
               "Stock discharge current offset");
_Static_assert(offsetof(primary_settings_record_t, fields.dc_output_voltage_mv) == 0x46,
               "Stock DC output voltage offset");
_Static_assert(offsetof(primary_settings_record_t, fields.requested_dc_output_voltage_mv) == 0x7A,
               "Stock DC voltage request offset");
_Static_assert(offsetof(secondary_settings_record_t, fields.capacity_limit_mah) == 0x0E, "Stock capacity limit offset");
_Static_assert(offsetof(secondary_settings_record_t, fields.safety_timer_minutes) == 0x10, "Stock safety timer offset");
_Static_assert(offsetof(secondary_settings_record_t, fields.input_cutoff_mv) == 0x14, "Stock input cutoff offset");
_Static_assert(offsetof(secondary_settings_record_t, fields.input_source_status) == 0x1A, "Stock source status offset");
_Static_assert(offsetof(secondary_settings_record_t, fields.dc_input_profile) == 0x21, "Stock DC profile offset");
_Static_assert(offsetof(secondary_settings_record_t, fields.mirrored_bytes) == 0x1D, "Stock mirror offset");

uint8_t settings_save_pending          = 0;
uint8_t factory_settings_reset_pending = 0;

primary_settings_record_t   charger_primary_settings;   /* Stock 0x20003358. */
secondary_settings_record_t charger_secondary_settings; /* Stock 0x200035E4. */

/* Stock defaults at 0x08040854. Original bytes in flash: 0x00, 0x04, 0x00, 0x04, 0x04, 0x04, 0x04, 0x04, 0x06, 0x06,
 * 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x00, 0x03, 0x00, 0x05, 0x0A,
 *
 * 0xB8, 0x0B, 0x32, 0x00, 0xB8, 0x0B, 0xB8, 0x0B, 0xB8, 0x0B, 0xB8, 0x0B, 0xB8, 0x0B, 0xB8, 0x0B, 0xB8, 0x0B, 0xD0,
 * 0x07, 0xD0, 0x07, 0xD0, 0x07, 0xD0, 0x07, 0xD0, 0x07, 0xD0, 0x07, 0xD0, 0x07, 0xB8, 0x0B, 0xD0, 0x07, 0x68, 0x10,
 * 0x80, 0x0C, 0x5E, 0x10, 0x80, 0x0C, 0xE0, 0x2E, 0x88, 0x13, 0x68, 0x10, 0xE4, 0x0C, 0x04, 0x10, 0x80, 0x0C, 0x42,
 * 0x0E, 0x54, 0x0B, 0xFE, 0x10, 0x48, 0x0D, 0x06, 0x00, 0x84, 0x03, 0x06, 0x00,
 *
 * 0x84, 0x03, 0x60, 0x09, 0x6C, 0x07, 0x05, 0x03, 0x05, 0x03, 0x07, 0x03, 0x0A, 0x03, 0x03, 0x03, 0x03, 0x03, 0x0A,
 * 0x01, 0x00, 0x00, 0x00, 0x00, 0xE8, 0x03, 0x88, 0x13, 0x00, 0x00, 0x0A, 0x0F, 0xD8, 0x0E, 0xE4, 0x0C, 0x3C, 0x0F,
 * 0x0A, 0x0F, 0x0F, 0x00, */
const primary_settings_record_t default_primary_settings = {
    .fields =
        {
            .task =
                {
                    .active_mode             = BATTERY_TASK_INACTIVE,
                    .configured_series_cells = 4,
                    .chemistry               = BATTERY_CHEMISTRY_LIPO,
                    .working_series_cells    = 4,
                    .remembered_series_cells =
                        {
                            [BATTERY_CHEMISTRY_LIPO]      = 4,
                            [BATTERY_CHEMISTRY_LI_ION]    = 4,
                            [BATTERY_CHEMISTRY_LIFE]      = 4,
                            [BATTERY_CHEMISTRY_LIHV]      = 4,
                            [BATTERY_CHEMISTRY_NIMH]      = 6,
                            [BATTERY_CHEMISTRY_NICD]      = 6,
                            [BATTERY_CHEMISTRY_LEAD_ACID] = 6,
                        },
                    .task_mode = LITHIUM_TASK_BALANCE_CHARGE,
                    .remembered_task_modes =
                        {
                            [BATTERY_CHEMISTRY_LEAD_ACID] = LEAD_ACID_TASK_AGM_CHARGE,
                        },
                },
            .unmapped_13                       = 1,
            .cycle_count                       = 1,
            .nickel_cycle_first_direction      = BATTERY_CONDITION_CHARGE,
            .unmapped_16                       = {3, 0},
            .nickel_setting_18                 = 5,
            .cycle_delay_minutes               = 10,
            .unmapped_1a                       = {0xB8, 0x0B},
            .temperature_cutoff_c              = 50,
            .charge_current_by_chemistry_ma    = {3000, 3000, 3000, 3000, 3000, 3000, 3000},
            .discharge_current_by_chemistry_ma = {2000, 2000, 2000, 2000, 2000, 2000, 2000},
            .task_charge_current_ma            = 3000,
            .task_discharge_current_ma         = 2000,
            .task_cell_target_mv               = 4200,
            .unmapped_40                       = {0x80, 0x0C, 0x5E, 0x10, 0x80, 0x0C},
            .dc_output_voltage_mv              = 12000,
            .saved_dc_current_target_ma        = 5000,
            .condition_mv_by_chemistry =
                {
                    [BATTERY_CHEMISTRY_LIPO]      = {4200, 3300},
                    [BATTERY_CHEMISTRY_LI_ION]    = {4100, 3200},
                    [BATTERY_CHEMISTRY_LIFE]      = {3650, 2900},
                    [BATTERY_CHEMISTRY_LIHV]      = {4350, 3400},
                    [BATTERY_CHEMISTRY_NIMH]      = {6, 900},
                    [BATTERY_CHEMISTRY_NICD]      = {6, 900},
                    [BATTERY_CHEMISTRY_LEAD_ACID] = {2400, 1900},
                },
            .condition_preset_index_by_chemistry =
                {
                    [BATTERY_CHEMISTRY_LIPO]      = {5, 3},
                    [BATTERY_CHEMISTRY_LI_ION]    = {5, 3},
                    [BATTERY_CHEMISTRY_LIFE]      = {7, 3},
                    [BATTERY_CHEMISTRY_LIHV]      = {10, 3},
                    [BATTERY_CHEMISTRY_NIMH]      = {3, 3},
                    [BATTERY_CHEMISTRY_NICD]      = {3, 3},
                    [BATTERY_CHEMISTRY_LEAD_ACID] = {10, 1},
                },
            .dc_output_current_ma           = 1000,
            .requested_dc_output_voltage_mv = 5000,
            .lithium_storage_voltage_mv =
                {
                    [BATTERY_CHEMISTRY_LIPO]   = 3850,
                    [BATTERY_CHEMISTRY_LI_ION] = 3800,
                    [BATTERY_CHEMISTRY_LIFE]   = 3300,
                    [BATTERY_CHEMISTRY_LIHV]   = 3900,
                },
            .lead_acid_charge_preset_index =
                {
                    [LEAD_ACID_TASK_NORMAL_CHARGE] = 10,
                    [LEAD_ACID_TASK_AGM_CHARGE]    = 15,
                    [LEAD_ACID_TASK_COLD_CHARGE]   = 15,
                },
        },
};

/* Stock defaults at 0x080408E0. Original bytes in flash: 0x00, 0x00, 0x00, 0x00, 0xC8, 0x00, 0x00, 0x00, 0x01, 0x01,
 * 0x01, 0x00, 0x00, 0x00, 0xE0, 0x2E, 0xF0, 0x00, 0x00, 0x00, 0xF8, 0x2A, 0x00, 0x00, 0x00, 0x00,
 *
 * 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, */
const secondary_settings_record_t default_secondary_settings = {
    .fields =
        {
            .language_index            = UI_LANGUAGE_ENGLISH,
            .input_power_limit_w       = 200,
            .buzzer_volume             = 1,
            .capacity_limit_enabled    = 1,
            .safety_timer_enabled      = 1,
            .trickle_charge_current_ma = 0,
            .holding_voltage_enabled   = 0,
            .capacity_limit_mah        = 12000,
            .safety_timer_minutes      = 240,
            .input_cutoff_mv           = 11000,
            .lcd_brightness            = 0,
            .input_source_status       = INPUT_SOURCE_DC_OR_UNDETECTED,
            .repeat_completion_buzzer  = 0,
            .startup_warning_enabled   = 1,
            .dc_input_profile          = DC_INPUT_PROFILE_ADAPTER,
        },
};

/* Stock 0x08058458. Entries beyond the last LiHV roller option are zero. */
const uint16_t lithium_storage_presets_mv[BATTERY_CHEMISTRY_LIHV + 1][LITHIUM_STORAGE_PRESET_COUNT] = {
    [BATTERY_CHEMISTRY_LIPO] =
        {3750, 3760, 3770, 3780, 3790, 3800, 3810, 3820, 3830, 3840, 3850, 3860, 3870, 3880, 3890, 3900},
    [BATTERY_CHEMISTRY_LI_ION] =
        {3700, 3710, 3720, 3730, 3740, 3750, 3760, 3770, 3780, 3790, 3800, 3810, 3820, 3830, 3840, 3850},
    [BATTERY_CHEMISTRY_LIFE] =
        {3250, 3260, 3270, 3280, 3290, 3300, 3310, 3320, 3330, 3340, 3350, 3360, 3370, 3380, 3390, 3400},
    [BATTERY_CHEMISTRY_LIHV] = {3850, 3860, 3870, 3880, 3890, 3900, 3910, 3920, 3930, 3940, 3950},
};

/* The stock read/write path mirrors secondary bytes +0x1D and +0x1E here. */
static uint8_t mirrored_secondary_settings_bytes[2]; /* 0x200001FA */

/* Stock zero-initialized flash comparison buffers at 0x20003E58 and 0x20003EE4. */
static primary_settings_record_t primary_settings_to_write;
/* Zero means use the ordinary factory cutoff. Other entries store the requested millivolts plus one. */
static uint16_t                    discharge_kill_cutoff_overrides[BATTERY_CHEMISTRY_COUNT];
static secondary_settings_record_t secondary_flash_comparison;

static char write_settings_records(void);
static void restore_pending_factory_settings(void);
static void remove_discharge_kill_from_saved_settings(primary_settings_record_t* primary);
static bool secondary_settings_match_flash(void);

/* The settings records share an erase page. Factory reset also restores the active calibration.
 * Loading settings
 * leaves the identity page untouched. */

void read_saved_settings_records(primary_settings_record_t* primary, secondary_settings_record_t* secondary)
{
    copy_flash_halfwords(primary->halfwords,
                         (const uint16_t*)(uintptr_t)STOCK_PRIMARY_SETTINGS_FLASH_ADDRESS,
                         sizeof(primary->bytes));
    copy_flash_halfwords(secondary->halfwords,
                         (const uint16_t*)(uintptr_t)STOCK_SECONDARY_SETTINGS_FLASH_ADDRESS,
                         sizeof(secondary->bytes));
}

void load_and_validate_settings(void)
{
    primary_settings_record_t*   primary          = &STOCK_PRIMARY_SETTINGS;
    secondary_settings_record_t* secondary        = &STOCK_SECONDARY_SETTINGS;
    bool                         settings_invalid = false;

    read_saved_settings_records(primary, secondary);
    memcpy(mirrored_secondary_settings_bytes,
           secondary->fields.mirrored_bytes,
           sizeof(mirrored_secondary_settings_bytes));

    if (primary->fields.task.chemistry >= BATTERY_CHEMISTRY_COUNT || primary->fields.task.working_series_cells == 0 ||
        primary->fields.task.working_series_cells > 20 || primary->fields.task_charge_current_ma < 100 ||
        primary->fields.lead_acid_charge_preset_index[LEAD_ACID_TASK_NORMAL_CHARGE] > 45 ||
        primary->fields.lead_acid_charge_preset_index[LEAD_ACID_TASK_AGM_CHARGE] > 45 ||
        primary->fields.lead_acid_charge_preset_index[LEAD_ACID_TASK_COLD_CHARGE] > 45)
    {
        settings_invalid = true;
    }
    for (unsigned chemistry = BATTERY_CHEMISTRY_LIPO; chemistry <= BATTERY_CHEMISTRY_LIHV; ++chemistry)
    {
        uint16_t voltage_mv  = primary->fields.lithium_storage_voltage_mv[chemistry];
        unsigned last_preset = chemistry == BATTERY_CHEMISTRY_LIHV ? 10 : LITHIUM_STORAGE_PRESET_COUNT - 1;
        if (voltage_mv < lithium_storage_presets_mv[chemistry][0] ||
            voltage_mv > lithium_storage_presets_mv[chemistry][last_preset])
        {
            settings_invalid = true;
        }
    }
    if (settings_invalid)
    {
        memcpy(primary->bytes, default_primary_settings.bytes, sizeof(primary->bytes));
    }
    remove_discharge_kill_from_saved_settings(primary);

    if (secondary->fields.input_cutoff_mv < 4000 || secondary->fields.input_cutoff_mv > 24000 ||
        secondary->fields.input_power_limit_w < 20 || secondary->fields.input_power_limit_w > 200)
    {
        memcpy(secondary->bytes, default_secondary_settings.bytes, sizeof(secondary->bytes));
    }
    if (secondary->fields.language_index >= UI_LANGUAGE_COUNT)
    {
        secondary->fields.language_index = default_secondary_settings.fields.language_index;
    }
    if (mirrored_secondary_settings_bytes[1] > 0x80)
    {
        mirrored_secondary_settings_bytes[1] = 0;
    }
    primary->fields.task.active_mode = BATTERY_TASK_INACTIVE;
}

void service_pending_settings(void)
{
    if ((!settings_save_pending && !factory_settings_reset_pending) || !charger_outputs_are_idle())
    {
        return;
    }
    restore_pending_factory_settings();
    if (settings_save_pending && write_settings_records() == 0)
    {
        settings_save_pending = 0;
    }
}

static void restore_pending_factory_settings(void)
{
    if (factory_settings_reset_pending)
    {
        primary_settings_record_t*   primary   = &STOCK_PRIMARY_SETTINGS;
        secondary_settings_record_t* secondary = &STOCK_SECONDARY_SETTINGS;
        memcpy(primary->bytes, default_primary_settings.bytes, sizeof(primary->bytes));
        memcpy(secondary->bytes, default_secondary_settings.bytes, sizeof(secondary->bytes));
        memset(discharge_kill_cutoff_overrides, 0, sizeof(discharge_kill_cutoff_overrides));

        if (write_settings_records() == 0)
        {
            factory_settings_reset_pending = 0;
            load_factory_calibration_table(ADC_CALIBRATION_COEFFICIENT_COUNT);
            write_active_calibration_record();
            if (flash_write_status != 0)
            {
                factory_settings_reset_pending = 1;
            }
        }

        lcd_apply_saved_backlight_brightness();
        primary->fields.dc_output_current_ma   = primary->fields.saved_dc_current_target_ma;
        primary->fields.task_charge_current_ma = primary->fields.saved_dc_current_target_ma;
        settings_save_pending                  = 1;
    }
}

static char write_settings_records(void)
{
    flash_write_status        = 0;
    primary_settings_to_write = STOCK_PRIMARY_SETTINGS;
    remove_discharge_kill_from_saved_settings(&primary_settings_to_write);
    const bool primary_matches   = memcmp((const void*)(uintptr_t)STOCK_PRIMARY_SETTINGS_FLASH_ADDRESS,
                                          primary_settings_to_write.bytes,
                                          PRIMARY_SETTINGS_COMPARED_BYTES) == 0;
    const bool secondary_matches = secondary_settings_match_flash();

    /* Stock tests for a changed record before writing the mirrored bytes back. */
    memcpy(STOCK_SECONDARY_SETTINGS.fields.mirrored_bytes,
           mirrored_secondary_settings_bytes,
           sizeof(mirrored_secondary_settings_bytes));

    if (!primary_matches)
    {
        flash_write_status = write_internal_flash_halfwords(primary_settings_to_write.halfwords,
                                                            STOCK_PRIMARY_SETTINGS_FLASH_ADDRESS,
                                                            PRIMARY_SETTINGS_RECORD_BYTES / sizeof(uint16_t));
        if (flash_write_status != 0)
        {
            return flash_write_status;
        }
    }
    if (!secondary_matches)
    {
        flash_write_status = write_internal_flash_halfwords(STOCK_SECONDARY_SETTINGS.halfwords,
                                                            STOCK_SECONDARY_SETTINGS_FLASH_ADDRESS,
                                                            SECONDARY_SETTINGS_RECORD_BYTES / sizeof(uint16_t));
    }
    return flash_write_status;
}

static void remove_discharge_kill_from_saved_settings(primary_settings_record_t* primary)
{
    /* DisChg/Kill requires deliberate selection after reboot. Keep stock settings compatible. */
    battery_task_settings_prefix_t* task = &primary->fields.task;
    for (unsigned chemistry = 0; chemistry < BATTERY_CHEMISTRY_COUNT; ++chemistry)
    {
        if (task->remembered_task_modes[chemistry] == BATTERY_TASK_DISCHARGE_KILL)
        {
            task->remembered_task_modes[chemistry] = standard_discharge_task_mode((battery_chemistry_t)chemistry);
        }
    }
    if (task->task_mode == BATTERY_TASK_DISCHARGE_KILL && task->chemistry < BATTERY_CHEMISTRY_COUNT)
    {
        task->task_mode = standard_discharge_task_mode(task->chemistry);
        primary->fields.task_cell_target_mv =
            primary->fields.condition_mv_by_chemistry[task->chemistry][BATTERY_CONDITION_DISCHARGE];
    }
}

uint16_t discharge_kill_cell_cutoff_mv(battery_chemistry_t chemistry)
{
    if ((unsigned)chemistry >= BATTERY_CHEMISTRY_COUNT)
    {
        return DISCHARGE_KILL_MAX_CELL_MV;
    }
    const uint16_t override = discharge_kill_cutoff_overrides[chemistry];
    return override != 0
               ? override - 1
               : default_primary_settings.fields.condition_mv_by_chemistry[chemistry][BATTERY_CONDITION_DISCHARGE];
}

void set_discharge_kill_cell_cutoff_mv(battery_chemistry_t chemistry, uint16_t cutoff_mv)
{
    if ((unsigned)chemistry < BATTERY_CHEMISTRY_COUNT && cutoff_mv <= DISCHARGE_KILL_MAX_CELL_MV)
    {
        discharge_kill_cutoff_overrides[chemistry] = cutoff_mv + 1;
    }
}

static bool secondary_settings_match_flash(void)
{
    copy_flash_halfwords(secondary_flash_comparison.halfwords,
                         (const uint16_t*)(uintptr_t)STOCK_SECONDARY_SETTINGS_FLASH_ADDRESS,
                         SECONDARY_SETTINGS_COMPARED_BYTES);
    return memcmp(secondary_flash_comparison.bytes,
                  STOCK_SECONDARY_SETTINGS.bytes,
                  SECONDARY_SETTINGS_COMPARED_BYTES) == 0;
}
