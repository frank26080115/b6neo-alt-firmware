/* Read the MCU's electronic signature and debug identification register. */

#include "chip_info.h"

#include "stm32f1xx_hal.h"

chip_info_t read_chip_info(void)
{
    const uint32_t idcode = READ_REG(DBGMCU->IDCODE);

    return (chip_info_t){
        .uid_words    = {HAL_GetUIDw0(), HAL_GetUIDw1(), HAL_GetUIDw2()},
        .debug_idcode = idcode,
        .device_id    = (uint16_t)((idcode & DBGMCU_IDCODE_DEV_ID_Msk) >> DBGMCU_IDCODE_DEV_ID_Pos),
        .revision_id  = (uint16_t)((idcode & DBGMCU_IDCODE_REV_ID_Msk) >> DBGMCU_IDCODE_REV_ID_Pos),
    };
}
