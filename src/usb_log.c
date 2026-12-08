/* Stream telemetry from foreground snapshots over the USB console. */

#include "usb_log.h"

#include <string.h>

#include "b6neo_hardware.h"
#include "charge_mgnt.h"
#include "init.h"
#include "middle/adc.h"
#include "middle/board_outputs.h"
#include "middle/pwm.h"
#include "middle/usb_cdc.h"
#include "src/lv_misc/lv_printf.h"
#include "stm32f1xx_hal.h"

/* The header and snapshot use the same order. */
#define NORMAL_COLUMNS(X)                                                                                              \
    X(input_mv, charger_input_state.input_voltage_mv)                                                                  \
    X(output_mv, runtime->output_voltage_mv)                                                                           \
    X(measured_ma, (int32_t)runtime->charge_current_ma - (int32_t)runtime->discharge_current_ma)                       \
    X(target_ma, output_active ? charger_output_request.current_ma : 0)                                                \
    X(elapsed_s, runtime->elapsed_seconds)                                                                             \
    X(capacity_mah, runtime->displayed_capacity_mah)                                                                   \
    X(chemistry, task->chemistry)                                                                                      \
    X(task_mode, task->task_mode)                                                                                      \
    X(task_status, runtime->task_status)                                                                               \
    X(task_phase, runtime->task_state)                                                                                 \
    X(task_active, task->active_mode)                                                                                  \
    X(output_mode, runtime->output_mode)                                                                               \
    X(balance_mode, runtime->balance_mode)                                                                             \
    X(dc_regulation, dc_power_regulation_mode)                                                                         \
    X(input_transition, input_transition_state)                                                                        \
    X(storage_direction, lithium_storage_direction)                                                                    \
    X(ir_measuring, measuring_ir)                                                                                      \
    X(input_fault, charger_input_state.fault_code)                                                                     \
    X(output_fault, charger_control_state.fault_code)                                                                  \
    X(cell1_mv, runtime->cells.measured_mv[0])                                                                         \
    X(cell2_mv, runtime->cells.measured_mv[1])                                                                         \
    X(cell3_mv, runtime->cells.measured_mv[2])                                                                         \
    X(cell4_mv, runtime->cells.measured_mv[3])                                                                         \
    X(cell5_mv, runtime->cells.measured_mv[4])                                                                         \
    X(cell6_mv, runtime->cells.measured_mv[5])                                                                         \
    X(balance_pins, balance_pins)                                                                                      \
    X(pack_ir_mohm, measuring_ir ? runtime->pack_resistance_mohm : 0)                                                  \
    X(cell1_ir_mohm, measuring_ir ? runtime->cell_resistance_mohm[0] : 0)                                              \
    X(cell2_ir_mohm, measuring_ir ? runtime->cell_resistance_mohm[1] : 0)                                              \
    X(cell3_ir_mohm, measuring_ir ? runtime->cell_resistance_mohm[2] : 0)                                              \
    X(cell4_ir_mohm, measuring_ir ? runtime->cell_resistance_mohm[3] : 0)                                              \
    X(cell5_ir_mohm, measuring_ir ? runtime->cell_resistance_mohm[4] : 0)                                              \
    X(cell6_ir_mohm, measuring_ir ? runtime->cell_resistance_mohm[5] : 0)                                              \
    X(temperature_tenths_c, charger_control_state.board_temperature_tenths_c)                                          \
    X(fan_on, board_output_pin_is_high(B6NEO_FAN_PORT, B6NEO_FAN_PIN))

#define ADC1_COLUMNS(X)                                                                                                \
    X(adc1_cell_1_x16, ADC1_RESULT_CELL_1)                                                                             \
    X(adc1_cell_2_x16, ADC1_RESULT_CELL_2)                                                                             \
    X(adc1_cell_3_x16, ADC1_RESULT_CELL_3)                                                                             \
    X(adc1_cell_4_x16, ADC1_RESULT_CELL_4)                                                                             \
    X(adc1_cell_5_x16, ADC1_RESULT_CELL_5)                                                                             \
    X(adc1_cell_6_x16, ADC1_RESULT_CELL_6)                                                                             \
    X(adc1_input_voltage_x16, ADC1_RESULT_INPUT_VOLTAGE)                                                               \
    X(adc1_output_voltage_x16, ADC1_RESULT_OUTPUT_VOLTAGE)                                                             \
    X(adc1_aux_analog_x16, ADC1_RESULT_AUX_ANALOG)                                                                     \
    X(adc1_output_current_x16, ADC1_RESULT_OUTPUT_CURRENT)                                                             \
    X(adc1_thermistor_x16, ADC1_RESULT_THERMISTOR)                                                                     \
    X(adc1_polarity_sense_x16, ADC1_RESULT_POLARITY_SENSE)

