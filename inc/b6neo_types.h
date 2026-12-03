#ifndef B6NEO_TYPES_H
#define B6NEO_TYPES_H

/*
 * Application types shared by several modules.
 *
 * Use standard fixed-width types for storage and wire formats, and document units where the type name does
 * not convey them.
 */

#include <stdint.h>

#include "b6neo_consts.h"

/* Stock Battery Type indices at settings offset 0x02. */
typedef enum
{
    BATTERY_CHEMISTRY_LIPO = 0,
    BATTERY_CHEMISTRY_LI_ION = 1,
    BATTERY_CHEMISTRY_LIFE = 2,
    BATTERY_CHEMISTRY_LIHV = 3,
    BATTERY_CHEMISTRY_NIMH = 4,
    BATTERY_CHEMISTRY_NICD = 5,
    BATTERY_CHEMISTRY_LEAD_ACID = 6,
} battery_chemistry_t;

/* Settings offset 0x0B has chemistry-specific values. */
typedef enum
{
    NICKEL_TASK_CHARGE = 0,
    NICKEL_TASK_REPEAK = 1,
    NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE = 2,
    NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE = 3,
    NICKEL_TASK_DISCHARGE = 4,
} nickel_task_mode_t;

/* Byte layout of the identified prefix at stock RAM address 0x20003358. */
typedef struct
{
    uint8_t active_mode;
    uint8_t configured_series_cells;
    uint8_t chemistry;
    uint8_t working_series_cells;
    uint8_t remembered_series_cells[BATTERY_CHEMISTRY_LEAD_ACID + 1];
    uint8_t task_mode;
    uint8_t remembered_task_modes[BATTERY_CHEMISTRY_LEAD_ACID + 1];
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
    uint8_t other_decoded_fields_00[0x1d];
    uint8_t status_reg_10;         /* +0x1d, raw I2C byte 0x10 */
    uint8_t status_reg_11;         /* +0x1e, raw I2C byte 0x11 */
    uint8_t padding_1f;
    uint16_t contract_voltage_mv; /* +0x20, raw I2C byte 0x13 * 100 mV */
    uint16_t contract_current_ma; /* +0x22, raw I2C byte 0x14 * 50 mA */
    uint8_t other_decoded_fields_24[0x13];
} usb_pd_input_status_t;

/* Offsets in the raw status block read from register 0x00. */
enum
{
    USB_PD_STATUS_VOLTAGE_REG = 0x13,
    USB_PD_STATUS_CURRENT_REG = 0x14,
};

#endif /* B6NEO_TYPES_H */
