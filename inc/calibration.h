#ifndef B6NEO_CALIBRATION_H
#define B6NEO_CALIBRATION_H

#include <stdint.h>

/*
 * Calibration coefficient loading, application, and service workflow interfaces.
 */

enum {
  ADC_CAL_CELL_VOLTAGE_GAIN_FIRST = 0, /* Six consecutive channels. */
  ADC_CAL_INPUT_VOLTAGE_GAIN = 6,
  ADC_CAL_OUTPUT_VOLTAGE_GAIN = 7,
  ADC_CAL_OUTPUT_CURRENT_GAIN = 9,
  ADC_CAL_OUTPUT_CURRENT_ZERO = 12,
  ADC_CALIBRATION_COEFFICIENT_COUNT = 14,
};

/* Little-endian binary32 words as stored in stock RAM and both flash records. */
typedef struct {
  uint32_t coefficient_bits[ADC_CALIBRATION_COEFFICIENT_COUNT];
  uint32_t check_bits;
} adc_calibration_record_t;

typedef enum {
  VOLTAGE_CALIBRATION_CELLS = 0,
  VOLTAGE_CALIBRATION_PACK = 1,
} voltage_calibration_mode_t;

enum {
  VOLTAGE_CALIBRATION_PACK_BACK_ROW = 2,
  VOLTAGE_CALIBRATION_CELLS_BACK_ROW = 7,
};

typedef struct {
  uint8_t selected_item;
  uint8_t editing_value;
  uint16_t reference_mv[7]; /* Six cell channels followed by pack voltage. */
} voltage_calibration_editor_t;

extern adc_calibration_record_t adc_calibration_table;
extern voltage_calibration_editor_t voltage_calibration_editor;

void load_factory_calibration_table(unsigned coefficient_count);
void load_calibration_table(unsigned coefficient_count);
void write_active_calibration_record(void);

#endif /* B6NEO_CALIBRATION_H */
