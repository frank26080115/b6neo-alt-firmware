#ifndef B6NEO_PLATFORM_MEMORY_LAYOUT_H
#define B6NEO_PLATFORM_MEMORY_LAYOUT_H

#include <stdint.h>

#if defined(__ARMCC_VERSION)
extern uint32_t __stack_limit __asm("Image$$APP_STACK$$ZI$$Base");
extern uint32_t __stack_top __asm("Image$$APP_STACK$$ZI$$Limit");
#else
extern uint32_t __stack_limit;
extern uint32_t __stack_top;
#endif

#endif /* B6NEO_PLATFORM_MEMORY_LAYOUT_H */
