/*
 * LVGL display bridge for the charger LCD.
 *
 * Own controller setup, display geometry and orientation, pixel transfers, backlight control, and LVGL flush completion.
 * Coordinate buffer ownership across DMA transfers if used. The screens module owns widgets, formatting, and
 * navigation.
 */

#include "middle/lcd.h"

#include "b6neo_hardware.h"
#include "charge_mgnt.h"
#include "init.h"
#include "nvm_config.h"
#include "usb_pd.h"

enum
{
  LCD_CONTROLLER_ID_83 = 0x83,
  LCD_CONTROLLER_ID_98 = 0x98,
  LCD_BACKLIGHT_WAITING = 0,
  LCD_BACKLIGHT_LIT = 1,
  LCD_BACKLIGHT_DIMMED = 2,
  LCD_BACKLIGHT_PWM_PERIOD = 199,
};

char lcd_backlight_state;        /* Stock 0x20000190. */
static uint8_t lcd_controller_id; /* Stock 0x20000191. */

static void lcd_delay_ms(uint32_t delay_ms);
static uint8_t lcd_read_controller_id(void);
static void lcd_set_bus_input(void);
static void lcd_set_bus_output(void);
static void lcd_read_data8(uint8_t *out_byte);
static void lcd_write_data16(uint16_t value);
static void lcd_write_data8(uint8_t value);
static void lcd_write_command(uint8_t command);
static void lcd_write_rect_pixels(int x_start, int y_start, int x_end, int y_end,
                                  const uint16_t *pixel_buffer);
static void lcd_write_pixel_buffer(const uint16_t *pixel_buffer, uint16_t pixel_count);

/* Stock v2.17 routines retained for porting review. */

void lcd_reset_and_init(void)
{
  /* After sleep-out, read the controller ID to select the command table. */
  HAL_GPIO_WritePin(B6NEO_LCD_READ_STROBE_PORT, B6NEO_LCD_READ_STROBE_PIN, GPIO_PIN_SET);
  HAL_GPIO_WritePin(B6NEO_LCD_RESET_PORT, B6NEO_LCD_RESET_PIN, GPIO_PIN_RESET);
  lcd_delay_ms(100);
  HAL_GPIO_WritePin(B6NEO_LCD_RESET_PORT, B6NEO_LCD_RESET_PIN, GPIO_PIN_SET);
  lcd_delay_ms(100);
  lcd_write_command(0x11);
  lcd_delay_ms(120);
  lcd_controller_id = lcd_read_controller_id();
  if (lcd_controller_id == LCD_CONTROLLER_ID_83) {
    lcd_init_panel_id_83();
  }
  else if (lcd_controller_id == LCD_CONTROLLER_ID_98) {
    lcd_init_panel_id_98();
  }
}

void lcd_lvgl_flush(lv_disp_drv_t *display_driver, const lv_area_t *area, lv_color_t *pixels)
{
  _Static_assert(sizeof(lv_color_t) == sizeof(uint16_t), "LCD requires LVGL RGB565");
  lcd_write_rect_pixels(area->x1, area->y1, area->x2, area->y2, (const uint16_t *)pixels);
  lv_disp_flush_ready(display_driver);
}

void lcd_fill_rect_color(uint x_start,uint y_start,int x_end_exclusive,int y_end_exclusive,undefined4 rgb565)

{
  uint uVar1;

  lcd_set_write_window(x_start,y_start,x_end_exclusive - 1U & 0xffff,y_end_exclusive - 1U & 0xffff);
  for (; (int)y_start < y_end_exclusive; y_start = y_start + 1 & 0xffff) {
    for (uVar1 = x_start; (int)uVar1 < x_end_exclusive; uVar1 = uVar1 + 1 & 0xffff) {
      lcd_write_data16(rgb565);
    }
  }
  return;
}

static void lcd_write_rect_pixels(int x_start, int y_start, int x_end, int y_end,
                                  const uint16_t *pixel_buffer)

{
  WRITE_REG(B6NEO_LCD_CHIP_SELECT_PORT->BRR, B6NEO_LCD_CHIP_SELECT_PIN);
  lcd_set_write_window(x_start,y_start,x_end,y_end);
  lcd_write_pixel_buffer(pixel_buffer,((x_end - x_start) + 1U & 0xffff) * ((y_end - y_start) + 1U & 0xffff) &
                       0xffff);
  WRITE_REG(B6NEO_LCD_CHIP_SELECT_PORT->BSRR, B6NEO_LCD_CHIP_SELECT_PIN);
  return;
}

