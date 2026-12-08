/* Standalone B6neo board support. The application touches no charger drivers. */

#include "port_b6neo.h"

#include <stdbool.h>
#include <stddef.h>

#include "stm32f1xx_hal_gpio.h"
#include "b6neo_hardware.h"
#include "misc_io.h"

// -----------------------------------------------------------------------------
// Configuration and state
// -----------------------------------------------------------------------------

enum
{
    GPIO_OUTPUT_2_MHZ   = 0x2u,
    GPIO_OUTPUT_50_MHZ  = 0x3u,
    GPIO_INPUT_FLOATING = 0x4u,
    GPIO_INPUT_PULL     = 0x8u,
    CORE_HSI_HZ         = 8000000u,
    CORE_PLL_HZ         = 72000000u,
    CLOCK_READY_POLLS   = 1000000u,
    IWDG_RELOAD_KEY     = 0xAAAAu,
};

#define BOOST_BUCK_MAIN_PINS       (B6NEO_BOOST_PWM_PIN | B6NEO_BUCK_PWM_PIN)
#define BOOST_BUCK_COMPLEMENT_PINS (B6NEO_BOOST_PWM_COMPLEMENT_PIN | B6NEO_BUCK_PWM_COMPLEMENT_PIN)
#define BALANCE_PINS_B                                                                                                 \
    (B6NEO_BALANCE_CELL_3_PIN | B6NEO_BALANCE_CELL_4_PIN | B6NEO_BALANCE_CELL_5_PIN | B6NEO_BALANCE_CELL_6_PIN)
#define BALANCE_PINS_C (B6NEO_BALANCE_CELL_1_PIN | B6NEO_BALANCE_CELL_2_PIN)
#define LCD_CONTROL_PINS                                                                                               \
    (B6NEO_LCD_REGISTER_SELECT_PIN | B6NEO_LCD_CHIP_SELECT_PIN | B6NEO_LCD_RESET_PIN | B6NEO_LCD_READ_STROBE_PIN)
#define LCD_IDLE_HIGH_PINS (B6NEO_LCD_CHIP_SELECT_PIN | B6NEO_LCD_RESET_PIN | B6NEO_LCD_READ_STROBE_PIN)

/* Command and parameter-count pairs from the charger LCD driver, followed by their bytes.
 * Preserve each panel's
 * orientation, RGB/BGR setting and pixel format. */
// clang-format off
static const uint8_t lcd_init_83[] = {
    0xB1, 3, 0x05, 0x3C, 0x3C,
    0xB2, 3, 0x05, 0x3C, 0x3C,
    0xB3, 6, 0x05, 0x3C, 0x3C, 0x05, 0x3C, 0x3C,
    0xB4, 1, 0x03,
    0xC0, 3, 0x28, 0x08, 0x04,
    0xC1, 1, 0xC0,
    0xC2, 2, 0x0D, 0x00,
    0xC3, 2, 0x8D, 0x2A,
    0xC4, 2, 0x8D, 0xEE,
    0xC5, 1, 0x1A,
    0x36, 1, 0xA8,
    0xE0, 16, 0x04, 0x22, 0x07, 0x0A, 0x2E, 0x30, 0x25, 0x2A, 0x28, 0x26, 0x2E, 0x3A, 0x00, 0x01, 0x03, 0x13,
    0xE1, 16, 0x04, 0x16, 0x06, 0x0D, 0x2D, 0x26, 0x23, 0x27, 0x27, 0x25, 0x2D, 0x3B, 0x00, 0x01, 0x04, 0x13,
    0x3A, 1, 0x05,
    0x29, 0,
};

