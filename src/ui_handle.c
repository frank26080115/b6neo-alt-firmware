/*
 * Handle user interactions with settings and task menus. Apply edits through
 * the owning modules and use screens.c to build and refresh the UI.
 */

#include "ui_handle.h"

#include <stddef.h>

#include "calibration.h"
#include "charge_mgnt.h"
#include "lv_utils.h"
#include "nvm_config.h"
#include "screens.h"
#include "main.h"
#include "misc_io.h"

typedef enum
{
    TASK_PARAMETERS_EDITOR_NONE = 0,
    TASK_PARAMETERS_EDITOR_SAFETY_TIMER = 1,
    TASK_PARAMETERS_EDITOR_CAPACITY = 2,
    TASK_PARAMETERS_EDITOR_TRICKLE_CHARGE = 3,
    TASK_PARAMETERS_EDITOR_HOLDING_VOLTAGE = 4,
} task_parameters_editor_t;

typedef enum
{
    CHARGE_SETTING_EDITOR_NONE = 0,
    CHARGE_SETTING_EDITOR_BATTERY_TYPE = 1,
    CHARGE_SETTING_EDITOR_CELL_COUNT = 2,
    CHARGE_SETTING_EDITOR_TASK_MODE = 3,
    CHARGE_SETTING_EDITOR_CONDITION = 4,
    CHARGE_SETTING_EDITOR_CYCLE_COUNT = 5,
    CHARGE_SETTING_EDITOR_CHARGE_CURRENT = 6,
    CHARGE_SETTING_EDITOR_DISCHARGE_CURRENT = 7,
    CHARGE_SETTING_EDITOR_CYCLE_DELAY = 8,
    CHARGE_SETTING_EDITOR_TEMPERATURE_CUTOFF = 9,
    CHARGE_SETTING_EDITOR_START_FAULT = 10,
} charge_setting_editor_t;

typedef enum
{
    PREFERENCE_EDITOR_NONE = 0,
    PREFERENCE_EDITOR_LANGUAGE = 1,
    PREFERENCE_EDITOR_BRIGHTNESS = 4,
    PREFERENCE_EDITOR_BUZZER_VOLUME = 5,
    PREFERENCE_EDITOR_COMPLETION_SIGNAL = 6,
    PREFERENCE_EDITOR_STARTUP_WARNING = 7,
} preference_editor_t;

typedef enum
{
    DC_POWER_EDITOR_NONE = 0,
    DC_POWER_EDITOR_VOLTAGE = 1,
    DC_POWER_EDITOR_CURRENT = 2,
    DC_POWER_EDITOR_OUTPUT_VALIDATION = 10,
} dc_power_editor_t;

enum
{
    SAFETY_TIMER_HOLD_STEP_MINUTES = 10,
    SAFETY_TIMER_MAX_MINUTES = 720,
    CAPACITY_HOLD_STEP_MAH = 1000,
    CAPACITY_MAX_MAH = 50000,
    CAPACITY_ROLLER_STEP_MAH = 100,
    CHARGE_SETTING_CURRENT_HOLD_STEP_MA = 500,
    CHARGE_SETTING_CURRENT_ROLLER_STEP_MA = 100,
    CHARGE_SETTING_CURRENT_HOLD_MAX_MA = 10000,
    CHARGE_SETTING_DISCHARGE_COMMIT_MAX_MA = 2000,
    CHARGE_SETTING_MIN_TEMPERATURE_CUTOFF_C = 40,
    CHARGE_SETTING_EVENT_ID_LIMIT = 0x13,
    SYSTEM_SETTING_REPEAT_PRESS_ON_HOLD_ID = 10,
};

typedef struct
{
    lv_obj_t *previous_selection;
    uint8_t selection_seeded;
} charge_setting_navigation_t;

typedef const char *const task_mode_label_row_t[5];

_Static_assert(offsetof(task_parameters_menu_t, value_labels) == 0x04, "task parameters first value label");
_Static_assert(offsetof(task_parameters_menu_t, key_target) == 0x14, "task parameters key target");
_Static_assert(offsetof(task_parameters_menu_t, editor_id) == 0x18, "task parameters editor ID");
_Static_assert(offsetof(task_parameters_menu_t, previous_selection) == 0x24, "task parameters selection history");
_Static_assert(offsetof(task_parameters_menu_t, navigation_seeded) == 0x28, "task parameters selection latch");
_Static_assert(offsetof(charge_setting_widgets_t, key_target) == 0x28, "charge settings key target");
_Static_assert(offsetof(charge_setting_widgets_t, editor_id) == 0x30, "charge settings editor ID");
_Static_assert(offsetof(charge_setting_widgets_t, cutoff_warning) == 0x34, "charge settings warning widget");
_Static_assert(offsetof(preference_widgets_t, key_target) == 0x1C, "Preference key target offset");
_Static_assert(offsetof(preference_widgets_t, selection_seeded) == 0x28, "Preference selection latch offset");
_Static_assert(offsetof(dc_power_widgets_t, key_target) == 0x14, "DC Power key target offset");
_Static_assert(offsetof(dc_power_widgets_t, editor_id) == 0x20, "DC Power editor offset");
_Static_assert(offsetof(dc_power_widgets_t, previous_selection) == 0x3C, "DC Power selection offset");
_Static_assert(offsetof(dc_input_widgets_t, key_target) == 0x10, "DC Input Source key target offset");
_Static_assert(offsetof(dc_input_widgets_t, profile_list) == 0x28, "DC Input Source profile list offset");
_Static_assert(offsetof(dc_input_widgets_t, previous_selection) == 0x2C, "DC Input Source selection offset");
_Static_assert(offsetof(system_setting_widgets_t, enter_key_row_gate) == 0x11, "System Setting enter gate offset");

task_parameters_menu_t *const stock_task_parameters_menu = (task_parameters_menu_t *)(uintptr_t)0x20002C54u;
lv_obj_t **const stock_task_parameters_rows = (lv_obj_t **)(uintptr_t)0x2000D31Cu;

/* Screen builders and key handlers share the stock widget slots. */
charge_setting_widgets_t *const stock_charge_setting_widgets = (charge_setting_widgets_t *)(uintptr_t)0x20002B90u;
lv_obj_t **const stock_charge_setting_rows = (lv_obj_t **)(uintptr_t)0x2000CB78u;
/* Only this handler uses the stock selection slots at 0x20002C30 and 0x20002C34. */
static charge_setting_navigation_t charge_setting_navigation;

/* Stock widget slots, populated by the screen builders. */
preference_widgets_t *const stock_preference_widgets = (preference_widgets_t *)(uintptr_t)0x20002C84u;
lv_obj_t **const stock_preference_rows = (lv_obj_t **)(uintptr_t)0x2000D3B8u;
dc_power_widgets_t *const stock_dc_power_widgets = (dc_power_widgets_t *)(uintptr_t)0x20002CB4u;
lv_obj_t **const stock_dc_power_rows = (lv_obj_t **)(uintptr_t)0x2000D510u;
dc_input_widgets_t *const stock_dc_input_widgets = (dc_input_widgets_t *)(uintptr_t)0x20002DA4u;
lv_obj_t **const stock_dc_input_rows = (lv_obj_t **)(uintptr_t)0x2000E3C8u;

system_setting_widgets_t *const stock_system_setting_widgets = (system_setting_widgets_t *)(uintptr_t)0x20002C3Cu;
lv_obj_t **const stock_system_setting_rows = (lv_obj_t **)(uintptr_t)0x2000D218u;

/* Stock profile button handles and the localized Adapter, Battery and PSA100 labels. */
lv_obj_t **const stock_dc_input_profile_buttons = (lv_obj_t **)(uintptr_t)0x2000E3D8u;
const char *const (*const stock_dc_input_profile_labels)[3] =
    (const char *const (*)[3])(uintptr_t)0x20002A48u;

static uint8_t *const dashboard_rebuild_requested = (uint8_t *)(uintptr_t)0x20002B3Cu;
/* Stock consults this byte before handling Cell Monitor keys. Its writer has yet to be identified. */
static const uint8_t *const cell_monitor_key_input_inhibit = (const uint8_t *)(uintptr_t)0x20002B80u;
/* The dashboard dismisses this secondary overlay on a key. Its producer has yet to be identified. */
static lv_obj_t **const dashboard_secondary_overlay = (lv_obj_t **)(uintptr_t)0x20002D94u;

/* Stock confirmation and original Reset button slots used by the Factory Settings page. */
static lv_obj_t **const stock_factory_back_button = (lv_obj_t **)(uintptr_t)0x2000D7D0u;
static lv_obj_t **const stock_factory_content = (lv_obj_t **)(uintptr_t)0x20002D2Cu;
static const char *const *const stock_factory_reset_questions = (const char *const *)(uintptr_t)0x20002748u;
static const uintptr_t stock_factory_confirmation_style_base = 0x2000D7DCu;
static lv_obj_t **const stock_factory_confirmation_box = (lv_obj_t **)(uintptr_t)0x2000D8CCu;
static lv_obj_t **const stock_factory_reset_button = (lv_obj_t **)(uintptr_t)0x2000D7CCu;
static lv_obj_t **const stock_factory_key_target = (lv_obj_t **)(uintptr_t)0x20002D30u;
static uint16_t *const stock_factory_confirmation_choice = (uint16_t *)(uintptr_t)0x20002D36u;

/* Stock 0x20002B40 holds the task-mode label table for the active language.
 * Each chemistry row has five pointer slots. */
static task_mode_label_row_t *const *const stock_task_mode_label_table =
    (task_mode_label_row_t *const *)(uintptr_t)0x20002B40u;

/* Stock nominal voltages in battery_chemistry_t order, ROM 0x08058180. */
static const uint16_t nominal_cell_voltage_mv[] = {
  3700, 3600, 3300, 3800, 1200, 1200, 2400,
};

/* Stock 0x0805818E. Nickel values are negative delta-peak magnitudes in mV. */
static const uint16_t charge_condition_presets_mv[BATTERY_CHEMISTRY_LEAD_ACID + 1][46] = {
  [BATTERY_CHEMISTRY_LIPO] = {4150, 4160, 4170, 4180, 4190, 4200, 4210, 4220,
                            4230, 4240, 4250},
  [BATTERY_CHEMISTRY_LI_ION] = {4050, 4060, 4070, 4080, 4090, 4100, 4110, 4120,
                              4130, 4140, 4150, 4160, 4170, 4180, 4190, 4200,
                              4210, 4220, 4230, 4240, 4250},
  [BATTERY_CHEMISTRY_LIFE] = {3580, 3590, 3600, 3610, 3620, 3630, 3640, 3650,
                            3660, 3670, 3680, 3690, 3700},
  [BATTERY_CHEMISTRY_LIHV] = {4250, 4260, 4270, 4280, 4290, 4300, 4310, 4320,
                            4330, 4340, 4350, 4360, 4370, 4380, 4390, 4400,
                            4410, 4420, 4430, 4440, 4450, 4460, 4470, 4480,
                            4490, 4500},
  [BATTERY_CHEMISTRY_NIMH] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 12},
  [BATTERY_CHEMISTRY_NICD] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 12},
  [BATTERY_CHEMISTRY_LEAD_ACID] = {2300, 2310, 2320, 2330, 2340, 2350, 2360, 2370,
                                 2380, 2390, 2400, 2410, 2420, 2430, 2440, 2450,
                                 2460, 2470, 2480, 2490, 2500, 2510, 2520, 2530,
                                 2540, 2550, 2560, 2570, 2580, 2590, 2600, 2610,
                                 2620, 2630, 2640, 2650, 2660, 2670, 2680, 2690,
                                 2700, 2710, 2720, 2730, 2740, 2750},
};

/* Stock 0x08058412. Charge conditions use the separate table above. */
static const uint16_t discharge_condition_presets_mv[BATTERY_CHEMISTRY_LEAD_ACID + 1][5] = {
  [BATTERY_CHEMISTRY_LIPO] = {3000, 3100, 3200, 3300, 3400},
  [BATTERY_CHEMISTRY_LI_ION] = {2900, 3000, 3100, 3200, 3300},
  [BATTERY_CHEMISTRY_LIFE] = {2600, 2700, 2800, 2900, 3000},
  [BATTERY_CHEMISTRY_LIHV] = {3100, 3200, 3300, 3400, 3500},
  [BATTERY_CHEMISTRY_NIMH] = {600, 700, 800, 900, 1000},
  [BATTERY_CHEMISTRY_NICD] = {600, 700, 800, 900, 1000},
  [BATTERY_CHEMISTRY_LEAD_ACID] = {1800, 1900, 2000},
};

/* Stock localized value labels from 0x20002898. */
const char *const preference_level_labels[][4] = {
  {"OFF ", "Low ", "Middle ", "High "},
  {"关 ", "低 ", "中 ", "高 "},
  {"OFF ", "ロー ", "ミドル ", "ハイ "},
  {"OFF ", "schwach ", "mittel ", "hoch "},
  {"OFF ", "Faible ", "Moyen ", "Haut "},
  {"Выкл ", "Низкий ", "Средний ", "Высокий "},
};

/* Stock localized value labels from 0x20002550. */
const char *const completion_signal_labels[][2] = {
  {"Once ", "Repeat "},
  {"一次 ", "重复 "},
  {"一カイ ", "リピート "},
  {"Einmal ", "Wiederhol."},
  {"Une fois ", "Répéter "},
  {"Один раз ", "Повторить "},
};

/* Stock localized value labels from 0x20002868. */
const char *const on_off_labels[][2] = {
  {"OFF ", "ON "},
  {"关 ", "开 "},
  {"OFF ", "ON "},
  {"OFF ", "ON "},
  {"OFF ", "ON "},
  {"Выкл ", "Вкл "},
};

/* Stock DC input popup selection byte at 0x20002DBC. */
uint8_t dc_input_editor;

/* Stock localized disabled labels at 0x20002504. */
static const char *const task_limit_disabled_labels[] = {
  "OFF ", "关闭 ", "オフ", "AUS ", "Fermé", "Выкл",
};

static uint8_t preference_language_index(void);
static void close_task_parameter_roller(lv_obj_t *roller, task_parameters_row_t row);
static void close_preference_roller(lv_obj_t *roller);
static void close_dc_power_editor(lv_obj_t *editor);
static void close_dc_input_roller(lv_obj_t *roller);

