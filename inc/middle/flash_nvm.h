#ifndef B6NEO_MIDDLE_FLASH_NVM_H
#define B6NEO_MIDDLE_FLASH_NVM_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32f1xx_hal_def.h"

/*
 * Addressed flash read, erase, and program interfaces.
 */

/* Status byte shared by the stock flash, calibration, settings, and upgrade paths. */
extern uint8_t flash_write_status;

enum
{
    INTERNAL_FLASH_PAGE_BYTES = 2048,
};

typedef struct
{
    uint16_t    offset;
    uint16_t    size;
    const void* data;
} flash_page_patch_t;

/* Apply byte patches to the source page. Sorted 32-bit commit words are programmed after payload readback. */
HAL_StatusTypeDef replace_internal_flash_page(uint32_t                  destination,
                                              uint32_t                  source,
                                              const flash_page_patch_t* patches,
                                              unsigned                  patch_count,
                                              const uint16_t*           commit_offsets,
                                              unsigned                  commit_count);

void copy_flash_halfwords(uint16_t* destination, const uint16_t* source, int byte_count);
bool internal_flash_write_in_progress(void);

#if B6NEO_DEBUG
void freeze_internal_flash(void);
bool internal_flash_is_frozen(void);
#endif
/* Write within one persistent-data page, preserving halfwords outside the requested range. */
HAL_StatusTypeDef
write_internal_flash_halfwords(const uint16_t* source, uint32_t flash_address, uint32_t halfword_count);

#endif /* B6NEO_MIDDLE_FLASH_NVM_H */