static const uint8_t lcd_init_98[] = {
    0xDF, 2, 0x98, 0x50,
    0xDE, 1, 0x00,
    0xB2, 2, 0x11, 0x00,
    0xB7, 2, 0x1D, 0x15,
    0xB9, 3, 0x17, 0x03, 0x00,
    0xBB, 6, 0x38, 0x42, 0x80, 0xBB, 0x7F, 0xEF,
    0xC1, 5, 0x24, 0x03, 0x82, 0x03, 0x82,
    0xC3, 8, 0x01, 0xA8, 0xFE, 0x3F, 0x87, 0xF2, 0xA2, 0xA2,
    0xC4, 7, 0x00, 0x00, 0x50, 0x49, 0x44, 0x35, 0x16,
    0xC8, 32,
    0x7F, 0x7D, 0x76, 0x6D, 0x2A, 0x29, 0x25, 0x27, 0x28, 0x29, 0x2A, 0x26, 0x26, 0x26, 0xA4, 0x0E,
    0x3F, 0x3D, 0x36, 0x2D, 0x2A, 0x29, 0x25, 0x27, 0x28, 0x29, 0x2A, 0x26, 0x26, 0x26, 0xA4, 0x0E,
    0xD0, 4, 0x06, 0x84, 0x98, 0x0F,
    0xD3, 2, 0x1F, 0xFF,
    0xD7, 1, 0x6B,
    0xDE, 1, 0x01,
    0xB2, 2, 0x10, 0xA2,
    0xB7, 4, 0x19, 0x15, 0x1D, 0x20,
    0xC2, 3, 0x16, 0x00, 0xEE,
    0xC5, 2, 0x11, 0x00,
    0x2A, 4, 0x00, 0x00, 0x00, 0x7F,
    0x2B, 4, 0x00, 0x00, 0x00, 0x9F,
    0x35, 1, 0x00,
    0x36, 1, 0xA0,
    0x3A, 1, 0x05,
    0x29, 0,
    0x2C, 0,
};
// clang-format on

static uint32_t          core_clock_hz;
static volatile uint32_t tick_ms;
static volatile b6neo_input_mode_t game_input_mode;
static uint8_t           lcd_controller_id;

// -----------------------------------------------------------------------------
// Function Prototypes
// -----------------------------------------------------------------------------

extern const uint32_t __vector_table[];

static void    configure_gpio(GPIO_TypeDef* port, uint32_t pins, uint32_t mode);
static bool    wait_for_bits(volatile uint32_t* reg, uint32_t mask, uint32_t value);
static void    lcd_initialize(void);
static void    lcd_write_command(uint8_t command);
static void    lcd_write_parameter(uint8_t value);
static void    lcd_send_commands(const uint8_t* table, size_t length);
static uint8_t lcd_read_id(void);
static uint8_t lcd_read_byte(void);
static void    lcd_set_full_window(void);
static void    delay_ms(uint32_t ms);
_Static_assert(B6NEO_OUTPUT_DISABLE_STATE == GPIO_PIN_RESET, "The output inhibit requires a low PB5");
_Static_assert(B6NEO_BALANCE_DISCHARGE_STATE == GPIO_PIN_SET, "The discharge outputs must be active high");

// -----------------------------------------------------------------------------
// Reset and board startup
// -----------------------------------------------------------------------------

void b6neo_early_safe_outputs(void)
{
    /* Called from Reset_Handler before C storage initialization. Only MMIO and
     * local values are allowed here.
     * Preserve SWD and release PB3/PB4 from JTAG. */
    RCC->APB2ENR |= RCC_APB2ENR_AFIOEN | RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN | RCC_APB2ENR_IOPCEN;
    (void)RCC->APB2ENR;

    /* Isolate the charger output before changing any gate-control pins. */
    set_charger_output_enable(OUTPUT_ENABLE_OFF);
    configure_gpio(B6NEO_OUTPUT_ENABLE_PORT, B6NEO_OUTPUT_ENABLE_PIN, GPIO_OUTPUT_2_MHZ);

    /* Clear inherited timer state and keep the charger PWM peripheral in reset. */
    RCC->APB2RSTR |= RCC_APB2RSTR_TIM1RST;
    RCC->APB2ENR &= ~(RCC_APB2ENR_TIM1EN | RCC_APB2ENR_ADC1EN | RCC_APB2ENR_ADC2EN | RCC_APB2ENR_ADC3EN);
    RCC->AHBENR &= ~(RCC_AHBENR_DMA1EN | RCC_AHBENR_DMA2EN);
    RCC->APB1ENR &=
        ~(RCC_APB1ENR_TIM2EN | RCC_APB1ENR_TIM3EN | RCC_APB1ENR_TIM4EN | RCC_APB1ENR_I2C1EN | RCC_APB1ENR_USBEN);

    GPIOA->BRR = BOOST_BUCK_MAIN_PINS | B6NEO_BUZZER_PIN;
    GPIOB->BRR = BOOST_BUCK_COMPLEMENT_PINS | BALANCE_PINS_B | B6NEO_FAN_PIN | B6NEO_LCD_BACKLIGHT_PIN;
    GPIOC->BRR = BALANCE_PINS_C;
    /* PB4 high matches the charger's input-overvoltage path. The downstream
     * circuit and its behavior during
     * handoff have not been traced. */
    B6NEO_INPUT_PATH_CONTROL_PORT->BSRR = B6NEO_INPUT_PATH_CONTROL_PIN;
    AFIO->MAPR                          = AFIO_MAPR_SWJ_CFG_JTAGDISABLE;

    configure_gpio(GPIOA, BOOST_BUCK_MAIN_PINS | B6NEO_BUZZER_PIN, GPIO_OUTPUT_2_MHZ);
    configure_gpio(GPIOB,
                   BOOST_BUCK_COMPLEMENT_PINS | BALANCE_PINS_B | B6NEO_FAN_PIN | B6NEO_LCD_BACKLIGHT_PIN |
                       B6NEO_INPUT_PATH_CONTROL_PIN,
                   GPIO_OUTPUT_2_MHZ);
    configure_gpio(GPIOC, BALANCE_PINS_C, GPIO_OUTPUT_2_MHZ);
    /* Release I2C and USB lines that may have been configured by the bootloader. */
    configure_gpio(GPIOB, B6NEO_USB_PD_I2C_SCL_PIN | B6NEO_USB_PD_I2C_SDA_PIN, GPIO_INPUT_FLOATING);
    configure_gpio(GPIOA, B6NEO_USB_DM_PIN | B6NEO_USB_DP_PIN, GPIO_INPUT_FLOATING);
}

