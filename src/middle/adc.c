/*
 * Board ADC acquisition on top of the STM32 HAL.
 *
 * Own board channel selection, sampling or DMA coordination, and delivery of coherent raw readings with
 * status. Use b6neo_hardware.h for channel mappings. Keep calibrated engineering units and charger policy in
 * their application modules.
 */

#include "middle/adc.h"

#include <stdbool.h>
#include <stddef.h>

#include "b6neo_hardware.h"
#include "charge_mgnt.h"
#include "init.h"
#include "misc_utils.h"

enum
{
  ADC_SHARED_IRQ_PRIORITY = 1,
  ADC_MUX_SETTLING_PASSES = 100,
  ADC_MUX_SETTLING_SPINS = 8,
  ADC_MUX_SELECT_LOW_BIT = 1,
  ADC_MUX_SELECT_HIGH_BIT = 2,
};

_Static_assert(sizeof(adc_scan_entry_t) == 8, "stock ADC schedule entry size");
_Static_assert(offsetof(adc_scan_progress_t, scaled_result) == 4, "stock ADC result offset");
_Static_assert(offsetof(adc_scan_progress_t, cleared_on_start_08) == 8, "stock ADC cleared halfword offset");
_Static_assert(offsetof(adc_scan_progress_t, adc_channel) == 10, "stock ADC channel offset");

/* Shared stock zero-initialized RAM used by the ADC, charger and calibration routines. */
ADC_HandleTypeDef *const stock_adc1_handle = (ADC_HandleTypeDef *)(uintptr_t)0x20002DDC;
ADC_HandleTypeDef *const stock_adc2_handle = (ADC_HandleTypeDef *)(uintptr_t)0x20002E0C;
adc_scan_progress_t *const stock_adc1_scan_progress = (adc_scan_progress_t *)(uintptr_t)0x200034B8;
uint32_t *const stock_adc1_scaled_results = (uint32_t *)(uintptr_t)0x200034D0;
uint16_t *const stock_adc1_dma_samples = (uint16_t *)(uintptr_t)0x2000350C;
static DMA_HandleTypeDef *const stock_adc1_dma_handle = (DMA_HandleTypeDef *)(uintptr_t)0x20002E3C;

/* Stock schedule at 0x0804065C. Consecutive entries for cells 4–6 repeat the same
 * mux and ADC selection, and output current is sampled three times per scan. */
static const adc_scan_entry_t adc1_scan_schedule[ADC1_SCAN_ENTRY_COUNT] = {
  {.mux_select = 0, .adc_channel = 3,  .result_slot = 0},
  {.mux_select = 0, .adc_channel = 1,  .result_slot = 1},
  {.mux_select = 0, .adc_channel = 2,  .result_slot = ADC1_RESULT_CELL_3},
  {.mux_select = 2, .adc_channel = 2,  .result_slot = 3},
  {.mux_select = 2, .adc_channel = 2,  .result_slot = 3},
  {.mux_select = 2, .adc_channel = 2,  .result_slot = 3},
  {.mux_select = 3, .adc_channel = 2,  .result_slot = 4},
  {.mux_select = 3, .adc_channel = 2,  .result_slot = 4},
  {.mux_select = 3, .adc_channel = 2,  .result_slot = 4},
  {.mux_select = 1, .adc_channel = 2,  .result_slot = 5},
  {.mux_select = 1, .adc_channel = 2,  .result_slot = 5},
  {.mux_select = 1, .adc_channel = 2,  .result_slot = 5},
  {.mux_select = 0, .adc_channel = 4,  .result_slot = ADC1_RESULT_OUTPUT_CURRENT},
  {.mux_select = 0, .adc_channel = 5,  .result_slot = ADC1_RESULT_INPUT_VOLTAGE},
  {.mux_select = 0, .adc_channel = 11, .result_slot = ADC1_RESULT_THERMISTOR},
  {.mux_select = 0, .adc_channel = 7,  .result_slot = ADC1_RESULT_OUTPUT_VOLTAGE},
  {.mux_select = 0, .adc_channel = 4,  .result_slot = ADC1_RESULT_OUTPUT_CURRENT},
  {.mux_select = 0, .adc_channel = 6,  .result_slot = ADC1_RESULT_AUX_ANALOG},
  {.mux_select = 0, .adc_channel = 4,  .result_slot = ADC1_RESULT_OUTPUT_CURRENT},
  {.mux_select = 0, .adc_channel = 10, .result_slot = ADC1_RESULT_POLARITY_SENSE},
};

