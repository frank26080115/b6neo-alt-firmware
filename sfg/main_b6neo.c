/* Standalone Anarch frontend for the B6neo. */

#include <stdint.h>

#include "b6neo_game_config.h"
#include "b6neo_input.h"
#include "port_b6neo.h"

static void     sample_game_input(void);

#define SFG_GAME_STEP_COMMAND sample_game_input();
#if SFG_AUTO_FIRE_MODE != 0
static uint8_t automatic_fire_allowed(void);
#define SFG_AUTO_FIRE_ALLOWED() automatic_fire_allowed()
#endif
#include "game.h"

static uint8_t  framebuffer[SFG_SCREEN_RESOLUTION_X * SFG_SCREEN_RESOLUTION_Y];
static uint16_t game_actions;

#if B6NEO_SFG_SHOW_FPS
typedef struct
{
    uint32_t presented_frames;
    uint32_t frames_per_second;
    uint32_t last_render_ms;
    uint32_t last_lcd_ms;
    uint32_t max_render_ms;
    uint32_t max_lcd_ms;
} b6neo_frame_stats_t;

/* Volatile so a debugger can inspect timing without instrumenting the LCD bus. */
volatile b6neo_frame_stats_t b6neo_frame_stats;
static uint32_t fps_window_start_ms;
static uint32_t fps_window_frames;
static void draw_fps(void);
static void record_frame_time(uint32_t start_ms, uint32_t render_done_ms, uint32_t lcd_done_ms);
#endif

static b6neo_input_mode_t input_mode(void);

int main(void)
{
    b6neo_board_init();
    SFG_init();
    SFG_game.frameTime = SFG_getTimeMs();
#if B6NEO_SFG_SHOW_FPS
    fps_window_start_ms = b6neo_millis();
#endif

    for (;;)
    {
        b6neo_watchdog_service();
        const uint32_t previous_frame = SFG_game.frame;
#if B6NEO_SFG_SHOW_FPS
        const uint32_t start_ms = b6neo_millis();
#endif
        SFG_mainLoopBody();
        b6neo_set_game_input_mode(input_mode());
        if (SFG_game.frame != previous_frame)
        {
            /* The engine catches up logic in fixed steps but draws once per call. */
#if B6NEO_SFG_SHOW_FPS
            const uint32_t render_done_ms = b6neo_millis();
            draw_fps();
#endif
            b6neo_lcd_present(framebuffer, paletteRGB565, B6NEO_SFG_SCALE);
#if B6NEO_SFG_SHOW_FPS
            record_frame_time(start_ms, render_done_ms, b6neo_millis());
#endif
        }
    }
}

// -----------------------------------------------------------------------------
// Anarch Platform Hooks
// -----------------------------------------------------------------------------

int8_t SFG_keyPressed(uint8_t key)
{
    if (SFG_game.state == SFG_GAME_STATE_INIT)
    {
        /* The title waits for release. Include movement buttons in that lockout. */
        return key == SFG_KEY_A && b6neo_buttons_raw() != 0;
    }

    switch (key)
    {
    case SFG_KEY_UP:
        return (game_actions & (B6NEO_ACTION_FORWARD | B6NEO_ACTION_MENU_UP)) != 0;
    case SFG_KEY_DOWN:
        return (game_actions & (B6NEO_ACTION_BACKWARD | B6NEO_ACTION_MENU_DOWN)) != 0;
    case SFG_KEY_LEFT:
        return (game_actions & B6NEO_ACTION_TURN_LEFT) != 0;
    case SFG_KEY_RIGHT:
        return (game_actions & B6NEO_ACTION_TURN_RIGHT) != 0;
    case SFG_KEY_JUMP:
        return (game_actions & B6NEO_ACTION_JUMP) != 0;
#ifdef SFG_KEY_INTERACT
    case SFG_KEY_INTERACT:
        return (game_actions & B6NEO_ACTION_INTERACT) != 0;
    case SFG_KEY_SHOOT_BARREL:
        return (game_actions & B6NEO_ACTION_SHOOT_BARREL) != 0;
#endif
    case SFG_KEY_NEXT_WEAPON:
        return (game_actions & B6NEO_ACTION_NEXT_WEAPON) != 0;
    case SFG_KEY_MENU:
        return (game_actions & B6NEO_ACTION_MENU) != 0;
    case SFG_KEY_A:
        return (game_actions & B6NEO_ACTION_MENU_CONFIRM) != 0;
    case SFG_KEY_B:
        return (game_actions & B6NEO_ACTION_MENU_BACK) != 0;
    default:
        return 0;
    }
}

