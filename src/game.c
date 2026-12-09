/* The game owns its widget tree. The charger keeps running while it is open. */

#include "game.h"

#include <stddef.h>
#include <stdlib.h>

#include "charge_mgnt.h"
#include "game_conf.h"
#include "nvm_config.h"
#include "screens.h"
#include "stm32f1xx_hal.h"
#include "ui_color.h"
#include "ui_fonts.h"

/* The sprite backgrounds are #888888, which the PNG converter stores as RGB565 0x8C51. */
static const lv_style_t game_style = {
#if LV_USE_DEBUG && LV_USE_ASSERT_STYLE
    .debug_sentinel = LV_STYLE_DEGUG_SENTINEL_VALUE,
#endif
    .body  = {.main_color = LV_COLOR_FROM16(0x8C51), .grad_color = LV_COLOR_FROM16(0x8C51), .opa = LV_OPA_COVER},
    .text  = {.color = LV_COLOR_RED, .font = B6NEO_SMALL_FONT, .opa = LV_OPA_COVER},
    .image = {.opa = LV_OPA_COVER},
};

static const lv_style_t charge_complete_style = {
#if LV_USE_DEBUG && LV_USE_ASSERT_STYLE
    .debug_sentinel = LV_STYLE_DEGUG_SENTINEL_VALUE,
#endif
    .text = {.color = LV_COLOR_FROM16(0x0220), .font = B6NEO_SMALL_FONT, .opa = LV_OPA_COVER},
};

_Static_assert(GAME_ENTRY_TAPS >= 2u && GAME_ENTRY_TAPS <= UINT8_MAX, "Game entry requires consecutive taps");
_Static_assert(GAME_FRAME_MS > 0 && GAME_BATTERY_PIXELS_PER_FRAME > 0, "Game frames must move the battery");
_Static_assert(GAME_SHOT_COOLDOWN_MS >= GAME_SHOT_DURATION_MS, "Cooldown must cover the shot animation");

typedef enum
{
    GAME_TOP_LANE,
    GAME_BOTTOM_LANE,
    GAME_LANE_COUNT,
} game_lane_t;

typedef struct
{
    lv_obj_t*   board;
    lv_obj_t*   telemetry;
    lv_obj_t*   battery;
    lv_obj_t*   extinguisher;
    lv_obj_t*   shot;
    lv_obj_t*   explosion;
    uint32_t    last_frame_ms;
    uint32_t    last_telemetry_ms;
    uint32_t    last_shot_ms;
    uint32_t    lost_ms;
    uint16_t    observed_faults;
    uint16_t    shown_centivolts;
    uint16_t    shown_centiamps;
    uint16_t    shown_target_centivolts;
    lv_coord_t  play_top;
    game_lane_t battery_lane;
    bool        shot_visible;
    bool        lost;
    bool        shown_charge_complete;
    char        telemetry_text[32];
} game_state_t;

LV_IMG_DECLARE(game_battery);
LV_IMG_DECLARE(game_explosion);
LV_IMG_DECLARE(game_extinguisher_idle);
LV_IMG_DECLARE(game_extinguisher_shot);

static game_state_t          game;
static b6neo_keypad_action_t last_entry_action;
static uint32_t              last_entry_tap_ms;
static uint8_t               entry_taps;

static lv_obj_t* create_sprite(const lv_img_dsc_t* sprite);
static void      restart_game(uint32_t now_ms);
static void      spawn_battery(void);
static void      show_explosion(uint32_t now_ms);
static bool      battery_collides(int32_t next_x);
static void      position_extinguisher(lv_coord_t y);
static void      refresh_telemetry(uint32_t now_ms);
static bool      is_game_charge_complete(void);
static uint16_t  charge_target_centivolts(void);
static uint16_t  read_charger_faults(void);

