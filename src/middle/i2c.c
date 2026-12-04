/*
 * Board I2C transactions on top of the STM32 HAL.
 *
 * Manage shared-bus transfers, address representation,
 * timeouts, and error propagation. Define recovery
 * behavior for busy or failed transfers. Clients such as usb_pd.c
 * own their device-specific register layouts
 * and retry policies.
 */

#include "middle/i2c.h"
#include "b6neo_hardware.h"
#include "init.h"
#include "stm32f1xx_hal.h"

/* The stock I2C1 handle occupies zero-initialized SRAM at 0x20002E80. */
I2C_HandleTypeDef usb_pd_i2c_handle;

/* Stock v2.17 routines retained for porting review. */

/* Restore the stock I2C1 setup after the foreground loop deinitializes
 * the bus. The USB-PD client retries controller
 * setup afterward. */
void reinitialize_usb_pd_i2c(void)
{
    usb_pd_i2c_handle.Instance = B6NEO_USB_PD_I2C;
    usb_pd_i2c_handle.Init     = (I2C_InitTypeDef){
        .ClockSpeed      = B6NEO_USB_PD_I2C_CLOCK_HZ,
        .DutyCycle       = I2C_DUTYCYCLE_2,
        .OwnAddress1     = 0,
        .AddressingMode  = I2C_ADDRESSINGMODE_7BIT,
        .DualAddressMode = I2C_DUALADDRESS_DISABLE,
        .OwnAddress2     = 0,
        .GeneralCallMode = I2C_GENERALCALL_DISABLE,
        .NoStretchMode   = I2C_NOSTRETCH_ENABLE,
    };
    if (HAL_I2C_Init(&usb_pd_i2c_handle) != HAL_OK)
    {
        fatal_error_handler();
    }
}

/* Configure the remapped USB-PD I2C1 pins, then enable and reset the peripheral. */
void HAL_I2C_MspInit(I2C_HandleTypeDef* i2c_handle)
{
    GPIO_InitTypeDef pin_config = {
        .Pin   = B6NEO_USB_PD_I2C_SCL_PIN | B6NEO_USB_PD_I2C_SDA_PIN,
        .Mode  = GPIO_MODE_AF_OD,
        .Pull  = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_HIGH,
    };

    if (i2c_handle->Instance == B6NEO_USB_PD_I2C)
    {
        __HAL_RCC_GPIOB_CLK_ENABLE();
        HAL_GPIO_Init(B6NEO_USB_PD_I2C_SCL_PORT, &pin_config);
        /* Preserve the stock MAPR write, including its simultaneous SWJ bits. */
        SET_BIT(AFIO->MAPR, AFIO_MAPR_SWJ_CFG_Msk | AFIO_MAPR_I2C1_REMAP);
        __HAL_RCC_I2C1_CLK_ENABLE();
        i2c_handle->Instance->CR1 |= I2C_CR1_SWRST;
        i2c_handle->Instance->CR1 &= ~I2C_CR1_SWRST;
    }
}

void HAL_I2C_MspDeInit(I2C_HandleTypeDef* i2c_handle)
{
    if (i2c_handle->Instance == B6NEO_USB_PD_I2C)
    {
        __HAL_RCC_I2C1_CLK_DISABLE();
        HAL_GPIO_DeInit(B6NEO_USB_PD_I2C_SCL_PORT, B6NEO_USB_PD_I2C_SCL_PIN);
        HAL_GPIO_DeInit(B6NEO_USB_PD_I2C_SDA_PORT, B6NEO_USB_PD_I2C_SDA_PIN);
    }
}
