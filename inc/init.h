#ifndef B6NEO_INIT_H
#define B6NEO_INIT_H

#include "stm32f1xx_hal.h"
#include "stm32f1xx_hal_iwdg.h"
#include "stm32f1xx_hal_tim.h"

/*
 * Board and application bring-up entry point and initialization status.
 */

extern volatile uint8_t   board_application_ready;
extern TIM_HandleTypeDef  buzzer_pwm_timer;
extern TIM_HandleTypeDef  board_service_timer;
extern TIM_HandleTypeDef  lcd_backlight_pwm_timer;
extern IWDG_HandleTypeDef board_watchdog;

void    fatal_error_handler(void);
void    initialize_application(void);
void    initialize_stock_hal_msp(void);
void    board_init_gpio(void);
void    board_init_dma_irq(void);
void    board_init_adc1(void);
void    board_init_adc2(void);
void    board_init_tim2_buzzer_pwm(void);
void    board_init_tim3(void);
void    board_init_tim1(void);
void    board_init_tim4(void);
void    board_init_i2c1(void);
void    set_balance_discharge_mask(uint32_t cell_mask);
uint8_t get_balance_discharge_mask(void);
uint8_t get_recent_balance_discharge_mask(uint32_t hold_ms);

#endif /* B6NEO_INIT_H */
