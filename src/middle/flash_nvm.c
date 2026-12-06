/*
 * Internal flash access on top of the STM32 HAL.
 *
 * Own bounds and alignment checks, erase-page handling, halfword programming, and operation status. Coordinate
 * partial-page updates with the caller because settings and calibration records may share erase pages. The settings,
 * calibration, and upgrade modules define
 *
 * record
 *
 * formats.
 */

#include "middle/flash_nvm.h"

#include <string.h>

#include "charge_mgnt.h"
#include "init.h"
#include "middle/adc.h"
#include "middle/board_outputs.h"
#include "middle/pwm.h"
#include "stm32f1xx_hal.h"

#define PERSISTENT_FLASH_START_ADDRESS 0x0807E800u
#define PERSISTENT_FLASH_END_ADDRESS   0x08080000u

enum
{
    STOCK_FLASH_PAGE_BYTES     = 0x800,
    STOCK_FLASH_PAGE_HALFWORDS = STOCK_FLASH_PAGE_BYTES / sizeof(uint16_t),
};

uint8_t flash_write_status; /* Recovered startup value 0 at 0x200001F9. */

static uint16_t      flash_page_scratch[STOCK_FLASH_PAGE_HALFWORDS];
static volatile bool flash_write_in_progress;
#if B6NEO_DEBUG
static bool flash_frozen;
#endif

static HAL_StatusTypeDef
program_flash_halfwords(uint32_t flash_address, const uint16_t* source, uint32_t halfword_count);
static bool begin_flash_write(bool* pwm_was_enabled);
static void end_flash_write(bool pwm_was_enabled);

/* Snapshot the whole page before erasing so other records and reserved bytes survive. */
HAL_StatusTypeDef
write_internal_flash_halfwords(const uint16_t* source, uint32_t flash_address, uint32_t halfword_count)
{
    if (source == NULL || (uintptr_t)source % sizeof(uint16_t) != 0 || flash_address % sizeof(uint16_t) != 0 ||
        flash_address < PERSISTENT_FLASH_START_ADDRESS || flash_address >= PERSISTENT_FLASH_END_ADDRESS)
    {
        return HAL_ERROR;
    }

    const uint32_t page_byte_offset = flash_address % STOCK_FLASH_PAGE_BYTES;
    if (halfword_count == 0 || halfword_count > (STOCK_FLASH_PAGE_BYTES - page_byte_offset) / sizeof(uint16_t))
    {
        return HAL_ERROR;
    }

#if B6NEO_DEBUG
    if (internal_flash_is_frozen())
    {
        return HAL_OK;
    }
#endif

    const uint16_t* destination = (const uint16_t*)(uintptr_t)flash_address;
    const size_t    byte_count  = halfword_count * sizeof(uint16_t);
    if (memcmp(destination, source, byte_count) == 0)
    {
        return HAL_OK;
    }

    uint32_t erased_halfwords = 0;
    while (erased_halfwords < halfword_count && destination[erased_halfwords] == UINT16_MAX)
    {
        ++erased_halfwords;
    }

    bool pwm_was_enabled;
    if (!begin_flash_write(&pwm_was_enabled))
    {
        return HAL_BUSY;
    }

    HAL_StatusTypeDef status = HAL_FLASH_Unlock();
    if (status != HAL_OK)
    {
        end_flash_write(pwm_was_enabled);
        return status;
    }

    if (erased_halfwords == halfword_count)
    {
        status = program_flash_halfwords(flash_address, source, halfword_count);
    }
    else
    {
        const uint32_t page_address = flash_address - page_byte_offset;
        copy_flash_halfwords(flash_page_scratch, (const uint16_t*)(uintptr_t)page_address, sizeof(flash_page_scratch));
        memcpy(&flash_page_scratch[page_byte_offset / sizeof(uint16_t)], source, byte_count);

        FLASH_EraseInitTypeDef erase = {
            .TypeErase   = FLASH_TYPEERASE_PAGES,
            .PageAddress = page_address,
            .NbPages     = 1,
        };
        uint32_t erase_error_page;
        status = HAL_FLASHEx_Erase(&erase, &erase_error_page);
        if (status == HAL_OK)
        {
            status = program_flash_halfwords(page_address, flash_page_scratch, STOCK_FLASH_PAGE_HALFWORDS);
        }
    }

    const HAL_StatusTypeDef lock_status = HAL_FLASH_Lock();
    end_flash_write(pwm_was_enabled);
    return status == HAL_OK ? lock_status : status;
}

bool internal_flash_write_in_progress(void)
{
    return flash_write_in_progress;
}

/* 0x08023814 - Program a sequence of 16-bit values through HAL_FLASH_Program. */
static HAL_StatusTypeDef
program_flash_halfwords(uint32_t flash_address, const uint16_t* source, uint32_t halfword_count)
{
    for (uint32_t halfword_index = 0; halfword_index < halfword_count; ++halfword_index)
    {
        if (source[halfword_index] != UINT16_MAX)
        {
            const HAL_StatusTypeDef status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD,
                                                               flash_address + halfword_index * sizeof(uint16_t),
                                                               source[halfword_index]);
            if (status != HAL_OK)
            {
                return status;
            }
        }
    }
    return HAL_OK;
}

void copy_flash_halfwords(uint16_t* destination, const uint16_t* source, int byte_count)
{
    /* Stock callers can pass an odd byte count, which reads the final whole halfword. */
    const uintptr_t end_address = (uintptr_t)source + byte_count;
    for (; (uintptr_t)source < end_address; ++source, ++destination)
    {
        *destination = *source;
    }
}

static bool begin_flash_write(bool* pwm_was_enabled)
{
    /* Flash erase/program stalls flash-resident protection handlers. Keep every output off until flash is locked. */
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    const bool can_write = !flash_write_in_progress && charger_outputs_are_idle();
    if (can_write)
    {
        flash_write_in_progress = true;
        set_balance_discharge_mask(0);
        *pwm_was_enabled = output_pwm_timer.Instance != NULL && (output_pwm_timer.Instance->BDTR & TIM_BDTR_MOE) != 0;
        if (*pwm_was_enabled)
        {
            __HAL_TIM_MOE_DISABLE_UNCONDITIONALLY(&output_pwm_timer);
        }
    }
    __set_PRIMASK(interrupt_mask);
    return can_write;
}

static void end_flash_write(bool pwm_was_enabled)
{
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    if (pwm_was_enabled && !board_outputs_are_simulated() && !adc_acquisition_fault_latched() &&
        !charger_fault_is_active() && charger_outputs_are_idle())
    {
        /* Restore the pre-write timer state at zero duty. PB5 stays off. */
        __HAL_TIM_MOE_ENABLE(&output_pwm_timer);
    }
    flash_write_in_progress = false;
    __set_PRIMASK(interrupt_mask);
}

// -----------------------------------------------------------------------------
// Debug Flash Freeze
// -----------------------------------------------------------------------------

#if B6NEO_DEBUG
void freeze_internal_flash(void)
{
    flash_frozen = true;
}

bool internal_flash_is_frozen(void)
{
    return flash_frozen;
}
#endif