#define COLUMN_ID(name, value) LOG_COLUMN_##name,
enum
{
    LOG_COLUMN_TYPE,
    LOG_COLUMN_MILLIS,
    NORMAL_COLUMNS(COLUMN_ID) ADC1_COLUMNS(COLUMN_ID) LOG_PWM_BUCK,
    LOG_PWM_BOOST,
    LOG_PWM_HZ,
    LOG_GPIO_INPUT,
    LOG_GPIO_OUTPUT,
    LOG_ADC2_OUTPUT_VOLTAGE,
    LOG_HARDWARE_END,
};
#undef COLUMN_ID

enum
{
    NORMAL_PERIOD_MS   = 500,
    HARDWARE_PERIOD_MS = 50,
    LOG_PACKET_BYTES   = 64,
    LOG_GPIO_PORTS     = 4,
    LOG_ADC_FIRST      = LOG_COLUMN_adc1_cell_1_x16,
    LOG_FIRST_VALUE    = LOG_COLUMN_MILLIS + 1,
    LOG_VALUE_COUNT    = LOG_ADC_FIRST - LOG_FIRST_VALUE,
};

typedef struct
{
    uint32_t millis;
    uint32_t values[LOG_VALUE_COUNT];
    uint32_t adc1[LOG_PWM_BUCK - LOG_ADC_FIRST];
    uint16_t adc2;
    uint16_t buck_ccr;
    uint16_t boost_ccr;
    uint16_t arr;
    uint32_t pwm_hz;
    uint16_t gpio_input[LOG_GPIO_PORTS];
    uint16_t gpio_output[LOG_GPIO_PORTS];
} log_snapshot_t;

typedef struct
{
    uint32_t crl;
    uint32_t crh;
    uint16_t idr;
} gpio_snapshot_t;

#define COLUMN_NAME(name, value) "," #name
#define NORMAL_HEADER            "log_type,millis" NORMAL_COLUMNS(COLUMN_NAME)
static const char normal_header[]   = NORMAL_HEADER "\r\n";
static const char hardware_header[] = NORMAL_HEADER ADC1_COLUMNS(
    COLUMN_NAME) ",buck_ccr_arr,boost_ccr_arr,pwm_hz,gpio_input,gpio_output,adc2_output_voltage_raw\r\n";
#undef NORMAL_HEADER
#undef COLUMN_NAME

static usb_log_mode_t log_mode;
static uint32_t       last_sample_ms;
static bool           start_header_pending;
static unsigned       columns_pending;
static const char*    header_tail;
static size_t         header_remaining;
#if B6NEO_DEBUG
static bool stop_after_test_row;
#endif

static log_snapshot_t snapshot;
static usb_log_mode_t row_mode;
static bool           row_started;
static unsigned       next_column;
static char           packet[LOG_PACKET_BYTES];
static size_t         packet_length;
static size_t         packet_sent;

static void     capture_snapshot(bool hardware);
static void     queue_log_row(void);
static void     send_header(void);
static void     send_row_packet(void);
static size_t   format_column(char* field, size_t size, unsigned column);
static uint16_t gpio_output_mask(const gpio_snapshot_t* port);

void usb_log_service(void)
{
    if (header_remaining != 0 || (!row_started && (start_header_pending || columns_pending)))
    {
        send_header();
        return;
    }

    if (row_mode == USB_LOG_OFF)
    {
#if B6NEO_DEBUG
        if (stop_after_test_row)
        {
            usb_log_set_mode(USB_LOG_OFF);
        }
#endif
        if (log_mode == USB_LOG_OFF)
        {
            return;
        }
        const uint32_t period = log_mode == USB_LOG_HARDWARE ? HARDWARE_PERIOD_MS : NORMAL_PERIOD_MS;
        if (HAL_GetTick() - last_sample_ms < period)
        {
            return;
        }

        queue_log_row();
    }

    send_row_packet();
}

void usb_log_set_mode(usb_log_mode_t mode)
{
#if B6NEO_DEBUG
    stop_after_test_row = false;
#endif
    log_mode             = mode;
    start_header_pending = mode != USB_LOG_OFF;
    last_sample_ms       = HAL_GetTick();
    if (!row_started)
    {
        row_mode = USB_LOG_OFF;
    }
}

