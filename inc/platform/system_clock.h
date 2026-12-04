#ifndef B6NEO_PLATFORM_SYSTEM_CLOCK_H
#define B6NEO_PLATFORM_SYSTEM_CLOCK_H

#include <stdbool.h>
#include <stdint.h>

/* Current core clock in Hz, established by SystemInit. */
extern uint32_t SystemCoreClock;

/* Called by Reset_Handler after initializing SRAM and before enabling IRQs. */
void SystemInit(void);

/* Called after HAL_Init to switch to the HSE PLL and supply the USB clock. */
bool system_clock_configure_usb(void);
void SystemClock_Config(void);

#endif /* B6NEO_PLATFORM_SYSTEM_CLOCK_H */
