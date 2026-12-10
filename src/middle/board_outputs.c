#include "middle/board_outputs.h"
#include "debug_fault_log.h"

#if B6NEO_DEBUG
#include "b6neo_hardware.h"
#include "init.h"
#include "middle/pwm.h"
#include "misc_io.h"

#define PORT_B_ACTUATORS                                                                                               \
    (B6NEO_INPUT_PATH_CONTROL_PIN | B6NEO_OUTPUT_ENABLE_PIN | B6NEO_FAN_PIN | B6NEO_BALANCE_CELL_3_PIN |               \
     B6NEO_BALANCE_CELL_4_PIN | B6NEO_BALANCE_CELL_5_PIN | B6NEO_BALANCE_CELL_6_PIN)
#define PORT_C_ACTUATORS (B6NEO_BALANCE_CELL_1_PIN | B6NEO_BALANCE_CELL_2_PIN)

typedef struct
{
    uint16_t arr;
    uint16_t ccr1;
    uint16_t ccr2;
    bool     enabled;
} simulated_pwm_t;

static volatile bool   simulation_enabled;
static uint16_t        port_b_latch;
static uint16_t        port_c_latch;
static simulated_pwm_t power_pwm;
static simulated_pwm_t buzzer_pwm;

// -----------------------------------------------------------------------------
// Function Prototypes
// -----------------------------------------------------------------------------

static void             hold_pwm_pins_low(GPIO_TypeDef* port, uint16_t pins);
static simulated_pwm_t* pwm_shadow(const TIM_HandleTypeDef* timer);

// -----------------------------------------------------------------------------
// Simulation and Output Routing
// -----------------------------------------------------------------------------

void enable_simulated_outputs(void)
{
    /* This command runs in the foreground after board initialization. Keep ISR output writers out until the physical
     * pins are parked and the latch is set. */
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    if (!simulation_enabled)
    {
        port_b_latch = (uint16_t)GPIOB->ODR & PORT_B_ACTUATORS;
        port_c_latch = (uint16_t)GPIOC->ODR & PORT_C_ACTUATORS;
        set_charger_output_enable(OUTPUT_ENABLE_OFF);
        power_pwm.enabled = (output_pwm_timer.Instance->BDTR & TIM_BDTR_MOE) != 0u;
        stop_output_pwm_channels();
        HAL_GPIO_WritePin(GPIOB,
                          PORT_B_ACTUATORS & ~(B6NEO_INPUT_PATH_CONTROL_PIN | B6NEO_OUTPUT_ENABLE_PIN),
                          GPIO_PIN_RESET);
        HAL_GPIO_WritePin(GPIOC, PORT_C_ACTUATORS, GPIO_PIN_RESET);
        /* PB4 uses the same physical state as the stock DC input overvoltage path. */
        HAL_GPIO_WritePin(B6NEO_INPUT_PATH_CONTROL_PORT, B6NEO_INPUT_PATH_CONTROL_PIN, GPIO_PIN_SET);

        power_pwm.arr  = __HAL_TIM_GET_AUTORELOAD(&output_pwm_timer);
        power_pwm.ccr1 = __HAL_TIM_GET_COMPARE(&output_pwm_timer, B6NEO_BOOST_PWM_CHANNEL);
        power_pwm.ccr2 = __HAL_TIM_GET_COMPARE(&output_pwm_timer, B6NEO_BUCK_PWM_CHANNEL);
        clear_output_pwm_compares();

        buzzer_pwm.arr     = __HAL_TIM_GET_AUTORELOAD(&buzzer_pwm_timer);
        buzzer_pwm.ccr1    = __HAL_TIM_GET_COMPARE(&buzzer_pwm_timer, B6NEO_BUZZER_TIMER_CHANNEL);
        buzzer_pwm.enabled = (buzzer_pwm_timer.Instance->CCER & TIM_CCER_CC1E) != 0u;
        HAL_TIM_PWM_Stop(&buzzer_pwm_timer, B6NEO_BUZZER_TIMER_CHANNEL);
        __HAL_TIM_SET_COMPARE(&buzzer_pwm_timer, B6NEO_BUZZER_TIMER_CHANNEL, 0);

        hold_pwm_pins_low(GPIOA, B6NEO_BOOST_PWM_PIN | B6NEO_BUCK_PWM_PIN | B6NEO_BUZZER_PIN);
        hold_pwm_pins_low(GPIOB, B6NEO_BOOST_PWM_COMPLEMENT_PIN | B6NEO_BUCK_PWM_COMPLEMENT_PIN);
        simulation_enabled = true;
    }
    __set_PRIMASK(irq_mask);
}

bool board_outputs_are_simulated(void)
{
    return simulation_enabled;
}

bool board_simulated_pwm_is_enabled(void)
{
    return simulation_enabled && power_pwm.enabled;
}

bool simulate_power_pwm_enable(bool enabled)
{
    if (simulation_enabled)
    {
        if (power_pwm.enabled != enabled)
        {
            power_pwm.enabled = enabled;
            debug_trace_event(DEBUG_TRACE_PWM, enabled);
        }
        return true;
    }
    return false;
}

