#ifndef B6NEO_MIDDLE_ADC_H
#define B6NEO_MIDDLE_ADC_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32f1xx_hal_dma.h"
#include "stm32f1xx_hal_adc.h"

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

/* Active entry in the stock ADC1 scan at 0x200034B8. */
typedef struct
{
    uint8_t  entry_index;
    uint8_t  result_slot;
    uint32_t scaled_result;
    uint8_t  adc_channel;
} adc_scan_progress_t;

enum
{
    ADC1_DMA_WARMUP_SAMPLES        = 4,
    ADC1_DMA_FILTER_SAMPLES        = 32,
    ADC1_DMA_TRANSFER_SAMPLES      = ADC1_DMA_WARMUP_SAMPLES + ADC1_DMA_FILTER_SAMPLES,
    ADC1_SCAN_FIRST_NON_CELL_ENTRY = 12,
    ADC1_SCAN_ENTRY_COUNT          = 20,
    ADC1_RESULT_CELL_3             = 2,
    ADC1_RESULT_INPUT_VOLTAGE      = 6,
    ADC1_RESULT_OUTPUT_VOLTAGE     = 7,
    ADC1_RESULT_AUX_ANALOG         = 8,
    ADC1_RESULT_OUTPUT_CURRENT     = 9,
    ADC1_RESULT_THERMISTOR         = 10,
    ADC1_RESULT_POLARITY_SENSE     = 13,
    ADC1_RESULT_COUNT              = 15,
};

extern ADC_HandleTypeDef   scan_adc;
extern ADC_HandleTypeDef   fast_output_voltage_adc;
extern adc_scan_progress_t adc1_scan_progress;
extern uint32_t            adc1_scaled_results[ADC1_RESULT_COUNT];
extern uint16_t            adc1_dma_samples[ADC1_DMA_TRANSFER_SAMPLES];
/* Raw counts from the first post-warmup conversion at each schedule entry. */
extern volatile uint16_t adc1_latest_scan_samples[ADC1_SCAN_ENTRY_COUNT];

void calibrate_and_start_board_adcs(void);
/* The scan watchdog runs from SysTick, independently of ADC1 DMA. */
bool service_adc_scan_watchdog(void);
bool adc_acquisition_fault_latched(void);
bool adc_scan_is_ready(void);
/* After adc_scan_is_ready(), each direct ADC channel has one bit at its channel index. */
uint32_t adc_get_startup_seed(void);
/* Sort the samples in place and average the middle half. */
uint16_t average_middle_half_adc_samples(uint16_t* samples, uint8_t sample_count);
void     start_next_adc1_sample(void);

#endif /* B6NEO_MIDDLE_ADC_H */
