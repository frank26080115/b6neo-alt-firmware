#ifndef B6NEO_MIDDLE_ADC_H
#define B6NEO_MIDDLE_ADC_H

#include <stdint.h>

/*
 * Board ADC setup and raw sample acquisition interfaces.
 */

/* Eight-byte stock ADC scan table entry at 0x0804065C. */
typedef struct
{
    uint8_t mux_select;
    uint8_t reserved_01[3];
    uint8_t adc_channel;
    uint8_t result_slot;
    uint8_t reserved_06[2];
} adc_scan_entry_t;

#endif /* B6NEO_MIDDLE_ADC_H */
