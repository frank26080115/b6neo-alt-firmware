#ifndef B6NEO_USB_CLI_H
#define B6NEO_USB_CLI_H

#ifndef B6NEO_MEMORY_TRACE
#define B6NEO_MEMORY_TRACE 0
#endif

void usb_cli_init(void);
void usb_cli_service(void);

#if B6NEO_MEMORY_TRACE
#define B6NEO_STACK_TRACE_PATTERN 0xA5A5A5A5u
void usb_cli_report_memory(const char* tag);
#else
#define usb_cli_report_memory(tag) ((void)0)
#endif

#endif
