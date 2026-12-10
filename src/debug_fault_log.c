#include "debug_fault_log.h"

#if B6NEO_DEBUG
#include <inttypes.h>

#include "b6neo_hardware.h"
#include "charge_mgnt.h"
#include "init.h"
#include "middle/adc.h"
#include "middle/board_outputs.h"
#include "middle/pwm.h"
#include "src/lv_misc/lv_printf.h"

enum
{
    FAULT_QUEUE_SIZE = 8
};

typedef struct
{
    uint32_t millis, trace_value;
    uint8_t  trace_event;
    uint16_t input_mv, output_mv, target_ma;
    int32_t  measured_ma;
    uint16_t ccr1, ccr2, arr, ccer;
    uint16_t adc1_input, adc1_output, adc1_current, adc1_thermistor, adc2;
    uint16_t cell_mv[B6NEO_MAX_BALANCE_CELLS];
    uint8_t  code, output_mode, task_phase, balance_mask, flags;
} fault_record_t;

static fault_record_t fault_queue[FAULT_QUEUE_SIZE];
static unsigned       fault_read_index, fault_count;
static uint32_t       dropped_faults;
static uint32_t       trace_started_ms;
static bool           trace_armed;

void set_charger_fault(volatile uint8_t* slot, uint8_t code)
{
    if (code == CHARGER_FAULT_NONE)
    {
        *slot = code;
        return;
    }
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    if (*slot != code)
    {
        debug_capture_fault(code);
        *slot = code;
    }
    __set_PRIMASK(irq_mask);
}

static void capture(uint8_t code, uint8_t event, uint32_t value);

void debug_capture_fault(uint8_t code)
{
    capture(code, 0, 0);
}

void debug_trace_event(uint8_t event, uint32_t value)
{
    if (board_outputs_are_simulated())
    {
        if (event == DEBUG_TRACE_ADC_APPLIED || event == DEBUG_TRACE_ADC_STALL)
        {
            trace_started_ms = HAL_GetTick();
            trace_armed      = true;
        }
        if (trace_armed && HAL_GetTick() - trace_started_ms <= 1000u)
        {
            capture(0, event, value);
        }
    }
}

static void capture(uint8_t code, uint8_t event, uint32_t value)
{
    if (code == CHARGER_FAULT_NONE && event == 0)
    {
        return;
    }
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    if (fault_count == FAULT_QUEUE_SIZE)
    {
        ++dropped_faults;
        __set_PRIMASK(irq_mask);
        return;
    }

    fault_record_t* record = &fault_queue[(fault_read_index + fault_count) % FAULT_QUEUE_SIZE];
    record->trace_event    = event;
    record->trace_value    = value;
    record->millis         = HAL_GetTick();
    record->code           = code;
    record->input_mv       = charger_input_state.input_voltage_mv;
    record->output_mv      = charger_runtime_state.output_voltage_mv;
    record->measured_ma = (int32_t)charger_runtime_state.charge_current_ma - charger_runtime_state.discharge_current_ma;
    record->target_ma   = charger_output_request.current_ma;
    record->output_mode = charger_runtime_state.output_mode;
    record->task_phase  = charger_runtime_state.task_state;
    record->balance_mask    = get_balance_discharge_mask();
    record->adc1_input      = (uint16_t)adc1_get_scaled_result(ADC1_RESULT_INPUT_VOLTAGE);
    record->adc1_output     = (uint16_t)adc1_get_scaled_result(ADC1_RESULT_OUTPUT_VOLTAGE);
    record->adc1_current    = (uint16_t)adc1_get_scaled_result(ADC1_RESULT_OUTPUT_CURRENT);
    record->adc1_thermistor = (uint16_t)adc1_get_scaled_result(ADC1_RESULT_THERMISTOR);
    record->adc2            = adc2_get_last_output_voltage_raw_count();
    for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
    {
        record->cell_mv[cell] = charger_runtime_state.cells.measured_mv[cell];
    }
    /* Flags keep the logical command separate from the physical pin and timer enables. */
    record->flags            = (board_outputs_are_simulated() ? 1u : 0u) |
                               (board_output_pin_is_high(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN) ? 2u : 0u) |
                               ((B6NEO_OUTPUT_ENABLE_PORT->IDR & B6NEO_OUTPUT_ENABLE_PIN) != 0u ? 4u : 0u) |
                               (board_simulated_pwm_is_enabled() ? 8u : 0u);
    const TIM_TypeDef* timer = output_pwm_timer.Instance;
    if (timer != NULL)
    {
        record->ccr1 = board_read_pwm_compare(&output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL);
        record->ccr2 = board_read_pwm_compare(&output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL);
        record->arr  = board_read_pwm_period(&output_pwm_timer);
        record->ccer = (uint16_t)timer->CCER;
        record->flags |=
            ((timer->BDTR & TIM_BDTR_MOE) != 0u ? 16u : 0u) | ((timer->CR1 & TIM_CR1_CEN) != 0u ? 32u : 0u);
    }
    ++fault_count;
    __set_PRIMASK(irq_mask);
}

size_t debug_read_fault_line(char* output, size_t capacity)
{
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    if (fault_count == 0)
    {
        const uint32_t dropped = dropped_faults;
        dropped_faults         = 0;
        __set_PRIMASK(irq_mask);
        return dropped == 0 ? 0
                            : (size_t)lv_snprintf(output,
                                                  capacity,
                                                  "#,%" PRIu32 ",FAULT_DROPPED,%" PRIu32 "\r\n",
                                                  HAL_GetTick(),
                                                  dropped);
    }
    const fault_record_t record = fault_queue[fault_read_index];
    fault_read_index            = (fault_read_index + 1u) % FAULT_QUEUE_SIZE;
    --fault_count;
    __set_PRIMASK(irq_mask);

    if (record.trace_event != 0)
    {
        return (size_t)lv_snprintf(output,
                                   capacity,
                                   "#,%" PRIu32 ",SIM_TRACE,%u,%" PRIu32 "\r\n",
                                   record.millis,
                                   record.trace_event,
                                   record.trace_value);
    }

    return (size_t)lv_snprintf(output,
                               capacity,
                               "#,%" PRIu32 ",FAULT,%u,%u,%u,%" PRId32 ",%u,%u,%u,%u,%u,%u,%u,%u,%u,"
                               "%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\r\n",
                               record.millis,
                               record.code,
                               record.input_mv,
                               record.output_mv,
                               record.measured_ma,
                               record.target_ma,
                               record.output_mode,
                               record.task_phase,
                               record.balance_mask,
                               record.ccr1,
                               record.ccr2,
                               record.arr,
                               record.flags,
                               record.ccer,
                               record.adc1_input,
                               record.adc1_output,
                               record.adc1_current,
                               record.adc1_thermistor,
                               record.adc2,
                               record.cell_mv[0],
                               record.cell_mv[1],
                               record.cell_mv[2],
                               record.cell_mv[3],
                               record.cell_mv[4],
                               record.cell_mv[5]);
}
#endif