void board_write_output_pin(GPIO_TypeDef* port, uint16_t pins, GPIO_PinState state)
{
    if (!simulation_enabled)
    {
        HAL_GPIO_WritePin(port, pins, state);
        return;
    }

    /* ADC and foreground code can write different actuator bits on the same port. */
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    uint16_t* const latch = port == GPIOB ? &port_b_latch : &port_c_latch;
    if (state == GPIO_PIN_SET)
    {
        *latch |= pins;
    }
    else
    {
        *latch &= (uint16_t)~pins;
    }
    __set_PRIMASK(irq_mask);
}

uint16_t board_read_output_latch(const GPIO_TypeDef* port)
{
    const uint16_t latch = (uint16_t)port->ODR;
    if (simulation_enabled && port == GPIOB)
    {
        return (latch & (uint16_t)~PORT_B_ACTUATORS) | port_b_latch;
    }
    if (simulation_enabled && port == GPIOC)
    {
        return (latch & (uint16_t)~PORT_C_ACTUATORS) | port_c_latch;
    }
    return latch;
}

uint16_t board_read_output_levels(const GPIO_TypeDef* port, uint16_t levels)
{
    if (simulation_enabled && port == GPIOA)
    {
        /* A simulated PWM pin is set if the command drives it high during any part of a cycle. The power stage uses
         * active-high PWM2. */
        return (levels & (uint16_t)~(B6NEO_BUCK_PWM_PIN | B6NEO_BOOST_PWM_PIN | B6NEO_BUZZER_PIN)) |
               (power_pwm.enabled && power_pwm.ccr2 <= power_pwm.arr ? B6NEO_BUCK_PWM_PIN : 0u) |
               (power_pwm.enabled && power_pwm.ccr1 <= power_pwm.arr ? B6NEO_BOOST_PWM_PIN : 0u) |
               (buzzer_pwm.enabled && buzzer_pwm.ccr1 != 0u ? B6NEO_BUZZER_PIN : 0u);
    }
    if (simulation_enabled && port == GPIOB)
    {
        return (levels &
                (uint16_t)~(PORT_B_ACTUATORS | B6NEO_BUCK_PWM_COMPLEMENT_PIN | B6NEO_BOOST_PWM_COMPLEMENT_PIN)) |
               port_b_latch | (power_pwm.enabled && power_pwm.ccr2 != 0u ? B6NEO_BUCK_PWM_COMPLEMENT_PIN : 0u) |
               (power_pwm.enabled && power_pwm.ccr1 != 0u ? B6NEO_BOOST_PWM_COMPLEMENT_PIN : 0u);
    }
    if (simulation_enabled && port == GPIOC)
    {
        return (levels & (uint16_t)~PORT_C_ACTUATORS) | port_c_latch;
    }
    return levels;
}

void board_write_pwm_compare(TIM_HandleTypeDef* timer, uint32_t channel, uint16_t compare)
{
    if (simulation_enabled)
    {
        simulated_pwm_t* const shadow = pwm_shadow(timer);
        uint16_t* const        ccr    = channel == TIM_CHANNEL_1 ? &shadow->ccr1 : &shadow->ccr2;
        *ccr                          = compare;
    }
    else
    {
        __HAL_TIM_SET_COMPARE(timer, channel, compare);
    }
}

uint16_t board_read_pwm_compare(const TIM_HandleTypeDef* timer, uint32_t channel)
{
    if (simulation_enabled)
    {
        const simulated_pwm_t* const shadow = pwm_shadow(timer);
        return channel == TIM_CHANNEL_1 ? shadow->ccr1 : shadow->ccr2;
    }
    return __HAL_TIM_GET_COMPARE(timer, channel);
}

void board_write_pwm_period(TIM_HandleTypeDef* timer, uint16_t period)
{
    if (simulation_enabled)
    {
        pwm_shadow(timer)->arr = period;
    }
    else
    {
        __HAL_TIM_SET_AUTORELOAD(timer, period);
    }
}

uint16_t board_read_pwm_period(const TIM_HandleTypeDef* timer)
{
    return simulation_enabled ? pwm_shadow(timer)->arr : __HAL_TIM_GET_AUTORELOAD(timer);
}

void board_set_aux_pwm_enabled(TIM_HandleTypeDef* timer, uint32_t channel, bool enabled)
{
    if (simulation_enabled)
    {
        pwm_shadow(timer)->enabled = enabled;
    }
    else if (enabled)
    {
        HAL_TIM_PWM_Start(timer, channel);
    }
    else
    {
        HAL_TIM_PWM_Stop(timer, channel);
    }
}

static void hold_pwm_pins_low(GPIO_TypeDef* port, uint16_t pins)
{
    GPIO_InitTypeDef config = {.Pin = pins, .Mode = GPIO_MODE_OUTPUT_PP, .Speed = GPIO_SPEED_FREQ_LOW};
    HAL_GPIO_WritePin(port, pins, GPIO_PIN_RESET);
    HAL_GPIO_Init(port, &config);
}

static simulated_pwm_t* pwm_shadow(const TIM_HandleTypeDef* timer)
{
    if (timer == &output_pwm_timer)
    {
        return &power_pwm;
    }
    return &buzzer_pwm;
}
#endif