void lcd_set_write_window(undefined4 x_start,undefined4 y_start,undefined4 x_end,undefined4 y_end)

{
  if (lcd_controller_id == LCD_CONTROLLER_ID_83) {
    lcd_set_window_panel_id_83(x_start,y_start,x_end,y_end);
  }
  else if (lcd_controller_id == LCD_CONTROLLER_ID_98) {
    lcd_set_window_panel_id_98(x_start,y_start,x_end,y_end);
  }
  return;
}

/* Service LCD backlight startup and input-power transitions. */
void lcd_service_backlight(char *backlight_state)

{
  uint32_t now_ms;

  now_ms = HAL_GetTick();
  if (((2000 < now_ms) && (*backlight_state == LCD_BACKLIGHT_WAITING)) &&
     ((stock_charger_input_status->input_voltage_mv > B6NEO_INPUT_PRESENT_THRESHOLD_MV ||
      (((stock_charger_input_status->input_voltage_mv < B6NEO_INPUT_ABSENT_THRESHOLD_MV && (stock_charger_runtime->balance_connected != 0)) &&
       (1 < stock_charger_runtime->detected_series_cells)))))) {
    HAL_TIM_PWM_Start(&lcd_backlight_pwm_timer, B6NEO_LCD_BACKLIGHT_CHANNEL);
    lcd_apply_saved_backlight_brightness();
    *backlight_state = LCD_BACKLIGHT_LIT;
  }
  if (((stock_charger_input_status->input_voltage_mv < B6NEO_INPUT_ABSENT_THRESHOLD_MV) && (input_transition_state == INPUT_TRANSITION_MAIN_SUPPLY_PRESENT)) &&
     (*backlight_state == LCD_BACKLIGHT_LIT)) {
    lcd_set_backlight_duty_percent(0);
    *backlight_state = LCD_BACKLIGHT_DIMMED;
    restart_dc_input_startup_window();
  }
  else if ((stock_charger_input_status->input_voltage_mv > B6NEO_INPUT_PRESENT_THRESHOLD_MV) && (*backlight_state == LCD_BACKLIGHT_DIMMED)) {
    lcd_apply_saved_backlight_brightness();
    *backlight_state = LCD_BACKLIGHT_LIT;
    restart_dc_input_startup_window();
  }
  return;
}

/* Apply the saved LCD brightness level. */
void lcd_apply_saved_backlight_brightness(void)

{
  if (STOCK_SECONDARY_SETTINGS.fields.lcd_brightness == '\0') {
    lcd_set_backlight_duty_percent(0x14);
  }
  else if (STOCK_SECONDARY_SETTINGS.fields.lcd_brightness == '\x01') {
    lcd_set_backlight_duty_percent(0x32);
  }
  else if (STOCK_SECONDARY_SETTINGS.fields.lcd_brightness == '\x02') {
    lcd_set_backlight_duty_percent(0x5a);
  }
  return;
}

/* Set LCD backlight brightness through TIM4 CCR1. */

void lcd_set_backlight_duty_percent(uint32_t duty_percent)
{
  lcd_backlight_pwm_timer.Init.Period = LCD_BACKLIGHT_PWM_PERIOD;
  float scaled_duty = (float)lcd_backlight_pwm_timer.Init.Period * (float)duty_percent;
  uint16_t compare = (uint16_t)(uint32_t)(scaled_duty / 100.0f);
  __HAL_TIM_SET_COMPARE(&lcd_backlight_pwm_timer, B6NEO_LCD_BACKLIGHT_CHANNEL, compare);
}

void lcd_init_panel_id_83(void)

