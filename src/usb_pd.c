/*
 * USB-C Power Delivery input policy.
 *
 * Own the external PD controller's register protocol, capability negotiation, and input status and fault reporting.
 * Use middle/i2c.c for bus transactions. Publish the available input budget for charge management and review behavior
 * when the source disconnects or renegotiates.
 */

#include "usb_pd.h"

#include <stddef.h>

#include "b6neo_hardware.h"
#include "middle/board_outputs.h"
#include "middle/i2c.h"
#include "stm32f1xx_hal.h"

enum
{
    USB_PD_FIRST_STATUS_REGISTER  = 0x00,
    USB_PD_CONTROL_REGISTER       = 0x20,
    USB_PD_STATUS_READ_LENGTH     = USB_PD_CONTROL_REGISTER + 1,
    USB_PD_HAL_ADDRESS            = B6NEO_USB_PD_I2C_ADDRESS_7BIT << 1,
    USB_PD_I2C_TIMEOUT_MS         = 1000,
    USB_PD_STATUS_MAX_AGE_MS      = 750, /* Two 300 ms polls plus scheduling margin. */
    USB_PD_INPUT_STATUS_BIT       = 0x01,
    DC_INPUT_STARTUP_SAMPLE_COUNT = 20,
    DC_INPUT_STARTUP_DELAY_MS     = 2000,
    DC_INPUT_LOW_MARGIN_MV        = 2000,
    DC_INPUT_OUT_OF_RANGE_LIMIT   = 10,
    DC_INPUT_OUT_OF_RANGE_RELOAD  = 5,
};

/* Zero-initialized stock SRAM at 0x20003F5A. */
usb_pd_input_status_t usb_pd_input_status;

/* The foreground and startup latch the low result byte at 0x20000180/81. */
uint8_t usb_pd_setup_result;
uint8_t usb_pd_poll_result;
uint8_t usb_pd_source_active; /* Stock RAM 0x20002B2B. */

/* Stock SRAM at 0x20003F38. Setup and polling share the control byte. */
static uint8_t           pd_register_cache[USB_PD_STATUS_READ_LENGTH];
static volatile bool     pd_status_received;
static volatile uint32_t last_pd_status_ms;
static uint8_t           dc_input_startup_samples_remaining = DC_INPUT_STARTUP_SAMPLE_COUNT; /* 0x20000170 */
static uint8_t           dc_input_out_of_range_count;                                        /* 0x20000183 */

#if B6NEO_DEBUG
static volatile usb_pd_simulation_t usb_pd_simulation;
#endif

/*
 * Stock v2.17 decompilation for porting review. The teardown suggests a Southchip SC2021A. The register
 *
 * behavior below comes from the stock image. See docs/reverse-engineering-notes.md.
 *
 * Read 33 bytes from register 0x00 at I2C address 0x21 (HAL address 0x42). Both writes and the read use 8-bit register
 * addresses and a 1000 ms timeout. After the 12-byte setup write succeeds, update cached raw_status[0x20] in place and
 * write that byte to register 0x20. Keep the three bit updates in order and retain the other bits from the cache.
 *
 * The foreground loop polls every 300 HAL ticks when setup has succeeded.
 *
 * When setup has failed it deinitializes I2C1, calls reinitialize_usb_pd_i2c to reinitialize the bus at 100 kHz, then
 * retries setup. A poll failure is stored separately and leaves the decoded status alone. The 100-tick power and
 * protection service updates
 *
 * source state using both status bytes and the measured input voltage.
 *
 * Both I2C routines return the HAL result in r0. The stock callers store its low byte and leave the unrelated r1 value
 * alone.
 */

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

static bool pd_status_is_fresh(void);

// -----------------------------------------------------------------------------
// PD Controller and Input Policy
// -----------------------------------------------------------------------------

/* 0x08018ED0 - Write the USB-C input controller setup block and control byte. */
HAL_StatusTypeDef configure_usb_pd_input_controller(void)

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
    return i2c_result;
}

/* 0x080144E8 - Poll 33 bytes at register 0x00, I2C target 0x21. The controller part is unresolved. The contract
 * voltage and current are confirmed by their use in the display and output power budget. */
HAL_StatusTypeDef poll_usb_pd_input_status(void)

{
#if B6NEO_DEBUG
    if (usb_pd_simulation_is_active())
    {
        return HAL_OK;
    }
#endif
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
    return i2c_result;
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
    }
    else
    {
        usb_pd_source_active                          = 0;
        STOCK_PRIMARY_SETTINGS.fields.pd_input_active = 0;
        settings->fields.input_source_status          = INPUT_SOURCE_DC_OR_UNDETECTED;
    }

    if (usb_pd_reports_dc_input() && HAL_GetTick() > DC_INPUT_STARTUP_DELAY_MS &&
        dc_input_startup_samples_remaining == 0)
    {
        if (input->input_voltage_mv <= B6NEO_DC_INPUT_MAXIMUM_MV &&
            input->input_voltage_mv >= settings->fields.input_cutoff_mv)
        {
            if (dc_input_out_of_range_count == 0)
            {
                /* A valid reading clears the generic DC faults after the debounce winds down. */
                if (input->fault_code == CHARGER_FAULT_DC_INPUT_TOO_HIGH ||
                    input->fault_code == CHARGER_FAULT_DC_INPUT_TOO_LOW)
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
                    input->fault_code = CHARGER_FAULT_MAXIMUM_INPUT_VOLTAGE;
                }
                else if (input->input_voltage_mv < settings->fields.input_cutoff_mv)
                {
                    input->fault_code = CHARGER_FAULT_MINIMUM_INPUT_VOLTAGE;
                }
                /* Keep the separate active-task check and its unsigned margin. */
                else if (input->input_voltage_mv <
                             settings->fields.input_cutoff_mv - (uint32_t)DC_INPUT_LOW_MARGIN_MV &&
                         STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE)
                {
                    input->fault_code = CHARGER_FAULT_DC_INPUT_TOO_LOW;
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
           (usb_pd_input_status.status_reg_10 & USB_PD_INPUT_STATUS_BIT) != 0 &&
           (usb_pd_input_status.status_reg_11 & USB_PD_INPUT_STATUS_BIT) != 0 &&
           usb_pd_input_status.contract_voltage_mv != 0 && usb_pd_input_status.contract_current_ma != 0;
}

bool usb_pd_reports_dc_input(void)
{
    /* Missing or partial controller reports cannot confirm a DC source. */
    return pd_status_is_fresh() &&
           ((usb_pd_input_status.status_reg_10 | usb_pd_input_status.status_reg_11) & USB_PD_INPUT_STATUS_BIT) == 0;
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
    usb_pd_simulation  = mode;
    pd_status_received = false;
    __set_PRIMASK(interrupt_mask);
}

bool usb_pd_simulation_is_active(void)
{
    return usb_pd_simulation != USB_PD_SIMULATION_OFF;
}
#endif
