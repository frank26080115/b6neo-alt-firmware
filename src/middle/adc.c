/* Board ADC acquisition on top of the STM32 HAL. Own board channel selection, sampling or DMA coordination, and
 * delivery of coherent raw readings with status. Use b6neo_hardware.h for channel mappings. Keep calibrated engineering
 * units and charger policy in their application modules. */

#include "middle/adc.h"
#include "debug_fault_log.h"
#include "charge_mgnt.h"
#include "middle/board_outputs.h"

#include <stdbool.h>

#include "b6neo_hardware.h"
#include "charge_mgnt.h"
#include "init.h"
#include "middle/pwm.h"

enum
{
    ADC1_DMA_WARMUP_SAMPLES   = 4,
    ADC1_DMA_FILTER_SAMPLES   = 32,
    ADC1_DMA_TRANSFER_SAMPLES = ADC1_DMA_WARMUP_SAMPLES + ADC1_DMA_FILTER_SAMPLES,
    ADC_SHARED_IRQ_PRIORITY   = 1,
    ADC_MUX_SETTLING_PASSES   = 100,
    ADC_MUX_SETTLING_SPINS    = 8,
    ADC_MUX_SELECT_LOW_BIT    = 1,
    ADC_MUX_SELECT_HIGH_BIT   = 2,
    /* The conversion time of a full scan is about 12 ms at 12 MHz. */
    ADC1_FULL_SCAN_TIMEOUT_MS  = 50,
    ADC2_CONVERSION_TIMEOUT_MS = 5,
};

_Static_assert(ADC1_RESULT_CELL_6 - ADC1_RESULT_CELL_1 + 1 == B6NEO_MAX_BALANCE_CELLS,
               "ADC1 cell result slots must be contiguous");

/* Eight-byte stock ADC scan table entry at 0x0804065C. */
typedef struct
{
    uint8_t mux_select;
    uint8_t reserved_01[3];
    uint8_t adc_channel;
    uint8_t result_slot;
    uint8_t reserved_06[2];
} adc_scan_entry_t;

_Static_assert(sizeof(adc_scan_entry_t) == 8, "stock ADC schedule entry size");

/* HAL initializes these handles for the board peripherals in init.c. */
ADC_HandleTypeDef        scan_adc;
ADC_HandleTypeDef        fast_output_voltage_adc;
static DMA_HandleTypeDef scan_adc_dma;
adc_scan_progress_t      adc1_scan_progress;
static volatile uint32_t adc1_scaled_results[ADC1_RESULT_COUNT];
_Alignas(uint32_t) static uint16_t adc1_dma_samples[ADC1_DMA_TRANSFER_SAMPLES];
static volatile uint16_t adc1_latest_scan_samples[ADC1_SCAN_ENTRY_COUNT];
static volatile uint16_t adc2_last_output_voltage_raw_count;
static uint32_t          adc2_last_conversion_tick_ms;
static volatile bool     adc2_timeout_latched;
static volatile uint32_t adc1_last_full_scan_tick_ms;
static volatile bool     adc1_full_scan_received;
static volatile bool     adc_fault_latched;
static volatile uint32_t adc1_startup_seed;
#if B6NEO_DEBUG
/* The ta_* bench commands intentionally feed simulated counts into live feedback and protection, including ADC2. */
volatile int16_t         adc_simulated_readings[ADC_SIMULATED_RESULT_COUNT];
static int16_t           staged_readings[ADC_SIMULATED_RESULT_COUNT];
static volatile bool     staging, apply_pending;
static uint32_t          apply_started_ms, frame_id;
static uint16_t          apply_delay_ms;
static volatile unsigned stalled_adc;

bool debug_adc_stage(void)
{
    if (!board_outputs_are_simulated() || apply_pending)
    {
        return false;
    }
    for (unsigned slot = 0; slot < ADC_SIMULATED_RESULT_COUNT; ++slot)
    {
        staged_readings[slot] = adc_simulated_readings[slot];
    }
    staging = true;
    return true;
}

bool debug_adc_apply(uint16_t delay_ms)
{
    if (!staging || apply_pending)
    {
        return false;
    }
    apply_started_ms = HAL_GetTick();
    apply_delay_ms   = delay_ms;
    apply_pending    = true;
    return true;
}

bool debug_adc_set(unsigned slot, int16_t value)
{
    if (apply_pending)
    {
        return false;
    }
    if (staging)
    {
        staged_readings[slot] = value;
    }
    else
    {
        adc_simulated_readings[slot] = value;
    }
    return true;
}