static void wait_for_adc_mux_settling(uint32_t settling_passes);
static void select_cell_voltage_mux_channel(uint8_t mux_position);

/* 0x0800CB48 - Disable both ADCs, calibrate ADC1 twice, start ADC1 DMA,
 * then calibrate ADC2 twice. The caller starts ADC2 separately. */
void calibrate_adcs_and_start_adc1_dma(void)
{
  __HAL_ADC_DISABLE(stock_adc1_handle);
  __HAL_ADC_DISABLE(stock_adc2_handle);
  if (HAL_ADCEx_Calibration_Start(stock_adc1_handle) != HAL_OK) {
    fatal_error_handler();
  }
  if (HAL_ADCEx_Calibration_Start(stock_adc1_handle) != HAL_OK) {
    fatal_error_handler();
  }
  HAL_ADC_Start_DMA(stock_adc1_handle, (uint32_t *)(void *)stock_adc1_dma_samples,
                    ADC1_DMA_TRANSFER_SAMPLES);
  if (HAL_ADCEx_Calibration_Start(stock_adc2_handle) != HAL_OK) {
    fatal_error_handler();
  }
  if (HAL_ADCEx_Calibration_Start(stock_adc2_handle) != HAL_OK) {
    fatal_error_handler();
  }
}

/* Enable the ADC clocks and analog GPIO, link the ADC1 DMA channel and configure the shared ADC IRQ. */
void HAL_ADC_MspInit(ADC_HandleTypeDef *adc)
{
  GPIO_InitTypeDef analog_pins = { .Mode = GPIO_MODE_ANALOG, .Pull = GPIO_NOPULL };

  if (adc->Instance == B6NEO_SCAN_ADC) {
    __HAL_RCC_ADC1_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    analog_pins.Pin = B6NEO_POLARITY_SENSE_PIN | B6NEO_TEMPERATURE_SENSE_PIN;
    HAL_GPIO_Init(B6NEO_POLARITY_SENSE_PORT, &analog_pins);
    analog_pins.Pin = B6NEO_CELL_1_SENSE_PIN | B6NEO_CELL_2_SENSE_PIN | B6NEO_CELL_MUX_SENSE_PIN |
                      B6NEO_OUTPUT_CURRENT_SENSE_PIN | B6NEO_INPUT_VOLTAGE_SENSE_PIN |
                      B6NEO_AUX_ANALOG_SENSE_PIN | B6NEO_OUTPUT_VOLTAGE_SENSE_PIN;
    HAL_GPIO_Init(B6NEO_CELL_1_SENSE_PORT, &analog_pins);

    stock_adc1_dma_handle->Instance = B6NEO_SCAN_ADC_DMA_CHANNEL;
    stock_adc1_dma_handle->Init = (DMA_InitTypeDef){
      .Direction = DMA_PERIPH_TO_MEMORY,
      .PeriphInc = DMA_PINC_DISABLE,
      .MemInc = DMA_MINC_ENABLE,
      .PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD,
      .MemDataAlignment = DMA_MDATAALIGN_HALFWORD,
      .Mode = DMA_NORMAL,
      .Priority = DMA_PRIORITY_HIGH,
    };
    if (HAL_DMA_Init(stock_adc1_dma_handle) != HAL_OK) {
      fatal_error_handler();
    }
    __HAL_LINKDMA(adc, DMA_Handle, *stock_adc1_dma_handle);
  }
  else if (adc->Instance == B6NEO_FAST_OUTPUT_VOLTAGE_ADC) {
    __HAL_RCC_ADC2_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    analog_pins.Pin = B6NEO_AUX_ANALOG_SENSE_PIN | B6NEO_OUTPUT_VOLTAGE_SENSE_PIN;
    HAL_GPIO_Init(B6NEO_OUTPUT_VOLTAGE_SENSE_PORT, &analog_pins);
  }
  else {
    return;
  }
  HAL_NVIC_SetPriority(ADC1_2_IRQn, ADC_SHARED_IRQ_PRIORITY, ADC_SHARED_IRQ_PRIORITY);
  HAL_NVIC_EnableIRQ(ADC1_2_IRQn);
}

