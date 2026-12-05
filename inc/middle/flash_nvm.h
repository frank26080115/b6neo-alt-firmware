#ifndef B6NEO_MIDDLE_FLASH_NVM_H
#define B6NEO_MIDDLE_FLASH_NVM_H

#include <stdint.h>

#include "stm32f1xx_hal_def.h"

/*
 * Addressed flash read, erase, and program interfaces.
 */

/* Status byte shared by the stock flash, calibration, settings, and upgrade paths. */
extern uint8_t flash_write_status;

void copy_flash_halfwords(uint16_t* destination, const uint16_t* source, int byte_count);
/* Write within one persistent-data page, preserving halfwords outside the requested range. */
HAL_StatusTypeDef
write_internal_flash_halfwords(const uint16_t* source, uint32_t flash_address, uint32_t halfword_count);

#endif /* B6NEO_MIDDLE_FLASH_NVM_H */
