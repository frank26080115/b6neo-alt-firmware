/*
 * STM32F103xE core and clock startup.
 *
 * Establish the application vector table and an 8 MHz HSI clock baseline after
 * the bootloader hands off. Once HAL timekeeping is running, use the clock
 * tree inferred from the stock SystemClock_Config.
 */

#include "platform/system_clock.h"

#include "stm32f1xx_hal.h"

extern const uint32_t __vector_table[];

uint32_t SystemCoreClock;

/* Prescaler shifts used by the HAL clock-frequency helpers. */
const uint8_t AHBPrescTable[16] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 6, 7, 8, 9};
const uint8_t APBPrescTable[8] = {0, 0, 0, 0, 1, 2, 3, 4};

void SystemInit(void)
{
    /* Clear inherited interrupt and sleep state before startup unmasks IRQs. */
    SCB->VTOR = (uint32_t)(uintptr_t)__vector_table;
    __DSB();
    __ISB();

    SysTick->CTRL = 0;
    SCB->SCR = 0;
    NVIC->ICER[0] = UINT32_MAX;
    NVIC->ICER[1] = 0x0FFFFFFFu;
    NVIC->ICPR[0] = UINT32_MAX;
    NVIC->ICPR[1] = 0x0FFFFFFFu;
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk | SCB_ICSR_PENDSVCLR_Msk;

    /* Switch to the ready HSI before setting AHB and APB prescalers to /1. */
    SET_BIT(RCC->CR, RCC_CR_HSION);
    while ((RCC->CR & RCC_CR_HSIRDY) == 0)
    {
    }

    CLEAR_BIT(RCC->CFGR, RCC_CFGR_SW);
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSI)
    {
    }

    CLEAR_BIT(RCC->CFGR, RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
    SystemCoreClock = HSI_VALUE;
}

bool system_clock_configure_usb(void)
{
    RCC_OscInitTypeDef oscillator = {
        .OscillatorType = RCC_OSCILLATORTYPE_HSE,
        .HSEState = RCC_HSE_ON,
        .HSEPredivValue = RCC_HSE_PREDIV_DIV1,
        .PLL = {
            .PLLState = RCC_PLL_ON,
            .PLLSource = RCC_PLLSOURCE_HSE,
            .PLLMUL = RCC_PLL_MUL9,
        },
    };
    RCC_ClkInitTypeDef clocks = {
        .ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                     RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2,
        .SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK,
        .AHBCLKDivider = RCC_SYSCLK_DIV1,
        .APB1CLKDivider = RCC_HCLK_DIV2,
        .APB2CLKDivider = RCC_HCLK_DIV1,
    };
    RCC_PeriphCLKInitTypeDef peripherals = {
        .PeriphClockSelection = RCC_PERIPHCLK_USB | RCC_PERIPHCLK_ADC,
        .UsbClockSelection = RCC_USBCLKSOURCE_PLL_DIV1_5,
        .AdcClockSelection = RCC_ADCPCLK2_DIV6,
    };

    return HAL_RCC_OscConfig(&oscillator) == HAL_OK &&
           HAL_RCC_ClockConfig(&clocks, FLASH_LATENCY_2) == HAL_OK &&
           HAL_RCCEx_PeriphCLKConfig(&peripherals) == HAL_OK;
}

/* Stock v2.17 routines retained for porting review. */

void SystemClock_Config(void)

{
  HAL_StatusTypeDef clock_status;
  undefined4 local_58 [2];
  undefined4 local_50;
  undefined4 local_44;
  undefined4 local_40;
  undefined4 local_3c;
  undefined4 local_38;
  undefined4 local_34;
  undefined4 local_30;
  undefined4 local_2c;
  undefined4 local_28;
  undefined4 local_24;
  undefined4 local_1c;
  undefined4 local_10;
  undefined4 local_c;
  undefined4 local_8;

  zero_memory_bytes(&local_2c,0x28);
  zero_memory_bytes(&local_40,0x14);
  zero_memory_bytes(local_58,0x18);
  local_2c = 1;
  local_28 = 0x10000;
  local_24 = 0;
  local_1c = 1;
  local_10 = 2;
  local_c = 0x10000;
  local_8 = 0x1c0000;
  clock_status = HAL_RCC_OscConfig(&local_2c);
  if (clock_status != HAL_OK) {
    fatal_error_handler();
  }
  local_40 = 0xf;
  local_3c = 2;
  local_38 = 0;
  local_34 = 0x400;
  local_30 = 0;
  clock_status = HAL_RCC_ClockConfig(&local_40,2);
  if (clock_status != HAL_OK) {
    fatal_error_handler();
  }
  local_58[0] = 0x12;
  local_50 = 0x8000;
  local_44 = 0;
  clock_status = HAL_RCCEx_PeriphCLKConfig(local_58);
  if (clock_status != HAL_OK) {
    fatal_error_handler();
  }
  return;
}
