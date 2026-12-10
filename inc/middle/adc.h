#ifndef B6NEO_MIDDLE_ADC_H
#define B6NEO_MIDDLE_ADC_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32f1xx_hal_dma.h"
#include "stm32f1xx_hal_adc.h"

/*
 * Board ADC setup and raw sample acquisition interfaces.
 */

/* Current ADC1 scan position, shared with the charger scan policy. */
typedef struct
{
    uint8_t entry_index;
    uint8_t result_slot;
    uint8_t adc_channel;
} adc_scan_progress_t;

enum
{
    ADC1_SCAN_FIRST_NON_CELL_ENTRY = 12,
    ADC1_SCAN_ENTRY_COUNT          = 20,
};

/* Decoded result slots shared by the ADC scan, charger, and calibration. */
typedef enum
{
    ADC1_RESULT_CELL_1         = 0,
    ADC1_RESULT_CELL_2         = 1,
    ADC1_RESULT_CELL_3         = 2,
    ADC1_RESULT_CELL_4         = 3,
    ADC1_RESULT_CELL_5         = 4,
    ADC1_RESULT_CELL_6         = 5,
    ADC1_RESULT_INPUT_VOLTAGE  = 6,
    ADC1_RESULT_OUTPUT_VOLTAGE = 7,
    ADC1_RESULT_AUX_ANALOG     = 8,
    ADC1_RESULT_OUTPUT_CURRENT = 9,
    ADC1_RESULT_THERMISTOR     = 10,
    ADC1_RESULT_UNUSED_11      = 11,
    ADC1_RESULT_UNUSED_12      = 12,
    ADC1_RESULT_POLARITY_SENSE = 13,
    ADC1_RESULT_UNUSED_14      = 14,
    ADC1_RESULT_COUNT          = 15,
} adc1_result_slot_t;

#if B6NEO_DEBUG
enum
{
    ADC_SIMULATED_ADC2_OUTPUT_VOLTAGE = ADC1_RESULT_COUNT,
    ADC_SIMULATED_RESULT_COUNT,
};

/* ADC1 slots followed by ADC2. Overrides are raw counts. Any negative value uses hardware. */
extern volatile int16_t adc_simulated_readings[ADC_SIMULATED_RESULT_COUNT];
bool                    debug_adc_stage(void);
bool                    debug_adc_apply(uint16_t delay_ms);
bool                    debug_adc_set(unsigned slot, int16_t value);
void                    debug_adc_tick(void);
bool                    debug_adc_stall(unsigned adc);
#endif

extern ADC_HandleTypeDef   scan_adc;
extern ADC_HandleTypeDef   fast_output_voltage_adc;
extern adc_scan_progress_t adc1_scan_progress;

/* Filtered ADC1 count at 16x scale, indexed by decoded result slot. */
uint32_t adc1_get_scaled_result(adc1_result_slot_t slot);
/* First post-warm-up ADC1 count, indexed by scan schedule entry. */
uint16_t adc1_get_scan_raw_count(unsigned entry_index);
/* Latest ADC2 conversion from the fast output-voltage input. */
uint16_t adc2_get_output_voltage_raw_count(void);
/* Check the ADC2 deadline after polling for a conversion. */
bool service_adc2_watchdog(void);
bool adc2_timeout_is_latched(void);
/* Most recent ADC2 count read by the protection service. */
uint16_t adc2_get_last_output_voltage_raw_count(void);

void calibrate_and_start_board_adcs(void);
/* The scan watchdog runs from SysTick, independently of ADC1 DMA. */
bool service_adc_scan_watchdog(void);
bool adc_acquisition_fault_latched(void);
bool adc_scan_is_ready(void);
/* After adc_scan_is_ready(), each direct ADC channel has one bit at its channel index. */
uint32_t adc_get_startup_seed(void);
/* Finish the current DMA batch from the scan callback before advancing the schedule. */
void adc1_finish_current_batch(bool publish_result);
void start_next_adc1_sample(void);

#endif /* B6NEO_MIDDLE_ADC_H */