{
  lcd_write_command(0xb1);
  lcd_write_data8(5);
  lcd_write_data8(0x3c);
  lcd_write_data8(0x3c);
  lcd_write_command(0xb2);
  lcd_write_data8(5);
  lcd_write_data8(0x3c);
  lcd_write_data8(0x3c);
  lcd_write_command(0xb3);
  lcd_write_data8(5);
  lcd_write_data8(0x3c);
  lcd_write_data8(0x3c);
  lcd_write_data8(5);
  lcd_write_data8(0x3c);
  lcd_write_data8(0x3c);
  lcd_write_command(0xb4);
  lcd_write_data8(3);
  lcd_write_command(0xc0);
  lcd_write_data8(0x28);
  lcd_write_data8(8);
  lcd_write_data8(4);
  lcd_write_command(0xc1);
  lcd_write_data8(0xc0);
  lcd_write_command(0xc2);
  lcd_write_data8(0xd);
  lcd_write_data8(0);
  lcd_write_command(0xc3);
  lcd_write_data8(0x8d);
  lcd_write_data8(0x2a);
  lcd_write_command(0xc4);
  lcd_write_data8(0x8d);
  lcd_write_data8(0xee);
  lcd_write_command(0xc5);
  lcd_write_data8(0x1a);
  lcd_write_command(0x36);
  lcd_write_data8(0xa8);
  lcd_write_command(0xe0);
  lcd_write_data8(4);
  lcd_write_data8(0x22);
  lcd_write_data8(7);
  lcd_write_data8(10);
  lcd_write_data8(0x2e);
  lcd_write_data8(0x30);
  lcd_write_data8(0x25);
  lcd_write_data8(0x2a);
  lcd_write_data8(0x28);
  lcd_write_data8(0x26);
  lcd_write_data8(0x2e);
  lcd_write_data8(0x3a);
  lcd_write_data8(0);
  lcd_write_data8(1);
  lcd_write_data8(3);
  lcd_write_data8(0x13);
  lcd_write_command(0xe1);
  lcd_write_data8(4);
  lcd_write_data8(0x16);
  lcd_write_data8(6);
  lcd_write_data8(0xd);
  lcd_write_data8(0x2d);
  lcd_write_data8(0x26);
  lcd_write_data8(0x23);
  lcd_write_data8(0x27);
  lcd_write_data8(0x27);
  lcd_write_data8(0x25);
  lcd_write_data8(0x2d);
  lcd_write_data8(0x3b);
  lcd_write_data8(0);
  lcd_write_data8(1);
  lcd_write_data8(4);
  lcd_write_data8(0x13);
  lcd_write_command(0x3a);
  lcd_write_data8(5);
  lcd_write_command(0x29);
  lcd_fill_rect_color(0,0,0xa0,0x80,B6NEO_BOOT_FILL_RGB565);
  return;
}

void lcd_init_panel_id_98(void)

{
  lcd_write_command(0xdf);
  lcd_write_data8(0x98);
  lcd_write_data8(0x50);
  lcd_write_command(0xde);
  lcd_write_data8(0);
  lcd_write_command(0xb2);
  lcd_write_data8(0x11);
  lcd_write_data8(0);
  lcd_write_command(0xb7);
  lcd_write_data8(0x1d);
  lcd_write_data8(0x15);
  lcd_write_command(0xb9);
  lcd_write_data8(0x17);
  lcd_write_data8(3);
  lcd_write_data8(0);
  lcd_write_command(0xbb);
  lcd_write_data8(0x38);
  lcd_write_data8(0x42);
  lcd_write_data8(0x80);
  lcd_write_data8(0xbb);
  lcd_write_data8(0x7f);
  lcd_write_data8(0xef);
  lcd_write_command(0xc1);
  lcd_write_data8(0x24);
  lcd_write_data8(3);
  lcd_write_data8(0x82);
  lcd_write_data8(3);
  lcd_write_data8(0x82);
  lcd_write_command(0xc3);
  lcd_write_data8(1);
  lcd_write_data8(0xa8);
  lcd_write_data8(0xfe);
  lcd_write_data8(0x3f);
  lcd_write_data8(0x87);
  lcd_write_data8(0xf2);
  lcd_write_data8(0xa2);
  lcd_write_data8(0xa2);
  lcd_write_command(0xc4);
  lcd_write_data8(0);
  lcd_write_data8(0);
  lcd_write_data8(0x50);
  lcd_write_data8(0x49);
  lcd_write_data8(0x44);
  lcd_write_data8(0x35);
  lcd_write_data8(0x16);
  lcd_write_command(200);
  lcd_write_data8(0x7f);
  lcd_write_data8(0x7d);
  lcd_write_data8(0x76);
  lcd_write_data8(0x6d);
  lcd_write_data8(0x2a);
  lcd_write_data8(0x29);
  lcd_write_data8(0x25);
  lcd_write_data8(0x27);
  lcd_write_data8(0x28);
  lcd_write_data8(0x29);
  lcd_write_data8(0x2a);
  lcd_write_data8(0x26);
  lcd_write_data8(0x26);
  lcd_write_data8(0x26);
  lcd_write_data8(0xa4);
  lcd_write_data8(0xe);
  lcd_write_data8(0x3f);
  lcd_write_data8(0x3d);
  lcd_write_data8(0x36);
  lcd_write_data8(0x2d);
  lcd_write_data8(0x2a);
  lcd_write_data8(0x29);
  lcd_write_data8(0x25);
  lcd_write_data8(0x27);
  lcd_write_data8(0x28);
  lcd_write_data8(0x29);
  lcd_write_data8(0x2a);
  lcd_write_data8(0x26);
  lcd_write_data8(0x26);
  lcd_write_data8(0x26);
  lcd_write_data8(0xa4);
  lcd_write_data8(0xe);
  lcd_write_command(0xd0);
  lcd_write_data8(6);
  lcd_write_data8(0x84);
  lcd_write_data8(0x98);
  lcd_write_data8(0xf);
  lcd_write_command(0xd3);
  lcd_write_data8(0x1f);
  lcd_write_data8(0xff);
  lcd_write_command(0xd7);
  lcd_write_data8(0x6b);
  lcd_write_command(0xde);
  lcd_write_data8(1);
  lcd_write_command(0xb2);
  lcd_write_data8(0x10);
  lcd_write_data8(0xa2);
  lcd_write_command(0xb7);
  lcd_write_data8(0x19);
  lcd_write_data8(0x15);
  lcd_write_data8(0x1d);
  lcd_write_data8(0x20);
  lcd_write_command(0xc2);
  lcd_write_data8(0x16);
  lcd_write_data8(0);
  lcd_write_data8(0xee);
  lcd_write_command(0xc5);
  lcd_write_data8(0x11);
  lcd_write_data8(0);
  lcd_write_command(0x2a);
  lcd_write_data8(0);
  lcd_write_data8(0);
  lcd_write_data8(0);
  lcd_write_data8(0x7f);
  lcd_write_command(0x2b);
  lcd_write_data8(0);
  lcd_write_data8(0);
  lcd_write_data8(0);
  lcd_write_data8(0x9f);
  lcd_write_command(0x35);
  lcd_write_data8(0);
  lcd_write_command(0x36);
  lcd_write_data8(0xa0);
  lcd_write_command(0x3a);
  lcd_write_data8(5);
  lcd_write_command(0x29);
  lcd_write_command(0x2c);
  lcd_fill_rect_color(0,0,0xa0,0x80,B6NEO_BOOT_FILL_RGB565);
  return;
}

