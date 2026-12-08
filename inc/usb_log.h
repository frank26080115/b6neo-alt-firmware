#ifndef B6NEO_USB_LOG_H
#define B6NEO_USB_LOG_H

#include <stdbool.h>

typedef enum
{
    USB_LOG_OFF,
    USB_LOG_NORMAL,
    USB_LOG_HARDWARE,
} usb_log_mode_t;

void usb_log_set_mode(usb_log_mode_t mode);
void usb_log_request_columns(void);
bool usb_log_is_streaming(void);
/* Finish a line already on the wire before sending other console output. */
bool usb_log_line_in_progress(void);
void usb_log_service(void);
#if B6NEO_DEBUG
void usb_log_start_hardware_test(usb_log_mode_t mode);
void usb_log_finish_hardware_test(void);
#endif

#endif