void debug_adc_tick(void)
{
    if (apply_pending && HAL_GetTick() - apply_started_ms >= apply_delay_ms)
    {
        const uint32_t mask = __get_PRIMASK();
        __disable_irq();
        for (unsigned slot = 0; slot < ADC_SIMULATED_RESULT_COUNT; ++slot)
        {
            adc_simulated_readings[slot] = staged_readings[slot];
        }
        staging       = false;
        apply_pending = false;
        debug_trace_event(DEBUG_TRACE_ADC_APPLIED, ++frame_id);
        __set_PRIMASK(mask);
    }
}

bool debug_adc_stall(unsigned adc)
{
    if (!board_outputs_are_simulated() || stalled_adc != 0 || (adc != 1 && adc != 2))
    {
        return false;
    }
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    stalled_adc = adc;
    debug_trace_event(DEBUG_TRACE_ADC_STALL, adc);
    debug_trace_event(DEBUG_TRACE_ADC_LAST_FRESH_MS,
                      adc == 1 ? adc1_last_full_scan_tick_ms : adc2_last_conversion_tick_ms);
    __set_PRIMASK(irq_mask);
    return true;
}
#endif

/* Stock schedule at 0x0804065C. Consecutive entries for cells 4–6 repeat the same mux and ADC selection, and output
 * current is sampled three times per scan. */
static const adc_scan_entry_t adc1_scan_schedule[ADC1_SCAN_ENTRY_COUNT] = {
    {.mux_select = 0, .adc_channel = 3, .result_slot = ADC1_RESULT_CELL_1},
    {.mux_select = 0, .adc_channel = 1, .result_slot = ADC1_RESULT_CELL_2},
    {.mux_select = 0, .adc_channel = 2, .result_slot = ADC1_RESULT_CELL_3},
    {.mux_select = 2, .adc_channel = 2, .result_slot = ADC1_RESULT_CELL_4},
    {.mux_select = 2, .adc_channel = 2, .result_slot = ADC1_RESULT_CELL_4},
    {.mux_select = 2, .adc_channel = 2, .result_slot = ADC1_RESULT_CELL_4},
    {.mux_select = 3, .adc_channel = 2, .result_slot = ADC1_RESULT_CELL_5},
    {.mux_select = 3, .adc_channel = 2, .result_slot = ADC1_RESULT_CELL_5},
    {.mux_select = 3, .adc_channel = 2, .result_slot = ADC1_RESULT_CELL_5},
    {.mux_select = 1, .adc_channel = 2, .result_slot = ADC1_RESULT_CELL_6},
    {.mux_select = 1, .adc_channel = 2, .result_slot = ADC1_RESULT_CELL_6},
    {.mux_select = 1, .adc_channel = 2, .result_slot = ADC1_RESULT_CELL_6},
    {.mux_select = 0, .adc_channel = 4, .result_slot = ADC1_RESULT_OUTPUT_CURRENT},
    {.mux_select = 0, .adc_channel = 5, .result_slot = ADC1_RESULT_INPUT_VOLTAGE},
    {.mux_select = 0, .adc_channel = 11, .result_slot = ADC1_RESULT_THERMISTOR},
    {.mux_select = 0, .adc_channel = 7, .result_slot = ADC1_RESULT_OUTPUT_VOLTAGE},
    {.mux_select = 0, .adc_channel = 4, .result_slot = ADC1_RESULT_OUTPUT_CURRENT},
    {.mux_select = 0, .adc_channel = 6, .result_slot = ADC1_RESULT_AUX_ANALOG},
    {.mux_select = 0, .adc_channel = 4, .result_slot = ADC1_RESULT_OUTPUT_CURRENT},
    {.mux_select = 0, .adc_channel = 10, .result_slot = ADC1_RESULT_POLARITY_SENSE},
};

static void     wait_for_adc_mux_settling(uint32_t settling_passes);
static void     select_cell_voltage_mux_channel(uint8_t mux_position);
static uint16_t average_middle_half_adc_samples(uint16_t* samples, uint8_t sample_count);
static void     sort_u16_descending(uint16_t* samples, uint16_t sample_count);
static void     latch_adc_acquisition_fault(void);

