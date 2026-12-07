#ifndef B6NEO_TYPES_H
#define B6NEO_TYPES_H

/*
 * Application types shared by several modules.
 *
 * Use standard fixed-width types for storage and wire formats,
 * and document units where the type name does
 * not convey them.
 */

#include <stdint.h>

#include "b6neo_consts.h"

/* Stock Battery Type indices at settings offset 0x02. */
typedef enum
{
    BATTERY_CHEMISTRY_LIPO      = 0,
    BATTERY_CHEMISTRY_LI_ION    = 1,
    BATTERY_CHEMISTRY_LIFE      = 2,
    BATTERY_CHEMISTRY_LIHV      = 3,
    BATTERY_CHEMISTRY_NIMH      = 4,
    BATTERY_CHEMISTRY_NICD      = 5,
    BATTERY_CHEMISTRY_LEAD_ACID = 6,
    BATTERY_CHEMISTRY_COUNT,
} battery_chemistry_t;

/* Settings offset 0x0B has chemistry-specific values. */
typedef enum
{
    LITHIUM_TASK_BALANCE_CHARGE  = 0,
    LITHIUM_TASK_CHARGE          = 1,
    LITHIUM_TASK_STORAGE         = 2,
    LITHIUM_TASK_DISCHARGE       = 3,
    LITHIUM_TASK_PARALLEL_CHARGE = 4,
    LITHIUM_TASK_SEQUENCE_6      = 6,
} lithium_task_mode_t;

typedef enum
{
    NICKEL_TASK_CHARGE                      = 0,
    NICKEL_TASK_REPEAK                      = 1,
    NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE = 2,
    NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE = 3,
    NICKEL_TASK_DISCHARGE                   = 4,
} nickel_task_mode_t;

typedef enum
{
    LEAD_ACID_TASK_NORMAL_CHARGE = 0,
    LEAD_ACID_TASK_AGM_CHARGE    = 1,
    LEAD_ACID_TASK_COLD_CHARGE   = 2,
    LEAD_ACID_TASK_DISCHARGE     = 3,
} lead_acid_task_mode_t;

enum
{
    BATTERY_TASK_DISCHARGE_KILL = 7,
};

static inline uint8_t standard_discharge_task_mode(battery_chemistry_t chemistry)
{
    if (chemistry <= BATTERY_CHEMISTRY_LIHV)
    {
        return LITHIUM_TASK_DISCHARGE;
    }
    if (chemistry <= BATTERY_CHEMISTRY_NICD)
    {
        return NICKEL_TASK_DISCHARGE;
    }
    return LEAD_ACID_TASK_DISCHARGE;
}

typedef enum
{
    BATTERY_TASK_INACTIVE = 0,
    BATTERY_TASK_ACTIVE   = 1,
} battery_task_activity_t;

typedef enum
{
    UI_LANGUAGE_ENGLISH = 0,
    UI_LANGUAGE_CHINESE,
    UI_LANGUAGE_JAPANESE,
    UI_LANGUAGE_GERMAN,
    UI_LANGUAGE_FRENCH,
    UI_LANGUAGE_RUSSIAN,
    UI_LANGUAGE_DOGLISH,
    UI_LANGUAGE_COUNT,
} ui_language_t;

/* Byte layout of the identified prefix at stock RAM address 0x20003358. */
typedef struct
{
    uint8_t active_mode; /* battery_task_activity_t in the saved record. */
    uint8_t configured_series_cells;
    uint8_t chemistry; /* battery_chemistry_t in the saved record. */
    uint8_t working_series_cells;
    uint8_t remembered_series_cells[BATTERY_CHEMISTRY_COUNT];
    uint8_t task_mode; /* Mode from the enum for the selected chemistry family. */
    uint8_t remembered_task_modes[BATTERY_CHEMISTRY_COUNT];
} battery_task_settings_prefix_t;

/* Readings beginning at offset 0x08 in the stock charger runtime. */
typedef struct
{
    uint16_t measured_mv[B6NEO_MAX_BALANCE_CELLS];
    uint16_t displayed_mv[B6NEO_MAX_BALANCE_CELLS];
    uint16_t terminal_snapshot_mv[B6NEO_MAX_BALANCE_CELLS];
    uint16_t max_mv;
    uint16_t min_mv;
} battery_cell_readings_t;

/* Decoded USB-PD status from stock RAM at 0x20003F5A. The raw I2C block uses different offsets. */
typedef struct
{
    uint8_t  status_reg_00;
    uint8_t  reserved_01;
    uint16_t scaled_reg_01; /* +0x02. The register is multiplied by 50. */
    uint16_t scaled_reg_02;
    uint16_t scaled_reg_03;
    uint16_t scaled_reg_04;
    uint16_t scaled_reg_05;
    uint16_t scaled_reg_06; /* +0x0C. The register is multiplied by 100. */
    uint16_t scaled_reg_07;
    uint16_t scaled_reg_08; /* +0x10. The register is multiplied by 50. */
    uint16_t scaled_reg_09; /* +0x12. The register is multiplied by 100. */
    uint16_t scaled_reg_0a;
    uint16_t scaled_reg_0b; /* +0x16. The register is multiplied by 50. */
    uint16_t scaled_reg_0c; /* +0x18. The register is multiplied by 100. */
    uint8_t  status_reg_0d;
    uint8_t  reserved_1b;
    uint8_t  status_reg_0f;
    uint8_t  status_reg_10; /* +0x1d, raw I2C byte 0x10 */
    uint8_t  status_reg_11; /* +0x1e, raw I2C byte 0x11 */
    uint8_t  reserved_1f;
    uint16_t contract_voltage_mv; /* +0x20, raw I2C byte 0x13 * 100 mV */
    uint16_t contract_current_ma; /* +0x22, raw I2C byte 0x14 * 50 mA */
    uint16_t scaled_reg_15;       /* +0x24. The register is multiplied by 100. */
    uint16_t scaled_reg_16;
    uint16_t scaled_reg_17; /* +0x28. The register is multiplied by 50. */
    uint16_t scaled_reg_18; /* +0x2A. The register is multiplied by 100. */
    uint16_t scaled_reg_19; /* +0x2C. The register is multiplied by 50. */
    uint16_t scaled_reg_1a;
    uint8_t  status_reg_1b;
    uint8_t  reserved_31;
    uint16_t packed_regs_1c_1d; /* The stock decoder ORs register 0x1C with 0x1D shifted left by 2. */
    uint8_t  status_reg_1e;
    uint8_t  status_reg_1f;
    uint8_t  control_reg_20;
} usb_pd_input_status_t;

/* Offsets in the raw status block read from register 0x00. */
enum
{
    USB_PD_STATUS_VOLTAGE_REG = 0x13,
    USB_PD_STATUS_CURRENT_REG = 0x14,
};

#endif /* B6NEO_TYPES_H */
