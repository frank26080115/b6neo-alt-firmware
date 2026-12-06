/*
 * STM32F103xE core and clock startup.
 *
 * Establish the application vector table and an 8 MHz HSI clock baseline after the bootloader hands off. Once HAL
 * timekeeping is running, use the clock tree inferred from the stock SystemClock_Config.
 */

#include "platform/system_clock.h"

#include "init.h"
#include "platform/memory_layout.h"
#include "stm32f1xx_hal.h"
#include "usb_cli.h"

uint32_t SystemCoreClock;

/* Prescaler shifts used by the HAL clock-frequency helpers. */
const uint8_t AHBPrescTable[16] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 6, 7, 8, 9};
const uint8_t APBPrescTable[8]  = {0, 0, 0, 0, 1, 2, 3, 4};

// -----------------------------------------------------------------------------
// External Declarations
// -----------------------------------------------------------------------------

extern const uint32_t __vector_table[];

// -----------------------------------------------------------------------------
// Clock Startup
// -----------------------------------------------------------------------------

void SystemInit(void)
{
#if B6NEO_MEMORY_TRACE
    /* Reset_Handler has masked interrupts. Fill only the stack below this frame. */
    const uintptr_t live_stack = __get_MSP();
    for (uintptr_t address = (uintptr_t)&__stack_limit; address < live_stack; address += sizeof(uint32_t))
    {
        *(volatile uint32_t*)address = B6NEO_STACK_TRACE_PATTERN;
    }
#endif

    /* Clear inherited interrupt and sleep state before startup unmasks IRQs. */
    SCB->VTOR = (uint32_t)(uintptr_t)__vector_table;
    __DSB();
    __ISB();

    SysTick->CTRL = 0;
    SCB->SCR      = 0;
    NVIC->ICER[0] = UINT32_MAX;
    NVIC->ICER[1] = 0x0FFFFFFFu;
    NVIC->ICPR[0] = UINT32_MAX;
    NVIC->ICPR[1] = 0x0FFFFFFFu;
    SCB->ICSR     = SCB_ICSR_PENDSTCLR_Msk | SCB_ICSR_PENDSVCLR_Msk;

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

/* The application and CDC bring-up use the same 72 MHz clock tree. */
void SystemClock_Config(void)
{
    if (!system_clock_configure_usb())
    {
        fatal_error_handler();
    }
}
bool system_clock_configure_usb(void)
{
    RCC_OscInitTypeDef oscillator = {
        .OscillatorType = RCC_OSCILLATORTYPE_HSE,
        .HSEState       = RCC_HSE_ON,
        .HSEPredivValue = RCC_HSE_PREDIV_DIV1,
        .PLL =
            {
                .PLLState  = RCC_PLL_ON,
                .PLLSource = RCC_PLLSOURCE_HSE,
                .PLLMUL    = RCC_PLL_MUL9,
            },
    };
    RCC_ClkInitTypeDef clocks = {
        .ClockType      = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2,
        .SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK,
        .AHBCLKDivider  = RCC_SYSCLK_DIV1,
        .APB1CLKDivider = RCC_HCLK_DIV2,
        .APB2CLKDivider = RCC_HCLK_DIV1,
    };
    RCC_PeriphCLKInitTypeDef peripherals = {
        .PeriphClockSelection = RCC_PERIPHCLK_USB | RCC_PERIPHCLK_ADC,
        .UsbClockSelection    = RCC_USBCLKSOURCE_PLL_DIV1_5,
        .AdcClockSelection    = RCC_ADCPCLK2_DIV6,
    };

    return HAL_RCC_OscConfig(&oscillator) == HAL_OK && HAL_RCC_ClockConfig(&clocks, FLASH_LATENCY_2) == HAL_OK &&
           HAL_RCCEx_PeriphCLKConfig(&peripherals) == HAL_OK;
}
