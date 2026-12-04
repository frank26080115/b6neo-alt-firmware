/*
 * Internal flash access on top of the STM32 HAL.
 *
 * Own bounds and alignment checks, erase-page handling, halfword programming, and operation status.
 * Coordinate partial-page updates with the caller because settings and calibration records may share erase
 * pages. The settings, calibration, and upgrade modules define record formats.
 */

#include "middle/flash_nvm.h"
#include "stm32f1xx_hal.h"

#define STOCK_FLASH_END_ADDRESS 0x08080000u

enum {
  STOCK_FLASH_PAGE_BYTES = 0x800,
  STOCK_FLASH_PAGE_HALFWORDS = STOCK_FLASH_PAGE_BYTES / sizeof(uint16_t),
};

uint8_t flash_write_status; /* Recovered startup value 0 at 0x200001F9. */

/* Stock zero-initialized scratch at 0x20003648 and erase request at 0x20003E48. */
static uint16_t flash_page_scratch[STOCK_FLASH_PAGE_HALFWORDS];
static FLASH_EraseInitTypeDef flash_erase_request;

static char program_flash_halfwords(int flash_address, int source_address, int halfword_count);

/* Stock v2.17 decompilation copied here for porting review.
 * The stock erase path only snapshots half of a 2 KiB page before rewriting it.
 * Keep these routines out of the build until complete-page preservation and
 * range checks are in place. The HAL already supplies the flash primitives.
 */

/* 0x080236EC - Write a count of halfwords, with page erase and rewrite when required. */
/* The erase path copies 0x400 bytes into scratch but programs 0x400 halfwords.
 * Both calibration records are in the same firmware-defined 0x800-byte page.
 * Page preservation therefore depends on stale scratch for untouched bytes
 * in the upper half. This path is documented as observed in Thumb. */
char write_internal_flash_halfwords(int source_address, uint32_t flash_address, uint32_t halfword_count)

{
  uint32_t chunk_halfwords;
  uint32_t halfword_index;
  uint32_t page_number;
  uint32_t page_offset_halfwords;
  uint32_t erase_error_page = 0;

  if (flash_address < FLASH_BASE || flash_address >= STOCK_FLASH_END_ADDRESS) {
    return 1;
  }
  HAL_FLASH_Unlock();
  page_number = (flash_address - FLASH_BASE) / STOCK_FLASH_PAGE_BYTES;
  page_offset_halfwords = (flash_address % STOCK_FLASH_PAGE_BYTES) / sizeof(uint16_t);
  chunk_halfwords = STOCK_FLASH_PAGE_HALFWORDS - page_offset_halfwords;
  if ((int)halfword_count <= (int)chunk_halfwords) {
    chunk_halfwords = halfword_count;
  }
  do {
    uint32_t page_address = FLASH_BASE + page_number * STOCK_FLASH_PAGE_BYTES;
    copy_flash_halfwords(flash_page_scratch, (const uint16_t *)(uintptr_t)page_address, 0x400);
    halfword_index = 0;
    while ((int)halfword_index < (int)chunk_halfwords &&
           flash_page_scratch[page_offset_halfwords + halfword_index] == UINT16_MAX) {
      halfword_index = (halfword_index + 1) & UINT16_MAX;
    }
    if ((int)halfword_index < (int)chunk_halfwords) {
      flash_erase_request.TypeErase = FLASH_TYPEERASE_PAGES;
      flash_erase_request.PageAddress = page_address;
      flash_erase_request.NbPages = 1;
      flash_write_status = HAL_FLASHEx_Erase(&flash_erase_request, &erase_error_page);
      if (flash_write_status != 0) {
        break;
      }
      for (halfword_index = 0; (int)halfword_index < (int)chunk_halfwords;
           halfword_index = (halfword_index + 1) & UINT16_MAX) {
        flash_page_scratch[page_offset_halfwords + halfword_index] =
            ((const uint16_t *)(uintptr_t)source_address)[halfword_index];
      }
      flash_write_status = program_flash_halfwords(
          page_address, (int)(uintptr_t)flash_page_scratch, STOCK_FLASH_PAGE_HALFWORDS);
    }
    else {
      flash_write_status = program_flash_halfwords(flash_address, source_address, chunk_halfwords);
    }
    if (flash_write_status != 0 || halfword_count == chunk_halfwords) {
      break;
    }
    ++page_number;
    page_offset_halfwords = 0;
    source_address += chunk_halfwords * sizeof(uint16_t);
    /* The stock multi-page path advances this byte address by a halfword count. */
    flash_address += chunk_halfwords;
    halfword_count = (halfword_count - chunk_halfwords) & UINT16_MAX;
    chunk_halfwords = halfword_count <= STOCK_FLASH_PAGE_HALFWORDS
                         ? halfword_count
                         : STOCK_FLASH_PAGE_HALFWORDS;
  } while (1);

  HAL_FLASH_Lock();
  return flash_write_status;
}

/* 0x08023814 - Program a sequence of 16-bit values through HAL_FLASH_Program. */
static char program_flash_halfwords(int flash_address, int source_address, int halfword_count)

{
  const uint16_t *source = (const uint16_t *)(uintptr_t)source_address;
  for (uint32_t halfword_index = 0; (int)halfword_index < halfword_count;
       halfword_index = (halfword_index + 1) & UINT16_MAX) {
    flash_write_status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, flash_address,
                                           source[halfword_index]);
    flash_address += sizeof(uint16_t);
    if (flash_write_status != 0) {
      break;
    }
  }
  return flash_write_status;
}

void copy_flash_halfwords(uint16_t *destination, const uint16_t *source, int byte_count)
{
  /* Stock callers can pass an odd byte count, which reads the final whole halfword. */
  const uintptr_t end_address = (uintptr_t)source + byte_count;
  for (; (uintptr_t)source < end_address; ++source, ++destination) {
    *destination = *source;
  }
}