void SystemInit(void)
{
    SCB->VTOR     = (uint32_t)(uintptr_t)__vector_table;
    SysTick->CTRL = 0;
    SCB->SCR      = 0;
    SCB->ICSR     = SCB_ICSR_PENDSTCLR_Msk | SCB_ICSR_PENDSVCLR_Msk;
    NVIC->ICER[0] = UINT32_MAX;
    NVIC->ICER[1] = 0x0FFFFFFFu;
    NVIC->ICPR[0] = UINT32_MAX;
    NVIC->ICPR[1] = 0x0FFFFFFFu;
    __DSB();
    __ISB();

    /* Select HSI before changing any inherited PLL settings. Use the stock
     * 8 MHz crystal and x9 PLL when
     * available. */
    RCC->CR |= RCC_CR_HSION;
    if (!wait_for_bits(&RCC->CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY))
    {
        b6neo_fatal_halt();
    }
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_HSI;
    if (!wait_for_bits(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_HSI))
    {
        b6neo_fatal_halt();
    }
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
    core_clock_hz = CORE_HSI_HZ;

    RCC->CR &= ~(RCC_CR_PLLON | RCC_CR_CSSON | RCC_CR_HSEON);
    if (!wait_for_bits(&RCC->CR, RCC_CR_PLLRDY | RCC_CR_HSERDY, 0u))
    {
        return;
    }
    RCC->CR &= ~RCC_CR_HSEBYP;
    RCC->CR |= RCC_CR_HSEON;
    if (!wait_for_bits(&RCC->CR, RCC_CR_HSERDY, RCC_CR_HSERDY))
    {
        return;
    }

    /* LATENCY field value 2 means two wait states at 72 MHz. */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY) | (2u << FLASH_ACR_LATENCY_Pos) | FLASH_ACR_PRFTBE;
    RCC->CFGR  = (RCC->CFGR & ~(RCC_CFGR_PLLSRC | RCC_CFGR_PLLXTPRE | RCC_CFGR_PLLMULL | RCC_CFGR_PPRE1)) |
                 RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL9 | RCC_CFGR_PPRE1_DIV2;
    RCC->CR |= RCC_CR_PLLON;
    if (!wait_for_bits(&RCC->CR, RCC_CR_PLLRDY, RCC_CR_PLLRDY))
    {
        return;
    }
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    if (wait_for_bits(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_PLL))
    {
        core_clock_hz = CORE_PLL_HZ;
    }
    else
    {
        RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_HSI;
        if (!wait_for_bits(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_HSI))
        {
            b6neo_fatal_halt();
        }
    }
}

