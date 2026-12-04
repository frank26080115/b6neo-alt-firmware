#ifndef B6NEO_USBD_CONF_H
#define B6NEO_USBD_CONF_H

#include <stddef.h>
#include <string.h>

#include "stm32f1xx_hal.h"

#define USBD_MAX_NUM_INTERFACES 2U
#define USBD_SELF_POWERED       1U
#define USBD_MAX_POWER          0U
#define USBD_DEBUG_LEVEL        0U

void* usb_device_allocate(size_t size);
void  usb_device_release(void* memory);

#define USBD_malloc usb_device_allocate
#define USBD_free   usb_device_release
#define USBD_memset memset
#define USBD_memcpy memcpy
#define USBD_Delay  HAL_Delay

#endif /* B6NEO_USBD_CONF_H */
