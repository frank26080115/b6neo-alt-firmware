/*
 * LVGL display bridge for the charger LCD.
 *
 * Own controller setup, display geometry and orientation, pixel transfers, backlight control, and LVGL flush
 * completion. Coordinate buffer ownership across DMA transfers if used. The screens module owns widgets, formatting,
 * and navigation.
 */

#include "middle/lcd.h"

#include "b6neo_hardware.h"
#include "charge_mgnt.h"
#include "init.h"
#include "middle/usb_cdc.h"
#include "nvm_config.h"
#include "src/lv_misc/lv_printf.h"
#include "ui_color.h"
#include "usb_pd.h"

enum
{
    LCD_CONTROLLER_ID_83      = 0x83,
    LCD_CONTROLLER_ID_98      = 0x98,
    LCD_BACKLIGHT_PWM_PERIOD  = 199,
    LCD_DEBUG_DRAW_TIMEOUT_MS = 4000,
    LCD_DEBUG_USB_STALL_MS    = 150,
    LCD_DEBUG_HEX_DIGITS      = LV_COLOR_SIZE / 4,
    LCD_DEBUG_PACKET_BYTES    = 63,
};

static const lv_color_t lcd_boot_fill_color = LV_COLOR_FROM16(0x7D7C);

lcd_backlight_state_t lcd_backlight_state; /* Stock 0x20000190. */
static uint8_t        lcd_controller_id;   /* Stock 0x20000191. */
static bool           lcd_debug_draw_enabled;
static bool           lcd_debug_draw_failed;
static uint32_t       lcd_debug_draw_started_ms;

static void    lcd_init_panel_id_83(void);
static void    lcd_init_panel_id_98(void);
static void    lcd_set_write_window(uint16_t x_start, uint16_t y_start, uint16_t x_end, uint16_t y_end);
static void    lcd_set_window_panel_id_83(uint16_t x_start, uint16_t y_start, uint16_t x_end, uint16_t y_end);
static void    lcd_set_window_panel_id_98(uint16_t x_start, uint16_t y_start, uint16_t x_end, uint16_t y_end);
static void    lcd_delay_ms(uint32_t delay_ms);
static uint8_t lcd_read_controller_id(void);
static void    lcd_set_bus_input(void);
static void    lcd_set_bus_output(void);
static void    lcd_read_data8(uint8_t* out_byte);
static void    lcd_write_1pixel(lv_color_t value);
static void    lcd_write_data16(uint16_t value);
static void    lcd_write_data8(uint8_t value);
static void    lcd_write_command(uint8_t command);
static void    lcd_write_rect_pixels(int x_start, int y_start, int x_end, int y_end, const lv_color_t* pixel_buffer);
static void    lcd_write_pixel_buffer(const lv_color_t* pixel_buffer, uint16_t pixel_count);
static bool
lcd_report_rect_pixels(int x_start, int y_start, int x_end, int y_end, const lv_color_t* pixels, uint16_t pixel_count);
static bool lcd_debug_write(const char* text, size_t size);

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
    if (lcd_controller_id == LCD_CONTROLLER_ID_83)
    {
        lcd_init_panel_id_83();
    }
    else if (lcd_controller_id == LCD_CONTROLLER_ID_98)
    {
        lcd_init_panel_id_98();
    }
}

void lcd_lvgl_flush(lv_disp_drv_t* display_driver, const lv_area_t* area, lv_color_t* pixels)
{
    lcd_write_rect_pixels(area->x1, area->y1, area->x2, area->y2, pixels);
    lv_disp_flush_ready(display_driver);
}

// -----------------------------------------------------------------------------
// Backlight Control
// -----------------------------------------------------------------------------

/* Service LCD backlight startup and input-power transitions. */
void lcd_service_backlight(lcd_backlight_state_t* backlight_state)

