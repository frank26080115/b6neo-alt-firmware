#ifndef B6NEO_DEBUG_FAULT_LOG_H
#define B6NEO_DEBUG_FAULT_LOG_H

#include <stdint.h>

enum
{
    DEBUG_TRACE_ADC_APPLIED = 1,
    DEBUG_TRACE_ADC_STALL,
    DEBUG_TRACE_PB5,
    DEBUG_TRACE_PWM,
    DEBUG_TRACE_ADC_LAST_FRESH_MS,
};
#if B6NEO_DEBUG
#include <stddef.h>
void debug_trace_event(uint8_t event, uint32_t value);

void   debug_capture_fault(uint8_t code);
void   set_charger_fault(volatile uint8_t* slot, uint8_t code);
size_t debug_read_fault_line(char* output, size_t capacity);
#else
#define debug_trace_event(event, value) ((void)0)
#define debug_capture_fault(code)       ((void)0)
#define set_charger_fault(slot, code)   (*(slot) = (code))
#endif

#endif
