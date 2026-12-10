/* USB-C Power Delivery input policy. Own the external PD controller's register protocol, capability negotiation, and
 * input status and fault reporting. Use middle/i2c.c for bus transactions. Publish the available input budget for
 * charge management and review behavior when the source disconnects or renegotiates. */

#include "usb_pd.h"
#include "debug_fault_log.h"

#include <stddef.h>

#include "b6neo_hardware.h"
#include "middle/board_outputs.h"
#include "middle/i2c.h"
#include "src/lv_misc/lv_printf.h"
#include "stm32f1xx_hal.h"

enum
{
    USB_PD_FIRST_STATUS_REGISTER  = 0x00,
    USB_PD_CONTROL_REGISTER       = 0x20,
    USB_PD_STATUS_READ_LENGTH     = USB_PD_CONTROL_REGISTER + 1,
    USB_PD_HAL_ADDRESS            = B6NEO_USB_PD_I2C_ADDRESS_7BIT << 1,
    /* At 100 kHz, the 33-byte register read takes about 3.24 ms on the wire.
     * The HAL's interrupt-masked final-byte wait has a separate cycle counter. */
    USB_PD_I2C_TIMEOUT_MS         = 5,
    USB_PD_POLL_INTERVAL_MS       = 300,
    USB_PD_STATUS_MAX_AGE_MS      = 750, /* Two 300 ms polls plus scheduling margin. */
    USB_PD_INPUT_STATUS_BIT       = 0x01,
    USB_PD_CONTRACT_ATTEMPTS      = 3,
    DC_INPUT_STARTUP_SAMPLE_COUNT = 20,
    DC_INPUT_STARTUP_DELAY_MS     = 2000,
    DC_INPUT_LOW_MARGIN_MV        = 2000,
    DC_INPUT_OUT_OF_RANGE_LIMIT   = 10,
    DC_INPUT_OUT_OF_RANGE_RELOAD  = 5,
};

enum
{
    PD_DIAGNOSTIC_DEPTH = 8
};
typedef struct
{
    const char* event;
    const char* detail;
    uint32_t    ms;
    uint32_t    value;
} pd_diagnostic_t;

static pd_diagnostic_t diagnostics[PD_DIAGNOSTIC_DEPTH];
static unsigned        diagnostic_head;
static unsigned        diagnostic_count;
static uint32_t        diagnostic_dropped;
static bool            pd_stale_reported;

static void report_pd_event(const char* event, const char* detail, uint32_t value);
static void report_pd_i2c_error(const char* operation, HAL_StatusTypeDef result);

/* Zero-initialized stock SRAM at 0x20003F5A. */
usb_pd_input_status_t usb_pd_input_status;

uint8_t usb_pd_source_active; /* Stock RAM 0x20002B2B. */

/* Stock SRAM at 0x20003F38. Setup and polling share the control byte. */
static uint8_t           pd_register_cache[USB_PD_STATUS_READ_LENGTH];
static volatile bool     pd_status_received;
static volatile uint32_t last_pd_status_ms;
static volatile uint8_t  pd_attempts_remaining = USB_PD_CONTRACT_ATTEMPTS;
static uint32_t          last_pd_service_ms;
static HAL_StatusTypeDef pd_setup_result;
static bool              pd_setup_pending;
static bool              pd_had_contract;
static usb_pd_contract_t last_pd_contract;
static uint8_t           dc_input_startup_samples_remaining = DC_INPUT_STARTUP_SAMPLE_COUNT; /* 0x20000170 */
static uint8_t           dc_input_out_of_range_count;                                        /* 0x20000183 */

#if B6NEO_DEBUG
static volatile usb_pd_simulation_t usb_pd_simulation;
static usb_pd_contract_t            last_simulated_contract;
#endif

/* Stock v2.17 decompilation for porting review. The teardown suggests a Southchip SC2021A. The register behavior below
 * comes from the stock image. See docs/reverse-engineering-notes.md. Read 33 bytes from register 0x00 at I2C address
 * 0x21 (HAL address 0x42). Both writes and the read use 8-bit register addresses and a 1000 ms timeout. After the
 * 12-byte setup write succeeds, update cached raw_status[0x20] in place and write that byte to register 0x20. Keep the
 * three bit updates in order and retain the other bits from the cache. The foreground polls the controller. The 100 ms
 * protection service uses its status and measured input voltage. */