/* 0x0800CB48 - Calibrate both ADCs before starting the scan and fast voltage monitor. */
void calibrate_and_start_board_adcs(void)
{
#if B6NEO_DEBUG
    for (unsigned slot = 0; slot < ADC_SIMULATED_RESULT_COUNT; ++slot)
    {
        adc_simulated_readings[slot] = -1;
    }
#endif

    __HAL_ADC_DISABLE(&scan_adc);
    __HAL_ADC_DISABLE(&fast_output_voltage_adc);
    if (HAL_ADCEx_Calibration_Start(&scan_adc) != HAL_OK || HAL_ADCEx_Calibration_Start(&scan_adc) != HAL_OK ||
        HAL_ADCEx_Calibration_Start(&fast_output_voltage_adc) != HAL_OK ||
        HAL_ADCEx_Calibration_Start(&fast_output_voltage_adc) != HAL_OK ||
        HAL_ADC_Start(&fast_output_voltage_adc) != HAL_OK)
    {
        latch_adc_acquisition_fault();
        return;
    }

    adc1_last_full_scan_tick_ms  = HAL_GetTick();
    adc2_last_conversion_tick_ms = adc1_last_full_scan_tick_ms;
    start_next_adc1_sample();
}

// -----------------------------------------------------------------------------
// ADC1 Scan and DMA Handling
// -----------------------------------------------------------------------------

void adc1_finish_current_batch(bool publish_result)
{
    /* Exclude warm-up conversions and preserve the stock 16x result scale. */
    const uint16_t mean_count =
        average_middle_half_adc_samples(&adc1_dma_samples[ADC1_DMA_WARMUP_SAMPLES], ADC1_DMA_FILTER_SAMPLES);
    if (publish_result)
    {
        adc1_scaled_results[adc1_scan_progress.result_slot] = (uint32_t)mean_count << 4;
    }
}

void DMA1_Channel1_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&scan_adc_dma);
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef* adc)
{
    if (adc == &scan_adc && !adc_fault_latched
#if B6NEO_DEBUG
        && stalled_adc != 1
#endif
    )
    {
        const uint8_t  channel                                   = adc1_scan_progress.adc_channel;
        const uint16_t raw_sample                                = adc1_dma_samples[ADC1_DMA_WARMUP_SAMPLES];
        adc1_latest_scan_samples[adc1_scan_progress.entry_index] = raw_sample;
        if (!adc1_full_scan_received && channel != B6NEO_CELL_MUX_SENSE_CHANNEL)
        {
            /* Before filtering, store one raw bit per ADC channel from the first scan. */
            const uint32_t lsb = raw_sample & 1u;
            adc1_startup_seed  = (adc1_startup_seed & ~(1u << channel)) | (lsb << channel);
        }
        const bool full_scan_complete = adc1_scan_progress.entry_index == ADC1_SCAN_ENTRY_COUNT - 1;
        process_adc1_scan_and_update_measurements();
        if (full_scan_complete && !adc_fault_latched)
        {
            adc1_last_full_scan_tick_ms = HAL_GetTick();
            adc1_full_scan_received     = true;
        }
    }
}

void HAL_ADC_ErrorCallback(ADC_HandleTypeDef* adc)
{
    if (adc == &scan_adc || adc == &fast_output_voltage_adc)
    {
        latch_adc_acquisition_fault();
    }
}

/* Reprogram rank 1 for the current scan entry and start the next acquisition. */
void start_next_adc1_sample(void)
{
    adc_scan_progress_t*    scan  = &adc1_scan_progress;
    const adc_scan_entry_t* entry = &adc1_scan_schedule[scan->entry_index];

    scan->result_slot = entry->result_slot;
    scan->adc_channel = entry->adc_channel;
    select_cell_voltage_mux_channel(entry->mux_select);
    if (scan->result_slot > ADC1_RESULT_CELL_3 && scan->entry_index < ADC1_SCAN_FIRST_NON_CELL_ENTRY)
    {
        wait_for_adc_mux_settling(ADC_MUX_SETTLING_PASSES);
    }
    ADC_ChannelConfTypeDef channel_config = {
        .Channel = entry->adc_channel,
        .Rank    = ADC_REGULAR_RANK_1,
        .SamplingTime =
            scan->entry_index < ADC1_SCAN_FIRST_NON_CELL_ENTRY ? ADC_SAMPLETIME_239CYCLES_5 : ADC_SAMPLETIME_71CYCLES_5,
    };
    /* ADC must still be enabled after calibration. Waiting for it inside the DMA IRQ would block SysTick. The HAL also
     * discards the DMA start status. */
    if (ADC_IS_ENABLE(&scan_adc) == RESET || HAL_ADC_ConfigChannel(&scan_adc, &channel_config) != HAL_OK ||
        HAL_DMA_GetState(&scan_adc_dma) != HAL_DMA_STATE_READY ||
        HAL_ADC_Start_DMA(&scan_adc, (uint32_t*)(void*)adc1_dma_samples, ADC1_DMA_TRANSFER_SAMPLES) != HAL_OK)
    {
        latch_adc_acquisition_fault();
    }
}