uint32_t SFG_getTimeMs(void)
{
    return b6neo_millis();
}

void SFG_sleepMs(uint16_t time_ms)
{
    const uint32_t started_ms = b6neo_millis();
    while (b6neo_millis() - started_ms < time_ms)
    {
        b6neo_watchdog_service();
    }
}

static inline void SFG_setPixel(uint16_t x, uint16_t y, uint8_t color_index)
{
    framebuffer[y * SFG_SCREEN_RESOLUTION_X + x] = color_index;
}

void SFG_getMouseOffset(int16_t* x, int16_t* y)
{
    *x = 0;
    *y = 0;
}

void SFG_playSound(uint8_t sound_index, uint8_t volume)
{
    (void)sound_index;
    (void)volume;
}

void SFG_setMusic(uint8_t value)
{
    (void)value;
}

void SFG_processEvent(uint8_t event, uint8_t value)
{
    (void)event;
    (void)value;
}

void SFG_save(uint8_t data[SFG_SAVE_SIZE])
{
    (void)data;
}

uint8_t SFG_load(uint8_t data[SFG_SAVE_SIZE])
{
    (void)data;
    return 0;
}

// -----------------------------------------------------------------------------
// Input and Display Helpers
// -----------------------------------------------------------------------------

static void sample_game_input(void)
{
    game_actions = b6neo_sample_game_actions(input_mode());
}

static b6neo_input_mode_t input_mode(void)
{
    if (SFG_game.state == SFG_GAME_STATE_PLAYING)
    {
        return B6NEO_INPUT_PLAYING;
    }
    if (SFG_game.state == SFG_GAME_STATE_INIT || SFG_game.state == SFG_GAME_STATE_LEVEL_START)
    {
        return B6NEO_INPUT_INACTIVE;
    }
    return B6NEO_INPUT_MENU;
}

#if SFG_AUTO_FIRE_MODE != 0
static uint8_t automatic_fire_allowed(void)
{
    return (game_actions & B6NEO_ACTION_SUPPRESS_AUTOFIRE) == 0;
}
#endif

#if B6NEO_SFG_SHOW_FPS
static void draw_fps(void)
{
    const uint32_t fps = b6neo_frame_stats.frames_per_second % 100u;
    char label[] = {(char)('0' + fps / 10u), (char)('0' + fps % 10u), ' ', 'F', 'P', 'S', '\0'};
    for (uint8_t y = 0; y < 6; ++y)
    {
        for (uint8_t x = 0; x < 32; ++x)
        {
            SFG_setPixel(x, y, 0);
        }
    }
    SFG_drawText(label, 1, 1, 1, 7, 0, 0);
}

static void record_frame_time(uint32_t start_ms, uint32_t render_done_ms, uint32_t lcd_done_ms)
{
    const uint32_t render_ms = render_done_ms - start_ms;
    const uint32_t lcd_ms = lcd_done_ms - render_done_ms;
    b6neo_frame_stats.last_render_ms = render_ms;
    b6neo_frame_stats.last_lcd_ms = lcd_ms;
    if (render_ms > b6neo_frame_stats.max_render_ms)
    {
        b6neo_frame_stats.max_render_ms = render_ms;
    }
    if (lcd_ms > b6neo_frame_stats.max_lcd_ms)
    {
        b6neo_frame_stats.max_lcd_ms = lcd_ms;
    }
    ++b6neo_frame_stats.presented_frames;
    ++fps_window_frames;
    const uint32_t elapsed_ms = lcd_done_ms - fps_window_start_ms;
    if (elapsed_ms >= 1000u)
    {
        b6neo_frame_stats.frames_per_second = fps_window_frames * 1000u / elapsed_ms;
        fps_window_frames = 0;
        fps_window_start_ms = lcd_done_ms;
    }
}
#endif
