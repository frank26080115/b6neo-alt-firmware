/* Display previews for product photography. */

#include "ui_demo.h"

#if B6NEO_DEMO
#include "charge_mgnt.h"
#include "hw_self_test.h"
#include "lv_utils.h"
#include "screens.h"
#include "stm32f1xx_hal.h"
#include "ui_fonts.h"

#if B6NEO_DEBUG
#include <string.h>

#include "calibration.h"
#include "middle/adc.h"
#include "middle/board_outputs.h"
#endif

#if B6NEO_SPLASH
#include "data/splash.h"
#endif

enum
{
    DEMO_SPLASH_SECONDS = 30
};

static const ui_charge_demo_t charge_demo = {
    .pack_mv        = 23520,
    .current_ma     = 8503,
    .cell_mv        = {3918, 3941, 3917, 3916, 3915, 3913},
    .capacity_mah   = 1800,
    .elapsed_s      = 12 * 60 + 43,
    .charge_percent = 60,
    .bleed_mask     = 1u << 1,
};

typedef enum
{
#if B6NEO_SPLASH
    DEMO_ROW_CHARGEBOY,
    DEMO_ROW_CHARGEMON,
    DEMO_ROW_PIP_BOY,
#endif
#if B6NEO_GAME
    DEMO_ROW_GAME,
#endif
    DEMO_ROW_CHARGE,
    DEMO_ROW_BACK,
    DEMO_ROW_COUNT,
} demo_row_t;

static const char* const demo_row_labels[DEMO_ROW_COUNT] = {
#if B6NEO_SPLASH
    [DEMO_ROW_CHARGEBOY] = "ChargeBoy Color",
    [DEMO_ROW_CHARGEMON] = "ChargeMon",
    [DEMO_ROW_PIP_BOY]   = "Pip-Boy",
#endif
#if B6NEO_GAME
    [DEMO_ROW_GAME] = "Game",
#endif
    [DEMO_ROW_CHARGE] = "6S Charge Demo",
    [DEMO_ROW_BACK]   = "Back",
};

static bool       charge_demo_active;
static bool       charge_demo_from_menu;
static lv_obj_t*  demo_menu;
static lv_obj_t*  demo_title;
static lv_obj_t*  demo_list;
static lv_obj_t*  demo_rows[DEMO_ROW_COUNT];
static demo_row_t selected_row;

#if B6NEO_DEBUG
enum
{
    DEMO_INPUT_MV = 24000,
    ADC_MAX_COUNT = 4095
};
static int16_t saved_adc_readings[ADC_SIMULATED_RESULT_COUNT];
#endif

#if B6NEO_SPLASH

static lv_obj_t*  debug_splash_widget;
static lv_task_t* debug_splash_task;
static uint32_t   debug_splash_started_ms;
static uint32_t   debug_splash_duration_ms;

static void service_debug_splash(lv_task_t* task);
static void close_debug_splash(void);
#endif

static bool start_charge_demo(bool from_menu);
#if B6NEO_DEBUG
static bool  apply_charge_demo_adc(void);
static float calibration_coefficient(unsigned index);
static bool  demo_adc_count(float reading, unsigned gain_index, float offset, int16_t* count);
#endif

void open_demo_menu(void)
{
    active_screen_id = B6NEO_SCREEN_DEMO;
    demo_menu        = lv_obj_create(lv_scr_act(), NULL);
    lv_obj_set_size(demo_menu, get_active_screen_width(), get_active_screen_height());
    lv_obj_set_pos(demo_menu, 0, 0);

    init_shared_menu_list_styles(B6NEO_MENU_FONT);
    demo_title = lv_label_create(demo_menu, NULL);
    lv_obj_set_style(demo_title, &shared_menu_list_styles.released_row);
    lv_label_set_text(demo_title, "Demo");
    lv_obj_align(demo_title, demo_menu, LV_ALIGN_IN_TOP_LEFT, 10, 5);

    demo_list = lv_list_create(demo_menu, NULL);
    lv_obj_set_size(demo_list, get_active_screen_width(), get_active_screen_height() - 26);
    lv_obj_align(demo_list, demo_menu, LV_ALIGN_IN_BOTTOM_LEFT, 0, 0);
    lv_list_set_style(demo_list, LV_LIST_STYLE_BTN_REL, &shared_menu_list_styles.released_row);
    lv_list_set_style(demo_list, LV_LIST_STYLE_BTN_PR, &shared_menu_list_styles.pressed_row);
    lv_list_set_style(demo_list, LV_LIST_STYLE_BG, &shared_menu_list_styles.background);
    lv_list_set_style(demo_list, LV_LIST_STYLE_SCRL, &shared_menu_list_styles.scrollable);
    lv_page_set_anim_time(demo_list, 0);
    for (unsigned row = 0; row < DEMO_ROW_COUNT; ++row)
    {
        demo_rows[row] = lv_list_add_btn(demo_list, NULL, demo_row_labels[row]);
    }
    lv_list_set_btn_selected(demo_list, demo_rows[selected_row]);
    lv_list_focus(demo_rows[selected_row], LV_ANIM_OFF);
}