// -----------------------------------------------------------------------------
// Sample Readback and Watchdogs
// -----------------------------------------------------------------------------

bool service_adc_scan_watchdog(void)
{
    /* Exclude the DMA callback while checking the deadline and latching a fault. */
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    if (!adc_fault_latched && HAL_GetTick() - adc1_last_full_scan_tick_ms >= ADC1_FULL_SCAN_TIMEOUT_MS)
    {
        latch_adc_acquisition_fault();
    }
    __set_PRIMASK(interrupt_mask);
    return !adc_fault_latched;
}

bool adc_acquisition_fault_latched(void)
{
    return adc_fault_latched;
}

bool adc_scan_is_ready(void)
{
    return adc1_full_scan_received && !adc_fault_latched;
}

uint32_t adc1_get_scaled_result(adc1_result_slot_t slot)
{
#if B6NEO_DEBUG
    const int16_t simulated = adc_simulated_readings[slot];
    return simulated < 0 ? adc1_scaled_results[slot] : (uint32_t)simulated << 4;
#else
    return adc1_scaled_results[slot];
#endif
}

uint16_t adc1_get_scan_raw_count(unsigned entry_index)
{
#if B6NEO_DEBUG
    const unsigned slot      = adc1_scan_schedule[entry_index].result_slot;
    const int16_t  simulated = adc_simulated_readings[slot];
    return simulated < 0 ? adc1_latest_scan_samples[entry_index] : (uint16_t)simulated;
#else
    return adc1_latest_scan_samples[entry_index];
#endif
}

uint16_t adc2_get_output_voltage_raw_count(void)
{
    if (__HAL_ADC_GET_FLAG(&fast_output_voltage_adc, ADC_FLAG_EOC)
#if B6NEO_DEBUG
        && stalled_adc != 2
#endif
    )
    {
        /* Reading ADC_DR clears EOC. A separate clear could discard the next conversion. */
        adc2_last_output_voltage_raw_count = (uint16_t)HAL_ADC_GetValue(&fast_output_voltage_adc);
        adc2_last_conversion_tick_ms       = HAL_GetTick();
    }
    return adc2_get_last_output_voltage_raw_count();
}

bool service_adc2_watchdog(void)
{
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    if (!adc_fault_latched && HAL_GetTick() - adc2_last_conversion_tick_ms >= ADC2_CONVERSION_TIMEOUT_MS)
    {
        adc2_timeout_latched = true;
        latch_adc_acquisition_fault();
    }
    __set_PRIMASK(interrupt_mask);
    return !adc2_timeout_latched;
}

bool adc2_timeout_is_latched(void)
{
    return adc2_timeout_latched;
}

uint16_t adc2_get_last_output_voltage_raw_count(void)
{
#if B6NEO_DEBUG
    const int16_t simulated = adc_simulated_readings[ADC_SIMULATED_ADC2_OUTPUT_VOLTAGE];
    return simulated < 0 ? adc2_last_output_voltage_raw_count : (uint16_t)simulated;
#else
    return adc2_last_output_voltage_raw_count;
#endif
}

uint32_t adc_get_startup_seed(void)
{
    return adc1_startup_seed;
}

// -----------------------------------------------------------------------------
// Peripheral Setup
// -----------------------------------------------------------------------------