bool game_check_entry_gesture(b6neo_keypad_action_t action, bool on_dashboard)
{
    if (action == B6NEO_KEY_NONE)
    {
        return false;
    }
    if (action != B6NEO_KEY_PA10_TAP && action != B6NEO_KEY_PC14_TAP)
    {
        entry_taps = 0;
        return false;
    }

    const uint32_t now_ms = HAL_GetTick();
    if (entry_taps > 0 && action == last_entry_action && now_ms - last_entry_tap_ms <= GAME_ENTRY_MAX_TAP_GAP_MS)
    {
        ++entry_taps;
    }
    else
    {
        entry_taps = on_dashboard ? 1 : 0;
    }
    last_entry_action = action;
    last_entry_tap_ms = now_ms;
    if (entry_taps == GAME_ENTRY_TAPS)
    {
        entry_taps = 0;
        return true;
    }
    return false;
}

void game_open(void)
{
    game.board = lv_obj_create(lv_scr_act(), NULL);
    if (game.board == NULL)
    {
        return;
    }
    lv_obj_set_style(game.board, &game_style);
    lv_obj_set_size(game.board, lv_disp_get_hor_res(NULL), lv_disp_get_ver_res(NULL));
    lv_obj_set_pos(game.board, 0, 0);

    game.telemetry    = lv_label_create(game.board, NULL);
    game.battery      = create_sprite(&game_battery);
    game.extinguisher = create_sprite(&game_extinguisher_idle);
    game.shot         = create_sprite(&game_extinguisher_shot);
    game.explosion    = create_sprite(&game_explosion);
    if (game.telemetry == NULL || game.battery == NULL || game.extinguisher == NULL || game.shot == NULL ||
        game.explosion == NULL)
    {
        game_close();
        return;
    }

    lv_obj_set_style(game.telemetry, &game_style);
    lv_label_set_align(game.telemetry, LV_LABEL_ALIGN_LEFT);
    lv_obj_set_pos(game.telemetry, 3, 1);
    game.play_top         = B6NEO_SMALL_FONT->line_height + 2;
    game.observed_faults  = read_charger_faults();
    const uint32_t now_ms = HAL_GetTick();
    refresh_telemetry(now_ms);
    restart_game(now_ms);
}

void game_update(void)
{
    /* Return to the normal fault display so charger alarms are still visible and audible. */
    const uint16_t faults = read_charger_faults();
    if (game.board == NULL || (faults != 0 && faults != game.observed_faults))
    {
        show_idle_charger_dashboard();
        return;
    }
    game.observed_faults = faults;

    const uint32_t now_ms = HAL_GetTick();
    if (now_ms - game.last_telemetry_ms >= GAME_TELEMETRY_REFRESH_MS)
    {
        refresh_telemetry(now_ms);
    }
    if (game.lost)
    {
        if (now_ms - game.lost_ms >= GAME_EXPLOSION_DURATION_MS)
        {
            restart_game(now_ms);
        }
        return;
    }
    if (game.shot_visible && now_ms - game.last_shot_ms >= GAME_SHOT_DURATION_MS)
    {
        game.shot_visible = false;
        lv_obj_set_hidden(game.shot, true);
        const lv_coord_t rest_y = (lv_obj_get_height(game.board) + game.play_top - game_extinguisher_idle.header.h) / 2;
        position_extinguisher(rest_y);
    }

    const uint32_t frames = (now_ms - game.last_frame_ms) / GAME_FRAME_MS;
    const int32_t  next_x = lv_obj_get_x(game.battery) + (int32_t)(frames * GAME_BATTERY_PIXELS_PER_FRAME);
    if (battery_collides(next_x))
    {
        show_explosion(now_ms);
        return;
    }
    if (frames != 0)
    {
        game.last_frame_ms += frames * GAME_FRAME_MS;
        if (next_x >= lv_obj_get_width(game.board))
        {
            spawn_battery();
        }
        else
        {
            lv_obj_set_x(game.battery, (lv_coord_t)next_x);
        }
    }
}

void game_close(void)
{
    if (game.board != NULL)
    {
        lv_obj_del(game.board);
    }
    game = (game_state_t){0};
}

