#ifndef B6NEO_TYPES_H
#define B6NEO_TYPES_H

/*
 * Application types shared by several modules.
 *
 * Use standard fixed-width types for storage and wire formats, and document units where the type name does
 * not convey them.
 */

#include <stdint.h>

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