#if B6NEO_DEBUG
void usb_log_start_hardware_test(usb_log_mode_t mode)
{
    usb_log_set_mode(mode);
    /* Capture before USB transmits the header, so even a one-tick test gets a row. */
    queue_log_row();
}

void usb_log_finish_hardware_test(void)
{
    stop_after_test_row = true;
}
#endif

void usb_log_request_columns(void)
{
    ++columns_pending;
}

bool usb_log_is_streaming(void)
{
    return log_mode != USB_LOG_OFF;
}

bool usb_log_line_in_progress(void)
{
    return header_remaining != 0 || row_started;
}

static void queue_log_row(void)
{
    row_mode = log_mode;
    capture_snapshot(row_mode == USB_LOG_HARDWARE);
    last_sample_ms = snapshot.millis;
    next_column    = LOG_COLUMN_TYPE;
    packet_length  = 0;
    packet_sent    = 0;
}

static void capture_snapshot(bool hardware)
{
    static GPIO_TypeDef* const                  ports[LOG_GPIO_PORTS] = {GPIOA, GPIOB, GPIOC, GPIOD};
    gpio_snapshot_t                             gpio[LOG_GPIO_PORTS];
    uint32_t                                    prescaler = 0;
    const charger_runtime_measurements_t* const runtime   = &charger_runtime_state;
    const battery_task_settings_prefix_t* const task      = &STOCK_PRIMARY_SETTINGS.fields.task;

    /* Copy values and registers only while ADC and timer service are excluded. */
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    snapshot.millis          = HAL_GetTick();
    const bool output_active = task->active_mode == BATTERY_TASK_ACTIVE && runtime->output_mode != CHARGER_OUTPUT_IDLE;
    const bool measuring_ir  = output_active && runtime->output_mode != CHARGER_OUTPUT_DC_POWER &&
                               runtime->task_state == BATTERY_TASK_PHASE_MEASURE_RESISTANCE;
    const uint8_t balance_pins = get_balance_discharge_mask();
#define COPY_COLUMN(name, value) snapshot.values[LOG_COLUMN_##name - LOG_FIRST_VALUE] = (uint32_t)(value);
    NORMAL_COLUMNS(COPY_COLUMN)
#undef COPY_COLUMN

    if (hardware)
    {
        /* Both ADC getters include any active debug overrides. */
#define COPY_ADC1(name, slot) snapshot.adc1[LOG_COLUMN_##name - LOG_ADC_FIRST] = adc1_get_scaled_result(slot);
        ADC1_COLUMNS(COPY_ADC1)
#undef COPY_ADC1
        snapshot.adc2                  = adc2_get_last_output_voltage_raw_count();
        const TIM_TypeDef* const timer = B6NEO_POWER_STAGE_PWM_TIMER;
        snapshot.buck_ccr              = board_read_pwm_compare(&output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL);
        snapshot.boost_ccr             = board_read_pwm_compare(&output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL);
        snapshot.arr                   = board_read_pwm_period(&output_pwm_timer);
        prescaler                      = timer->PSC;
        for (unsigned port = 0; port < LOG_GPIO_PORTS; ++port)
        {
            gpio[port].crl             = ports[port]->CRL;
            gpio[port].crh             = ports[port]->CRH;
            gpio[port].idr             = ports[port]->IDR;
            snapshot.gpio_output[port] = board_read_output_levels(ports[port], gpio[port].idr);
            if (ports[port] == B6NEO_OUTPUT_ENABLE_PORT)
            {
                /* PB5 reports the physical pin, including when other outputs are simulated. */
                snapshot.gpio_output[port] = (snapshot.gpio_output[port] & (uint16_t)~B6NEO_OUTPUT_ENABLE_PIN) |
                                             (gpio[port].idr & B6NEO_OUTPUT_ENABLE_PIN);
            }
        }
    }
    __set_PRIMASK(irq_mask);

    if (hardware)
    {
        uint32_t timer_hz = HAL_RCC_GetPCLK2Freq();
        if ((RCC->CFGR & RCC_CFGR_PPRE2_2) != 0u)
        {
            timer_hz *= 2u;
        }
        snapshot.pwm_hz = timer_hz / (prescaler + 1u) / (snapshot.arr + 1u);
        for (unsigned port = 0; port < LOG_GPIO_PORTS; ++port)
        {
            const uint16_t outputs    = gpio_output_mask(&gpio[port]);
            snapshot.gpio_input[port] = gpio[port].idr & (uint16_t)~outputs;
            snapshot.gpio_output[port] &= outputs;
        }
    }
}