void close_demo_menu(void)
{
    lv_obj_del(demo_menu);
    demo_menu = NULL;
}

void handle_demo_menu_key(b6neo_keypad_action_t action)
{
    if (action == B6NEO_KEY_PA10_TAP || action == B6NEO_KEY_PC14_TAP)
    {
        const unsigned step = action == B6NEO_KEY_PA10_TAP ? DEMO_ROW_COUNT - 1u : 1u;
        selected_row        = (demo_row_t)((selected_row + step) % DEMO_ROW_COUNT);
        lv_label_set_text(demo_title, "Demo");
        lv_list_set_btn_selected(demo_list, demo_rows[selected_row]);
        lv_list_focus(demo_rows[selected_row], LV_ANIM_OFF);
        return;
    }
    if (action != B6NEO_KEY_PC15_TAP && action != B6NEO_KEY_PC15_HOLD)
    {
        return;
    }

    bool started;
    switch (selected_row)
    {
#if B6NEO_SPLASH
    case DEMO_ROW_CHARGEBOY:
    case DEMO_ROW_CHARGEMON:
    case DEMO_ROW_PIP_BOY:
        started = show_debug_splash(selected_row - DEMO_ROW_CHARGEBOY, DEMO_SPLASH_SECONDS);
        break;
#endif
#if B6NEO_GAME
    case DEMO_ROW_GAME:
        started = push_screen_and_request_transition(B6NEO_SCREEN_GAME) != 0;
        if (started)
        {
            active_screen_id = B6NEO_SCREEN_GAME;
        }
        break;
#endif
    case DEMO_ROW_CHARGE:
        started = start_charge_demo(true);
        break;
    case DEMO_ROW_BACK:
        if (pop_screen_and_request_transition())
        {
            active_screen_id = get_requested_screen_id();
        }
        return;
    default:
        return;
    }
    if (!started)
    {
        lv_label_set_text(demo_title, "Demo unavailable");
    }
}

bool handle_demo_preview_key(b6neo_keypad_action_t action)
{
    const bool confirm = action == B6NEO_KEY_PC15_TAP || action == B6NEO_KEY_PC15_HOLD;
#if B6NEO_SPLASH
    if (debug_splash_is_active())
    {
        if (confirm)
        {
            close_debug_splash();
        }
        return true;
    }
#endif
    if (charge_demo_active)
    {
        if (confirm)
        {
            stop_debug_charge_demo();
        }
        return true;
    }
    return false;
}

#if B6NEO_DEBUG
bool start_debug_charge_demo(void)
{
    return start_charge_demo(false);
}
#endif

static bool start_charge_demo(bool from_menu)
{
    if (charge_demo_active)
    {
        return true;
    }
    if (!charger_startup_checks_allow_output() || startup_warning_active || startup_splash_is_active() ||
        charger_fatal_fault() != CHARGER_FAULT_NONE || !charger_outputs_are_idle())
    {
        return false;
    }

    if (from_menu)
    {
        if (!push_screen_and_request_transition(B6NEO_SCREEN_MAIN_CHARGER))
        {
            return false;
        }
        active_screen_id = B6NEO_SCREEN_MAIN_CHARGER;
    }
#if B6NEO_DEBUG
    else if (!apply_charge_demo_adc())
    {
        return false;
    }
#endif
    clear_queued_keypad_actions();
    /* Freeze the dashboard without starting the charger state machine. */
    charge_demo_from_menu = from_menu;
    charge_demo_active    = true;
    if (!from_menu)
    {
        show_idle_charger_dashboard();
    }
    return true;
}