/* Exact setup payload at stock address 0x08040904. */
static const uint8_t usb_pd_setup_bytes[12] = {0x7F, 0x3C, 0x3C, 0x3C, 0x3C, 0x3C, 0xC8, 0x32, 0x64, 0xC8, 0x32, 0x64};

_Static_assert(offsetof(usb_pd_input_status_t, scaled_reg_01) == 0x02, "stock PD scaled samples offset");
_Static_assert(offsetof(usb_pd_input_status_t, status_reg_10) == 0x1D, "stock PD status offset");
_Static_assert(offsetof(usb_pd_input_status_t, contract_voltage_mv) == 0x20, "stock PD voltage offset");
_Static_assert(offsetof(usb_pd_input_status_t, contract_current_ma) == 0x22, "stock PD current offset");
_Static_assert(offsetof(usb_pd_input_status_t, packed_regs_1c_1d) == 0x32, "stock PD packed status offset");
_Static_assert(offsetof(usb_pd_input_status_t, control_reg_20) == 0x36, "stock PD control offset");

// -----------------------------------------------------------------------------
// Function Prototypes
// -----------------------------------------------------------------------------

static HAL_StatusTypeDef configure_usb_pd_input_controller(void);
static void              poll_usb_pd_input_status(void);
static bool              pd_status_is_fresh(void);
static bool              pd_report_has_contract(void);
static bool              pd_status_reports_dc(void);
static bool              pd_contract_attempts_finished(void);

// -----------------------------------------------------------------------------
// PD Controller and Input Policy
// -----------------------------------------------------------------------------

void initialize_usb_pd_input(void)
{
    pd_setup_result    = configure_usb_pd_input_controller();
    last_pd_service_ms = HAL_GetTick();
}

void service_usb_pd_input(void)
{
#if B6NEO_DEBUG
    if (usb_pd_simulation_is_active())
    {
        return;
    }
#endif
    if (HAL_GetTick() - last_pd_service_ms < USB_PD_POLL_INTERVAL_MS)
    {
        return;
    }

    if (pd_status_received && !pd_status_is_fresh() && !pd_stale_reported)
    {
        pd_stale_reported = true;
        report_pd_event("status_stale", "age_ms", HAL_GetTick() - last_pd_status_ms);
    }
    const bool checking_last_attempt = pd_attempts_remaining == 1;

    if (pd_setup_pending && charger_outputs_are_idle())
    {
        if (pd_setup_result != HAL_OK || !pd_status_received)
        {
            HAL_I2C_DeInit(&usb_pd_i2c_handle);
            reinitialize_usb_pd_i2c();
        }
        pd_setup_result    = configure_usb_pd_input_controller();
        pd_setup_pending   = false;
        last_pd_service_ms = HAL_GetTick();
        if (pd_setup_result == HAL_OK)
        {
            /* Give the controller a full poll interval to negotiate after setup. */
            return;
        }
    }
    else
    {
        poll_usb_pd_input_status();
    }
    last_pd_service_ms = HAL_GetTick();

    if (usb_pd_reports_input_ready())
    {
        pd_had_contract       = true;
        pd_attempts_remaining = USB_PD_CONTRACT_ATTEMPTS;
        pd_setup_pending      = false;
    }
    else if (pd_had_contract)
    {
        if (!pd_status_is_fresh())
        {
            report_pd_event("contract_unverified", "no_fresh_status", 0);
        }
        else if (pd_status_reports_dc())
        {
            report_pd_event("contract_lost", "controller_ready_bits_cleared", 0);
        }
        else if (charger_input_state.input_voltage_mv < B6NEO_INPUT_ABSENT_THRESHOLD_MV)
        {
            report_pd_event("contract_unusable", "input_mv", charger_input_state.input_voltage_mv);
        }
        else
        {
            report_pd_event("contract_unverified", "incomplete_status", 0);
        }
        /* The loss report starts recovery. It does not count as one of the three retries. */
        pd_had_contract  = false;
        pd_setup_pending = true;
    }
    else
    {
        if (pd_attempts_remaining != 0)
        {
            --pd_attempts_remaining;
        }
        /* Healthy DC only needs polling. Keep polling after the last attempt so a late contract can still recover. */
        const bool healthy_dc =
            pd_status_reports_dc() &&
            charger_input_state.input_voltage_mv >= STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv &&
            charger_input_state.input_voltage_mv <= B6NEO_DC_INPUT_MAXIMUM_MV;
        if (checking_last_attempt && !healthy_dc)
        {
            report_pd_event("negotiation_failed", "attempts", USB_PD_CONTRACT_ATTEMPTS);
        }
        pd_setup_pending = pd_attempts_remaining != 0 && !healthy_dc;
    }
}

