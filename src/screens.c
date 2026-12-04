/*
 * LVGL screens and dialogs.
 *
 * Build the screen hierarchy and populate it from charger and settings state.
 * Handle user interactions in ui_handle.c and display transfers in middle/lcd.c.
 * Run LVGL updates from the UI service context.
 */

#include "screens.h"

#include <stddef.h>
#include "ui_handle.h"

#include "b6neo_types.h"
#include "charge_mgnt.h"
#include "lv_utils.h"
#include "misc_utils.h"
#include "calibration.h"
#include "main.h"
#include "nvm_config.h"
#include "sys_upgrade.h"
#include "usb_pd.h"

/* Stock menu availability is computed from the live supply when the menu is built. */
uint8_t psa100_profile_available;               /* Stock 0x20002DBE. */
uint8_t highest_selectable_dc_input_profile;     /* Stock 0x20002DBF. */
uint8_t startup_pd_preview_active;              /* Stock 0x20002B46. */

/* Stock startup warning state at 0x20002B2A and 0x20002D84. */
uint8_t startup_warning_active = 1;
lv_obj_t *startup_warning_widget;

/* Both stop confirmation callers load this color from the stock ROM. */
const uint16_t stop_confirmation_accent_rgb565 = 0x3BCCu;
static lv_style_t *const stock_condition_value_label_style = (lv_style_t *)(uintptr_t)0x2000CCB8u;

/* Stock v2.17 routines retained for porting review. */

enum {
  SCREEN_STACK_CAPACITY = 11,
  TELEMETRY_REFRESH_PERIOD_MS = 250,
  CELL_MONITOR_REFRESH_CALLBACKS = 2,
  STARTUP_PD_PREVIEW_CALLBACKS = 12,
  BATTERY_METER_MIN_PACK_MV = 550,
  BATTERY_METER_LANGUAGE_COUNT = 6,
};

typedef struct {
  uint16_t heading_text_rgb565;
  uint16_t heading_main_rgb565;
  uint16_t heading_gradient_rgb565;
  uint16_t unavailable_row_rgb565;
  uint16_t available_row_rgb565;
} system_setting_palette_t;

/* Contiguous LVGL handle slots shared by each builder and its refresh routine. */
typedef struct {
  lv_obj_t *icon_label;
  lv_obj_t *message_label;
} main_fault_labels_t;

typedef struct {
  lv_obj_t *title_label;
  lv_obj_t *units_label;
  lv_obj_t *panel;
} cell_monitor_header_t;

typedef struct {
  lv_obj_t *title_label;
  lv_obj_t *reference_prompt_label;
  lv_obj_t *mode_label;
  lv_obj_t *panel;
} voltage_calibration_header_t;

_Static_assert(offsetof(main_fault_labels_t, message_label) == 4, "stock fault message label slot");
_Static_assert(offsetof(cell_monitor_header_t, units_label) == 4, "stock cell monitor units label slot");
_Static_assert(offsetof(cell_monitor_header_t, panel) == 8, "stock cell monitor header panel slot");
_Static_assert(offsetof(voltage_calibration_header_t, mode_label) == 8, "stock voltage calibration mode label slot");
_Static_assert(offsetof(voltage_calibration_header_t, panel) == 12, "stock voltage calibration header panel slot");

typedef void (*screen_callback_t)(void);
typedef void (*screen_event_callback_t)(uint32_t event, uint32_t value);

/* Stock entries are 0x10 bytes with one callback per word. */
typedef struct {
  screen_callback_t initialize;
  screen_callback_t update;
  screen_callback_t cleanup;
  screen_event_callback_t event;
} screen_registration_t;

/* Stock 0x2000C3D8 combines this state with a fixed table of methods.
 * Calls use named functions in the port. */
typedef struct {
  b6neo_screen_id_t active_id;
  b6neo_screen_id_t previous_id;
  b6neo_screen_id_t latest_requested_id;
  b6neo_screen_id_t requested_id;
  b6neo_screen_id_t serviced_id;
  screen_registration_t *registrations;
  b6neo_screen_id_t *stack;
  uint8_t stack_capacity;               /* Stock +0x38 */
  uint8_t stack_top;                    /* Stock +0x39 */
  uint8_t registration_count;           /* Stock +0x3A */
  uint8_t transition_busy;
} screen_manager_t;

/* Stock 0x40-byte entries hold a root pointer followed by its style. */
typedef struct {
  lv_obj_t *root;
  lv_style_t style;
} screen_container_t;

/* Battery Meter widget handles used during construction, refresh and cleanup. */
typedef struct {
  lv_obj_t *measurement_panel; /* Stock 0x20002CFC */
  lv_obj_t *total_label;       /* Stock 0x20002D00 */
  lv_obj_t *title_label;       /* Stock 0x20002D04 */
  lv_obj_t *units_label;       /* Stock 0x20002D08 */
  lv_obj_t *header;            /* Stock 0x20002D0C */
  lv_obj_t *test_status_label; /* Stock 0x20002D10 */
  lv_task_t *refresh_task;     /* Stock 0x20002D14 */
  lv_obj_t *cell_labels[B6NEO_MAX_BALANCE_CELLS]; /* Stock 0x2000D610 */
} battery_meter_widgets_t;

/* Dashboard label slots at stock 0x2000C748. */
typedef struct {
  lv_obj_t *voltage_current_panel;
  lv_obj_t *current_label;
  lv_obj_t *current_unit_label;
  lv_obj_t *voltage_label;
  lv_obj_t *voltage_unit_label;
  lv_obj_t *capacity_label;
  lv_obj_t *capacity_unit_label;
  lv_obj_t *power_label;
  lv_obj_t *power_unit_label;
  lv_obj_t *elapsed_or_cycle_label;
  lv_obj_t *status_label;
  lv_obj_t *unknown_slot_11;
  lv_obj_t *energy_label;
} dashboard_readouts_t;

typedef struct {
  lv_obj_t *widget;
  lv_style_t style;
} battery_gauge_bar_t;

/* Stock 0x2000C580 interleaves handles and styles. C-owned styles follow
 * the configured lv_style_t, including its optional debug fields. */
typedef struct {
  lv_obj_t *panel;
  lv_obj_t *terminal;
  lv_obj_t *outline;
  battery_gauge_bar_t bars[4]; /* Indexed from the terminal downwards. */
  lv_style_t panel_style;
  lv_style_t terminal_style;
  lv_style_t outline_style;
  bool blink_visible;
} battery_gauge_t;

_Static_assert(offsetof(dashboard_readouts_t, status_label) == 0x28, "stock dashboard status slot");
_Static_assert(offsetof(dashboard_readouts_t, energy_label) == 0x30, "stock dashboard energy slot");

static dashboard_readouts_t *const dashboard = (dashboard_readouts_t *)(uintptr_t)0x2000C748u;
static lv_obj_t **const rest_countdown_label = (lv_obj_t **)(uintptr_t)0x20002B24u;
static uint8_t *const dashboard_charge_percent = (uint8_t *)(uintptr_t)0x20002B21u;
static const uint32_t *const dashboard_power_adjustment_uw = (const uint32_t *)(uintptr_t)0x20000038u;
static uint32_t *const dashboard_power_w = (uint32_t *)(uintptr_t)0x2000003Cu;
static const float *const dashboard_energy_wh = (const float *)(uintptr_t)0x20000034u;
static const uint16_t *const charge_pack_voltage_ceiling_mv = (const uint16_t *)(uintptr_t)0x2000001Eu;
static uint8_t *const dashboard_dc_view_latched = (uint8_t *)(uintptr_t)0x20002B20u;
static const uint8_t *const dc_power_cv_selected = (const uint8_t *)(uintptr_t)0x2000012Eu;
static lv_obj_t **const dc_power_regulation_badge = (lv_obj_t **)(uintptr_t)0x20002B14u;
static lv_style_t *const dc_power_regulation_badge_style = (lv_style_t *)(uintptr_t)0x2000C544u;
static lv_obj_t **const dashboard_title_label = (lv_obj_t **)(uintptr_t)0x20002B10u;
static const char *const *const dashboard_dc_power_titles = (const char *const *)(uintptr_t)0x20001F7Cu;
static const char *const *const dashboard_dc_power_setpoint_captions = (const char *const *)(uintptr_t)0x20001FC4u;
static battery_gauge_t battery_gauge;

/* Calibration has six cell labels and one pack label. The two footer controls
 * are separate widgets and are shared by both calibration layouts. */
enum { VOLTAGE_CALIBRATION_PACK_INDEX = B6NEO_MAX_BALANCE_CELLS };
static lv_obj_t *voltage_reference_labels[B6NEO_MAX_BALANCE_CELLS + 1];
static lv_style_t voltage_reference_styles[B6NEO_MAX_BALANCE_CELLS + 1];
static lv_obj_t *voltage_calibration_play_label;
static lv_obj_t *voltage_calibration_back_label;
static lv_style_t voltage_calibration_play_style;
static lv_style_t voltage_calibration_back_style;

/* Stock Stop dialog storage starts at 0x2000DF74. */
typedef struct {
  lv_obj_t *root;
  lv_obj_t *question_label;
  lv_obj_t *ok_label;
  lv_obj_t *press_label;
  lv_obj_t *key_icon_label;
  lv_obj_t *back_label;
  lv_style_t panel_style;
  lv_style_t question_style;
  lv_style_t ok_style;
  lv_style_t key_icon_style;
} stop_confirmation_dialog_t;

typedef struct {
  uint8_t styles[4][0x3C]; /* Stock LVGL style stride. */
  lv_obj_t *message_box;
  lv_obj_t *button_matrix;
} confirmation_mbox_slots_t;

_Static_assert(offsetof(confirmation_mbox_slots_t, message_box) == 0xF0, "stock confirmation message box");
_Static_assert(offsetof(confirmation_mbox_slots_t, button_matrix) == 0xF4, "stock confirmation button matrix");

static stop_confirmation_dialog_t stop_confirmation_dialog;
static const lv_style_t *const stop_confirmation_question_template = (const lv_style_t *)(uintptr_t)0x20003FD0u;
static const lv_style_t *const stop_confirmation_key_template = (const lv_style_t *)(uintptr_t)0x20004084u;
static const lv_font_t *const stop_confirmation_ok_font = (const lv_font_t *)(uintptr_t)0x20001B24u;
static const lv_font_t *const stop_confirmation_key_font = (const lv_font_t *)(uintptr_t)0x20001BA8u;
static main_fault_labels_t *const main_fault_labels = (main_fault_labels_t *)(uintptr_t)0x20002D8Cu;
static const lv_font_t *const warning_icon_font = (const lv_font_t *)(uintptr_t)0x20001B50u;
static lv_style_t *const main_fault_panel_style = (lv_style_t *)(uintptr_t)0x2000DEA8u;
static lv_style_t *const main_fault_icon_style = (lv_style_t *)(uintptr_t)0x2000DEE4u;
static lv_style_t *const main_fault_text_style = (lv_style_t *)(uintptr_t)0x2000DF20u;
static lv_style_t *const charge_start_fault_box_style = (lv_style_t *)(uintptr_t)0x2000D1DCu;
static lv_style_t *const output_validation_fault_box_style = (lv_style_t *)(uintptr_t)0x2000D5D4u;
static lv_style_t *const startup_warning_title_style = (lv_style_t *)(uintptr_t)0x2000E170u;
static lv_style_t *const startup_warning_message_style = (lv_style_t *)(uintptr_t)0x2000E1ACu;
static lv_style_t *const startup_warning_hint_style = (lv_style_t *)(uintptr_t)0x2000E1E8u;
static const char *const *const stop_question_by_language = (const char *const *)(uintptr_t)0x20002970u;
static const char *const *const press_caption_by_language = (const char *const *)(uintptr_t)0x20002988u;

static lv_style_t charge_setting_highlight_styles[CHARGE_SETTING_ROW_BACK + 1];
static lv_obj_t **const charge_setting_highlights = (lv_obj_t **)(uintptr_t)0x2000D084u;
static uint8_t *const charge_setting_row_visible = (uint8_t *)(uintptr_t)0x2000CDE4u;

static lv_obj_t **const stock_charge_setting_rollers = (lv_obj_t **)(uintptr_t)0x2000CBA4u;

static lv_obj_t **const stock_preference_rollers = (lv_obj_t **)(uintptr_t)0x2000D3D0u;
static lv_obj_t **const stock_task_parameter_rollers = (lv_obj_t **)(uintptr_t)0x2000D330u;


/* Menus read these stock localization tables and style slots. */
static const char *const *const dc_power_voltage_row_titles = (const char *const *)(uintptr_t)0x20002760u;
static const char *const *const current_row_titles = (const char *const *)(uintptr_t)0x2000227Cu;
static const char *const *const back_row_titles = (const char *const *)(uintptr_t)0x200029A0u;
static const char *const *const language_row_titles = (const char *const *)(uintptr_t)0x200025C8u;
static const char *const *const backlight_row_titles = (const char *const *)(uintptr_t)0x20002610u;
static const char *const *const buzzer_row_titles = (const char *const *)(uintptr_t)0x20002628u;
static const char *const *const completion_signal_row_titles = (const char *const *)(uintptr_t)0x20002640u;
static const char *const *const startup_warning_row_titles = (const char *const *)(uintptr_t)0x20002670u;
static const char *const *const language_names = (const char *const *)(uintptr_t)0x20002538u;
static const char *const *const lithium_task_picker_text = (const char *const *)(uintptr_t)0x20002354u;
static const char *const *const nickel_task_picker_text = (const char *const *)(uintptr_t)0x20002384u;
static const char *const *const lead_acid_task_picker_text = (const char *const *)(uintptr_t)0x2000239Cu;
static const char *const *const on_off_picker_text = (const char *const *)(uintptr_t)0x20002850u;
static const char *const *const backlight_picker_text = (const char *const *)(uintptr_t)0x20002580u;
static const char *const *const buzzer_picker_text = (const char *const *)(uintptr_t)0x200028F8u;
static const char *const *const completion_signal_picker_text = (const char *const *)(uintptr_t)0x20002598u;
static const char *const *const start_row_titles = (const char *const *)(uintptr_t)0x2000230Cu;
static const char *const *const battery_type_row_titles = (const char *const *)(uintptr_t)0x2000221Cu;
static const char *const *const cell_count_row_titles = (const char *const *)(uintptr_t)0x20002234u;
static const char *const *const task_mode_row_titles = (const char *const *)(uintptr_t)0x2000224Cu;
static const char *const *const condition_row_titles = (const char *const *)(uintptr_t)0x20002264u;
static const char *const *const charge_current_row_titles = (const char *const *)(uintptr_t)0x20002294u;
static const char *const *const discharge_current_row_titles = (const char *const *)(uintptr_t)0x200022ACu;
static const char *const *const cycle_count_row_titles = (const char *const *)(uintptr_t)0x200022C4u;
static const char *const *const cycle_delay_row_titles = (const char *const *)(uintptr_t)0x200022DCu;
static const char *const *const temperature_cutoff_row_titles = (const char *const *)(uintptr_t)0x200022F4u;
static const char *const *const dc_input_profile_row_titles = (const char *const *)(uintptr_t)0x20002A90u;
static const char *const *const dc_input_power_limit_row_titles = (const char *const *)(uintptr_t)0x20002AA8u;
static const char *const *const dc_input_cutoff_row_titles = (const char *const *)(uintptr_t)0x20002AC0u;
static const char *const *const dc_input_back_row_titles = (const char *const *)(uintptr_t)0x20002AD8u;
static const char *const *const stock_charge_current_picker_text = (const char *const *)(uintptr_t)0x20002BD0u;
static const char *const *const stock_discharge_current_picker_text = (const char *const *)(uintptr_t)0x20002BCCu;
static const char *const *const stock_cycle_delay_picker_text = (const char *const *)(uintptr_t)0x20002BC8u;
static const char *const *const stock_temperature_cutoff_picker_text = (const char *const *)(uintptr_t)0x20002C28u;
static const char *const *const stock_safety_timer_picker_text = (const char *const *)(uintptr_t)0x20002C70u;
static const char *const *const stock_capacity_limit_picker_text = (const char *const *)(uintptr_t)0x20002C74u;
static const char *const *const stock_language_picker_text = (const char *const *)(uintptr_t)0x20002534u;
static const char *const *const stock_dc_voltage_picker_text = (const char *const *)(uintptr_t)0x20002CE4u;
static const char *const *const stock_dc_current_picker_text = (const char *const *)(uintptr_t)0x20002CE8u;
static const char *const *const stock_lithium_storage_picker_options = (const char *const *)(uintptr_t)0x20002C18u;
static const char *const *const stock_lead_acid_charge_picker_options = (const char *const *)(uintptr_t)0x20002BF0u;
static const char *const *const stock_condition_discharge_picker_options = (const char *const *)(uintptr_t)0x20002BFCu;
static const char *const *const stock_condition_charge_picker_options = (const char *const *)(uintptr_t)0x20002BD4u;
/* Stock 0x0805855C holds five RGB565 values, each in a 32-bit word.
 * The separate palette at 0x08058554 uses the same final two colors. */
static const system_setting_palette_t system_setting_palette = {
  .heading_text_rgb565 = 0xFFFFu,
  .heading_main_rgb565 = 0x1187u,
  .heading_gradient_rgb565 = 0x1187u,
  .unavailable_row_rgb565 = 0xC618u,
  .available_row_rgb565 = 0x3BCCu,
};
static lv_style_t system_setting_heading_style;
static lv_style_t system_setting_heading_label_style;
static lv_obj_t *system_setting_chevrons[SYSTEM_SETTING_ROW_BACK];

static const char *const *const system_setting_titles = (const char *const *)(uintptr_t)0x200023B4u;
static const char *const *const system_setting_row_titles[SYSTEM_SETTING_ROW_COUNT] = {
  [SYSTEM_SETTING_ROW_DC_INPUT_SOURCE] = (const char *const *)(uintptr_t)0x20002AF0u,
  [SYSTEM_SETTING_ROW_TASK_PARAMETERS] = (const char *const *)(uintptr_t)0x200023CCu,
  [SYSTEM_SETTING_ROW_PREFERENCE] = (const char *const *)(uintptr_t)0x200023E4u,
  [SYSTEM_SETTING_ROW_DC_POWER] = (const char *const *)(uintptr_t)0x200023FCu,
  [SYSTEM_SETTING_ROW_BATTERY_METER] = (const char *const *)(uintptr_t)0x20002414u,
  [SYSTEM_SETTING_ROW_FACTORY_SETTINGS] = (const char *const *)(uintptr_t)0x20002444u,
  [SYSTEM_SETTING_ROW_SYSTEM_INFO] = (const char *const *)(uintptr_t)0x2000245Cu,
  [SYSTEM_SETTING_ROW_SYSTEM_UPGRADE] = (const char *const *)(uintptr_t)0x20002474u,
  [SYSTEM_SETTING_ROW_REGULATORY] = (const char *const *)(uintptr_t)0x2000248Cu,
  [SYSTEM_SETTING_ROW_BACK] = (const char *const *)(uintptr_t)0x200029A0u,
};

static lv_style_t *const stock_preference_value_style = (lv_style_t *)(uintptr_t)0x2000D420u;
static lv_style_t *const stock_dc_power_value_style = (lv_style_t *)(uintptr_t)0x2000D598u;
static uint16_t *const stock_dc_power_last_input_limit_w = (uint16_t *)(uintptr_t)0x20002CECu;
static lv_style_t *const stock_dc_input_unavailable_profile_style = (lv_style_t *)(uintptr_t)0x2000E518u;
static lv_style_t *const stock_dc_input_value_style = (lv_style_t *)(uintptr_t)0x2000E350u;
static lv_style_t *const stock_menu_roller_background = (lv_style_t *)(uintptr_t)0x2000D498u;
static lv_style_t *const stock_menu_roller_selected = (lv_style_t *)(uintptr_t)0x2000D4D4u;
static lv_style_t *const dc_input_profile_popup_style = (lv_style_t *)(uintptr_t)0x2000E4DCu;

static screen_manager_t screen_manager;
static screen_container_t screen_containers[B6NEO_SCREEN_COUNT]; /* Stock 0x2000BFD8 */

/* Keypad dispatch uses the selected destination immediately. Stock initial ID at 0x20002B08 is zero. */
b6neo_screen_id_t active_screen_id = B6NEO_SCREEN_NONE;

/* The DC Input Source popup owns a separate style block at 0x2000E3EC. */
static menu_list_styles_t dc_input_source_popup_list_styles;

/* These stock root slots start at zero and are assigned at registration. */
lv_obj_t *main_charger_screen_root; /* 0x20002B0C */
static lv_obj_t *calibrate_screen_root; /* 0x20002B48 */
lv_obj_t *cell_monitor_screen_root; /* 0x20002B68 */
lv_obj_t *charge_setting_screen_root; /* 0x20002B8C */
static lv_obj_t *system_setting_screen_root; /* 0x20002C38 */
static lv_obj_t *task_parameters_screen_root; /* 0x20002C50 */
static lv_obj_t *system_settings_screen_root; /* 0x20002C88 */
lv_obj_t *dc_power_screen_root; /* 0x20002CB0 */
lv_obj_t *battery_meter_screen_root; /* 0x20002CF8 */
static lv_obj_t *system_info_screen_root; /* 0x20002D24 */
static lv_obj_t *factory_settings_screen_root; /* 0x20002D28 */
static lv_obj_t *system_upgrade_screen_root; /* 0x20002D3C */
static lv_obj_t *voltage_calibration_screen_root; /* 0x20002D4C */
static lv_obj_t *regulatory_screen_root; /* 0x20002D9C */
static lv_obj_t *dc_input_source_screen_root; /* 0x20002DA0 */

/* Stock ROM cell-number glyphs, in balance-lead order. */
static const char *const cell_number_glyphs[B6NEO_MAX_BALANCE_CELLS] = {
  "", "", "", "", "", "",
};

/* Stock minute labels from the initialized table at 0x2000251C. */
static const char *const minute_unit_by_language[] = {
  "Minute ", "分钟 ", "分   ", "Minute ", "Minute ", "Минута",
};

/* Localized tables at stock RW addresses 0x20002790 and 0x200027A8. */
static const char *const battery_meter_titles[BATTERY_METER_LANGUAGE_COUNT] = {
  ">Battery Meter",
  ">电池测量 ",
  ">セルデンアツ ",
  ">Akku-Meter",
  ">Mesures",
  ">Измер.аккум",
};
static const char *const battery_meter_test_messages[BATTERY_METER_LANGUAGE_COUNT][BATTERY_METER_TEST_STATUS_COUNT] = {
  {"Wait ", "Checking", "End"},
  {"等待 ", "检查中 ", "检查结束 "},
  {"等待 ", "チェック ", "エンド "},
  {"Wait", "Prüfung", "Ende"},
  {"Wait", "Contrôle", "Fin"},
  {"Wait ", "Проверка... ", "Завершение "},
};

/* Stock style templates and the font shared with the other screens. */
static const lv_style_t *const telemetry_panel_template = (const lv_style_t *)(uintptr_t)0x200040C0;
static const lv_style_t *const telemetry_title_template = (const lv_style_t *)(uintptr_t)0x20004084;
static const lv_font_t *const telemetry_font = (const lv_font_t *)(uintptr_t)0x20001AF8;
static lv_style_t battery_meter_panel_style; /* Stock 0x2000D628 */
static lv_style_t battery_meter_title_style; /* Stock 0x2000D6A0 */
static lv_style_t *const stock_battery_meter_alternate_panel_style = (lv_style_t *)(uintptr_t)0x2000D664;
static battery_meter_widgets_t battery_meter_widgets;

static cell_monitor_header_t *const cell_monitor_header = (cell_monitor_header_t *)(uintptr_t)0x20002B70u;
static voltage_calibration_header_t *const voltage_calibration_header = (voltage_calibration_header_t *)(uintptr_t)0x20002D50u;
static lv_obj_t **const cell_monitor_input_captions = (lv_obj_t **)(uintptr_t)0x2000CAACu;
static lv_obj_t **const cell_monitor_input_values = (lv_obj_t **)(uintptr_t)0x2000CAB8u;
static lv_obj_t **const cell_monitor_charge_cycle_labels = (lv_obj_t **)(uintptr_t)0x2000CA84u;
static lv_obj_t **const cell_monitor_discharge_cycle_labels = (lv_obj_t **)(uintptr_t)0x2000CA98u;
static lv_task_t **const voltage_calibration_refresh_timer = (lv_task_t **)(uintptr_t)0x20002D6Cu;
static lv_task_t **const dashboard_refresh_timer = (lv_task_t **)(uintptr_t)0x20002B18u;
static lv_obj_t **const dashboard_content_panel = (lv_obj_t **)(uintptr_t)0x20002B1Cu;

static lv_obj_t *cell_monitor_cell_labels[B6NEO_MAX_BALANCE_CELLS]; /* Stock 0x2000CA68 */
static lv_obj_t *cell_monitor_total_label; /* Stock 0x20002B6C */
static lv_task_t *cell_monitor_update_task; /* Stock 0x20002B7C */
static uint8_t cell_monitor_cycle_layout; /* Stock 0x20000103 */
static uint8_t dashboard_refresh_count; /* Stock 0x20002B47. */
static uint8_t cell_monitor_refresh_count; /* Stock 0x20002B83 */

uint8_t cell_monitor_page; /* Stock 0x20002B81 */
uint8_t battery_meter_start_pending; /* Stock 0x20002D20 */
uint8_t battery_meter_resistance_view; /* Stock 0x20002D22 */
uint8_t battery_meter_test_status; /* Stock 0x20000208 */

static void create_screen_containers(void);
static void register_application_screens(void);
static void initialize_screen_manager(void);
static lv_obj_t *get_screen_container_by_id(b6neo_screen_id_t screen_id);
static void allocate_screen_manager_tables(int registration_count, int stack_capacity);
static void clear_screen_manager_stack(void);
static void request_screen_transition(b6neo_screen_id_t screen_id);
static bool clear_screen_registration(b6neo_screen_id_t screen_id);
static bool register_screen_callbacks(b6neo_screen_id_t screen_id, screen_callback_t initialize,
                                      screen_callback_t update, screen_callback_t cleanup,
                                      screen_event_callback_t event);
static void ignore_screen_event(uint32_t event, uint32_t value);
static void register_main_charger_screen(b6neo_screen_id_t screen_id);
static void initialize_calibrate_screen(void);
static void clear_calibrate_screen(void);
static void register_calibrate_screen(b6neo_screen_id_t screen_id);
static void initialize_cell_monitor_screen(void);
static void clear_cell_monitor_screen(void);
static void stop_confirmation_event_cb(lv_obj_t *widget, lv_event_t event);
static void register_cell_monitor_screen(b6neo_screen_id_t screen_id);
static void register_charge_setting_screen(b6neo_screen_id_t screen_id);
static void initialize_system_setting_screen(void);
static void clear_system_settings_menu_screen(void);
static void register_system_setting_screen(b6neo_screen_id_t screen_id);
static void initialize_task_parameters_screen(void);
static void clear_task_parameters_screen(void);
static void register_task_parameters_screen(b6neo_screen_id_t screen_id);
static void register_system_settings_screen(b6neo_screen_id_t screen_id);
static void initialize_dc_power_screen(void);
static void clear_dc_power_screen(void);
static void build_dc_input_source_menu(lv_obj_t *menu_panel);
static void update_calibdiag_screen(lv_obj_t *diagnostic_panel);
static void register_dc_power_screen(b6neo_screen_id_t screen_id);
static void initialize_battery_meter_screen(void);
static void clear_battery_meter_screen(void);
static void register_battery_meter_screen(b6neo_screen_id_t screen_id);
static void initialize_system_info_screen(void);
static void clear_system_info_screen(void);
static void register_system_info_screen(b6neo_screen_id_t screen_id);
static void initialize_factory_settings_screen(void);
static void clear_factory_settings_screen(void);
static void register_factory_settings_screen(b6neo_screen_id_t screen_id);
static void initialize_system_upgrade_screen(void);
static void clear_system_upgrade_screen(void);
static void register_system_upgrade_screen(b6neo_screen_id_t screen_id);
static void initialize_voltage_calibration_screen(void);
static void clear_voltage_calibration_screen(void);
static void register_voltage_calibration_screen(b6neo_screen_id_t screen_id);
static void initialize_regulatory_screen(void);
static void clear_regulatory_screen(void);
static void register_regulatory_screen(b6neo_screen_id_t screen_id);
static void register_dc_input_source_screen(b6neo_screen_id_t screen_id);
static void build_cell_monitor_screen(lv_obj_t *screen);
static void build_voltage_calibration_reference_readouts(lv_obj_t *panel, lv_obj_t *label_template);
static void update_cellmonitor_screen(lv_obj_t *panel, lv_obj_t *label_template);
static void refresh_cell_voltage_or_ir_values(uint16_t displayed_pack_mv);
static void build_battery_meter_screen(lv_obj_t *screen);
static void refresh_battery_meter_screen(void);
static void refresh_battery_meter_readouts(void);
static void build_battery_meter_cell_readouts(lv_obj_t *label_template);
static void build_cell_voltage_grid(lv_obj_t *panel, lv_obj_t *label_template, lv_obj_t **labels);
static void set_cell_voltage_label(lv_obj_t *label, unsigned int cell_index, uint16_t millivolts);
static void refresh_battery_meter_units(void);
static void refresh_dashboard_battery_gauge(uint8_t charge_percent, charger_output_mode_t output_mode);
static void refresh_main_charger_readouts(void);
static void refresh_cell_monitor_measurements_or_input_view(void);
static charger_output_mode_t get_dashboard_output_direction(void);
static void refresh_battery_charge_dashboard(uint32_t elapsed_seconds, uint16_t display_current_ma, uint16_t display_voltage_mv);
static void refresh_dc_power_dashboard(void);
static void get_dashboard_pack_voltage(uint16_t *pack_voltage_mv);
static void refresh_dashboard_battery_values(uint8_t *charge_percent, uint16_t *pack_voltage_mv);
static void set_dashboard_battery_gauge_colors(uint16_t rgb565);
static void set_battery_gauge_bar_opacity(unsigned bar, lv_opa_t opacity);
static void create_charge_setting_row_highlight(lv_obj_t *parent, charge_setting_row_t row);

void initialize_and_register_screens(void)

{
  create_screen_containers();
  register_application_screens();
  return;
}

static void initialize_screen_manager(void)
{
  allocate_screen_manager_tables(B6NEO_SCREEN_COUNT, SCREEN_STACK_CAPACITY);
}

void refresh_charge_setting_menu_highlight(void)
{
  lv_obj_t *charge_list = stock_charge_setting_widgets->list;
  lv_obj_t *selected_row = lv_list_get_btn_selected(charge_list);
  uint16_t highlight_color;

  if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == 0) {
    highlight_color = 0x3BCCu;
    if (stock_charge_setting_rows[CHARGE_SETTING_ROW_START] == selected_row) {
      highlight_color = 0x0400u;
    }
  }
  else {
    highlight_color = 0xC618u;
    if (stock_charge_setting_rows[CHARGE_SETTING_ROW_CHARGE_CURRENT] == selected_row ||
        stock_charge_setting_rows[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] == selected_row ||
        stock_charge_setting_rows[CHARGE_SETTING_ROW_BACK] == selected_row) {
      highlight_color = 0x3BCCu;
    }
  }

  lv_style_t *pressed_style = &shared_menu_list_styles.pressed_row;
  pressed_style->body.main_color.full = highlight_color;
  pressed_style->body.grad_color = pressed_style->body.main_color;
  lv_list_set_style(charge_list, LV_LIST_STYLE_BTN_PR, pressed_style);
}

/* 0x0803FD7C - Adjust the selected-row background in the Preference list. */
void refresh_preference_menu_highlight(void)
{
  lv_obj_t *preference_list = stock_preference_widgets->list;
  lv_list_get_btn_selected(preference_list);
  if (stock_charger_runtime->output_mode != 0) {
    lv_style_t *pressed_style = &shared_menu_list_styles.pressed_row;
    pressed_style->body.main_color.full = 0x1B33u;
    pressed_style->body.grad_color = pressed_style->body.main_color;
    lv_list_set_style(preference_list, LV_LIST_STYLE_BTN_PR, pressed_style);
  }
}

/* 0x0802C030 - Draw the battery gauge from a five-point outline, a terminal and four fill bars.
 * The battery icon is visible on the dashboard illustrated on manual p. 13. */
static void build_main_battery_icon(lv_obj_t *parent, uint16_t background_rgb565)
{
  static const lv_point_t outline_points[] = {
    {40, 10}, {70, 10}, {70, 55}, {40, 55}, {40, 10},
  }; /* Stock 0x080580AE. */
  battery_gauge_t *gauge = &battery_gauge;

  lv_style_copy(&gauge->panel_style, telemetry_panel_template);
  gauge->panel_style.body.main_color.full = background_rgb565;
  gauge->panel_style.body.grad_color.full = background_rgb565;
  gauge->panel_style.body.radius = 30;
  gauge->panel = lv_obj_create(parent, NULL);
  lv_obj_set_style(gauge->panel, &gauge->panel_style);
  lv_obj_set_size(gauge->panel, 150, 60);
  lv_obj_align(gauge->panel, parent, LV_ALIGN_IN_TOP_LEFT, -30, 3);

  gauge->terminal = lv_obj_create(gauge->panel, NULL);
  gauge->outline = lv_line_create(gauge->panel, NULL);
  lv_style_copy(&gauge->terminal_style, telemetry_panel_template);
  gauge->terminal_style.body.main_color.full = 0xFFFFu;
  gauge->terminal_style.body.grad_color.full = 0xFFFFu;
  lv_obj_set_size(gauge->terminal, 16, 5);
  lv_obj_align(gauge->terminal, gauge->panel, LV_ALIGN_IN_TOP_LEFT, 48, 5);
  lv_obj_set_style(gauge->terminal, &gauge->terminal_style);
  lv_style_copy(&gauge->outline_style, telemetry_panel_template);
  gauge->outline_style.line.color.full = 0xFFFFu;
  gauge->outline_style.line.width = 2;
  gauge->outline_style.line.rounded = false;
  lv_line_set_points(gauge->outline, outline_points, 5);
  lv_obj_set_style(gauge->outline, &gauge->outline_style);

  gauge->bars[0].widget = lv_obj_create(gauge->panel, NULL);
  lv_style_copy(&gauge->bars[0].style, telemetry_panel_template);
  gauge->bars[0].style.body.main_color.full = 0xFFFFu;
  gauge->bars[0].style.body.grad_color.full = 0xFFFFu;
  gauge->bars[0].style.body.opa = LV_OPA_COVER;
  for (unsigned bar = 1; bar < 4; ++bar) {
    lv_style_copy(&gauge->bars[bar].style, &gauge->bars[0].style);
  }
  lv_obj_set_style(gauge->bars[0].widget, &gauge->bars[0].style);
  lv_obj_set_size(gauge->bars[0].widget, 24, 7);
  lv_obj_align(gauge->bars[0].widget, gauge->terminal, LV_ALIGN_OUT_BOTTOM_MID, 0, 5);
  for (unsigned bar = 1; bar < 4; ++bar) {
    gauge->bars[bar].widget = lv_obj_create(gauge->panel, gauge->bars[0].widget);
    lv_obj_align(gauge->bars[bar].widget, gauge->bars[bar - 1].widget, LV_ALIGN_OUT_BOTTOM_MID, 0, 3);
  }
}

/* 0x0802A1D0 - Build the shared fault message box for DC Power startup and Battery Meter checks. */
lv_obj_t *build_output_validation_fault_dialog(lv_obj_t *parent)

{
  lv_obj_t *message_box;
  undefined4 cutoff_mv_as_float_bits;
  charger_fault_code_t fault_code = CHARGER_FAULT_NONE;
  char fault_message[200];
  
  init_output_validation_fault_dialog_style();
  message_box = lv_mbox_create(parent,0);
  lv_mbox_set_recolor(message_box, true);
  if (stock_charger_input_status->fault_code != 0) {
    fault_code = (uint)stock_charger_input_status->fault_code;
  }
  if (fault_code == CHARGER_FAULT_NONE) {
    lv_mbox_set_text(message_box, "");
  }
  else if (fault_code < CHARGER_FAULT_MINIMUM_INPUT_VOLTAGE) {
    lv_mbox_set_text(message_box,*(undefined4 *)
                        (localized_charger_fault_table_addr_0802a2cc + STOCK_SECONDARY_SETTINGS.fields.language_index * 0x60 + (fault_code - 1) * 4));
  }
  else {
    if (fault_code == 0x17) {
      cutoff_mv_as_float_bits = uint32_to_float32(STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv);
      soft_float32_divide(cutoff_mv_as_float_bits,DAT_0802a2d4);
      float32_to_float64();
      sprintf_unbounded(fault_message,s__s_0_1fV_0802a2d8,
                   *(undefined4 *)(localized_charger_fault_table_addr_0802a2cc + STOCK_SECONDARY_SETTINGS.fields.language_index * 0x60 + 0x58));
    }
    else {
      sprintf_unbounded(fault_message,s__s_0_1fV_0802a2d8,
                   *(undefined4 *)
                    (localized_charger_fault_table_addr_0802a2cc + STOCK_SECONDARY_SETTINGS.fields.language_index * 0x60 + (fault_code - 1) * 4));
    }
    lv_mbox_set_text(message_box,fault_message);
  }
  lv_obj_set_width(message_box,0xa0);
  lv_obj_set_height(message_box,100);
  lv_obj_align(message_box,parent,0,0,0);
  lv_obj_set_event_cb(message_box,output_validation_fault_event_cb);
  lv_mbox_set_style(message_box,0,output_validation_fault_box_style);
  return message_box;
}

/* 0x08029DC8 - Build a warning for the selected cutoff setting. */
lv_obj_t *update_cutoffvoltagewarning_dialog(lv_obj_t *parent,int cutoff_setting)

{
  int style_base;
  undefined4 cutoff_mv_f32;
  undefined8 cutoff_volts_f64;
  undefined4 title_offset_y;
  lv_obj_t *cutoff_threshold_label;
  lv_obj_t *hazard_label;
  lv_obj_t *continue_prompt_label;
  lv_obj_t *ok_button;
  lv_obj_t *ok_label;
  undefined1 cutoff_text [12];
  lv_obj_t *warning_title_label;
  lv_obj_t *dialog;
  undefined4 ok_label_text_rgb565;
  undefined4 ok_button_bg_rgb565;
  undefined4 body_text_rgb565;
  undefined4 title_text_rgb565;
  undefined4 panel_border_rgb565;
  undefined4 panel_bg_rgb565;
  
  lv_style_copy(cutoff_warning_panel_style_addr_0802a064,DAT_0802a060);
  style_base = cutoff_warning_panel_style_addr_0802a064;
  panel_bg_rgb565 = *cutoff_warning_color_table_0802a068;
  *(undefined2 *)(cutoff_warning_panel_style_addr_0802a064 + 2) = (undefined2)panel_bg_rgb565;
  *(undefined2 *)(style_base + 4) = *(undefined2 *)(style_base + 2);
  *(undefined2 *)(style_base + 6) = 0;
  *(undefined2 *)(style_base + 0xc) = 2;
  style_base = cutoff_warning_panel_style_addr_0802a064;
  panel_border_rgb565 = cutoff_warning_color_table_0802a068[1];
  *(undefined2 *)(cutoff_warning_panel_style_addr_0802a064 + 10) = (undefined2)panel_border_rgb565;
  *(undefined2 *)(style_base + 0x10) = *(undefined2 *)(style_base + 10);
  *(undefined2 *)(style_base + 0x12) = 6;
  *(undefined2 *)(style_base + 0x16) = 10;
  *(undefined2 *)(style_base + 0x18) = 0xf;
  *(undefined2 *)(style_base + 0x1e) = 10;
  lv_style_copy(cutoff_warning_title_style_addr_0802a070,DAT_0802a06c);
  *(undefined4 *)(cutoff_warning_title_style_addr_0802a070 + 0x24) = DAT_0802a074;
  title_text_rgb565 = cutoff_warning_color_table_0802a068[2];
  *(undefined2 *)(cutoff_warning_title_style_addr_0802a070 + 0x20) = (undefined2)title_text_rgb565;
  lv_style_copy(cutoff_warning_body_style_addr_0802a078,DAT_0802a06c);
  *(undefined4 *)(cutoff_warning_body_style_addr_0802a078 + 0x24) = DAT_0802a07c;
  body_text_rgb565 = cutoff_warning_color_table_0802a068[3];
  *(undefined2 *)(cutoff_warning_body_style_addr_0802a078 + 0x20) = (undefined2)body_text_rgb565;
  dialog = lv_obj_create(parent,0);
  lv_obj_set_size(dialog,0x9a,100);
  lv_obj_set_style(dialog,cutoff_warning_panel_style_addr_0802a064);
  lv_obj_align(dialog,parent,0,0,0);
  warning_title_label = lv_label_create(dialog,0);
  lv_label_set_text_fmt(warning_title_label,&fmt_string_0802a088,
               *(undefined4 *)(cutoff_warning_title_table_0802a084 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
  lv_obj_set_style(warning_title_label, cutoff_warning_title_style_addr_0802a070);
  title_offset_y = 4;
  lv_obj_align(warning_title_label,dialog,2,0,4);
  /* Values through 100 display as "-%dΔmV". Larger settings display as volts. */
  if (cutoff_setting <= 100) {
    sprintf_unbounded(cutoff_text,&fmt_negative_delta_mv_0802a098,cutoff_setting);
  }
  else {
    cutoff_mv_f32 = int32_to_float32(cutoff_setting);
    soft_float32_divide(cutoff_mv_f32,millivolts_per_volt_f32_0802a08c);
    cutoff_volts_f64 = float32_to_float64();
    sprintf_unbounded(cutoff_text,s__0_2fV_0802a090,(int)cutoff_volts_f64,(int)((ulonglong)cutoff_volts_f64 >> 0x20),title_offset_y,cutoff_mv_f32
                );
  }
  /* Localized "Cutoff above %s risks" with the formatted cutoff. */
  cutoff_threshold_label = lv_label_create(dialog,0);
  lv_obj_set_size(cutoff_threshold_label,0x92,0);
  lv_label_set_align(cutoff_threshold_label,0);
  lv_obj_set_style(cutoff_threshold_label, cutoff_warning_body_style_addr_0802a078);
  lv_label_set_text_fmt(cutoff_threshold_label,*(undefined4 *)(cutoff_threshold_warning_table_0802a0a0 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4),cutoff_text);
  lv_obj_align(cutoff_threshold_label,dialog,1,4,0x16);
  /* Localized "overheating,fire,or explosion." */
  hazard_label = lv_label_create(dialog,0);
  lv_obj_set_size(hazard_label,0x92,0);
  lv_label_set_align(hazard_label,0);
  lv_obj_set_style(hazard_label, cutoff_warning_body_style_addr_0802a078);
  lv_label_set_text_fmt(hazard_label,&fmt_string_0802a088,*(undefined4 *)(cutoff_hazard_text_table_0802a0a4 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4))
  ;
  lv_obj_align(hazard_label,cutoff_threshold_label,0xc,0,0);
  /* Localized "Continue?" prompt. */
  continue_prompt_label = lv_label_create(dialog,0);
  lv_obj_set_size(continue_prompt_label,0x92,0);
  lv_label_set_align(continue_prompt_label,0);
  lv_obj_set_style(continue_prompt_label, cutoff_warning_body_style_addr_0802a078);
  lv_label_set_text_fmt(continue_prompt_label,&fmt_string_0802a088,*(undefined4 *)(cutoff_continue_prompt_table_0802a0a8 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4))
  ;
  lv_obj_align(continue_prompt_label,hazard_label,0xc,0,0);
  lv_style_copy(cutoff_ok_button_style_addr_0802a0ac,DAT_0802a060);
  style_base = cutoff_ok_button_style_addr_0802a0ac;
  ok_button_bg_rgb565 = cutoff_warning_color_table_0802a068[4];
  *(undefined2 *)(cutoff_ok_button_style_addr_0802a0ac + 2) = (undefined2)ok_button_bg_rgb565;
  *(undefined2 *)(style_base + 4) = *(undefined2 *)(style_base + 2);
  *(undefined2 *)(style_base + 6) = 2;
  lv_style_copy(cutoff_ok_label_style_addr_0802a0b0,DAT_0802a060);
  *(undefined4 *)(cutoff_ok_label_style_addr_0802a0b0 + 0x24) = DAT_0802a074;
  ok_label_text_rgb565 = cutoff_warning_color_table_0802a068[5];
  *(undefined2 *)(cutoff_ok_label_style_addr_0802a0b0 + 0x20) = (undefined2)ok_label_text_rgb565;
  ok_button = lv_btn_create(dialog,0);
  lv_obj_set_size(ok_button,0x3c,0x10);
  lv_obj_set_style(ok_button, cutoff_ok_button_style_addr_0802a0ac);
  ok_label = lv_label_create(ok_button,0);
  lv_label_set_text(ok_label,&cutoff_dialog_ok_text_0802a0b4);
  lv_obj_set_style(ok_label, cutoff_ok_label_style_addr_0802a0b0);
  lv_obj_align(ok_button,dialog,5,0,0xfffffffc);
  return dialog;
}

/* 0x0802984C - Highlight the selected reference field or control, with a different color during editing. */
void refresh_voltage_calibration_selection_styles(void)
{
  const uint8_t selected_row = voltage_calibration_editor.selected_item;
  const uint16_t selected_rgb565 = voltage_calibration_editor.editing_value ? 0x001Fu : 0xFFE0u;
  lv_style_t *style;
  lv_style_t *previous_style;
  lv_obj_t *label;
  lv_obj_t *previous_label;

  if (stock_charger_runtime->voltage_calibration_mode == VOLTAGE_CALIBRATION_CELLS) {
    if (selected_row < B6NEO_MAX_BALANCE_CELLS) {
      style = &voltage_reference_styles[selected_row];
      label = voltage_reference_labels[selected_row];
      previous_style = selected_row ? &voltage_reference_styles[selected_row - 1] : &voltage_calibration_back_style;
      previous_label = selected_row ? voltage_reference_labels[selected_row - 1] : voltage_calibration_back_label;
    }
    else if (selected_row == B6NEO_MAX_BALANCE_CELLS) {
      style = &voltage_calibration_play_style;
      label = voltage_calibration_play_label;
      previous_style = &voltage_reference_styles[B6NEO_MAX_BALANCE_CELLS - 1];
      previous_label = voltage_reference_labels[B6NEO_MAX_BALANCE_CELLS - 1];
    }
    else if (selected_row == VOLTAGE_CALIBRATION_CELLS_BACK_ROW) {
      style = &voltage_calibration_back_style;
      label = voltage_calibration_back_label;
      previous_style = &voltage_calibration_play_style;
      previous_label = voltage_calibration_play_label;
    }
    else {
      return;
    }
  }
  else if (stock_charger_runtime->voltage_calibration_mode == VOLTAGE_CALIBRATION_PACK) {
    switch (selected_row) {
    case 0:
      style = &voltage_reference_styles[VOLTAGE_CALIBRATION_PACK_INDEX];
      label = voltage_reference_labels[VOLTAGE_CALIBRATION_PACK_INDEX];
      previous_style = &voltage_calibration_back_style;
      previous_label = voltage_calibration_back_label;
      break;
    case 1:
      style = &voltage_calibration_play_style;
      label = voltage_calibration_play_label;
      previous_style = &voltage_reference_styles[VOLTAGE_CALIBRATION_PACK_INDEX];
      previous_label = voltage_reference_labels[VOLTAGE_CALIBRATION_PACK_INDEX];
      break;
    case VOLTAGE_CALIBRATION_PACK_BACK_ROW:
      style = &voltage_calibration_back_style;
      label = voltage_calibration_back_label;
      previous_style = &voltage_calibration_play_style;
      previous_label = voltage_calibration_play_label;
      break;
    default:
      return;
    }
  }
  else {
    return;
  }

  style->text.color.full = selected_rgb565;
  lv_obj_refresh_style(label);
  previous_style->text.color.full = 0xFFFFu;
  lv_obj_refresh_style(previous_label);
}

/* 0x08029750 - Refresh the USB-C contract power, voltage and current labels.
 * The current is the reported contract limit. Live current comes from a separate sense path. */
void refresh_usb_pd_contract_display(void)

{
  undefined4 input_value_f32;
  undefined8 display_value_f64;
  const usb_pd_input_status_t *status = &usb_pd_input_status;
  
  lv_label_set_text_fmt(cell_monitor_input_captions[0],&DAT_08029818,
               *(undefined4 *)(DAT_08029810 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
  lv_label_set_text_fmt(cell_monitor_input_captions[1],&DAT_08029818,
               dc_power_voltage_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  lv_label_set_text_fmt(cell_monitor_input_captions[2],&DAT_08029818,
               current_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  input_value_f32 = uint32_to_float32(usb_pd_contract_power_mw);
  soft_float32_divide(input_value_f32,milliunits_per_unit_f32_08029828);
  display_value_f64 = float32_to_float64();
  lv_label_set_text_fmt(cell_monitor_input_values[0],s__0_2fW_08029830,(int)display_value_f64,(int)((ulonglong)display_value_f64 >> 0x20));
  input_value_f32 = uint32_to_float32(status->contract_voltage_mv);
  soft_float32_divide(input_value_f32,milliunits_per_unit_f32_08029828);
  display_value_f64 = float32_to_float64();
  lv_label_set_text_fmt(cell_monitor_input_values[1],s__0_2fV_0802983c,(int)display_value_f64,(int)((ulonglong)display_value_f64 >> 0x20));
  input_value_f32 = uint32_to_float32(status->contract_current_ma);
  soft_float32_divide(input_value_f32,milliunits_per_unit_f32_08029828);
  display_value_f64 = float32_to_float64();
  lv_label_set_text_fmt(cell_monitor_input_values[2],s__0_2fA_08029844,(int)display_value_f64,(int)((ulonglong)display_value_f64 >> 0x20));
  return;
}

/* 0x0802704C - LVGL task created with a 50 ms period. Select Calibrate status or the manual Debug readout. */
static void calibration_display_refresh_task(lv_task_t *task)
{
  (void)task;
  if (*output_debug_mode_ptr_08027068 == '\0') {
    refresh_calibration_measurements(0);
  }
  else {
    update_output_debug_screen();
  }
  return;
}

/* 0x08027040 - LVGL callback registered with a period of 100 ms by build_voltage_calibration_screen. */
static void voltage_calibration_refresh_task(lv_task_t *task)
{
  (void)task;
  refresh_voltage_calibration_screen();
  return;
}

/* 0x08027020 - Refresh Battery Meter every 250 ms and service a pending measurement start. */
static void battery_meter_refresh_task(lv_task_t *task)
{
  (void)task;
  refresh_battery_meter_screen();
  if (battery_meter_start_pending == 1) {
    /* Stock passes the pending byte in r0 to request a dialog on failure. */
    try_start_battery_meter_resistance_test(1);
    battery_meter_start_pending = 0;
  }
}

/* 0x08026FB8 - LVGL task created with a 250 ms period. Refresh on every second callback, using the layout selected at screen creation. */
static void cell_monitor_refresh_task(lv_task_t *task)
{
  (void)task;
  if (++cell_monitor_refresh_count == CELL_MONITOR_REFRESH_CALLBACKS) {
    cell_monitor_refresh_count = 0;
    if (cell_monitor_cycle_layout == 0) {
      refresh_cell_monitor_measurements_or_input_view();
    }
    else {
      refresh_cell_monitor_cycle_or_input_view();
    }
  }
  /* The startup PD preview counts every callback, including skipped draws. */
  if (startup_pd_preview_active != 0 &&
      ++*startup_pd_preview_tick_count_ptr_08027018 >= STARTUP_PD_PREVIEW_CALLBACKS) {
    cell_monitor_page = CELL_MONITOR_VALUES_PRIMARY;
    startup_pd_preview_active = 0;
    return_from_cell_monitor();
  }
}

/* 0x08026EB4 - Refresh the dashboard on every second 250 ms callback and service its fault overlay. */
static void main_charger_screen_refresh_task(lv_task_t *task)
{
  (void)task;
  
  ++dashboard_refresh_count;
  if (dashboard_refresh_count == 2) {
    dashboard_refresh_count = 0;
    refresh_main_charger_readouts();
  }
  const uint32_t now_ms = HAL_GetTick();
  /* After the startup warning times out, a valid USB-C PD contract can open
   * a temporary preview of the Cell Monitor input page. */
  if ((now_ms > 4000) && (startup_warning_active == 1)) {
    lv_obj_del(startup_warning_widget);
    startup_warning_active = 0;
    /* Stock compares the saved voltage slot address here. Other readouts dereference it. */
    if (STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv < (uintptr_t)stock_charger_control->input_voltage_mv) {
      stock_charger_input_status->fault_code = CHARGER_FAULT_NONE;
    }
    if (stock_charger_input_status->fault_code == CHARGER_FAULT_NONE &&
        stock_charger_control->fault_code == CHARGER_FAULT_NONE &&
        usb_pd_source_active != 0 &&
        usb_pd_input_status.contract_voltage_mv > 4900 && usb_pd_input_status.contract_voltage_mv < 22000 &&
        usb_pd_input_status.contract_current_ma >= 1000 && usb_pd_input_status.contract_current_ma < 6000) {
      startup_pd_preview_active = 1;
      active_screen_id = B6NEO_SCREEN_CELL_MONITOR;
      push_screen_and_request_transition(active_screen_id);
    }
  }
  show_main_screen_fault_overlay_if_pending(*dashboard_content_panel);
  /* Independent input transition used for the balance-port-powered meter. */
  if (input_transition_state == INPUT_TRANSITION_REQUEST_BALANCE_MONITOR) {
    input_transition_state = INPUT_TRANSITION_ENTERING_BALANCE_MONITOR;
    active_screen_id = B6NEO_SCREEN_CELL_MONITOR;
    push_screen_and_request_transition(active_screen_id);
  }
  return;
}

/* 0x08026948 - Build the end-of-charge settings list and its value labels. */
void update_endofchg_screen(lv_obj_t *screen)

{
  task_parameters_menu_t *const menu = stock_task_parameters_menu;
  const uint8_t language = STOCK_SECONDARY_SETTINGS.fields.language_index;
  lv_obj_t *new_widget;
  
  init_shared_menu_list_styles((const lv_font_t *)(uintptr_t)DAT_08026bf0);
  new_widget = lv_list_create(screen,0);
  menu->list = new_widget;
  lv_obj_set_size(menu->list,0xa0,100);
  lv_obj_align(menu->list,screen,1,0,0);
  lv_list_set_style(menu->list,LV_LIST_STYLE_BTN_REL,&shared_menu_list_styles.released_row);
  lv_list_set_style(menu->list,LV_LIST_STYLE_BTN_PR,&shared_menu_list_styles.pressed_row);
  lv_list_set_style(menu->list,LV_LIST_STYLE_BG,&shared_menu_list_styles.background);
  lv_list_set_style(menu->list,LV_LIST_STYLE_SCRL,&shared_menu_list_styles.scrollable);
  /* Menu rows in order are "Safety Timer:", "Max.Capacity:", "Trickle Charge:",
   * "Holding Voltage:" and "Back". Titles come from the active language. */
  new_widget = lv_list_add_btn(menu->list,0,
                       ((const char *const *)(uintptr_t)safety_timer_title_table_08026c0c)[language]);
  stock_task_parameters_rows[TASK_PARAMETERS_ROW_SAFETY_TIMER] = new_widget;
  new_widget = lv_list_add_btn(menu->list,0,
                       ((const char *const *)(uintptr_t)max_capacity_title_table_08026c14)[language]);
  stock_task_parameters_rows[TASK_PARAMETERS_ROW_CAPACITY] = new_widget;
  new_widget = lv_list_add_btn(menu->list,0,
                       ((const char *const *)(uintptr_t)trickle_charge_title_table_08026c18)[language]);
  stock_task_parameters_rows[TASK_PARAMETERS_ROW_TRICKLE_CHARGE] = new_widget;
  new_widget = lv_list_add_btn(menu->list,0,
                       ((const char *const *)(uintptr_t)holding_voltage_title_table_08026c1c)[language]);
  stock_task_parameters_rows[TASK_PARAMETERS_ROW_HOLDING_VOLTAGE] = new_widget;
  new_widget = lv_list_add_btn(menu->list,&back_row_icon_08026c24,
                       ((const char *const *)(uintptr_t)back_title_table_08026c20)[language]);
  stock_task_parameters_rows[TASK_PARAMETERS_ROW_BACK] = new_widget;
  new_widget = lv_label_create(screen,0);
  /* Safety Timer shows "OFF" or a duration in minutes. Settings +0x0a enables it. */
  menu->value_labels[TASK_PARAMETERS_ROW_SAFETY_TIMER] = new_widget;
  lv_obj_set_style(menu->value_labels[TASK_PARAMETERS_ROW_SAFETY_TIMER], DAT_08026c2c);
  refresh_task_parameter_value_label(TASK_PARAMETERS_ROW_SAFETY_TIMER);
  lv_obj_align(menu->value_labels[TASK_PARAMETERS_ROW_SAFETY_TIMER],stock_task_parameters_rows[TASK_PARAMETERS_ROW_SAFETY_TIMER],8,0,0);
  lv_obj_set_auto_realign(menu->value_labels[TASK_PARAMETERS_ROW_SAFETY_TIMER],1);
  new_widget = lv_label_create(screen,menu->value_labels[TASK_PARAMETERS_ROW_SAFETY_TIMER]);
  /* Max.Capacity shows "OFF" or a limit in mAh. Settings +0x09 enables it. */
  menu->value_labels[TASK_PARAMETERS_ROW_CAPACITY] = new_widget;
  refresh_task_parameter_value_label(TASK_PARAMETERS_ROW_CAPACITY);
  lv_obj_align(menu->value_labels[TASK_PARAMETERS_ROW_CAPACITY],stock_task_parameters_rows[TASK_PARAMETERS_ROW_CAPACITY],8,0,0);
  lv_obj_set_auto_realign(menu->value_labels[TASK_PARAMETERS_ROW_CAPACITY],1);
  new_widget = lv_label_create(screen,menu->value_labels[TASK_PARAMETERS_ROW_SAFETY_TIMER]);
  /* Trickle Charge shows "OFF" or "ON" from settings +0x0b. */
  menu->value_labels[TASK_PARAMETERS_ROW_TRICKLE_CHARGE] = new_widget;
  refresh_task_parameter_value_label(TASK_PARAMETERS_ROW_TRICKLE_CHARGE);
  lv_obj_align(menu->value_labels[TASK_PARAMETERS_ROW_TRICKLE_CHARGE],stock_task_parameters_rows[TASK_PARAMETERS_ROW_TRICKLE_CHARGE],8,0,0);
  lv_obj_set_auto_realign(menu->value_labels[TASK_PARAMETERS_ROW_TRICKLE_CHARGE],1);
  new_widget = lv_label_create(screen,menu->value_labels[TASK_PARAMETERS_ROW_SAFETY_TIMER]);
  /* Holding Voltage shows "OFF" or "ON" from settings +0x0c. */
  menu->value_labels[TASK_PARAMETERS_ROW_HOLDING_VOLTAGE] = new_widget;
  refresh_task_parameter_value_label(TASK_PARAMETERS_ROW_HOLDING_VOLTAGE);
  lv_obj_align(menu->value_labels[TASK_PARAMETERS_ROW_HOLDING_VOLTAGE],stock_task_parameters_rows[TASK_PARAMETERS_ROW_HOLDING_VOLTAGE],8,0,0);
  lv_obj_set_auto_realign(menu->value_labels[TASK_PARAMETERS_ROW_HOLDING_VOLTAGE],1);
  /* Select the first row and wire the menu and all five rows to the same event handler. */
  lv_list_set_btn_selected(menu->list,stock_task_parameters_rows[TASK_PARAMETERS_ROW_SAFETY_TIMER]);
  lv_page_set_anim_time(menu->list,0);
  menu->key_target = menu->list;
  lv_obj_set_event_cb(menu->list,task_parameters_menu_event_cb);
  for (uint8_t row_index = 0; row_index < TASK_PARAMETERS_ROW_COUNT; row_index++) {
    lv_obj_set_event_cb((lv_obj_t *)(stock_task_parameters_rows[row_index]),task_parameters_menu_event_cb);
  }
  return;
}

/* 0x08026494 - Choose the selected-row background and realign the nine chevron labels. */
void refresh_system_settings_menu_highlight(void)
{
  lv_obj_t *list = stock_system_setting_widgets->list;
  lv_obj_t *selected_row = lv_list_get_btn_selected(list);
  const system_setting_row_t row = selected_row == NULL
      ? SYSTEM_SETTING_ROW_COUNT
      : (system_setting_row_t)lv_list_get_btn_index(list, selected_row);
  const bool task_active = STOCK_PRIMARY_SETTINGS.fields.task.active_mode == 1;
  bool unavailable = false;

  switch (row) {
  case SYSTEM_SETTING_ROW_DC_INPUT_SOURCE:
    unavailable = task_active || STOCK_SECONDARY_SETTINGS.fields.input_source_status == INPUT_SOURCE_USB_PD;
    break;
  case SYSTEM_SETTING_ROW_DC_POWER:
  case SYSTEM_SETTING_ROW_BATTERY_METER:
  case SYSTEM_SETTING_ROW_FACTORY_SETTINGS:
  case SYSTEM_SETTING_ROW_SYSTEM_UPGRADE:
    unavailable = task_active;
    break;
  default:
    break;
  }

  lv_style_t *pressed_style = &shared_menu_list_styles.pressed_row;
  pressed_style->body.main_color.full = unavailable ? system_setting_palette.unavailable_row_rgb565
                                                    : system_setting_palette.available_row_rgb565;
  pressed_style->body.grad_color = pressed_style->body.main_color;
  lv_list_set_style(list, LV_LIST_STYLE_BTN_PR, pressed_style);
  for (unsigned row_index = SYSTEM_SETTING_ROW_DC_INPUT_SOURCE; row_index < SYSTEM_SETTING_ROW_BACK; ++row_index) {
    lv_obj_align(system_setting_chevrons[row_index], stock_system_setting_rows[row_index],
                 LV_ALIGN_IN_RIGHT_MID, -5, 0);
  }
}

/* 0x08025F98 - Build the 160 x 100 System Setting navigation list. */
static void build_system_settings_menu(lv_obj_t *content_parent)
{
  const uint8_t language = STOCK_SECONDARY_SETTINGS.fields.language_index;
  init_shared_menu_list_styles(telemetry_font);
  lv_obj_t *list = lv_list_create(content_parent, NULL);
  stock_system_setting_widgets->list = list;
  lv_obj_set_size(list, 160, 100);
  lv_obj_align(list, content_parent, LV_ALIGN_IN_TOP_LEFT, 0, 0);
  lv_list_set_style(list, LV_LIST_STYLE_BTN_REL, &shared_menu_list_styles.released_row);
  lv_list_set_style(list, LV_LIST_STYLE_BTN_PR, &shared_menu_list_styles.pressed_row);
  lv_list_set_style(list, LV_LIST_STYLE_BG, &shared_menu_list_styles.background);
  lv_list_set_style(list, LV_LIST_STYLE_SCRL, &shared_menu_list_styles.scrollable);

  for (unsigned row = SYSTEM_SETTING_ROW_DC_INPUT_SOURCE; row < SYSTEM_SETTING_ROW_COUNT; ++row) {
    const char *icon = row == SYSTEM_SETTING_ROW_BACK ? "" : NULL;
    stock_system_setting_rows[row] = lv_list_add_btn(list, icon, system_setting_row_titles[row][language]);
  }
  lv_list_set_btn_selected(list, stock_system_setting_rows[SYSTEM_SETTING_ROW_DC_INPUT_SOURCE]);
  lv_page_set_anim_time(list, 0);
  stock_system_setting_widgets->key_target = list;
  lv_obj_set_event_cb(list, system_settings_menu_event_cb);
  for (unsigned row = SYSTEM_SETTING_ROW_DC_INPUT_SOURCE; row < SYSTEM_SETTING_ROW_COUNT; ++row) {
    lv_obj_set_event_cb(stock_system_setting_rows[row], system_settings_menu_event_cb);
  }

  lv_obj_t *chevron_template = NULL;
  for (unsigned row = SYSTEM_SETTING_ROW_DC_INPUT_SOURCE; row < SYSTEM_SETTING_ROW_BACK; ++row) {
    lv_obj_t *chevron = lv_label_create(content_parent, chevron_template);
    system_setting_chevrons[row] = chevron;
    if (chevron_template == NULL) {
      lv_obj_set_style(chevron, &system_setting_heading_label_style);
      chevron_template = chevron;
    }
    lv_label_set_text(chevron, ">");
    lv_obj_align(chevron, stock_system_setting_rows[row], LV_ALIGN_IN_RIGHT_MID, -5, 0);
    lv_obj_set_auto_realign(chevron, true);
  }
}

void build_voltage_calibration_screen(lv_obj_t *screen)

{
  lv_obj_t *header;
  lv_obj_t *panel;
  lv_obj_t *label;
  undefined2 title_rgb565;
  undefined2 panel_gradient_rgb565;
  undefined2 panel_main_rgb565;
  undefined2 header_gradient_rgb565;
  undefined2 header_main_rgb565;
  
  lv_style_copy(DAT_08025f14,DAT_08025f10);
  header_main_rgb565 = (undefined2)*DAT_08025f18;
  *(undefined2 *)(DAT_08025f14 + 2) = header_main_rgb565;
  header_gradient_rgb565 = (undefined2)DAT_08025f18[1];
  *(undefined2 *)(DAT_08025f14 + 4) = header_gradient_rgb565;
  lv_style_copy(DAT_08025f1c,DAT_08025f10);
  panel_main_rgb565 = (undefined2)DAT_08025f18[2];
  *(undefined2 *)(DAT_08025f1c + 2) = panel_main_rgb565;
  panel_gradient_rgb565 = (undefined2)DAT_08025f18[3];
  *(undefined2 *)(DAT_08025f1c + 4) = panel_gradient_rgb565;
  lv_style_copy(DAT_08025f24,DAT_08025f20);
  *(undefined4 *)(DAT_08025f24 + 0x24) = DAT_08025f28;
  title_rgb565 = (undefined2)DAT_08025f18[4];
  *(undefined2 *)(DAT_08025f24 + 0x20) = title_rgb565;
  header = lv_obj_create(screen,0);
  lv_obj_set_style(header,DAT_08025f14);
  lv_obj_set_size(header,0xa0,0x1b);
  lv_obj_align(header,screen,1,0,0);
  panel = lv_obj_create(screen,0);
  lv_obj_set_style(panel,DAT_08025f14);
  lv_obj_set_size(panel,0xa0,99);
  lv_obj_align(panel,screen,5,0,0);
  label = lv_label_create(header,0);
  voltage_calibration_header->title_label = label;
  lv_obj_set_style(voltage_calibration_header->title_label, DAT_08025f24);
  select_localized_task_mode_table();
  lv_label_set_text(voltage_calibration_header->title_label,str_calibration_08025f2f + 1);
  lv_obj_align(voltage_calibration_header->title_label,header,7,10,0);
  label = lv_label_create(header,voltage_calibration_header->title_label);
  voltage_calibration_header->mode_label = label;
  lv_label_set_text(voltage_calibration_header->mode_label,&DAT_08025f44);
  lv_obj_align(voltage_calibration_header->mode_label,header,8,0xfffffff6,0);
  voltage_calibration_header->panel = header;
  label = lv_label_create(panel,voltage_calibration_header->title_label);
  voltage_calibration_header->reference_prompt_label = label;
  lv_label_set_text(voltage_calibration_header->reference_prompt_label,s_Set_Vref__08025f4f + 1);
  lv_obj_align(voltage_calibration_header->reference_prompt_label,panel,1,10,0);
  build_voltage_calibration_reference_readouts(panel, voltage_calibration_header->title_label);
  build_voltage_calibration_footer(panel);
  lv_task_t *voltage_calibration_task = lv_task_create(voltage_calibration_refresh_task, 100, LV_TASK_PRIO_MID, NULL);
  *voltage_calibration_refresh_timer = voltage_calibration_task;
  return;
}

/* 0x08025744 - Build the localized Stop? confirmation dialog. */
void update_stop_confirm_dialog(lv_obj_t *parent, uint16_t accent_rgb565)
{
  const uint8_t language = STOCK_SECONDARY_SETTINGS.fields.language_index;
  stop_confirmation_dialog_t *const dialog = &stop_confirmation_dialog;

  lv_style_copy(&dialog->panel_style, telemetry_panel_template);
  dialog->panel_style.body.main_color.full = accent_rgb565;
  dialog->panel_style.body.grad_color.full = accent_rgb565;
  dialog->panel_style.body.opa = LV_OPA_COVER;
  dialog->panel_style.body.radius = 0;
  dialog->panel_style.body.border.color.full = 0xFFFFu;
  dialog->panel_style.body.border.part = LV_BORDER_FULL;
  dialog->panel_style.body.border.width = 2;
  dialog->panel_style.body.border.opa = LV_OPA_COVER;

  lv_style_copy(&dialog->question_style, stop_confirmation_question_template);
  dialog->question_style.body.main_color.full = 0x8410u;
  dialog->question_style.body.grad_color = main_fault_icon_style->body.main_color;
  dialog->question_style.text.font = telemetry_font;
  dialog->question_style.text.color.full = 0xFFFFu;

  lv_style_copy(&dialog->ok_style, telemetry_panel_template);
  dialog->ok_style.body.main_color.full = 0xFFFFu;
  dialog->ok_style.body.grad_color.full = 0xFFFFu;
  dialog->ok_style.body.opa = LV_OPA_COVER;
  dialog->ok_style.body.radius = 5;
  dialog->ok_style.text.font = stop_confirmation_ok_font;
  dialog->ok_style.text.color.full = accent_rgb565;

  lv_style_copy(&dialog->key_icon_style, stop_confirmation_key_template);
  dialog->key_icon_style.text.font = stop_confirmation_key_font;
  dialog->key_icon_style.text.color.full = 0xFFFFu;

  lv_obj_t *root = lv_obj_create(parent, NULL);
  dialog->question_label = lv_label_create(root, NULL);
  lv_obj_set_size(root, 140, 99);
  lv_obj_set_style(root, &dialog->panel_style);
  lv_obj_align(root, parent, LV_ALIGN_CENTER, 0, 0);
  lv_label_set_align(dialog->question_label, LV_LABEL_ALIGN_LEFT);
  lv_obj_set_style(dialog->question_label, &dialog->question_style);
  lv_label_set_text(dialog->question_label, stop_question_by_language[language]);
  lv_obj_align(dialog->question_label, root, LV_ALIGN_IN_TOP_MID, 0, 5);

  dialog->ok_label = lv_label_create(root, NULL);
  lv_label_set_long_mode(dialog->ok_label, LV_LABEL_LONG_DOT);
  lv_obj_set_size(dialog->ok_label, 60, 24);
  lv_label_set_align(dialog->ok_label, LV_LABEL_ALIGN_CENTER);
  lv_obj_set_style(dialog->ok_label, &dialog->ok_style);
  lv_label_set_text(dialog->ok_label, "OK");
  lv_label_set_body_draw(dialog->ok_label, true);
  lv_obj_align(dialog->ok_label, dialog->question_label, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);

  dialog->key_icon_label = lv_label_create(root, NULL);
  lv_obj_set_style(dialog->key_icon_label, &dialog->key_icon_style);
  lv_label_set_text(dialog->key_icon_label, "");
  lv_obj_align(dialog->key_icon_label, root, LV_ALIGN_IN_BOTTOM_MID, 0, -5);
  dialog->press_label = lv_label_create(root, dialog->question_label);
  lv_label_set_text(dialog->press_label, press_caption_by_language[language]);
  lv_obj_align(dialog->press_label, dialog->key_icon_label, LV_ALIGN_OUT_LEFT_MID, 0, 0);
  dialog->back_label = lv_label_create(root, dialog->question_label);
  lv_label_set_text(dialog->back_label, back_row_titles[language]);
  lv_obj_align(dialog->back_label, dialog->key_icon_label, LV_ALIGN_OUT_RIGHT_MID, 0, 0);

  dialog->root = root;
  lv_obj_set_event_cb(root, stop_confirmation_event_cb);
}

/* Stock screen initializer data. The flash literal addresses and initial RAM
 * bytes describe the original image. Several literals point to shared state
 * or refer to the same RAM address and will need a single owner when ported.
 *
 * The System Info title table literals at 0x08024490 and 0x080244A0 point to
 * 0x200026E8 and 0x20002700 respectively, as read from the stock image.
 * The format strings start at 0x08024494 and 0x080244A4 after the literals.
 */
//// /* Already copied to dashboard_dc_view_latched. */ /* flash 0x08023C94, 20 2b 00 20, LE 0x20002B20 -> 0x20002B20 (SRAM address candidate); initial RAM bytes 00 */
undefined1 *output_debug_mode_ptr_08023cd4; /* flash 0x08023CD4, 58 2b 00 20, LE 0x20002B58 -> 0x20002B58 (SRAM address candidate); initial RAM bytes 00 */
int DAT_08023d2c; /* flash 0x08023D2C, 58 33 00 20, LE 0x20003358 -> 0x20003358 (SRAM address candidate) */
undefined4 *ui_language_state_slot_08023ef0; /* flash 0x08023EF0, 6c 01 00 20, LE 0x2000016C -> 0x2000016C (SRAM address candidate); initial RAM bytes e4 35 00 20 */
//// /* Already copied to stock_system_setting_widgets->last_opened_row. */ /* flash 0x08023EF8, 44 2c 00 20, LE 0x20002C44 -> 0x20002C44 (SRAM address candidate); initial RAM bytes 00 */
int system_settings_row_slots_08023efc; /* flash 0x08023EFC, 18 d2 00 20, LE 0x2000D218 -> 0x2000D218 (SRAM address candidate) */
//// /* Already copied to stock_system_setting_widgets->list. */ /* flash 0x08023F00, 3c 2c 00 20, LE 0x20002C3C -> 0x20002C3C (SRAM address candidate); initial RAM bytes 00 00 00 00 */
undefined4 DAT_08024128; /* flash 0x08024128, c0 40 00 20, LE 0x200040C0 -> 0x200040C0 (SRAM address candidate) */
int DAT_0802412c; /* flash 0x0802412C, 20 d4 00 20, LE 0x2000D420 -> 0x2000D420 (SRAM address candidate) */
undefined4 DAT_08024130; /* flash 0x08024130, f8 1a 00 20, LE 0x20001AF8 -> 0x20001AF8 (SRAM address candidate) */
undefined4 *DAT_08024134; /* flash 0x08024134, 88 85 05 08, LE 0x08058588 -> 0x08058588 (in-image address candidate) */
int DAT_08024138; /* flash 0x08024138, 5c d4 00 20, LE 0x2000D45C -> 0x2000D45C (SRAM address candidate) */
int DAT_0802413c; /* flash 0x0802413C, e4 d3 00 20, LE 0x2000D3E4 -> 0x2000D3E4 (SRAM address candidate) */
undefined4 *DAT_08024140; /* flash 0x08024140, 6c 01 00 20, LE 0x2000016C -> 0x2000016C (SRAM address candidate); initial RAM bytes e4 35 00 20 */
int literal_system_settings_title_table_ptr; /* flash 0x08024144, b0 25 00 20, LE 0x200025B0 -> 0x200025B0 (SRAM address candidate); startup RAM string table, stored order: 0x0805AFE8 ">System Settings", 0x0805B398 ">系统设置", 0x08058A24 ">システムセット ", 0x08059B4C ">Systemeinst.", 0x0805AB48 ">Réglage système", 0x0805B7BC ">Сист.настройки" */
undefined4 DAT_08024254; /* flash 0x08024254, c0 40 00 20, LE 0x200040C0 -> 0x200040C0 (SRAM address candidate) */
int DAT_08024258; /* flash 0x08024258, 5c d5 00 20, LE 0x2000D55C -> 0x2000D55C (SRAM address candidate) */
undefined4 DAT_0802425c; /* flash 0x0802425C, f8 1a 00 20, LE 0x20001AF8 -> 0x20001AF8 (SRAM address candidate) */
undefined4 *DAT_08024260; /* flash 0x08024260, b8 85 05 08, LE 0x080585B8 -> 0x080585B8 (in-image address candidate) */
int DAT_08024264; /* flash 0x08024264, 98 d5 00 20, LE 0x2000D598 -> 0x2000D598 (SRAM address candidate) */
int DAT_08024268; /* flash 0x08024268, 20 d5 00 20, LE 0x2000D520 -> 0x2000D520 (SRAM address candidate) */
undefined4 *DAT_0802426c; /* flash 0x0802426C, 6c 01 00 20, LE 0x2000016C -> 0x2000016C (SRAM address candidate); initial RAM bytes e4 35 00 20 */
int literal_dc_power_title_table_ptr; /* flash 0x08024270, 78 27 00 20, LE 0x20002778 -> 0x20002778 (SRAM address candidate); startup RAM string table, stored order: 0x0805874C ">DC Power  ", 0x08058B68 ">DC电源 ", 0x08058758 ">DCパワー  ", 0x0805873C ">Gleichstrom  ", 0x08058730 ">Puiss DC  ", 0x0805B644 ">DС питание" */
undefined4 DAT_08024474; /* flash 0x08024474, c0 40 00 20, LE 0x200040C0 -> 0x200040C0 (SRAM address candidate) */
int DAT_08024478; /* flash 0x08024478, dc d6 00 20, LE 0x2000D6DC -> 0x2000D6DC (SRAM address candidate) */
undefined4 DAT_0802447c; /* flash 0x0802447C, f8 1a 00 20, LE 0x20001AF8 -> 0x20001AF8 (SRAM address candidate) */
undefined4 *DAT_08024480; /* flash 0x08024480, dc 85 05 08, LE 0x080585DC -> 0x080585DC (in-image address candidate) */
int DAT_08024484; /* flash 0x08024484, 18 d7 00 20, LE 0x2000D718 -> 0x2000D718 (SRAM address candidate) */
undefined4 *DAT_08024488; /* flash 0x08024488, 6c 01 00 20, LE 0x2000016C -> 0x2000016C (SRAM address candidate); initial RAM bytes e4 35 00 20 */
int literal_system_info_title_table_ptr; /* flash 0x0802448C, d0 26 00 20, LE 0x200026D0 -> 0x200026D0 (SRAM address candidate); startup RAM string table, stored order: 0x08059B18 ">System Info.", 0x0805B3D0 ">系统信息", 0x0805B2E8 ">システムインフォ", 0x0805AEDC ">Sys. Info", 0x0805ABA0 ">Infos système", 0x0805B934 ">Сист.инфо" */
undefined literal_hardware_version_title_table_ptr; /* flash 0x08024490, e8, LE 0xE8 */
undefined literal_firmware_version_title_table_ptr; /* flash 0x080244A0, 00, LE 0x00 */
undefined4 DAT_080244b4; /* flash 0x080244B4, 98 f0 05 08, LE 0x0805F098 -> 0x0805F098 (in-image address candidate) */
int b6neo_identity_template_ptr_080244b0; /* flash 0x080244B0, 0a 07 04 08, LE 0x0804070A -> 0x0804070A (named flash region address); b6neo_identity_template */
static const char str_s_x_02x_08024493[] = " %s: %x.%02x"; /* flash 0x08024493 */
static const char str_s_x_02d_080244a3[] = " %s: %x.%02d"; /* flash 0x080244A3 */
undefined4 DAT_08024948; /* flash 0x08024948, c0 40 00 20, LE 0x200040C0 -> 0x200040C0 (SRAM address candidate) */
int DAT_0802494c; /* flash 0x0802494C, 60 e2 00 20, LE 0x2000E260 -> 0x2000E260 (SRAM address candidate) */
undefined4 DAT_08024950; /* flash 0x08024950, f8 1a 00 20, LE 0x20001AF8 -> 0x20001AF8 (SRAM address candidate) */
undefined4 *DAT_08024954; /* flash 0x08024954, bc 86 05 08, LE 0x080586BC -> 0x080586BC (in-image address candidate) */
int DAT_08024958; /* flash 0x08024958, d8 e2 00 20, LE 0x2000E2D8 -> 0x2000E2D8 (SRAM address candidate) */
undefined4 *DAT_0802495c; /* flash 0x0802495C, 6c 01 00 20, LE 0x2000016C -> 0x2000016C (SRAM address candidate); initial RAM bytes e4 35 00 20 */
int literal_regulatory_title_table_ptr; /* flash 0x08024960, 18 27 00 20, LE 0x20002718 -> 0x20002718 (SRAM address candidate); startup RAM string table, stored order: 0x0805B128 ">Regulatory", 0x0805B158 ">认证", 0x08058CCC ">規制ラベル ", 0x0805ACE0 ">Zertifizierung", 0x0805AE84 ">Réglementation", 0x0805B26C ">Сертификация" */
int DAT_08024964; /* flash 0x08024964, 9c e2 00 20, LE 0x2000E29C -> 0x2000E29C (SRAM address candidate) */
undefined4 DAT_08024968; /* flash 0x08024968, d4 1b 00 20, LE 0x20001BD4 -> 0x20001BD4 (SRAM address candidate) */
undefined DAT_0802496c; /* flash 0x0802496C, ee, LE 0xEE */
undefined DAT_08024970; /* flash 0x08024970, ee, LE 0xEE */
undefined DAT_08024974; /* flash 0x08024974, ee, LE 0xEE */
undefined DAT_08024978; /* flash 0x08024978, ee, LE 0xEE */
//// /* Already copied to stock_dc_input_widgets->selection_seeded. */ /* flash 0x08024A90, bd 2d 00 20, LE 0x20002DBD -> 0x20002DBD (SRAM address candidate); initial RAM bytes 00 */
undefined4 DAT_08024a98; /* flash 0x08024A98, c0 40 00 20, LE 0x200040C0 -> 0x200040C0 (SRAM address candidate) */
int DAT_08024a9c; /* flash 0x08024A9C, 14 e3 00 20, LE 0x2000E314 -> 0x2000E314 (SRAM address candidate) */
undefined4 DAT_08024aa0; /* flash 0x08024AA0, f8 1a 00 20, LE 0x20001AF8 -> 0x20001AF8 (SRAM address candidate) */
undefined4 *DAT_08024aa4; /* flash 0x08024AA4, e0 86 05 08, LE 0x080586E0 -> 0x080586E0 (in-image address candidate) */
int DAT_08024aa8; /* flash 0x08024AA8, 50 e3 00 20, LE 0x2000E350 -> 0x2000E350 (SRAM address candidate) */
int DAT_08024aac; /* flash 0x08024AAC, 8c e3 00 20, LE 0x2000E38C -> 0x2000E38C (SRAM address candidate) */
undefined4 *DAT_08024ab0; /* flash 0x08024AB0, 6c 01 00 20, LE 0x2000016C -> 0x2000016C (SRAM address candidate); initial RAM bytes e4 35 00 20 */
int literal_dc_input_source_title_table_ptr; /* flash 0x08024AB4, f0 2a 00 20, LE 0x20002AF0 -> 0x20002AF0 (SRAM address candidate); startup RAM string table, stored order: 0x0805A8E8 "DC Input Source", 0x08058B54 "直流输入源 ", 0x08058FE0 "DC入力ソース ", 0x0805AB24 "DC-Quelle", 0x0805A780 "Source d’entrée CC", 0x0805B40C "Источник DC-входа" */
undefined DAT_08024ab8; /* flash 0x08024AB8, 3e, LE 0x3E */
lv_obj_t **task_parameters_screen_slot_08023ffc; /* flash 0x08023FFC -> 0x20002C50 */
int task_parameters_base_style_addr_08024000; /* flash 0x08024000 -> 0x200040C0 */
int task_parameters_title_style_addr_08024004; /* flash 0x08024004 -> 0x2000D37C */
undefined4 task_parameters_font_ptr_08024008; /* flash 0x08024008 -> 0x20001AF8 */
const uint *task_parameters_color_table_0802400c; /* flash 0x0802400C -> 0x08058570 */
int task_parameters_header_style_addr_08024010; /* flash 0x08024010 -> 0x2000D340 */
byte **task_parameters_language_slot_08024014; /* flash 0x08024014 -> 0x2000016C */
const char **task_parameters_title_table_08024018; /* flash 0x08024018 -> 0x200024A4 */
lv_obj_t **factory_settings_screen_slot_080245e8; /* flash 0x080245E8 -> 0x20002D28 */
int factory_settings_base_style_addr_080245ec; /* flash 0x080245EC -> 0x200040C0 */
int factory_settings_label_style_addr_080245f0; /* flash 0x080245F0 -> 0x2000D8D4 */
undefined4 factory_settings_font_ptr_080245f4; /* flash 0x080245F4 -> 0x20001AF8 */
const uint *factory_settings_color_table_080245f8; /* flash 0x080245F8 -> 0x080585E8 */
int factory_settings_panel_style_addr_080245fc; /* flash 0x080245FC -> 0x2000D910 */
lv_obj_t **factory_settings_content_slot_08024600; /* flash 0x08024600 -> 0x20002D2C */
byte **factory_settings_language_slot_08024604; /* flash 0x08024604 -> 0x2000016C */
const char **factory_settings_title_table_08024608; /* flash 0x08024608 -> 0x20002730 */
const char **factory_settings_question_table_0802460c; /* flash 0x0802460C -> 0x20002748 */
int factory_settings_prompt_state_addr_08024610; /* flash 0x08024610 -> 0x2000D754 */
lv_obj_t **factory_settings_focused_button_slot_08024614; /* flash 0x08024614 -> 0x20002D30 */
undefined4 *system_upgrade_screen_slot_08024748; /* flash 0x08024748 -> 0x20002D3C */
undefined4 base_style_addr_0802474c; /* flash 0x0802474C -> 0x200040C0 */
int system_upgrade_caption_style_addr_08024750; /* flash 0x08024750 -> 0x2000DACC */
undefined4 system_upgrade_font_ptr_08024754; /* flash 0x08024754 -> 0x20001AF8 */
undefined4 *system_upgrade_color_table_08024758; /* flash 0x08024758 -> 0x0805861C */
int system_upgrade_header_style_addr_0802475c; /* flash 0x0802475C -> 0x2000DB08 */
undefined4 *system_upgrade_content_slot_08024760; /* flash 0x08024760 -> 0x20002D40 */
undefined4 *ui_language_state_slot_08024764; /* flash 0x08024764 -> 0x2000016C */
int system_upgrade_title_table_addr_08024768; /* flash 0x08024768 -> 0x200027F0 */
int system_upgrade_question_table_addr_0802476c; /* flash 0x0802476C -> 0x20002808 */
int system_upgrade_first_prompt_state_addr_08024770; /* flash 0x08024770 -> 0x2000D94C */
undefined4 *system_upgrade_focused_widget_slot_08024774; /* flash 0x08024774 -> 0x20002D44 */

void initialize_dc_input_source_screen(void)

{
  int title_style_address;
  lv_obj_t *panel;
  lv_obj_t *menu_panel;
  lv_obj_t *label;
  undefined2 panel_gradient_rgb565;
  undefined2 panel_main_rgb565;
  undefined2 value_rgb565;
  undefined2 title_rgb565;
  
  stock_dc_input_widgets->selection_seeded = 0;
  lv_obj_move_foreground(dc_input_source_screen_root);
  lv_style_copy(DAT_08024a9c,DAT_08024a98);
  *(undefined4 *)(DAT_08024a9c + 0x24) = DAT_08024aa0;
  title_style_address = DAT_08024a9c;
  title_rgb565 = (undefined2)*DAT_08024aa4;
  *(undefined2 *)(DAT_08024a9c + 0x20) = title_rgb565;
  lv_style_copy(DAT_08024aa8,title_style_address);
  value_rgb565 = (undefined2)DAT_08024aa4[1];
  *(undefined2 *)(DAT_08024aa8 + 0x20) = value_rgb565;
  lv_style_copy(DAT_08024aac,DAT_08024a98);
  panel_main_rgb565 = (undefined2)DAT_08024aa4[2];
  *(undefined2 *)(DAT_08024aac + 2) = panel_main_rgb565;
  panel_gradient_rgb565 = (undefined2)DAT_08024aa4[3];
  *(undefined2 *)(DAT_08024aac + 4) = panel_gradient_rgb565;
  panel = lv_obj_create(dc_input_source_screen_root,0);
  lv_obj_set_style(panel,DAT_08024aac);
  lv_obj_set_size(panel,0xa0,0x1a);
  lv_obj_align(panel,dc_input_source_screen_root,1,0,0);
  menu_panel = lv_obj_create(dc_input_source_screen_root,panel);
  lv_obj_set_size(menu_panel,0xa0,100);
  lv_obj_align(menu_panel,dc_input_source_screen_root,5,0,0);
  label = lv_label_create(panel,0);
  lv_obj_set_style(label, DAT_08024a9c);
  lv_label_set_text_fmt(label,">%s",*(undefined4 *)(literal_dc_input_source_title_table_ptr + STOCK_SECONDARY_SETTINGS.fields.language_index * 4))
  ;
  lv_obj_align(label,panel,7,5,0);
  build_dc_input_source_menu(menu_panel);
  initialize_menu_roller_styles(DAT_08024aa0);
  dc_input_editor = DC_INPUT_EDITOR_CLOSED;
  return;
}

static void initialize_regulatory_screen(void)

{
  lv_obj_t *content_widget;
  lv_obj_t *panel;
  lv_obj_t *label;
  lv_obj_t *regulatory_label;
  undefined2 regulatory_text_rgb565;
  undefined2 header_gradient_rgb565;
  undefined2 header_main_rgb565;
  undefined2 title_rgb565;
  
  lv_obj_move_foreground(regulatory_screen_root);
  lv_style_copy(DAT_0802494c,DAT_08024948);
  *(undefined4 *)(DAT_0802494c + 0x24) = DAT_08024950;
  title_rgb565 = (undefined2)*DAT_08024954;
  *(undefined2 *)(DAT_0802494c + 0x20) = title_rgb565;
  lv_style_copy(DAT_08024958,DAT_08024948);
  header_main_rgb565 = (undefined2)DAT_08024954[1];
  *(undefined2 *)(DAT_08024958 + 2) = header_main_rgb565;
  header_gradient_rgb565 = (undefined2)DAT_08024954[2];
  *(undefined2 *)(DAT_08024958 + 4) = header_gradient_rgb565;
  content_widget = lv_obj_create(regulatory_screen_root,0);
  lv_obj_set_style(content_widget,DAT_08024958);
  lv_obj_set_size(content_widget,0xa0,0x1a);
  lv_obj_align(content_widget,regulatory_screen_root,1,0,0);
  panel = lv_obj_create(regulatory_screen_root,content_widget);
  lv_obj_set_size(panel,0xa0,100);
  lv_obj_align(panel,regulatory_screen_root,5,0,0);
  label = lv_label_create(content_widget,0);
  lv_obj_set_style(label, DAT_0802494c);
  lv_label_set_text(label,*(undefined4 *)(literal_regulatory_title_table_ptr + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
  lv_obj_align(label,content_widget,7,5,0);
  lv_style_copy(DAT_08024964,DAT_08024948);
  *(undefined4 *)(DAT_08024964 + 0x24) = DAT_08024968;
  regulatory_text_rgb565 = (undefined2)DAT_08024954[3];
  *(undefined2 *)(DAT_08024964 + 0x20) = regulatory_text_rgb565;
  content_widget = lv_label_create(panel,0);
  lv_obj_set_style(content_widget, DAT_08024964);
  lv_label_set_text_fmt(content_widget,&DAT_0802496c);
  lv_obj_align(content_widget,panel,1,0x28,10);
  label = lv_label_create(panel,0);
  lv_obj_set_style(label, DAT_08024964);
  lv_label_set_text_fmt(label,&DAT_08024970);
  lv_obj_align(label,panel,1,0x5a,10);
  regulatory_label = lv_label_create(panel,0);
  lv_obj_set_style(regulatory_label, DAT_08024964);
  lv_label_set_text_fmt(regulatory_label,&DAT_08024974);
  lv_obj_align(regulatory_label,content_widget,0xc,0,10);
  content_widget = lv_label_create(panel,0);
  lv_obj_set_style(content_widget, DAT_08024964);
  lv_label_set_text_fmt(content_widget,&DAT_08024978);
  lv_obj_align(content_widget,label,0xc,0,10);
  return;
}

static void initialize_voltage_calibration_screen(void)

{
  lv_obj_move_foreground(voltage_calibration_screen_root);
  build_voltage_calibration_screen(voltage_calibration_screen_root);
  return;
}

/* 0x08024618 - Recovered from Thumb disassembly. Build the first
 * System Upgrade prompt. The English header is ">System Upgrade" and the
 * body is "System Upgrade?". Initially highlight NO in the YES/NO row.
 */
static void initialize_system_upgrade_screen(void)

{
  lv_obj_t *screen = (lv_obj_t *)(*system_upgrade_screen_slot_08024748);
  lv_obj_t *header;
  lv_obj_t *title_label;
  lv_obj_t *question_label;

  lv_obj_move_foreground(screen);
  lv_style_copy(system_upgrade_caption_style_addr_08024750,base_style_addr_0802474c);
  *(undefined4 *)(system_upgrade_caption_style_addr_08024750 + 0x24) = system_upgrade_font_ptr_08024754;
  *(ushort *)(system_upgrade_caption_style_addr_08024750 + 0x20) = (ushort)*system_upgrade_color_table_08024758;
  lv_style_copy(system_upgrade_header_style_addr_0802475c,base_style_addr_0802474c);
  *(ushort *)(system_upgrade_header_style_addr_0802475c + 2) = (ushort)system_upgrade_color_table_08024758[1];
  *(ushort *)(system_upgrade_header_style_addr_0802475c + 4) = *(ushort *)(system_upgrade_header_style_addr_0802475c + 2);
  header = lv_obj_create(screen,0);
  lv_obj_set_style(header,system_upgrade_header_style_addr_0802475c);
  lv_obj_set_size(header,160,26);
  lv_obj_align(header,screen,1,0,0);
  *system_upgrade_content_slot_08024760 = lv_obj_create(screen,header);
  lv_obj_set_size((lv_obj_t *)(*system_upgrade_content_slot_08024760),160,100);
  lv_obj_align((lv_obj_t *)(*system_upgrade_content_slot_08024760),screen,5,0,0);
  title_label = lv_label_create(header,0);
  lv_obj_set_style(title_label, system_upgrade_caption_style_addr_08024750);
  lv_label_set_text(title_label,*(undefined4 *)(system_upgrade_title_table_addr_08024768 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
  lv_obj_align(title_label,header,7,5,0);
  question_label = lv_label_create((lv_obj_t *)(*system_upgrade_content_slot_08024760),0);
  lv_obj_set_style(question_label, system_upgrade_caption_style_addr_08024750);
  lv_label_set_text(question_label,*(undefined4 *)(system_upgrade_question_table_addr_0802476c + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
  lv_obj_align(question_label,(lv_obj_t *)(*system_upgrade_content_slot_08024760),2,0,10);
  lv_obj_set_auto_realign(question_label,1);
  build_yes_no_prompt_buttons((lv_obj_t *)(*system_upgrade_content_slot_08024760),system_upgrade_first_prompt_state_addr_08024770);
  *system_upgrade_focused_widget_slot_08024774 = *(undefined4 *)(system_upgrade_first_prompt_state_addr_08024770 + 0x78);
  return;
}

/* 0x080244B8 - Recovered from Thumb. Build >Factory Settings and the
 * localized Restore Factory Settings? prompt. The menu entry is pictured on manual p. 27. */
static void initialize_factory_settings_screen(void)

{
  lv_obj_t *screen = *factory_settings_screen_slot_080245e8;
  lv_obj_t *header;
  lv_obj_t *title;
  lv_obj_t *question;

  lv_obj_move_foreground(screen);
  lv_style_copy(factory_settings_label_style_addr_080245f0,factory_settings_base_style_addr_080245ec);
  *(undefined4 *)(factory_settings_label_style_addr_080245f0 + 0x24) = factory_settings_font_ptr_080245f4;
  *(ushort *)(factory_settings_label_style_addr_080245f0 + 0x20) = (ushort)factory_settings_color_table_080245f8[0];
  lv_style_copy(factory_settings_panel_style_addr_080245fc,factory_settings_base_style_addr_080245ec);
  *(ushort *)(factory_settings_panel_style_addr_080245fc + 2) = (ushort)factory_settings_color_table_080245f8[1];
  *(ushort *)(factory_settings_panel_style_addr_080245fc + 4) = *(ushort *)(factory_settings_panel_style_addr_080245fc + 2);
  header = lv_obj_create(screen,0);
  lv_obj_set_style(header,factory_settings_panel_style_addr_080245fc);
  lv_obj_set_size(header,160,26);
  lv_obj_align(header,screen,1,0,0);
  *factory_settings_content_slot_08024600 = lv_obj_create(screen,header);
  lv_obj_set_size(*factory_settings_content_slot_08024600,160,100);
  lv_obj_align(*factory_settings_content_slot_08024600,screen,5,0,0);
  title = lv_label_create(header,0);
  lv_obj_set_style(title, factory_settings_label_style_addr_080245f0);
  lv_label_set_text(title,factory_settings_title_table_08024608[**factory_settings_language_slot_08024604]);
  lv_obj_align(title,header,7,5,0);
  question = lv_label_create(*factory_settings_content_slot_08024600,0);
  lv_obj_set_style(question, factory_settings_label_style_addr_080245f0);
  lv_label_set_text(question,factory_settings_question_table_0802460c[**factory_settings_language_slot_08024604]);
  lv_obj_align(question,*factory_settings_content_slot_08024600,2,0,10);
  lv_obj_set_auto_realign(question,1);
  build_yes_no_prompt_buttons(*factory_settings_content_slot_08024600,factory_settings_prompt_state_addr_08024610);
  *factory_settings_focused_button_slot_08024614 = *(lv_obj_t **)(factory_settings_prompt_state_addr_08024610 + 0x78);
  return;
}

static void initialize_system_info_screen(void)

{
  lv_obj_t *content_widget;
  lv_obj_t *panel;
  lv_obj_t *label;
  uint identity_byte_index;
  byte identity_checksum;
  undefined2 header_gradient_rgb565;
  undefined2 header_main_rgb565;
  undefined2 title_rgb565;
  
  identity_checksum = 0;
  lv_obj_move_foreground(system_info_screen_root);
  lv_style_copy(DAT_08024478,DAT_08024474);
  *(undefined4 *)(DAT_08024478 + 0x24) = DAT_0802447c;
  title_rgb565 = (undefined2)*DAT_08024480;
  *(undefined2 *)(DAT_08024478 + 0x20) = title_rgb565;
  lv_style_copy(DAT_08024484,DAT_08024474);
  header_main_rgb565 = (undefined2)DAT_08024480[1];
  *(undefined2 *)(DAT_08024484 + 2) = header_main_rgb565;
  header_gradient_rgb565 = (undefined2)DAT_08024480[2];
  *(undefined2 *)(DAT_08024484 + 4) = header_gradient_rgb565;
  content_widget = lv_obj_create(system_info_screen_root,0);
  lv_obj_set_style(content_widget,DAT_08024484);
  lv_obj_set_size(content_widget,0xa0,0x1a);
  lv_obj_align(content_widget,system_info_screen_root,1,0,0);
  panel = lv_obj_create(system_info_screen_root,content_widget);
  lv_obj_set_size(panel,0xa0,100);
  lv_obj_align(panel,system_info_screen_root,5,0,0);
  label = lv_label_create(content_widget,0);
  lv_obj_set_style(label, DAT_08024478);
  lv_label_set_text(label,*(undefined4 *)(literal_system_info_title_table_ptr + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
  lv_obj_align(label,content_widget,7,5,0);
  content_widget = lv_label_create(panel,0);
  lv_obj_set_style(content_widget, DAT_08024478);
  lv_label_set_text_fmt(content_widget,s__s___x__02x_08024493 + 1,
               *(undefined4 *)(_DAT_08024490 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4),1,0);
  lv_obj_align(content_widget,panel,1,3,10);
  label = lv_label_create(panel,content_widget);
  lv_label_set_text_fmt(label,s__s___x__02d_080244a3 + 1,
               *(undefined4 *)(_DAT_080244a0 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4),2,0x11);
  lv_obj_align(label,content_widget,0xc,0,6);
  content_widget = lv_label_create(panel,content_widget);
  lv_obj_set_style(content_widget, DAT_08024478);
  for (identity_byte_index = 0; identity_byte_index < 0xf; identity_byte_index = identity_byte_index + 1 & 0xff) {
    identity_checksum = b6neo_model_identity[identity_byte_index] + identity_checksum;
  }
  lv_label_set_text_fmt(content_widget,DAT_080244b4,0x31,0x30,0x30,0x31,0x39,0x38,1,0,0,0,0,2,0x11,1,0,~identity_checksum + 1);
  lv_obj_align(content_widget,label,0xc,0,6);
  return;
}

/* 0x08024274 - Bring the Battery Meter screen forward and build its widgets. */
static void initialize_battery_meter_screen(void)

{
  lv_obj_move_foreground(battery_meter_screen_root);
  build_battery_meter_screen(battery_meter_screen_root);
  battery_meter_start_pending = 1;
  return;
}

static void initialize_dc_power_screen(void)

{
  int title_style_address;
  lv_obj_t *panel;
  lv_obj_t *menu_panel;
  lv_obj_t *label;
  undefined2 panel_gradient_rgb565;
  undefined2 panel_main_rgb565;
  undefined2 value_rgb565;
  undefined2 title_rgb565;
  
  lv_obj_move_foreground(dc_power_screen_root);
  lv_style_copy(DAT_08024258,DAT_08024254);
  *(undefined4 *)(DAT_08024258 + 0x24) = DAT_0802425c;
  title_style_address = DAT_08024258;
  title_rgb565 = (undefined2)*DAT_08024260;
  *(undefined2 *)(DAT_08024258 + 0x20) = title_rgb565;
  lv_style_copy(DAT_08024264,title_style_address);
  value_rgb565 = (undefined2)DAT_08024260[1];
  *(undefined2 *)(DAT_08024264 + 0x20) = value_rgb565;
  lv_style_copy(DAT_08024268,DAT_08024254);
  panel_main_rgb565 = (undefined2)DAT_08024260[2];
  *(undefined2 *)(DAT_08024268 + 2) = panel_main_rgb565;
  panel_gradient_rgb565 = (undefined2)DAT_08024260[3];
  *(undefined2 *)(DAT_08024268 + 4) = panel_gradient_rgb565;
  panel = lv_obj_create(dc_power_screen_root,0);
  lv_obj_set_style(panel,DAT_08024268);
  lv_obj_set_size(panel,0xa0,0x1a);
  lv_obj_align(panel,dc_power_screen_root,1,0,0);
  menu_panel = lv_obj_create(dc_power_screen_root,panel);
  lv_obj_set_size(menu_panel,0xa0,100);
  lv_obj_align(menu_panel,dc_power_screen_root,5,0,0);
  label = lv_label_create(panel,0);
  lv_obj_set_style(label, DAT_08024258);
  lv_label_set_text(label,*(undefined4 *)(literal_dc_power_title_table_ptr + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
  lv_obj_align(label,panel,7,5,0);
  build_dc_power_menu(menu_panel);
  initialize_menu_roller_styles(DAT_0802425c);
  return;
}

void initialize_system_settings_screen(void)

{
  int title_style_address;
  lv_obj_t *panel;
  lv_obj_t *menu_panel;
  lv_obj_t *label;
  undefined2 panel_gradient_rgb565;
  undefined2 panel_main_rgb565;
  undefined2 title_rgb565;
  
  lv_obj_move_foreground(system_settings_screen_root);
  lv_style_copy(DAT_0802412c,DAT_08024128);
  *(undefined4 *)(DAT_0802412c + 0x24) = DAT_08024130;
  title_style_address = DAT_0802412c;
  title_rgb565 = (undefined2)*DAT_08024134;
  *(undefined2 *)(DAT_0802412c + 0x20) = title_rgb565;
  lv_style_copy(DAT_08024138,title_style_address);
  *(undefined2 *)(DAT_08024138 + 0x20) = 0;
  lv_style_copy(DAT_0802413c,DAT_08024128);
  panel_main_rgb565 = (undefined2)DAT_08024134[1];
  *(undefined2 *)(DAT_0802413c + 2) = panel_main_rgb565;
  panel_gradient_rgb565 = (undefined2)DAT_08024134[2];
  *(undefined2 *)(DAT_0802413c + 4) = panel_gradient_rgb565;
  panel = lv_obj_create(system_settings_screen_root,0);
  lv_obj_set_style(panel,DAT_0802413c);
  lv_obj_set_size(panel,0xa0,0x1a);
  lv_obj_align(panel,system_settings_screen_root,1,0,0);
  menu_panel = lv_obj_create(system_settings_screen_root,panel);
  lv_obj_set_size(menu_panel,0xa0,100);
  lv_obj_align(menu_panel,system_settings_screen_root,5,0,0);
  label = lv_label_create(panel,0);
  lv_obj_set_style(label, DAT_0802412c);
  lv_label_set_text(label,*(undefined4 *)(literal_system_settings_title_table_ptr + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
  lv_obj_align(label,panel,7,5,0);
  initialize_menu_roller_styles(DAT_08024130);
  build_preference_menu(menu_panel);
  refresh_preference_menu_highlight();
  return;
}

/* 0x08023F10 - Recovered from Thumb. Build >Task Parameters and the rows
 * illustrated in the manual's System Setting table (p. 30). */
static void initialize_task_parameters_screen(void)

{
  lv_obj_t *screen = *task_parameters_screen_slot_08023ffc;
  lv_obj_t *header;
  lv_obj_t *content;
  lv_obj_t *title;

  lv_obj_move_foreground(screen);
  lv_style_copy(task_parameters_title_style_addr_08024004,task_parameters_base_style_addr_08024000);
  *(undefined4 *)(task_parameters_title_style_addr_08024004 + 0x24) = task_parameters_font_ptr_08024008;
  *(ushort *)(task_parameters_title_style_addr_08024004 + 0x20) = (ushort)task_parameters_color_table_0802400c[0];
  lv_style_copy(task_parameters_header_style_addr_08024010,task_parameters_base_style_addr_08024000);
  *(ushort *)(task_parameters_header_style_addr_08024010 + 2) = (ushort)task_parameters_color_table_0802400c[1];
  *(ushort *)(task_parameters_header_style_addr_08024010 + 4) = (ushort)task_parameters_color_table_0802400c[2];
  initialize_menu_roller_styles(task_parameters_font_ptr_08024008);
  header = lv_obj_create(screen,0);
  lv_obj_set_style(header,task_parameters_header_style_addr_08024010);
  lv_obj_set_size(header,160,26);
  lv_obj_align(header,screen,1,0,0);
  content = lv_obj_create(screen,header);
  lv_obj_set_size(content,160,100);
  lv_obj_align(content,screen,5,0,0);
  title = lv_label_create(header,0);
  lv_obj_set_style(title, task_parameters_title_style_addr_08024004);
  lv_label_set_text(title,task_parameters_title_table_08024018[**task_parameters_language_slot_08024014]);
  lv_obj_align(title,header,7,5,0);
  update_endofchg_screen(content);
  return;
}

static void initialize_system_setting_screen(void)
{
  lv_obj_move_foreground(system_setting_screen_root);
  lv_style_copy(&system_setting_heading_label_style, telemetry_panel_template);
  system_setting_heading_label_style.text.font = telemetry_font;
  system_setting_heading_label_style.text.color.full = system_setting_palette.heading_text_rgb565;
  lv_style_copy(&system_setting_heading_style, &system_setting_heading_label_style);
  system_setting_heading_style.body.main_color.full = system_setting_palette.heading_main_rgb565;
  system_setting_heading_style.body.grad_color.full = system_setting_palette.heading_gradient_rgb565;

  lv_obj_t *heading = lv_obj_create(system_setting_screen_root, NULL);
  lv_obj_set_style(heading, &system_setting_heading_style);
  lv_obj_set_size(heading, 160, 26);
  lv_obj_align(heading, system_setting_screen_root, LV_ALIGN_IN_TOP_LEFT, 0, 0);
  lv_obj_t *menu_panel = lv_obj_create(system_setting_screen_root, heading);
  lv_obj_set_size(menu_panel, 160, 100);
  lv_obj_align(menu_panel, system_setting_screen_root, LV_ALIGN_IN_BOTTOM_MID, 0, 0);

  lv_obj_t *title = lv_label_create(heading, NULL);
  lv_obj_set_style(title, &system_setting_heading_label_style);
  lv_label_set_text(title, system_setting_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  lv_obj_align(title, heading, LV_ALIGN_IN_LEFT_MID, 5, 0);
  build_system_settings_menu(menu_panel);

  const system_setting_row_t last_opened_row = (system_setting_row_t)stock_system_setting_widgets->last_opened_row;
  if (last_opened_row == SYSTEM_SETTING_ROW_DC_INPUT_SOURCE || last_opened_row >= SYSTEM_SETTING_ROW_BACK) {
    refresh_system_settings_menu_highlight();
  }
  else {
    lv_list_set_btn_selected(stock_system_setting_widgets->list, stock_system_setting_rows[last_opened_row]);
    stock_system_setting_widgets->last_opened_row = SYSTEM_SETTING_ROW_DC_INPUT_SOURCE;
  }
}

void initialize_charge_setting_screen(void)

{
  lv_obj_move_foreground(charge_setting_screen_root);
  build_charge_setting_screen(charge_setting_screen_root);
  return;
}

static void initialize_cell_monitor_screen(void)

{
  if ((((STOCK_PRIMARY_SETTINGS.fields.task.chemistry == 4) || (STOCK_PRIMARY_SETTINGS.fields.task.chemistry == 5)) ||
      (STOCK_PRIMARY_SETTINGS.fields.task.chemistry == 6)) && (input_transition_state != INPUT_TRANSITION_ENTERING_BALANCE_MONITOR)) {
    cell_monitor_cycle_layout = 1;
  }
  else {
    cell_monitor_cycle_layout = 0;
  }
  /* Page 2 is the input supply readout. Startup PD preview enters directly here. */
  if (startup_pd_preview_active != 0) {
    cell_monitor_page = CELL_MONITOR_INPUT_SUPPLY;
  }
  lv_obj_move_foreground(cell_monitor_screen_root);
  build_cell_monitor_screen(cell_monitor_screen_root);
  active_screen_id = B6NEO_SCREEN_CELL_MONITOR;
  return;
}

static void initialize_calibrate_screen(void)

{
  lv_obj_move_foreground(calibrate_screen_root);
  build_calibrate_screen(calibrate_screen_root);
  *output_debug_mode_ptr_08023cd4 = 0;
  set_output_pwm_period_profile();
  return;
}

/* Bring the main screen forward, build its widgets and optionally show the startup warning. */
void initialize_main_charger_screen(void)

{
  lv_obj_t *warning_overlay;
  
  *dashboard_dc_view_latched = 0;
  lv_obj_move_foreground(main_charger_screen_root);
  build_main_charger_screen(main_charger_screen_root);
  active_screen_id = B6NEO_SCREEN_MAIN_CHARGER;
  if (((startup_warning_active == 1) && (input_transition_state <= INPUT_TRANSITION_MAIN_SUPPLY_PRESENT)) &&
     (STOCK_SECONDARY_SETTINGS.fields.startup_warning_enabled == 1)) {
    warning_overlay = build_startup_warning_overlay(main_charger_screen_root);
    startup_warning_widget = warning_overlay;
  }
  else {
    startup_warning_active = 0;
  }
  return;
}

/* 0x08020AA4 - Dispatch to the DC dashboard when DC Power is active or its layout is latched for the current screen. */
static void refresh_main_charger_readouts(void)
{
  uint16_t display_current_ma = stock_charger_runtime->displayed_output_current_ma;
  uint16_t display_voltage_mv;

  select_localized_task_mode_table();
  if (stock_charger_runtime->output_mode == CHARGER_OUTPUT_IDLE ||
      stock_charger_runtime->task_status == CHARGER_TASK_STATUS_COMPLETE ||
      stock_charger_runtime->task_state == 5) {
    display_current_ma = 0;
  }
  get_dashboard_pack_voltage(&display_voltage_mv);

  const uint32_t display_power_uw = (uint32_t)display_current_ma * display_voltage_mv +
                                    *dashboard_power_adjustment_uw;
  /* Match the stock UDIV result when the displayed pack voltage is zero. */
  display_current_ma = display_voltage_mv ? (uint16_t)(display_power_uw / display_voltage_mv) : 0;
  *dashboard_power_w = display_power_uw / 1000000u;
  if (!is_dc_power_mode() && *dashboard_dc_view_latched != 1) {
    refresh_battery_charge_dashboard(stock_charger_runtime->elapsed_seconds, display_current_ma, display_voltage_mv);
  }
  else {
    refresh_dc_power_dashboard();
  }
}

/* 0x08020384 - Build six editable cell reference labels in a 2-by-3 grid under Set Vref.
 * The alternate branch builds one pack reference. Both use three decimal places. Manual p. 25. */
static void build_voltage_calibration_reference_readouts(lv_obj_t *panel, lv_obj_t *label_template)
{
  const lv_style_t *const reference_style = (const lv_style_t *)(uintptr_t)0x2000DBD8u;

  for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell) {
    lv_style_copy(&voltage_reference_styles[cell], reference_style);
    voltage_calibration_editor.reference_mv[cell] = stock_charger_runtime->cells.displayed_mv[cell];
  }
  voltage_calibration_editor.reference_mv[VOLTAGE_CALIBRATION_PACK_INDEX] = stock_charger_runtime->displayed_pack_voltage_mv;
  if (stock_charger_runtime->voltage_calibration_mode == VOLTAGE_CALIBRATION_CELLS) {
    for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell) {
      lv_obj_t *label = lv_label_create(panel, cell == 0 ? label_template : voltage_reference_labels[0]);
      voltage_reference_labels[cell] = label;
      lv_obj_set_style(label, &voltage_reference_styles[cell]);
      lv_label_set_text_fmt(label, "%s %0.3f", cell_number_glyphs[cell],
                            voltage_calibration_editor.reference_mv[cell] / 1000.0f);
      if (cell == 0) {
        lv_obj_align(label, panel, LV_ALIGN_IN_TOP_LEFT, 10, 20);
      }
      else if (cell == 3) {
        lv_obj_align(label, panel, LV_ALIGN_IN_TOP_MID, 30, 20);
      }
      else {
        lv_obj_align(label, voltage_reference_labels[cell - 1], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);
      }
    }
  }
  else if (stock_charger_runtime->voltage_calibration_mode == VOLTAGE_CALIBRATION_PACK) {
    lv_obj_t *label = lv_label_create(panel, label_template);
    voltage_reference_labels[VOLTAGE_CALIBRATION_PACK_INDEX] = label;
    lv_style_copy(&voltage_reference_styles[VOLTAGE_CALIBRATION_PACK_INDEX], reference_style);
    lv_obj_set_style(label, &voltage_reference_styles[VOLTAGE_CALIBRATION_PACK_INDEX]);
    lv_label_set_text_fmt(label, "Σ: %0.3fV", voltage_calibration_editor.reference_mv[VOLTAGE_CALIBRATION_PACK_INDEX] / 1000.0f);
    lv_obj_align(label, panel, LV_ALIGN_CENTER, 0, -10);
  }
}

/* 0x0802010C - Build the Battery Meter grid with cells 1-3 on the left and 4-6 on the right.
 * Initially display volts to two decimal places and pack voltage on the Sigma row.
 * The refresh path can reuse the labels for milliohms. Manual p. 27. */
static void build_battery_meter_cell_readouts(lv_obj_t *label_template)
{
  lv_obj_t *panel = battery_meter_widgets.measurement_panel;
  build_cell_voltage_grid(panel, label_template, battery_meter_widgets.cell_labels);
  battery_meter_widgets.total_label = lv_label_create(panel, battery_meter_widgets.cell_labels[0]);
  double pack_volts = (double)(stock_charger_runtime->displayed_pack_voltage_mv / 1000.0f);
  lv_label_set_text_fmt(battery_meter_widgets.total_label, "Σ: %0.2fV", pack_volts);
  lv_obj_align(battery_meter_widgets.total_label, panel, LV_ALIGN_IN_BOTTOM_LEFT, 10, -5);
  battery_meter_widgets.test_status_label = lv_label_create(panel, battery_meter_widgets.cell_labels[0]);
}

/* 0x0801FE94 - Create six cell-voltage labels and the pack total/spread label. */
static void update_cellmonitor_screen(lv_obj_t *panel, lv_obj_t *label_template)
{
  build_cell_voltage_grid(panel, label_template, cell_monitor_cell_labels);
  cell_monitor_total_label = lv_label_create(panel, cell_monitor_cell_labels[0]);
  const battery_cell_readings_t *cells = &stock_charger_runtime->cells;
  double pack_volts = (double)(stock_charger_runtime->displayed_pack_voltage_mv / 1000.0f);
  int spread_mv = (int)cells->max_mv - cells->min_mv;
  lv_label_set_text_fmt(cell_monitor_total_label, "Σ: %0.2fV  Δ:%dmV", pack_volts, spread_mv);
  lv_obj_align(cell_monitor_total_label, cell_monitor_cell_labels[2], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 3);
}

/* 0x0801FAF4 - Create and seed the charging screen readouts.
 * Slot 0 is the existing voltage/current panel. The periodic display
 * refresh reuses the label handles created here.
 */
static void update_charging_screen(lv_obj_t *charging_panel)

{
  undefined4 new_label;
  lv_obj_t *voltage_current_panel;
  uint32_t initial_energy_wh;
  
  voltage_current_panel = dashboard->voltage_current_panel;
  /* Voltage readout and its "V" unit. The numeric label is in slot 3. */
  new_label = lv_label_create(voltage_current_panel, NULL);
  dashboard->voltage_unit_label = new_label;
  lv_obj_set_style(dashboard->voltage_unit_label, DAT_0801fe3c);
  lv_label_set_text(dashboard->voltage_unit_label,&DAT_0801fe40);
  lv_obj_align(dashboard->voltage_unit_label,voltage_current_panel,8,0xfffffff1,0xfffffff5);
  new_label = lv_label_create(voltage_current_panel,0);
  dashboard->voltage_label = new_label;
  lv_obj_set_style(dashboard->voltage_label, DAT_0801fe44);
  lv_label_set_text_fmt(dashboard->voltage_label,s__02d__02d_0801fe4c,*initial_charging_voltage_mv_ptr_0801fe48 / 1000,*initial_charging_voltage_mv_ptr_0801fe48 % 1000);
  lv_obj_align(dashboard->voltage_label,dashboard->voltage_unit_label,0x11,0,1);
  /* Current readout and its "A" unit. The numeric label is in slot 1. */
  new_label = lv_label_create(voltage_current_panel,dashboard->voltage_unit_label);
  dashboard->current_unit_label = new_label;
  lv_label_set_text(dashboard->current_unit_label,&DAT_0801fe58);
  lv_obj_align(dashboard->current_unit_label,voltage_current_panel,8,0xfffffff1,0xb);
  new_label = lv_label_create(voltage_current_panel,dashboard->voltage_label);
  dashboard->current_label = new_label;
  lv_obj_set_style(dashboard->current_label, DAT_0801fe44);
  lv_label_set_text_fmt(dashboard->current_label,s__02d__02d_0801fe4c,*initial_charging_current_ma_ptr_0801fe5c / 1000,*initial_charging_current_ma_ptr_0801fe5c % 1000);
  lv_obj_align(dashboard->current_label,dashboard->current_unit_label,0x11,0,1);
  /* Accumulated charge in mAh. Setup seeds this label from the voltage word.
   * The periodic display refresh supplies the actual charge reading. */
  new_label = lv_label_create(charging_panel,0);
  dashboard->capacity_label = new_label;
  lv_obj_set_height(dashboard->capacity_label,0x16);
  lv_obj_set_style(dashboard->capacity_label, DAT_0801fe44);
  lv_label_set_text_fmt(dashboard->capacity_label,&DAT_0801fe60,*initial_charging_voltage_mv_ptr_0801fe48);
  lv_obj_align(dashboard->capacity_label,charging_panel,4,5,0xfffffffb);
  /* The "mAh" unit goes next to the accumulated charge label. */
  new_label = lv_label_create(charging_panel,dashboard->capacity_label);
  dashboard->capacity_unit_label = new_label;
  lv_obj_set_style(dashboard->capacity_unit_label, DAT_0801fe3c);
  lv_label_set_text(dashboard->capacity_unit_label,&DAT_0801fe64);
  lv_obj_align(dashboard->capacity_unit_label,dashboard->capacity_label,0x14,2,0xfffffffe);
  /* Power in W, from the initial voltage and current words. */
  new_label = lv_label_create(charging_panel,0);
  dashboard->power_label = new_label;
  lv_obj_set_height(dashboard->power_label,0x16);
  lv_obj_set_style(dashboard->power_label, DAT_0801fe44);
  lv_label_set_text_fmt(dashboard->power_label,&DAT_0801fe60,(*initial_charging_current_ma_ptr_0801fe5c * *initial_charging_voltage_mv_ptr_0801fe48) / 1000000);
  lv_obj_align(dashboard->power_label,charging_panel,3,0xfffffffb,10);
  /* The "W" unit goes next to the power label. */
  new_label = lv_label_create(charging_panel,dashboard->capacity_unit_label);
  dashboard->power_unit_label = new_label;
  lv_label_set_text(dashboard->power_unit_label,&DAT_0801fe68);
  lv_obj_align(dashboard->power_unit_label,dashboard->power_label,0xe,0,0);
  /* Accumulated energy in Wh. Setup formats it as an integer. */
  new_label = lv_label_create(charging_panel,0);
  dashboard->energy_label = new_label;
  lv_obj_set_height(dashboard->energy_label,0x10);
  lv_obj_set_style(dashboard->energy_label, DAT_0801fe3c);
  initial_energy_wh = (uint32_t)*dashboard_energy_wh;
  lv_label_set_text_fmt(dashboard->energy_label,&DAT_0801fe70,initial_energy_wh);
  lv_obj_align(dashboard->energy_label,charging_panel,6,0xfffffffb,0xffffffef);
  /* Elapsed time starts at "00:00:00". */
  new_label = lv_label_create(charging_panel,0);
  dashboard->elapsed_or_cycle_label = new_label;
  lv_label_set_text(dashboard->elapsed_or_cycle_label,s_00_00_00_0801fe78);
  lv_obj_set_style(dashboard->elapsed_or_cycle_label, DAT_0801fe3c);
  lv_obj_align(dashboard->elapsed_or_cycle_label,dashboard->energy_label,0xe,0,0xfffffffe);
  lv_obj_set_auto_realign(dashboard->elapsed_or_cycle_label,1);
  lv_obj_set_auto_realign(dashboard->current_label,1);
  lv_obj_set_auto_realign(dashboard->voltage_label,1);
  lv_obj_set_auto_realign(dashboard->capacity_label,1);
  lv_obj_set_auto_realign(dashboard->power_label,1);
  lv_obj_set_auto_realign(dashboard->energy_label,1);
  /* Localized status text. The English entry is "Rest" and starts hidden. */
  new_label = lv_label_create(charging_panel,0);
  dashboard->status_label = new_label;
  lv_obj_set_style(dashboard->status_label, DAT_0801fe84);
  lv_label_set_text(dashboard->status_label,*(undefined4 *)(DAT_0801fe8c + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
  lv_obj_align(dashboard->status_label,voltage_current_panel,8,0xfffffff1,0);
  lv_obj_set_hidden(dashboard->status_label,1);
  /* Rest countdown starts blank and hidden. */
  new_label = lv_label_create(charging_panel,0);
  *rest_countdown_label = new_label;
  lv_obj_set_style(*rest_countdown_label, DAT_0801fe3c);
  lv_label_set_text(*rest_countdown_label,&DAT_0801fe74);
  lv_obj_align(*rest_countdown_label,dashboard->status_label,0xc,0,0xfffffff8);
  lv_obj_set_hidden(*rest_countdown_label,1);
  return;
}

/* 0x0801F97C - Create five charge labels and five discharge labels. The task order determines which column is on the left. */
static void build_cell_monitor_cycle_columns(lv_obj_t *panel, lv_obj_t **charge_labels, lv_obj_t **discharge_labels, lv_obj_t *label_template)

{
  lv_obj_t *label;
  uint cycle_index;
  
  if (((STOCK_PRIMARY_SETTINGS.fields.task.task_mode == 2) || (STOCK_PRIMARY_SETTINGS.fields.task.task_mode == 1)) ||
     (STOCK_PRIMARY_SETTINGS.fields.task.task_mode == 0)) {
    for (cycle_index = 0; cycle_index < 5; cycle_index = cycle_index + 1 & 0xff) {
      if (cycle_index == 0) {
        label = lv_label_create(panel,label_template);
        *charge_labels = label;
      }
      else {
        label = lv_label_create(panel,charge_labels[0]);
        charge_labels[cycle_index] = label;
      }
      lv_label_set_text(charge_labels[cycle_index],str_literal_0801faec);
      if (cycle_index == 0) {
        lv_obj_align(charge_labels[0],panel,1,10,0);
      }
      else {
        lv_obj_align(charge_labels[cycle_index],charge_labels[cycle_index - 1],0xc,0,0);
      }
      label = lv_label_create(panel,charge_labels[0]);
      discharge_labels[cycle_index] = label;
      lv_label_set_text(discharge_labels[cycle_index],str_literal_0801faec);
      if (cycle_index == 0) {
        lv_obj_align(discharge_labels[0],panel,2,0x1a,0);
      }
      else {
        lv_obj_align(discharge_labels[cycle_index],discharge_labels[cycle_index - 1],0xc,0,0);
      }
    }
  }
  else {
    for (cycle_index = 0; cycle_index < 5; cycle_index = cycle_index + 1 & 0xff) {
      if (cycle_index == 0) {
        label = lv_label_create(panel,label_template);
        *discharge_labels = label;
      }
      else {
        label = lv_label_create(panel,discharge_labels[0]);
        discharge_labels[cycle_index] = label;
      }
      lv_label_set_text(discharge_labels[cycle_index],str_literal_0801faec);
      if (cycle_index == 0) {
        lv_obj_align(discharge_labels[0],panel,1,10,0);
      }
      else {
        lv_obj_align(discharge_labels[cycle_index],discharge_labels[cycle_index - 1],0xc,0,0);
      }
      label = lv_label_create(panel,discharge_labels[0]);
      charge_labels[cycle_index] = label;
      lv_label_set_text(charge_labels[cycle_index],str_literal_0801faec);
      if (cycle_index == 0) {
        lv_obj_align(charge_labels[0],panel,2,0x1a,0);
      }
      else {
        lv_obj_align(charge_labels[cycle_index],charge_labels[cycle_index - 1],0xc,0,0);
      }
    }
  }
  return;
}

/* 0x0801F7DC - Create three caption/value pairs for the DC/USB-C input page of Cell Monitor. */
static void build_cell_monitor_input_supply_labels(lv_obj_t *monitor_panel)

{
  lv_obj_t *new_label;
  
  new_label = lv_label_create(monitor_panel, NULL);
  cell_monitor_input_captions[0] = new_label;
  lv_label_set_long_mode(cell_monitor_input_captions[0],5);
  if (STOCK_SECONDARY_SETTINGS.fields.language_index == '\x02') {
    lv_obj_set_size(cell_monitor_input_captions[0],0x5a,0x16);
  }
  else if (STOCK_SECONDARY_SETTINGS.fields.language_index == '\x05') {
    lv_obj_set_size(cell_monitor_input_captions[0],0x62,0x16);
  }
  else {
    lv_obj_set_size(cell_monitor_input_captions[0],0x46,0x16);
  }
  lv_obj_set_style(cell_monitor_input_captions[0], DAT_0801f970);
  lv_label_set_text(cell_monitor_input_captions[0],text_cell_monitor_input_label_blank_0801f974);
  lv_label_set_align(cell_monitor_input_captions[0],2);
  lv_obj_align(cell_monitor_input_captions[0],monitor_panel,1,0,10);
  new_label = lv_label_create(monitor_panel,cell_monitor_input_captions[0]);
  cell_monitor_input_captions[1] = new_label;
  lv_label_set_text(cell_monitor_input_captions[1],text_cell_monitor_input_label_blank_0801f974);
  lv_obj_align(cell_monitor_input_captions[1],cell_monitor_input_captions[0],0xe,0,0);
  new_label = lv_label_create(monitor_panel,cell_monitor_input_captions[0]);
  cell_monitor_input_captions[2] = new_label;
  lv_label_set_text(cell_monitor_input_captions[2],text_cell_monitor_input_label_blank_0801f974);
  lv_obj_align(cell_monitor_input_captions[2],cell_monitor_input_captions[1],0xe,0,0);
  new_label = lv_label_create(monitor_panel,cell_monitor_input_captions[0]);
  cell_monitor_input_values[0] = new_label;
  lv_obj_set_size(cell_monitor_input_values[0],0x50,0x16);
  lv_obj_set_style(cell_monitor_input_values[0], DAT_0801f970);
  lv_label_set_text(cell_monitor_input_values[0],text_cell_monitor_input_label_blank_0801f974);
  lv_label_set_align(cell_monitor_input_values[0],0);
  lv_obj_align(cell_monitor_input_values[0],cell_monitor_input_captions[0],0x13,10,0);
  new_label = lv_label_create(monitor_panel,cell_monitor_input_values[0]);
  cell_monitor_input_values[1] = new_label;
  lv_label_set_text(cell_monitor_input_values[1],text_cell_monitor_input_label_blank_0801f974);
  lv_label_set_align(cell_monitor_input_values[1],0);
  lv_obj_align(cell_monitor_input_values[1],cell_monitor_input_captions[1],0x13,10,0);
  new_label = lv_label_create(monitor_panel,cell_monitor_input_values[0]);
  cell_monitor_input_values[2] = new_label;
  lv_label_set_text(cell_monitor_input_values[2],text_cell_monitor_input_label_blank_0801f974);
  lv_label_set_align(cell_monitor_input_values[2],0);
  lv_obj_align(cell_monitor_input_values[2],cell_monitor_input_captions[2],0x13,10,0);
  return;
}

/* 0x0801F2B0 - Build the Preference list and its current-value labels. */
void build_preference_menu(lv_obj_t *menu_panel)

{
  lv_obj_t *menu_widget;
  
  init_shared_menu_list_styles(telemetry_font);
  menu_widget = lv_list_create(menu_panel,0);
  stock_preference_widgets->list = menu_widget;
  lv_obj_set_size(stock_preference_widgets->list,0xa0,100);
  lv_obj_align(stock_preference_widgets->list,menu_panel,1,0,0);
  lv_list_set_style(stock_preference_widgets->list,LV_LIST_STYLE_BTN_REL,&shared_menu_list_styles.released_row);
  lv_list_set_style(stock_preference_widgets->list,LV_LIST_STYLE_BTN_PR,&shared_menu_list_styles.pressed_row);
  lv_list_set_style(stock_preference_widgets->list,LV_LIST_STYLE_BG,&shared_menu_list_styles.background);
  lv_list_set_style(stock_preference_widgets->list,LV_LIST_STYLE_SCRL,&shared_menu_list_styles.scrollable);
  menu_widget = lv_list_add_btn(stock_preference_widgets->list,0,
                       language_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_preference_rows[0] = menu_widget;
  menu_widget = lv_list_add_btn(stock_preference_widgets->list,0,
                       backlight_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_preference_rows[1] = menu_widget;
  menu_widget = lv_list_add_btn(stock_preference_widgets->list,0,
                       buzzer_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_preference_rows[2] = menu_widget;
  menu_widget = lv_list_add_btn(stock_preference_widgets->list,0,
                       completion_signal_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_preference_rows[3] = menu_widget;
  menu_widget = lv_list_add_btn(stock_preference_widgets->list,0,
                       startup_warning_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_preference_rows[4] = menu_widget;
  menu_widget = lv_list_add_btn(stock_preference_widgets->list,"",
                       back_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_preference_rows[5] = menu_widget;
  menu_widget = lv_label_create(menu_panel,0);
  stock_preference_widgets->language_label = menu_widget;
  lv_obj_set_style(stock_preference_widgets->language_label, stock_preference_value_style);
  lv_label_set_text_fmt(stock_preference_widgets->language_label,"%s",
               language_names[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  lv_obj_align(stock_preference_widgets->language_label,stock_preference_rows[0],8,0,0);
  lv_obj_set_auto_realign(stock_preference_widgets->language_label,1);
  menu_widget = lv_label_create(menu_panel,stock_preference_widgets->language_label);
  stock_preference_widgets->brightness_label = menu_widget;
  lv_label_set_text_fmt(stock_preference_widgets->brightness_label,"%s",
               preference_level_labels[STOCK_SECONDARY_SETTINGS.fields.language_index][(STOCK_SECONDARY_SETTINGS.fields.lcd_brightness + 1)]);
  lv_obj_align(stock_preference_widgets->brightness_label,stock_preference_rows[1],8,0,0);
  lv_obj_set_auto_realign(stock_preference_widgets->brightness_label,1);
  menu_widget = lv_label_create(menu_panel,stock_preference_widgets->language_label);
  stock_preference_widgets->buzzer_volume_label = menu_widget;
  lv_label_set_text_fmt(stock_preference_widgets->buzzer_volume_label,"%s",
               preference_level_labels[STOCK_SECONDARY_SETTINGS.fields.language_index][STOCK_SECONDARY_SETTINGS.fields.buzzer_volume]);
  lv_obj_align(stock_preference_widgets->buzzer_volume_label,stock_preference_rows[2],8,0,0);
  lv_obj_set_auto_realign(stock_preference_widgets->buzzer_volume_label,1);
  menu_widget = lv_label_create(menu_panel,stock_preference_widgets->language_label);
  stock_preference_widgets->completion_signal_label = menu_widget;
  lv_label_set_text_fmt(stock_preference_widgets->completion_signal_label,
               completion_signal_labels[STOCK_SECONDARY_SETTINGS.fields.language_index][STOCK_SECONDARY_SETTINGS.fields.repeat_completion_buzzer]);
  lv_obj_align(stock_preference_widgets->completion_signal_label,stock_preference_rows[3],8,0,0);
  lv_obj_set_auto_realign(stock_preference_widgets->completion_signal_label,1);
  menu_widget = lv_label_create(menu_panel,stock_preference_widgets->language_label);
  stock_preference_widgets->startup_warning_label = menu_widget;
  lv_label_set_text_fmt(stock_preference_widgets->startup_warning_label,"%s",
               on_off_labels[STOCK_SECONDARY_SETTINGS.fields.language_index][STOCK_SECONDARY_SETTINGS.fields.startup_warning_enabled]);
  lv_obj_align(stock_preference_widgets->startup_warning_label,stock_preference_rows[4],8,0,0);
  lv_obj_set_auto_realign(stock_preference_widgets->startup_warning_label,1);
  lv_label_set_align(stock_preference_widgets->startup_warning_label,2);
  lv_obj_set_event_cb(stock_preference_rows[4],preference_menu_event_cb);
  lv_label_set_align(stock_preference_widgets->language_label,2);
  lv_label_set_align(stock_preference_widgets->brightness_label,2);
  lv_label_set_align(stock_preference_widgets->buzzer_volume_label,2);
  lv_label_set_align(stock_preference_widgets->completion_signal_label,2);
  lv_list_set_btn_selected(stock_preference_widgets->list,stock_preference_rows[0]);
  lv_page_set_anim_time(stock_preference_widgets->list,0);
  stock_preference_widgets->key_target = stock_preference_widgets->list;
  lv_obj_set_event_cb(stock_preference_widgets->list,preference_menu_event_cb);
  lv_obj_set_event_cb(stock_preference_rows[0],preference_menu_event_cb);
  lv_obj_set_event_cb(stock_preference_rows[1],preference_menu_event_cb);
  lv_obj_set_event_cb(stock_preference_rows[2],preference_menu_event_cb);
  lv_obj_set_event_cb(stock_preference_rows[3],preference_menu_event_cb);
  lv_obj_set_event_cb(stock_preference_rows[5],preference_menu_event_cb);
  return;
}

/* Screen 4 is titled "System Setting". Screen 5, reached through
 * its Preference row, is titled ">System Settings". */
static void register_application_screens(void)

{
  initialize_screen_manager();
  register_main_charger_screen(B6NEO_SCREEN_MAIN_CHARGER);
  register_cell_monitor_screen(B6NEO_SCREEN_CELL_MONITOR);
  register_charge_setting_screen(B6NEO_SCREEN_CHARGE_SETTING);
  register_system_setting_screen(B6NEO_SCREEN_SYSTEM_SETTING);
  register_task_parameters_screen(B6NEO_SCREEN_TASK_PARAMETERS);
  register_system_settings_screen(B6NEO_SCREEN_SYSTEM_SETTINGS);
  register_dc_power_screen(B6NEO_SCREEN_DC_POWER);
  register_battery_meter_screen(B6NEO_SCREEN_BATTERY_METER);
  register_factory_settings_screen(B6NEO_SCREEN_FACTORY_SETTINGS);
  register_system_info_screen(B6NEO_SCREEN_SYSTEM_INFO);
  register_system_upgrade_screen(B6NEO_SCREEN_SYSTEM_UPGRADE);
  register_calibrate_screen(B6NEO_SCREEN_CALIBRATE);
  register_voltage_calibration_screen(B6NEO_SCREEN_VOLTAGE_CALIBRATION);
  register_regulatory_screen(B6NEO_SCREEN_REGULATORY);
  register_dc_input_source_screen(B6NEO_SCREEN_DC_INPUT_SOURCE);
  active_screen_id = B6NEO_SCREEN_MAIN_CHARGER;
  push_screen_and_request_transition(active_screen_id);
  return;
}

static void register_charge_setting_screen(b6neo_screen_id_t screen_id)
{
  charge_setting_screen_root = get_screen_container_by_id(screen_id);
  register_screen_callbacks(screen_id, initialize_charge_setting_screen, NULL,
                            clear_charge_setting_screen, ignore_screen_event);
}

static void register_calibrate_screen(b6neo_screen_id_t screen_id)
{
  calibrate_screen_root = get_screen_container_by_id(screen_id);
  register_screen_callbacks(screen_id, initialize_calibrate_screen, NULL,
                            clear_calibrate_screen, ignore_screen_event);
}

static void register_dc_power_screen(b6neo_screen_id_t screen_id)
{
  dc_power_screen_root = get_screen_container_by_id(screen_id);
  register_screen_callbacks(screen_id, initialize_dc_power_screen, NULL,
                            clear_dc_power_screen, ignore_screen_event);
}

/* Register the main charger dashboard as screen 1. */
static void register_main_charger_screen(b6neo_screen_id_t screen_id)
{
  main_charger_screen_root = get_screen_container_by_id(screen_id);
  register_screen_callbacks(screen_id, initialize_main_charger_screen, NULL,
                            clear_main_charger_screen, ignore_screen_event);
}

static void register_cell_monitor_screen(b6neo_screen_id_t screen_id)
{
  cell_monitor_screen_root = get_screen_container_by_id(screen_id);
  register_screen_callbacks(screen_id, initialize_cell_monitor_screen, NULL,
                            clear_cell_monitor_screen, ignore_screen_event);
}

static void register_system_settings_screen(b6neo_screen_id_t screen_id)
{
  system_settings_screen_root = get_screen_container_by_id(screen_id);
  register_screen_callbacks(screen_id, initialize_system_settings_screen, NULL,
                            clear_system_settings_preference_screen, ignore_screen_event);
}

static void register_regulatory_screen(b6neo_screen_id_t screen_id)
{
  regulatory_screen_root = get_screen_container_by_id(screen_id);
  register_screen_callbacks(screen_id, initialize_regulatory_screen, NULL,
                            clear_regulatory_screen, ignore_screen_event);
}

/* 0x0801F004 - Register screen 12 and its callbacks. */
static void register_battery_meter_screen(b6neo_screen_id_t screen_id)
{
  battery_meter_screen_root = get_screen_container_by_id(screen_id);
  register_screen_callbacks(screen_id, initialize_battery_meter_screen, NULL,
                            clear_battery_meter_screen, ignore_screen_event);
}

/* 0x0801F03C - Register screen 8 and its callbacks. */
static void register_factory_settings_screen(b6neo_screen_id_t screen_id)
{
  factory_settings_screen_root = get_screen_container_by_id(screen_id);
  register_screen_callbacks(screen_id, initialize_factory_settings_screen, NULL,
                            clear_factory_settings_screen, ignore_screen_event);
}

static void register_dc_input_source_screen(b6neo_screen_id_t screen_id)
{
  dc_input_source_screen_root = get_screen_container_by_id(screen_id);
  register_screen_callbacks(screen_id, initialize_dc_input_source_screen, NULL,
                            clear_dc_input_source_screen, ignore_screen_event);
}

static void register_voltage_calibration_screen(b6neo_screen_id_t screen_id)
{
  voltage_calibration_screen_root = get_screen_container_by_id(screen_id);
  register_screen_callbacks(screen_id, initialize_voltage_calibration_screen, NULL,
                            clear_voltage_calibration_screen, ignore_screen_event);
}

static void register_system_setting_screen(b6neo_screen_id_t screen_id)
{
  system_setting_screen_root = get_screen_container_by_id(screen_id);
  register_screen_callbacks(screen_id, initialize_system_setting_screen, NULL,
                            clear_system_settings_menu_screen, ignore_screen_event);
}

/* 0x0801F11C - Register screen 7 and its callbacks. */
static void register_task_parameters_screen(b6neo_screen_id_t screen_id)
{
  task_parameters_screen_root = get_screen_container_by_id(screen_id);
  register_screen_callbacks(screen_id, initialize_task_parameters_screen, NULL,
                            clear_task_parameters_screen, ignore_screen_event);
}

/* 0x0801F154 - Register screen 13 and its callbacks. */
static void register_system_upgrade_screen(b6neo_screen_id_t screen_id)
{
  system_upgrade_screen_root = get_screen_container_by_id(screen_id);
  register_screen_callbacks(screen_id, initialize_system_upgrade_screen, NULL,
                            clear_system_upgrade_screen, ignore_screen_event);
}

static void register_system_info_screen(b6neo_screen_id_t screen_id)
{
  system_info_screen_root = get_screen_container_by_id(screen_id);
  register_screen_callbacks(screen_id, initialize_system_info_screen, NULL,
                            clear_system_info_screen, ignore_screen_event);
}

uint32_t push_screen_and_request_transition(b6neo_screen_id_t screen_id)
{
  if ((unsigned int)screen_id >= screen_manager.registration_count ||
      screen_manager.transition_busy ||
      screen_manager.stack_top >= screen_manager.stack_capacity - 1 ||
      screen_manager.stack[screen_manager.stack_top] == screen_id) {
    return 0;
  }

  screen_manager.stack_top++;
  screen_manager.stack[screen_manager.stack_top] = screen_id;
  request_screen_transition(screen_manager.stack[screen_manager.stack_top]);
  return 1;
}

uint32_t pop_screen_and_request_transition(void)
{
  if (screen_manager.transition_busy || screen_manager.stack_top == 0) {
    return 0;
  }

  screen_manager.stack[screen_manager.stack_top] = B6NEO_SCREEN_NONE;
  screen_manager.stack_top--;
  request_screen_transition(screen_manager.stack[screen_manager.stack_top]);
  return 1;
}

/* 0x0801ED74 - Clear the top stack slot and request the screen two entries back. */
uint32_t pop_two_screens_and_request_transition(void)
{
  if (screen_manager.transition_busy || screen_manager.stack_top < 2) {
    return 0;
  }

  screen_manager.stack[screen_manager.stack_top] = B6NEO_SCREEN_NONE;
  screen_manager.stack_top -= 2;
  request_screen_transition(screen_manager.stack[screen_manager.stack_top]);
  return 1;
}

static void allocate_screen_manager_tables(int registration_count, int stack_capacity)
{
  screen_manager.registration_count = (uint8_t)registration_count;
  screen_manager.requested_id = B6NEO_SCREEN_NONE;
  screen_manager.serviced_id = B6NEO_SCREEN_NONE;
  screen_manager.transition_busy = 0;

  screen_manager.registrations = lv_mem_alloc(registration_count * sizeof(screen_registration_t));
  for (b6neo_screen_id_t screen_id = B6NEO_SCREEN_NONE; screen_id < registration_count; screen_id++) {
    clear_screen_registration(screen_id);
  }

  screen_manager.stack_capacity = (uint8_t)stack_capacity;
  screen_manager.stack = (b6neo_screen_id_t *)allocate_aligned_heap_block(
      stack_capacity * sizeof(screen_manager.stack[0]));
  clear_screen_manager_stack();
}

/* Refresh the battery task dashboard. The Done status replaces both large readouts. */
static void refresh_battery_charge_dashboard(uint32_t elapsed_seconds, uint16_t display_current_ma, uint16_t display_voltage_mv)

{
  uint8_t task_mode;
  battery_chemistry_t chemistry;
  bool show_nickel_rest_status;
  
  chemistry = STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
  task_mode = STOCK_PRIMARY_SETTINGS.fields.task.task_mode;
  refresh_dashboard_battery_gauge(*dashboard_charge_percent, stock_charger_runtime->output_mode);
  if (stock_charger_runtime->task_status < CHARGER_TASK_STATUS_COMPLETE) {
    lv_label_set_text_fmt(dashboard->current_label, "%0.2f", display_current_ma / 1000.0f);
    lv_label_set_text_fmt(dashboard->voltage_label, "%0.2f", display_voltage_mv / 1000.0f);
    lv_obj_align(dashboard->current_label,dashboard->current_unit_label,0x11,0xfffffffe,4);
    lv_obj_align(dashboard->voltage_label,dashboard->voltage_unit_label,0x11,0xfffffffe,4);
    lv_obj_set_hidden(dashboard->current_label,0);
    lv_obj_set_hidden(dashboard->voltage_label,0);
    lv_obj_set_hidden(dashboard->current_unit_label,0);
    lv_obj_set_hidden(dashboard->voltage_unit_label,0);
    lv_obj_set_hidden(dashboard->status_label,1);
    lv_obj_set_hidden(*rest_countdown_label,1);
    if (chemistry == BATTERY_CHEMISTRY_NIMH) goto LAB_0801e97e;
    show_nickel_rest_status = chemistry == BATTERY_CHEMISTRY_NICD;
    do {
      if (!show_nickel_rest_status) goto LAB_0801eb40;
LAB_0801e97e:
    } while ((((task_mode != '\x02') && (task_mode != '\x03')) && (show_nickel_rest_status = task_mode == '\x01', !show_nickel_rest_status)) ||
            ((*charger_runtime_ptr_0801ec24 != '\x02' && (show_nickel_rest_status = *charger_runtime_ptr_0801ec24 == '\x04', !show_nickel_rest_status))));
    lv_obj_set_hidden(dashboard->current_label,1);
    lv_obj_set_hidden(dashboard->voltage_label,1);
    lv_obj_set_hidden(dashboard->current_unit_label,1);
    lv_obj_set_hidden(dashboard->voltage_unit_label,1);
    lv_obj_set_hidden(dashboard->status_label,0);
    if (STOCK_SECONDARY_SETTINGS.fields.language_index < 5) {
      lv_obj_align(dashboard->status_label,dashboard->voltage_current_panel,8,0xfffffff1,0xfffffffe);
      lv_label_set_text(dashboard->status_label,*(undefined4 *)(localized_rest_status_table_addr_0801ec40 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4)
                  );
    }
    else if (STOCK_SECONDARY_SETTINGS.fields.language_index == '\x05') {
      lv_obj_align(dashboard->status_label,dashboard->voltage_current_panel,8,0xfffffffc,0xfffffffe);
      lv_label_set_text(dashboard->status_label,*(undefined4 *)(localized_rest_status_table_addr_0801ec40 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4)
                  );
    }
    lv_obj_set_hidden(*rest_countdown_label,0);
    lv_label_set_text_fmt(*rest_countdown_label,s__02d__02d_0801ec44,
                 (int)((uint)STOCK_PRIMARY_SETTINGS.fields.cycle_delay_minutes * 0x3c -
                      (uint)stock_charger_runtime->nickel_rest_elapsed_seconds) / 0x3c,
                 (int)((uint)STOCK_PRIMARY_SETTINGS.fields.cycle_delay_minutes * 0x3c -
                      (uint)stock_charger_runtime->nickel_rest_elapsed_seconds) % 0x3c);
  }
  /* Terminal display state. Hide the V and A numbers and their unit labels.
   * Show the localized Done label in slot 10 in their place.
   * The footer values and task header continue through the common update below. */
  else if (stock_charger_runtime->task_status >= CHARGER_TASK_STATUS_COMPLETE) {
    lv_obj_set_hidden(dashboard->current_label,1);
    lv_obj_set_hidden(dashboard->voltage_label,1);
    lv_obj_set_hidden(dashboard->current_unit_label,1);
    lv_obj_set_hidden(dashboard->voltage_unit_label,1);
    lv_obj_set_hidden(dashboard->status_label,0);
    if (STOCK_SECONDARY_SETTINGS.fields.language_index < 5) {
      lv_obj_align(dashboard->status_label,dashboard->voltage_current_panel,8,0xfffffff1,0);
      lv_label_set_text(dashboard->status_label,*(undefined4 *)(localized_done_status_table_addr_0801ec50 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4)
                  );
    }
    else if (STOCK_SECONDARY_SETTINGS.fields.language_index == '\x05') {
      lv_obj_align(dashboard->status_label,dashboard->voltage_current_panel,8,0xfffffff8,0);
      lv_obj_set_style(dashboard->status_label, DAT_0801ec54);
      lv_label_set_text(dashboard->status_label,*(undefined4 *)(localized_done_status_table_addr_0801ec50 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4)
                  );
    }
    lv_obj_set_hidden(*rest_countdown_label,1);
  }
LAB_0801eb40:
  lv_label_set_text_fmt(dashboard->capacity_label,"%d",stock_charger_runtime->displayed_capacity_mah);
  lv_obj_align(dashboard->capacity_unit_label,dashboard->capacity_label,0x14,2,0xfffffffe);
  lv_label_set_text_fmt(dashboard->power_label, "%d", (int)*dashboard_power_w);
  lv_label_set_text_fmt(dashboard->energy_label, "%0.1fWh", *dashboard_energy_wh);
  if (STOCK_DASHBOARD_SHOW_CYCLE_COUNT == 0) {
    lv_label_set_text_fmt(dashboard->elapsed_or_cycle_label,s__02d__02d__02d_0801ec70,elapsed_seconds / 0xe10,
                 (elapsed_seconds % 0xe10) / 0x3c,elapsed_seconds % 0x3c);
  }
  else {
    lv_label_set_text_fmt(dashboard->elapsed_or_cycle_label,s_Cycle__d___d_0801ec80,STOCK_PRIMARY_SETTINGS.fields.cycle_count,
                 stock_charger_runtime->completed_nickel_cycles);
  }
  select_localized_task_mode_table();
  lv_label_set_text_fmt(*dashboard_title_label,s__s__dS__s_0801ec97 + 1,
               *(undefined4 *)(_DAT_0801ec94 + (uint)STOCK_PRIMARY_SETTINGS.fields.task.chemistry * 4),
               STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells,
               *(undefined4 *)
                (*DAT_0801ec90 + (uint)STOCK_PRIMARY_SETTINGS.fields.task.chemistry * 0x14 +
                (uint)STOCK_PRIMARY_SETTINGS.fields.task.task_mode * 4));
  return;
}

/* 0x0801D3C0 - Draw a warning glyph and localized fault text over the dashboard.
 * Uses the same error table as charge start. Includes input-voltage messages. Manual p. 29. */
lv_obj_t *build_main_screen_fault_overlay(lv_obj_t *parent, uint32_t accent_rgb565, int fault_code)

{
  lv_obj_t *fault_overlay;
  undefined4 cutoff_mv_as_float_bits;
  
  fault_overlay = lv_obj_create(parent,0);
  main_fault_labels->icon_label = lv_label_create(fault_overlay, NULL);
  main_fault_labels->message_label = lv_label_create(fault_overlay, NULL);
  lv_obj_t *warning_icon = main_fault_labels->icon_label;
  lv_obj_t *warning_text = main_fault_labels->message_label;
  init_main_screen_fault_overlay_styles((uint16_t)accent_rgb565, (uintptr_t)warning_icon_font);
  lv_obj_set_width(fault_overlay,0xa0);
  lv_obj_set_height(fault_overlay,99);
  lv_obj_set_style(fault_overlay,main_fault_panel_style);
  lv_obj_align(fault_overlay,parent,0,0,0);
  lv_label_set_align(warning_icon,0);
  lv_obj_set_style(warning_icon, main_fault_icon_style);
  lv_label_set_text(warning_icon,main_fault_icon_glyph_0801d5e4);
  lv_obj_align(warning_icon,fault_overlay,2,0,10);
  lv_label_set_long_mode(warning_text,1);
  lv_obj_set_size(warning_text,0x8c,0);
  lv_label_set_align(warning_text,1);
  lv_obj_set_style(warning_text, main_fault_text_style);
  if (fault_code < 0x1e) {
    if (fault_code < 0x17) {
      lv_label_set_text(warning_text,
                   *(undefined4 *)
                    (localized_charger_fault_table_addr_0801d5f0 + STOCK_SECONDARY_SETTINGS.fields.language_index * 0x60 + (fault_code + -1) * 4));
    }
    else if (fault_code == 0x17) {
      if (STOCK_SECONDARY_SETTINGS.fields.language_index == '\0') {
        cutoff_mv_as_float_bits = uint32_to_float32(STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv);
        soft_float32_divide(cutoff_mv_as_float_bits,DAT_0801d5f8);
        float32_to_float64();
        lv_label_set_text_fmt(warning_text,s__s__0_1fV_0801d5fc,
                     *(undefined4 *)(localized_charger_fault_table_addr_0801d5f0 + STOCK_SECONDARY_SETTINGS.fields.language_index * 0x60 + 0x58));
      }
      else {
        cutoff_mv_as_float_bits = uint32_to_float32(STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv);
        soft_float32_divide(cutoff_mv_as_float_bits,DAT_0801d5f8);
        float32_to_float64();
        lv_label_set_text_fmt(warning_text,s__s_0_1fV_0801d608,
                     *(undefined4 *)(localized_charger_fault_table_addr_0801d5f0 + STOCK_SECONDARY_SETTINGS.fields.language_index * 0x60 + 0x58));
      }
    }
    else if (((STOCK_SECONDARY_SETTINGS.fields.language_index == '\0') || (STOCK_SECONDARY_SETTINGS.fields.language_index == '\x04')) ||
            (STOCK_SECONDARY_SETTINGS.fields.language_index == '\x05')) {
      lv_label_set_text_fmt(warning_text,s__s__0_1fV_0801d5fc,
                   *(undefined4 *)
                    (localized_charger_fault_table_addr_0801d5f0 + STOCK_SECONDARY_SETTINGS.fields.language_index * 0x60 + (fault_code + -1) * 4));
    }
    else {
      lv_label_set_text_fmt(warning_text,s__s_0_1fV_0801d608,
                   *(undefined4 *)
                    (localized_charger_fault_table_addr_0801d5f0 + STOCK_SECONDARY_SETTINGS.fields.language_index * 0x60 + (fault_code + -1) * 4));
    }
  }
  else if (fault_code == 0x1e) {
    lv_label_set_text(warning_text,s_<_Supply_Voltage__0801d616 + 2);
  }
  lv_obj_align(warning_text,fault_overlay,1,8,0x32);
  lv_obj_set_auto_realign(warning_text,1);
  return fault_overlay;
}

/* The Batt IR page pictured on manual p. 25 is part of this screen. It shares the cell grid with voltage mode. */
static void build_cell_monitor_screen(lv_obj_t *screen)

{
  lv_obj_t *header;
  undefined4 millivolts_as_float_bits;
  lv_obj_t *panel;
  lv_obj_t *label;
  int dc_power_mode;
  uint cycle_row;
  undefined8 volts_as_double_bits;
  undefined2 label_rgb565;
  undefined2 panel_gradient_rgb565;
  undefined2 panel_main_rgb565;
  undefined2 header_gradient_rgb565;
  undefined2 header_main_rgb565;
  
  lv_style_copy(DAT_0801d07c,DAT_0801d078);
  header_main_rgb565 = (undefined2)*DAT_0801d080;
  *(undefined2 *)(DAT_0801d07c + 2) = header_main_rgb565;
  header_gradient_rgb565 = (undefined2)DAT_0801d080[1];
  *(undefined2 *)(DAT_0801d07c + 4) = header_gradient_rgb565;
  lv_style_copy(DAT_0801d084,DAT_0801d078);
  panel_main_rgb565 = (undefined2)DAT_0801d080[2];
  *(undefined2 *)(DAT_0801d084 + 2) = panel_main_rgb565;
  panel_gradient_rgb565 = (undefined2)DAT_0801d080[3];
  *(undefined2 *)(DAT_0801d084 + 4) = panel_gradient_rgb565;
  lv_style_copy(DAT_0801d08c,DAT_0801d088);
  *(undefined4 *)(DAT_0801d08c + 0x24) = DAT_0801d090;
  label_rgb565 = (undefined2)DAT_0801d080[4];
  *(undefined2 *)(DAT_0801d08c + 0x20) = label_rgb565;
  header = lv_obj_create(screen,0);
  lv_obj_set_style(header,DAT_0801d07c);
  lv_obj_set_size(header,0xa0,0x1b);
  lv_obj_align(header,screen,1,0,0);
  panel = lv_obj_create(screen,0);
  lv_obj_set_style(panel,DAT_0801d07c);
  lv_obj_set_size(panel,0xa0,99);
  lv_obj_align(panel,screen,5,0,0);
  label = lv_label_create(header,0);
  cell_monitor_header->title_label = label;
  lv_obj_set_style(cell_monitor_header->title_label, DAT_0801d08c);
  select_localized_task_mode_table();
  if (cell_monitor_cycle_layout == 0) {
    lv_label_set_text_fmt(cell_monitor_header->title_label,&DAT_0801d0a8,
                 *(undefined4 *)
                  (literal_cell_monitor_title_table_ptr + STOCK_SECONDARY_SETTINGS.fields.language_index * 8 + (uint)cell_monitor_page * 4));
    lv_obj_align(cell_monitor_header->title_label,header,7,10,0);
    label = lv_label_create(header,cell_monitor_header->title_label);
    cell_monitor_header->units_label = label;
    if (cell_monitor_page == CELL_MONITOR_VALUES_PRIMARY) {
      lv_label_set_text(cell_monitor_header->units_label,&DAT_0801d0b0);
    }
    else {
      lv_label_set_text(cell_monitor_header->units_label,&DAT_0801d0b4);
    }
    lv_obj_align(cell_monitor_header->units_label,header,8,0xfffffff6,0);
    cell_monitor_header->panel = header;
    update_cellmonitor_screen(panel, cell_monitor_header->title_label);
  }
  else {
    lv_label_set_text(cell_monitor_header->title_label,&DAT_0801d0c0);
    lv_obj_align(cell_monitor_header->title_label,header,7,10,0);
    label = lv_label_create(header,cell_monitor_header->title_label);
    cell_monitor_header->units_label = label;
    if (cell_monitor_page == CELL_MONITOR_VALUES_PRIMARY) {
      lv_label_set_text(cell_monitor_header->units_label,&DAT_0801d0c4);
    }
    else {
      lv_label_set_text(cell_monitor_header->units_label,s_HH_MM_0801d0c8);
    }
    lv_obj_align(cell_monitor_header->units_label,header,8,0xffffffea,0);
    cell_monitor_header->panel = header;
    build_cell_monitor_cycle_columns(panel,cell_monitor_charge_cycle_labels,cell_monitor_discharge_cycle_labels,cell_monitor_header->title_label);
  }
  build_cell_monitor_input_supply_labels(panel);
  if (input_transition_state == INPUT_TRANSITION_ENTERING_BALANCE_MONITOR) {
    cell_monitor_cycle_layout = 0;
    cell_monitor_page = CELL_MONITOR_VALUES_PRIMARY;
    input_transition_state = INPUT_TRANSITION_BALANCE_MONITOR_ACTIVE;
  }
  else if (((((STOCK_PRIMARY_SETTINGS.fields.task.chemistry == 4) || (STOCK_PRIMARY_SETTINGS.fields.task.chemistry == 5)) &&
            (STOCK_PRIMARY_SETTINGS.fields.task.task_mode != 2)) && (STOCK_PRIMARY_SETTINGS.fields.task.task_mode != 3))
          || (STOCK_PRIMARY_SETTINGS.fields.task.chemistry == 6)) {
    cell_monitor_page = CELL_MONITOR_INPUT_SUPPLY;
    for (cycle_row = 0; cycle_row < 5; cycle_row = cycle_row + 1 & 0xff) {
      lv_label_set_text(cell_monitor_charge_cycle_labels[cycle_row],&DAT_0801d0c0);
      lv_label_set_text(cell_monitor_discharge_cycle_labels[cycle_row],&DAT_0801d0c0);
    }
    lv_label_set_text(cell_monitor_header->units_label,&DAT_0801d0e0);
    if (*_DAT_0801d0e4 == '\0') {
      lv_label_set_text_fmt(cell_monitor_header->title_label,s_DC__s_0801d104,
                   *(undefined4 *)(_DAT_0801d0f4 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
      lv_label_set_text_fmt(cell_monitor_input_captions[0],&DAT_0801d0a8,
                   dc_power_voltage_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
      lv_label_set_text_fmt(cell_monitor_input_captions[1],&DAT_0801d0a8,
                   *(undefined4 *)(DAT_0801d114 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
      lv_label_set_text(cell_monitor_input_captions[2],&DAT_0801d0e0);
      millivolts_as_float_bits = uint32_to_float32(stock_charger_input_status->input_voltage_mv);
      soft_float32_divide(millivolts_as_float_bits,DAT_0801d11c);
      volts_as_double_bits = float32_to_float64();
      lv_label_set_text_fmt(cell_monitor_input_values[0],s__0_2fV_0801d124,(int)volts_as_double_bits,(int)((ulonglong)volts_as_double_bits >> 0x20));
      millivolts_as_float_bits = uint32_to_float32(STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv);
      soft_float32_divide(millivolts_as_float_bits,DAT_0801d11c);
      volts_as_double_bits = float32_to_float64();
      lv_label_set_text_fmt(cell_monitor_input_values[1],s__0_2fV_0801d124,(int)volts_as_double_bits,(int)((ulonglong)volts_as_double_bits >> 0x20));
      lv_label_set_text(cell_monitor_input_values[2],&DAT_0801d0e0);
    }
    else {
      if (STOCK_SECONDARY_SETTINGS.fields.language_index == '\x02') {
        lv_label_set_text_fmt(cell_monitor_header->title_label,s_USB_C_PD__0801d0e7 + 1);
      }
      else {
        lv_label_set_text_fmt(cell_monitor_header->title_label,s_USB_C_PD__s_0801d0f7 + 1,
                     *(undefined4 *)(_DAT_0801d0f4 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
      }
      refresh_usb_pd_contract_display();
    }
  }
  dc_power_mode = is_dc_power_mode();
  if (dc_power_mode != 0) {
    cell_monitor_page = CELL_MONITOR_INPUT_SUPPLY;
    if (cell_monitor_cycle_layout == 0) {
      refresh_cell_monitor_measurements_or_input_view();
    }
    else {
      refresh_cell_monitor_cycle_or_input_view();
    }
  }
  cell_monitor_update_task = lv_task_create(cell_monitor_refresh_task, TELEMETRY_REFRESH_PERIOD_MS,
                                            LV_TASK_PRIO_MID, NULL);
  if (cell_monitor_cycle_layout == 0) {
    refresh_cell_monitor_measurements_or_input_view();
  }
  else {
    refresh_cell_monitor_cycle_or_input_view();
  }
  return;
}

static void create_screen_containers(void)
{
  for (b6neo_screen_id_t screen_id = B6NEO_SCREEN_NONE; screen_id < B6NEO_SCREEN_COUNT; screen_id++) {
    screen_container_t *container = &screen_containers[screen_id];
    container->root = lv_cont_create(lv_scr_act(), NULL);
    lv_coord_t height = get_active_screen_height();
    lv_coord_t width = get_active_screen_width();
    lv_obj_set_size(container->root, width, height);
    lv_obj_align(container->root, NULL, LV_ALIGN_CENTER, 0, 0);
    lv_cont_set_fit4(container->root, 0, 0, 0, 0);

    /* Stock lv_style_plain at 0x20004084 and RGB565 at 0x0805809C. */
    lv_style_copy(&container->style, &lv_style_plain);
    container->style.body.main_color.full = 0xffff;
    container->style.body.grad_color = container->style.body.main_color;
    lv_obj_set_style(container->root, &container->style);
  }
}

static lv_obj_t *get_screen_container_by_id(b6neo_screen_id_t screen_id)
{
  if ((unsigned int)screen_id >= B6NEO_SCREEN_COUNT) {
    return NULL;
  }
  return screen_containers[screen_id].root;
}

/* 0x0800D14C - Set the active chemistry-by-task name table for the current UI language. */
void select_localized_task_mode_table(void)

{
  switch(STOCK_SECONDARY_SETTINGS.fields.language_index) {
  case 0:
    *localized_task_mode_table_slot_0800d19c = DAT_0800d198;
    break;
  case 1:
    *localized_task_mode_table_slot_0800d19c = DAT_0800d1a0;
    break;
  case 2:
    *localized_task_mode_table_slot_0800d19c = DAT_0800d1a4;
    break;
  case 3:
    *localized_task_mode_table_slot_0800d19c = DAT_0800d1a8;
    break;
  case 4:
    *localized_task_mode_table_slot_0800d19c = DAT_0800d1ac;
    break;
  case 5:
    *localized_task_mode_table_slot_0800d19c = DAT_0800d1b0;
  }
  return;
}

void build_charge_setting_screen(lv_obj_t *screen)

{
  int source_style_address;
  lv_obj_t *panel;
  lv_obj_t *menu_panel;
  lv_obj_t *label;
  uint row_index;
  undefined2 panel_gradient_rgb565;
  undefined2 panel_main_rgb565;
  undefined2 header_gradient_rgb565;
  undefined2 header_main_rgb565;
  undefined2 row_highlight_rgb565;
  undefined2 condition_rgb565;
  undefined2 value_rgb565;
  undefined2 title_rgb565;

  lv_style_copy(DAT_0800d6cc,DAT_0800d6c8);
  *(undefined4 *)(DAT_0800d6cc + 0x24) = DAT_0800d6d0;
  source_style_address = DAT_0800d6cc;
  title_rgb565 = (undefined2)*DAT_0800d6d4;
  *(undefined2 *)(DAT_0800d6cc + 0x20) = title_rgb565;
  lv_style_copy(DAT_0800d6d8,source_style_address);
  value_rgb565 = (undefined2)DAT_0800d6d4[1];
  *(undefined2 *)(DAT_0800d6d8 + 0x20) = value_rgb565;
  lv_style_copy(stock_condition_value_label_style,DAT_0800d6cc);
  condition_rgb565 = (undefined2)DAT_0800d6d4[2];
  stock_condition_value_label_style->text.color.full = condition_rgb565;
  lv_style_copy(&charge_setting_highlight_styles[0], DAT_0800d6cc);
  row_highlight_rgb565 = (undefined2)DAT_0800d6d4[3];
  charge_setting_highlight_styles[0].body.main_color.full = row_highlight_rgb565;
  charge_setting_highlight_styles[0].body.grad_color = charge_setting_highlight_styles[0].body.main_color;
  charge_setting_highlight_styles[0].body.opa = LV_OPA_TRANSP;
  for (row_index = 1; row_index < 10; row_index = row_index + 1 & 0xff) {
    lv_style_copy(&charge_setting_highlight_styles[row_index], &charge_setting_highlight_styles[0]);
  }
  lv_style_copy(DAT_0800d6e4,DAT_0800d6c8);
  header_main_rgb565 = (undefined2)DAT_0800d6d4[4];
  *(undefined2 *)(DAT_0800d6e4 + 2) = header_main_rgb565;
  source_style_address = DAT_0800d6e4;
  header_gradient_rgb565 = (undefined2)DAT_0800d6d4[5];
  *(undefined2 *)(DAT_0800d6e4 + 4) = header_gradient_rgb565;
  *(undefined4 *)(source_style_address + 0x24) = DAT_0800d6d0;
  lv_style_copy(DAT_0800d6e8,source_style_address);
  panel_main_rgb565 = (undefined2)DAT_0800d6d4[6];
  *(undefined2 *)(DAT_0800d6e8 + 2) = panel_main_rgb565;
  panel_gradient_rgb565 = (undefined2)DAT_0800d6d4[7];
  *(undefined2 *)(DAT_0800d6e8 + 4) = panel_gradient_rgb565;
  initialize_menu_roller_styles(DAT_0800d6d0);
  panel = lv_obj_create(screen,0);
  lv_obj_set_style(panel,DAT_0800d6e4);
  lv_obj_set_size(panel,0xa0,0x1a);
  lv_obj_align(panel,screen,1,0,0);
  menu_panel = lv_obj_create(screen,0);
  lv_obj_set_style(menu_panel,DAT_0800d6e8);
  lv_obj_set_size(menu_panel,0xa0,100);
  lv_obj_align(menu_panel,screen,5,0,0);
  label = lv_label_create(panel,0);
  lv_obj_set_style(label, DAT_0800d6cc);
  lv_label_set_text(label,*(undefined4 *)(literal_charge_setting_title_table_ptr + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
  lv_obj_align(label,panel,7,5,0);
  build_charge_setting_menu(menu_panel);
  refresh_charge_setting_row_opacity();
  if ((stock_charge_setting_widgets->editor_id != 0) && (stock_charge_setting_widgets->editor_id < 10)) {
    lv_list_set_btn_selected(stock_charge_setting_widgets->list,stock_charge_setting_rows[stock_charge_setting_widgets->editor_id - 1]);
    stock_charge_setting_widgets->editor_id = 0;
  }
  return;
}

static void refresh_dashboard_battery_gauge(uint8_t charge_percent, charger_output_mode_t output_mode)

{
  battery_gauge.blink_visible = STOCK_PRIMARY_SETTINGS.fields.task.chemistry > BATTERY_CHEMISTRY_LIHV ||
                              !battery_gauge.blink_visible;
  if (output_mode != CHARGER_OUTPUT_IDLE) {
    if (output_mode == CHARGER_OUTPUT_CHARGE) {
      set_dashboard_battery_gauge_colors(0xFFFFu);
    }
    else if (output_mode == CHARGER_OUTPUT_DISCHARGE) {
      set_dashboard_battery_gauge_colors(0xF800u);
    }
  }
  if (charge_percent == 0) {
    set_battery_gauge_bar_opacity(1, LV_OPA_TRANSP);
    set_battery_gauge_bar_opacity(2, LV_OPA_TRANSP);
    set_battery_gauge_bar_opacity(0, LV_OPA_TRANSP);
    if (output_mode == CHARGER_OUTPUT_IDLE) {
      set_battery_gauge_bar_opacity(3, LV_OPA_TRANSP);
    }
    else if (!battery_gauge.blink_visible) {
      set_battery_gauge_bar_opacity(3, LV_OPA_TRANSP);
    }
    else {
      set_battery_gauge_bar_opacity(3, LV_OPA_COVER);
    }
  }
  else if (charge_percent <= 25) {
    set_battery_gauge_bar_opacity(1, LV_OPA_TRANSP);
    set_battery_gauge_bar_opacity(2, LV_OPA_TRANSP);
    set_battery_gauge_bar_opacity(0, LV_OPA_TRANSP);
    if (output_mode == CHARGER_OUTPUT_IDLE) {
      set_battery_gauge_bar_opacity(3, LV_OPA_COVER);
    }
    else if (!battery_gauge.blink_visible) {
      set_battery_gauge_bar_opacity(3, LV_OPA_TRANSP);
    }
    else {
      set_battery_gauge_bar_opacity(3, LV_OPA_COVER);
    }
  }
  else if (charge_percent <= 50) {
    set_battery_gauge_bar_opacity(3, LV_OPA_COVER);
    set_battery_gauge_bar_opacity(1, LV_OPA_TRANSP);
    set_battery_gauge_bar_opacity(0, LV_OPA_TRANSP);
    if (output_mode == CHARGER_OUTPUT_IDLE) {
      set_battery_gauge_bar_opacity(2, LV_OPA_COVER);
    }
    else if (!battery_gauge.blink_visible) {
      set_battery_gauge_bar_opacity(2, LV_OPA_TRANSP);
    }
    else {
      set_battery_gauge_bar_opacity(2, LV_OPA_COVER);
    }
  }
  else if (charge_percent <= 75) {
    set_battery_gauge_bar_opacity(2, LV_OPA_COVER);
    set_battery_gauge_bar_opacity(3, LV_OPA_COVER);
    set_battery_gauge_bar_opacity(0, LV_OPA_TRANSP);
    if (output_mode == CHARGER_OUTPUT_IDLE) {
      set_battery_gauge_bar_opacity(1, LV_OPA_COVER);
    }
    else if (!battery_gauge.blink_visible) {
      set_battery_gauge_bar_opacity(1, LV_OPA_TRANSP);
    }
    else {
      set_battery_gauge_bar_opacity(1, LV_OPA_COVER);
    }
  }
  else if (charge_percent <= 100) {
    set_battery_gauge_bar_opacity(3, LV_OPA_COVER);
    set_battery_gauge_bar_opacity(2, LV_OPA_COVER);
    set_battery_gauge_bar_opacity(1, LV_OPA_COVER);
    if (output_mode == CHARGER_OUTPUT_IDLE) {
      set_battery_gauge_bar_opacity(0, LV_OPA_COVER);
    }
    else if (stock_charger_runtime->task_status == CHARGER_TASK_STATUS_COMPLETE) {
      set_battery_gauge_bar_opacity(0, LV_OPA_COVER);
    }
    else if (!battery_gauge.blink_visible) {
      set_battery_gauge_bar_opacity(0, LV_OPA_TRANSP);
    }
    else {
      set_battery_gauge_bar_opacity(0, LV_OPA_COVER);
    }
  }
  return;
}

/* 0x0800D94C - Build the localized message box used when Start rejects a battery task. Manual p. 29 lists examples. */
lv_obj_t *build_charge_start_fault_dialog(lv_obj_t *parent)

{
  lv_obj_t *message_box;
  charger_fault_code_t fault_code = CHARGER_FAULT_NONE;

  init_charge_start_fault_dialog_style();
  message_box = lv_mbox_create(parent,0);
  lv_mbox_set_recolor(message_box, true);
  if (stock_charger_input_status->fault_code == 0) {
    if (stock_charger_control->fault_code != 0) {
      fault_code = (uint)stock_charger_control->fault_code;
    }
  }
  else {
    fault_code = (uint)stock_charger_input_status->fault_code;
  }
  if (fault_code != CHARGER_FAULT_NONE) {
    lv_mbox_set_text(message_box, *(undefined4 *)(localized_charger_fault_table_addr_0800d9dc +
                     STOCK_SECONDARY_SETTINGS.fields.language_index * 0x60 + (fault_code - 1) * 4));
  }
  lv_obj_set_width(message_box,0x96);
  lv_obj_set_height(message_box,100);
  lv_obj_align(message_box,parent,0,0,0);
  lv_obj_set_event_cb(message_box,charge_start_fault_event_cb);
  lv_mbox_set_style(message_box,0,charge_start_fault_box_style);
  return message_box;
}

void update_charge_setting_row_visibility(void)

{
  const battery_chemistry_t chemistry = STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
  const uint8_t task_mode = STOCK_PRIMARY_SETTINGS.fields.task.task_mode;
  for (unsigned row_index = CHARGE_SETTING_ROW_CYCLE_COUNT; row_index <= CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF; ++row_index) {
    charge_setting_row_visible[row_index] = 0;
  }
  if (chemistry <= BATTERY_CHEMISTRY_LIHV) {
    if (task_mode != LITHIUM_TASK_DISCHARGE) {
      charge_setting_row_visible[CHARGE_SETTING_ROW_CHARGE_CURRENT] = 1;
    }
    if ((task_mode == LITHIUM_TASK_STORAGE) || (task_mode == LITHIUM_TASK_DISCHARGE)) {
      charge_setting_row_visible[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] = 1;
    }
  }
  else if (chemistry < BATTERY_CHEMISTRY_LEAD_ACID) {
    if (task_mode != NICKEL_TASK_DISCHARGE) {
      charge_setting_row_visible[CHARGE_SETTING_ROW_CHARGE_CURRENT] = 1;
    }
    if (((task_mode == NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE) || (task_mode == NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE)) || (task_mode == NICKEL_TASK_DISCHARGE)) {
      charge_setting_row_visible[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] = 1;
    }
    if ((task_mode == NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE) || (task_mode == NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE)) {
      charge_setting_row_visible[CHARGE_SETTING_ROW_CYCLE_COUNT] = 1;
    }
    if (((task_mode == NICKEL_TASK_REPEAK) || (task_mode == NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE)) || (task_mode == NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE)) {
      charge_setting_row_visible[CHARGE_SETTING_ROW_CYCLE_DELAY] = 1;
    }
    charge_setting_row_visible[CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF] = 0;
  }
  else if (task_mode == LEAD_ACID_TASK_DISCHARGE) {
    charge_setting_row_visible[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] = 1;
  }
  else {
    charge_setting_row_visible[CHARGE_SETTING_ROW_CHARGE_CURRENT] = 1;
  }
  return;
}

/* Build the idle/charging dashboard with battery header, volts, amps, watts, mAh, Wh and time.
 * The same screen switches to the DC Power readout and Set row. Manual pp. 13 and 23-24. */
void build_main_charger_screen(lv_obj_t *screen)

{
  lv_obj_t *header;
  lv_obj_t *dashboard_widget;
  lv_obj_t *label;
  int badge_style_address;
  undefined2 badge_text_rgb565;
  undefined2 badge_border_rgb565;
  undefined2 badge_background_rgb565;
  undefined2 numeric_readout_rgb565;
  undefined2 title_rgb565;
  undefined2 unit_label_rgb565;
  undefined2 panel_gradient_rgb565;
  undefined2 panel_main_rgb565;

  lv_style_copy(DAT_0800e6c8,DAT_0800e6c4);
  panel_main_rgb565 = (undefined2)*DAT_0800e6cc;
  *(undefined2 *)(DAT_0800e6c8 + 2) = panel_main_rgb565;
  panel_gradient_rgb565 = (undefined2)DAT_0800e6cc[1];
  *(undefined2 *)(DAT_0800e6c8 + 4) = panel_gradient_rgb565;
  lv_style_copy(DAT_0800e6d0,DAT_0800e6c4);
  *(undefined4 *)(DAT_0800e6d0 + 0x24) = DAT_0800e6d4;
  unit_label_rgb565 = (undefined2)DAT_0800e6cc[2];
  *(undefined2 *)(DAT_0800e6d0 + 0x20) = unit_label_rgb565;
  lv_style_copy(DAT_0800e6dc,DAT_0800e6d8);
  *(undefined4 *)(DAT_0800e6dc + 0x24) = DAT_0800e6e0;
  title_rgb565 = (undefined2)DAT_0800e6cc[3];
  *(undefined2 *)(DAT_0800e6dc + 0x20) = title_rgb565;
  lv_style_copy(DAT_0800e6e4,DAT_0800e6d0);
  *(undefined4 *)(DAT_0800e6e4 + 0x24) = DAT_0800e6e8;
  numeric_readout_rgb565 = (undefined2)DAT_0800e6cc[4];
  *(undefined2 *)(DAT_0800e6e4 + 0x20) = numeric_readout_rgb565;
  header = lv_obj_create(screen,0);
  lv_obj_set_style(header,DAT_0800e6c8);
  lv_obj_set_size(header,0xa0,0x1b);
  lv_obj_align(header,screen,1,0,0);
  lv_style_copy(dc_power_cc_cv_style_addr_0800e6ec,DAT_0800e6c4);
  badge_style_address = dc_power_cc_cv_style_addr_0800e6ec;
  badge_background_rgb565 = (undefined2)DAT_0800e6cc[5];
  *(undefined2 *)(dc_power_cc_cv_style_addr_0800e6ec + 2) = badge_background_rgb565;
  *(undefined2 *)(badge_style_address + 4) = *(undefined2 *)(badge_style_address + 2);
  *(undefined1 *)(badge_style_address + 8) = 0xff;
  *(undefined2 *)(badge_style_address + 6) = 4;
  *(undefined2 *)(badge_style_address + 0x16) = 3;
  *(undefined2 *)(badge_style_address + 0x18) = 3;
  badge_style_address = dc_power_cc_cv_style_addr_0800e6ec;
  badge_border_rgb565 = (undefined2)DAT_0800e6cc[6];
  *(undefined2 *)(dc_power_cc_cv_style_addr_0800e6ec + 10) = badge_border_rgb565;
  *(undefined1 *)(badge_style_address + 0xe) = 0xf;
  *(undefined2 *)(badge_style_address + 0xc) = 2;
  *(undefined1 *)(badge_style_address + 0xf) = 0xff;
  badge_style_address = dc_power_cc_cv_style_addr_0800e6ec;
  badge_text_rgb565 = (undefined2)DAT_0800e6cc[7];
  *(undefined2 *)(dc_power_cc_cv_style_addr_0800e6ec + 0x20) = badge_text_rgb565;
  *(undefined4 *)(badge_style_address + 0x24) = DAT_0800e6e0;
  dashboard_widget = lv_label_create(header,0);
  *dc_power_regulation_badge = dashboard_widget;
  lv_label_set_long_mode(*dc_power_regulation_badge,1);
  lv_obj_set_size(*dc_power_regulation_badge,0x1e,0x12);
  badge_style_address = dc_power_cc_cv_style_addr_0800e6ec;
  if (*dc_power_cv_selected == '\0') {
    *(short *)(dc_power_cc_cv_style_addr_0800e6ec + 2) = (short)DAT_0800e6cc[8];
    *(undefined2 *)(badge_style_address + 4) = *(undefined2 *)(badge_style_address + 2);
    lv_obj_refresh_style(*dc_power_regulation_badge);
    lv_label_set_text(*dc_power_regulation_badge,&DAT_0800e6f8);
  }
  else {
    *(short *)(dc_power_cc_cv_style_addr_0800e6ec + 2) = (short)DAT_0800e6cc[9];
    *(undefined2 *)(badge_style_address + 4) = *(undefined2 *)(badge_style_address + 2);
    lv_obj_refresh_style(*dc_power_regulation_badge);
    lv_label_set_text(*dc_power_regulation_badge,&DAT_0800e6fc);
  }
  lv_obj_set_style(*dc_power_regulation_badge, dc_power_cc_cv_style_addr_0800e6ec);
  lv_obj_align(*dc_power_regulation_badge,header,8,0xfffffffb,0);
  lv_label_set_body_draw(*dc_power_regulation_badge,1);
  lv_label_set_align(*dc_power_regulation_badge,1);
  lv_obj_set_hidden(*dc_power_regulation_badge,1);
  dashboard_widget = lv_obj_create(screen,0);
  lv_obj_set_style(dashboard_widget,DAT_0800e6c8);
  lv_obj_set_size(dashboard_widget,0xa0,99);
  lv_obj_align(dashboard_widget,screen,5,0,0);
  build_main_battery_icon(dashboard_widget, DAT_0800e6cc[10]);
  label = lv_label_create(header,0);
  *dashboard_title_label = label;
  lv_obj_set_style(*dashboard_title_label, DAT_0800e6dc);
  select_localized_task_mode_table();
  lv_label_set_text_fmt(*dashboard_title_label,s__s__dS__s_0800e717 + 1,
               *(undefined4 *)(_DAT_0800e714 + (uint)STOCK_PRIMARY_SETTINGS.fields.task.chemistry * 4),
               STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells,
               *(undefined4 *)
                (*DAT_0800e710 + (uint)STOCK_PRIMARY_SETTINGS.fields.task.chemistry * 0x14 +
                (uint)STOCK_PRIMARY_SETTINGS.fields.task.task_mode * 4));
  if (STOCK_SECONDARY_SETTINGS.fields.language_index == '\x02') {
    lv_obj_align(*dashboard_title_label,header,7,2,0);
  }
  else {
    lv_obj_align(*dashboard_title_label,header,7,10,0);
  }
  dashboard->voltage_current_panel = battery_gauge.panel;
  update_charging_screen(dashboard_widget);
  if (get_dashboard_output_direction() == CHARGER_OUTPUT_DISCHARGE) {
    set_dashboard_battery_gauge_colors(DAT_0800e6cc[0xb]);
  }
  refresh_main_charger_readouts();
  lv_task_t *dashboard_refresh_task = lv_task_create(main_charger_screen_refresh_task, 250, LV_TASK_PRIO_MID, NULL);
  *dashboard_refresh_timer = dashboard_refresh_task;
  if (is_dc_power_mode()) {
    *dashboard_dc_view_latched = 1;
    lv_label_set_text(*dashboard_title_label,*(undefined4 *)(dc_power_title_table_addr_0800e738 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
    set_dashboard_battery_widgets_hidden(true);
    lv_obj_set_hidden(*dc_power_regulation_badge,0);
  }
  *dashboard_content_panel = dashboard_widget;
  return;
}

void build_calibrate_screen(lv_obj_t *screen)

{
  lv_obj_t *header;
  lv_obj_t *panel;
  lv_obj_t *label;
  undefined2 version_rgb565;
  undefined2 status_rgb565;
  undefined2 title_rgb565;
  undefined2 header_gradient_rgb565;
  undefined2 header_main_rgb565;

  lv_style_copy(DAT_0800f37c,DAT_0800f378);
  header_main_rgb565 = (undefined2)*DAT_0800f380;
  *(undefined2 *)(DAT_0800f37c + 2) = header_main_rgb565;
  header_gradient_rgb565 = (undefined2)DAT_0800f380[1];
  *(undefined2 *)(DAT_0800f37c + 4) = header_gradient_rgb565;
  lv_style_copy(DAT_0800f384,DAT_0800f378);
  *(undefined4 *)(DAT_0800f384 + 0x24) = DAT_0800f388;
  title_rgb565 = (undefined2)DAT_0800f380[2];
  *(undefined2 *)(DAT_0800f384 + 0x20) = title_rgb565;
  lv_style_copy(DAT_0800f390,DAT_0800f38c);
  *(undefined4 *)(DAT_0800f390 + 0x24) = DAT_0800f394;
  status_rgb565 = (undefined2)DAT_0800f380[3];
  *(undefined2 *)(DAT_0800f390 + 0x20) = status_rgb565;
  lv_style_copy(_DAT_0800f398,DAT_0800f384);
  *(undefined4 *)(_DAT_0800f398 + 0x24) = DAT_0800f388;
  version_rgb565 = (undefined2)DAT_0800f380[4];
  *(undefined2 *)(_DAT_0800f398 + 0x20) = version_rgb565;
  header = lv_obj_create(screen,0);
  lv_obj_set_style(header,DAT_0800f37c);
  lv_obj_set_size(header,0xa0,0x14);
  lv_obj_align(header,screen,1,0,0);
  panel = lv_obj_create(screen,0);
  lv_obj_set_style(panel,DAT_0800f37c);
  lv_obj_set_size(panel,0xa0,0x6a);
  lv_obj_align(panel,header,0xc,0,2);
  label = lv_label_create(header,0);
  lv_obj_set_style(label, DAT_0800f384);
  lv_label_set_text(label,s_Calibrate__0800f39b + 1);
  lv_obj_align(label,header,1,4,4);
  label = lv_label_create(header,0);
  *DAT_0800f3a8 = label;
  lv_obj_set_style((lv_obj_t *)(*DAT_0800f3a8), _DAT_0800f398);
  lv_label_set_text_fmt((lv_obj_t *)(*DAT_0800f3a8),s_S_d_E_d_0800f3b4,*calibration_step_ptr_0800f3b0,*calibration_status_code_ptr_0800f3ac);
  lv_obj_align((lv_obj_t *)(*DAT_0800f3a8),label,0x13,0x19,0);
  update_calibdiag_screen(panel);
  build_calibrate_status_label(panel);
  lv_task_t *calibration_refresh_task = lv_task_create(calibration_display_refresh_task, 50, LV_TASK_PRIO_MID, NULL);
  *DAT_0800f3c0 = calibration_refresh_task;
  return;
}

/* Update the six values and pack summary on Cell Voltage or Batt IR.
 * This path updates the text. The cell labels keep the styles assigned by update_cellmonitor_screen.
 * The discharge resistors are driven by the separate cell bleed mask at 0x200000A4. */
static void refresh_cell_voltage_or_ir_values(uint16_t displayed_pack_mv)
{
  const charger_runtime_measurements_t *runtime = stock_charger_runtime;
  unsigned int visible_cell_count = STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells;
  if (cell_monitor_page >= CELL_MONITOR_INPUT_SUPPLY || runtime->balance_connected != 1) {
    visible_cell_count = 0;
  }
  for (unsigned int cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; ++cell_index) {
    lv_obj_t *label = cell_monitor_cell_labels[cell_index];
    if (cell_index >= visible_cell_count) {
      lv_label_set_text(label, "  ");
    }
    else if (cell_monitor_page == CELL_MONITOR_VALUES_SECONDARY) {
      lv_label_set_text_fmt(label, "%s %03d", cell_number_glyphs[cell_index],
                           (int)runtime->cell_resistance_mohm[cell_index]);
    }
    else {
      double cell_volts = (double)(runtime->cells.displayed_mv[cell_index] / 1000.0f);
      lv_label_set_text_fmt(label, "%s %0.3f", cell_number_glyphs[cell_index], cell_volts);
    }
  }

  if (cell_monitor_page == CELL_MONITOR_VALUES_SECONDARY) {
    lv_label_set_text_fmt(cell_monitor_total_label, "Σ: %dmΩ", (int)runtime->pack_resistance_mohm);
  }
  else if (cell_monitor_page == CELL_MONITOR_VALUES_PRIMARY) {
    int spread_mv = (int)runtime->cells.max_mv - runtime->cells.min_mv;
    double pack_volts = (double)(displayed_pack_mv / 1000.0f);
    lv_label_set_text_fmt(cell_monitor_total_label, "Σ: %0.2fV  Δ:%dmV", pack_volts, spread_mv);
  }
  else {
    lv_label_set_text(cell_monitor_total_label, "  ");
  }
}

/* 0x0800F888 - Display the stored voltage references in volts for cells or the output port. */
void refresh_voltage_calibration_reference_readouts(void)
{
  if (stock_charger_runtime->voltage_calibration_mode == VOLTAGE_CALIBRATION_CELLS) {
    const uint8_t series_cells = STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells;
    for (unsigned cell = 0; cell < series_cells && cell < B6NEO_MAX_BALANCE_CELLS; ++cell) {
      lv_label_set_text_fmt(voltage_reference_labels[cell], "%s %0.3f", cell_number_glyphs[cell],
                            voltage_calibration_editor.reference_mv[cell] / 1000.0f);
    }
  }
  else if (stock_charger_runtime->voltage_calibration_mode == VOLTAGE_CALIBRATION_PACK) {
    lv_label_set_text_fmt(voltage_reference_labels[VOLTAGE_CALIBRATION_PACK_INDEX], "Σ: %0.3fV",
                          voltage_calibration_editor.reference_mv[VOLTAGE_CALIBRATION_PACK_INDEX] / 1000.0f);
  }
}

void update_condition_preset_label_color(void)
{
  const battery_task_settings_prefix_t *task = &STOCK_PRIMARY_SETTINGS.fields.task;
  const bool warn = charge_condition_warning_required(task->chemistry, task->task_mode);

  /* Stock RGB565 values at 0x080584D8: warning red, normal white. */
  stock_condition_value_label_style->text.color.full = warn ? 0xF800u : 0xFFFFu;
}

/* 0x0801064C - Create the second confirmation using a recolored YES/NO button matrix. */
void build_yes_no_confirmation_mbox(lv_obj_t *parent, int prompt_state, const char *question_text,
                                    lv_event_cb_t event_callback)
{
  confirmation_mbox_slots_t *slots = (confirmation_mbox_slots_t *)(uintptr_t)prompt_state;

  init_confirmation_mbox_styles(prompt_state);
  slots->message_box = lv_mbox_create(parent, NULL);
  lv_mbox_set_text(slots->message_box, question_text);
  lv_mbox_add_btns(slots->message_box, confirmation_yes_no_button_map_addr_080106f8);
  lv_mbox_set_recolor(slots->message_box, true);
  lv_obj_set_width(slots->message_box, 150);
  lv_obj_align(slots->message_box, parent, LV_ALIGN_CENTER, 0, 0);
  lv_obj_set_event_cb(slots->message_box, event_callback);
  lv_mbox_set_style(slots->message_box, LV_MBOX_STYLE_BG, (const lv_style_t *)slots->styles[LV_MBOX_STYLE_BG]);
  lv_mbox_set_style(slots->message_box, LV_MBOX_STYLE_BTN_BG, (const lv_style_t *)slots->styles[LV_MBOX_STYLE_BTN_BG]);
  lv_mbox_set_style(slots->message_box, LV_MBOX_STYLE_BTN_REL, (const lv_style_t *)slots->styles[LV_MBOX_STYLE_BTN_REL]);
  lv_mbox_set_style(slots->message_box, LV_MBOX_STYLE_BTN_PR, (const lv_style_t *)slots->styles[LV_MBOX_STYLE_BTN_PR]);
  slots->button_matrix = lv_mbox_get_btnm(slots->message_box);
  lv_obj_set_size(slots->button_matrix, 100, 25);
  lv_btnm_set_pressed(slots->button_matrix, 1);
}

/* 0x080107E0 - Open the picker for a Charge Setting row. Row 1 is Battery Cell. */
/* The right-side picker shown on manual pp. 13-15 and 17-22 includes the Condition cutoff and current options. */
void open_charge_setting_roller(int row_index)

{
  lv_obj_t *roller;
  uint16_t selected_cell_option = 0;
  const battery_chemistry_t chemistry = STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
  roller = lv_roller_create(charge_setting_screen_root,0);
  stock_charge_setting_rollers[row_index] = roller;
  initialize_menu_roller_styles(telemetry_font);
  switch(row_index) {
  case CHARGE_SETTING_ROW_BATTERY_TYPE:
    stock_menu_roller_background->body.padding.left = 15;
    lv_roller_set_options(roller,
                 "LiPo\nLi-ion\nLiFe\nLiHV\nNiMH\nNiCd\nPB",0);
    lv_roller_set_selected(roller,STOCK_PRIMARY_SETTINGS.fields.task.chemistry,0);
    lv_obj_set_event_cb(roller,battery_type_roller_event_cb);
    break;
  case CHARGE_SETTING_ROW_CELL_COUNT:
    stock_menu_roller_background->body.padding.left = 30;
    if (chemistry <= BATTERY_CHEMISTRY_LIHV) {
      lv_roller_set_options(roller,"1S\n2S\n3S\n4S\n5S\n6S",0);
    }
    else if (chemistry < BATTERY_CHEMISTRY_LEAD_ACID) {
      lv_roller_set_options(roller,
                   "1S\n2S\n3S\n4S\n5S\n6S\n7S\n8S\n9S\n10S\n11S\n12S\n13S\n14S\n15S",0);
    }
    else {
      /* PB offers only 3S and 6S. The 12S mapping below has no third entry in this list. */
      lv_roller_set_options(roller,"3S\n6S",0);
    }
    if (stock_charger_runtime->balance_connected == 0) {
      STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells = STOCK_PRIMARY_SETTINGS.fields.task.remembered_series_cells[chemistry];
    }
    if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID) {
      if (STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells == 6) {
        selected_cell_option = 1;
      }
      else if (STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells == 12) {
        selected_cell_option = 2;
      }
    }
    else if (STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells != 0) {
      selected_cell_option = STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells - 1;
    }
    lv_roller_set_selected(roller, selected_cell_option, LV_ANIM_OFF);
    lv_obj_set_event_cb(roller,commit_battery_cell_selection);
    break;
  case CHARGE_SETTING_ROW_TASK_MODE:
    stock_menu_roller_background->body.padding.left = 0;
    if (chemistry <= BATTERY_CHEMISTRY_LIHV) {
      lv_roller_set_options(roller,
                   lithium_task_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index],0);
    }
    else if (chemistry < BATTERY_CHEMISTRY_LEAD_ACID) {
      lv_roller_set_options(roller,
                   nickel_task_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index],0);
    }
    else {
      lv_roller_set_options(roller,
                   lead_acid_task_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index],0);
    }
    STOCK_PRIMARY_SETTINGS.fields.task.task_mode = STOCK_PRIMARY_SETTINGS.fields.task.remembered_task_modes[chemistry];
    lv_roller_set_selected(roller,STOCK_PRIMARY_SETTINGS.fields.task.task_mode,0);
    lv_obj_set_event_cb(roller,task_mode_roller_event_cb);
    break;
  case CHARGE_SETTING_ROW_CONDITION: {
    const primary_settings_record_t *settings = &STOCK_PRIMARY_SETTINGS;
    const uint8_t task_mode = settings->fields.task.task_mode;
    const battery_condition_direction_t direction = is_battery_discharge_task_selected()
        ? BATTERY_CONDITION_DISCHARGE : BATTERY_CONDITION_CHARGE;
    const char *options;
    uint16_t selected_preset;

    stock_menu_roller_background->body.padding.left = 0;
    lv_roller_set_options_recolor(roller, 1);
    if (chemistry <= BATTERY_CHEMISTRY_LIHV && task_mode == LITHIUM_TASK_STORAGE) {
      options = (stock_lithium_storage_picker_options)[chemistry];
      selected_preset = ((uint32_t)settings->fields.lithium_storage_voltage_mv[chemistry] -
                         lithium_storage_presets_mv[chemistry][0]) / 10 & 0xff;
    }
    else if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID && task_mode < LEAD_ACID_TASK_DISCHARGE) {
      options = (stock_lead_acid_charge_picker_options)[task_mode];
      selected_preset = settings->fields.lead_acid_charge_preset_index[task_mode];
    }
    else if (chemistry <= BATTERY_CHEMISTRY_LEAD_ACID) {
      const char *const *options_by_chemistry = direction == BATTERY_CONDITION_DISCHARGE
          ? stock_condition_discharge_picker_options : stock_condition_charge_picker_options;
      options = options_by_chemistry[chemistry];
      selected_preset = settings->fields.condition_preset_index_by_chemistry[chemistry][direction];
    }
    else {
      break;
    }
    lv_roller_set_options(roller, options, LV_ROLLER_MODE_NORMAL);
    lv_roller_set_selected(roller, selected_preset, LV_ANIM_OFF);
    lv_obj_set_event_cb(roller, condition_roller_event_cb);
    break;
  }
  case CHARGE_SETTING_ROW_CYCLE_COUNT:
    stock_menu_roller_background->body.padding.left = 30;
    lv_roller_set_options(roller,"1\n2\n3\n4\n5",0);
    lv_roller_set_selected(roller,STOCK_PRIMARY_SETTINGS.fields.cycle_count - 1,0);
    lv_obj_set_event_cb(roller,cycle_count_roller_event_cb);
    break;
  case CHARGE_SETTING_ROW_CHARGE_CURRENT:
    stock_menu_roller_background->body.padding.left = 30;
    lv_roller_set_style(roller,0,stock_menu_roller_background);
    lv_roller_set_options(roller,*stock_charge_current_picker_text,0);
    lv_roller_set_selected(roller,
                 (int)(STOCK_PRIMARY_SETTINGS.fields.charge_current_by_chemistry_ma[chemistry] - 200) / 100 & 0xffff,0);
    lv_obj_set_event_cb(roller,charge_current_roller_event_cb);
    break;
  case CHARGE_SETTING_ROW_DISCHARGE_CURRENT:
    stock_menu_roller_background->body.padding.left = 30;
    lv_roller_set_options(roller,*stock_discharge_current_picker_text,0);
    lv_roller_set_selected(roller,
                 (int)(STOCK_PRIMARY_SETTINGS.fields.discharge_current_by_chemistry_ma[chemistry] - 100) / 100 & 0xffff,0);
    lv_obj_set_event_cb(roller,discharge_current_roller_event_cb);
    break;
  case CHARGE_SETTING_ROW_CYCLE_DELAY:
    stock_menu_roller_background->body.padding.left = 30;
    lv_roller_set_options(roller,*stock_cycle_delay_picker_text,0);
    lv_roller_set_selected(roller,STOCK_PRIMARY_SETTINGS.fields.cycle_delay_minutes - 10,0);
    lv_obj_set_event_cb(roller, cycle_delay_roller_event_cb);
    break;
  case CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF:
    stock_menu_roller_background->body.padding.left = 30;
    lv_roller_set_options(roller,*stock_temperature_cutoff_picker_text,0);
    lv_roller_set_selected(roller,STOCK_PRIMARY_SETTINGS.fields.temperature_cutoff_c + -0x28
                 ,0);
    lv_obj_set_event_cb(roller,temperature_cutoff_roller_event_cb);
  }
  lv_page_set_anim_time(roller,0);
  lv_roller_set_style(roller,0,stock_menu_roller_background);
  lv_roller_set_style(roller,1,stock_menu_roller_selected);
  lv_roller_set_visible_row_count(roller,6);
  lv_roller_set_fix_width(roller, 110);
  lv_roller_set_align(roller, LV_LABEL_ALIGN_CENTER);
  lv_obj_align(roller,charge_setting_screen_root,3,0,0x1d);
  stock_charge_setting_widgets->key_target = roller;
  return;
}

/* 0x08010D84 - Open the picker for Safety Timer, Max.Capacity, Trickle Charge or Holding Voltage. Manual p. 30. */
void open_task_parameters_roller(int row_index)

{
  const secondary_settings_record_t *const settings = &STOCK_SECONDARY_SETTINGS;
  lv_obj_t *roller;

  roller = lv_roller_create(task_parameters_screen_root, NULL);
  stock_task_parameter_rollers[row_index] = roller;
  if (row_index == TASK_PARAMETERS_ROW_SAFETY_TIMER) {
    stock_menu_roller_background->body.padding.left = 0xf;
    lv_roller_set_options((lv_obj_t *)(stock_task_parameter_rollers[TASK_PARAMETERS_ROW_SAFETY_TIMER]),*stock_safety_timer_picker_text,0);
    lv_roller_set_selected((lv_obj_t *)(stock_task_parameter_rollers[TASK_PARAMETERS_ROW_SAFETY_TIMER]),settings->fields.safety_timer_minutes,0);
    lv_obj_set_event_cb(roller, safety_timer_roller_event_cb);
  }
  else if (row_index == TASK_PARAMETERS_ROW_CAPACITY) {
    stock_menu_roller_background->body.padding.left = 0xf;
    lv_roller_set_options((lv_obj_t *)(stock_task_parameter_rollers[TASK_PARAMETERS_ROW_CAPACITY]),*stock_capacity_limit_picker_text,0);
    lv_roller_set_selected((lv_obj_t *)(stock_task_parameter_rollers[TASK_PARAMETERS_ROW_CAPACITY]),settings->fields.capacity_limit_mah / 100,0);
    lv_obj_set_event_cb(roller, capacity_limit_roller_event_cb);
  }
  else if (row_index == TASK_PARAMETERS_ROW_TRICKLE_CHARGE) {
    stock_menu_roller_background->body.padding.left = 0x1e;
    lv_roller_set_options((lv_obj_t *)(stock_task_parameter_rollers[TASK_PARAMETERS_ROW_TRICKLE_CHARGE]),on_off_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index],0)
    ;
    lv_roller_set_selected((lv_obj_t *)(stock_task_parameter_rollers[TASK_PARAMETERS_ROW_TRICKLE_CHARGE]),settings->fields.trickle_charge_current_ma != 0,0);
    lv_obj_set_event_cb(roller, trickle_charge_roller_event_cb);
  }
  else if (row_index == TASK_PARAMETERS_ROW_HOLDING_VOLTAGE) {
    stock_menu_roller_background->body.padding.left = 0x1e;
    lv_roller_set_options((lv_obj_t *)(stock_task_parameter_rollers[TASK_PARAMETERS_ROW_HOLDING_VOLTAGE]),on_off_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index],0)
    ;
    lv_roller_set_selected((lv_obj_t *)(stock_task_parameter_rollers[TASK_PARAMETERS_ROW_HOLDING_VOLTAGE]),settings->fields.holding_voltage_enabled != 0,0);
    lv_obj_set_event_cb(roller, holding_voltage_roller_event_cb);
  }
  lv_page_set_anim_time(roller,0);
  lv_roller_set_style(roller,0,stock_menu_roller_background);
  lv_roller_set_style(roller,1,stock_menu_roller_selected);
  lv_roller_set_visible_row_count(roller,6);
  lv_roller_set_fix_width(roller, 110);
  lv_obj_align(roller,task_parameters_screen_root,3,0,0x1d);
  stock_task_parameters_menu->key_target = roller;
  return;
}

/* 0x08010F54 - Open the picker for Language, Min.Input Voltage, LCD BackLight, Volume or Completion Signal. Manual p. 30. */
void open_system_settings_roller(int row_index)

{
  lv_obj_t *roller;

  roller = lv_roller_create(system_settings_screen_root, NULL);
  stock_preference_rollers[row_index] = roller;
  switch(row_index) {
  case 0:
    stock_menu_roller_background->body.padding.left = 0;
    lv_roller_set_options(roller,*stock_language_picker_text,0);
    lv_roller_set_selected(roller,STOCK_SECONDARY_SETTINGS.fields.language_index,1);
    lv_obj_set_event_cb(roller,language_roller_event_cb);
    break;
  case 1:
    stock_menu_roller_background->body.padding.left = 0xf;
    lv_roller_set_options(roller,
                 backlight_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index],0);
    lv_roller_set_selected(roller,STOCK_SECONDARY_SETTINGS.fields.lcd_brightness,1)
    ;
    lv_obj_set_event_cb(roller,lcd_backlight_roller_event_cb);
    break;
  case 2:
    stock_menu_roller_background->body.padding.left = 0xf;
    lv_roller_set_options(roller,
                 buzzer_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index],0);
    lv_roller_set_selected(roller,STOCK_SECONDARY_SETTINGS.fields.buzzer_volume,1);
    lv_obj_set_event_cb(roller,buzzer_volume_roller_event_cb);
    break;
  case 3:
    stock_menu_roller_background->body.padding.left = 0xf;
    lv_roller_set_options(roller,
                 completion_signal_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index],0);
    lv_roller_set_selected(roller,STOCK_SECONDARY_SETTINGS.fields.repeat_completion_buzzer,1)
    ;
    lv_obj_set_event_cb(roller,completion_signal_roller_event_cb);
    break;
  case 4:
    stock_menu_roller_background->body.padding.left = 0xf;
    stock_menu_roller_background->body.padding.left = 0;
    lv_roller_set_options(roller,
                 on_off_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index],0);
    lv_roller_set_selected(roller,STOCK_SECONDARY_SETTINGS.fields.startup_warning_enabled,1)
    ;
    lv_obj_set_event_cb(roller,startup_warning_roller_event_cb);
  }
  lv_page_set_anim_time(roller,0);
  lv_roller_set_style(roller,0,stock_menu_roller_background);
  lv_roller_set_style(roller,1,stock_menu_roller_selected);
  lv_roller_set_visible_row_count(roller,6);
  lv_roller_set_fix_width(roller, 110);
  lv_obj_align(roller,system_settings_screen_root,3,0,0x1d);
  stock_preference_widgets->key_target = roller;
  return;
}

/* 0x0801115C - Open the DC Power Voltage or Current picker. Manual p. 24. */
void open_dc_power_setting_roller(int row_index)

{
  lv_obj_t *roller;

  roller = lv_roller_create(dc_power_screen_root, NULL);
  if (row_index == 0) {
    stock_dc_power_widgets->voltage_roller = roller;
  }
  else if (row_index == 1) {
    stock_dc_power_widgets->current_roller = roller;
  }
  if (row_index == 0) {
    stock_menu_roller_background->body.padding.left = 0xf;
    lv_roller_set_options(roller,*stock_dc_voltage_picker_text,0);
    lv_roller_set_selected(roller,(int)(STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv - 5000) / 100 & 0xffff,0);
    lv_obj_set_event_cb(roller,dc_power_voltage_roller_event_cb);
  }
  else if (row_index == 1) {
    stock_menu_roller_background->body.padding.left = 0xf;
    lv_roller_set_style(roller,0,stock_menu_roller_background);
    lv_roller_set_options(roller,*stock_dc_current_picker_text,0);
    lv_roller_set_selected(roller,(int)(STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma - 1000) / 100 & 0xffff,0);
    lv_obj_set_event_cb(roller,dc_power_current_roller_event_cb);
  }
  lv_page_set_anim_time(roller,0);
  lv_roller_set_style(roller,0,stock_menu_roller_background);
  lv_roller_set_style(roller,1,stock_menu_roller_selected);
  lv_roller_set_visible_row_count(roller,6);
  lv_roller_set_fix_width(roller, 110);
  lv_roller_set_align(roller, LV_LABEL_ALIGN_CENTER);
  lv_obj_align(roller,dc_power_screen_root,3,0,0x1d);
  stock_dc_power_widgets->key_target = roller;
  return;
}

/* 0x080112B8 (FUN_080112b8) - Open the DC Input Source selector list or one of its two numeric rollers. */
void open_dc_input_source_setting_popup(int popup_index)

{
  lv_obj_t *popup_widget;

  if (popup_index != 0) {
    popup_widget = lv_roller_create(dc_input_source_screen_root, NULL);
    stock_dc_input_widgets->limit_roller = popup_widget;
  }
  init_dc_input_source_popup_list_styles(&dc_input_source_popup_list_styles,
                                         telemetry_font);
  if (popup_index == 0) {
    lv_style_copy(dc_input_profile_popup_style,telemetry_panel_template);
      dc_input_profile_popup_style->body.main_color.full = 0;
    dc_input_profile_popup_style->body.grad_color = dc_input_profile_popup_style->body.main_color;
    popup_widget = lv_obj_create(dc_input_source_screen_root,0);
    stock_dc_input_widgets->profile_popup = popup_widget;
    lv_obj_set_style(stock_dc_input_widgets->profile_popup,dc_input_profile_popup_style);
    lv_obj_set_size(stock_dc_input_widgets->profile_popup,0x6e,100);
    lv_obj_align(stock_dc_input_widgets->profile_popup,dc_input_source_screen_root,6,0,0);
    popup_widget = lv_list_create(stock_dc_input_widgets->profile_popup,0);
    stock_dc_input_widgets->profile_list = popup_widget;
    lv_obj_set_size(stock_dc_input_widgets->profile_list,0x6e,100);
    lv_obj_align(stock_dc_input_widgets->profile_list,stock_dc_input_widgets->profile_popup,1,0,0);
    lv_list_set_style(stock_dc_input_widgets->profile_list,LV_LIST_STYLE_BG,&dc_input_source_popup_list_styles.background);
    lv_list_set_style(stock_dc_input_widgets->profile_list,LV_LIST_STYLE_SCRL,&dc_input_source_popup_list_styles.scrollable);
    lv_list_set_style(stock_dc_input_widgets->profile_list,LV_LIST_STYLE_BTN_REL,&dc_input_source_popup_list_styles.released_row);
    lv_list_set_style(stock_dc_input_widgets->profile_list,LV_LIST_STYLE_BTN_PR,&dc_input_source_popup_list_styles.pressed_row);
    lv_list_set_scroll_propagation(stock_dc_input_widgets->profile_list, true);
    popup_widget = lv_list_add_btn(stock_dc_input_widgets->profile_list,0,
                         stock_dc_input_profile_labels[STOCK_SECONDARY_SETTINGS.fields.language_index][DC_INPUT_PROFILE_ADAPTER]);
    stock_dc_input_profile_buttons[0] = popup_widget;
    popup_widget = lv_list_add_btn(stock_dc_input_widgets->profile_list,0,
                         stock_dc_input_profile_labels[STOCK_SECONDARY_SETTINGS.fields.language_index][DC_INPUT_PROFILE_BATTERY]);
    stock_dc_input_profile_buttons[1] = popup_widget;
    popup_widget = lv_list_add_btn(stock_dc_input_widgets->profile_list,0,
                         stock_dc_input_profile_labels[STOCK_SECONDARY_SETTINGS.fields.language_index][DC_INPUT_PROFILE_PSA100]);
    stock_dc_input_profile_buttons[2] = popup_widget;
    if (psa100_profile_available == 0) {
      lv_obj_set_style(stock_dc_input_profile_buttons[DC_INPUT_PROFILE_PSA100],stock_dc_input_unavailable_profile_style);
    }
    lv_list_set_btn_selected(stock_dc_input_widgets->profile_list,stock_dc_input_profile_buttons[STOCK_SECONDARY_SETTINGS.fields.dc_input_profile]);
    lv_list_set_anim_time(stock_dc_input_widgets->profile_popup,0);
    stock_dc_input_widgets->key_target = stock_dc_input_widgets->profile_popup;
  }
  else if (popup_index == 1) {
    stock_menu_roller_background->body.padding.left = 0xf;
    lv_roller_set_style(stock_dc_input_widgets->limit_roller, LV_ROLLER_STYLE_BG, stock_menu_roller_background);
    lv_roller_set_options(stock_dc_input_widgets->limit_roller,stock_dc_input_widgets->power_limit_options,0);
    lv_roller_set_selected(stock_dc_input_widgets->limit_roller,(STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w - 100U) / 5 & 0xffff,0);
    lv_obj_set_event_cb(stock_dc_input_widgets->limit_roller,dc_input_max_power_roller_event_cb);
  }
  else if (popup_index == 2) {
    stock_menu_roller_background->body.padding.left = 0xf;
    lv_roller_set_style(stock_dc_input_widgets->limit_roller, LV_ROLLER_STYLE_BG, stock_menu_roller_background);
    lv_roller_set_options(stock_dc_input_widgets->limit_roller,stock_dc_input_widgets->cutoff_voltage_options,0);
    lv_roller_set_selected(stock_dc_input_widgets->limit_roller,(STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv - 10000U) / 100 & 0xffff,0);
    lv_obj_set_event_cb(stock_dc_input_widgets->limit_roller,dc_input_cutoff_roller_event_cb);
  }
  if (popup_index != 0) {
    lv_page_set_anim_time(stock_dc_input_widgets->limit_roller,0);
    lv_roller_set_style(stock_dc_input_widgets->limit_roller,0,stock_menu_roller_background);
    lv_roller_set_style(stock_dc_input_widgets->limit_roller,1,stock_menu_roller_selected);
    lv_roller_set_visible_row_count(stock_dc_input_widgets->limit_roller,6);
    lv_roller_set_fix_width(stock_dc_input_widgets->limit_roller, 110);
    lv_roller_set_align(stock_dc_input_widgets->limit_roller, LV_LABEL_ALIGN_CENTER);
    lv_obj_align(stock_dc_input_widgets->limit_roller,dc_input_source_screen_root,3,0,0x1d);
    stock_dc_input_widgets->key_target = stock_dc_input_widgets->limit_roller;
  }
  dc_input_editor = (uint8_t)(popup_index + 1);
  return;
}

/* 0x080115A0 - Create YES at prompt state +0x78 and NO at +0x7C. The initial button state highlights NO. */
void build_yes_no_prompt_buttons(lv_obj_t *parent,int prompt_slots_address)

{
  lv_obj_t *button_widget;
  int active_button_style_address;
  undefined4 *yes_button_slot;
  undefined4 *no_button_slot;
  undefined2 active_button_text_rgb565;
  undefined2 active_button_border_rgb565;
  undefined2 button_shadow_rgb565;
  undefined2 button_background_rgb565;

  active_button_style_address = prompt_slots_address + 0x3c;
  yes_button_slot = (undefined4 *)(prompt_slots_address + 0x78);
  no_button_slot = (undefined4 *)(prompt_slots_address + 0x7c);
  lv_style_copy(prompt_slots_address,DAT_0801170c);
  button_background_rgb565 = (undefined2)*DAT_08011710;
  *(undefined2 *)(prompt_slots_address + 2) = button_background_rgb565;
  *(undefined2 *)(prompt_slots_address + 4) = *(undefined2 *)(prompt_slots_address + 2);
  *(undefined1 *)(prompt_slots_address + 8) = 0xff;
  *(undefined2 *)(prompt_slots_address + 6) = 5;
  button_shadow_rgb565 = (undefined2)DAT_08011710[1];
  *(undefined2 *)(prompt_slots_address + 0x10) = button_shadow_rgb565;
  *(undefined1 *)(prompt_slots_address + 0x14) = 1;
  *(undefined2 *)(prompt_slots_address + 0x12) = 3;
  *(undefined2 *)(prompt_slots_address + 0x20) = 0;
  *(undefined2 *)(prompt_slots_address + 0x1a) = 5;
  *(undefined2 *)(prompt_slots_address + 0x1c) = 5;
  *(undefined4 *)(prompt_slots_address + 0x24) = DAT_08011714;
  lv_style_copy(active_button_style_address,DAT_0801170c);
  *(undefined1 *)(prompt_slots_address + 0x44) = 0;
  *(undefined2 *)(prompt_slots_address + 0x42) = 5;
  active_button_border_rgb565 = (undefined2)DAT_08011710[2];
  *(undefined2 *)(prompt_slots_address + 0x46) = active_button_border_rgb565;
  *(undefined1 *)(prompt_slots_address + 0x4a) = 0xf;
  *(undefined2 *)(prompt_slots_address + 0x48) = 2;
  *(undefined1 *)(prompt_slots_address + 0x4b) = 0xff;
  active_button_text_rgb565 = (undefined2)DAT_08011710[3];
  *(undefined2 *)(prompt_slots_address + 0x5c) = active_button_text_rgb565;
  *(undefined4 *)(prompt_slots_address + 0x60) = DAT_08011714;
  *(undefined2 *)(prompt_slots_address + 0x56) = 5;
  *(undefined2 *)(prompt_slots_address + 0x58) = 5;
  button_widget = lv_btn_create(parent,0);
  *yes_button_slot = button_widget;
  lv_obj_set_size((lv_obj_t *)(*yes_button_slot),0x32,0x19);
  lv_obj_align((lv_obj_t *)(*yes_button_slot),parent,0,0xffffffdd,10);
  lv_btn_set_toggle((lv_obj_t *)(*yes_button_slot), true);
  lv_btn_set_state((lv_obj_t *)(*yes_button_slot),2);
  lv_btn_set_style((lv_obj_t *)(*yes_button_slot),2,active_button_style_address);
  lv_btn_set_style((lv_obj_t *)(*yes_button_slot),3,active_button_style_address);
  lv_btn_set_style((lv_obj_t *)(*yes_button_slot),0,prompt_slots_address);
  lv_btn_set_style((lv_obj_t *)(*yes_button_slot),1,prompt_slots_address);
  button_widget = lv_label_create((lv_obj_t *)(*yes_button_slot),0);
  *(undefined4 *)(prompt_slots_address + 0x80) = button_widget;
  lv_label_set_text((lv_obj_t *)(*(undefined4 *)(prompt_slots_address + 0x80)),text_confirmation_yes_08011718);
  button_widget = lv_btn_create(parent,(lv_obj_t *)(*yes_button_slot));
  *no_button_slot = button_widget;
  lv_obj_align((lv_obj_t *)(*no_button_slot),parent,0,0x23,10);
  lv_btn_set_state((lv_obj_t *)(*no_button_slot),1);
  button_widget = lv_label_create((lv_obj_t *)(*no_button_slot),0);
  *(undefined4 *)(prompt_slots_address + 0x84) = button_widget;
  lv_label_set_text((lv_obj_t *)(*(undefined4 *)(prompt_slots_address + 0x84)),text_confirmation_no_0801171c);
  return;
}

/* 0x080117D4 - Build the localized DC Power warning and OK button. The Start row creates it before output startup. */
lv_obj_t *build_dc_power_battery_warning_dialog(lv_obj_t *parent)

{
  int active_style;
  lv_obj_t *warning_panel;
  lv_obj_t *title_label;
  lv_obj_t *warning_body_label;
  lv_obj_t *ok_button;
  lv_obj_t *ok_text_label;
  undefined2 ok_text_rgb565;
  undefined2 button_rgb565;
  undefined2 body_rgb565;
  undefined2 title_rgb565;
  undefined2 border_rgb565;
  undefined2 background_rgb565;

  lv_style_copy(dc_warning_panel_style_addr_080119b0,DAT_080119ac);
  active_style = dc_warning_panel_style_addr_080119b0;
  background_rgb565 = (undefined2)*dc_warning_color_table_080119b4;
  *(undefined2 *)(dc_warning_panel_style_addr_080119b0 + 2) = background_rgb565;
  *(undefined2 *)(active_style + 4) = *(undefined2 *)(active_style + 2);
  *(undefined2 *)(active_style + 6) = 0;
  *(undefined2 *)(active_style + 0xc) = 2;
  active_style = dc_warning_panel_style_addr_080119b0;
  border_rgb565 = (undefined2)dc_warning_color_table_080119b4[1];
  *(undefined2 *)(dc_warning_panel_style_addr_080119b0 + 10) = border_rgb565;
  *(undefined2 *)(active_style + 0x10) = *(undefined2 *)(active_style + 10);
  *(undefined2 *)(active_style + 0x12) = 6;
  *(undefined2 *)(active_style + 0x16) = 10;
  *(undefined2 *)(active_style + 0x18) = 0xf;
  *(undefined2 *)(active_style + 0x1e) = 10;
  lv_style_copy(dc_warning_title_style_addr_080119bc,DAT_080119b8);
  *(undefined4 *)(dc_warning_title_style_addr_080119bc + 0x24) = dc_warning_font_ptr_080119c0;
  title_rgb565 = (undefined2)dc_warning_color_table_080119b4[2];
  *(undefined2 *)(dc_warning_title_style_addr_080119bc + 0x20) = title_rgb565;
  lv_style_copy(dc_warning_body_style_addr_080119c4,DAT_080119b8);
  *(undefined4 *)(dc_warning_body_style_addr_080119c4 + 0x24) = dc_warning_font_ptr_080119c0;
  body_rgb565 = (undefined2)dc_warning_color_table_080119b4[3];
  *(undefined2 *)(dc_warning_body_style_addr_080119c4 + 0x20) = body_rgb565;
  warning_panel = lv_obj_create(parent,0);
  lv_obj_set_size(warning_panel,0x9a,100);
  lv_obj_set_style(warning_panel,dc_warning_panel_style_addr_080119b0);
  lv_obj_align(warning_panel,parent,0,0,0);
  title_label = lv_label_create(warning_panel,0);
  lv_label_set_text_fmt(title_label,"%s",*(undefined4 *)(dc_warning_title_table_addr_080119cc + STOCK_SECONDARY_SETTINGS.fields.language_index * 4))
  ;
  lv_obj_set_style(title_label, dc_warning_title_style_addr_080119bc);
  lv_obj_align(title_label,warning_panel,2,0,4);
  warning_body_label = lv_label_create(warning_panel,0);
  lv_label_set_long_mode(warning_body_label,1);
  lv_obj_set_size(warning_body_label,0x92,0);
  lv_label_set_align(warning_body_label,0);
  lv_obj_set_style(warning_body_label, dc_warning_body_style_addr_080119c4);
  /* English body: "DO NOT use DC mode to charge the battery!" */
  lv_label_set_text_fmt(warning_body_label,*(undefined4 *)(dc_warning_body_table_addr_080119d4 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
  lv_obj_align(warning_body_label,warning_panel,1,4,0x16);
  lv_style_copy(dc_warning_button_style_addr_080119d8,DAT_080119ac);
  active_style = dc_warning_button_style_addr_080119d8;
  button_rgb565 = (undefined2)dc_warning_color_table_080119b4[4];
  *(undefined2 *)(dc_warning_button_style_addr_080119d8 + 2) = button_rgb565;
  *(undefined2 *)(active_style + 4) = *(undefined2 *)(active_style + 2);
  *(undefined2 *)(active_style + 6) = 2;
  lv_style_copy(dc_warning_ok_text_style_addr_080119dc,DAT_080119ac);
  *(undefined4 *)(dc_warning_ok_text_style_addr_080119dc + 0x24) = dc_warning_font_ptr_080119c0;
  ok_text_rgb565 = (undefined2)dc_warning_color_table_080119b4[5];
  *(undefined2 *)(dc_warning_ok_text_style_addr_080119dc + 0x20) = ok_text_rgb565;
  ok_button = lv_btn_create(warning_panel,0);
  lv_obj_set_size(ok_button,0x3c,0x10);
  lv_obj_set_style(ok_button, dc_warning_button_style_addr_080119d8);
  ok_text_label = lv_label_create(ok_button,0);
  lv_label_set_text(ok_text_label,text_dc_warning_ok_080119e0);
  lv_obj_set_style(ok_text_label, dc_warning_ok_text_style_addr_080119dc);
  lv_obj_align(ok_button,warning_panel,5,0,0xfffffffc);
  return warning_panel;
}

/* 0x08011B5C - Build the Voltage, Current, Start and Back rows. */
void build_dc_power_menu(lv_obj_t *menu_panel)

{
  lv_obj_t *menu_widget;
  unsigned row_index;

  init_shared_menu_list_styles(telemetry_font);
  menu_widget = lv_list_create(menu_panel,0);
  stock_dc_power_widgets->list = menu_widget;
  lv_obj_set_size(stock_dc_power_widgets->list,0xa0,100);
  lv_obj_align(stock_dc_power_widgets->list,menu_panel,1,0,0);
  lv_list_set_style(stock_dc_power_widgets->list,LV_LIST_STYLE_BTN_REL,&shared_menu_list_styles.released_row);
  lv_list_set_style(stock_dc_power_widgets->list,LV_LIST_STYLE_BTN_PR,&shared_menu_list_styles.pressed_row);
  lv_list_set_style(stock_dc_power_widgets->list,LV_LIST_STYLE_BG,&shared_menu_list_styles.background);
  lv_list_set_style(stock_dc_power_widgets->list,LV_LIST_STYLE_SCRL,&shared_menu_list_styles.scrollable);
  menu_widget = lv_list_add_btn(stock_dc_power_widgets->list,0,
                       dc_power_voltage_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_dc_power_rows[0] = menu_widget;
  menu_widget = lv_list_add_btn(stock_dc_power_widgets->list,0,
                       current_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_dc_power_rows[1] = menu_widget;
  menu_widget = lv_list_add_btn(stock_dc_power_widgets->list,"",
                       start_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_dc_power_rows[2] = menu_widget;
  menu_widget = lv_list_add_btn(stock_dc_power_widgets->list,"",
                       back_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_dc_power_rows[3] = menu_widget;
  menu_widget = lv_label_create(menu_panel,0);
  stock_dc_power_widgets->voltage_label = menu_widget;
  lv_obj_set_style(stock_dc_power_widgets->voltage_label, stock_dc_power_value_style);
  if (STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w != (uint)*stock_dc_power_last_input_limit_w) {
    *stock_dc_power_last_input_limit_w = STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w;
    STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv = 12000;
    STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma = 5000;
  }
  if (27000 < STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv) {
    STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv = 12000;
  }
  clamp_dc_power_settings_to_input_budget();
  lv_label_set_text_fmt(stock_dc_power_widgets->voltage_label,s__d__dV_08011de4,STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv / 1000,
               ((uint)STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv % 1000) / 100);
  lv_obj_align(stock_dc_power_widgets->voltage_label,stock_dc_power_rows[0],8,0xfffffffb,0);
  lv_obj_set_auto_realign(stock_dc_power_widgets->voltage_label,1);
  menu_widget = lv_label_create(menu_panel,stock_dc_power_widgets->voltage_label);
  stock_dc_power_widgets->current_label = menu_widget;
  if (10000 < STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma) {
    STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma = 5000;
  }
  lv_label_set_text_fmt(stock_dc_power_widgets->current_label,s__d__dA_08011df0,STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma / 1000,
               ((uint)STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma % 1000) / 100);
  lv_obj_align(stock_dc_power_widgets->current_label,stock_dc_power_rows[1],8,0xfffffffb,0);
  lv_obj_set_auto_realign(stock_dc_power_widgets->current_label,1);
  lv_list_set_btn_selected(stock_dc_power_widgets->list,stock_dc_power_rows[0]);
  lv_page_set_anim_time(stock_dc_power_widgets->list,0);
  stock_dc_power_widgets->key_target = stock_dc_power_widgets->list;
  lv_obj_set_event_cb(stock_dc_power_widgets->list,dc_power_menu_event_cb);
  for (row_index = 0; row_index < 4; ++row_index) {
    lv_obj_set_event_cb(stock_dc_power_rows[row_index],dc_power_menu_event_cb);
  }
  return;
}

/* 0x08012B04 - Refresh the alternate Cell Monitor layout with measured cell values or the input supply readout. */
static void refresh_cell_monitor_measurements_or_input_view(void)

{
  undefined4 millivolts_as_float_bits;
  uint widget_index;
  undefined8 volts_as_double_bits;
  uint16_t display_pack_mv;
  get_dashboard_pack_voltage(&display_pack_mv);
  refresh_cell_voltage_or_ir_values(display_pack_mv);
  if (cell_monitor_page < CELL_MONITOR_INPUT_SUPPLY) {
    lv_label_set_text_fmt(cell_monitor_header->title_label,&DAT_08012ce0,
                 *(undefined4 *)
                  (DAT_08012cdc + STOCK_SECONDARY_SETTINGS.fields.language_index * 8 + (uint)cell_monitor_page * 4));
    if (cell_monitor_page == CELL_MONITOR_VALUES_PRIMARY) {
      lv_label_set_text(cell_monitor_header->units_label,&DAT_08012ce8);
    }
    else {
      lv_label_set_text(cell_monitor_header->units_label,&DAT_08012cf0);
    }
    lv_obj_align(cell_monitor_header->units_label,cell_monitor_header->panel,8,0xfffffff6,0);
    for (widget_index = 0; widget_index < 3; widget_index = widget_index + 1 & 0xff) {
      lv_label_set_text(cell_monitor_input_captions[widget_index],&DAT_08012cfc);
      lv_label_set_text(cell_monitor_input_values[widget_index],&DAT_08012cfc);
    }
  }
  else if (cell_monitor_page == CELL_MONITOR_INPUT_SUPPLY) {
    lv_label_set_text(cell_monitor_header->units_label,&DAT_08012cfc);
    if (*_DAT_08012d04 == '\0') {
      lv_label_set_text_fmt(cell_monitor_header->title_label,s_DC__s_08012d24,
                   *(undefined4 *)(_DAT_08012d14 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
      lv_label_set_text_fmt(cell_monitor_input_captions[0],&DAT_08012ce0,
                   dc_power_voltage_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
      lv_label_set_text_fmt(cell_monitor_input_captions[1],&DAT_08012ce0,
                   *(undefined4 *)(DAT_08012d30 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
      lv_label_set_text(cell_monitor_input_captions[2],&DAT_08012cfc);
      millivolts_as_float_bits = uint32_to_float32(stock_charger_input_status->input_voltage_mv);
      soft_float32_divide(millivolts_as_float_bits,DAT_08012d38);
      volts_as_double_bits = float32_to_float64();
      lv_label_set_text_fmt(cell_monitor_input_values[0],s__0_2fV_08012d3c,(int)volts_as_double_bits,(int)((ulonglong)volts_as_double_bits >> 0x20));
      millivolts_as_float_bits = uint32_to_float32(STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv);
      soft_float32_divide(millivolts_as_float_bits,DAT_08012d38);
      volts_as_double_bits = float32_to_float64();
      lv_label_set_text_fmt(cell_monitor_input_values[1],s__0_2fV_08012d3c,(int)volts_as_double_bits,(int)((ulonglong)volts_as_double_bits >> 0x20));
      lv_label_set_text(cell_monitor_input_values[2],&DAT_08012cfc);
    }
    else {
      if (STOCK_SECONDARY_SETTINGS.fields.language_index == '\x02') {
        lv_label_set_text_fmt(cell_monitor_header->title_label,s_USB_C_PD__08012d07 + 1);
      }
      else {
        lv_label_set_text_fmt(cell_monitor_header->title_label,s_USB_C_PD__s_08012d17 + 1,
                     *(undefined4 *)(_DAT_08012d14 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
      }
      refresh_usb_pd_contract_display();
    }
  }
  if (((input_transition_state == INPUT_TRANSITION_UNOBSERVED) || (input_transition_state == INPUT_TRANSITION_MAIN_SUPPLY_PRESENT)) &&
     ((stock_charger_input_status->fault_code != CHARGER_FAULT_NONE || (stock_charger_control->fault_code != CHARGER_FAULT_NONE)))) {
    return_from_cell_monitor();
  }
  if ((stock_charger_runtime->task_status == CHARGER_TASK_STATUS_STOPPED) && (STOCK_CELL_MONITOR_ERROR_EXIT_LATCHED == 0)) {
    return_from_cell_monitor();
    STOCK_CELL_MONITOR_ERROR_EXIT_LATCHED = 1;
  }
  if ((stock_charger_runtime->task_status != CHARGER_TASK_STATUS_STOPPED) && (STOCK_CELL_MONITOR_ERROR_EXIT_LATCHED == 1)) {
    STOCK_CELL_MONITOR_ERROR_EXIT_LATCHED = 0;
  }
  return;
}

/* 0x08012D58 - Refresh the Cell Monitor layout with five charge/discharge cycle slots or the input supply readout. */
void refresh_cell_monitor_cycle_or_input_view(void)

{
  uint cycle_number;
  uint history_slot;
  uint charge_seconds;
  uint discharge_seconds;
  float measured_input_volts;
  float input_cutoff_volts;

  /* Page 0 shows capacity and page 1 shows time for Cycle-C-D or Cycle-D-C.
   * Settings +0x14 holds the cycle count. Blank unused rows through slot 5. */
  if (cell_monitor_page == CELL_MONITOR_VALUES_PRIMARY) {
    if ((STOCK_PRIMARY_SETTINGS.fields.task.task_mode == 2) || (STOCK_PRIMARY_SETTINGS.fields.task.task_mode == 3)) {
      lv_label_set_text(cell_monitor_header->units_label,text_cycle_capacity_units_08013010);
      for (cycle_number = 1; cycle_number < 6; cycle_number = cycle_number + 1 & 0xff) {
        if (STOCK_PRIMARY_SETTINGS.fields.cycle_count < cycle_number) {
          lv_label_set_text(cell_monitor_charge_cycle_labels[(cycle_number - 1)],text_cell_monitor_blank_space_08013038);
          lv_label_set_text(cell_monitor_discharge_cycle_labels[(cycle_number - 1)],text_cell_monitor_blank_space_08013038);
        }
        else {
          lv_label_set_text_fmt(cell_monitor_charge_cycle_labels[(cycle_number - 1)],"C%d  %d",cycle_number,
                       stock_nickel_cycle_history->charge_capacity_mah[cycle_number - 1]);
          lv_label_set_text_fmt(cell_monitor_discharge_cycle_labels[(cycle_number - 1)],"D%d  %d",cycle_number,
                       stock_nickel_cycle_history->discharge_capacity_mah[cycle_number - 1]);
        }
      }
    }
  }
  else if (cell_monitor_page == CELL_MONITOR_VALUES_SECONDARY) {
    if ((STOCK_PRIMARY_SETTINGS.fields.task.task_mode == 2) || (STOCK_PRIMARY_SETTINGS.fields.task.task_mode == 3)) {
      lv_label_set_text(cell_monitor_header->units_label,text_cycle_time_units_0801303c);
      for (cycle_number = 1; cycle_number < 6; cycle_number = cycle_number + 1 & 0xff) {
        if (STOCK_PRIMARY_SETTINGS.fields.cycle_count < cycle_number) {
          lv_label_set_text(cell_monitor_charge_cycle_labels[(cycle_number - 1)],text_cell_monitor_blank_space_08013038);
          lv_label_set_text(cell_monitor_discharge_cycle_labels[(cycle_number - 1)],text_cell_monitor_blank_space_08013038);
        }
        else {
          history_slot = cycle_number - 1;
          charge_seconds = stock_nickel_cycle_history->charge_seconds[history_slot];
          lv_label_set_text_fmt(cell_monitor_charge_cycle_labels[history_slot],fmt_cycle_charge_time_08013047 + 1,
                                cycle_number,charge_seconds / 3600,(charge_seconds % 3600) / 60);
          discharge_seconds = stock_nickel_cycle_history->discharge_seconds[history_slot];
          lv_label_set_text_fmt(cell_monitor_discharge_cycle_labels[history_slot],fmt_cycle_discharge_time_0801305b + 1,
                                cycle_number,discharge_seconds / 3600,(discharge_seconds % 3600) / 60);
        }
      }
    }
  }
  else {
    lv_label_set_text(cell_monitor_header->units_label,text_cell_monitor_blank_space_08013038);
    /* Input page. DC shows Voltage and Cut off. USB-C shows the negotiated
     * power, voltage and current via refresh_usb_pd_contract_display. */
    if (usb_pd_source_active == 0) {
      lv_label_set_text_fmt(cell_monitor_header->title_label,"DC %s",
                   *(undefined4 *)(input_caption_table_08013084 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
      lv_label_set_text_fmt(cell_monitor_input_captions[0],"%s",
                   dc_power_voltage_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
      lv_label_set_text_fmt(cell_monitor_input_captions[1],"%s",
                   *(undefined4 *)(cutoff_caption_table_080130a8 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
      lv_label_set_text(cell_monitor_input_captions[2],text_cell_monitor_blank_space_08013038);
      /* PA5/IN5 input measurement and the saved DC low-voltage cutoff. */
      measured_input_volts = stock_charger_input_status->input_voltage_mv / 1000.0f;
      lv_label_set_text_fmt(cell_monitor_input_values[0],"%0.2fV",(double)measured_input_volts);
      input_cutoff_volts = STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv / 1000.0f;
      lv_label_set_text_fmt(cell_monitor_input_values[1],"%0.2fV",(double)input_cutoff_volts);
      lv_label_set_text(cell_monitor_input_values[2],text_cell_monitor_blank_space_08013038);
    }
    else {
      if (STOCK_SECONDARY_SETTINGS.fields.language_index == '\x02') {
        lv_label_set_text_fmt(cell_monitor_header->title_label,text_cell_monitor_usb_pd_title_08013073 + 1);
      }
      else {
        lv_label_set_text_fmt(cell_monitor_header->title_label,fmt_cell_monitor_usb_pd_title_08013087 + 1,
                     *(undefined4 *)(input_caption_table_08013084 + STOCK_SECONDARY_SETTINGS.fields.language_index * 4));
      }
      refresh_usb_pd_contract_display();
    }
    for (cycle_number = 0; cycle_number < 5; cycle_number = cycle_number + 1 & 0xff) {
      lv_label_set_text(cell_monitor_charge_cycle_labels[cycle_number],text_cell_monitor_empty_080130c4);
      lv_label_set_text(cell_monitor_discharge_cycle_labels[cycle_number],text_cell_monitor_empty_080130c4);
    }
  }
  /* Exit back to screen 1 on a qualifying input fault. Runtime +1 ==
   * 0xFE also requests exit once per error using the latch below. */
  if (((input_transition_state == INPUT_TRANSITION_UNOBSERVED) || (input_transition_state == INPUT_TRANSITION_MAIN_SUPPLY_PRESENT)) &&
     ((stock_charger_input_status->fault_code != CHARGER_FAULT_NONE || (stock_charger_control->fault_code != CHARGER_FAULT_NONE)))) {
    return_from_cell_monitor();
  }
  if ((stock_charger_runtime->task_status == CHARGER_TASK_STATUS_STOPPED) && (STOCK_CELL_MONITOR_ERROR_EXIT_LATCHED == 0)) {
    return_from_cell_monitor();
    STOCK_CELL_MONITOR_ERROR_EXIT_LATCHED = 1;
  }
  if ((stock_charger_runtime->task_status != CHARGER_TASK_STATUS_STOPPED) && (STOCK_CELL_MONITOR_ERROR_EXIT_LATCHED == 1)) {
    STOCK_CELL_MONITOR_ERROR_EXIT_LATCHED = 0;
  }
  return;
}

/* 0x080130D8 - Refresh cell readings, Battery Meter title and V or mOhm header units. */
static void refresh_battery_meter_screen(void)
{
  refresh_battery_meter_readouts();
  uint8_t language = STOCK_SECONDARY_SETTINGS.fields.language_index;
  lv_label_set_text_fmt(battery_meter_widgets.title_label, "%s", battery_meter_titles[language]);
  refresh_battery_meter_units();
}

static void refresh_battery_meter_units(void)
{
  lv_label_set_text(battery_meter_widgets.units_label,
                    battery_meter_resistance_view == BATTERY_METER_VIEW_VOLTAGE ? "V" : "mΩ");
  lv_obj_align(battery_meter_widgets.units_label, battery_meter_widgets.header, LV_ALIGN_IN_RIGHT_MID, -10, 0);
}

/* 0x0801314C - Update reference readings, selection colors and the status label on the existing Calibration screen. */
void refresh_voltage_calibration_screen(void)

{
  refresh_voltage_calibration_reference_readouts();
  refresh_voltage_calibration_selection_styles();
  lv_obj_align(voltage_calibration_header->mode_label,voltage_calibration_header->panel,8,0xfffffff6,0);
  if (((*previous_calibration_step_ptr_08013280 != *calibration_step_ptr_08013284) || (*previous_calibration_status_code_ptr_08013288 != *calibration_status_code_ptr_0801328c)) ||
     (*previous_calibration_mode_ptr_08013290 != *calibration_mode_ptr_08013294)) {
    /* Keep the branch order found in Thumb at 0x08013194. A stable
     * code 17 goes to the <C%02d> formatter, so it displays <C17>.
     * The nested FAIL comparison remains in the firmware. */
    if (*calibration_status_code_ptr_0801328c < 10) {
      if (*calibration_status_code_ptr_0801328c == 8) {
        *(short *)(calibration_status_style_addr_0801329c + 0x20) = (short)calibration_status_color_table_08013298[1];
        lv_obj_refresh_style((lv_obj_t *)(*calibration_status_label_slot_080132a0));
        lv_label_set_text((lv_obj_t *)(*calibration_status_label_slot_080132a0),text_calibration_success_080132af + 1);
        *calibration_edit_active_ptr_080132ac = 0;
      }
      else if (*calibration_status_code_ptr_0801328c == 0x11) {
        *(short *)(calibration_status_style_addr_0801329c + 0x20) = (short)calibration_status_color_table_08013298[2];
        lv_obj_refresh_style((lv_obj_t *)(*calibration_status_label_slot_080132a0));
        lv_label_set_text((lv_obj_t *)(*calibration_status_label_slot_080132a0),text_calibration_fail_080132bc);
        *calibration_edit_active_ptr_080132ac = 0;
      }
      else if (*calibration_mode_ptr_08013294 == '\0') {
        *(short *)(calibration_status_style_addr_0801329c + 0x20) = (short)calibration_status_color_table_08013298[3];
        lv_obj_refresh_style((lv_obj_t *)(*calibration_status_label_slot_080132a0));
        lv_label_set_text((lv_obj_t *)(*calibration_status_label_slot_080132a0),text_calibration_stop_080132c8);
      }
    }
    else {
      *(short *)(calibration_status_style_addr_0801329c + 0x20) = (short)*calibration_status_color_table_08013298;
      lv_obj_refresh_style((lv_obj_t *)(*calibration_status_label_slot_080132a0));
      lv_label_set_text_fmt((lv_obj_t *)(*calibration_status_label_slot_080132a0),s_<C_02d>_080132a4,*calibration_status_code_ptr_0801328c);
      lv_label_set_anim_speed((lv_obj_t *)(*calibration_status_label_slot_080132a0),0x32);
      *calibration_edit_active_ptr_080132ac = 0;
    }
    *previous_calibration_status_code_ptr_08013288 = *calibration_status_code_ptr_0801328c;
    *previous_calibration_mode_ptr_08013290 = *calibration_mode_ptr_08013294;
  }
  *previous_calibration_step_ptr_08013280 = *calibration_step_ptr_08013284;
  return;
}

/* 0x080134B8 - Refresh screen 9 in manual Debug mode. Highlight the selected output control in red. */
void update_output_debug_screen(void)

{
  float input_volts;
  float output_volts;
  float display_current_amps;
  charger_fault_code_t fault_code = CHARGER_FAULT_NONE;
  undefined2 selected_relay_color;
  undefined2 normal_setpoint_color;
  undefined2 selected_pwm_color;
  undefined2 normal_bo_color;
  undefined2 selected_setpoint_color;
  undefined2 normal_bu_color;
  undefined2 selected_bo_color;
  undefined2 normal_relay_color;
  undefined2 selected_bu_color;
  undefined4 off_on_text [2];

  off_on_text[0] = *debug_off_on_and_color_table_0801371c;
  off_on_text[1] = debug_off_on_and_color_table_0801371c[1];
  lv_label_set_text((lv_obj_t *)(*calibration_title_label_slot_08013728),text_output_debug_title_08013720);
  /* Calibrated ADC1 measurements. Vi is PA5/IN5, Vo is PA7/IN7.
   * Read Vi through the input-sense pointer to 0x200035D0. Vo is runtime +0x30.
   * C casts represent the ARM variadic double arguments recovered from Thumb.
   */
  output_volts = stock_charger_runtime->output_voltage_mv / 1000.0f;
  input_volts = *stock_charger_control->input_voltage_mv / 1000.0f;
  lv_label_set_text_fmt((lv_obj_t *)(output_debug_label_slots_08013738[0]),"Vi:%0.2fV  Vo:%0.2fV",(double)input_volts,(double)output_volts);
  /* Co reads runtime +0x3A. The PA4/IN4 path selects the charge or discharge
   * current magnitude for the operating mode and normally smooths it for display.
   */
  display_current_amps = stock_charger_runtime->displayed_output_current_ma / 1000.0f;
  lv_label_set_text_fmt((lv_obj_t *)(output_debug_label_slots_08013738[1]),"Co:%0.2fA",(double)display_current_amps);
  /* Bu and Bo are the manual CCR2 and CCR1 values in timer counts. They
   * correspond to the buck/boost controls in the voltage-ratio routine. The
   * display reads their software copies and the PWM/PB5 command flags. */
  lv_label_set_text_fmt((lv_obj_t *)(output_debug_label_slots_08013738[2]),"Bu:%4d",*debug_bu_ccr2_value_ptr_08013760);
  lv_label_set_text_fmt((lv_obj_t *)(output_debug_label_slots_08013738[3]),"Bo:%4d",*debug_bo_ccr1_value_ptr_0801376c);
  /* Set_Volt is the request passed to the voltage-ratio PWM seeding
   * routine when the operator edits it. Vo above is the measured output. */
  lv_label_set_text_fmt((lv_obj_t *)(output_debug_label_slots_08013738[4]),fmt_debug_voltage_setpoint_0801377b + 1,*debug_voltage_setpoint_mv_08013778);
  lv_label_set_text_fmt((lv_obj_t *)(output_debug_label_slots_08013738[5]),"PWM_en:%s",off_on_text[*debug_pwm_enabled_flag_ptr_0801378c]);
  lv_label_set_text_fmt((lv_obj_t *)(output_debug_label_slots_08013738[6]),fmt_debug_relay_enabled_0801379f + 1,off_on_text[*debug_relay_enabled_flag_0801379c]);
  if ((stock_charger_input_status->fault_code == 0) && (stock_charger_control->fault_code == 0)) {
    lv_label_set_text((lv_obj_t *)(*calibration_status_label_slot_080137b8),text_debug_no_fault_08013750);
  }
  else {
    fault_code = (uint)stock_charger_input_status->fault_code;
    if (fault_code == 0) {
      fault_code = (uint)stock_charger_control->fault_code;
    }
    lv_label_set_text((lv_obj_t *)(*calibration_status_label_slot_080137b8),
                 *(undefined4 *)
                  (localized_fault_message_table_080137b4 + STOCK_SECONDARY_SETTINGS.fields.language_index * 0x60 + (fault_code - 1) * 4));
  }
  /* Highlight the selected control in red (RGB565 0xF800) and reset
   * the previous control to white. The keypad cycles through these five rows. */
  switch(*output_debug_selected_control_ptr_080137bc) {
  case 0: /* Bu / TIM1 CCR2 */
    selected_bu_color = (undefined2)debug_off_on_and_color_table_0801371c[2];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0x98) = selected_bu_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[2]));
    normal_relay_color = (undefined2)debug_off_on_and_color_table_0801371c[3];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0x188) = normal_relay_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[6]));
    break;
  case 1: /* Bo / TIM1 CCR1 */
    selected_bo_color = (undefined2)debug_off_on_and_color_table_0801371c[4];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0xd4) = selected_bo_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[3]));
    normal_bu_color = (undefined2)debug_off_on_and_color_table_0801371c[5];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0x98) = normal_bu_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[2]));
    break;
  case 2: /* Set_Volt / mV */
    selected_setpoint_color = (undefined2)debug_off_on_and_color_table_0801371c[6];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0x110) = selected_setpoint_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[4]));
    normal_bo_color = (undefined2)debug_off_on_and_color_table_0801371c[7];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0xd4) = normal_bo_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[3]));
    break;
  case 3: /* PWM_en / TIM1 channels */
    selected_pwm_color = (undefined2)debug_off_on_and_color_table_0801371c[8];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0x14c) = selected_pwm_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[5]));
    normal_setpoint_color = (undefined2)debug_off_on_and_color_table_0801371c[9];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0x110) = normal_setpoint_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[4]));
    lv_obj_align((lv_obj_t *)(output_debug_label_slots_08013738[6]),(lv_obj_t *)(output_debug_label_slots_08013738[5]),0x13,5,0);
    break;
  case 4: /* Rel_en / PB5 output enable */
    selected_relay_color = (undefined2)debug_off_on_and_color_table_0801371c[10];
    *(undefined2 *)(output_debug_style_array_addr_080137c0 + 0x188) = selected_relay_color;
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[6]));
    *(short *)(output_debug_style_array_addr_080137c0 + 0x14c) = (short)debug_off_on_and_color_table_0801371c[0xb];
    lv_obj_refresh_style((lv_obj_t *)(output_debug_label_slots_08013738[5]));
    lv_obj_align((lv_obj_t *)(output_debug_label_slots_08013738[6]),(lv_obj_t *)(output_debug_label_slots_08013738[5]),0x13,5,0);
  }
  return;
}

void clear_main_charger_screen(void)

{
  *dashboard_dc_view_latched = 0;
  if (*dashboard_refresh_timer != 0) {
    lv_task_del(*dashboard_refresh_timer);
    *dashboard_refresh_timer = 0;
  }
  lv_obj_clean(main_charger_screen_root);
  return;
}

static void clear_calibrate_screen(void)

{
  lv_task_del(*DAT_08013830);
  lv_obj_clean(calibrate_screen_root);
  return;
}

static void clear_cell_monitor_screen(void)

{
  lv_task_del(cell_monitor_update_task);
  lv_obj_clean(cell_monitor_screen_root);
  return;
}

void clear_charge_setting_screen(void)

{
  lv_obj_clean(charge_setting_screen_root);
  return;
}

/* 0x08013864 - Delete the children of the System Setting screen container. */
static void clear_system_settings_menu_screen(void)

{
  lv_obj_clean(system_setting_screen_root);
  return;
}

static void clear_task_parameters_screen(void)

{
  lv_obj_clean(task_parameters_screen_root);
  return;
}

void clear_system_settings_preference_screen(void)

{
  lv_obj_clean(system_settings_screen_root);
  return;
}

/* 0x080138B0 - Remove the Battery Meter update task and widgets. */
static void clear_battery_meter_screen(void)

{
  lv_task_del(battery_meter_widgets.refresh_task);
  lv_obj_clean(battery_meter_screen_root);
  return;
}

static void clear_system_info_screen(void)

{
  lv_obj_clean(system_info_screen_root);
  return;
}

/* 0x080138DC - Delete the Factory Settings screen widgets. */
static void clear_factory_settings_screen(void)

{
  lv_obj_clean(factory_settings_screen_root);
  return;
}

/* 0x080138EC - Delete the System Upgrade screen widgets. */
static void clear_system_upgrade_screen(void)

{
  lv_obj_clean(system_upgrade_screen_root);
  return;
}

static void clear_voltage_calibration_screen(void)

{
  lv_task_del(*voltage_calibration_refresh_timer);
  lv_obj_clean(voltage_calibration_screen_root);
  return;
}

static void clear_regulatory_screen(void)

{
  lv_obj_clean(regulatory_screen_root);
  return;
}

void clear_dc_input_source_screen(void)

{
  unsigned row_index;

  if (((stock_charger_input_status->fault_code == CHARGER_FAULT_DC_INPUT_TOO_LOW) || (stock_charger_input_status->fault_code == CHARGER_FAULT_MINIMUM_INPUT_VOLTAGE)) && (*DAT_080139bc == '\0')) {
    stock_charger_input_status->fault_code = CHARGER_FAULT_NONE;
  }
  for (row_index = 0; row_index < 4; ++row_index) {
    if (stock_dc_input_rows[row_index] != 0) {
      lv_obj_set_event_cb(stock_dc_input_rows[row_index], NULL);
      lv_obj_del(stock_dc_input_rows[row_index]);
      stock_dc_input_rows[row_index] = NULL;
    }
  }
  lv_obj_set_event_cb(stock_dc_input_widgets->list, NULL);
  lv_obj_del(stock_dc_input_widgets->list);
  stock_dc_input_widgets->list = 0;
  if (stock_dc_input_widgets->cutoff_voltage_label != 0) {
    lv_obj_set_event_cb(stock_dc_input_widgets->cutoff_voltage_label, NULL);
    lv_obj_del(stock_dc_input_widgets->cutoff_voltage_label);
    stock_dc_input_widgets->cutoff_voltage_label = 0;
  }
  lv_obj_clean(dc_input_source_screen_root);
  return;
}

/* 0x08013BBC - Build the startup safety warning over the main screen. */
lv_obj_t *build_startup_warning_overlay(lv_obj_t *parent)

{
  lv_obj_t *overlay;
  lv_obj_t *notice_panel;
  lv_obj_t *warning_icon_label;
  lv_obj_t *warning_title_label;
  lv_obj_t *supervision_warning_label;
  lv_obj_t *lipo_notice_label;
  lv_obj_t *notice_divider;
  undefined2 title_rgb565;
  undefined2 icon_rgb565;
  undefined2 panel_gradient_rgb565;
  undefined2 panel_main_rgb565;
  undefined2 frame_gradient_rgb565;
  undefined2 frame_main_rgb565;

  overlay = lv_obj_create(parent,0);
  lv_style_copy(DAT_08013e28,DAT_08013e24);
  frame_main_rgb565 = (undefined2)*DAT_08013e2c;
  *(undefined2 *)(DAT_08013e28 + 2) = frame_main_rgb565;
  frame_gradient_rgb565 = (undefined2)DAT_08013e2c[1];
  *(undefined2 *)(DAT_08013e28 + 4) = frame_gradient_rgb565;
  lv_obj_set_size(overlay,0xa0,0x80);
  lv_obj_set_style(overlay,DAT_08013e28);
  lv_obj_align(overlay,parent,1,0,0);
  notice_panel = lv_obj_create(overlay,0);
  lv_style_copy(DAT_08013e30,DAT_08013e28);
  panel_main_rgb565 = (undefined2)DAT_08013e2c[2];
  *(undefined2 *)(DAT_08013e30 + 2) = panel_main_rgb565;
  panel_gradient_rgb565 = (undefined2)DAT_08013e2c[3];
  *(undefined2 *)(DAT_08013e30 + 4) = panel_gradient_rgb565;
  lv_obj_set_size(notice_panel,0xa0,0x3a);
  lv_obj_set_style(notice_panel,DAT_08013e30);
  lv_obj_align(notice_panel,overlay,1,0,0x46);
  warning_icon_label = lv_label_create(overlay,0);
  warning_title_label = lv_label_create(overlay,0);
  supervision_warning_label = lv_label_create(overlay,0);
  lipo_notice_label = lv_label_create(notice_panel,0);
  notice_divider = lv_obj_create(notice_panel,0);
  /* LVGL draws U+E611 as a single glyph in the custom icon font.
   * The 35x31, 2-bpp bitmap is at 0x08051BDF in flash.
   * Glyph descriptor 135 is at 0x08052228. The label style supplies the color.
   */
  lv_style_copy(warning_icon_style_addr_08013e38,DAT_08013e34);
  *(undefined4 *)(warning_icon_style_addr_08013e38 + 0x24) = warning_icon_font;
  icon_rgb565 = (undefined2)DAT_08013e2c[4];
  *(undefined2 *)(warning_icon_style_addr_08013e38 + 0x20) = icon_rgb565;
  lv_label_set_align(warning_icon_label,0);
  lv_obj_set_style(warning_icon_label, warning_icon_style_addr_08013e38);
  lv_label_set_text(warning_icon_label,&warning_icon_utf8_08013e40);
  lv_obj_align(warning_icon_label,overlay,1,5,0xf);
  lv_style_copy(startup_warning_title_style,DAT_08013e34);
  *(undefined4 *)(startup_warning_title_style + 0x24) = _DAT_08013e48;
  title_rgb565 = (undefined2)DAT_08013e2c[5];
  *(undefined2 *)(startup_warning_title_style + 0x20) = title_rgb565;
  lv_obj_set_style(warning_title_label, startup_warning_title_style);
  lv_label_set_text(warning_title_label,s_WARNING__08013e4b + 1);
  lv_obj_align(warning_title_label,warning_icon_label,0x12,10,0xfffffff1);
  lv_style_copy(startup_warning_message_style,DAT_08013e34);
  *(undefined4 *)(startup_warning_message_style + 0x24) = _DAT_08013e5c;
  *(undefined2 *)(startup_warning_message_style + 0x20) = 0;
  startup_warning_message_style->text.line_space = -4;
  lv_label_set_long_mode(supervision_warning_label,0);
  lv_label_set_align(supervision_warning_label,0);
  lv_obj_set_style(supervision_warning_label, startup_warning_message_style);
  lv_label_set_text(supervision_warning_label,str_never_use_the_charger_unsupervised_08013e5f + 1);
  lv_obj_align(supervision_warning_label,warning_title_label,0xc,0xfffffffb,0xfffffffc);
  lv_style_copy(DAT_08013e8c,DAT_08013e88);
  *(undefined2 *)(DAT_08013e8c + 2) = 0;
  *(undefined2 *)(DAT_08013e8c + 4) = 0;
  lv_obj_set_size(notice_divider,0xa0,2);
  lv_obj_set_style(notice_divider,DAT_08013e8c);
  lv_obj_align(notice_divider,notice_panel,1,0,0);
  lv_style_copy(startup_warning_hint_style,DAT_08013e34);
  *(undefined4 *)(startup_warning_hint_style + 0x24) = DAT_08013e94;
  *(undefined2 *)(startup_warning_hint_style + 0x20) = 0;
  startup_warning_hint_style->text.letter_space = 0;
  startup_warning_hint_style->text.line_space = -3;
  lv_label_set_long_mode(lipo_notice_label,1);
  lv_obj_set_size(lipo_notice_label,0x96,0);
  lv_label_set_align(lipo_notice_label,0);
  lv_obj_set_style(lipo_notice_label, startup_warning_hint_style);
  lv_label_set_text(lipo_notice_label,lipo_safety_notice_text_ptr_08013e98);
  lv_obj_align(lipo_notice_label,notice_divider,0xd,0,0);
  return overlay;
}

/* 0x08019528 - Build the value next to "Battery Cell:" using "%dS(%d.%dV)".
 * Settings +3 holds the working series cell count. With no balance connector,
 * load the remembered count from settings +4 + chemistry_index.
 * PB (chemistry 6) uses 3S = 6.0 V, 6S = 12.0 V, 12S = 24.0 V nominal.
 * An unsupported PB count is replaced with 6S in the working setting.
 * The factory per-chemistry defaults at 0x08040854 also store 6S for PB (+0x0a).
 * Other chemistries multiply the series count by their nominal cell voltage.
 */
void build_battery_cell_value_label(lv_obj_t *menu_panel)

{
  lv_obj_t *value_label;
  uint chemistry_index;
  uint nominal_pack_mv;

  chemistry_index = (uint)STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
  if (6 < chemistry_index) {
    chemistry_index = 0;
  }
  value_label = lv_label_create(menu_panel,0);
  stock_charge_setting_widgets->cell_count_label = value_label;
  lv_obj_set_style(stock_charge_setting_widgets->cell_count_label, battery_cell_value_style_addr_0801962c);
  if (stock_charger_runtime->balance_connected == 0) {
    STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells = *(undefined1 *)(battery_task_settings_addr_08019624 + 4 + chemistry_index);
  }
  if ((chemistry_index < 4) && (6 < STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells)) {
    STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells = 4;
  }
  else if ((chemistry_index < 6) && (STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells > 16)) {
    STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells = 4;
  }
  if (chemistry_index == 6) { /* PB, lead-acid */
    if (STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells == 3) {
      nominal_pack_mv = 6000;
    }
    else if (STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells == 6) {
      nominal_pack_mv = 12000;
    }
    else if (STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells == 12) {
      nominal_pack_mv = 24000;
    }
    else {
      STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells = 6;
      nominal_pack_mv = 12000;
    }
  }
  else {
    nominal_pack_mv = (uint)(ushort)(*(short *)(nominal_cell_mv_table_addr_08019634 + chemistry_index * 2) *
                          (ushort)STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells);
  }
  lv_label_set_text_fmt(stock_charge_setting_widgets->cell_count_label,"%dS(%d.%dV)",STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells,nominal_pack_mv / 1000,
               (nominal_pack_mv % 1000) / 100);
  lv_obj_align(stock_charge_setting_widgets->cell_count_label,stock_charge_setting_rows[CHARGE_SETTING_ROW_CELL_COUNT],8,0xfffffffb,0);
  lv_obj_set_auto_realign(stock_charge_setting_widgets->cell_count_label,1);
  return;
}

/* 0x08019648 - Attach the value label to the Condition row, then load and format its preset. Manual pp. 14, 18 and 21. */
void build_condition_value_label(lv_obj_t *menu_panel)

{
  lv_obj_t *condition_value_label;

  is_battery_discharge_task_selected();
  condition_value_label = lv_label_create(menu_panel,0);
  stock_charge_setting_widgets->condition_label = condition_value_label;
  lv_obj_set_style(stock_charge_setting_widgets->condition_label, DAT_08019698);
  load_condition_preset_and_update_label(1);
  lv_obj_align(stock_charge_setting_widgets->condition_label,stock_charge_setting_rows[CHARGE_SETTING_ROW_CONDITION],8,0xfffffff6,0);
  lv_obj_set_auto_realign(stock_charge_setting_widgets->condition_label,1);
  return;
}

/* 0x080196A0 - Create and seed the calibration diagnostics labels. */
static void update_calibdiag_screen(lv_obj_t *diagnostic_panel)

{
  undefined4 *label_slots;
  lv_obj_t *input_output_label;
  lv_obj_t *new_label;
  uint style_index;
  uint cell_4_mv;
  uint diagnostic_row;

  for (style_index = 2; style_index < 7; style_index = style_index + 1 & 0xff) {
    lv_style_copy(calibdiag_row_styles_addr_08019854 + style_index * 0x3c,calibdiag_base_label_style_08019858);
  }
  input_output_label = lv_label_create(diagnostic_panel,0);
  label_slots = calibdiag_label_slots_0801985c;
  /* Vi and Vo are input and output voltage in mV. */
  *calibdiag_label_slots_0801985c = input_output_label;
  lv_obj_set_style((lv_obj_t *)(*label_slots), calibdiag_base_label_style_08019858);
  lv_label_set_text_fmt((lv_obj_t *)(*calibdiag_label_slots_0801985c),s_Vi__05dmV_Vo__05dmV_08019868,*stock_charger_control->input_voltage_mv,
               stock_charger_runtime->output_voltage_mv);
  lv_label_set_align((lv_obj_t *)(*calibdiag_label_slots_0801985c),0);
  lv_obj_align((lv_obj_t *)(*calibdiag_label_slots_0801985c),diagnostic_panel,1,2,0);
  new_label = lv_label_create(diagnostic_panel,0);
  label_slots = calibdiag_label_slots_0801985c;
  /* Six numbered cell readings in mV, two per line. */
  calibdiag_label_slots_0801985c[1] = new_label;
  lv_obj_set_style((lv_obj_t *)(label_slots[1]), calibdiag_base_label_style_08019858);
  lv_label_set_align((lv_obj_t *)(calibdiag_label_slots_0801985c[1]),0);
  cell_4_mv = (uint)stock_charger_runtime->cells.measured_mv[3];
  lv_label_set_text_fmt((lv_obj_t *)(calibdiag_label_slots_0801985c[1]),s_1__04dmV_2__04dmV_3__04dmV_4__04_08019880,
               stock_charger_runtime->cells.measured_mv[0],stock_charger_runtime->cells.measured_mv[1],
               stock_charger_runtime->cells.measured_mv[2],cell_4_mv,stock_charger_runtime->cells.measured_mv[4],
               stock_charger_runtime->cells.measured_mv[5]);
  lv_obj_align((lv_obj_t *)(calibdiag_label_slots_0801985c[1]),(lv_obj_t *)(*calibdiag_label_slots_0801985c),0xc,0,0);
  lv_obj_set_auto_realign((lv_obj_t *)(calibdiag_label_slots_0801985c[1]),1);
  new_label = lv_label_create(diagnostic_panel,(lv_obj_t *)(calibdiag_label_slots_0801985c[1]));
  label_slots = calibdiag_label_slots_0801985c;
  /* Co and midC are current fields in mA. Setup seeds both from state +0x34. */
  calibdiag_label_slots_0801985c[2] = new_label;
  lv_obj_set_style((lv_obj_t *)(label_slots[2]), calibdiag_row_styles_addr_08019854 + 0x78);
  lv_label_set_text_fmt((lv_obj_t *)(calibdiag_label_slots_0801985c[2]),s_Co__dmA_midC__dmA_080198b8,stock_charger_runtime->charge_current_ma,
               stock_charger_runtime->charge_current_ma);
  lv_label_set_align((lv_obj_t *)(calibdiag_label_slots_0801985c[2]),0);
  lv_obj_align((lv_obj_t *)(calibdiag_label_slots_0801985c[2]),(lv_obj_t *)(calibdiag_label_slots_0801985c[1]),0xc,0,0);
  /* Blank slots 3-5. The manual PWM diagnostic view uses them for Bo, Set Volt and PWM en. */
  for (diagnostic_row = 3; diagnostic_row < 6; diagnostic_row = diagnostic_row + 1 & 0xff) {
    new_label = lv_label_create(diagnostic_panel,(lv_obj_t *)(calibdiag_label_slots_0801985c[1]));
    calibdiag_label_slots_0801985c[diagnostic_row] = new_label;
    lv_obj_set_style((lv_obj_t *)(calibdiag_label_slots_0801985c[diagnostic_row]), calibdiag_row_styles_addr_08019854 + diagnostic_row * 0x3c);
    lv_label_set_text((lv_obj_t *)(calibdiag_label_slots_0801985c[diagnostic_row]),&calibdiag_blank_text_080198cc);
    lv_label_set_align((lv_obj_t *)(calibdiag_label_slots_0801985c[diagnostic_row]),0);
    lv_obj_align((lv_obj_t *)(calibdiag_label_slots_0801985c[diagnostic_row]),(lv_obj_t *)(calibdiag_label_slots_0801985c[diagnostic_row - 1]),0xc,0,0);
  }
  new_label = lv_label_create(diagnostic_panel,(lv_obj_t *)(calibdiag_label_slots_0801985c[1]));
  label_slots = calibdiag_label_slots_0801985c;
  /* Blank final slot. The manual PWM diagnostic view uses it for Rel en. */
  calibdiag_label_slots_0801985c[6] = new_label;
  lv_obj_set_style((lv_obj_t *)(label_slots[6]), calibdiag_last_label_style_080198d0);
  lv_label_set_text((lv_obj_t *)(calibdiag_label_slots_0801985c[6]),&calibdiag_blank_text_080198cc);
  lv_label_set_align((lv_obj_t *)(calibdiag_label_slots_0801985c[6]),0);
  lv_obj_align((lv_obj_t *)(calibdiag_label_slots_0801985c[6]),(lv_obj_t *)(calibdiag_label_slots_0801985c[5]),0x13,5);
}

/* 0x080198D4 - Show the configured Charge Current for the selected chemistry.
 * Settings +0x1e is a per-chemistry array in mA. A value above 10000 is reset to 5000.
 * Format whole amps and the tenths digit with "%d.%dA", truncating finer precision. */
void build_charge_current_value_label(lv_obj_t *menu_panel,lv_obj_t *charge_current_row)

{
  lv_obj_t *value_label;
  uint chemistry_index;

  chemistry_index = (uint)STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
  if (6 < chemistry_index) {
    chemistry_index = 0;
  }
  value_label = lv_label_create(menu_panel,stock_charge_setting_widgets->battery_type_label);
  stock_charge_setting_widgets->charge_current_label = value_label;
  if (10000 < STOCK_PRIMARY_SETTINGS.fields.charge_current_by_chemistry_ma[chemistry_index]) {
    STOCK_PRIMARY_SETTINGS.fields.charge_current_by_chemistry_ma[chemistry_index] = 5000;
  }
  lv_label_set_text_fmt(stock_charge_setting_widgets->charge_current_label,"%d.%dA",STOCK_PRIMARY_SETTINGS.fields.charge_current_by_chemistry_ma[chemistry_index] / 1000,
               ((uint)STOCK_PRIMARY_SETTINGS.fields.charge_current_by_chemistry_ma[chemistry_index] % 1000) / 100);
  lv_obj_align(stock_charge_setting_widgets->charge_current_label,charge_current_row,8,0xfffffff6,0);
  lv_obj_set_auto_realign(stock_charge_setting_widgets->charge_current_label,1);
  return;
}

/* 0x0801997C - Show the configured Discharge Current for the selected chemistry.
 * Settings +0x2c is a per-chemistry array in mA. Values above 2000 are clamped to 2000.
 * Format whole amps and the tenths digit with "%d.%dA", truncating finer precision. */
void build_discharge_current_value_label(lv_obj_t *menu_panel,lv_obj_t *discharge_current_row)

{
  lv_obj_t *value_label;
  uint chemistry_index;

  chemistry_index = (uint)STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
  value_label = lv_label_create(menu_panel,stock_charge_setting_widgets->battery_type_label);
  stock_charge_setting_widgets->discharge_current_label = value_label;
  if (2000 < STOCK_PRIMARY_SETTINGS.fields.discharge_current_by_chemistry_ma[chemistry_index]) {
    STOCK_PRIMARY_SETTINGS.fields.discharge_current_by_chemistry_ma[chemistry_index] = 2000;
  }
  lv_label_set_text_fmt(stock_charge_setting_widgets->discharge_current_label,"%d.%dA",STOCK_PRIMARY_SETTINGS.fields.discharge_current_by_chemistry_ma[chemistry_index] / 1000,
               ((uint)STOCK_PRIMARY_SETTINGS.fields.discharge_current_by_chemistry_ma[chemistry_index] % 1000) / 100);
  lv_obj_align(stock_charge_setting_widgets->discharge_current_label,discharge_current_row,8,0xfffffff6,0);
  lv_obj_set_auto_realign(stock_charge_setting_widgets->discharge_current_label,1);
  return;
}

/* 0x08019A20 - Show the localized value alongside the "Task:" row in Charge Setting.
 * Settings +0x0b receives the saved mode from +0x0c[chemistry]. The selected language
 * table has five pointer slots per chemistry. "%s" displays the chosen string.
 * English lithium row: Balance CHG, Charge, Storage, Discharge, Parallel.
 * English NiMH/NiCd row: Charge, Re-Peak, Cycle_C_D, Cycle_D_C, Discharge.
 * English lead-acid row: Normal, AGM Charge, Cold Charge, Discharge, NULL. */
void build_task_mode_value_label(lv_obj_t *menu_panel)

{
  lv_obj_t *value_label;
  uint chemistry_index;

  chemistry_index = (uint)STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
  if (6 < chemistry_index) {
    chemistry_index = 0;
  }
  value_label = lv_label_create(menu_panel,stock_charge_setting_widgets->battery_type_label);
  stock_charge_setting_widgets->task_mode_label = value_label;
  lv_obj_set_style(stock_charge_setting_widgets->task_mode_label, task_mode_value_style_addr_08019aa8);
  STOCK_PRIMARY_SETTINGS.fields.task.task_mode = *(undefined1 *)(battery_task_settings_addr_08019a9c + 0xc + chemistry_index);
  select_localized_task_mode_table();
  lv_label_set_text_fmt(stock_charge_setting_widgets->task_mode_label,"%s",
               *(undefined4 *)
                (*localized_task_mode_table_slot_08019aac + (uint)STOCK_PRIMARY_SETTINGS.fields.task.chemistry * 0x14 +
                (uint)STOCK_PRIMARY_SETTINGS.fields.task.task_mode * 4));
  lv_obj_align(stock_charge_setting_widgets->task_mode_label,stock_charge_setting_rows[CHARGE_SETTING_ROW_TASK_MODE],8,0xfffffff6,0);
  lv_obj_set_auto_realign(stock_charge_setting_widgets->task_mode_label,1);
  return;
}

/* 0x08019AB8 - Add the bottom-center "< Stop >" status label to the Calibrate diagnostics screen.
 * refresh_calibration_measurements later updates this label as calibration progresses. */
void build_calibrate_status_label(lv_obj_t *calibration_panel)

{
  lv_obj_t *new_label;

  lv_style_copy(calibrate_status_style_addr_08019b34,calibrate_title_style_addr_08019b30);
  *(undefined4 *)(calibrate_status_style_addr_08019b34 + 0x24) = calibrate_status_font_ptr_08019b38;
  *(short *)(calibrate_status_style_addr_08019b34 + 0x20) = (short)*calibrate_status_initial_color_ptr_08019b3c;
  new_label = lv_label_create(calibration_panel,0);
  *calibrate_status_label_slot_08019b40 = new_label;
  lv_obj_set_style((lv_obj_t *)(*calibrate_status_label_slot_08019b40), calibrate_status_style_addr_08019b34);
  lv_label_set_long_mode((lv_obj_t *)(*calibrate_status_label_slot_08019b40),4);
  lv_obj_set_size((lv_obj_t *)(*calibrate_status_label_slot_08019b40),0x8c,0x12);
  lv_label_set_align((lv_obj_t *)(*calibrate_status_label_slot_08019b40),1);
  lv_label_set_text((lv_obj_t *)(*calibrate_status_label_slot_08019b40),text_calibrate_stop_08019b44);
  lv_obj_align((lv_obj_t *)(*calibrate_status_label_slot_08019b40),calibration_panel,5,0,0);
  return;
}

/* 0x08019B50 - Build three labels for the voltage Calibration screen footer.
 * Left: U+E6BA curved back arrow. Center: "< Stop >" status. Right: U+EC61 circled play triangle.
 * Both icons are bitmaps in the font at 0x20001AF8, inherited from the title style.
 * The keypad handler exits when Back is selected or starts calibration on Play. */
void build_voltage_calibration_footer(lv_obj_t *calibration_panel)

{
  lv_obj_t *new_label;

  lv_style_copy(voltage_calibration_status_style_addr_08019c44,voltage_calibration_title_style_addr_08019c40);
  *(undefined4 *)(voltage_calibration_status_style_addr_08019c44 + 0x24) = voltage_calibration_font_ptr_08019c48;
  *(short *)(voltage_calibration_status_style_addr_08019c44 + 0x20) = (short)*voltage_calibration_status_initial_color_ptr_08019c4c;
  new_label = lv_label_create(calibration_panel,0);
  *voltage_calibration_status_label_slot_08019c50 = new_label;
  lv_obj_set_style((lv_obj_t *)(*voltage_calibration_status_label_slot_08019c50), voltage_calibration_status_style_addr_08019c44);
  lv_label_set_long_mode((lv_obj_t *)(*voltage_calibration_status_label_slot_08019c50),4);
  lv_obj_set_size((lv_obj_t *)(*voltage_calibration_status_label_slot_08019c50),100,0x14);
  lv_label_set_align((lv_obj_t *)(*voltage_calibration_status_label_slot_08019c50),1);
  lv_label_set_text((lv_obj_t *)(*voltage_calibration_status_label_slot_08019c50),text_voltage_calibration_stop_08019c54);
  lv_obj_align((lv_obj_t *)(*voltage_calibration_status_label_slot_08019c50),calibration_panel,5,0,0);
  lv_style_copy(&voltage_calibration_play_style,voltage_calibration_title_style_addr_08019c40);
  new_label = lv_label_create(calibration_panel,0);
  voltage_calibration_play_label = new_label;
  lv_obj_set_style(voltage_calibration_play_label, &voltage_calibration_play_style);
  lv_label_set_text(voltage_calibration_play_label,text_voltage_calibration_play_icon_08019c68);
  lv_obj_align(voltage_calibration_play_label,calibration_panel,6,0xfffffffb,0);
  lv_style_copy(&voltage_calibration_back_style,voltage_calibration_title_style_addr_08019c40);
  new_label = lv_label_create(calibration_panel,0);
  voltage_calibration_back_label = new_label;
  lv_obj_set_style(voltage_calibration_back_label, &voltage_calibration_back_style);
  lv_label_set_text(voltage_calibration_back_label,text_voltage_calibration_back_icon_08019c74);
  lv_obj_align(voltage_calibration_back_label,calibration_panel,4,5,0);
  return;
}

/* 0x08019C78 - Fill the Battery Type row from the chemistry name table. Manual pp. 13, 17 and 20. */
static void build_battery_type_value_label(lv_obj_t *menu_panel)

{
  lv_obj_t *value_label;

  value_label = lv_label_create(menu_panel, NULL);
  stock_charge_setting_widgets->battery_type_label = value_label;
  lv_obj_set_style(stock_charge_setting_widgets->battery_type_label, DAT_08019cdc);
  if (6 < STOCK_PRIMARY_SETTINGS.fields.task.chemistry) {
    STOCK_PRIMARY_SETTINGS.fields.task.chemistry = 0;
  }
  lv_label_set_text_fmt(stock_charge_setting_widgets->battery_type_label,"%s",
               *(undefined4 *)(battery_chemistry_name_table_addr_08019ce4 + (uint)STOCK_PRIMARY_SETTINGS.fields.task.chemistry * 4));
  lv_obj_align(stock_charge_setting_widgets->battery_type_label,stock_charge_setting_rows[CHARGE_SETTING_ROW_BATTERY_TYPE],8,0xfffffff6,0);
  lv_obj_set_auto_realign(stock_charge_setting_widgets->battery_type_label,1);
  return;
}

static charger_output_mode_t get_dashboard_output_direction(void)

{
  charger_output_mode_t direction;

  direction = stock_charger_runtime->output_mode;
  if (((STOCK_PRIMARY_SETTINGS.fields.task.chemistry < 4) && (STOCK_PRIMARY_SETTINGS.fields.task.task_mode == 2)) &&
     (0xa9 < stock_charger_runtime->task_status)) {
    if (*DAT_0801a450 == '\x01') {
      direction = CHARGER_OUTPUT_DISCHARGE;
    }
    else if (*DAT_0801a450 == '\x02') {
      direction = CHARGER_OUTPUT_CHARGE;
    }
  }
  return direction;
}

/* 0x0801AB24 - Build the Charge Setting list and its value labels. Task mode selects which current rows appear. */
void build_charge_setting_menu(lv_obj_t *menu_panel)

{
  lv_obj_t *menu_widget;
  uint row_index;

  init_shared_menu_list_styles(telemetry_font);
  menu_widget = lv_list_create(menu_panel,0);
  stock_charge_setting_widgets->list = menu_widget;
  lv_obj_set_size(stock_charge_setting_widgets->list,0xa0,100);
  lv_obj_align(stock_charge_setting_widgets->list,menu_panel,1,0,0);
  lv_list_set_style(stock_charge_setting_widgets->list,LV_LIST_STYLE_BG,&shared_menu_list_styles.background);
  lv_list_set_style(stock_charge_setting_widgets->list,LV_LIST_STYLE_SCRL,&shared_menu_list_styles.scrollable);
  lv_list_set_style(stock_charge_setting_widgets->list,LV_LIST_STYLE_BTN_REL,&shared_menu_list_styles.released_row);
  lv_list_set_style(stock_charge_setting_widgets->list,LV_LIST_STYLE_BTN_PR,&shared_menu_list_styles.pressed_row);
  for (row_index = 0; row_index < 0xb; row_index = row_index + 1 & 0xff) {
    stock_charge_setting_rows[row_index] = 0;
    if ((row_index < 4) || (row_index == 9)) {
      charge_setting_row_visible[row_index] = 1;
    }
    else {
      charge_setting_row_visible[row_index] = 0;
    }
  }
  menu_widget = lv_list_add_btn(stock_charge_setting_widgets->list,0,
                       battery_type_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_charge_setting_rows[CHARGE_SETTING_ROW_BATTERY_TYPE] = menu_widget;
  menu_widget = lv_list_get_btn_label(menu_widget);
  lv_label_set_long_mode(menu_widget,5);
  menu_widget = lv_list_add_btn(stock_charge_setting_widgets->list,0,
                       cell_count_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_charge_setting_rows[CHARGE_SETTING_ROW_CELL_COUNT] = menu_widget;
  menu_widget = lv_list_add_btn(stock_charge_setting_widgets->list,0,
                       task_mode_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_charge_setting_rows[CHARGE_SETTING_ROW_TASK_MODE] = menu_widget;
  menu_widget = lv_list_add_btn(stock_charge_setting_widgets->list,0,
                       condition_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_charge_setting_rows[CHARGE_SETTING_ROW_CONDITION] = menu_widget;
  build_battery_type_value_label(menu_panel);
  build_battery_cell_value_label(menu_panel);
  build_task_mode_value_label(menu_panel);
  build_condition_value_label(menu_panel);
  lv_obj_set_event_cb(stock_charge_setting_widgets->list,charge_setting_menu_event_cb);
  lv_obj_set_event_cb(stock_charge_setting_rows[CHARGE_SETTING_ROW_BATTERY_TYPE],charge_setting_menu_event_cb);
  lv_obj_set_event_cb(stock_charge_setting_rows[CHARGE_SETTING_ROW_CELL_COUNT],charge_setting_menu_event_cb);
  lv_obj_set_event_cb(stock_charge_setting_rows[CHARGE_SETTING_ROW_TASK_MODE],charge_setting_menu_event_cb);
  lv_obj_set_event_cb(stock_charge_setting_rows[CHARGE_SETTING_ROW_CONDITION],charge_setting_menu_event_cb);
  update_charge_setting_row_visibility();
  if (charge_setting_row_visible[CHARGE_SETTING_ROW_CHARGE_CURRENT] == 1) {
    menu_widget = lv_list_add_btn(stock_charge_setting_widgets->list,0,
                         charge_current_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    stock_charge_setting_rows[CHARGE_SETTING_ROW_CHARGE_CURRENT] = menu_widget;
    build_charge_current_value_label(menu_panel,stock_charge_setting_rows[CHARGE_SETTING_ROW_CHARGE_CURRENT]);
    lv_obj_set_event_cb(stock_charge_setting_rows[CHARGE_SETTING_ROW_CHARGE_CURRENT],charge_setting_menu_event_cb);
  }
  if (charge_setting_row_visible[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] == 1) {
    menu_widget = lv_list_add_btn(stock_charge_setting_widgets->list,0,
                         discharge_current_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    stock_charge_setting_rows[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] = menu_widget;
    build_discharge_current_value_label(menu_panel,stock_charge_setting_rows[CHARGE_SETTING_ROW_DISCHARGE_CURRENT]);
    lv_obj_set_event_cb(stock_charge_setting_rows[CHARGE_SETTING_ROW_DISCHARGE_CURRENT],charge_setting_menu_event_cb);
  }
  if (charge_setting_row_visible[CHARGE_SETTING_ROW_CYCLE_COUNT] == 1) {
    menu_widget = lv_list_add_btn(stock_charge_setting_widgets->list,0,
                         cycle_count_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    stock_charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_COUNT] = menu_widget;
    menu_widget = lv_label_create(menu_panel,stock_charge_setting_widgets->battery_type_label);
    stock_charge_setting_widgets->cycle_count_label = menu_widget;
    if (5 < STOCK_PRIMARY_SETTINGS.fields.cycle_count) {
      STOCK_PRIMARY_SETTINGS.fields.cycle_count = 1;
    }
    lv_label_set_text_fmt(stock_charge_setting_widgets->cycle_count_label,"%d",STOCK_PRIMARY_SETTINGS.fields.cycle_count);
    lv_obj_align(stock_charge_setting_widgets->cycle_count_label,stock_charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_COUNT],8,0xffffffec,0);
    lv_obj_set_auto_realign(stock_charge_setting_widgets->cycle_count_label,1);
    lv_obj_set_event_cb(stock_charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_COUNT],charge_setting_menu_event_cb);
  }
  if (charge_setting_row_visible[CHARGE_SETTING_ROW_CYCLE_DELAY] == 1) {
    menu_widget = lv_list_add_btn(stock_charge_setting_widgets->list,0,
                         cycle_delay_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    stock_charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_DELAY] = menu_widget;
    menu_widget = lv_label_create(menu_panel,stock_charge_setting_widgets->battery_type_label);
    stock_charge_setting_widgets->cycle_delay_label = menu_widget;
    if (STOCK_PRIMARY_SETTINGS.fields.cycle_delay_minutes > 120) {
      STOCK_PRIMARY_SETTINGS.fields.cycle_delay_minutes = 10;
    }
    lv_label_set_text_fmt(menu_widget, "%d %s", (int)STOCK_PRIMARY_SETTINGS.fields.cycle_delay_minutes,
                          localized_minute_unit(STOCK_SECONDARY_SETTINGS.fields.language_index));
    lv_obj_align(stock_charge_setting_widgets->cycle_delay_label,stock_charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_DELAY],8,0xfffffff6,0);
    lv_obj_set_auto_realign(stock_charge_setting_widgets->cycle_delay_label,1);
    lv_obj_set_event_cb(stock_charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_DELAY],charge_setting_menu_event_cb);
  }
  if (charge_setting_row_visible[CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF] == 1) {
    menu_widget = lv_list_add_btn(stock_charge_setting_widgets->list,0,
                         temperature_cutoff_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    stock_charge_setting_rows[CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF] = menu_widget;
    menu_widget = lv_label_create(menu_panel,stock_charge_setting_widgets->battery_type_label);
    stock_charge_setting_widgets->temperature_cutoff_label = menu_widget;
    if (STOCK_PRIMARY_SETTINGS.fields.temperature_cutoff_c > 65) {
      STOCK_PRIMARY_SETTINGS.fields.temperature_cutoff_c = 50;
    }
    lv_label_set_text_fmt(stock_charge_setting_widgets->temperature_cutoff_label,"%d℃ ",STOCK_PRIMARY_SETTINGS.fields.temperature_cutoff_c);
    lv_obj_align(stock_charge_setting_widgets->temperature_cutoff_label,stock_charge_setting_rows[CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF],8,0xffffffec,0);
    lv_obj_set_auto_realign(stock_charge_setting_widgets->temperature_cutoff_label,1);
    lv_obj_set_event_cb(stock_charge_setting_rows[CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF],charge_setting_menu_event_cb);
  }
  menu_widget = lv_list_add_btn(stock_charge_setting_widgets->list,"",
                       start_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_charge_setting_rows[CHARGE_SETTING_ROW_START] = menu_widget;
  menu_widget = lv_list_add_btn(stock_charge_setting_widgets->list,"",
                       back_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_charge_setting_rows[CHARGE_SETTING_ROW_BACK] = menu_widget;
  lv_obj_set_event_cb(stock_charge_setting_rows[CHARGE_SETTING_ROW_START],charge_setting_menu_event_cb);
  lv_obj_set_event_cb(stock_charge_setting_rows[CHARGE_SETTING_ROW_BACK],charge_setting_menu_event_cb);
  for (row_index = 0; row_index < 0xb; row_index = row_index + 1 & 0xff) {
    if (charge_setting_row_visible[row_index] == 1) {
      create_charge_setting_row_highlight(menu_panel, row_index);
    }
  }
  lv_list_set_btn_selected(stock_charge_setting_widgets->list,stock_charge_setting_rows[CHARGE_SETTING_ROW_BATTERY_TYPE]);
  lv_page_set_anim_time(stock_charge_setting_widgets->list,0);
  const uint16_t row_count = lv_list_get_size(stock_charge_setting_widgets->list);
  *DAT_0801af80 = (uint8_t)row_count;
  *DAT_0801af84 = 0;
  stock_charge_setting_widgets->key_target = stock_charge_setting_widgets->list;
  refresh_charge_setting_menu_highlight();
  *DAT_0801af8c = 0;
  return;
}

/* 0x0801AF90 - Build the DC Input, Max Power, Cut-off Voltage and Back rows. */
static void build_dc_input_source_menu(lv_obj_t *menu_panel)

{
  lv_obj_t *menu_widget;
  uint row_index;

  if (stock_charger_input_status->input_voltage_mv <= 18000 ||
      stock_charger_input_status->input_voltage_mv >= 22000) {
    psa100_profile_available = 0;
    highest_selectable_dc_input_profile = DC_INPUT_PROFILE_BATTERY;
  }
  else {
    psa100_profile_available = 1;
    highest_selectable_dc_input_profile = DC_INPUT_PROFILE_PSA100;
  }
  if ((psa100_profile_available == 0) || (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile != DC_INPUT_PROFILE_PSA100)) {
    if ((psa100_profile_available == 0) && (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_PSA100)) {
      STOCK_SECONDARY_SETTINGS.fields.dc_input_profile = DC_INPUT_PROFILE_ADAPTER;
      STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w = default_secondary_settings.fields.input_power_limit_w;
    }
    else if ((STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_BATTERY) && (24000 < STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv))
    {
      STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = 24000;
    }
  }
  else {
    STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w = 100;
  }
  if (((uint)stock_charger_input_status->input_voltage_mv < STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv) &&
     (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_BATTERY)) {
    if (stock_charger_input_status->input_voltage_mv <= 10000) {
      STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = 10000;
    }
    else {
      STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = stock_charger_input_status->input_voltage_mv / 100;
      STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv * 100;
    }
  }
  init_shared_menu_list_styles(telemetry_font);
  menu_widget = lv_list_create(menu_panel,0);
  stock_dc_input_widgets->list = menu_widget;
  lv_obj_set_size(stock_dc_input_widgets->list,0xa0,100);
  lv_obj_align(stock_dc_input_widgets->list, menu_panel, LV_ALIGN_IN_TOP_LEFT, 0, 0);
  lv_list_set_style(stock_dc_input_widgets->list,LV_LIST_STYLE_BTN_REL,&shared_menu_list_styles.released_row);
  lv_list_set_style(stock_dc_input_widgets->list,LV_LIST_STYLE_BTN_PR,&shared_menu_list_styles.pressed_row);
  lv_list_set_style(stock_dc_input_widgets->list,LV_LIST_STYLE_BG,&shared_menu_list_styles.background);
  lv_list_set_style(stock_dc_input_widgets->list,LV_LIST_STYLE_SCRL,&shared_menu_list_styles.scrollable);
  menu_widget = lv_list_add_btn(stock_dc_input_widgets->list,0,
                       dc_input_profile_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_dc_input_rows[0] = menu_widget;
  menu_widget = lv_list_add_btn(stock_dc_input_widgets->list,0,
                       dc_input_power_limit_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_dc_input_rows[1] = menu_widget;
  if (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_BATTERY) {
    menu_widget = lv_list_add_btn(stock_dc_input_widgets->list,0,
                         dc_input_cutoff_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    stock_dc_input_rows[2] = menu_widget;
  }
  menu_widget = lv_list_add_btn(stock_dc_input_widgets->list,"",
                       dc_input_back_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
  stock_dc_input_rows[3] = menu_widget;
  menu_widget = lv_label_create(menu_panel,0);
  stock_dc_input_widgets->profile_label = menu_widget;
  lv_obj_set_style(stock_dc_input_widgets->profile_label, stock_dc_input_value_style);
  lv_label_set_text_fmt(stock_dc_input_widgets->profile_label,"%s",
               stock_dc_input_profile_labels[STOCK_SECONDARY_SETTINGS.fields.language_index][STOCK_SECONDARY_SETTINGS.fields.dc_input_profile]);
  lv_obj_align(stock_dc_input_widgets->profile_label,stock_dc_input_rows[0],8,0xfffffffa,0);
  lv_obj_set_auto_realign(stock_dc_input_widgets->profile_label,1);
  menu_widget = lv_label_create(menu_panel,stock_dc_input_widgets->profile_label);
  stock_dc_input_widgets->max_power_label = menu_widget;
  if ((200 < STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w) || (STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w < 100)) {
    STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w = default_secondary_settings.fields.input_power_limit_w;
  }
  lv_label_set_text_fmt(stock_dc_input_widgets->max_power_label,"%dW ",STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w);
  lv_obj_align(stock_dc_input_widgets->max_power_label,stock_dc_input_rows[1],8,0xfffffffa,0);
  lv_obj_set_auto_realign(stock_dc_input_widgets->max_power_label,1);
  if (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_BATTERY) {
    menu_widget = lv_label_create(menu_panel,stock_dc_input_widgets->profile_label);
    stock_dc_input_widgets->cutoff_voltage_label = menu_widget;
    if ((STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv < 10000) || (28000 < STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv)) {
      STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = default_secondary_settings.fields.input_cutoff_mv;
    }
    lv_label_set_text_fmt(stock_dc_input_widgets->cutoff_voltage_label,s__d__dV_0801b348,STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv / 1000,
                 (STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv % 1000) / 100);
    lv_obj_align(stock_dc_input_widgets->cutoff_voltage_label,stock_dc_input_rows[2],8,0xfffffffa,0);
    lv_obj_set_auto_realign(stock_dc_input_widgets->cutoff_voltage_label,1);
  }
  lv_style_copy(stock_dc_input_unavailable_profile_style, telemetry_panel_template);
  stock_dc_input_unavailable_profile_style->body.main_color = dc_input_profile_popup_style->body.main_color;
  stock_dc_input_unavailable_profile_style->body.grad_color = dc_input_profile_popup_style->body.grad_color;
  stock_dc_input_unavailable_profile_style->text.color.full = 0x528Au;
  lv_list_set_anim_time(stock_dc_input_widgets->list,0);
  lv_obj_set_event_cb(stock_dc_input_widgets->list,dc_input_source_menu_event_cb);
  for (row_index = 0; row_index < 4; row_index = row_index + 1 & 0xff) {
    if ((row_index != 2) || (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_BATTERY)) {
      lv_obj_set_event_cb(stock_dc_input_rows[row_index],dc_input_source_menu_event_cb);
    }
  }
  stock_dc_input_widgets->key_target = stock_dc_input_widgets->list;
  lv_list_set_btn_selected(stock_dc_input_widgets->list,stock_dc_input_rows[0]);
  return;
}

void refresh_charge_setting_row_opacity(void)

{
  unsigned row;

  if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == 0) {
    for (row = 0; row <= CHARGE_SETTING_ROW_BACK; ++row) {
      if (charge_setting_row_visible[row] != 0) {
        charge_setting_highlight_styles[row].body.opa = LV_OPA_TRANSP;
      }
    }
  }
  else {
    for (row = 0; row < CHARGE_SETTING_ROW_BACK; ++row) {
      charge_setting_highlight_styles[row].body.opa = 128;
    }
    if (charge_setting_row_visible[CHARGE_SETTING_ROW_CHARGE_CURRENT] != 0) {
      charge_setting_highlight_styles[CHARGE_SETTING_ROW_CHARGE_CURRENT].body.opa = LV_OPA_TRANSP;
    }
    if (charge_setting_row_visible[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] != 0) {
      charge_setting_highlight_styles[CHARGE_SETTING_ROW_DISCHARGE_CURRENT].body.opa = LV_OPA_TRANSP;
    }
  }
  for (row = 0; row <= CHARGE_SETTING_ROW_BACK; ++row) {
    if (charge_setting_row_visible[row] != 0) {
      lv_obj_refresh_style(charge_setting_highlights[row]);
    }
  }
  return;
}

static void request_screen_transition(b6neo_screen_id_t screen_id)
{
  if ((unsigned int)screen_id < screen_manager.registration_count && !screen_manager.transition_busy) {
    screen_manager.requested_id = screen_id;
    screen_manager.latest_requested_id = screen_id;
    screen_manager.transition_busy = 1;
  }
}

b6neo_screen_id_t get_previous_screen_id(void)
{
  return screen_manager.previous_id;
}

b6neo_screen_id_t get_requested_screen_id(void)
{
  return screen_manager.requested_id;
}

/* Keypad exit paths can replace the queued destination after a pop. */
void set_requested_screen_id(b6neo_screen_id_t screen_id)
{
  screen_manager.requested_id = screen_id;
}

static bool clear_screen_registration(b6neo_screen_id_t screen_id)
{
  if ((unsigned int)screen_id < screen_manager.registration_count) {
    screen_manager.registrations[screen_id] = (screen_registration_t){0};
    return true;
  }
  return false;
}

/* 0x0801E6DC (FUN_0801e6dc) - Refresh the main dashboard in its DC Power layout, including the CC/CV badge and configured setpoints.
 * The caller ignores the inferred return value. */
static void refresh_dc_power_dashboard(void)
{
  uint16_t display_voltage_mv = stock_charger_runtime->displayed_pack_voltage_mv;
  uint16_t display_current_ma = stock_charger_runtime->displayed_output_current_ma;
  const uint8_t language = STOCK_SECONDARY_SETTINGS.fields.language_index;
  const bool constant_voltage = *dc_power_cv_selected != 0;

  if (stock_charger_runtime->output_mode == CHARGER_OUTPUT_IDLE) {
    display_voltage_mv = 0;
    display_current_ma = 0;
  }
  if (display_current_ma < 80) {
    display_current_ma = 0;
  }
  const int32_t display_power_uw = (int32_t)((uint32_t)display_voltage_mv * display_current_ma);
  const uint16_t display_power_w = (uint16_t)(display_power_uw / 1000000);

  dc_power_regulation_badge_style->body.main_color.full = constant_voltage ? 0x280500u : 0xFBE0u;
  dc_power_regulation_badge_style->body.grad_color = dc_power_regulation_badge_style->body.main_color;
  lv_obj_refresh_style(*dc_power_regulation_badge);
  lv_label_set_text(*dc_power_regulation_badge, constant_voltage ? "CV" : "CC");
  lv_label_set_text(*dashboard_title_label, dashboard_dc_power_titles[language]);
  lv_label_set_text_fmt(dashboard->voltage_label, "%0.2f", display_voltage_mv / 1000.0f);
  lv_label_set_text_fmt(dashboard->current_label, "%0.2f", display_current_ma / 1000.0f);
  lv_label_set_text_fmt(dashboard->power_label, "%d", display_power_w);
  lv_label_set_text_fmt(dashboard->elapsed_or_cycle_label, "%s %0.2fV  %0.2fA",
                        dashboard_dc_power_setpoint_captions[language],
                        STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv / 1000.0f,
                        STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma / 1000.0f);
  lv_obj_align(dashboard->elapsed_or_cycle_label, main_charger_screen_root, LV_ALIGN_IN_BOTTOM_MID, 0, -10);
}

void dispatch_active_screen_event(uint32_t event, uint32_t value)
{
  screen_event_callback_t callback = screen_manager.registrations[screen_manager.active_id].event;
  if (callback != NULL) {
    callback(event, value);
  }
}

/* All 15 stock hooks at 0x080137CA through 0x080137E6 are a single BX LR. */
static void ignore_screen_event(uint32_t event, uint32_t value)
{
  (void)event;
  (void)value;
}

/* 0x0801EE38 - Write the four callbacks for a screen ID into the screen manager table. */
static bool register_screen_callbacks(b6neo_screen_id_t screen_id, screen_callback_t initialize,
                                      screen_callback_t update, screen_callback_t cleanup,
                                      screen_event_callback_t event)
{
  if ((unsigned int)screen_id < screen_manager.registration_count) {
    screen_manager.registrations[screen_id] = (screen_registration_t){
      .initialize = initialize,
      .update = update,
      .cleanup = cleanup,
      .event = event,
    };
    return true;
  }
  return false;
}

/* 0x08021608 (FUN_08021608) - Refresh the six Battery Meter cell labels, the Sigma total and localized test status. */
static void refresh_battery_meter_readouts(void)
{
  charger_runtime_measurements_t *runtime = stock_charger_runtime;
  unsigned int visible_cell_count = STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells;
  for (unsigned int cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; ++cell_index) {
    runtime->cells.displayed_mv[cell_index] = runtime->cells.measured_mv[cell_index];
  }
  if (runtime->balance_connected != 1) {
    visible_cell_count = 0;
  }
  for (unsigned int cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; ++cell_index) {
    lv_obj_t *label = battery_meter_widgets.cell_labels[cell_index];
    if (cell_index >= visible_cell_count) {
      lv_label_set_text(label, "  ");
    }
    else if (battery_meter_resistance_view == BATTERY_METER_VIEW_RESISTANCE) {
      lv_label_set_text_fmt(label, "%s %03d", cell_number_glyphs[cell_index],
                           (int)runtime->cell_resistance_mohm[cell_index]);
    }
    else {
      set_cell_voltage_label(label, cell_index, runtime->cells.displayed_mv[cell_index]);
    }
  }
  if (battery_meter_resistance_view == BATTERY_METER_VIEW_RESISTANCE) {
    lv_label_set_text_fmt(battery_meter_widgets.total_label, "Σ: %dmΩ", (int)runtime->pack_resistance_mohm);
  }
  else {
    uint16_t pack_mv = runtime->displayed_pack_voltage_mv;
    if (pack_mv < BATTERY_METER_MIN_PACK_MV) {
      pack_mv = 0;
    }
    lv_label_set_text_fmt(battery_meter_widgets.total_label, "Σ: %0.2fV", (double)(pack_mv / 1000.0f));
  }
  uint8_t language = STOCK_SECONDARY_SETTINGS.fields.language_index;
  lv_label_set_text(battery_meter_widgets.test_status_label, battery_meter_test_messages[language][battery_meter_test_status]);
  lv_obj_align(battery_meter_widgets.test_status_label, battery_meter_widgets.measurement_panel,
               LV_ALIGN_IN_BOTTOM_RIGHT, -5, -5);
}

/* 0x08021A54 - Create the Battery Meter widgets and their periodic update task. */
/* The separate >Battery Meter screen pictured on manual p. 27, with V/mOhm units and a Sigma summary. */
static void build_battery_meter_screen(lv_obj_t *screen)
{
  /* Low halfwords of the five RGB565 palette words at stock 0x080585C8. */
  lv_style_copy(&battery_meter_panel_style, telemetry_panel_template);
  battery_meter_panel_style.body.main_color.full = 0x1187;
  battery_meter_panel_style.body.grad_color.full = 0x1187;
  lv_style_copy(stock_battery_meter_alternate_panel_style, telemetry_panel_template);
  stock_battery_meter_alternate_panel_style->body.main_color.full = 0x1B33;
  stock_battery_meter_alternate_panel_style->body.grad_color.full = 0x1B33;
  lv_style_copy(&battery_meter_title_style, telemetry_title_template);
  battery_meter_title_style.text.font = telemetry_font;
  battery_meter_title_style.text.color.full = 0xFFFF;

  battery_meter_widgets.header = lv_obj_create(screen, NULL);
  lv_obj_set_style(battery_meter_widgets.header, &battery_meter_panel_style);
  lv_obj_set_size(battery_meter_widgets.header, 160, 27);
  lv_obj_align(battery_meter_widgets.header, screen, LV_ALIGN_IN_TOP_LEFT, 0, 0);
  battery_meter_widgets.measurement_panel = lv_obj_create(screen, NULL);
  lv_obj_set_style(battery_meter_widgets.measurement_panel, &battery_meter_panel_style);
  lv_obj_set_size(battery_meter_widgets.measurement_panel, 160, 99);
  lv_obj_align(battery_meter_widgets.measurement_panel, screen, LV_ALIGN_IN_BOTTOM_MID, 0, 0);

  battery_meter_widgets.title_label = lv_label_create(battery_meter_widgets.header, NULL);
  lv_obj_set_style(battery_meter_widgets.title_label, &battery_meter_title_style);
  select_localized_task_mode_table();
  uint8_t language = STOCK_SECONDARY_SETTINGS.fields.language_index;
  lv_label_set_text_fmt(battery_meter_widgets.title_label, "%s", battery_meter_titles[language]);
  lv_obj_align(battery_meter_widgets.title_label, battery_meter_widgets.header, LV_ALIGN_IN_LEFT_MID, 10, 0);
  battery_meter_widgets.units_label = lv_label_create(battery_meter_widgets.header, battery_meter_widgets.title_label);
  refresh_battery_meter_units();
  build_battery_meter_cell_readouts(battery_meter_widgets.title_label);
  battery_meter_widgets.refresh_task = lv_task_create(battery_meter_refresh_task, TELEMETRY_REFRESH_PERIOD_MS,
                                                      LV_TASK_PRIO_MID, NULL);
}

static void build_cell_voltage_grid(lv_obj_t *panel, lv_obj_t *label_template, lv_obj_t **labels)
{
  enum { FIRST_RIGHT_COLUMN_CELL = 3 };
  const uint16_t *cell_mv = stock_charger_runtime->cells.measured_mv;
  for (unsigned int cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; ++cell_index) {
    labels[cell_index] = lv_label_create(panel, cell_index == 0 ? label_template : labels[0]);
    set_cell_voltage_label(labels[cell_index], cell_index, cell_mv[cell_index]);
    if (cell_index == 0) {
      lv_obj_align(labels[cell_index], panel, LV_ALIGN_IN_TOP_LEFT, 10, 5);
    }
    else if (cell_index == FIRST_RIGHT_COLUMN_CELL) {
      lv_obj_align(labels[cell_index], panel, LV_ALIGN_IN_TOP_MID, 30, 5);
    }
    else {
      lv_obj_align(labels[cell_index], labels[cell_index - 1], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 5);
    }
  }
}

static void set_cell_voltage_label(lv_obj_t *label, unsigned int cell_index, uint16_t millivolts)
{
  /* The stock grid truncates to hundredths of a volt. */
  lv_label_set_text_fmt(label, "%s %d.%02d", cell_number_glyphs[cell_index],
                       millivolts / 1000, millivolts % 1000 / 10);
}

static void set_dashboard_battery_gauge_colors(uint16_t rgb565)
{
  battery_gauge_t *gauge = &battery_gauge;
  gauge->terminal_style.body.main_color.full = rgb565;
  gauge->terminal_style.body.grad_color.full = rgb565;
  lv_obj_set_style(gauge->terminal, &gauge->terminal_style);
  gauge->outline_style.line.color.full = rgb565;
  lv_obj_set_style(gauge->outline, &gauge->outline_style);
  for (unsigned bar = 0; bar < 4; ++bar) {
    gauge->bars[bar].style.body.main_color.full = rgb565;
    gauge->bars[bar].style.body.grad_color.full = rgb565;
    lv_obj_set_style(gauge->bars[bar].widget, &gauge->bars[bar].style);
  }
}

static void set_battery_gauge_bar_opacity(unsigned bar, lv_opa_t opacity)
{
  battery_gauge.bars[bar].style.body.opa = opacity;
  lv_obj_set_style(battery_gauge.bars[bar].widget, &battery_gauge.bars[bar].style);
}

static void get_dashboard_pack_voltage(uint16_t *pack_voltage_mv)
{
  refresh_dashboard_battery_values(dashboard_charge_percent, pack_voltage_mv);
}

static void refresh_dashboard_battery_values(uint8_t *charge_percent, uint16_t *pack_voltage_mv)

{
  uint16_t limited_cell_sum_mv;
  int nickel_task_selected;
  unsigned cell_index;

  limited_cell_sum_mv = 0;
  if (stock_charger_runtime->task_status == CHARGER_TASK_STATUS_STOPPED) {
    if (STOCK_PRIMARY_SETTINGS.fields.task.chemistry <= BATTERY_CHEMISTRY_LIHV) {
      if ((byte)stock_charger_runtime->estimated_charge_percent <= 95) {
        *charge_percent = stock_charger_runtime->terminal_charge_percent;
      }
      else {
        *charge_percent = 100;
      }
    }
    else {
      *charge_percent = stock_charger_runtime->terminal_charge_percent;
    }
    *pack_voltage_mv = stock_charger_runtime->terminal_pack_voltage_mv;
    for (cell_index = 0; cell_index < stock_charger_runtime->detected_series_cells; ++cell_index) {
      stock_charger_runtime->cells.displayed_mv[cell_index] =
           stock_charger_runtime->cells.terminal_snapshot_mv[cell_index];
    }
  }
  else if (stock_charger_runtime->task_status == CHARGER_TASK_STATUS_COMPLETE) {
    *charge_percent = 100;
    *pack_voltage_mv = stock_charger_runtime->terminal_pack_voltage_mv;
    if (((STOCK_PRIMARY_SETTINGS.fields.task.chemistry != BATTERY_CHEMISTRY_NIMH) && (STOCK_PRIMARY_SETTINGS.fields.task.chemistry != BATTERY_CHEMISTRY_NICD)) &&
       (*charge_pack_voltage_ceiling_mv < *pack_voltage_mv)) {
      *pack_voltage_mv = *charge_pack_voltage_ceiling_mv;
    }
  }
  else {
    if (STOCK_PRIMARY_SETTINGS.fields.task.chemistry <= BATTERY_CHEMISTRY_LIHV) {
      estimate_lithium_charge_percentage((int)(uintptr_t)stock_charger_runtime, (int)(uintptr_t)&STOCK_PRIMARY_SETTINGS);
      *charge_percent = stock_charger_runtime->estimated_charge_percent;
    }
    else if (stock_charger_runtime->output_mode == CHARGER_OUTPUT_CHARGE) {
      nickel_task_selected = is_nickel_cycle_task_selected();
      if (((nickel_task_selected == 0) && (nickel_task_selected = is_nickel_repeak_task_selected(), nickel_task_selected == 0)) ||
         ((stock_charger_runtime->task_state != 2 && (stock_charger_runtime->task_state != 4)))) {
        if (*charge_percent <= 100) {
          *charge_percent = *charge_percent + 25;
        }
        else {
          *charge_percent = 0;
        }
      }
      else {
        *charge_percent = 0;
      }
    }
    else if (stock_charger_runtime->output_mode == CHARGER_OUTPUT_DISCHARGE) {
      nickel_task_selected = is_nickel_cycle_task_selected();
      if ((nickel_task_selected == 0) || ((stock_charger_runtime->task_state != 2 && (stock_charger_runtime->task_state != 4)))) {
        if (*charge_percent < 25) {
          *charge_percent = 100;
        }
        else {
          *charge_percent = *charge_percent - 25;
        }
      }
      else {
        *charge_percent = 0;
      }
    }
    if (stock_charger_runtime->displayed_pack_voltage_mv < 550) {
      *pack_voltage_mv = 0;
    }
    else {
      *pack_voltage_mv = stock_charger_runtime->displayed_pack_voltage_mv;
    }
    for (cell_index = 0; cell_index < stock_charger_runtime->detected_series_cells; ++cell_index) {
      stock_charger_runtime->cells.displayed_mv[cell_index] =
           stock_charger_runtime->cells.measured_mv[cell_index];
    }
    if ((STOCK_PRIMARY_SETTINGS.fields.task.chemistry > BATTERY_CHEMISTRY_LIHV) || (STOCK_PRIMARY_SETTINGS.fields.task.task_mode != LITHIUM_TASK_STORAGE)) {
      if ((stock_charger_runtime->output_mode == CHARGER_OUTPUT_CHARGE) || (stock_charger_runtime->output_mode == 4)) {
        if (stock_charger_runtime->balance_connected == 1) {
          for (cell_index = 0; cell_index < stock_charger_runtime->detected_series_cells; ++cell_index) {
            if (STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv < stock_charger_runtime->cells.displayed_mv[cell_index]) {
              stock_charger_runtime->cells.displayed_mv[cell_index] =
                   STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv;
            }
            limited_cell_sum_mv = stock_charger_runtime->cells.displayed_mv[cell_index] + limited_cell_sum_mv;
          }
          *pack_voltage_mv = limited_cell_sum_mv;
        }
        else if (((STOCK_PRIMARY_SETTINGS.fields.task.chemistry != BATTERY_CHEMISTRY_NIMH) && (STOCK_PRIMARY_SETTINGS.fields.task.chemistry != BATTERY_CHEMISTRY_NICD)
                 ) && (*charge_pack_voltage_ceiling_mv < *pack_voltage_mv)) {
          *pack_voltage_mv = *charge_pack_voltage_ceiling_mv;
        }
      }
      else if ((stock_charger_runtime->output_mode == CHARGER_OUTPUT_DISCHARGE) && (stock_charger_runtime->task_state == 3)) {
        if (stock_charger_runtime->balance_connected == 1) {
          for (cell_index = 0; cell_index < stock_charger_runtime->detected_series_cells; ++cell_index) {
            if (stock_charger_runtime->cells.displayed_mv[cell_index] < STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv) {
              stock_charger_runtime->cells.displayed_mv[cell_index] =
                   STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv;
            }
            limited_cell_sum_mv = stock_charger_runtime->cells.displayed_mv[cell_index] + limited_cell_sum_mv;
          }
          *pack_voltage_mv = limited_cell_sum_mv;
        }
        else if (((STOCK_PRIMARY_SETTINGS.fields.task.chemistry != BATTERY_CHEMISTRY_NIMH) && (STOCK_PRIMARY_SETTINGS.fields.task.chemistry != BATTERY_CHEMISTRY_NICD)
                 ) && (*pack_voltage_mv < *charge_pack_voltage_ceiling_mv)) {
          *pack_voltage_mv = (ushort)STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells * (int16_t)STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv;
        }
      }
    }
  }
  return;
}

void refresh_dc_input_source_menu_highlight(void)
{
  lv_obj_t *input_source_list = stock_dc_input_widgets->list;
  lv_obj_t *selected_row = lv_list_get_btn_selected(input_source_list);
  int selected_row_index = lv_list_get_btn_index(input_source_list, selected_row);
  bool highlight_input_cutoff =
      (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_PSA100 ||
       STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_ADAPTER) && selected_row_index == 1;

  lv_style_t *pressed_style = &shared_menu_list_styles.pressed_row;
  pressed_style->body.main_color.full = (uint16_t)DAT_0802501c[highlight_input_cutoff ? 0 : 1];
  pressed_style->body.grad_color = pressed_style->body.main_color;
  lv_list_set_style(input_source_list, LV_LIST_STYLE_BTN_PR, pressed_style);
}

bool is_stop_confirmation_open(void)
{
  return stop_confirmation_dialog.root != NULL;
}

void dismiss_stop_confirmation_dialog(void)
{
  if (stop_confirmation_dialog.root != NULL) {
    lv_obj_del(stop_confirmation_dialog.root);
  }
}

static void stop_confirmation_event_cb(lv_obj_t *widget, lv_event_t event)
{
  if (event == LV_EVENT_DELETE && widget == stop_confirmation_dialog.root) {
    stop_confirmation_dialog.root = NULL;
  }
}

void release_screen_manager_tables(void)
{
  /* The stock release routine passes both pointers to its heap release entry. */
  release_aligned_heap_block((int)(uintptr_t)screen_manager.registrations);
  release_aligned_heap_block((int)(uintptr_t)screen_manager.stack);
}

static void create_charge_setting_row_highlight(lv_obj_t *parent, charge_setting_row_t row)
{
  lv_obj_t *highlight = lv_obj_create(parent, NULL);
  charge_setting_highlights[row] = highlight;
  lv_obj_set_style(highlight, &charge_setting_highlight_styles[row]);
  lv_obj_set_size(highlight, 160, 20);
  lv_obj_align(highlight, stock_charge_setting_rows[row], LV_ALIGN_IN_LEFT_MID, 0, 0);
}

void set_dashboard_battery_widgets_hidden(bool hidden)
{

  lv_obj_set_hidden(dashboard->capacity_label, hidden);
  lv_obj_set_hidden(dashboard->capacity_unit_label, hidden);
  lv_obj_set_hidden(dashboard->energy_label, hidden);
  lv_obj_set_hidden(dashboard->capacity_unit_label, hidden);
  lv_obj_set_hidden(battery_gauge.terminal, hidden);
  lv_obj_set_hidden(battery_gauge.outline, hidden);
  for (unsigned bar = 0; bar < 4; ++bar) {
    lv_obj_set_hidden(battery_gauge.bars[bar].widget, hidden);
  }
}

void apply_condition_preset_label_style(lv_obj_t *label)
{
  lv_obj_set_style(label, stock_condition_value_label_style);
}

/* 0x0801F1C4 - Recovered from Thumb. Clear the allocated screen stack and reset
 * its depth when no transition is in progress. Literal 0x0801F1F4 is 0x2000C3D8. */
static void clear_screen_manager_stack(void)
{
  if (screen_manager.transition_busy) {
    return;
  }

  for (uint8_t index = 0; index < screen_manager.stack_capacity; index++) {
    screen_manager.stack[index] = B6NEO_SCREEN_NONE;
  }
  screen_manager.stack_top = 0;
}

/* 0x08023084 - Take down the previous screen before initializing the requested
 * screen. The unchanged-screen path clears the busy flag and runs its update. */
void service_screen_manager(void)
{
  if (screen_manager.requested_id != screen_manager.serviced_id) {
    screen_manager.transition_busy = 1;
    if (screen_manager.serviced_id < screen_manager.registration_count) {
      screen_callback_t cleanup = screen_manager.registrations[screen_manager.serviced_id].cleanup;
      if (cleanup != NULL) {
        cleanup();
      }
    }

    screen_manager.previous_id = screen_manager.serviced_id;
    screen_manager.active_id = screen_manager.requested_id;
    if (screen_manager.requested_id < screen_manager.registration_count) {
      screen_callback_t initialize = screen_manager.registrations[screen_manager.requested_id].initialize;
      if (initialize != NULL) {
        initialize();
      }
    }
    screen_manager.serviced_id = screen_manager.requested_id;
  }
  else {
    screen_manager.transition_busy = 0;
    if (screen_manager.active_id < screen_manager.registration_count) {
      screen_callback_t update = screen_manager.registrations[screen_manager.active_id].update;
      if (update != NULL) {
        update();
      }
    }
  }
}

/* 0x08013894 - Recovered from Thumb. Clear the DC Power warning slot, then
 * delete the screen container's children. */
static void clear_dc_power_screen(void)

{
  stock_dc_power_widgets->battery_warning_dialog = 0;
  lv_obj_clean(dc_power_screen_root);
  return;
}

const char *localized_minute_unit(uint8_t language_index)
{
  if (language_index >= sizeof(minute_unit_by_language) / sizeof(minute_unit_by_language[0])) {
    language_index = 0;
  }
  return minute_unit_by_language[language_index];
}
