/* Runtime hooks for the two supported C libraries. */

#if defined(__ARMCC_VERSION)
#include "stm32f1xx.h"

/* Keep the bare-metal firmware independent of a semihosting debugger. */
__attribute__((noreturn)) void _sys_exit(int code)
{
    (void)code;
    NVIC_SystemReset();
}

void _ttywrch(int character)
{
    (void)character;
}
#else
#include <errno.h>
#include <stdint.h>
#include <sys/unistd.h>

extern uint8_t __heap_start;
extern uint8_t __stack_limit;

/* Supply newlib with RAM between static storage and the reserved stack. */
void* _sbrk(ptrdiff_t increment)
{
    static uint8_t* heap_end = &__heap_start;
    const uintptr_t start    = (uintptr_t)&__heap_start;
    const uintptr_t limit    = (uintptr_t)&__stack_limit;
    const uintptr_t previous = (uintptr_t)heap_end;

    if ((increment >= 0 && (uintptr_t)increment > limit - previous) ||
        (increment < 0 && 0u - (uintptr_t)increment > previous - start))
    {
        errno = ENOMEM;
        return (void*)-1;
    }

    heap_end = (uint8_t*)(previous + (uintptr_t)increment);
    return (void*)previous;
}
#endif