{
    uint32_t now_ms;

    now_ms = HAL_GetTick();
    if (((2000 < now_ms) && (*backlight_state == LCD_BACKLIGHT_WAITING)) &&
        ((charger_input_state.input_voltage_mv > B6NEO_INPUT_PRESENT_THRESHOLD_MV ||
          (((charger_input_state.input_voltage_mv < B6NEO_INPUT_ABSENT_THRESHOLD_MV &&
             (charger_runtime_state.balance_connected != 0)) &&
            (1 < charger_runtime_state.detected_series_cells))))))
    {
        HAL_TIM_PWM_Start(&lcd_backlight_pwm_timer, B6NEO_LCD_BACKLIGHT_CHANNEL);
        lcd_apply_saved_backlight_brightness();
        *backlight_state = LCD_BACKLIGHT_LIT;
    }
    if (((charger_input_state.input_voltage_mv < B6NEO_INPUT_ABSENT_THRESHOLD_MV) &&
         (input_transition_state == INPUT_TRANSITION_MAIN_SUPPLY_PRESENT)) &&
        (*backlight_state == LCD_BACKLIGHT_LIT))
    {
        lcd_set_backlight_duty_percent(0);
        *backlight_state = LCD_BACKLIGHT_DIMMED;
        restart_dc_input_startup_window();
    }
    else if ((charger_input_state.input_voltage_mv > B6NEO_INPUT_PRESENT_THRESHOLD_MV) &&
             (*backlight_state == LCD_BACKLIGHT_DIMMED))
    {
        lcd_apply_saved_backlight_brightness();
        *backlight_state = LCD_BACKLIGHT_LIT;
        restart_dc_input_startup_window();
    }
    return;
}

/* Apply the saved LCD brightness level. */
void lcd_apply_saved_backlight_brightness(void)

{
    if (STOCK_SECONDARY_SETTINGS.fields.lcd_brightness == 0)
    {
        lcd_set_backlight_duty_percent(20);
    }
    else if (STOCK_SECONDARY_SETTINGS.fields.lcd_brightness == 1)
    {
        lcd_set_backlight_duty_percent(50);
    }
    else if (STOCK_SECONDARY_SETTINGS.fields.lcd_brightness == 2)
    {
        lcd_set_backlight_duty_percent(90);
    }
    return;
}

/* Set LCD backlight brightness through TIM4 CCR1. */

void lcd_set_backlight_duty_percent(uint32_t duty_percent)
{
    lcd_backlight_pwm_timer.Init.Period = LCD_BACKLIGHT_PWM_PERIOD;
    float    scaled_duty                = (float)lcd_backlight_pwm_timer.Init.Period * (float)duty_percent;
    uint16_t compare                    = (uint16_t)(uint32_t)(scaled_duty / 100.0f);
    __HAL_TIM_SET_COMPARE(&lcd_backlight_pwm_timer, B6NEO_LCD_BACKLIGHT_CHANNEL, compare);
}

// -----------------------------------------------------------------------------
// Panel and Pixel Transfers
// -----------------------------------------------------------------------------

static void lcd_fill_rect_color(
    uint16_t x_start, uint16_t y_start, uint16_t x_end_exclusive, uint16_t y_end_exclusive, lv_color_t color)
{
    lcd_set_write_window(x_start, y_start, x_end_exclusive - 1, y_end_exclusive - 1);
    for (uint16_t y = y_start; y < y_end_exclusive; ++y)
    {
        for (uint16_t x = x_start; x < x_end_exclusive; ++x)
        {
            lcd_write_1pixel(color);
        }
    }
}

static void lcd_write_rect_pixels(int x_start, int y_start, int x_end, int y_end, const lv_color_t* pixel_buffer)

{
    const uint16_t pixel_count = (uint16_t)(((x_end - x_start) + 1U) * ((y_end - y_start) + 1U));
    WRITE_REG(B6NEO_LCD_CHIP_SELECT_PORT->BRR, B6NEO_LCD_CHIP_SELECT_PIN);
    lcd_set_write_window(x_start, y_start, x_end, y_end);
    lcd_write_pixel_buffer(pixel_buffer, pixel_count);
    WRITE_REG(B6NEO_LCD_CHIP_SELECT_PORT->BSRR, B6NEO_LCD_CHIP_SELECT_PIN);
    if (lcd_debug_draw_enabled && !lcd_debug_draw_failed)
    {
        lcd_debug_draw_failed = !lcd_report_rect_pixels(x_start, y_start, x_end, y_end, pixel_buffer, pixel_count);
    }
}