/* 0x08018ED0 - Write the USB-C input controller setup block and control byte. */
static HAL_StatusTypeDef configure_usb_pd_input_controller(void)
{
    const uint8_t*    write_data = usb_pd_setup_bytes;
    HAL_StatusTypeDef i2c_result = HAL_I2C_Mem_Write(&usb_pd_i2c_handle,
                                                     USB_PD_HAL_ADDRESS,
                                                     USB_PD_FIRST_STATUS_REGISTER,
                                                     I2C_MEMADD_SIZE_8BIT,
                                                     (uint8_t*)write_data,
                                                     sizeof(usb_pd_setup_bytes),
                                                     USB_PD_I2C_TIMEOUT_MS);

    if (i2c_result == HAL_OK)
    {
        pd_register_cache[USB_PD_CONTROL_REGISTER] |= 0x01u;
        pd_register_cache[USB_PD_CONTROL_REGISTER] &= 0xF7u;
        pd_register_cache[USB_PD_CONTROL_REGISTER] |= 0x80u;
        write_data = &pd_register_cache[USB_PD_CONTROL_REGISTER];
        i2c_result = HAL_I2C_Mem_Write(&usb_pd_i2c_handle,
                                       USB_PD_HAL_ADDRESS,
                                       USB_PD_CONTROL_REGISTER,
                                       I2C_MEMADD_SIZE_8BIT,
                                       (uint8_t*)write_data,
                                       1,
                                       USB_PD_I2C_TIMEOUT_MS);
    }
    if (i2c_result != HAL_OK)
    {
        report_pd_i2c_error(write_data == usb_pd_setup_bytes ? "write_setup" : "write_control", i2c_result);
    }
    return i2c_result;
}

/* 0x080144E8 - Poll 33 bytes at register 0x00, I2C target 0x21. The controller part is unresolved. The contract
 *
 *
 * voltage and current are confirmed by their use in the display and output power budget. */