void b6neo_board_init(void)
{
    B6NEO_BUTTON_UP_PORT->BSRR = B6NEO_BUTTON_UP_PIN;
    GPIOC->BSRR                = B6NEO_BUTTON_CONFIRM_PIN | B6NEO_BUTTON_DOWN_PIN;
    configure_gpio(B6NEO_BUTTON_UP_PORT, B6NEO_BUTTON_UP_PIN, GPIO_INPUT_PULL);
    configure_gpio(GPIOC, B6NEO_BUTTON_CONFIRM_PIN | B6NEO_BUTTON_DOWN_PIN, GPIO_INPUT_PULL);
    if (SysTick_Config(core_clock_hz / 1000u) != 0)
    {
        b6neo_fatal_halt();
    }
    lcd_initialize();
}

void SysTick_Handler(void)
{
    ++tick_ms;
    b6neo_input_poll(tick_ms, b6neo_buttons_raw(), game_input_mode);
}

uint32_t b6neo_millis(void)
{
    return tick_ms;
}

void b6neo_watchdog_service(void)
{
    /* Reload an inherited IWDG without starting it or changing its configuration. */
    IWDG->KR = IWDG_RELOAD_KEY;
}

uint8_t b6neo_buttons_raw(void)
{
    const uint32_t port_a = GPIOA->IDR;
    const uint32_t port_c = GPIOC->IDR;
    return ((port_a & B6NEO_BUTTON_UP_PIN) ? 0u : B6NEO_BUTTON_UP_MASK) |
           ((port_c & B6NEO_BUTTON_CONFIRM_PIN) ? 0u : B6NEO_BUTTON_ENTER_MASK) |
           ((port_c & B6NEO_BUTTON_DOWN_PIN) ? 0u : B6NEO_BUTTON_DOWN_MASK);
}

void b6neo_set_game_input_mode(b6neo_input_mode_t mode)
{
    game_input_mode = mode;
}

uint16_t b6neo_sample_game_actions(b6neo_input_mode_t mode)
{
    /* Take the snapshot between button samples. Neither rendering nor LCD output blocks sampling. */
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    game_input_mode = mode;
    const uint16_t actions = b6neo_input_update(tick_ms, b6neo_buttons_raw(), mode);
    __set_PRIMASK(interrupt_mask);
    return actions;
}

// -----------------------------------------------------------------------------
// LCD and Frame Transfer
// -----------------------------------------------------------------------------

static inline void lcd_write_byte(uint8_t byte)
{
    /* One atomic write changes all eight LCD bits and preserves the neighboring
     * GPIOC balance, mux and button
     * latches. */
    const uint32_t bits       = (uint32_t)byte << B6NEO_LCD_DATA_SHIFT;
    B6NEO_LCD_DATA_PORT->BSRR = bits | ((B6NEO_LCD_DATA_MASK ^ bits) << 16u);
    __NOP();
    B6NEO_LCD_WRITE_STROBE_PORT->BRR = B6NEO_LCD_WRITE_STROBE_PIN;
    __NOP();
    B6NEO_LCD_WRITE_STROBE_PORT->BSRR = B6NEO_LCD_WRITE_STROBE_PIN;
}

static inline void lcd_write_pixel(uint16_t color)
{
    lcd_write_byte((uint8_t)(color >> 8));
    lcd_write_byte((uint8_t)color);
}

void b6neo_lcd_present(const uint8_t* pixels, const uint16_t* palette, unsigned scale)
{
    lcd_set_full_window();
    B6NEO_LCD_REGISTER_SELECT_PORT->BSRR = B6NEO_LCD_REGISTER_SELECT_PIN;
    B6NEO_LCD_CHIP_SELECT_PORT->BRR      = B6NEO_LCD_CHIP_SELECT_PIN;
    if (scale == 1u)
    {
        for (unsigned i = 0; i < B6NEO_LCD_WIDTH_PIXELS * B6NEO_LCD_HEIGHT_PIXELS; ++i)
        {
            lcd_write_pixel(palette[pixels[i]]);
        }
    }
    else
    {
        /* Repeat each source column and row. The LCD still gets a complete
         * 160x128 stream and no
         * intermediate RGB565 framebuffer is allocated. */
        for (unsigned y = 0; y < B6NEO_LCD_HEIGHT_PIXELS; ++y)
        {
            const uint8_t* row = pixels + (y / 2u) * (B6NEO_LCD_WIDTH_PIXELS / 2u);
            for (unsigned x = 0; x < B6NEO_LCD_WIDTH_PIXELS / 2u; ++x)
            {
                const uint16_t color = palette[row[x]];
                lcd_write_pixel(color);
                lcd_write_pixel(color);
            }
        }
    }
    B6NEO_LCD_CHIP_SELECT_PORT->BSRR = B6NEO_LCD_CHIP_SELECT_PIN;
}