/* Stock v2.17 routines retained for porting review. */

/* 0x08026C68 - Navigate the task limits or step the active editor. */
void handle_task_parameters_input(void)
{
  task_parameters_menu_t *const menu = stock_task_parameters_menu;
  secondary_settings_record_t *const settings = &STOCK_SECONDARY_SETTINGS;
  lv_obj_t *const first_row = stock_task_parameters_rows[TASK_PARAMETERS_ROW_SAFETY_TIMER];
  lv_obj_t *const back_row = stock_task_parameters_rows[TASK_PARAMETERS_ROW_BACK];
  uint8_t control_key;

  if (active_screen_id != B6NEO_SCREEN_TASK_PARAMETERS || keypad_action == B6NEO_KEY_NONE) {
    return;
  }
  lv_obj_t *selected_row = menu->key_target == menu->list ? lv_list_get_btn_selected(menu->list) : NULL;

  switch (keypad_action) {
  case B6NEO_KEY_PC14_TAP:
    control_key = LV_KEY_DOWN;
    lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
    if (selected_row == back_row && menu->previous_selection == back_row && menu->key_target == menu->list) {
      lv_list_set_btn_selected(menu->list, first_row);
    }
    break;
  case B6NEO_KEY_PA10_TAP:
    control_key = LV_KEY_UP;
    lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
    if (menu->navigation_seeded == 0) {
      menu->previous_selection = selected_row;
      menu->navigation_seeded = 1;
    }
    if (selected_row == first_row && menu->previous_selection == first_row && menu->key_target == menu->list) {
      lv_list_set_btn_selected(menu->list, back_row);
    }
    break;
  case B6NEO_KEY_PC15_TAP:
    lv_event_send(menu->key_target, LV_EVENT_PRESSED, NULL);
    menu->navigation_seeded = 0;
    break;
  case B6NEO_KEY_PC14_HOLD:
    if (menu->editor_id == TASK_PARAMETERS_EDITOR_CAPACITY &&
        settings->fields.capacity_limit_mah < CAPACITY_MAX_MAH) {
      settings->fields.capacity_limit_mah += CAPACITY_HOLD_STEP_MAH;
      lv_roller_set_selected(menu->key_target, settings->fields.capacity_limit_mah / CAPACITY_ROLLER_STEP_MAH, LV_ANIM_OFF);
    }
    else if (menu->editor_id == TASK_PARAMETERS_EDITOR_SAFETY_TIMER &&
             settings->fields.safety_timer_minutes < SAFETY_TIMER_MAX_MINUTES) {
      settings->fields.safety_timer_minutes += SAFETY_TIMER_HOLD_STEP_MINUTES;
      lv_roller_set_selected(menu->key_target, settings->fields.safety_timer_minutes, LV_ANIM_OFF);
    }
    keypad_hold_rearm_request = 1;
    break;
  case B6NEO_KEY_PA10_HOLD:
    if (menu->editor_id == TASK_PARAMETERS_EDITOR_CAPACITY && settings->fields.capacity_limit_mah != 0) {
      uint16_t capacity_mah = settings->fields.capacity_limit_mah;
      settings->fields.capacity_limit_mah = capacity_mah <= CAPACITY_HOLD_STEP_MAH ? 0 : capacity_mah - CAPACITY_HOLD_STEP_MAH;
      lv_roller_set_selected(menu->key_target, settings->fields.capacity_limit_mah / CAPACITY_ROLLER_STEP_MAH, LV_ANIM_OFF);
    }
    else if (menu->editor_id == TASK_PARAMETERS_EDITOR_SAFETY_TIMER && settings->fields.safety_timer_minutes != 0) {
      uint16_t safety_timer_minutes = settings->fields.safety_timer_minutes;
      settings->fields.safety_timer_minutes = safety_timer_minutes <= SAFETY_TIMER_HOLD_STEP_MINUTES ?
          0 : safety_timer_minutes - SAFETY_TIMER_HOLD_STEP_MINUTES;
      lv_roller_set_selected(menu->key_target, settings->fields.safety_timer_minutes, LV_ANIM_OFF);
    }
    keypad_hold_rearm_request = 1;
    break;
  case B6NEO_KEY_PC15_HOLD:
    if (menu->editor_id == TASK_PARAMETERS_EDITOR_NONE) {
      pop_screen_and_request_transition();
      active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
      STOCK_SETTINGS_SAVE_PENDING = 1;
    }
    break;
  default:
    break;
  }

  if (keypad_action == B6NEO_KEY_PC14_TAP || keypad_action == B6NEO_KEY_PA10_TAP) {
    realign_end_of_charge_value_labels();
  }
  menu->previous_selection = lv_list_get_btn_selected(menu->list);
}

/* 0x0802628C - Dispatch keypad actions for screen 4. Wrap selection between the first and last rows. */
void handle_system_settings_menu_input(const lv_indev_data_t *keypad_data)

{
  system_setting_widgets_t *const menu = stock_system_setting_widgets;
  lv_obj_t *selected_row = lv_list_get_btn_selected(menu->key_target);
  uint8_t control_key;

  if ((active_screen_id == B6NEO_SCREEN_SYSTEM_SETTING) && (keypad_action != B6NEO_KEY_NONE)) {
    switch (keypad_action) {
    case B6NEO_KEY_PC14_TAP:
    case B6NEO_KEY_PC14_HOLD:
      control_key = LV_KEY_DOWN; /* LV_KEY_DOWN via the list control signal. */
      lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
      if (((stock_system_setting_rows[SYSTEM_SETTING_ROW_BACK] == selected_row) && (stock_system_setting_rows[SYSTEM_SETTING_ROW_BACK] == menu->previous_selection)) &&
         (menu->key_target == menu->list)) {
        lv_list_set_btn_selected(menu->list,stock_system_setting_rows[SYSTEM_SETTING_ROW_DC_INPUT_SOURCE]);
      }
      refresh_system_settings_menu_highlight();
      break;
    case B6NEO_KEY_PA10_TAP:
    case B6NEO_KEY_PA10_HOLD:
      control_key = LV_KEY_UP; /* LV_KEY_UP via the list control signal. */
      lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
      if (menu->selection_seeded == 0) {
        menu->previous_selection = selected_row;
        menu->selection_seeded = 1;
      }
      if (((stock_system_setting_rows[SYSTEM_SETTING_ROW_DC_INPUT_SOURCE] == selected_row) && (stock_system_setting_rows[SYSTEM_SETTING_ROW_DC_INPUT_SOURCE] == menu->previous_selection)) &&
         (menu->key_target == menu->list)) {
        lv_list_set_btn_selected(menu->list,stock_system_setting_rows[SYSTEM_SETTING_ROW_BACK]);
      }
      refresh_system_settings_menu_highlight();
      break;
    case B6NEO_KEY_PC15_TAP:
      lv_event_send(menu->key_target, LV_EVENT_PRESSED, NULL);
      menu->selection_seeded = 0;
      /* The stock caller still has the keypad data address in r4.
       * This gate has no identified reader. Keep the original signed comparison. */
      menu->enter_key_row_gate = (int32_t)(uintptr_t)keypad_data <= 6;
      break;
    case B6NEO_KEY_PC15_HOLD:
      if (menu->last_opened_row == SYSTEM_SETTING_REPEAT_PRESS_ON_HOLD_ID) {
        lv_event_send(menu->key_target, LV_EVENT_PRESSED, NULL);
      }
      else {
        pop_screen_and_request_transition();
        active_screen_id = B6NEO_SCREEN_MAIN_CHARGER;
        if (get_requested_screen_id() != B6NEO_SCREEN_MAIN_CHARGER) {
          set_requested_screen_id(B6NEO_SCREEN_MAIN_CHARGER);
        }
      }
      break;
    default:
      break;
    }
    selected_row = lv_list_get_btn_selected(menu->list);
    menu->previous_selection = selected_row;
  }
  return;
}

/* 0x08025024 - Dispatch keypad actions for the DC Input Source screen. */
void handle_dc_input_source_menu_input(void)

{
  dc_input_widgets_t *const menu = stock_dc_input_widgets;
  secondary_settings_record_t *const settings = &STOCK_SECONDARY_SETTINGS;
  lv_obj_t *const selected_row = lv_list_get_btn_selected(menu->list);
  uint8_t control_key;
  if ((active_screen_id == B6NEO_SCREEN_DC_INPUT_SOURCE) && (keypad_action != B6NEO_KEY_NONE)) {
    switch (keypad_action) {
    case B6NEO_KEY_PC14_TAP:
      if (dc_input_editor == DC_INPUT_EDITOR_PROFILE) {
        if (settings->fields.dc_input_profile < highest_selectable_dc_input_profile) {
          settings->fields.dc_input_profile = settings->fields.dc_input_profile + 1;
        }
        lv_list_set_btn_selected(menu->profile_list,
                     stock_dc_input_profile_buttons[settings->fields.dc_input_profile]);
      }
      else if (dc_input_editor == DC_INPUT_EDITOR_VOLTAGE_CUTOFF) {
        settings->fields.input_cutoff_mv = settings->fields.input_cutoff_mv + 100;
        if (24000 < settings->fields.input_cutoff_mv) {
          settings->fields.input_cutoff_mv = 24000;
        }
        if ((uint)stock_charger_input_status->input_voltage_mv < settings->fields.input_cutoff_mv) {
          if (stock_charger_input_status->input_voltage_mv <= 10000) {
            settings->fields.input_cutoff_mv = 10000;
          }
          else {
            settings->fields.input_cutoff_mv = stock_charger_input_status->input_voltage_mv / 100;
            settings->fields.input_cutoff_mv = settings->fields.input_cutoff_mv * 100;
          }
        }
        lv_roller_set_selected(menu->limit_roller,(settings->fields.input_cutoff_mv - 10000U) / 100 & 0xffff,0);
      }
      else {
        control_key = LV_KEY_DOWN;
        lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
        if (((stock_dc_input_rows[3] == selected_row) && (stock_dc_input_rows[3] == menu->previous_selection)) &&
           (menu->key_target == menu->list)) {
          lv_list_set_btn_selected(menu->list,stock_dc_input_rows[0]);
        }
        refresh_dc_input_source_menu_highlight();
      }
      break;
    case B6NEO_KEY_PA10_TAP:
      if (dc_input_editor == DC_INPUT_EDITOR_PROFILE) {
        if (settings->fields.dc_input_profile != DC_INPUT_PROFILE_ADAPTER) {
          settings->fields.dc_input_profile = settings->fields.dc_input_profile + -1;
        }
        lv_list_set_btn_selected(menu->profile_list,
                     stock_dc_input_profile_buttons[settings->fields.dc_input_profile]);
      }
      else if (dc_input_editor == DC_INPUT_EDITOR_VOLTAGE_CUTOFF) {
        settings->fields.input_cutoff_mv = settings->fields.input_cutoff_mv + -100;
        if (settings->fields.input_cutoff_mv < 10000) {
          settings->fields.input_cutoff_mv = 10000;
        }
        lv_roller_set_selected(menu->limit_roller,(settings->fields.input_cutoff_mv - 10000U) / 100 & 0xffff,0);
      }
      else {
        control_key = LV_KEY_UP;
        lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
        if (menu->selection_seeded == 0) {
          menu->previous_selection = selected_row;
          menu->selection_seeded = 1;
        }
        if (((stock_dc_input_rows[0] == selected_row) && (stock_dc_input_rows[0] == menu->previous_selection)) &&
           (menu->key_target == menu->list)) {
          lv_list_set_btn_selected(menu->list,stock_dc_input_rows[3]);
        }
        refresh_dc_input_source_menu_highlight();
      }
      break;
    case B6NEO_KEY_PC15_TAP:
      if (dc_input_editor == DC_INPUT_EDITOR_PROFILE) {
        if (settings->fields.dc_input_profile == DC_INPUT_PROFILE_ADAPTER) {
          settings->fields.input_cutoff_mv = 10000;
          settings->fields.input_power_limit_w = default_secondary_settings.fields.input_power_limit_w;
        }
        lv_label_set_text(menu->profile_label,
                          stock_dc_input_profile_labels[preference_language_index()][settings->fields.dc_input_profile]);
        menu->key_target = menu->list;
        lv_obj_del(menu->profile_list);
        menu->profile_list = NULL;
        dc_input_editor = DC_INPUT_EDITOR_CLOSED;
        clear_dc_input_source_screen();
        initialize_dc_input_source_screen();
      }
      else {
        lv_event_send(menu->key_target, LV_EVENT_PRESSED, NULL);
      }
      break;
    case B6NEO_KEY_PC14_HOLD:
      if (dc_input_editor == DC_INPUT_EDITOR_PROFILE) {
        if (settings->fields.dc_input_profile < highest_selectable_dc_input_profile) {
          settings->fields.dc_input_profile = settings->fields.dc_input_profile + 1;
        }
        lv_list_set_btn_selected(menu->profile_list,
                     stock_dc_input_profile_buttons[settings->fields.dc_input_profile]);
      }
      else if (dc_input_editor == DC_INPUT_EDITOR_POWER_LIMIT) {
        settings->fields.input_power_limit_w = settings->fields.input_power_limit_w + 0x14;
        if (200 < settings->fields.input_power_limit_w) {
          settings->fields.input_power_limit_w = 200;
        }
        lv_roller_set_selected(menu->limit_roller,(settings->fields.input_power_limit_w - 100U) / 5 & 0xffff,0);
      }
      else if (dc_input_editor == DC_INPUT_EDITOR_VOLTAGE_CUTOFF) {
        settings->fields.input_cutoff_mv = settings->fields.input_cutoff_mv + 500;
        if (24000 < settings->fields.input_cutoff_mv) {
          settings->fields.input_cutoff_mv = 24000;
        }
        if ((uint)stock_charger_input_status->input_voltage_mv < settings->fields.input_cutoff_mv) {
          if (stock_charger_input_status->input_voltage_mv <= 10000) {
            settings->fields.input_cutoff_mv = 10000;
          }
          else {
            settings->fields.input_cutoff_mv = stock_charger_input_status->input_voltage_mv / 100;
            settings->fields.input_cutoff_mv = settings->fields.input_cutoff_mv * 100;
          }
        }
        lv_roller_set_selected(menu->limit_roller,(settings->fields.input_cutoff_mv - 10000U) / 100 & 0xffff,0);
      }
      keypad_hold_rearm_request = 1;
      break;
    case B6NEO_KEY_PA10_HOLD:
      if (dc_input_editor == DC_INPUT_EDITOR_PROFILE) {
        if (settings->fields.dc_input_profile != DC_INPUT_PROFILE_ADAPTER) {
          settings->fields.dc_input_profile = settings->fields.dc_input_profile + -1;
        }
        lv_list_set_btn_selected(menu->profile_list,
                     stock_dc_input_profile_buttons[settings->fields.dc_input_profile]);
      }
      else if (dc_input_editor == DC_INPUT_EDITOR_POWER_LIMIT) {
        settings->fields.input_power_limit_w = settings->fields.input_power_limit_w + -0x14;
        if (settings->fields.input_power_limit_w < 100) {
          settings->fields.input_power_limit_w = 100;
        }
        lv_roller_set_selected(menu->limit_roller,(settings->fields.input_power_limit_w - 100U) / 5 & 0xffff,0);
      }
      else if (dc_input_editor == DC_INPUT_EDITOR_VOLTAGE_CUTOFF) {
        settings->fields.input_cutoff_mv = settings->fields.input_cutoff_mv + -500;
        if (settings->fields.input_cutoff_mv < 10000) {
          settings->fields.input_cutoff_mv = 10000;
        }
        lv_roller_set_selected(menu->limit_roller,(settings->fields.input_cutoff_mv - 10000U) / 100 & 0xffff,0);
      }
      keypad_hold_rearm_request = 1;
      break;
    case B6NEO_KEY_PC15_HOLD:
      if (dc_input_editor == DC_INPUT_EDITOR_PROFILE) {
        if (settings->fields.dc_input_profile == DC_INPUT_PROFILE_ADAPTER) {
          settings->fields.input_cutoff_mv = 10000;
          settings->fields.input_power_limit_w = default_secondary_settings.fields.input_power_limit_w;
        }
        lv_label_set_text(menu->profile_label,
                          stock_dc_input_profile_labels[preference_language_index()][settings->fields.dc_input_profile]);
        menu->key_target = menu->list;
        lv_obj_del(menu->profile_list);
        menu->profile_list = NULL;
        dc_input_editor = DC_INPUT_EDITOR_CLOSED;
        clear_dc_input_source_screen();
        initialize_dc_input_source_screen();
      }
      else {
        lv_event_send(menu->key_target, LV_EVENT_PRESSED, NULL);
      }
      break;
    default:
      break;
    }
    lv_obj_t *selected_after_key = lv_list_get_btn_selected(menu->list);
    menu->previous_selection = selected_after_key;
    if ((keypad_action == B6NEO_KEY_PA10_TAP) || (keypad_action == B6NEO_KEY_PC14_TAP)) {
      lv_obj_align(menu->profile_label,stock_dc_input_rows[0],8,-6,0);
      lv_obj_align(menu->max_power_label,stock_dc_input_rows[1],8,-6,0);
      if (menu->cutoff_voltage_label != NULL) {
        lv_obj_align(menu->cutoff_voltage_label,stock_dc_input_rows[2],8,-6,0);
      }
    }
  }
  return;
}