/* Enable the ADC clocks and analog GPIO, link the ADC1 DMA channel and configure the shared ADC IRQ. */
void HAL_ADC_MspInit(ADC_HandleTypeDef* adc)
{
    GPIO_InitTypeDef analog_pins = {.Mode = GPIO_MODE_ANALOG, .Pull = GPIO_NOPULL};

    if (adc->Instance == B6NEO_SCAN_ADC)
    {
        __HAL_RCC_ADC1_CLK_ENABLE();
        __HAL_RCC_GPIOC_CLK_ENABLE();
        __HAL_RCC_GPIOA_CLK_ENABLE();
        analog_pins.Pin = B6NEO_POLARITY_SENSE_PIN | B6NEO_TEMPERATURE_SENSE_PIN;
        HAL_GPIO_Init(B6NEO_POLARITY_SENSE_PORT, &analog_pins);
        analog_pins.Pin = B6NEO_CELL_1_SENSE_PIN | B6NEO_CELL_2_SENSE_PIN | B6NEO_CELL_MUX_SENSE_PIN |
                          B6NEO_OUTPUT_CURRENT_SENSE_PIN | B6NEO_INPUT_VOLTAGE_SENSE_PIN | B6NEO_AUX_ANALOG_SENSE_PIN |
                          B6NEO_OUTPUT_VOLTAGE_SENSE_PIN;
        HAL_GPIO_Init(B6NEO_CELL_1_SENSE_PORT, &analog_pins);

        scan_adc_dma.Instance = B6NEO_SCAN_ADC_DMA_CHANNEL;
        scan_adc_dma.Init     = (DMA_InitTypeDef){
            .Direction           = DMA_PERIPH_TO_MEMORY,
            .PeriphInc           = DMA_PINC_DISABLE,
            .MemInc              = DMA_MINC_ENABLE,
            .PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD,
            .MemDataAlignment    = DMA_MDATAALIGN_HALFWORD,
            .Mode                = DMA_NORMAL,
            .Priority            = DMA_PRIORITY_HIGH,
        };
        if (HAL_DMA_Init(&scan_adc_dma) != HAL_OK)
        {
            fatal_error_handler();
        }
        __HAL_LINKDMA(adc, DMA_Handle, scan_adc_dma);
    }
    else if (adc->Instance == B6NEO_FAST_OUTPUT_VOLTAGE_ADC)
    {
        __HAL_RCC_ADC2_CLK_ENABLE();
        __HAL_RCC_GPIOA_CLK_ENABLE();
        analog_pins.Pin = B6NEO_AUX_ANALOG_SENSE_PIN | B6NEO_OUTPUT_VOLTAGE_SENSE_PIN;
        HAL_GPIO_Init(B6NEO_OUTPUT_VOLTAGE_SENSE_PORT, &analog_pins);
    }
    else
    {
        return;
    }
    HAL_NVIC_SetPriority(ADC1_2_IRQn, ADC_SHARED_IRQ_PRIORITY, ADC_SHARED_IRQ_PRIORITY);
    HAL_NVIC_EnableIRQ(ADC1_2_IRQn);
}

// -----------------------------------------------------------------------------
// Supporting Functions
// -----------------------------------------------------------------------------

static uint16_t average_middle_half_adc_samples(uint16_t* samples, uint8_t sample_count)
{
    if (sample_count < 2)
    {
        return 0;
    }
    uint32_t middle_samples_sum = 0;
    uint16_t first_middle_index = sample_count / 4u;
    uint16_t past_middle_index  = sample_count * 3u / 4u;

    /* Sort in place so the first and last quartiles can be discarded. */
    sort_u16_descending(samples, sample_count);
    for (uint16_t sample_index = first_middle_index; sample_index < past_middle_index; ++sample_index)
    {
        middle_samples_sum += samples[sample_index];
    }
    return (uint16_t)(middle_samples_sum / (sample_count / 2u));
}

static void latch_adc_acquisition_fault(void)
{
#if B6NEO_DEBUG
    if (!adc_fault_latched)
    {
        debug_capture_fault(adc2_timeout_latched ? CHARGER_FAULT_ADC2_TIMEOUT : CHARGER_FAULT_ADC_ACQUISITION);
    }
#endif
    adc_fault_latched = true;
    disable_pb5_and_clear_output_pwm();
    stop_output_pwm_channels();
    set_balance_discharge_mask(0);
}

static void wait_for_adc_mux_settling(uint32_t settling_passes)
{
    /* Keep the stock countdown observable so optimization retains the settling delay. */
    while (settling_passes-- != 0u)
    {
        volatile uint32_t spins_remaining = ADC_MUX_SETTLING_SPINS;
        __NOP();
        while (spins_remaining-- != 0u)
        {
        }
    }
}

static void select_cell_voltage_mux_channel(uint8_t mux_position)
{
    /* The stock writes the high select bit first. */
    HAL_GPIO_WritePin(B6NEO_CELL_MUX_SELECT_PORT,
                      B6NEO_CELL_MUX_SELECT_1_PIN,
                      (mux_position & ADC_MUX_SELECT_HIGH_BIT) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(B6NEO_CELL_MUX_SELECT_PORT,
                      B6NEO_CELL_MUX_SELECT_0_PIN,
                      (mux_position & ADC_MUX_SELECT_LOW_BIT) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/* Sort unsigned 16-bit values in descending order for the ADC filter. */
static void sort_u16_descending(uint16_t* samples, uint16_t sample_count)
{
    for (uint16_t unsorted_count = sample_count; unsorted_count > 1; --unsorted_count)
    {
        for (uint16_t index = 0; index + 1 < unsorted_count; ++index)
        {
            if (samples[index] < samples[index + 1])
            {
                uint16_t smaller_sample = samples[index];
                samples[index]          = samples[index + 1];
                samples[index + 1]      = smaller_sample;
            }
        }
    }
}
