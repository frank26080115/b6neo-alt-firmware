#ifndef B6NEO_MISC_UTILS_H
#define B6NEO_MISC_UTILS_H

#include <stdint.h>
#include <stddef.h>

/*
 * Shared helpers with device-independent interfaces.
 */

/* Fixed-point incremental controller. Gain coefficients are scaled by 1024. */
typedef struct
{
    int32_t increment_limit;
    int32_t target;
    int32_t measured;
    int32_t proportional_gain;
    int32_t integral_gain;
    int32_t derivative_gain;
    int32_t current_error;
    int32_t previous_error;
    int32_t older_error;
} incremental_pid_state_t;

int      compute_incremental_pid_step(incremental_pid_state_t* state);
int32_t  elapsed_hal_ticks(uint32_t start_ms);
uint16_t fletcher16(const void* data, size_t length);

#endif /* B6NEO_MISC_UTILS_H */