void game_handle_key(b6neo_keypad_action_t action)
{
    if (action == B6NEO_KEY_PC15_TAP || action == B6NEO_KEY_PC15_HOLD)
    {
#if B6NEO_DEMO
        pop_screen_and_request_transition();
#else
        show_idle_charger_dashboard();
#endif
        return;
    }
    if (game.board == NULL || game.lost || (action != B6NEO_KEY_PA10_TAP && action != B6NEO_KEY_PC14_TAP))
    {
        return;
    }

    const uint32_t now_ms = HAL_GetTick();
    if (now_ms - game.last_shot_ms < GAME_SHOT_COOLDOWN_MS)
    {
        return;
    }
    const game_lane_t lane = action == B6NEO_KEY_PA10_TAP ? GAME_TOP_LANE : GAME_BOTTOM_LANE;
    const lv_coord_t  y =
        lane == GAME_TOP_LANE ? game.play_top : lv_obj_get_height(game.board) - game_extinguisher_idle.header.h;
    position_extinguisher(y);
    if (battery_collides(lv_obj_get_x(game.battery)))
    {
        show_explosion(now_ms);
        return;
    }
    game.last_shot_ms = now_ms;
    game.shot_visible = true;
    lv_obj_set_hidden(game.shot, false);

    const int32_t muzzle_x      = lv_obj_get_x(game.extinguisher);
    const int32_t battery_left  = lv_obj_get_x(game.battery);
    const int32_t battery_right = battery_left + (int32_t)game_battery.header.w;
    if (game.battery_lane == lane && battery_left < muzzle_x &&
        battery_right >= muzzle_x - (int32_t)GAME_SHOT_RANGE_PIXELS)
    {
        spawn_battery();
    }
}

static void restart_game(uint32_t now_ms)
{
    game.lost          = false;
    game.shot_visible  = false;
    game.last_frame_ms = now_ms;
    game.last_shot_ms  = now_ms - GAME_SHOT_COOLDOWN_MS;
    lv_obj_set_hidden(game.explosion, true);
    lv_obj_set_hidden(game.shot, true);
    const lv_coord_t rest_y = (lv_obj_get_height(game.board) + game.play_top - game_extinguisher_idle.header.h) / 2;
    position_extinguisher(rest_y);
    lv_obj_set_hidden(game.extinguisher, false);
    spawn_battery();
    lv_obj_set_hidden(game.battery, false);
}

static void spawn_battery(void)
{
    game.battery_lane            = (game_lane_t)(rand() % GAME_LANE_COUNT);
    const lv_coord_t lane_height = (lv_obj_get_height(game.board) - game.play_top) / GAME_LANE_COUNT;
    const lv_coord_t y = game.play_top + game.battery_lane * lane_height + (lane_height - game_battery.header.h) / 2;
    lv_obj_set_pos(game.battery, 0, y);
}

static void show_explosion(uint32_t now_ms)
{
    game.lost    = true;
    game.lost_ms = now_ms;
    lv_obj_set_hidden(game.battery, true);
    lv_obj_set_hidden(game.extinguisher, true);
    lv_obj_set_hidden(game.shot, true);
    lv_obj_align(game.explosion, game.board, LV_ALIGN_IN_RIGHT_MID, 0, game.play_top / 2);
    lv_obj_set_hidden(game.explosion, false);
}

static bool battery_collides(int32_t next_x)
{
    const int32_t extinguisher_x = lv_obj_get_x(game.extinguisher);
    const int32_t extinguisher_y = lv_obj_get_y(game.extinguisher);
    const int32_t battery_y      = lv_obj_get_y(game.battery);

    /* Check the swept horizontal span so a skipped frame cannot move through the extinguisher. */
    return lv_obj_get_x(game.battery) < extinguisher_x + game_extinguisher_idle.header.w &&
           next_x + game_battery.header.w > extinguisher_x &&
           battery_y < extinguisher_y + game_extinguisher_idle.header.h &&
           battery_y + game_battery.header.h > extinguisher_y;
}

static void position_extinguisher(lv_coord_t y)
{
    const lv_coord_t x = lv_obj_get_width(game.board) - game_extinguisher_idle.header.w;
    lv_obj_set_pos(game.extinguisher, x, y);
    lv_obj_set_pos(game.shot, x - game_extinguisher_shot.header.w, y + 3);
}