void leave_charge_setting_screen(void)

{
  stock_charge_setting_widgets->roller_open = 0;
  pop_screen_and_request_transition();
  /* The stock OR condition always reselects one of these two destinations. */
  if (get_requested_screen_id() != B6NEO_SCREEN_MAIN_CHARGER ||
      get_requested_screen_id() != B6NEO_SCREEN_CELL_MONITOR) {
    if (get_previous_screen_id() == B6NEO_SCREEN_CELL_MONITOR) {
      set_requested_screen_id(B6NEO_SCREEN_CELL_MONITOR);
    }
    else {
      set_requested_screen_id(B6NEO_SCREEN_MAIN_CHARGER);
    }
  }
  return;
}

/* 0x0801F638 - Dispatch keypad actions for screen 5 and its setting editors. */
void handle_preference_menu_input(void)

{
  uint8_t control_key;
  lv_obj_t *selected_row = lv_list_get_btn_selected(stock_preference_widgets->key_target);
  if ((active_screen_id == B6NEO_SCREEN_SYSTEM_SETTINGS) && (keypad_action != B6NEO_KEY_NONE)) {
    switch (keypad_action) {
    case B6NEO_KEY_PC14_TAP:
      control_key = LV_KEY_DOWN;
      lv_signal_send(stock_preference_widgets->key_target, LV_SIGNAL_CONTROL, &control_key);
      if (stock_preference_widgets->roller_open == 0) {
        if (((stock_preference_rows[5] == selected_row) && (stock_preference_rows[5] == stock_preference_widgets->previous_selection)) &&
           (stock_preference_widgets->key_target == stock_preference_widgets->list)) {
          lv_list_set_btn_selected(stock_preference_widgets->list,stock_preference_rows[0]);
        }
        refresh_preference_menu_highlight();
      }
      break;
    case B6NEO_KEY_PA10_TAP:
      control_key = LV_KEY_UP;
      lv_signal_send(stock_preference_widgets->key_target, LV_SIGNAL_CONTROL, &control_key);
      if (stock_preference_widgets->selection_seeded == 0) {
        stock_preference_widgets->previous_selection = selected_row;
        stock_preference_widgets->selection_seeded = 1;
      }
      if (stock_preference_widgets->roller_open == 0) {
        if (((stock_preference_rows[0] == selected_row) && (stock_preference_rows[0] == stock_preference_widgets->previous_selection)) &&
           (stock_preference_widgets->key_target == stock_preference_widgets->list)) {
          lv_list_set_btn_selected(stock_preference_widgets->list,stock_preference_rows[5]);
        }
        refresh_preference_menu_highlight();
      }
      break;
    case B6NEO_KEY_PC15_TAP:
      lv_event_send(stock_preference_widgets->key_target, LV_EVENT_PRESSED, NULL);
      stock_preference_widgets->selection_seeded = 0;
      break;
    case B6NEO_KEY_PC14_HOLD:
      control_key = LV_KEY_DOWN;
      lv_signal_send(stock_preference_widgets->key_target, LV_SIGNAL_CONTROL, &control_key);
      keypad_hold_rearm_request = 1;
      break;
    case B6NEO_KEY_PA10_HOLD:
      control_key = LV_KEY_UP;
      lv_signal_send(stock_preference_widgets->key_target, LV_SIGNAL_CONTROL, &control_key);
      keypad_hold_rearm_request = 1;
      break;
    case B6NEO_KEY_PC15_HOLD:
      if (stock_preference_widgets->roller_open == 0) {
        pop_screen_and_request_transition();
        active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
        STOCK_SETTINGS_SAVE_PENDING = 1;
      }
      break;
    default:
      break;
    }
    if ((keypad_action == B6NEO_KEY_PA10_TAP) || (keypad_action == B6NEO_KEY_PC14_TAP)) {
      realign_preference_value_labels();
    }
    selected_row = lv_list_get_btn_selected(stock_preference_widgets->list);
    stock_preference_widgets->previous_selection = selected_row;
  }
  return;
}

/* Dispatch keypad input on the main charger screen. */
uint32_t handle_main_charger_screen_input(b6neo_keypad_action_t key_action)

{
  battery_task_settings_prefix_t *const task = &STOCK_PRIMARY_SETTINGS.fields.task;
  charger_runtime_measurements_t *const runtime = stock_charger_runtime;
  const battery_chemistry_t chemistry = task->chemistry;
  const bool nickel_selected = chemistry == BATTERY_CHEMISTRY_NIMH || chemistry == BATTERY_CHEMISTRY_NICD;
  if ((nickel_selected && task->task_mode != NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE &&
       task->task_mode != NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE) ||
      chemistry <= BATTERY_CHEMISTRY_LIHV || chemistry == BATTERY_CHEMISTRY_LEAD_ACID) {
    STOCK_DASHBOARD_SHOW_CYCLE_COUNT = 0;
  }
  if (*dashboard_rebuild_requested != 0) {
    *dashboard_rebuild_requested = 0;
    clear_main_charger_screen();
    initialize_main_charger_screen();
  }
  if ((active_screen_id == B6NEO_SCREEN_MAIN_CHARGER) && (key_action != B6NEO_KEY_NONE)) {
    if (startup_warning_active != 0 || main_fault_overlay.active != 0) {
      if (main_fault_overlay.active != 0 &&
          stock_charger_input_status->input_voltage_mv < STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv &&
          key_action == B6NEO_KEY_PC15_HOLD) {
        dismiss_dashboard_overlays_on_key();
        active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
        push_screen_and_request_transition(active_screen_id);
        return 0;
      }
      goto dismiss_current_overlays;
    }
    if (is_stop_confirmation_open() &&
        (key_action == B6NEO_KEY_PA10_TAP || key_action == B6NEO_KEY_PC15_HOLD ||
         key_action == B6NEO_KEY_ALL_THREE_HOLD)) {
      return 0;
    }
    else {
      bool stop_output_requested = false;
      switch (key_action) {
      case B6NEO_KEY_PC14_TAP: /* Minus. Idle lithium stays on the dashboard. */
        if (!is_stop_confirmation_open()) {
          if (is_nickel_cycle_task_selected()) {
            STOCK_DASHBOARD_SHOW_CYCLE_COUNT = STOCK_DASHBOARD_SHOW_CYCLE_COUNT == 0;
          }
        }
        else {
          dismiss_stop_confirmation_dialog();
        }
        break;
      case B6NEO_KEY_PA10_TAP: /* Plus opens Cell Monitor (normally at Cell Voltage). */
        if (runtime->task_status == CHARGER_TASK_STATUS_STOPPED) {
          STOCK_CELL_MONITOR_ERROR_EXIT_LATCHED = 1;
        }
        active_screen_id = B6NEO_SCREEN_CELL_MONITOR;
        push_screen_and_request_transition(active_screen_id);
        break;
      case B6NEO_KEY_PC15_TAP: /* Enter */
        if (task->active_mode == 0) {
          STOCK_DASHBOARD_CONFIRM_PRESS_COUNT = STOCK_DASHBOARD_CONFIRM_PRESS_COUNT + 1;
        }
        if (!is_stop_confirmation_open()) {
          if (runtime->task_status == CHARGER_TASK_STATUS_COMPLETE) {
            runtime->task_status = CHARGER_TASK_STATUS_IDLE;
            task->active_mode = 0;
            stop_output_requested = true;
          }
          else if (task->active_mode == 1) {
            update_stop_confirm_dialog(main_charger_screen_root, stop_confirmation_accent_rgb565);
          }
          else if (runtime->task_status == CHARGER_TASK_STATUS_STOPPED) {
            runtime->task_status = CHARGER_TASK_STATUS_IDLE;
            task->active_mode = 0;
            stop_output_requested = true;
          }
          else if ((task->active_mode == 0) && (1 < STOCK_DASHBOARD_CONFIRM_PRESS_COUNT)) {
            active_screen_id = B6NEO_SCREEN_CHARGE_SETTING;
            push_screen_and_request_transition(active_screen_id);
          }
        }
        else {
          STOCK_DASHBOARD_CONFIRM_PRESS_COUNT = 1;
          dismiss_stop_confirmation_dialog();
          runtime->task_status = CHARGER_TASK_STATUS_IDLE;
          task->active_mode = 0;
          stop_output_requested = true;
        }
        silence_completion_buzzer_sequence();
        break;
      case B6NEO_KEY_PC15_HOLD:
        active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
        push_screen_and_request_transition(active_screen_id);
        break;
      case B6NEO_KEY_ALL_THREE_HOLD:
        active_screen_id = B6NEO_SCREEN_CALIBRATE;
        push_screen_and_request_transition(B6NEO_SCREEN_CALIBRATE);
        task->active_mode = 0;
        stop_output_requested = true;
        break;
      default:
        break;
      }
      if (stop_output_requested) {
        if (is_dc_power_mode()) {
          set_dashboard_battery_widgets_hidden(false);
          *dashboard_rebuild_requested = 1;
        }
        stop_charger_output_and_clear_mode();
      }
      clear_session_measurements_on_fault();
dismiss_current_overlays:
      if (dismiss_dashboard_overlays_on_key()) {
        STOCK_DASHBOARD_CONFIRM_PRESS_COUNT = 0;
        clear_main_charger_screen();
        initialize_main_charger_screen();
        refresh_main_charger_readouts();
      }
      return 1;
    }
  }
  return 0;
}

/* Handle the Cell Monitor keys. For normal lithium navigation, + advances the page,
 * and - returns to the dashboard. The last + also returns to the dashboard. */
uint32_t handle_cell_monitor_input(b6neo_keypad_action_t key_action)

