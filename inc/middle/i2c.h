#ifndef B6NEO_MIDDLE_I2C_H
#define B6NEO_MIDDLE_I2C_H

#include "stm32f1xx_hal_dma.h"
#include "stm32f1xx_hal_i2c.h"

/*
 * Board I2C transaction and error status interfaces.
 */

extern I2C_HandleTypeDef usb_pd_i2c_handle;

void reinitialize_usb_pd_i2c(void);

#endif /* B6NEO_MIDDLE_I2C_H */
