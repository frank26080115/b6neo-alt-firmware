#ifndef B6NEO_CHIP_INFO_H
#define B6NEO_CHIP_INFO_H

#include <stdint.h>

typedef struct
{
    uint32_t uid_words[3]; /* Word 0 is at the lowest address. */
    uint32_t debug_idcode; /* Raw DBGMCU_IDCODE. Some chips return zero outside debug mode. */
    uint16_t device_id;
    uint16_t revision_id;
} chip_info_t;

chip_info_t read_chip_info(void);

#endif /* B6NEO_CHIP_INFO_H */
