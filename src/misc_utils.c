/* Shared timing and fixed-point control helpers. */

#include "misc_utils.h"

#include "stm32f1xx_hal.h"

/* 0x0803F8C4 - Calculate a bounded fixed-point PID increment from target-minus-measured error and its two previous
 *
 * samples. */
int compute_incremental_pid_step(incremental_pid_state_t* state)
{
    int32_t error                  = state->target - state->measured;
    int32_t error_change           = error - state->previous_error;
    int32_t error_acceleration     = error - 2 * state->previous_error + state->older_error;
    state->current_error           = error;
    int32_t       scaled_increment = state->proportional_gain * error_change + state->integral_gain * error +
                                     state->derivative_gain * error_acceleration;
    int           increment        = (int16_t)(scaled_increment >> 10);
    const int32_t limit            = state->increment_limit;
    /* The stock controller narrows the increment and any selected bound to 16 bits. */
    if (increment < -limit)
    {
        increment = (int16_t)-limit;
    }
    else if (increment > limit)
    {
        increment = (int16_t)limit;
    }
    state->older_error    = state->previous_error;
    state->previous_error = error;
    return increment;
}

int32_t elapsed_hal_ticks(uint32_t start_ms)
{
    const uint32_t now_ms = HAL_GetTick();

    /* Stock compares signed tick values and adds INT32_MAX when the current value sorts before the saved value. The
     * result remains signed. */
    const uint32_t elapsed_ms = now_ms - start_ms;
    if ((int32_t)now_ms < (int32_t)start_ms)
    {
        return (int32_t)(elapsed_ms + INT32_MAX);
    }
    return (int32_t)elapsed_ms;
}

uint16_t fletcher16(const void* data, size_t length)
{
    const uint8_t* bytes = data;
    uint16_t       sum1  = 0;
    uint16_t       sum2  = 0;
    for (size_t index = 0; index < length; ++index)
    {
        sum1 = (sum1 + bytes[index]) % 255u;
        sum2 = (sum2 + sum1) % 255u;
    }
    return (uint16_t)((sum2 << 8) | sum1);
}