{
  charger_runtime_measurements_t *const runtime = stock_charger_runtime;
  bool stop_output_requested = false;
  if ((active_screen_id == B6NEO_SCREEN_CELL_MONITOR) && (key_action != B6NEO_KEY_NONE)) {
    /* A key ends the automatic startup PD preview and resets the page index. */
    if (startup_pd_preview_active != 0) {
      cell_monitor_page = CELL_MONITOR_VALUES_PRIMARY;
      startup_pd_preview_active = 0;
      return_from_cell_monitor();
    }
    if ((*cell_monitor_key_input_inhibit == 0) && (input_transition_state != INPUT_TRANSITION_BALANCE_MONITOR_ACTIVE)) {
      if (is_stop_confirmation_open() &&
          (key_action == B6NEO_KEY_PA10_TAP || key_action == B6NEO_KEY_PC15_HOLD ||
           key_action == B6NEO_KEY_PC15_PA10_HOLD)) {
        return 0;
      }
      switch (key_action) {
      case B6NEO_KEY_PC14_TAP: /* Minus returns to the dashboard. */
        if (!is_stop_confirmation_open()) {
          cell_monitor_page = CELL_MONITOR_VALUES_PRIMARY;
          return_from_cell_monitor();
        }
        else {
          dismiss_stop_confirmation_dialog();
        }
        break;
      case B6NEO_KEY_PA10_TAP: /* Plus cycles Cell Voltage, Batt IR and input. */
        cell_monitor_page += 1;
        if (cell_monitor_page > CELL_MONITOR_INPUT_SUPPLY) {
          cell_monitor_page = CELL_MONITOR_VALUES_PRIMARY;
          return_from_cell_monitor();
        }
        break;
      case B6NEO_KEY_PC15_TAP: /* Enter */
        if (!is_stop_confirmation_open()) {
          if (runtime->task_status == CHARGER_TASK_STATUS_COMPLETE) {
            runtime->task_status = CHARGER_TASK_STATUS_IDLE;
            STOCK_PRIMARY_SETTINGS.fields.task.active_mode = 0;
            stop_output_requested = true;
          }
          else if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == 1) {
            update_stop_confirm_dialog(cell_monitor_screen_root, stop_confirmation_accent_rgb565);
          }
          else if (runtime->task_status == CHARGER_TASK_STATUS_STOPPED) {
            runtime->task_status = CHARGER_TASK_STATUS_IDLE;
            STOCK_PRIMARY_SETTINGS.fields.task.active_mode = 0;
            stop_output_requested = true;
          }
          else if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == 0) {
            active_screen_id = B6NEO_SCREEN_CHARGE_SETTING;
            push_screen_and_request_transition(active_screen_id);
          }
        }
        else {
          dismiss_stop_confirmation_dialog();
          runtime->task_status = CHARGER_TASK_STATUS_IDLE;
          STOCK_PRIMARY_SETTINGS.fields.task.active_mode = 0;
          stop_output_requested = true;
        }
        silence_completion_buzzer_sequence();
        break;
      case B6NEO_KEY_PC15_HOLD:
        break;
      case B6NEO_KEY_PC15_PA10_HOLD:
        if ((runtime->balance_connected == 0) || (runtime->detected_series_cells != B6NEO_MAX_BALANCE_CELLS)) {
          if ((runtime->detected_series_cells == 0) && (runtime->output_voltage_mv > 2500)) {
            active_screen_id = B6NEO_SCREEN_VOLTAGE_CALIBRATION;
            push_screen_and_request_transition(B6NEO_SCREEN_VOLTAGE_CALIBRATION);
            STOCK_PRIMARY_SETTINGS.fields.task.active_mode = 0;
            stop_output_requested = true;
            runtime->voltage_calibration_mode = VOLTAGE_CALIBRATION_PACK;
            voltage_calibration_editor.selected_item = VOLTAGE_CALIBRATION_PACK_BACK_ROW;
          }
        }
        else {
          active_screen_id = B6NEO_SCREEN_VOLTAGE_CALIBRATION;
          push_screen_and_request_transition(B6NEO_SCREEN_VOLTAGE_CALIBRATION);
          STOCK_PRIMARY_SETTINGS.fields.task.active_mode = 0;
          stop_output_requested = true;
          runtime->voltage_calibration_mode = VOLTAGE_CALIBRATION_CELLS;
          voltage_calibration_editor.selected_item = VOLTAGE_CALIBRATION_CELLS_BACK_ROW;
        }
        break;
      default:
        break;
      }
      if (stop_output_requested) {
        stop_charger_output_and_clear_mode();
        clear_session_measurements_on_fault();
      }
    }
    dismiss_dashboard_overlays_on_key();
    return 1;
  }
  return 0;
}

/* 0x0800D1B4 - Dispatch physical keys on Charge Setting (screen 3).
 * Forward navigation to the active list or roller. Wrap at the first and
 * Back rows, commit the active selection on Enter, and dismiss cutoff warnings.
 * Hold actions can move a current picker by 500 mA. */
void handle_charge_setting_keypad(void)
{
  primary_settings_record_t *const settings = &STOCK_PRIMARY_SETTINGS;
  charge_setting_widgets_t *const focus = stock_charge_setting_widgets;
  uint8_t chemistry = settings->fields.task.chemistry;
  lv_obj_t *const list = focus->list;
  lv_obj_t *const selected_row = lv_list_get_btn_selected(list);
  lv_obj_t *const first_row = stock_charge_setting_rows[CHARGE_SETTING_ROW_BATTERY_TYPE];
  lv_obj_t *const back_row = stock_charge_setting_rows[CHARGE_SETTING_ROW_BACK];
  uint8_t control_key;

  if (active_screen_id != B6NEO_SCREEN_CHARGE_SETTING || keypad_action == B6NEO_KEY_NONE) {
    return;
  }

  if (focus->cutoff_warning != NULL) {
    lv_obj_del(focus->cutoff_warning);
    focus->cutoff_warning = NULL;
    return;
  }

  switch (keypad_action) {
  case B6NEO_KEY_PC14_TAP:
    control_key = LV_KEY_DOWN;
    if (focus->roller_open == 0) {
      lv_signal_send(focus->key_target, LV_SIGNAL_CONTROL, &control_key);
      if (selected_row == back_row && charge_setting_navigation.previous_selection == back_row && focus->key_target == list) {
        lv_list_set_btn_selected(list, first_row);
      }
      refresh_charge_setting_menu_highlight();
    }
    else {
      lv_signal_send(focus->key_target, LV_SIGNAL_CONTROL, &control_key);
    }
    break;
  case B6NEO_KEY_PA10_TAP:
    control_key = LV_KEY_UP;
    if (charge_setting_navigation.selection_seeded == 0) {
      charge_setting_navigation.previous_selection = selected_row;
      charge_setting_navigation.selection_seeded = 1;
    }
    if (focus->roller_open == 0) {
      lv_signal_send(focus->key_target, LV_SIGNAL_CONTROL, &control_key);
      if (selected_row == first_row && charge_setting_navigation.previous_selection == first_row && focus->key_target == list) {
        lv_list_set_btn_selected(list, back_row);
      }
      refresh_charge_setting_menu_highlight();
    }
    else {
      lv_signal_send(focus->key_target, LV_SIGNAL_CONTROL, &control_key);
    }
    break;
  case B6NEO_KEY_PC15_TAP:
    lv_event_send(focus->key_target, LV_EVENT_PRESSED, NULL);
    charge_setting_navigation.selection_seeded = 0;
    break;
  case B6NEO_KEY_PC14_HOLD:
    if (focus->roller_open == 1) {
      keypad_hold_rearm_request = 1;
      if (focus->editor_id == CHARGE_SETTING_EDITOR_CHARGE_CURRENT ||
          focus->editor_id == CHARGE_SETTING_EDITOR_DISCHARGE_CURRENT) {
        /* The stock increment writes the charge-current array for both editors. */
        uint16_t *current_ma = &settings->fields.charge_current_by_chemistry_ma[chemistry];
        *current_ma += CHARGE_SETTING_CURRENT_HOLD_STEP_MA;
        if (*current_ma > CHARGE_SETTING_CURRENT_HOLD_MAX_MA) {
          *current_ma = CHARGE_SETTING_CURRENT_HOLD_MAX_MA;
        }
        lv_roller_set_selected(focus->key_target, *current_ma / CHARGE_SETTING_CURRENT_ROLLER_STEP_MA, LV_ANIM_OFF);
      }
      else {
        control_key = LV_KEY_DOWN;
        lv_signal_send(focus->key_target, LV_SIGNAL_CONTROL, &control_key);
      }
    }
    break;
  case B6NEO_KEY_PA10_HOLD:
    if (focus->roller_open == 1) {
      keypad_hold_rearm_request = 1;
      uint16_t *current_ma = NULL;
      if (focus->editor_id == CHARGE_SETTING_EDITOR_CHARGE_CURRENT) {
        current_ma = &settings->fields.charge_current_by_chemistry_ma[chemistry];
      }
      else if (focus->editor_id == CHARGE_SETTING_EDITOR_DISCHARGE_CURRENT) {
        current_ma = &settings->fields.discharge_current_by_chemistry_ma[chemistry];
      }
      if (current_ma != NULL) {
        *current_ma = *current_ma <= CHARGE_SETTING_CURRENT_HOLD_STEP_MA ?
            0 : *current_ma - CHARGE_SETTING_CURRENT_HOLD_STEP_MA;
        lv_roller_set_selected(focus->key_target, *current_ma / CHARGE_SETTING_CURRENT_ROLLER_STEP_MA, LV_ANIM_OFF);
      }
      else {
        control_key = LV_KEY_UP;
        lv_signal_send(focus->key_target, LV_SIGNAL_CONTROL, &control_key);
      }
    }
    break;
  case B6NEO_KEY_PC15_HOLD:
    if (focus->roller_open == 0) {
      leave_charge_setting_screen();
    }
    break;
  default:
    break;
  }

  if (keypad_action == B6NEO_KEY_PC14_TAP || keypad_action == B6NEO_KEY_PA10_TAP) {
    realign_charge_setting_row_labels();
  }
  charge_setting_navigation.previous_selection = lv_list_get_btn_selected(stock_charge_setting_widgets->list);
}

void charge_start_fault_event_cb(lv_obj_t *message_box, lv_event_t event)

{
  if ((message_box == stock_charge_setting_widgets->start_fault_dialog) && (event == LV_EVENT_PRESSED)) {
    lv_mbox_start_auto_close(message_box,0);
    stock_charge_setting_widgets->key_target = stock_charge_setting_widgets->list;
    lv_obj_set_event_cb(message_box, NULL);
    lv_obj_del(message_box);
    stock_charge_setting_widgets->roller_open = 0;
    stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_NONE;
    if (stock_charger_input_status->fault_code == CHARGER_FAULT_NONE) {
      if (stock_charger_control->fault_code != CHARGER_FAULT_NONE) {
        stock_charger_control->fault_code = CHARGER_FAULT_NONE;
      }
    }
    else {
      stock_charger_input_status->fault_code = CHARGER_FAULT_NONE;
    }
  }
  return;
}

/* 0x0800FC00 - Load the chemistry/task preset. Condition shows volts or a negative delta-peak threshold in mV. */
void load_condition_preset_and_update_label(int update_label)
{
  primary_settings_record_t *settings = &STOCK_PRIMARY_SETTINGS;
  battery_chemistry_t chemistry = settings->fields.task.chemistry;
  const uint8_t task_mode = settings->fields.task.task_mode;
  const battery_condition_direction_t direction = is_battery_discharge_task_selected()
      ? BATTERY_CONDITION_DISCHARGE : BATTERY_CONDITION_CHARGE;

  if (chemistry > BATTERY_CHEMISTRY_LEAD_ACID) {
    chemistry = BATTERY_CHEMISTRY_LIPO;
  }

  uint16_t *condition_mv = &settings->fields.condition_mv_by_chemistry[chemistry][direction];
  uint8_t preset = settings->fields.condition_preset_index_by_chemistry[chemistry][direction];
  uint8_t default_preset = default_primary_settings.fields.condition_preset_index_by_chemistry[chemistry][direction];

  if (direction == BATTERY_CONDITION_DISCHARGE) {
    const uint16_t *presets_mv = discharge_condition_presets_mv[chemistry];
    if (preset >= sizeof(discharge_condition_presets_mv[0]) / sizeof(presets_mv[0])) {
      preset = default_preset;
    }
    *condition_mv = presets_mv[preset];
    if (chemistry <= BATTERY_CHEMISTRY_LIHV && *condition_mv > presets_mv[4]) {
      *condition_mv = presets_mv[3];
    }
    else if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID && *condition_mv > presets_mv[2]) {
      *condition_mv = presets_mv[1];
    }
  }
  else if (chemistry <= BATTERY_CHEMISTRY_LIHV && task_mode == LITHIUM_TASK_STORAGE) {
    *condition_mv = settings->fields.lithium_storage_voltage_mv[chemistry];
  }
  else {
    static const uint8_t last_lithium_charge_preset[] = {10, 20, 12, 25};
    const uint16_t *presets_mv = charge_condition_presets_mv[chemistry];
    if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID && task_mode < LEAD_ACID_TASK_DISCHARGE) {
      preset = settings->fields.lead_acid_charge_preset_index[task_mode];
      default_preset = default_primary_settings.fields.lead_acid_charge_preset_index[task_mode];
    }
    if (preset >= sizeof(charge_condition_presets_mv[0]) / sizeof(presets_mv[0])) {
      preset = default_preset;
    }
    *condition_mv = presets_mv[preset];
    if (chemistry <= BATTERY_CHEMISTRY_LIHV && *condition_mv > presets_mv[last_lithium_charge_preset[chemistry]]) {
      *condition_mv = presets_mv[2];
    }
    else if ((chemistry == BATTERY_CHEMISTRY_NIMH || chemistry == BATTERY_CHEMISTRY_NICD) &&
             *condition_mv > presets_mv[9]) {
      *condition_mv = presets_mv[3];
    }
  }

  update_condition_preset_label_color();
  apply_condition_preset_label_style(stock_charge_setting_widgets->condition_label);
  if (update_label) {
    if (!is_nickel_chemistry_selected() || direction == BATTERY_CONDITION_DISCHARGE) {
      lv_label_set_text_fmt(stock_charge_setting_widgets->condition_label, "%d.%02dV",
                            *condition_mv / 1000, (*condition_mv % 1000) / 10);
    }
    else {
      lv_label_set_text_fmt(stock_charge_setting_widgets->condition_label, "-%d\xCE\x94mV", *condition_mv);
    }
  }
}

/* 0x0801230C - Dispatch keypad actions for the DC Power screen. */
void handle_dc_power_menu_input(void)