// WARNING: Removing unreachable block (ram,0x080234b4)
// WARNING: Removing unreachable block (ram,0x08023480)
// WARNING: Removing unreachable block (ram,0x0802344c)

void lcd_set_window_panel_id_83(short x_start,short y_start,short x_end,short y_end)

{
  lcd_write_command(0x2a);
  lcd_write_data16(x_start + 1);
  lcd_write_data16(x_end + 1);
  lcd_write_command(0x2b);
  lcd_write_data16(y_start + 2);
  lcd_write_data16(y_end + 2);
  lcd_write_command(0x2c);
  return;
}

// WARNING: Removing unreachable block (ram,0x0801c538)
// WARNING: Removing unreachable block (ram,0x0801c50c)
// WARNING: Removing unreachable block (ram,0x0801c4e0)

void lcd_set_window_panel_id_98(undefined4 x_start,undefined4 y_start,undefined4 x_end,undefined4 y_end)

{
  lcd_write_command(0x2a);
  lcd_write_data16(x_start);
  lcd_write_data16(x_end);
  lcd_write_command(0x2b);
  lcd_write_data16(y_start);
  lcd_write_data16(y_end);
  lcd_write_command(0x2c);
  return;
}

static uint8_t lcd_read_controller_id(void)
{
  uint8_t controller_id = 0;

  lcd_write_command(0xda);
  lcd_set_bus_input();
  lcd_delay_ms(1);
  lcd_read_data8(&controller_id);
  lcd_read_data8(&controller_id);
  lcd_read_data8(&controller_id);
  lcd_delay_ms(1);
  lcd_set_bus_output();
  return controller_id;
}

static void lcd_write_pixel_buffer(const uint16_t *pixel_buffer, uint16_t pixel_count)

{
  bool bVar1;

  while( true ) {
    bVar1 = pixel_count == 0;
    pixel_count = pixel_count - 1 & 0xffff;
    if (bVar1) break;
    lcd_write_data16(*pixel_buffer);
    pixel_buffer = pixel_buffer + 1;
  }
  return;
}

static void lcd_set_bus_input(void)
{
  GPIO_InitTypeDef data_pins = {
    .Pin = B6NEO_LCD_DATA_MASK,
    .Mode = GPIO_MODE_INPUT,
    .Pull = GPIO_NOPULL,
  };

  __HAL_RCC_GPIOC_CLK_ENABLE();
  HAL_GPIO_Init(B6NEO_LCD_DATA_PORT, &data_pins);
}