static void poll_usb_pd_input_status(void)
{
    uint8_t*               raw_status = pd_register_cache;
    usb_pd_input_status_t* status     = &usb_pd_input_status;
    HAL_StatusTypeDef      i2c_result = HAL_I2C_Mem_Read(&usb_pd_i2c_handle,
                                                         USB_PD_HAL_ADDRESS,
                                                         USB_PD_FIRST_STATUS_REGISTER,
                                                         I2C_MEMADD_SIZE_8BIT,
                                                         raw_status,
                                                         USB_PD_STATUS_READ_LENGTH,
                                                         USB_PD_I2C_TIMEOUT_MS);

    /* Publish the contract as one snapshot to the SysTick protection service. */
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    if (i2c_result == HAL_OK)
    {
        status->status_reg_00       = raw_status[0x00];
        status->scaled_reg_01       = (uint16_t)(raw_status[0x01] * 50u);
        status->scaled_reg_02       = (uint16_t)(raw_status[0x02] * 50u);
        status->scaled_reg_03       = (uint16_t)(raw_status[0x03] * 50u);
        status->scaled_reg_04       = (uint16_t)(raw_status[0x04] * 50u);
        status->scaled_reg_05       = (uint16_t)(raw_status[0x05] * 50u);
        status->scaled_reg_06       = (uint16_t)(raw_status[0x06] * 100u);
        status->scaled_reg_07       = (uint16_t)(raw_status[0x07] * 100u);
        status->scaled_reg_08       = (uint16_t)(raw_status[0x08] * 50u);
        status->scaled_reg_09       = (uint16_t)(raw_status[0x09] * 100u);
        status->scaled_reg_0a       = (uint16_t)(raw_status[0x0a] * 100u);
        status->scaled_reg_0b       = (uint16_t)(raw_status[0x0b] * 50u);
        status->scaled_reg_0c       = (uint16_t)(raw_status[0x0c] * 100u);
        status->status_reg_0d       = raw_status[0x0d];
        status->status_reg_0f       = raw_status[0x0f];
        status->status_reg_10       = raw_status[0x10];
        status->status_reg_11       = raw_status[0x11];
        status->contract_voltage_mv = (uint16_t)(raw_status[USB_PD_STATUS_VOLTAGE_REG] * 100u);
        status->contract_current_ma = (uint16_t)(raw_status[USB_PD_STATUS_CURRENT_REG] * 50u);
        status->scaled_reg_15       = (uint16_t)(raw_status[0x15] * 100u);
        status->scaled_reg_16       = (uint16_t)(raw_status[0x16] * 100u);
        status->scaled_reg_17       = (uint16_t)(raw_status[0x17] * 50u);
        status->scaled_reg_18       = (uint16_t)(raw_status[0x18] * 100u);
        status->scaled_reg_19       = (uint16_t)(raw_status[0x19] * 50u);
        status->scaled_reg_1a       = (uint16_t)(raw_status[0x1a] * 50u);
        status->status_reg_1b       = raw_status[0x1b];
        status->packed_regs_1c_1d   = (uint16_t)(raw_status[0x1C] | (raw_status[0x1D] << 2));
        status->status_reg_1e       = raw_status[0x1e];
        status->status_reg_1f       = raw_status[0x1f];
        status->control_reg_20      = raw_status[0x20];
        last_pd_status_ms           = HAL_GetTick();
    }
    pd_status_received = i2c_result == HAL_OK;
    __set_PRIMASK(interrupt_mask);
    if (i2c_result != HAL_OK)
    {
        report_pd_i2c_error("read_status", i2c_result);
        return;
    }

    pd_stale_reported = false;
    if (pd_report_has_contract())
    {
        last_pd_contract = (usb_pd_contract_t){status->contract_voltage_mv, status->contract_current_ma};
    }
    const unsigned ready_10 = status->status_reg_10 & USB_PD_INPUT_STATUS_BIT;
    const unsigned ready_11 = status->status_reg_11 & USB_PD_INPUT_STATUS_BIT;
    if (ready_10 != ready_11)
    {
        report_pd_event("status_incomplete", "ready_bits", ready_10 | (ready_11 << 1));
    }
    else if (ready_10 != 0 && (status->contract_voltage_mv == 0 || status->contract_current_ma == 0))
    {
        report_pd_event("status_invalid", status->contract_voltage_mv == 0 ? "zero_voltage" : "zero_current", 0);
    }
}

/* 0x08018CA4 - Update the input path and debounce the DC input limits. The stock holdoff only advances while the main
 * supply is above 8 V. */
void refresh_input_source_and_voltage_status(volatile charger_input_status_t* input,
                                             secondary_settings_record_t*     settings)
{
    if (usb_pd_reports_input_ready())
    {
        usb_pd_source_active                          = 1;
        STOCK_PRIMARY_SETTINGS.fields.pd_input_active = 1;
        settings->fields.input_source_status          = INPUT_SOURCE_USB_PD;
        board_write_output_pin(B6NEO_INPUT_PATH_CONTROL_PORT, B6NEO_INPUT_PATH_CONTROL_PIN, GPIO_PIN_SET);
        if (input->fault_code == CHARGER_FAULT_MINIMUM_INPUT_VOLTAGE)
        {
            input->fault_code = CHARGER_FAULT_NONE;
        }
        dc_input_out_of_range_count = 0;
    }
    else
    {
        usb_pd_source_active                          = 0;
        STOCK_PRIMARY_SETTINGS.fields.pd_input_active = 0;
        settings->fields.input_source_status          = INPUT_SOURCE_DC_OR_UNDETECTED;
    }

    const bool dc_report       = pd_status_reports_dc();
    const bool check_low_input = pd_contract_attempts_finished() && usb_pd_source_active == 0 &&
                                 (dc_report || input->input_voltage_mv >= B6NEO_INPUT_ABSENT_THRESHOLD_MV);
    const bool check_dc_voltage =
        input->input_voltage_mv < settings->fields.input_cutoff_mv ? check_low_input : dc_report;
    if (check_dc_voltage && HAL_GetTick() > DC_INPUT_STARTUP_DELAY_MS && dc_input_startup_samples_remaining == 0)
    {
        if (input->input_voltage_mv <= B6NEO_DC_INPUT_MAXIMUM_MV &&
            input->input_voltage_mv >= settings->fields.input_cutoff_mv)
        {
            if (dc_input_out_of_range_count == 0)
            {
                /* A valid reading clears the low-input warning and generic DC faults once the debounce winds down. */
                if (input->fault_code == CHARGER_FAULT_DC_INPUT_TOO_HIGH ||
                    input->fault_code == CHARGER_FAULT_DC_INPUT_TOO_LOW ||
                    input->fault_code == CHARGER_FAULT_MINIMUM_INPUT_VOLTAGE)
                {
                    input->fault_code = CHARGER_FAULT_NONE;
                }
            }
            else
            {
                --dc_input_out_of_range_count;
            }
        }
        else
        {
            ++dc_input_out_of_range_count;
            if (dc_input_out_of_range_count > DC_INPUT_OUT_OF_RANGE_LIMIT)
            {
                dc_input_out_of_range_count = DC_INPUT_OUT_OF_RANGE_RELOAD;
                if (input->input_voltage_mv > B6NEO_DC_INPUT_MAXIMUM_MV)
                {
                    set_charger_fault(&input->fault_code, CHARGER_FAULT_MAXIMUM_INPUT_VOLTAGE);
                }
                else if (input->input_voltage_mv < settings->fields.input_cutoff_mv)
                {
                    set_charger_fault(&input->fault_code, CHARGER_FAULT_MINIMUM_INPUT_VOLTAGE);
                }
                /* Keep the separate active-task check and its unsigned margin. */
                else if (input->input_voltage_mv <
                             settings->fields.input_cutoff_mv - (uint32_t)DC_INPUT_LOW_MARGIN_MV &&
                         STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE)
                {
                    set_charger_fault(&input->fault_code, CHARGER_FAULT_DC_INPUT_TOO_LOW);
                }
            }
        }
    }

    if (input->input_voltage_mv > B6NEO_INPUT_PRESENT_THRESHOLD_MV && dc_input_startup_samples_remaining != 0)
    {
        --dc_input_startup_samples_remaining;
    }
}