static void lcd_set_write_window(uint16_t x_start, uint16_t y_start, uint16_t x_end, uint16_t y_end)

{
    if (lcd_controller_id == LCD_CONTROLLER_ID_83)
    {
        lcd_set_window_panel_id_83(x_start, y_start, x_end, y_end);
    }
    else if (lcd_controller_id == LCD_CONTROLLER_ID_98)
    {
        lcd_set_window_panel_id_98(x_start, y_start, x_end, y_end);
    }
    return;
}

static void lcd_init_panel_id_83(void)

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
    lcd_fill_rect_color(0, 0, B6NEO_LCD_WIDTH_PIXELS, B6NEO_LCD_HEIGHT_PIXELS, lcd_boot_fill_color);
    return;
}

static void lcd_init_panel_id_98(void)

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
    lcd_fill_rect_color(0, 0, B6NEO_LCD_WIDTH_PIXELS, B6NEO_LCD_HEIGHT_PIXELS, lcd_boot_fill_color);
    return;
}

// WARNING: Removing unreachable block (ram,0x080234b4)
// WARNING: Removing unreachable block (ram,0x08023480)
// WARNING: Removing unreachable block (ram,0x0802344c)

static void lcd_set_window_panel_id_83(uint16_t x_start, uint16_t y_start, uint16_t x_end, uint16_t y_end)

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

static void lcd_set_window_panel_id_98(uint16_t x_start, uint16_t y_start, uint16_t x_end, uint16_t y_end)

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

static void lcd_write_pixel_buffer(const lv_color_t* pixel_buffer, uint16_t pixel_count)
{
    for (uint16_t pixel_index = 0; pixel_index < pixel_count; ++pixel_index)
    {
        lcd_write_1pixel(pixel_buffer[pixel_index]);
    }
}

static void lcd_set_bus_input(void)
{
    GPIO_InitTypeDef data_pins = {
        .Pin  = B6NEO_LCD_DATA_MASK,
        .Mode = GPIO_MODE_INPUT,
        .Pull = GPIO_NOPULL,
    };

    __HAL_RCC_GPIOC_CLK_ENABLE();
    HAL_GPIO_Init(B6NEO_LCD_DATA_PORT, &data_pins);
}

static void lcd_set_bus_output(void)
{
    GPIO_InitTypeDef data_pins = {
        .Pin   = B6NEO_LCD_DATA_MASK,
        .Mode  = GPIO_MODE_OUTPUT_PP,
        .Pull  = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_HIGH,
    };

    __HAL_RCC_GPIOC_CLK_ENABLE();
    HAL_GPIO_Init(B6NEO_LCD_DATA_PORT, &data_pins);
}

static void lcd_read_data8(uint8_t* out_byte)
{
    WRITE_REG(B6NEO_LCD_CHIP_SELECT_PORT->BRR, B6NEO_LCD_CHIP_SELECT_PIN);
    WRITE_REG(B6NEO_LCD_WRITE_STROBE_PORT->BSRR, B6NEO_LCD_WRITE_STROBE_PIN);
    WRITE_REG(B6NEO_LCD_REGISTER_SELECT_PORT->BSRR, B6NEO_LCD_REGISTER_SELECT_PIN);
    WRITE_REG(B6NEO_LCD_READ_STROBE_PORT->BRR, B6NEO_LCD_READ_STROBE_PIN);
    lcd_delay_ms(1);
    *out_byte = (uint8_t)(READ_BIT(B6NEO_LCD_DATA_PORT->IDR, B6NEO_LCD_DATA_MASK) >> B6NEO_LCD_DATA_SHIFT);
    lcd_delay_ms(1);
    WRITE_REG(B6NEO_LCD_READ_STROBE_PORT->BSRR, B6NEO_LCD_READ_STROBE_PIN);
    WRITE_REG(B6NEO_LCD_CHIP_SELECT_PORT->BSRR, B6NEO_LCD_CHIP_SELECT_PIN);
}