static void send_header(void)
{
    if (header_remaining != 0)
    {
        const size_t sent = usb_cdc_write(header_tail, header_remaining);
        header_tail += sent;
        header_remaining -= sent;
        return;
    }

    const bool        hardware = !start_header_pending || log_mode == USB_LOG_HARDWARE;
    const char* const header   = hardware ? hardware_header : normal_header;
    const size_t      length   = hardware ? sizeof(hardware_header) - 1 : sizeof(normal_header) - 1;
    const size_t      sent     = usb_cdc_write(header, length);
    if (sent != 0)
    {
        header_tail      = header + sent;
        header_remaining = length - sent;
        if (start_header_pending)
        {
            start_header_pending = false;
        }
        else
        {
            --columns_pending;
        }
    }
}

static void send_row_packet(void)
{
    const unsigned end = row_mode == USB_LOG_HARDWARE ? LOG_HARDWARE_END : LOG_ADC_FIRST;
    if (packet_sent == packet_length)
    {
        packet_sent   = 0;
        packet_length = 0;
        while (next_column <= end)
        {
            char         field[32];
            const size_t length = next_column == end ? 2 : format_column(field, sizeof(field), next_column);
            if (length > sizeof(packet) - packet_length)
            {
                break;
            }
            memcpy(packet + packet_length, next_column == end ? "\r\n" : field, length);
            packet_length += length;
            ++next_column;
        }
    }

    const size_t sent = usb_cdc_write(packet + packet_sent, packet_length - packet_sent);
    if (sent != 0)
    {
        row_started = true;
        packet_sent += sent;
        if (packet_sent == packet_length && next_column > end)
        {
            row_mode    = USB_LOG_OFF;
            row_started = false;
        }
    }
}

static size_t format_column(char* field, size_t size, unsigned column)
{
    if (column == LOG_COLUMN_TYPE)
    {
        return (size_t)lv_snprintf(field, size, "%s", row_mode == USB_LOG_HARDWARE ? "H" : "L");
    }
    if (column == LOG_COLUMN_MILLIS)
    {
        return (size_t)lv_snprintf(field, size, ",%lu", (unsigned long)snapshot.millis);
    }
    if (column < LOG_ADC_FIRST)
    {
        const uint32_t value = snapshot.values[column - LOG_FIRST_VALUE];
        return column == LOG_COLUMN_measured_ma ? (size_t)lv_snprintf(field, size, ",%ld", (long)(int32_t)value)
                                                : (size_t)lv_snprintf(field, size, ",%lu", (unsigned long)value);
    }
    if (column < LOG_PWM_BUCK)
    {
        return (size_t)lv_snprintf(field, size, ",%lu", (unsigned long)snapshot.adc1[column - LOG_ADC_FIRST]);
    }
    if (column == LOG_PWM_BUCK || column == LOG_PWM_BOOST)
    {
        const unsigned ccr = column == LOG_PWM_BUCK ? snapshot.buck_ccr : snapshot.boost_ccr;
        return (size_t)lv_snprintf(field, size, ",%u/%u", ccr, (unsigned)snapshot.arr);
    }
    if (column == LOG_PWM_HZ)
    {
        return (size_t)lv_snprintf(field, size, ",%lu", (unsigned long)snapshot.pwm_hz);
    }

    if (column == LOG_ADC2_OUTPUT_VOLTAGE)
    {
        return (size_t)lv_snprintf(field, size, ",%u", (unsigned)snapshot.adc2);
    }

    const uint16_t* const gpio = column == LOG_GPIO_INPUT ? snapshot.gpio_input : snapshot.gpio_output;
    return (size_t)lv_snprintf(field,
                               size,
                               ",0x%04X%04X%04X%04X",
                               (unsigned)gpio[3],
                               (unsigned)gpio[2],
                               (unsigned)gpio[1],
                               (unsigned)gpio[0]);
}

static uint16_t gpio_output_mask(const gpio_snapshot_t* port)
{
    uint16_t outputs = 0;
    for (unsigned pin = 0; pin < 8; ++pin)
    {
        /* MODE[1:0] is zero for input and nonzero for GPIO or AF output. */
        outputs |= (((port->crl >> (pin * 4)) & 3u) != 0u) << pin;
        outputs |= (((port->crh >> (pin * 4)) & 3u) != 0u) << (pin + 8);
    }
    return outputs;
}
