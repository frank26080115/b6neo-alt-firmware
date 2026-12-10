#ifndef B6NEO_MIDDLE_USB_CDC_H
#define B6NEO_MIDDLE_USB_CDC_H

#include <stdbool.h>
#include <stddef.h>

/* Isolate the connector and hold both MCU data pins low before clock setup. */
void usb_cdc_init_pins(void);

/* Initialize the USB device while detached, then start it once startup UI is clear. */
bool usb_cdc_init(void);
void usb_cdc_start(void);

/* Detach from the host and let it detect removal. Call with SysTick running. */
void usb_cdc_disconnect_for_reset(void);

/* Foreground-only, nonblocking byte stream. Return the number of bytes transferred. */
size_t usb_cdc_write(const void* data, size_t length);
size_t usb_cdc_read(void* data, size_t length);

#endif /* B6NEO_MIDDLE_USB_CDC_H */