void restart_dc_input_startup_window(void)
{
    dc_input_startup_samples_remaining = DC_INPUT_STARTUP_SAMPLE_COUNT;
}

bool usb_pd_reports_input_ready(void)
{
    return pd_status_is_fresh() && charger_input_state.input_voltage_mv >= B6NEO_INPUT_ABSENT_THRESHOLD_MV &&
           pd_report_has_contract();
}

usb_pd_contract_t usb_pd_last_contract(void)
{
#if B6NEO_DEBUG
    if (usb_pd_simulation_is_active())
    {
        return last_simulated_contract;
    }
#endif
    return last_pd_contract;
}

static bool pd_report_has_contract(void)
{
    return (usb_pd_input_status.status_reg_10 & USB_PD_INPUT_STATUS_BIT) != 0 &&
           (usb_pd_input_status.status_reg_11 & USB_PD_INPUT_STATUS_BIT) != 0 &&
           usb_pd_input_status.contract_voltage_mv != 0 && usb_pd_input_status.contract_current_ma != 0;
}

bool usb_pd_can_use_dc_power_budget(void)
{
    /* After initial detection, a valid rail can use the DC profile without a PD controller reply. Once a PD
     * contract has been seen, require an explicit DC report before switching to the DC budget. */
    return pd_contract_attempts_finished() && (pd_status_reports_dc() || usb_pd_last_contract().voltage_mv == 0);
}

static bool pd_status_reports_dc(void)
{
    return pd_status_is_fresh() &&
           ((usb_pd_input_status.status_reg_10 | usb_pd_input_status.status_reg_11) & USB_PD_INPUT_STATUS_BIT) == 0;
}

static bool pd_contract_attempts_finished(void)
{
#if B6NEO_DEBUG
    if (usb_pd_simulation_is_active())
    {
        return true;
    }
#endif
    return pd_attempts_remaining == 0;
}

static bool pd_status_is_fresh(void)
{
#if B6NEO_DEBUG
    if (usb_pd_simulation_is_active())
    {
        return true;
    }
#endif
    return pd_status_received && (uint32_t)(HAL_GetTick() - last_pd_status_ms) < USB_PD_STATUS_MAX_AGE_MS;
}