{
  dc_power_widgets_t *const menu = stock_dc_power_widgets;
  primary_settings_record_t *const settings = &STOCK_PRIMARY_SETTINGS;
  lv_obj_t *const selected_row = lv_list_get_btn_selected(menu->list);
  uint8_t control_key;

  if ((active_screen_id == B6NEO_SCREEN_DC_POWER) && (keypad_action != B6NEO_KEY_NONE)) {
    if (menu->battery_warning_dialog == NULL) {
      switch (keypad_action) {
      case B6NEO_KEY_PC14_TAP:
        if ((menu->editor_id == DC_POWER_EDITOR_VOLTAGE) && (menu->roller_open == 1)) {
          settings->fields.dc_output_voltage_mv = settings->fields.dc_output_voltage_mv + 100;
          if (STOCK_DC_OUTPUT_VOLTAGE_LIMIT_MV < (uint)settings->fields.dc_output_voltage_mv) {
            settings->fields.dc_output_voltage_mv = (uint16_t)STOCK_DC_OUTPUT_VOLTAGE_LIMIT_MV;
          }
          lv_roller_set_selected(menu->key_target,(int)(settings->fields.dc_output_voltage_mv - 5000) / 100 & 0xffff,0
                      );
        }
        else if ((menu->editor_id == DC_POWER_EDITOR_CURRENT) && (menu->roller_open == 1)) {
          settings->fields.dc_output_current_ma = settings->fields.dc_output_current_ma + 100;
          if (STOCK_DC_OUTPUT_CURRENT_LIMIT_MA < (uint)settings->fields.dc_output_current_ma) {
            settings->fields.dc_output_current_ma = (uint16_t)STOCK_DC_OUTPUT_CURRENT_LIMIT_MA;
          }
          lv_roller_set_selected(menu->key_target,(int)(settings->fields.dc_output_current_ma - 1000) / 100 & 0xffff,0
                      );
        }
        else {
          control_key = LV_KEY_DOWN;
          lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
          if ((((menu->roller_open == 0) && (stock_dc_power_rows[3] == selected_row)) &&
              (stock_dc_power_rows[3] == menu->previous_selection)) && (menu->key_target == menu->list)) {
            lv_list_set_btn_selected(menu->list,stock_dc_power_rows[0]);
          }
        }
        break;
      case B6NEO_KEY_PA10_TAP:
        if (menu->selection_seeded == 0) {
          menu->previous_selection = selected_row;
          menu->selection_seeded = 1;
        }
        if ((menu->editor_id == DC_POWER_EDITOR_VOLTAGE) && (menu->roller_open == 1)) {
          settings->fields.dc_output_voltage_mv = settings->fields.dc_output_voltage_mv + -100;
          if (settings->fields.dc_output_voltage_mv < 5000) {
            settings->fields.dc_output_voltage_mv = 5000;
          }
          lv_roller_set_selected(menu->key_target,(int)(settings->fields.dc_output_voltage_mv - 5000) / 100 & 0xffff,0
                      );
        }
        else if ((menu->editor_id == DC_POWER_EDITOR_CURRENT) && (menu->roller_open == 1)) {
          settings->fields.dc_output_current_ma = settings->fields.dc_output_current_ma + -100;
          if (settings->fields.dc_output_current_ma < 1000) {
            settings->fields.dc_output_current_ma = 1000;
          }
          lv_roller_set_selected(menu->key_target,(int)(settings->fields.dc_output_current_ma - 1000) / 100 & 0xffff,0
                      );
        }
        else {
          control_key = LV_KEY_UP;
          lv_signal_send(menu->key_target, LV_SIGNAL_CONTROL, &control_key);
          if ((((menu->roller_open == 0) && (stock_dc_power_rows[0] == selected_row)) &&
              (stock_dc_power_rows[0] == menu->previous_selection)) && (menu->key_target == menu->list)) {
            lv_list_set_btn_selected(menu->list,stock_dc_power_rows[3]);
          }
        }
        break;
      case B6NEO_KEY_PC15_TAP:
        if (menu->editor_id == DC_POWER_EDITOR_OUTPUT_VALIDATION) {
          lv_event_send(menu->key_target, LV_EVENT_PRESSED, NULL);
        }
        else {
          lv_event_send(menu->key_target, LV_EVENT_PRESSED, NULL);
          menu->selection_seeded = 0;
        }
        break;
      case B6NEO_KEY_PC14_HOLD:
        if ((menu->editor_id == DC_POWER_EDITOR_VOLTAGE) && (menu->roller_open == 1)) {
          settings->fields.dc_output_voltage_mv = settings->fields.dc_output_voltage_mv + 500;
          if (STOCK_DC_OUTPUT_VOLTAGE_LIMIT_MV < (uint)settings->fields.dc_output_voltage_mv) {
            settings->fields.dc_output_voltage_mv = (uint16_t)STOCK_DC_OUTPUT_VOLTAGE_LIMIT_MV;
          }
          lv_roller_set_selected(menu->key_target,(int)(settings->fields.dc_output_voltage_mv - 5000) / 100 & 0xffff,0
                      );
          keypad_hold_rearm_request = 1;
        }
        else if ((menu->editor_id == DC_POWER_EDITOR_CURRENT) && (menu->roller_open == 1)) {
          settings->fields.dc_output_current_ma = settings->fields.dc_output_current_ma + 500;
          if (STOCK_DC_OUTPUT_CURRENT_LIMIT_MA < (uint)settings->fields.dc_output_current_ma) {
            settings->fields.dc_output_current_ma = (uint16_t)STOCK_DC_OUTPUT_CURRENT_LIMIT_MA;
          }
          lv_roller_set_selected(menu->key_target,(int)(settings->fields.dc_output_current_ma - 1000) / 100 & 0xffff,0
                      );
          keypad_hold_rearm_request = 1;
        }
        break;
      case B6NEO_KEY_PA10_HOLD:
        if ((menu->editor_id == DC_POWER_EDITOR_VOLTAGE) && (menu->roller_open == 1)) {
          if (settings->fields.dc_output_voltage_mv <= 5500) {
            settings->fields.dc_output_voltage_mv = 5000;
          }
          else {
            settings->fields.dc_output_voltage_mv = settings->fields.dc_output_voltage_mv + -500;
          }
          lv_roller_set_selected(menu->key_target,(int)(settings->fields.dc_output_voltage_mv - 5000) / 100 & 0xffff,0
                      );
          keypad_hold_rearm_request = 1;
        }
        else if ((menu->editor_id == DC_POWER_EDITOR_CURRENT) && (menu->roller_open == 1)) {
          if (settings->fields.dc_output_current_ma <= 1500) {
            settings->fields.dc_output_current_ma = 1000;
          }
          else {
            settings->fields.dc_output_current_ma = settings->fields.dc_output_current_ma + -500;
          }
          lv_roller_set_selected(menu->key_target,(int)(settings->fields.dc_output_current_ma - 1000) / 100 & 0xffff,0
                      );
          keypad_hold_rearm_request = 1;
        }
        break;
      case B6NEO_KEY_PC15_HOLD:
        if (menu->editor_id == DC_POWER_EDITOR_OUTPUT_VALIDATION) {
          lv_event_send(menu->key_target, LV_EVENT_PRESSED, NULL);
        }
        else if (menu->roller_open == 0) {
          leave_dc_power_screen();
        }
        break;
      default:
        break;
      }
      menu->previous_selection = lv_list_get_btn_selected(menu->list);
    }
    else if ((keypad_action == B6NEO_KEY_PC15_TAP) || (keypad_action == B6NEO_KEY_PC15_HOLD)) {
      lv_obj_del(menu->battery_warning_dialog);
      menu->battery_warning_dialog = NULL;
      if (stock_charger_runtime->output_mode == CHARGER_OUTPUT_IDLE) {
        settings->fields.reset_current_ma = 1000;
        request_dc_power_start(1);
      }
    }
  }
  return;
}

void charge_setting_menu_event_cb(lv_obj_t *event_target, lv_event_t event)

{
  primary_settings_record_t *const settings = &STOCK_PRIMARY_SETTINGS;
  uint8_t chemistry = settings->fields.task.chemistry;
  int task_started;

  if (event < CHARGE_SETTING_EVENT_ID_LIMIT) {
    if (event_target == stock_charge_setting_widgets->list) {
      lv_obj_t *selected_row = lv_list_get_btn_selected(stock_charge_setting_widgets->list);
      lv_event_send(selected_row, LV_EVENT_PRESSED, NULL);
    }
    else if (stock_charge_setting_rows[CHARGE_SETTING_ROW_BATTERY_TYPE] == event_target) {
      if (settings->fields.task.active_mode == 0) {
        stock_charge_setting_widgets->roller_open = 1;
        open_charge_setting_roller(CHARGE_SETTING_ROW_BATTERY_TYPE);
        stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_BATTERY_TYPE;
      }
    }
    else if (stock_charge_setting_rows[CHARGE_SETTING_ROW_CELL_COUNT] == event_target) {
      if (settings->fields.task.active_mode == 0) {
        stock_charge_setting_widgets->roller_open = 1;
        open_charge_setting_roller(CHARGE_SETTING_ROW_CELL_COUNT);
        stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_CELL_COUNT;
      }
    }
    else if (stock_charge_setting_rows[CHARGE_SETTING_ROW_TASK_MODE] == event_target) {
      if (settings->fields.task.active_mode == 0) {
        stock_charge_setting_widgets->roller_open = 1;
        open_charge_setting_roller(CHARGE_SETTING_ROW_TASK_MODE);
        stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_TASK_MODE;
      }
    }
    else if (stock_charge_setting_rows[CHARGE_SETTING_ROW_CONDITION] == event_target) {
      if (settings->fields.task.active_mode == 0) {
        stock_charge_setting_widgets->roller_open = 1;
        open_charge_setting_roller(CHARGE_SETTING_ROW_CONDITION);
        stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_CONDITION;
      }
    }
    else if (stock_charge_setting_rows[CHARGE_SETTING_ROW_CHARGE_CURRENT] == event_target) {
      stock_charge_setting_widgets->roller_open = 1;
      open_charge_setting_roller(CHARGE_SETTING_ROW_CHARGE_CURRENT);
      stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_CHARGE_CURRENT;
    }
    else if (stock_charge_setting_rows[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] == event_target) {
      stock_charge_setting_widgets->roller_open = 1;
      stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_DISCHARGE_CURRENT;
      open_charge_setting_roller(CHARGE_SETTING_ROW_DISCHARGE_CURRENT);
    }
    else if (stock_charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_COUNT] == event_target) {
      if ((settings->fields.task.active_mode == 0) && is_nickel_cycle_task_selected()) {
        stock_charge_setting_widgets->roller_open = 1;
        stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_CYCLE_COUNT;
        open_charge_setting_roller(CHARGE_SETTING_ROW_CYCLE_COUNT);
      }
    }
    else if (stock_charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_DELAY] == event_target) {
      if ((settings->fields.task.active_mode == 0) &&
         ((is_nickel_cycle_task_selected() || is_nickel_repeak_task_selected()))) {
        stock_charge_setting_widgets->roller_open = 1;
        open_charge_setting_roller(CHARGE_SETTING_ROW_CYCLE_DELAY);
        stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_CYCLE_DELAY;
      }
    }
    else if (stock_charge_setting_rows[CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF] == event_target) {
      if (settings->fields.task.active_mode == 0) {
        stock_charge_setting_widgets->roller_open = 1;
        open_charge_setting_roller(CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF);
        stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_TEMPERATURE_CUTOFF;
      }
    }
    else if (stock_charge_setting_rows[CHARGE_SETTING_ROW_START] == event_target) {
      if (settings->fields.task.active_mode == 0) {
        STOCK_DASHBOARD_CONFIRM_PRESS_COUNT = 0;
        STOCK_LITHIUM_STORAGE_TIMER_STARTED = 0;
        load_battery_task_voltage_target((uintptr_t)settings, 0, 0, 0);
        task_started = try_start_battery_task(&stock_charger_control->fault_code, stock_charger_runtime, settings);
        if ((task_started == 0) || (stock_charger_control->fault_code != 0)) {
          stock_charge_setting_widgets->start_fault_dialog = build_charge_start_fault_dialog(charge_setting_screen_root);
          lv_mbox_stop_auto_close(stock_charge_setting_widgets->start_fault_dialog);
          stock_charge_setting_widgets->key_target = stock_charge_setting_widgets->start_fault_dialog;
          stock_charge_setting_widgets->roller_open = 1;
          stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_START_FAULT;
        }
        else {
          reset_battery_task_cycle_history();
          leave_charge_setting_screen();
          if (stock_charger_runtime->balance_connected == 1) {
            settings->fields.task.remembered_series_cells[chemistry] = stock_charger_runtime->detected_series_cells;
          }
        }
        STOCK_SETTINGS_SAVE_PENDING = 1;
      }
    }
    else if (stock_charge_setting_rows[CHARGE_SETTING_ROW_BACK] == event_target) {
      leave_charge_setting_screen();
      STOCK_DASHBOARD_CONFIRM_PRESS_COUNT = 1;
    }
  }
  return;
}

/* 0x0801B600 - Open the submenu for the activated row or pop the screen stack for Back. */
void system_settings_menu_event_cb(lv_obj_t *event_target, lv_event_t event)