uint16_t average_middle_half_adc_samples(uint16_t *samples, uint8_t sample_count)
{
  if (sample_count < 2) {
    return 0;
  }
  uint32_t middle_samples_sum = 0;
  uint16_t first_middle_index = sample_count / 4u;
  uint16_t past_middle_index = sample_count * 3u / 4u;

  /* Sort in place so the first and last quartiles can be discarded. */
  sort_u16_descending(samples, sample_count);
  for (uint16_t sample_index = first_middle_index; sample_index < past_middle_index; ++sample_index) {
    middle_samples_sum += samples[sample_index];
  }
  return (uint16_t)(middle_samples_sum / (sample_count / 2u));
}

void DMA1_Channel1_IRQHandler(void)
{
  HAL_DMA_IRQHandler(stock_adc1_dma_handle);
}

/* The stock callback always advances the ADC1 scan, regardless of the supplied handle. */
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *adc)
{
  (void)adc;
  process_adc1_scan_and_update_measurements();
}

/* Reprogram rank 1 for the current scan entry and start the next acquisition. */
void configure_and_start_next_adc_sample(ADC_HandleTypeDef *adc, adc_scan_progress_t *scan,
                                        uint32_t sample_time)
{
  const adc_scan_entry_t *entry = &adc1_scan_schedule[scan->entry_index];
  bool use_scan_dma = adc == stock_adc1_handle;

  scan->result_slot = entry->result_slot;
  scan->scaled_result = 0;
  scan->cleared_on_start_08 = 0;
  scan->adc_channel = entry->adc_channel;
  if (use_scan_dma) {
    select_cell_voltage_mux_channel(entry->mux_select);
    if (scan->result_slot > ADC1_RESULT_CELL_3 &&
        scan->entry_index < ADC1_SCAN_FIRST_NON_CELL_ENTRY) {
      wait_for_adc_mux_settling(ADC_MUX_SETTLING_PASSES);
    }
  }
  /* Stock selects the long sample time using the shared ADC1 scan index. */
  ADC_ChannelConfTypeDef channel_config = {
    .Channel = entry->adc_channel,
    .Rank = ADC_REGULAR_RANK_1,
    .SamplingTime = stock_adc1_scan_progress->entry_index < ADC1_SCAN_FIRST_NON_CELL_ENTRY
                  ? ADC_SAMPLETIME_239CYCLES_5 : sample_time,
  };
  HAL_ADC_ConfigChannel(adc, &channel_config);
  if (use_scan_dma) {
    HAL_ADC_Start_DMA(adc, (uint32_t *)(void *)stock_adc1_dma_samples, ADC1_DMA_TRANSFER_SAMPLES);
  }
  else {
    HAL_ADC_Start_IT(adc);
  }
}

static void wait_for_adc_mux_settling(uint32_t settling_passes)
{
  /* Keep the stock countdown observable so optimization retains the settling delay. */
  while (settling_passes-- != 0u) {
    volatile uint32_t spins_remaining = ADC_MUX_SETTLING_SPINS;
    __NOP();
    while (spins_remaining-- != 0u) {
    }
  }
}

static void select_cell_voltage_mux_channel(uint8_t mux_position)
{
  /* The stock writes the high select bit first. */
  HAL_GPIO_WritePin(B6NEO_CELL_MUX_SELECT_PORT, B6NEO_CELL_MUX_SELECT_1_PIN,
                    (mux_position & ADC_MUX_SELECT_HIGH_BIT) ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(B6NEO_CELL_MUX_SELECT_PORT, B6NEO_CELL_MUX_SELECT_0_PIN,
                    (mux_position & ADC_MUX_SELECT_LOW_BIT) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