static lv_obj_t* create_sprite(const lv_img_dsc_t* sprite)
{
    lv_obj_t* image = lv_img_create(game.board, NULL);
    if (image != NULL)
    {
        /* LVGL retains the descriptor pointer and draws from its flash pixel array. */
        lv_img_set_src(image, sprite);
    }
    return image;
}

static void refresh_telemetry(uint32_t now_ms)
{
    game.last_telemetry_ms           = now_ms;
    const uint16_t centivolts        = charger_runtime_state.output_voltage_mv / 10u;
    const uint16_t centiamps         = charger_runtime_state.displayed_output_current_ma / 10u;
    const bool     charge_complete   = is_game_charge_complete();
    const uint16_t target_centivolts = charge_complete ? 0 : charge_target_centivolts();
    if (charge_complete != game.shown_charge_complete)
    {
        game.shown_charge_complete = charge_complete;
        lv_obj_set_style(game.telemetry, charge_complete ? &charge_complete_style : &game_style);
    }
    if (game.telemetry_text[0] != '\0' && centivolts == game.shown_centivolts && centiamps == game.shown_centiamps &&
        target_centivolts == game.shown_target_centivolts)
    {
        return;
    }
    game.shown_centivolts        = centivolts;
    game.shown_centiamps         = centiamps;
    game.shown_target_centivolts = target_centivolts;
    const int length             = lv_snprintf(game.telemetry_text,
                                               sizeof(game.telemetry_text),
                                               "%u.%02uA  %u.%02uV",
                                               centiamps / 100u,
                                               centiamps % 100u,
                                               centivolts / 100u,
                                               centivolts % 100u);
    if (target_centivolts != 0 && length >= 0 && (size_t)length < sizeof(game.telemetry_text))
    {
        /* The small font has no right-arrow glyph. */
        lv_snprintf(game.telemetry_text + length,
                    sizeof(game.telemetry_text) - (size_t)length,
                    " > %u.%02uV",
                    target_centivolts / 100u,
                    target_centivolts % 100u);
    }
    lv_label_set_static_text(game.telemetry, game.telemetry_text);
}

static bool is_game_charge_complete(void)
{
    const uint8_t status = charger_runtime_state.task_status;
    if (status != CHARGER_TASK_STATUS_COMPLETE && status != CHARGER_TASK_STATUS_STOPPED)
    {
        return false;
    }

    const battery_task_settings_prefix_t* task = &STOCK_PRIMARY_SETTINGS.fields.task;
    if (task->chemistry <= BATTERY_CHEMISTRY_LIHV && task->task_mode == LITHIUM_TASK_STORAGE)
    {
        return lithium_storage_direction == LITHIUM_STORAGE_DIRECTION_CHARGE;
    }

    /* Once the output goes idle, the dashboard's terminal snapshot retains the result. */
    return charger_runtime_state.output_mode == CHARGER_OUTPUT_CHARGE ||
           charger_runtime_state.output_mode == CHARGER_OUTPUT_CHARGE_VARIANT_4 ||
           charger_runtime_state.terminal_charge_percent == 100;
}

static uint16_t charge_target_centivolts(void)
{
    const charger_output_mode_t            output_mode = charger_runtime_state.output_mode;
    const primary_settings_record_t* const settings    = &STOCK_PRIMARY_SETTINGS;
    /* Nickel charging ends on voltage drop and has no fixed destination voltage. */
    if (settings->fields.task.active_mode != BATTERY_TASK_ACTIVE || is_nickel_chemistry_selected() ||
        (output_mode != CHARGER_OUTPUT_CHARGE && output_mode != CHARGER_OUTPUT_CHARGE_VARIANT_4))
    {
        return 0;
    }

    return (uint32_t)settings->fields.task_cell_target_mv * settings->fields.task.working_series_cells / 10u;
}

static uint16_t read_charger_faults(void)
{
    return ((uint16_t)charger_input_state.fault_code << 8) | charger_control_state.fault_code;
}