static void lcd_initialize(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPDEN;
    (void)RCC->APB2ENR;
    GPIOB->BSRR                       = LCD_IDLE_HIGH_PINS;
    GPIOB->BRR                        = B6NEO_LCD_REGISTER_SELECT_PIN;
    B6NEO_LCD_WRITE_STROBE_PORT->BSRR = B6NEO_LCD_WRITE_STROBE_PIN;
    B6NEO_LCD_DATA_PORT->BRR          = B6NEO_LCD_DATA_MASK;
    configure_gpio(GPIOB, LCD_CONTROL_PINS, GPIO_OUTPUT_50_MHZ);
    configure_gpio(B6NEO_LCD_WRITE_STROBE_PORT, B6NEO_LCD_WRITE_STROBE_PIN, GPIO_OUTPUT_50_MHZ);
    configure_gpio(B6NEO_LCD_DATA_PORT, B6NEO_LCD_DATA_MASK, GPIO_OUTPUT_50_MHZ);

    B6NEO_LCD_RESET_PORT->BRR = B6NEO_LCD_RESET_PIN;
    delay_ms(100u);
    B6NEO_LCD_RESET_PORT->BSRR = B6NEO_LCD_RESET_PIN;
    delay_ms(100u);
    lcd_write_command(0x11u);
    delay_ms(120u);
    lcd_controller_id = lcd_read_id();
    if (lcd_controller_id == 0x83u)
    {
        lcd_send_commands(lcd_init_83, sizeof(lcd_init_83));
    }
    else if (lcd_controller_id == 0x98u)
    {
        lcd_send_commands(lcd_init_98, sizeof(lcd_init_98));
    }
    else
    {
        b6neo_fatal_halt();
    }

    lcd_set_full_window();
    B6NEO_LCD_REGISTER_SELECT_PORT->BSRR = B6NEO_LCD_REGISTER_SELECT_PIN;
    B6NEO_LCD_CHIP_SELECT_PORT->BRR      = B6NEO_LCD_CHIP_SELECT_PIN;
    for (unsigned i = 0; i < B6NEO_LCD_WIDTH_PIXELS * B6NEO_LCD_HEIGHT_PIXELS; ++i)
    {
        lcd_write_pixel(0u);
    }
    B6NEO_LCD_CHIP_SELECT_PORT->BSRR = B6NEO_LCD_CHIP_SELECT_PIN;
    /* PB6 is the active-high backlight. Use steady GPIO drive, with no timer. */
    B6NEO_LCD_BACKLIGHT_PORT->BSRR = B6NEO_LCD_BACKLIGHT_PIN;
}

static void lcd_set_full_window(void)
{
    const uint8_t x_offset = lcd_controller_id == 0x83u ? 1u : 0u;
    const uint8_t y_offset = lcd_controller_id == 0x83u ? 2u : 0u;
    lcd_write_command(0x2Au);
    lcd_write_parameter(0u);
    lcd_write_parameter(x_offset);
    lcd_write_parameter(0u);
    lcd_write_parameter(B6NEO_LCD_WIDTH_PIXELS - 1u + x_offset);
    lcd_write_command(0x2Bu);
    lcd_write_parameter(0u);
    lcd_write_parameter(y_offset);
    lcd_write_parameter(0u);
    lcd_write_parameter(B6NEO_LCD_HEIGHT_PIXELS - 1u + y_offset);
    lcd_write_command(0x2Cu);
}

static void lcd_send_commands(const uint8_t* table, size_t length)
{
    size_t offset = 0;
    while (offset < length)
    {
        lcd_write_command(table[offset++]);
        const uint8_t count = table[offset++];
        for (uint8_t i = 0; i < count; ++i)
        {
            lcd_write_parameter(table[offset++]);
        }
    }
}

