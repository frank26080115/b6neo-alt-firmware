#ifndef B6NEO_MIDDLE_USB_CDC_H
#define B6NEO_MIDDLE_USB_CDC_H

#include <stdbool.h>
#include <stddef.h>

/* Start the USB device after the 48 MHz USB clock is configured. */
bool usb_cdc_init(void);

/* Detach from the host and let it detect removal. Call with SysTick running. */
void usb_cdc_disconnect_for_reset(void);

/* Foreground-only, nonblocking byte stream. Return the number of bytes transferred. */
size_t usb_cdc_write(const void* data, size_t length);
size_t usb_cdc_read(void* data, size_t length);

#endif /* B6NEO_MIDDLE_USB_CDC_H */