#if B6NEO_DEBUG
void usb_pd_set_simulation(usb_pd_simulation_t mode)
{
    static const struct
    {
        uint16_t voltage_mv;
        uint16_t current_ma;
    } simulated_contracts[] = {
        [USB_PD_SIMULATION_27W]  = {9000, 3000},
        [USB_PD_SIMULATION_65W]  = {20000, 3250},
        [USB_PD_SIMULATION_100W] = {20000, 5000},
    };
    if ((unsigned)mode >= sizeof(simulated_contracts) / sizeof(simulated_contracts[0]) || mode == usb_pd_simulation)
    {
        return;
    }

    if (mode == USB_PD_SIMULATION_OFF)
    {
        last_simulated_contract = (usb_pd_contract_t){0};
    }
    else if (simulated_contracts[mode].current_ma != 0)
    {
        last_simulated_contract =
            (usb_pd_contract_t){simulated_contracts[mode].voltage_mv, simulated_contracts[mode].current_ma};
    }

    /* Use the normal source and budget logic with a synthetic controller report. Input voltage still comes from the
     * ADC. Leaving simulation requires a new hardware report. */
    const uint8_t  ready          = simulated_contracts[mode].current_ma != 0 ? USB_PD_INPUT_STATUS_BIT : 0;
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    usb_pd_input_status = (usb_pd_input_status_t){
        .status_reg_10       = ready,
        .status_reg_11       = ready,
        .contract_voltage_mv = simulated_contracts[mode].voltage_mv,
        .contract_current_ma = simulated_contracts[mode].current_ma,
    };
    usb_pd_simulation     = mode;
    pd_status_received    = false;
    pd_had_contract       = false;
    pd_attempts_remaining = USB_PD_CONTRACT_ATTEMPTS;
    pd_setup_pending      = true;
    __set_PRIMASK(interrupt_mask);
}

bool usb_pd_simulation_is_active(void)
{
    return usb_pd_simulation != USB_PD_SIMULATION_OFF;
}
#endif

/* Both the producer and consumer run in the foreground. Keep recent events if USB cannot drain them. */
static void report_pd_event(const char* event, const char* detail, uint32_t value)
{
    if (diagnostic_count == PD_DIAGNOSTIC_DEPTH)
    {
        diagnostic_head = (diagnostic_head + 1) % PD_DIAGNOSTIC_DEPTH;
        --diagnostic_count;
        ++diagnostic_dropped;
    }
    const unsigned tail = (diagnostic_head + diagnostic_count++) % PD_DIAGNOSTIC_DEPTH;
    diagnostics[tail]   = (pd_diagnostic_t){event, detail, HAL_GetTick(), value};
}

static void report_pd_i2c_error(const char* operation, HAL_StatusTypeDef result)
{
    const uint32_t errors = HAL_I2C_GetError(&usb_pd_i2c_handle);
    const char*    event  = "i2c_error";
    if (result == HAL_BUSY)
    {
        event = "i2c_busy";
    }
    else if (result == HAL_TIMEOUT || (errors & HAL_I2C_ERROR_TIMEOUT) != 0)
    {
        event = "i2c_timeout";
    }
    else if ((errors & HAL_I2C_ERROR_AF) != 0)
    {
        event = "i2c_nack";
    }
    else if ((errors & HAL_I2C_ERROR_BERR) != 0)
    {
        event = "i2c_bus_error";
    }
    else if ((errors & HAL_I2C_ERROR_ARLO) != 0)
    {
        event = "i2c_arbitration_lost";
    }
    else if ((errors & HAL_I2C_ERROR_OVR) != 0)
    {
        event = "i2c_overrun";
    }
    report_pd_event(event, operation, errors);
}

size_t usb_pd_read_diagnostic(char* output, size_t size)
{
    if (diagnostic_count == 0)
    {
        return 0;
    }
    const pd_diagnostic_t event = diagnostics[diagnostic_head];
    const int length = diagnostic_dropped != 0 ? lv_snprintf(output,
                                                             size,
                                                             "#,%lu,USB_PD,diagnostics_dropped,count,%lu\r\n",
                                                             (unsigned long)event.ms,
                                                             (unsigned long)diagnostic_dropped)
                                               : lv_snprintf(output,
                                                             size,
                                                             "#,%lu,USB_PD,%s,%s,%lu\r\n",
                                                             (unsigned long)event.ms,
                                                             event.event,
                                                             event.detail,
                                                             (unsigned long)event.value);
    if (length < 0 || (size_t)length >= size)
    {
        return 0;
    }
    if (diagnostic_dropped != 0)
    {
        diagnostic_dropped = 0;
    }
    else
    {
        diagnostic_head = (diagnostic_head + 1) % PD_DIAGNOSTIC_DEPTH;
        --diagnostic_count;
    }
    return (size_t)length;
}