{
  lv_obj_t *selected_row;

  /* The keypad sends event 0 to the list. Forward LV_EVENT_REFRESH
   * to the selected button to activate its row. */
  if (event_target == stock_system_setting_widgets->list) {
    selected_row = lv_list_get_btn_selected(stock_system_setting_widgets->list);
    lv_event_send(selected_row, LV_EVENT_REFRESH, NULL);
  }
  else if (stock_system_setting_rows[SYSTEM_SETTING_ROW_DC_INPUT_SOURCE] == event_target) {
    if (((event == LV_EVENT_REFRESH) && (STOCK_PRIMARY_SETTINGS.fields.task.active_mode != 1)) && (STOCK_SECONDARY_SETTINGS.fields.input_source_status != INPUT_SOURCE_USB_PD))
    {
      stock_system_setting_widgets->last_opened_row = SYSTEM_SETTING_ROW_DC_INPUT_SOURCE;
      active_screen_id = B6NEO_SCREEN_DC_INPUT_SOURCE;
      push_screen_and_request_transition(active_screen_id);
    }
  }
  else if (stock_system_setting_rows[SYSTEM_SETTING_ROW_TASK_PARAMETERS] == event_target) {
    if (event == LV_EVENT_REFRESH) {
      stock_system_setting_widgets->last_opened_row = SYSTEM_SETTING_ROW_TASK_PARAMETERS;
      active_screen_id = B6NEO_SCREEN_TASK_PARAMETERS;
      push_screen_and_request_transition(active_screen_id);
    }
  }
  else if (stock_system_setting_rows[SYSTEM_SETTING_ROW_PREFERENCE] == event_target) {
    if (event == LV_EVENT_REFRESH) {
      stock_system_setting_widgets->last_opened_row = SYSTEM_SETTING_ROW_PREFERENCE;
      active_screen_id = B6NEO_SCREEN_SYSTEM_SETTINGS;
      push_screen_and_request_transition(active_screen_id);
    }
  }
  else if (stock_system_setting_rows[SYSTEM_SETTING_ROW_DC_POWER] == event_target) {
    if (event == LV_EVENT_REFRESH) {
      stock_system_setting_widgets->last_opened_row = SYSTEM_SETTING_ROW_DC_POWER;
      active_screen_id = B6NEO_SCREEN_DC_POWER;
      push_screen_and_request_transition(active_screen_id);
    }
  }
  else if (stock_system_setting_rows[SYSTEM_SETTING_ROW_BATTERY_METER] == event_target) {
    if ((event == LV_EVENT_REFRESH) &&
       ((stock_charger_runtime->output_mode == CHARGER_OUTPUT_IDLE || stock_charger_runtime->output_mode == CHARGER_OUTPUT_RESISTANCE_TEST))) {
      stock_system_setting_widgets->last_opened_row = SYSTEM_SETTING_ROW_BATTERY_METER;
      active_screen_id = B6NEO_SCREEN_BATTERY_METER;
      push_screen_and_request_transition(active_screen_id);
    }
  }
  else if (stock_system_setting_rows[SYSTEM_SETTING_ROW_FACTORY_SETTINGS] == event_target) {
    if ((event == LV_EVENT_REFRESH) && (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == 0)) {
      stock_system_setting_widgets->last_opened_row = SYSTEM_SETTING_ROW_FACTORY_SETTINGS;
      active_screen_id = B6NEO_SCREEN_FACTORY_SETTINGS;
      push_screen_and_request_transition(active_screen_id);
    }
  }
  else if (stock_system_setting_rows[SYSTEM_SETTING_ROW_SYSTEM_INFO] == event_target) {
    if (event == LV_EVENT_REFRESH) {
      active_screen_id = B6NEO_SCREEN_SYSTEM_INFO;
      push_screen_and_request_transition(active_screen_id);
      stock_system_setting_widgets->last_opened_row = SYSTEM_SETTING_ROW_SYSTEM_INFO;
    }
  }
  else if (stock_system_setting_rows[SYSTEM_SETTING_ROW_SYSTEM_UPGRADE] == event_target) {
    if ((event == LV_EVENT_REFRESH) && (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == 0)) {
      active_screen_id = B6NEO_SCREEN_SYSTEM_UPGRADE;
      push_screen_and_request_transition(active_screen_id);
      stock_system_setting_widgets->last_opened_row = SYSTEM_SETTING_ROW_SYSTEM_UPGRADE;
    }
  }
  else if (stock_system_setting_rows[SYSTEM_SETTING_ROW_REGULATORY] == event_target) {
    if (event == LV_EVENT_REFRESH) {
      active_screen_id = B6NEO_SCREEN_REGULATORY;
      push_screen_and_request_transition(active_screen_id);
      stock_system_setting_widgets->last_opened_row = SYSTEM_SETTING_ROW_REGULATORY;
    }
  }
  else if ((stock_system_setting_rows[SYSTEM_SETTING_ROW_BACK] == event_target) && (event == LV_EVENT_REFRESH)) {
    stock_system_setting_widgets->last_opened_row = SYSTEM_SETTING_ROW_BACK;
    pop_screen_and_request_transition();
    active_screen_id = B6NEO_SCREEN_MAIN_CHARGER;
    if (get_requested_screen_id() != B6NEO_SCREEN_MAIN_CHARGER) {
      set_requested_screen_id(B6NEO_SCREEN_MAIN_CHARGER);
    }
  }
  return;
}

/* 0x0801B898 - Open a Preference setting editor or return to the System Setting menu. */
void preference_menu_event_cb(lv_obj_t *event_target, lv_event_t event)

{

  if (event < LV_EVENT_DELETE) {
    if (event_target == stock_preference_widgets->list) {
      lv_obj_t *selected_row = lv_list_get_btn_selected(stock_preference_widgets->list);
      lv_event_send(selected_row, LV_EVENT_REFRESH, NULL);
    }
    else if (stock_preference_rows[0] == event_target) {
      open_system_settings_roller(0);
      stock_preference_widgets->editor_id = PREFERENCE_EDITOR_LANGUAGE;
      stock_preference_widgets->roller_open = 1;
    }
    else if (stock_preference_rows[1] == event_target) {
      open_system_settings_roller(1);
      stock_preference_widgets->editor_id = PREFERENCE_EDITOR_BRIGHTNESS;
      stock_preference_widgets->roller_open = 1;
    }
    else if (stock_preference_rows[2] == event_target) {
      open_system_settings_roller(2);
      stock_preference_widgets->editor_id = PREFERENCE_EDITOR_BUZZER_VOLUME;
      stock_preference_widgets->roller_open = 1;
    }
    else if (stock_preference_rows[3] == event_target) {
      open_system_settings_roller(3);
      stock_preference_widgets->editor_id = PREFERENCE_EDITOR_COMPLETION_SIGNAL;
      stock_preference_widgets->roller_open = 1;
    }
    else if (stock_preference_rows[4] == event_target) {
      open_system_settings_roller(4);
      stock_preference_widgets->editor_id = PREFERENCE_EDITOR_STARTUP_WARNING;
      stock_preference_widgets->roller_open = 1;
    }
    else if ((stock_preference_rows[5] == event_target) && (event == LV_EVENT_REFRESH)) {
      pop_screen_and_request_transition();
      active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
      STOCK_SETTINGS_SAVE_PENDING = 1;
    }
  }
  return;
}

/* 0x0801B984 - Dispatch the Voltage, Current, Start and Back rows. Start opens the battery warning. */
void dc_power_menu_event_cb(lv_obj_t *event_target, lv_event_t event)

{

  if (event < LV_EVENT_DELETE) {
    if (event_target == stock_dc_power_widgets->list) {
      lv_obj_t *selected_row = lv_list_get_btn_selected(stock_dc_power_widgets->list);
      lv_event_send(selected_row, LV_EVENT_PRESSED, NULL);
    }
    else if (stock_dc_power_rows[0] == event_target) {
      if (stock_charger_runtime->output_mode == CHARGER_OUTPUT_IDLE) {
        stock_dc_power_widgets->roller_open = 1;
        open_dc_power_setting_roller(0);
        stock_dc_power_widgets->editor_id = DC_POWER_EDITOR_VOLTAGE;
      }
    }
    else if (stock_dc_power_rows[1] == event_target) {
      if (stock_charger_runtime->output_mode == CHARGER_OUTPUT_IDLE) {
        stock_dc_power_widgets->roller_open = 1;
        open_dc_power_setting_roller(1);
        stock_dc_power_widgets->editor_id = DC_POWER_EDITOR_CURRENT;
      }
    }
    else if (stock_dc_power_rows[2] == event_target) {
      if ((stock_charger_runtime->output_mode == CHARGER_OUTPUT_IDLE) && (stock_dc_power_widgets->battery_warning_dialog == NULL)) {
        stock_dc_power_widgets->battery_warning_dialog = build_dc_power_battery_warning_dialog(dc_power_screen_root);
      }
    }
    else if (stock_dc_power_rows[3] == event_target) {
      leave_dc_power_screen();
    }
  }
  return;
}

void dc_input_source_menu_event_cb(lv_obj_t *event_target, lv_event_t event)

{
  lv_obj_t *selected_row;

  if (event < LV_EVENT_DELETE) {
    if (event_target == stock_dc_input_widgets->list) {
      selected_row = lv_list_get_btn_selected(stock_dc_input_widgets->list);
      lv_event_send(selected_row, LV_EVENT_PRESSED, NULL);
    }
    else if (stock_dc_input_rows[0] == event_target) {
      if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == 0) {
        open_dc_input_source_setting_popup(0);
      }
    }
    else if (stock_dc_input_rows[1] == event_target) {
      if (((STOCK_PRIMARY_SETTINGS.fields.task.active_mode == 0) && (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile != DC_INPUT_PROFILE_PSA100)) &&
         (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile != DC_INPUT_PROFILE_ADAPTER)) {
        open_dc_input_source_setting_popup(1);
      }
    }
    else if (stock_dc_input_rows[2] == event_target) {
      if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == 0) {
        open_dc_input_source_setting_popup(2);
      }
    }
    else if (stock_dc_input_rows[3] == event_target) {
      if (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_ADAPTER) {
        STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = 10000;
        STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w = default_secondary_settings.fields.input_power_limit_w;
      }
      else if (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_BATTERY) {
        if (24000 < STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv) {
          STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = 24000;
        }
      }
      else if (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_PSA100) {
        if (stock_charger_input_status->input_voltage_mv < 18000) {
          STOCK_SECONDARY_SETTINGS.fields.dc_input_profile = DC_INPUT_PROFILE_ADAPTER;
          STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = 10000;
          STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w = default_secondary_settings.fields.input_power_limit_w;
        }
        else {
          STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = stock_charger_input_status->input_voltage_mv - 2000;
          STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w = 100;
        }
      }
      leave_dc_input_source_screen();
    }
  }
  return;
}

/* Dismiss pending fault, startup warning and other transient widgets during keypad handling. */
bool dismiss_dashboard_overlays_on_key(void)

{
  bool fault_overlay_dismissed = false;
  if (main_fault_overlay.active == '\x01') {
    main_fault_overlay.active = '\0';
    if (main_fault_overlay.widget != 0) {
      lv_obj_del((lv_obj_t *)(main_fault_overlay.widget));
      main_fault_overlay.widget = 0;
    }
    if (stock_charger_input_status->fault_code == CHARGER_FAULT_NONE) {
      if (stock_charger_control->fault_code != CHARGER_FAULT_NONE) {
        stock_charger_control->fault_code = CHARGER_FAULT_NONE;
      }
    }
    else {
      stock_charger_input_status->fault_code = CHARGER_FAULT_NONE;
    }
    STOCK_PRIMARY_SETTINGS.fields.task.active_mode = 0;
    stop_charger_output_and_clear_mode();
    clear_session_measurements_on_fault();
    fault_overlay_dismissed = true;
  }
  main_fault_overlay.was_active = main_fault_overlay.active;
  if (startup_warning_active == 1) {
    lv_obj_del(startup_warning_widget);
    startup_warning_active = 0;
  }
  if (*dashboard_secondary_overlay != NULL) {
    STOCK_DASHBOARD_CONFIRM_PRESS_COUNT = 1;
    lv_obj_del(*dashboard_secondary_overlay);
    *dashboard_secondary_overlay = NULL;
  }
  return fault_overlay_dismissed;
}

void return_to_dashboard_for_dc_power(void)

{
  stock_dc_power_widgets->editor_id = DC_POWER_EDITOR_NONE;
  stock_dc_power_widgets->roller_open = 0;
  pop_two_screens_and_request_transition();
  active_screen_id = B6NEO_SCREEN_MAIN_CHARGER;
  return;
}

/* 0x08020BA8 - Pop the screen stack through the screen manager. On success, set the active screen to 1. */
void return_from_cell_monitor(void)
{
  uint32_t popped = pop_screen_and_request_transition();
  if (popped == 1) {
    active_screen_id = B6NEO_SCREEN_MAIN_CHARGER;
    if (get_requested_screen_id() != B6NEO_SCREEN_MAIN_CHARGER) {
      set_requested_screen_id(B6NEO_SCREEN_MAIN_CHARGER);
    }
  }
}

void leave_dc_power_screen(void)

{
  stock_dc_power_widgets->roller_open = 0;
  pop_screen_and_request_transition();
  active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
  return;
}

void leave_dc_input_source_screen(void)

{
  STOCK_SETTINGS_SAVE_PENDING = 1;
  dc_input_editor = DC_INPUT_EDITOR_CLOSED;
  pop_screen_and_request_transition();
  active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
  return;
}

/* 0x080215CC - Dispatch keypad actions for the Regulatory screen. */
void handle_regulatory_input(void)

{
  if (((active_screen_id == B6NEO_SCREEN_REGULATORY) && (keypad_action != B6NEO_KEY_NONE)) &&
     ((keypad_action == B6NEO_KEY_PC15_TAP || (keypad_action == B6NEO_KEY_PC15_HOLD)))) {
    pop_screen_and_request_transition();
    active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
  }
  return;
}

/* 0x080219C4 - Dispatch keypad actions for the Battery Meter screen. */
uint32_t handle_battery_meter_input(void)

{
  uint32_t action_dispatched;

  if ((active_screen_id == B6NEO_SCREEN_BATTERY_METER) && (keypad_action != B6NEO_KEY_NONE)) {
    if (keypad_action == B6NEO_KEY_PC14_TAP) {
      pop_screen_and_request_transition();
      active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
    }
    else if (keypad_action == B6NEO_KEY_PA10_TAP) {
      battery_meter_resistance_view = battery_meter_resistance_view == BATTERY_METER_VIEW_VOLTAGE ?
          BATTERY_METER_VIEW_RESISTANCE : BATTERY_METER_VIEW_VOLTAGE;
    }
    else if (keypad_action == B6NEO_KEY_PC15_TAP) {
      if (STOCK_BATTERY_METER_EDITOR_ID == BATTERY_METER_FAULT_DIALOG_FOCUSED) {
        lv_event_send(STOCK_BATTERY_METER_KEY_TARGET, LV_EVENT_PRESSED, NULL);
        STOCK_BATTERY_METER_EDITOR_ID = 0;
      }
      else {
        battery_meter_start_pending = 1;
      }
    }
    action_dispatched = 1;
  }
  else {
    action_dispatched = 0;
  }
  return action_dispatched;
}

/* 0x08021CA4 - Dispatch keypad actions for the Factory Settings confirmation. */
void handle_factory_settings_input(void)