static void lcd_write_1pixel(lv_color_t value)
{
#if LV_COLOR_DEPTH == 8
    /* Expand RGB332 to the panel's RGB565 format by repeating channel bits. */
    const uint16_t red   = LV_COLOR_GET_R(value);
    const uint16_t green = LV_COLOR_GET_G(value);
    const uint16_t blue  = LV_COLOR_GET_B(value);

    const uint16_t red5   = (red << 2) | (red >> 1);
    const uint16_t green6 = (green << 3) | green;
    const uint16_t blue5  = (blue << 3) | (blue << 1) | (blue >> 1);
    lcd_write_data16((red5 << 11) | (green6 << 5) | blue5);
#elif LV_COLOR_DEPTH == 16 && LV_COLOR_16_SWAP
    lcd_write_data16((uint16_t)__REV16(lv_color_to16(value)));
#else
    lcd_write_data16(lv_color_to16(value));
#endif
}

static void lcd_write_data16(uint16_t value)
{
    lcd_write_data8((uint8_t)(value >> 8));
    lcd_write_data8((uint8_t)value);
}

/* Keep the stock parallel-bus write sequence on the pixel path. The two ODR updates touch the data lanes and
 *
 * leave the other GPIOC pins alone. */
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

/* 0x0802C486 - Empty firmware hook called from lv_port_disp_init before the display buffers and driver are registered.
 */
void lv_port_disp_hardware_init_stub(void)

{
    return;
}

// -----------------------------------------------------------------------------
// Debug / Logging Helpers
// -----------------------------------------------------------------------------

bool lcd_debug_redraw(void)
{
    lcd_debug_draw_started_ms = HAL_GetTick();
    lcd_debug_draw_failed     = false;
    lcd_debug_draw_enabled    = true;
    lv_obj_invalidate(lv_scr_act());
    lv_refr_now(NULL);
    lcd_debug_draw_enabled = false;
    return !lcd_debug_draw_failed;
}

static bool
lcd_report_rect_pixels(int x_start, int y_start, int x_end, int y_end, const lv_color_t* pixels, uint16_t pixel_count)
{
    static const char hex_digits[] = "0123456789ABCDEF";
    char              header[96];
    const int         size = lv_snprintf(header,
                                         sizeof(header),
                                         "lcd_write_rect_pixels(%d,%d,%d,%d,0x%08lX) count=%u depth=%u\r\n[\r\n",
                                         x_start,
                                         y_start,
                                         x_end,
                                         y_end,
                                         (unsigned long)(uintptr_t)pixels,
                                         (unsigned)pixel_count,
                                         (unsigned)LV_COLOR_DEPTH);
    if (size < 0 || (size_t)size >= sizeof(header) || !lcd_debug_write(header, (size_t)size))
    {
        return false;
    }

    char   packet[LCD_DEBUG_PACKET_BYTES];
    size_t used = 0;
    for (uint16_t index = 0; index < pixel_count; ++index)
    {
        const uint32_t value = pixels[index].full;
        packet[used++]       = '0';
        packet[used++]       = 'x';
        for (unsigned digit = LCD_DEBUG_HEX_DIGITS; digit > 0; --digit)
        {
            packet[used++] = hex_digits[(value >> ((digit - 1u) * 4u)) & 0xFu];
        }
        if (index + 1u < pixel_count)
        {
            packet[used++] = ',';
        }
        if (used + LCD_DEBUG_HEX_DIGITS + 5u > sizeof(packet) || index + 1u == pixel_count)
        {
            packet[used++] = '\r';
            packet[used++] = '\n';
            if (!lcd_debug_write(packet, used))
            {
                return false;
            }
            used = 0;
        }
    }
    return lcd_debug_write("]\r\n", 3);
}

static bool lcd_debug_write(const char* text, size_t size)
{
    uint32_t last_progress_ms = HAL_GetTick();
    while (size != 0)
    {
        const uint32_t now_ms = HAL_GetTick();
        if (now_ms - last_progress_ms >= LCD_DEBUG_USB_STALL_MS ||
            now_ms - lcd_debug_draw_started_ms >= LCD_DEBUG_DRAW_TIMEOUT_MS)
        {
            return false;
        }
        const size_t sent = usb_cdc_write(text, size);
        if (sent != 0)
        {
            text += sent;
            size -= sent;
            last_progress_ms = now_ms;
            HAL_IWDG_Refresh(&board_watchdog);
        }
    }
    return true;
}