#if B6NEO_DEBUG
static bool apply_charge_demo_adc(void)
{
    int16_t cells[B6NEO_MAX_BALANCE_CELLS];
    int16_t input, pack, current;
    if (!demo_adc_count(DEMO_INPUT_MV, ADC_CAL_INPUT_VOLTAGE_GAIN, 0, &input) ||
        !demo_adc_count(charge_demo.pack_mv, ADC_CAL_OUTPUT_VOLTAGE_GAIN, 0, &pack) ||
        !demo_adc_count(charge_demo.current_ma,
                        ADC_CAL_OUTPUT_CURRENT_GAIN,
                        calibration_coefficient(ADC_CAL_OUTPUT_CURRENT_ZERO),
                        &current))
    {
        return false;
    }
    for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
    {
        if (!demo_adc_count(charge_demo.cell_mv[cell], ADC_CAL_CELL_VOLTAGE_GAIN_FIRST + cell, 0, &cells[cell]))
        {
            return false;
        }
    }

    enable_simulated_outputs();
    const uint32_t irq_mask = __get_PRIMASK();
    __disable_irq();
    for (unsigned slot = 0; slot < ADC_SIMULATED_RESULT_COUNT; ++slot)
    {
        saved_adc_readings[slot] = adc_simulated_readings[slot];
    }
    for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
    {
        adc_simulated_readings[ADC1_RESULT_CELL_1 + cell] = cells[cell];
    }
    adc_simulated_readings[ADC1_RESULT_INPUT_VOLTAGE]         = input;
    adc_simulated_readings[ADC1_RESULT_OUTPUT_VOLTAGE]        = pack;
    adc_simulated_readings[ADC1_RESULT_OUTPUT_CURRENT]        = current;
    adc_simulated_readings[ADC_SIMULATED_ADC2_OUTPUT_VOLTAGE] = pack;
    __set_PRIMASK(irq_mask);
    return true;
}
#endif

bool stop_debug_charge_demo(void)
{
    if (!charge_demo_active)
    {
        return false;
    }
    if (charge_demo_from_menu)
    {
        if (!pop_screen_and_request_transition())
        {
            return false;
        }
        active_screen_id = get_requested_screen_id();
    }
#if B6NEO_DEBUG
    else
    {
        const uint32_t irq_mask = __get_PRIMASK();
        __disable_irq();
        for (unsigned slot = 0; slot < ADC_SIMULATED_RESULT_COUNT; ++slot)
        {
            adc_simulated_readings[slot] = saved_adc_readings[slot];
        }
        __set_PRIMASK(irq_mask);
    }
#endif
    charge_demo_active = false;
    clear_queued_keypad_actions();
    if (!charge_demo_from_menu)
    {
        show_idle_charger_dashboard();
    }
    return true;
}

const ui_charge_demo_t* get_debug_charge_demo(void)
{
    return charge_demo_active ? &charge_demo : NULL;
}

#if B6NEO_SPLASH
bool show_debug_splash(unsigned image, uint16_t seconds)
{
    if (image >= splash_image_count || seconds == 0 || startup_splash_is_active() || startup_warning_active ||
        !charger_startup_checks_allow_output() || charger_fault_is_active())
    {
        return false;
    }

    if (debug_splash_widget == NULL)
    {
        debug_splash_widget = lv_img_create(lv_layer_top(), NULL);
        if (debug_splash_widget == NULL)
        {
            return false;
        }
        debug_splash_task = lv_task_create(service_debug_splash, 20, LV_TASK_PRIO_HIGH, NULL);
        if (debug_splash_task == NULL)
        {
            lv_obj_del(debug_splash_widget);
            debug_splash_widget = NULL;
            return false;
        }
    }
    lv_img_set_src(debug_splash_widget, &splash_images[image]);
    lv_obj_align(debug_splash_widget, lv_layer_top(), LV_ALIGN_CENTER, 0, 0);
    debug_splash_duration_ms = (uint32_t)seconds * 1000u;
    debug_splash_started_ms  = HAL_GetTick();
    return true;
}

bool debug_splash_is_active(void)
{
    return debug_splash_widget != NULL;
}

static void service_debug_splash(lv_task_t* task)
{
    (void)task;
    if (HAL_GetTick() - debug_splash_started_ms >= debug_splash_duration_ms || charger_fault_is_active())
    {
        close_debug_splash();
    }
}

static void close_debug_splash(void)
{
    lv_obj_del(debug_splash_widget);
    debug_splash_widget = NULL;
    lv_task_del(debug_splash_task);
    debug_splash_task = NULL;
}
#endif

#if B6NEO_DEBUG
static float calibration_coefficient(unsigned index)
{
    float value;
    memcpy(&value, &adc_calibration_table.coefficient_bits[index], sizeof(value));
    return value;
}

static bool demo_adc_count(float reading, unsigned gain_index, float offset, int16_t* count)
{
    const float gain = calibration_coefficient(gain_index);
    if (!(gain > 0.0f))
    {
        return false;
    }
    const float raw_count = (reading / gain + offset) / 16.0f;
    if (!(raw_count >= 0.0f && raw_count <= ADC_MAX_COUNT))
    {
        return false;
    }
    *count = (int16_t)(raw_count + 0.5f);
    return true;
}
#endif
#endif