{
  if (active_screen_id == B6NEO_SCREEN_FACTORY_SETTINGS) {
    uint8_t control_key;
    const lv_btn_state_t reset_button_state = lv_btn_get_state(*stock_factory_reset_button);
    const lv_btn_state_t back_button_state = lv_btn_get_state(*stock_factory_back_button);
    switch (keypad_action) {
    case B6NEO_KEY_PC14_TAP:
    case B6NEO_KEY_PC14_HOLD:
      if (*stock_factory_confirmation_box == *stock_factory_key_target) {
        control_key = LV_KEY_DOWN;
        lv_signal_send(*stock_factory_key_target, LV_SIGNAL_CONTROL, &control_key);
      }
      else {
        lv_btn_set_state(*stock_factory_back_button, LV_BTN_STATE_TGL_REL);
        if (reset_button_state == LV_BTN_STATE_TGL_REL) {
          lv_btn_set_state(*stock_factory_reset_button, LV_BTN_STATE_PR);
        }
      }
      break;
    case B6NEO_KEY_PA10_TAP:
    case B6NEO_KEY_PA10_HOLD:
      if (*stock_factory_confirmation_box == *stock_factory_key_target) {
        control_key = LV_KEY_UP;
        lv_signal_send(*stock_factory_key_target, LV_SIGNAL_CONTROL, &control_key);
      }
      else {
        lv_btn_set_state(*stock_factory_reset_button, LV_BTN_STATE_TGL_REL);
        if (back_button_state == LV_BTN_STATE_TGL_REL) {
          lv_btn_set_state(*stock_factory_back_button, LV_BTN_STATE_PR);
        }
      }
      break;
    case B6NEO_KEY_PC15_TAP:
    case B6NEO_KEY_PC15_HOLD:
      if (*stock_factory_confirmation_box == *stock_factory_key_target) {
        lv_event_send(*stock_factory_key_target, LV_EVENT_PRESSED, NULL);
      }
      else if (reset_button_state == LV_BTN_STATE_PR) {
        build_yes_no_confirmation_mbox(*stock_factory_content, (int)stock_factory_confirmation_style_base,
                     stock_factory_reset_questions[STOCK_SECONDARY_SETTINGS.fields.language_index],
                     factory_settings_confirmation_event_cb);
        lv_mbox_stop_auto_close(*stock_factory_confirmation_box);
        *stock_factory_key_target = *stock_factory_confirmation_box;
      }
      else {
        pop_screen_and_request_transition();
        active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
      }
      break;
    default:
      break;
    }
  }
  return;
}

void factory_settings_confirmation_event_cb(lv_obj_t *message_box, lv_event_t event)
{
  if (*stock_factory_confirmation_box != message_box) {
    return;
  }

  if (event == LV_EVENT_PRESSED) {
    *stock_factory_confirmation_choice = lv_mbox_get_active_btn(message_box);
    lv_mbox_start_auto_close(message_box, 0);
  }
  else if (event == LV_EVENT_DELETE) {
    *stock_factory_key_target = *stock_factory_reset_button;
    if (*stock_factory_confirmation_choice == 0) {
      STOCK_FACTORY_SETTINGS_RESET_PENDING = 1;
      save_pending_settings();
      pop_screen_and_request_transition();
      active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
    }
  }
}

void language_roller_event_cb(lv_obj_t *roller, lv_event_t event)
{
  if (event != LV_EVENT_PRESSED) {
    return;
  }

  STOCK_SECONDARY_SETTINGS.fields.language_index = (uint8_t)lv_roller_get_selected(roller);
  clear_system_settings_preference_screen();
  initialize_system_settings_screen();
  stock_preference_widgets->editor_id = PREFERENCE_EDITOR_NONE;
  stock_preference_widgets->roller_open = 0;
}

void dc_power_voltage_roller_event_cb(lv_obj_t *roller, lv_event_t event)
{
  if (event != LV_EVENT_PRESSED) {
    return;
  }

  primary_settings_record_t *const settings = &STOCK_PRIMARY_SETTINGS;
  settings->fields.dc_output_voltage_mv = (uint16_t)(5000 + lv_roller_get_selected(roller) * 100);
  settings->fields.requested_dc_output_voltage_mv = settings->fields.dc_output_voltage_mv;
  settings->fields.task_charge_current_ma = settings->fields.dc_output_current_ma;
  clamp_dc_power_settings_to_input_budget();

  const uint16_t voltage_mv = settings->fields.dc_output_voltage_mv;
  const uint16_t current_ma = settings->fields.dc_output_current_ma;
  lv_label_set_text_fmt(stock_dc_power_widgets->voltage_label, "%d.%dV ", voltage_mv / 1000, voltage_mv % 1000 / 100);
  lv_label_set_text_fmt(stock_dc_power_widgets->current_label, "%d.%dA ", current_ma / 1000, current_ma % 1000 / 100);
  close_dc_power_editor(roller);
}

void dc_power_current_roller_event_cb(lv_obj_t *roller, lv_event_t event)
{
  if (event != LV_EVENT_PRESSED) {
    return;
  }

  primary_settings_record_t *const settings = &STOCK_PRIMARY_SETTINGS;
  const uint16_t current_ma = (uint16_t)(1000 + lv_roller_get_selected(roller) * 100);
  settings->fields.task_charge_current_ma = current_ma;
  settings->fields.dc_output_current_ma = current_ma;
  lv_label_set_text_fmt(stock_dc_power_widgets->current_label, "%d.%dA ", current_ma / 1000, current_ma % 1000 / 100);
  close_dc_power_editor(roller);
}

void dc_input_max_power_roller_event_cb(lv_obj_t *roller, lv_event_t event)
{
  if (event != LV_EVENT_PRESSED) {
    return;
  }

  const uint32_t power_limit_w = 100 + lv_roller_get_selected(roller) * 5;
  STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w = power_limit_w;
  lv_label_set_text_fmt(stock_dc_input_widgets->max_power_label, "%dW ", (int)power_limit_w);
  close_dc_input_roller(roller);
}

void lcd_backlight_roller_event_cb(lv_obj_t *roller, lv_event_t event)
{
  if (event != LV_EVENT_PRESSED) {
    return;
  }

  const uint8_t brightness = (uint8_t)lv_roller_get_selected(roller);
  STOCK_SECONDARY_SETTINGS.fields.lcd_brightness = brightness;
  lv_label_set_text(stock_preference_widgets->brightness_label,
                    preference_level_labels[preference_language_index()][brightness + 1]);
  close_preference_roller(roller);
  lcd_apply_saved_backlight_brightness();
}

void dc_input_cutoff_roller_event_cb(lv_obj_t *roller, lv_event_t event)
{
  if (event != LV_EVENT_PRESSED) {
    return;
  }

  const uint32_t cutoff_mv = 10000 + lv_roller_get_selected(roller) * 100;
  STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = cutoff_mv;
  lv_label_set_text_fmt(stock_dc_input_widgets->cutoff_voltage_label, "%d.%dV ",
                        (int)(cutoff_mv / 1000), (int)(cutoff_mv % 1000 / 100));
  close_dc_input_roller(roller);
  STOCK_SETTINGS_SAVE_PENDING = 1;
}

void buzzer_volume_roller_event_cb(lv_obj_t *roller, lv_event_t event)
{
  if (event != LV_EVENT_PRESSED) {
    return;
  }

  const uint8_t volume = (uint8_t)lv_roller_get_selected(roller);
  STOCK_SECONDARY_SETTINGS.fields.buzzer_volume = volume;
  lv_label_set_text(stock_preference_widgets->buzzer_volume_label,
                    preference_level_labels[preference_language_index()][volume]);
  close_preference_roller(roller);
}

void completion_signal_roller_event_cb(lv_obj_t *roller, lv_event_t event)
{
  if (event != LV_EVENT_PRESSED) {
    return;
  }

  const uint8_t signal = (uint8_t)lv_roller_get_selected(roller);
  STOCK_SECONDARY_SETTINGS.fields.repeat_completion_buzzer = signal;
  lv_label_set_text(stock_preference_widgets->completion_signal_label,
                    completion_signal_labels[preference_language_index()][signal]);
  close_preference_roller(roller);
}

void startup_warning_roller_event_cb(lv_obj_t *roller, lv_event_t event)
{
  if (event != LV_EVENT_PRESSED) {
    return;
  }

  const bool warning_enabled = lv_roller_get_selected(roller) != 0;
  STOCK_SECONDARY_SETTINGS.fields.startup_warning_enabled = warning_enabled;
  lv_label_set_text(stock_preference_widgets->startup_warning_label,
                    on_off_labels[preference_language_index()][warning_enabled]);
  close_preference_roller(roller);
}

void temperature_cutoff_roller_event_cb(lv_obj_t *temperature_roller, lv_event_t event)
{
  if (event == LV_EVENT_PRESSED) {
    uint16_t temperature_cutoff_c = lv_roller_get_selected(temperature_roller) + CHARGE_SETTING_MIN_TEMPERATURE_CUTOFF_C;
    STOCK_PRIMARY_SETTINGS.fields.temperature_cutoff_c = temperature_cutoff_c;
    lv_label_set_text_fmt(stock_charge_setting_widgets->temperature_cutoff_label, "%d\342\204\203 ",
                          (int)temperature_cutoff_c);
    stock_charge_setting_widgets->key_target = stock_charge_setting_widgets->list;
    lv_obj_set_event_cb(temperature_roller, NULL);
    lv_obj_del(temperature_roller);
    stock_charge_setting_widgets->roller_open = 0;
    stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_NONE;
  }
}

/* 0x08022914 - Save the chosen series count for this chemistry and refresh its label.
 * The PB mapping handles a third index for 12S, though the current picker offers two. */
void commit_battery_cell_selection(lv_obj_t *cell_count_roller, lv_event_t event)
{
  battery_task_settings_prefix_t *const task = &STOCK_PRIMARY_SETTINGS.fields.task;
  uint8_t chemistry = task->chemistry;
  uint32_t nominal_pack_mv = 0;

  if (event != LV_EVENT_PRESSED) {
    return;
  }

  task->working_series_cells = (uint8_t)(lv_roller_get_selected(cell_count_roller) + 1);
  if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID) {
    /* The lead-acid choices represent 6 V, 12 V or 24 V packs. */
    switch (task->working_series_cells) {
    case 1:
      task->working_series_cells = 3;
      nominal_pack_mv = 6000;
      break;
    case 2:
      task->working_series_cells = 6;
      nominal_pack_mv = 12000;
      break;
    case 3:
      task->working_series_cells = 12;
      nominal_pack_mv = 24000;
      break;
    }
  }
  else {
    nominal_pack_mv = (uint16_t)(nominal_cell_voltage_mv[chemistry] * task->working_series_cells);
  }
  task->remembered_series_cells[chemistry] = task->working_series_cells;
  lv_label_set_text_fmt(stock_charge_setting_widgets->cell_count_label, "%dS(%d.%dV)",
                        (int)task->working_series_cells, (int)(nominal_pack_mv / 1000),
                        (int)(nominal_pack_mv % 1000 / 100));

  stock_charge_setting_widgets->key_target = stock_charge_setting_widgets->list;
  lv_obj_set_event_cb(cell_count_roller, NULL);
  lv_obj_del(cell_count_roller);
  stock_charge_setting_widgets->roller_open = 0;
  stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_NONE;
}

void charge_current_roller_event_cb(lv_obj_t *current_roller, lv_event_t event)
{
  primary_settings_record_t *const settings = &STOCK_PRIMARY_SETTINGS;
  uint8_t chemistry = settings->fields.task.chemistry;

  if (event == LV_EVENT_PRESSED) {
    uint16_t selected_index = lv_roller_get_selected(current_roller);
    uint16_t charge_current_ma = (uint16_t)(200 + selected_index * CHARGE_SETTING_CURRENT_ROLLER_STEP_MA);
    settings->fields.charge_current_by_chemistry_ma[chemistry] = charge_current_ma;
    settings->fields.task_charge_current_ma = charge_current_ma;
    lv_label_set_text_fmt(stock_charge_setting_widgets->charge_current_label, "%d.%dA",
                          charge_current_ma / 1000, charge_current_ma % 1000 / 100);
    stock_charge_setting_widgets->key_target = stock_charge_setting_widgets->list;
    lv_obj_set_event_cb(current_roller, NULL);
    lv_obj_del(current_roller);
    stock_charge_setting_widgets->roller_open = 0;
    stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_NONE;
  }
}

/* 0x08022AC4 - Commit the selected Condition preset and show a warning if it exceeds the factory setting. */
void condition_roller_event_cb(lv_obj_t *roller, lv_event_t event)
{
  if (event != LV_EVENT_PRESSED) {
    return;
  }

  primary_settings_record_t *settings = &STOCK_PRIMARY_SETTINGS;
  const battery_chemistry_t chemistry = settings->fields.task.chemistry;
  const uint8_t edited_task_mode = settings->fields.task.task_mode;
  const battery_condition_direction_t direction = is_battery_discharge_task_selected()
      ? BATTERY_CONDITION_DISCHARGE : BATTERY_CONDITION_CHARGE;
  const uint16_t selected_preset = lv_roller_get_selected(roller);

  if (chemistry <= BATTERY_CHEMISTRY_LIHV && edited_task_mode == LITHIUM_TASK_STORAGE) {
    settings->fields.lithium_storage_voltage_mv[chemistry] = lithium_storage_presets_mv[chemistry][selected_preset];
  }
  else if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID && edited_task_mode < LEAD_ACID_TASK_DISCHARGE) {
    settings->fields.lead_acid_charge_preset_index[edited_task_mode] = (uint8_t)selected_preset;
  }
  else if (chemistry <= BATTERY_CHEMISTRY_LEAD_ACID) {
    settings->fields.condition_preset_index_by_chemistry[chemistry][direction] = (uint8_t)selected_preset;
  }

  load_condition_preset_and_update_label(1);
  stock_charge_setting_widgets->key_target = stock_charge_setting_widgets->list;
  lv_obj_set_event_cb(roller, NULL);
  lv_obj_del(roller);
  stock_charge_setting_widgets->roller_open = 0;
  stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_NONE;

  const uint8_t task_mode = settings->fields.task.task_mode;
  if (charge_condition_warning_required(chemistry, task_mode)) {
    uint8_t factory_preset = default_primary_settings.fields.condition_preset_index_by_chemistry[chemistry][BATTERY_CONDITION_CHARGE];
    if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID && task_mode != LEAD_ACID_TASK_NORMAL_CHARGE) {
      /* Stock uses the generic Pb charge row plus five 10 mV steps for AGM and Cold Charge. */
      factory_preset += 5;
    }
    stock_charge_setting_widgets->cutoff_warning = update_cutoffvoltagewarning_dialog(
        charge_setting_screen_root, charge_condition_presets_mv[chemistry][factory_preset]);
  }
}