static uint8_t lcd_read_id(void)
{
    lcd_write_command(0xDAu);
    configure_gpio(B6NEO_LCD_DATA_PORT, B6NEO_LCD_DATA_MASK, GPIO_INPUT_FLOATING);
    delay_ms(1u);
    (void)lcd_read_byte();
    (void)lcd_read_byte();
    const uint8_t id = lcd_read_byte();
    delay_ms(1u);
    configure_gpio(B6NEO_LCD_DATA_PORT, B6NEO_LCD_DATA_MASK, GPIO_OUTPUT_50_MHZ);
    return id;
}

static uint8_t lcd_read_byte(void)
{
    B6NEO_LCD_CHIP_SELECT_PORT->BRR      = B6NEO_LCD_CHIP_SELECT_PIN;
    B6NEO_LCD_REGISTER_SELECT_PORT->BSRR = B6NEO_LCD_REGISTER_SELECT_PIN;
    B6NEO_LCD_READ_STROBE_PORT->BRR      = B6NEO_LCD_READ_STROBE_PIN;
    delay_ms(1u);
    const uint8_t value = (uint8_t)((B6NEO_LCD_DATA_PORT->IDR & B6NEO_LCD_DATA_MASK) >> B6NEO_LCD_DATA_SHIFT);
    delay_ms(1u);
    B6NEO_LCD_READ_STROBE_PORT->BSRR = B6NEO_LCD_READ_STROBE_PIN;
    B6NEO_LCD_CHIP_SELECT_PORT->BSRR = B6NEO_LCD_CHIP_SELECT_PIN;
    return value;
}

static void lcd_write_command(uint8_t command)
{
    B6NEO_LCD_REGISTER_SELECT_PORT->BRR = B6NEO_LCD_REGISTER_SELECT_PIN;
    B6NEO_LCD_CHIP_SELECT_PORT->BRR     = B6NEO_LCD_CHIP_SELECT_PIN;
    lcd_write_byte(command);
    B6NEO_LCD_CHIP_SELECT_PORT->BSRR = B6NEO_LCD_CHIP_SELECT_PIN;
}

static void lcd_write_parameter(uint8_t value)
{
    B6NEO_LCD_REGISTER_SELECT_PORT->BSRR = B6NEO_LCD_REGISTER_SELECT_PIN;
    B6NEO_LCD_CHIP_SELECT_PORT->BRR      = B6NEO_LCD_CHIP_SELECT_PIN;
    lcd_write_byte(value);
    B6NEO_LCD_CHIP_SELECT_PORT->BSRR = B6NEO_LCD_CHIP_SELECT_PIN;
}

// -----------------------------------------------------------------------------
// GPIO, Timing and Fatal Handlers
// -----------------------------------------------------------------------------

static void configure_gpio(GPIO_TypeDef* port, uint32_t pins, uint32_t mode)
{
    for (unsigned pin = 0; pin < 16u; ++pin)
    {
        if ((pins & (1u << pin)) == 0)
        {
            continue;
        }
        volatile uint32_t* const config = pin < 8u ? &port->CRL : &port->CRH;
        const unsigned           shift  = (pin % 8u) * 4u;
        *config                         = (*config & ~(0xFu << shift)) | (mode << shift);
    }
}

static bool wait_for_bits(volatile uint32_t* reg, uint32_t mask, uint32_t value)
{
    for (uint32_t count = 0; count < CLOCK_READY_POLLS; ++count)
    {
        if ((*reg & mask) == value)
        {
            return true;
        }
        if ((count & 0xFFFu) == 0)
        {
            b6neo_watchdog_service();
        }
    }
    return false;
}

static void delay_ms(uint32_t ms)
{
    const uint32_t start = b6neo_millis();
    while (b6neo_millis() - start < ms)
    {
        b6neo_watchdog_service();
        __WFI();
    }
}

void b6neo_fatal_halt(void)
{
    __disable_irq();
    b6neo_early_safe_outputs();
    for (;;)
    {
        /* Avoid a watchdog reset into unknown bootloader pin states. */
        b6neo_watchdog_service();
    }
}

void NMI_Handler(void)
{
    b6neo_fatal_halt();
}
void HardFault_Handler(void)
{
    b6neo_fatal_halt();
}
void MemManage_Handler(void)
{
    b6neo_fatal_halt();
}
void BusFault_Handler(void)
{
    b6neo_fatal_halt();
}
void UsageFault_Handler(void)
{
    b6neo_fatal_halt();
}