static void lcd_set_bus_output(void)
{
  GPIO_InitTypeDef data_pins = {
    .Pin = B6NEO_LCD_DATA_MASK,
    .Mode = GPIO_MODE_OUTPUT_PP,
    .Pull = GPIO_NOPULL,
    .Speed = GPIO_SPEED_FREQ_HIGH,
  };

  __HAL_RCC_GPIOC_CLK_ENABLE();
  HAL_GPIO_Init(B6NEO_LCD_DATA_PORT, &data_pins);
}

static void lcd_read_data8(uint8_t *out_byte)
{
  WRITE_REG(B6NEO_LCD_CHIP_SELECT_PORT->BRR, B6NEO_LCD_CHIP_SELECT_PIN);
  WRITE_REG(B6NEO_LCD_WRITE_STROBE_PORT->BSRR, B6NEO_LCD_WRITE_STROBE_PIN);
  WRITE_REG(B6NEO_LCD_REGISTER_SELECT_PORT->BSRR, B6NEO_LCD_REGISTER_SELECT_PIN);
  WRITE_REG(B6NEO_LCD_READ_STROBE_PORT->BRR, B6NEO_LCD_READ_STROBE_PIN);
  lcd_delay_ms(1);
  *out_byte = (uint8_t)(READ_BIT(B6NEO_LCD_DATA_PORT->IDR, B6NEO_LCD_DATA_MASK)
                        >> B6NEO_LCD_DATA_SHIFT);
  lcd_delay_ms(1);
  WRITE_REG(B6NEO_LCD_READ_STROBE_PORT->BSRR, B6NEO_LCD_READ_STROBE_PIN);
  WRITE_REG(B6NEO_LCD_CHIP_SELECT_PORT->BSRR, B6NEO_LCD_CHIP_SELECT_PIN);
}

static void lcd_write_data16(uint16_t value)
{
  lcd_write_data8((uint8_t)(value >> 8));
  lcd_write_data8((uint8_t)value);
}

/* Keep the stock parallel-bus write sequence on the pixel path. The two ODR
 * updates touch the data lanes and leave the other GPIOC pins alone. */
static void lcd_write_data8(uint8_t value)
{
  WRITE_REG(B6NEO_LCD_REGISTER_SELECT_PORT->BSRR, B6NEO_LCD_REGISTER_SELECT_PIN);
  WRITE_REG(B6NEO_LCD_CHIP_SELECT_PORT->BRR, B6NEO_LCD_CHIP_SELECT_PIN);
  CLEAR_BIT(B6NEO_LCD_DATA_PORT->ODR, B6NEO_LCD_DATA_MASK);
  SET_BIT(B6NEO_LCD_DATA_PORT->ODR, (uint32_t)value << B6NEO_LCD_DATA_SHIFT);
  WRITE_REG(B6NEO_LCD_WRITE_STROBE_PORT->BRR, B6NEO_LCD_WRITE_STROBE_PIN);
  WRITE_REG(B6NEO_LCD_WRITE_STROBE_PORT->BSRR, B6NEO_LCD_WRITE_STROBE_PIN);
  WRITE_REG(B6NEO_LCD_CHIP_SELECT_PORT->BSRR, B6NEO_LCD_CHIP_SELECT_PIN);
}

static void lcd_write_command(uint8_t command)
{
  WRITE_REG(B6NEO_LCD_REGISTER_SELECT_PORT->BRR, B6NEO_LCD_REGISTER_SELECT_PIN);
  WRITE_REG(B6NEO_LCD_CHIP_SELECT_PORT->BRR, B6NEO_LCD_CHIP_SELECT_PIN);
  CLEAR_BIT(B6NEO_LCD_DATA_PORT->ODR, B6NEO_LCD_DATA_MASK);
  SET_BIT(B6NEO_LCD_DATA_PORT->ODR, (uint32_t)command << B6NEO_LCD_DATA_SHIFT);
  WRITE_REG(B6NEO_LCD_WRITE_STROBE_PORT->BRR, B6NEO_LCD_WRITE_STROBE_PIN);
  WRITE_REG(B6NEO_LCD_WRITE_STROBE_PORT->BSRR, B6NEO_LCD_WRITE_STROBE_PIN);
  WRITE_REG(B6NEO_LCD_CHIP_SELECT_PORT->BSRR, B6NEO_LCD_CHIP_SELECT_PIN);
}

static void lcd_delay_ms(uint32_t delay_ms)
{
  HAL_Delay(delay_ms);
}

/* 0x0802C486 - Empty firmware hook called from lv_port_disp_init before the display buffers and driver are registered. */
void lv_port_disp_hardware_init_stub(void)

{
  return;
}
