#ifndef B6NEO_CALIBRATION_H
#define B6NEO_CALIBRATION_H

#include <stdbool.h>
#include <stdint.h>

#include "b6neo_consts.h"
#include "middle/adc.h"

/*
 * Calibration coefficient loading, application, and service workflow interfaces.
 */

enum
{
    ADC_CAL_CELL_VOLTAGE_GAIN_FIRST              = 0, /* Six consecutive channels. */
    ADC_CAL_INPUT_VOLTAGE_GAIN                   = 6,
    ADC_CAL_OUTPUT_VOLTAGE_GAIN                  = 7,
    ADC_CAL_OUTPUT_CURRENT_GAIN                  = 9,
    ADC_CAL_OUTPUT_VOLTAGE_8_TO_16_V_CORRECTION  = 10,
    ADC_CAL_OUTPUT_VOLTAGE_24_TO_27_V_CORRECTION = 11,
    ADC_CAL_OUTPUT_CURRENT_ZERO                  = 12,
    ADC_CALIBRATION_COEFFICIENT_COUNT            = 14,
};

/* Little-endian binary32 words as stored in stock RAM and both flash records. */
typedef struct
{
    uint32_t coefficient_bits[ADC_CALIBRATION_COEFFICIENT_COUNT];
    uint32_t check_bits;
} adc_calibration_record_t;

typedef enum
{
    VOLTAGE_CALIBRATION_CELLS = 0,
    VOLTAGE_CALIBRATION_PACK  = 1,
} voltage_calibration_mode_t;

enum
{
    VOLTAGE_CALIBRATION_PACK_REFERENCE_ROW = 0,
    VOLTAGE_CALIBRATION_PACK_PLAY_ROW      = 1,
    VOLTAGE_CALIBRATION_PACK_BACK_ROW      = 2,
    VOLTAGE_CALIBRATION_CELLS_PLAY_ROW     = B6NEO_MAX_BALANCE_CELLS,
    VOLTAGE_CALIBRATION_CELLS_BACK_ROW,
    VOLTAGE_CALIBRATION_PACK_INDEX = B6NEO_MAX_BALANCE_CELLS,
};

typedef struct
{
    uint8_t  selected_item;
    bool     editing_value;
    uint16_t reference_mv[B6NEO_MAX_BALANCE_CELLS + 1];
} voltage_calibration_editor_t;

typedef enum
{
    OUTPUT_DEBUG_BUCK_COMPARE = 0,
    OUTPUT_DEBUG_BOOST_COMPARE,
    OUTPUT_DEBUG_VOLTAGE_SETPOINT,
    OUTPUT_DEBUG_PWM_ENABLE,
    OUTPUT_DEBUG_RELAY_ENABLE,
    OUTPUT_DEBUG_CONTROL_COUNT,
} output_debug_control_t;

/* Manual commands shown by the Calibrate screen's Debug view. */
typedef struct
{
    bool                   active;
    uint16_t               voltage_setpoint_mv;
    uint16_t               buck_compare_ticks;
    uint16_t               boost_compare_ticks;
    bool                   pwm_enabled;
    bool                   relay_enabled;
    output_debug_control_t selected_control;
} output_debug_state_t;

/* Shared calibration state used by the sampling workflow and its display. */
typedef enum
{
    CALIBRATION_MODE_IDLE    = 0,
    CALIBRATION_MODE_FACTORY = 1,
    CALIBRATION_MODE_VOLTAGE = 2,
} calibration_mode_t;

typedef enum
{
    CALIBRATION_STEP_QUALIFY_INPUTS           = 0,
    CALIBRATION_STEP_CAPTURE_BASELINE         = 1,
    CALIBRATION_STEP_WAIT_FOR_VOLTAGE_CAPTURE = 2,
    CALIBRATION_STEP_CAPTURE_8V               = 3,
    CALIBRATION_STEP_CAPTURE_16V              = 4,
    CALIBRATION_STEP_CAPTURE_24V              = 5,
    CALIBRATION_STEP_CAPTURE_27V              = 6,
    CALIBRATION_STEP_WAIT_FOR_CURRENT_CAPTURE = 7,
    CALIBRATION_STEP_CAPTURE_CURRENT          = 8,
    CALIBRATION_STEP_SAVE_COEFFICIENTS        = 14,
    CALIBRATION_STEP_FINISH                   = 15,
    CALIBRATION_STEP_CURRENT_OUT_OF_RANGE     = 18,
} calibration_step_t;

typedef enum
{
    CALIBRATION_STATUS_IDLE                           = 0,
    CALIBRATION_STATUS_BASELINE_CAPTURED              = 1,
    CALIBRATION_STATUS_VOLTAGE_CAPTURE_STARTED        = 2,
    CALIBRATION_STATUS_VOLTAGE_POINT_CAPTURED         = 3,
    CALIBRATION_STATUS_CURRENT_CAPTURE_STARTED        = 5,
    CALIBRATION_STATUS_CURRENT_CAPTURED               = 6,
    CALIBRATION_STATUS_SUCCESS                        = 8,
    CALIBRATION_STATUS_PENDING                        = 9,
    CALIBRATION_STATUS_CELL_INPUT_RANGE               = 10,
    CALIBRATION_STATUS_OUTPUT_RANGE                   = 11,
    CALIBRATION_STATUS_INPUT_RANGE                    = 12,
    CALIBRATION_STATUS_FIRST_OR_THIRD_POINT_TIMEOUT   = 15,
    CALIBRATION_STATUS_SECOND_OR_FOURTH_POINT_TIMEOUT = 16,
    CALIBRATION_STATUS_VERIFY_FAILED                  = 17,
    CALIBRATION_STATUS_CURRENT_OUT_OF_RANGE           = 18,
    CALIBRATION_STATUS_FACTORY_REQUIRED               = 19,
} calibration_status_t;

typedef struct
{
    calibration_mode_t   mode;
    calibration_status_t status;
    calibration_step_t   step;
    bool                 save_verification_failed;
} calibration_workflow_t;

extern volatile calibration_workflow_t calibration_workflow;
extern adc_calibration_record_t        adc_calibration_table;
extern voltage_calibration_editor_t    voltage_calibration_editor;
extern output_debug_state_t            output_debug;

void service_calibration_5ms(void);
void service_pending_calibration_save(void);
typedef enum
{
    BOOT_CALIBRATION_PENDING,
    BOOT_CALIBRATION_FINISHED,
    BOOT_CALIBRATION_RESTORED,
} boot_calibration_result_t;

boot_calibration_result_t service_boot_calibration_recovery(void);
bool                      calibration_data_is_usable(void);
void                      handle_calibration_and_output_debug_input(void);
bool                      handle_voltage_calibration_keys(void);
void                      load_factory_calibration_table(unsigned coefficient_count);
bool                      read_factory_calibration_record(adc_calibration_record_t* record);
typedef struct
{
    bool factory_valid, active_valid, backup_checksum_valid;
    bool backup_factory_valid, backup_active_valid;
    bool backup_factory_matches_live, backup_active_matches_live, backup_matches_primary;
} calibration_flash_status_t;

calibration_flash_status_t read_calibration_flash_status(void);
void                       load_calibration_table(unsigned coefficient_count);
void                       restore_factory_calibration(void);
float                      decode_calibration_coefficient(unsigned coefficient_index);
float                      calibrated_adc_voltage_mv(adc1_result_slot_t result_slot, unsigned calibration_index);

#endif /* B6NEO_CALIBRATION_H */