bool charge_condition_warning_required(battery_chemistry_t chemistry, uint8_t task_mode)
{
  if (is_battery_discharge_task_selected() || stock_charge_setting_widgets->cutoff_warning != NULL) {
    return false;
  }

  const primary_settings_record_t *settings = &STOCK_PRIMARY_SETTINGS;
  if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID) {
    return task_mode < LEAD_ACID_TASK_DISCHARGE &&
        settings->fields.lead_acid_charge_preset_index[task_mode] >
            default_primary_settings.fields.lead_acid_charge_preset_index[task_mode];
  }
  if (chemistry > BATTERY_CHEMISTRY_NICD ||
      (chemistry <= BATTERY_CHEMISTRY_LIHV && task_mode == LITHIUM_TASK_STORAGE) ||
      (chemistry >= BATTERY_CHEMISTRY_NIMH && task_mode >= NICKEL_TASK_DISCHARGE)) {
    return false;
  }
  return settings->fields.condition_preset_index_by_chemistry[chemistry][BATTERY_CONDITION_CHARGE] >
      default_primary_settings.fields.condition_preset_index_by_chemistry[chemistry][BATTERY_CONDITION_CHARGE];
}

void cycle_count_roller_event_cb(lv_obj_t *cycle_count_roller, lv_event_t event)
{
  if (event == LV_EVENT_PRESSED) {
    uint8_t cycle_count = (uint8_t)(lv_roller_get_selected(cycle_count_roller) + 1);
    STOCK_PRIMARY_SETTINGS.fields.cycle_count = cycle_count;
    lv_label_set_text_fmt(stock_charge_setting_widgets->cycle_count_label, "%d", (int)cycle_count);
    stock_charge_setting_widgets->key_target = stock_charge_setting_widgets->list;
    lv_obj_set_event_cb(cycle_count_roller, NULL);
    lv_obj_del(cycle_count_roller);
    stock_charge_setting_widgets->roller_open = 0;
    stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_NONE;
  }
}

void task_mode_roller_event_cb(lv_obj_t *task_mode_roller, lv_event_t event)
{
  battery_task_settings_prefix_t *const task = &STOCK_PRIMARY_SETTINGS.fields.task;
  uint8_t chemistry = task->chemistry;

  if (event == LV_EVENT_PRESSED) {
    task->task_mode = (uint8_t)lv_roller_get_selected(task_mode_roller);
    task->remembered_task_modes[chemistry] = task->task_mode;
    select_localized_task_mode_table();
    lv_label_set_text_fmt(stock_charge_setting_widgets->task_mode_label, "%s",
                          (*stock_task_mode_label_table)[task->chemistry][task->task_mode]);
    stock_charge_setting_widgets->key_target = stock_charge_setting_widgets->list;
    lv_obj_set_event_cb(task_mode_roller, NULL);
    lv_obj_del(task_mode_roller);
    stock_charge_setting_widgets->roller_open = 0;
    refresh_charge_setting_row_opacity();
    load_condition_preset_and_update_label(1);
    clear_charge_setting_screen();
    initialize_charge_setting_screen();
  }
}

void battery_type_roller_event_cb(lv_obj_t *battery_type_roller, lv_event_t event)
{
  static const char *const *const stock_battery_type_names = (const char *const *)(uintptr_t)0x20001C18u;
  if (event == LV_EVENT_PRESSED) {
    uint8_t chemistry = (uint8_t)lv_roller_get_selected(battery_type_roller);
    STOCK_PRIMARY_SETTINGS.fields.task.chemistry = chemistry;
    lv_label_set_text_fmt(stock_charge_setting_widgets->battery_type_label, "%s", stock_battery_type_names[chemistry]);
    stock_charge_setting_widgets->key_target = stock_charge_setting_widgets->list;
    lv_obj_set_event_cb(battery_type_roller, NULL);
    lv_obj_del(battery_type_roller);
    stock_charge_setting_widgets->roller_open = 0;
    stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_NONE;
    clear_charge_setting_screen();
    initialize_charge_setting_screen();
  }
}

void discharge_current_roller_event_cb(lv_obj_t *current_roller, lv_event_t event)
{
  primary_settings_record_t *const settings = &STOCK_PRIMARY_SETTINGS;
  uint8_t chemistry = settings->fields.task.chemistry;

  if (event == LV_EVENT_PRESSED) {
    uint16_t selected_index = lv_roller_get_selected(current_roller);
    uint16_t discharge_current_ma = (uint16_t)(100 + selected_index * CHARGE_SETTING_CURRENT_ROLLER_STEP_MA);
    if (discharge_current_ma > CHARGE_SETTING_DISCHARGE_COMMIT_MAX_MA) {
      discharge_current_ma = CHARGE_SETTING_DISCHARGE_COMMIT_MAX_MA;
    }
    settings->fields.task_discharge_current_ma = discharge_current_ma;
    settings->fields.discharge_current_by_chemistry_ma[chemistry] = discharge_current_ma;
    lv_label_set_text_fmt(stock_charge_setting_widgets->discharge_current_label, "%d.%dA",
                          discharge_current_ma / 1000, discharge_current_ma % 1000 / 100);
    stock_charge_setting_widgets->key_target = stock_charge_setting_widgets->list;
    lv_obj_set_event_cb(current_roller, NULL);
    lv_obj_del(current_roller);
    stock_charge_setting_widgets->roller_open = 0;
    stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_NONE;
  }
}

void cycle_delay_roller_event_cb(lv_obj_t *delay_roller, lv_event_t event)
{
  if (event == LV_EVENT_PRESSED) {
    uint8_t cycle_delay_minutes = (uint8_t)(lv_roller_get_selected(delay_roller) + 10);
    STOCK_PRIMARY_SETTINGS.fields.cycle_delay_minutes = cycle_delay_minutes;
    lv_label_set_text_fmt(stock_charge_setting_widgets->cycle_delay_label, "%d %s",
                          (int)cycle_delay_minutes,
                          localized_minute_unit(STOCK_SECONDARY_SETTINGS.fields.language_index));
    stock_charge_setting_widgets->key_target = stock_charge_setting_widgets->list;
    lv_obj_set_event_cb(delay_roller, NULL);
    lv_obj_del(delay_roller);
    stock_charge_setting_widgets->roller_open = 0;
    stock_charge_setting_widgets->editor_id = CHARGE_SETTING_EDITOR_NONE;
  }
}

/* 0x08029D8C - Dispatch keypad actions for the System Info screen. */
void handle_system_info_input(void)

{
  if (((active_screen_id == B6NEO_SCREEN_SYSTEM_INFO) && (keypad_action != B6NEO_KEY_NONE)) &&
     ((keypad_action == B6NEO_KEY_PC15_TAP || (keypad_action == B6NEO_KEY_PC15_HOLD)))) {
    pop_screen_and_request_transition();
    active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
  }
  return;
}

void output_validation_fault_event_cb(lv_obj_t *message_box, lv_event_t event)
{
  if (event != LV_EVENT_PRESSED) {
    return;
  }

  if (message_box == stock_dc_power_widgets->output_validation_dialog) {
    lv_mbox_start_auto_close(message_box, 0);
    close_dc_power_editor(message_box);
    if (stock_charger_control->fault_code != CHARGER_FAULT_NONE) {
      stock_charger_control->fault_code = CHARGER_FAULT_NONE;
    }
  }
}

/* 0x0801B7E0 - Forward selection to its row, open an editor, or leave the menu. */
void task_parameters_menu_event_cb(lv_obj_t *widget, lv_event_t event)
{
  task_parameters_menu_t *const menu = stock_task_parameters_menu;
  if (event >= LV_EVENT_DELETE) {
    return;
  }
  if (widget == menu->list) {
    lv_event_send(lv_list_get_btn_selected(menu->list), LV_EVENT_REFRESH, NULL);
    return;
  }
  for (task_parameters_row_t row = TASK_PARAMETERS_ROW_SAFETY_TIMER; row < TASK_PARAMETERS_ROW_BACK; ++row) {
    if (widget == stock_task_parameters_rows[row]) {
      open_task_parameters_roller(row);
      menu->editor_id = (uint8_t)row + 1;
      return;
    }
  }
  if (widget == stock_task_parameters_rows[TASK_PARAMETERS_ROW_BACK] && event == LV_EVENT_REFRESH) {
    pop_screen_and_request_transition();
    active_screen_id = B6NEO_SCREEN_SYSTEM_SETTING;
    STOCK_SETTINGS_SAVE_PENDING = 1;
  }
}

/* 0x080221C0 - A zero-minute choice disables the Safety Timer. */
void safety_timer_roller_event_cb(lv_obj_t *roller, lv_event_t event)
{
  if (event == LV_EVENT_PRESSED) {
    const uint16_t minutes = lv_roller_get_selected(roller);
    STOCK_SECONDARY_SETTINGS.fields.safety_timer_minutes = minutes;
    STOCK_SECONDARY_SETTINGS.fields.safety_timer_enabled = minutes != 0;
    close_task_parameter_roller(roller, TASK_PARAMETERS_ROW_SAFETY_TIMER);
  }
}

/* 0x080222A0 - Capacity choices are in 100 mAh steps, with zero meaning off. */
void capacity_limit_roller_event_cb(lv_obj_t *roller, lv_event_t event)
{
  if (event == LV_EVENT_PRESSED) {
    const uint16_t capacity_mah = (uint16_t)(lv_roller_get_selected(roller) * CAPACITY_ROLLER_STEP_MAH);
    STOCK_SECONDARY_SETTINGS.fields.capacity_limit_mah = capacity_mah;
    STOCK_SECONDARY_SETTINGS.fields.capacity_limit_enabled = capacity_mah != 0;
    close_task_parameter_roller(roller, TASK_PARAMETERS_ROW_CAPACITY);
  }
}

/* 0x08022440 - Trickle Charge On selects a fixed 100 mA. */
void trickle_charge_roller_event_cb(lv_obj_t *roller, lv_event_t event)
{
  if (event == LV_EVENT_PRESSED) {
    STOCK_SECONDARY_SETTINGS.fields.trickle_charge_current_ma = lv_roller_get_selected(roller) ? 100 : 0;
    close_task_parameter_roller(roller, TASK_PARAMETERS_ROW_TRICKLE_CHARGE);
  }
}

/* 0x080225BC - Save the Holding Voltage toggle. */
void holding_voltage_roller_event_cb(lv_obj_t *roller, lv_event_t event)
{
  if (event == LV_EVENT_PRESSED) {
    STOCK_SECONDARY_SETTINGS.fields.holding_voltage_enabled = lv_roller_get_selected(roller) != 0;
    close_task_parameter_roller(roller, TASK_PARAMETERS_ROW_HOLDING_VOLTAGE);
  }
}

void refresh_task_parameter_value_label(task_parameters_row_t row)
{
  if ((unsigned)row >= TASK_PARAMETERS_ROW_BACK) {
    return;
  }
  const secondary_settings_record_t *const settings = &STOCK_SECONDARY_SETTINGS;
  const uint8_t language = preference_language_index();
  lv_obj_t *const label = stock_task_parameters_menu->value_labels[row];

  switch (row) {
  case TASK_PARAMETERS_ROW_SAFETY_TIMER:
    if (settings->fields.safety_timer_minutes && settings->fields.safety_timer_enabled) {
      lv_label_set_text_fmt(label, "%d%s", (int)settings->fields.safety_timer_minutes, localized_minute_unit(language));
    }
    else {
      lv_label_set_text(label, task_limit_disabled_labels[language]);
    }
    break;
  case TASK_PARAMETERS_ROW_CAPACITY:
    if (settings->fields.capacity_limit_mah && settings->fields.capacity_limit_enabled) {
      lv_label_set_text_fmt(label, "%dmAh ", (int)settings->fields.capacity_limit_mah);
    }
    else {
      lv_label_set_text(label, task_limit_disabled_labels[language]);
    }
    break;
  case TASK_PARAMETERS_ROW_TRICKLE_CHARGE:
    lv_label_set_text(label, on_off_labels[language][settings->fields.trickle_charge_current_ma != 0]);
    break;
  case TASK_PARAMETERS_ROW_HOLDING_VOLTAGE:
    lv_label_set_text(label, on_off_labels[language][settings->fields.holding_voltage_enabled != 0]);
    break;
  default:
    break;
  }
}

static void close_task_parameter_roller(lv_obj_t *roller, task_parameters_row_t row)
{
  refresh_task_parameter_value_label(row);
  stock_task_parameters_menu->key_target = stock_task_parameters_menu->list;
  lv_obj_set_event_cb(roller, NULL);
  lv_obj_del(roller);
  stock_task_parameters_menu->editor_id = TASK_PARAMETERS_EDITOR_NONE;
}

static uint8_t preference_language_index(void)
{
  uint8_t language = STOCK_SECONDARY_SETTINGS.fields.language_index;
  return language < sizeof(preference_level_labels) / sizeof(preference_level_labels[0]) ? language : 0;
}

static void close_preference_roller(lv_obj_t *roller)
{
  stock_preference_widgets->key_target = stock_preference_widgets->list;
  lv_obj_set_event_cb(roller, NULL);
  lv_obj_del(roller);
  stock_preference_widgets->editor_id = PREFERENCE_EDITOR_NONE;
  stock_preference_widgets->roller_open = 0;
}

static void close_dc_power_editor(lv_obj_t *editor)
{
  stock_dc_power_widgets->key_target = stock_dc_power_widgets->list;
  lv_obj_set_event_cb(editor, NULL);
  lv_obj_del(editor);
  stock_dc_power_widgets->roller_open = 0;
  stock_dc_power_widgets->editor_id = DC_POWER_EDITOR_NONE;
}

static void close_dc_input_roller(lv_obj_t *roller)
{
  stock_dc_input_widgets->key_target = stock_dc_input_widgets->list;
  lv_obj_set_event_cb(roller, NULL);
  lv_obj_del(roller);
  dc_input_editor = DC_INPUT_EDITOR_CLOSED;
}
