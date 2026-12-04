/*
 * LVGL screens and dialogs.
 *
 * Build the screen hierarchy and populate it from charger and settings state.
 *
 * Handle user interactions in ui_handle.c and display transfers in middle/lcd.c.
 * Run LVGL updates from the UI
 * service context.
 */

#include "screens.h"

#include <stddef.h>
#include <stdio.h>
#include "ui_handle.h"
#include "ui_text.h"
#include "ui_fonts.h"

#include "b6neo_hardware.h"
#include "b6neo_types.h"
#include "charge_mgnt.h"
#include "lv_utils.h"
#include "middle/lv_extras.h"
#include "middle/pwm.h"
#include "calibration.h"
#include "main.h"
#include "nvm_config.h"
#include "sys_upgrade.h"
#include "usb_pd.h"
#include "version.h"
#include "stm32f1xx_hal.h"

/* Stock 0x20001FDC has 24 indexed messages for each language. */
enum
{
    FAULT_MESSAGE_LANGUAGE_COUNT = 6,
    FAULT_MESSAGE_COUNT          = 24
};
static const char* const charger_fault_messages[FAULT_MESSAGE_LANGUAGE_COUNT][FAULT_MESSAGE_COUNT] = {
    {
        "DC In Too Low!",
        "DC In Too High!",
        "Connection Break!",
        "Cell Error!",
        "Battery Type!",
        "Capacity Limit!",
        "Time Limit!",
        "Int.Temp.Too High!",
        "Not",
        "Over Load!",
        "Reversed Polarity!",
        "Fully Charged!",
        "AC Power Off!",
        "Outlet Volt. Too Low!",
        "Outlet Overload!",
        "Balance Connection Error!",
        "DC Mode Error!",
        "Cell Volt Diff.!",
        "AC-DC Too Low!",
        "Set Power Error!",
        "No current!",
        "Offline",
        "Min. Input Voltage:",
        "Max. Input Voltage:",
    },
    {
        "输入电压过低!", "输入电压过高!",   "连接中断!", "电池节数错误!", "电池类型!",     "容量限制!",
        "时间限制! ",    "内部温度过高!",   "Not",       "过载保护!",     "正负极接反!",   "电池充满!",
        "AC电源关闭!",   "输出电压过低!",   "输出过载!", "平衡口异常!",   "DC模式错误!",   "电池电压差异大!",
        "AC电源过低!",   "DC电源设置错误!", "无电流!",   "不在线!",       "最低输入电压:", "最高输入电压:",
    },
    {
        "DC-Vヒクイ!",
        "DC-Vタカイ!",
        "セツゾクセツダン!",
        "セル　エラー!",
        "バッテリーTYP",
        "容量制限 ",
        "時間制限 ",
        "ナイブオンドHi!",
        "Not",
        "オーバーロード!",
        "ギャクセツゾク!",
        "フルチャージ!",
        "AC-IN　OFF!",
        "シュツリョクV-LOW!",
        "シュツリョクオーバーロード!",
        "バランスセツゾク\nError!",
        "DCモードError!",
        "セルデンアツサアリ!",
        "AC-DCヒクイ!",
        "PowerセットError!",
        "電流なし !",
        "切断 !",
        "Min IN V:",
        "Max IN V:",
    },
    {
        "Eingangssp. zu niedrig!",
        "Eingangssp. zu hoch!",
        "Akkuverb. unterbr.!",
        "Fehler Zellenanzahl!",
        "Akkutyp!",
        "Kapazitätsgrenze!",
        "Zeitlimit",
        "Gerätetemp. zu hoch!",
        "Not",
        "Überladung!",
        "Verpolt!",
        "Voll!",
        "Netzsp. AUS!",
        "Ausgangssp. zu niedrig!",
        "Ausgang überlastet!",
        "Fehler Balancernanschl!",
        "Fehler DC Modus!",
        "Zell-Diff!",
        "Netzsp. zu niedrig!",
        "Fehler DC Einst!",
        "kein Strom!",
        "Offline",
        "Min Spannung:",
        "Max Spannung:",
    },
    {
        "Tension entrée faible!",
        "Tension entrée forte!",
        "Batt. déconnectée!",
        "Err élément",
        "Type batterie!",
        "Capacité limite",
        "Temps limite",
        "Temp. interne trop élevée!",
        "Not",
        "Protection surcharge!",
        "Polarité inversée!",
        "Charge complète!",
        "Tension alim. AC coupée!",
        "ension en sortie faible!",
        "Charge en sortie forte!",
        "Erreur connex. prise équil.!",
        "Erreur mode DC!",
        "Diff. tension entre éléments!",
        "AC-DC trop faible!",
        "Erreur réglage alimentation!",
        "No current!",
        "Offline",
        "Tension alim mini:",
        "Tension max entrée:",
    },
    {
        "Низкое напряж!",
        "Высокое напряж!",
        "Обрыв соединения!",
        "Ошиб.ячеек аккум",
        "Тип аккумулят!",
        "Лимит емкости",
        "Лимит времени",
        "Высокая темп!",
        "Not",
        "Перегрузка!",
        "Неправ.полярность!",
        "Заряжен 100 %!",
        "Tension alim. AC coupée!",
        "Низкое выход.Напряж!",
        "Перегрузка по выходу!",
        "Ошибка подкл.баланс!",
        "Ошибк.Режим.Пост.Ток!",
        "Разл.напр.ячеек!",
        "AC-DC trop faible!",
        "Ошиб.наст.мощн!",
        "No current!",
        "Offline",
        "Мин.вход.напр:",
        "Макс.вход.напр:",
    },
};

/* Stock menu availability is computed from the live supply when the menu is built. */
/* PSA100 is a SkyRC 20 V power supply. */
uint8_t psa100_profile_available;            /* Stock 0x20002DBE. */
uint8_t highest_selectable_dc_input_profile; /* Stock 0x20002DBF. */
uint8_t startup_pd_preview_active;           /* Stock 0x20002B46. */

/* Stock startup warning state at 0x20002B2A and 0x20002D84. */
uint8_t   startup_warning_active = 1;
lv_obj_t* startup_warning_widget;

/* Both stop confirmation callers load this color from the stock ROM. */
const uint16_t stop_confirmation_accent_rgb565 = 0x3BCCu;

/* Stock v2.17 routines retained for porting review. */

enum
{
    SCREEN_STACK_CAPACITY          = 11,
    TELEMETRY_REFRESH_PERIOD_MS    = 250,
    CELL_MONITOR_REFRESH_CALLBACKS = 2,
    STARTUP_PD_PREVIEW_CALLBACKS   = 12,
    BATTERY_METER_MIN_PACK_MV      = 550,
    BATTERY_METER_LANGUAGE_COUNT   = 6,
};

typedef enum
{
    CELL_MONITOR_SUPPLY_PRIMARY,
    CELL_MONITOR_SUPPLY_SECONDARY,
    CELL_MONITOR_SUPPLY_CURRENT,
    CELL_MONITOR_SUPPLY_ROW_COUNT,
} cell_monitor_supply_row_t;

typedef struct
{
    uint16_t heading_text_rgb565;
    uint16_t heading_main_rgb565;
    uint16_t heading_gradient_rgb565;
    uint16_t unavailable_row_rgb565;
    uint16_t available_row_rgb565;
} system_setting_palette_t;

/* Contiguous LVGL handle slots shared by each builder and its refresh routine. */
typedef struct
{
    lv_obj_t* icon_label;
    lv_obj_t* message_label;
} main_fault_labels_t;

typedef struct
{
    lv_obj_t* title_label;
    lv_obj_t* units_label;
    lv_obj_t* panel;
} cell_monitor_header_t;

typedef struct
{
    lv_obj_t* title_label;
    lv_obj_t* reference_prompt_label;
    lv_obj_t* mode_label;
    lv_obj_t* panel;
} voltage_calibration_header_t;

typedef void (*screen_callback_t)(void);
typedef void (*screen_event_callback_t)(uint32_t event, uint32_t value);

/* Stock entries are 0x10 bytes with one callback per word. */
typedef struct
{
    screen_callback_t       initialize;
    screen_callback_t       update;
    screen_callback_t       cleanup;
    screen_event_callback_t event;
} screen_registration_t;

/* Stock 0x2000C3D8 combines this state with a fixed table of methods.
 * Calls use named functions in the port. */
typedef struct
{
    b6neo_screen_id_t     active_id;
    b6neo_screen_id_t     previous_id;
    b6neo_screen_id_t     latest_requested_id;
    b6neo_screen_id_t     requested_id;
    b6neo_screen_id_t     serviced_id;
    screen_registration_t registrations[B6NEO_SCREEN_COUNT];
    b6neo_screen_id_t     stack[SCREEN_STACK_CAPACITY];
    uint8_t               stack_top;
    uint8_t               transition_busy;
} screen_manager_t;

/* Stock 0x40-byte entries hold a root pointer followed by its style. */
typedef struct
{
    lv_obj_t*  root;
    lv_style_t style;
} screen_container_t;

/* Battery Meter widget handles used during construction, refresh and cleanup. */
typedef struct
{
    lv_obj_t*  measurement_panel;                    /* Stock 0x20002CFC */
    lv_obj_t*  total_label;                          /* Stock 0x20002D00 */
    lv_obj_t*  title_label;                          /* Stock 0x20002D04 */
    lv_obj_t*  units_label;                          /* Stock 0x20002D08 */
    lv_obj_t*  header;                               /* Stock 0x20002D0C */
    lv_obj_t*  test_status_label;                    /* Stock 0x20002D10 */
    lv_task_t* refresh_task;                         /* Stock 0x20002D14 */
    lv_obj_t*  cell_labels[B6NEO_MAX_BALANCE_CELLS]; /* Stock 0x2000D610 */
} battery_meter_widgets_t;

/* Dashboard label slots at stock 0x2000C748. */
typedef struct
{
    lv_obj_t* voltage_current_panel;
    lv_obj_t* current_label;
    lv_obj_t* current_unit_label;
    lv_obj_t* voltage_label;
    lv_obj_t* voltage_unit_label;
    lv_obj_t* capacity_label;
    lv_obj_t* capacity_unit_label;
    lv_obj_t* power_label;
    lv_obj_t* power_unit_label;
    lv_obj_t* elapsed_or_cycle_label;
    lv_obj_t* status_label;
    lv_obj_t* energy_label;
} dashboard_readouts_t;

typedef struct
{
    lv_obj_t*  widget;
    lv_style_t style;
} battery_gauge_bar_t;

/* Stock 0x2000C580 interleaves handles and styles. C-owned styles follow
 * the configured lv_style_t, including its
 * optional debug fields. */
typedef struct
{
    lv_obj_t*           panel;
    lv_obj_t*           terminal;
    lv_obj_t*           outline;
    battery_gauge_bar_t bars[4]; /* Indexed from the terminal downwards. */
    lv_style_t          panel_style;
    lv_style_t          terminal_style;
    lv_style_t          outline_style;
    bool                blink_visible;
} battery_gauge_t;

static const uint16_t preference_palette_rgb565[]       = {0xFFFF, 0x1187, 0x1187};
static const uint16_t dc_power_palette_rgb565[]         = {0xFFFF, 0xFFFF, 0x1187, 0x1187};
static const uint16_t system_info_palette_rgb565[]      = {0xFFFF, 0x1187, 0x1187};
static const uint16_t regulatory_palette_rgb565[]       = {0xFFFF, 0x1187, 0x1187, 0xFFFF};
static const uint16_t dc_input_palette_rgb565[]         = {0xFFFF, 0xFFFF, 0x1187, 0x1187};
static const uint16_t task_parameters_palette_rgb565[]  = {0xFFFF, 0x1187, 0x1187};
static const uint16_t factory_settings_palette_rgb565[] = {0xFFFF, 0x1187};
static const uint16_t system_upgrade_palette_rgb565[]   = {0xFFFF, 0x1187};
static const uint16_t cell_monitor_palette_rgb565[]     = {0x1187, 0x1187, 0x1B33, 0x1B33, 0xFFFF};
static const uint16_t charge_setting_palette_rgb565[]   = {
    0xFFFF, 0xFFFF, 0xFFFF, 0xCE59, 0x1B33, 0x1B33, 0x1187, 0x1187};
static const uint16_t dashboard_palette_rgb565[] = {
    0x1187, 0x1187, 0xFFFF, 0xFFFF, 0xFFFF, 0x0500, 0xFFFF, 0xFFFF, 0xFBE0, 0x0500, 0x3BCC, 0xF800};
static const uint16_t    dc_warning_palette_rgb565[]      = {0x3BCC, 0xFFFF, 0xF800, 0xFFFF, 0xFFFF, 0x3BCC};
static const uint16_t    startup_warning_palette_rgb565[] = {0xFFFF, 0xFFFF, 0xFFE0, 0xFFE0, 0xF800, 0xF800};
static const uint16_t    dc_input_highlight_rgb565[]      = {0xC618, 0x3BCC};
static const char* const hardware_version_caption[]       = {
    "Hardware Version",
    "硬件版本",
    "ハードウエアVer",
    "HW Vers.",
    "Version matériel",
    "Версия оборуд",
};
static const char* const firmware_version_caption[] = {
    "Firmware Version",
    "软件版本",
    "ソフトウエアVer",
    "SW Vers.",
    "Version logiciel",
    "Версия прошивки",
};
static const char* const input_source_caption[] = {
    "Input:",
    "输入:",
    "ニュウリョク:",
    "Eingang:",
    "Entrée:",
    "Вход:",
};

static dashboard_readouts_t dashboard = {0};
static lv_obj_t*            rest_countdown_label;
static uint8_t              dashboard_charge_percent  = 0;
static uint8_t              dashboard_dc_view_latched = 0;
static lv_obj_t*            dc_power_regulation_badge;
static lv_obj_t*            dashboard_title_label;
static const char* const    task_parameters_title[] = {
    ">Task Parameters",
    ">任务设置",
    ">タスクコウモク ",
    ">Funktionseinstellung",
    ">Paramètres de tâche",
    ">Параметры задачи",
};
static const char* const safety_timer_row_title[] = {
    "Safety Timer:",
    "时间保护:",
    "Maxタイマ :",
    "Schutz Timer:",
    "Minuterie:",
    "Таймер сохр:",
};
static const char* const max_capacity_row_title[] = {
    "Max.Capacity:",
    "容量保护:",
    "mAhタイマ :",
    "Max Kapazität:",
    "Capacité Max.:",
    "Макс.емкость:",
};
static const char* const trickle_charge_row_title[] = {
    "Trickle Charge:",
    "涓流充电:",
    "トリクル:",
    "Erhaltungsladung:",
    "Charge d'entretien:",
    "Капель.заряд:",
};
static const char* const holding_voltage_row_title[] = {
    "Holding Voltage:",
    "锂电池电压保持:",
    "電圧を維持:",
    "Haltespannung:",
    "Maintien Tension:",
    "Удерж.напр:",
};
static const char* const system_settings_title[] = {
    ">System Settings",
    ">系统设置",
    ">システムセット ",
    ">Systemeinst.",
    ">Réglage système",
    ">Сист.настройки",
};
static const char* const factory_settings_title[] = {
    ">Factory Settings",
    ">恢复出厂设置",
    ">ショキカスル",
    ">Werkseinst.",
    ">Réglages d'usine",
    ">Заводские настройки",
};
static const char* const system_info_title[] = {
    ">System Info.",
    ">系统信息",
    ">システムインフォ",
    ">Sys. Info",
    ">Infos système",
    ">Сист.инфо",
};
static const char* const system_upgrade_title[] = {
    ">System Upgrade",
    ">系统升级",
    ">システムコウシン",
    "Sys. Upgrade",
    ">Mise à jour système",
    ">Обновление системы",
};
static const char* const regulatory_title[] = {
    ">Regulatory",
    ">认证",
    ">規制ラベル ",
    ">Zertifizierung",
    ">Réglementation",
    ">Сертификация",
};
static const char* const dc_input_source_title[] = {
    "DC Input Source",
    "直流输入源 ",
    "DC入力ソース ",
    "DC-Quelle",
    "Source d’entrée CC",
    "Источник DC-входа",
};
/* Stock title pairs at 0x20002820, indexed by UI language and measurement page. */
static const char* const cell_monitor_titles[UI_LANGUAGE_COUNT][CELL_MONITOR_INPUT_SUPPLY] = {
    [UI_LANGUAGE_ENGLISH]  = {"Cell Voltage", "Batt IR"},
    [UI_LANGUAGE_CHINESE]  = {"单节电池电压", "电池内阻"},
    [UI_LANGUAGE_JAPANESE] = {"セルV", "バッテリーｍΩ"},
    [UI_LANGUAGE_GERMAN]   = {"Volt / Zelle", "Innenwiderst"},
    [UI_LANGUAGE_FRENCH]   = {"Tension élem.", "Res. Int."},
    [UI_LANGUAGE_RUSSIAN]  = {"Напряж.ячеек", "Внутр.сопр.аккум"},
};
static const char* const charge_setting_title[] = {
    "Charge Setting",
    "充电设置",
    "チャージセット ",
    "LADE-EINST",
    "Réglage de charge",
    "Настройка зарядки",
};
static const char* const dc_power_menu_title[] = {
    ">DC Power  ",
    ">DC电源 ",
    ">DCパワー  ",
    ">Gleichstrom  ",
    ">Puiss DC  ",
    ">DС питание",
};
static const char* const dc_warning_title[] = {
    "Warning",
    "警告 ",
    "警告 ",
    "WARNUNG",
    "Attention",
    "Предупреждение",
};
static const char* const dc_warning_message[] = {
    "DO NOT use DC mode to charge the battery!",
    "请勿使用DC模式为 \n电池充电! ",
    "DC Powerモードでは, 充電は禁止です! ",
    "Im DC-Power-Modus ist das Laden verboten!",
    "En mode DC Power, la charge est interdite !",
    "DO NOT use DC mode to charge the battery!",
};
static const char* const dashboard_rest_status[] = {
    "Rest",
    "休息",
    "休み",
    "Pause",
    "Repos",
    "Отдых",
};
static const char* const dashboard_done_status[] = {
    "Done",
    "完成",
    "終了",
    "Fertig",
    "Fait",
    "Завершено",
};
static const char* const input_power_caption[] = {
    "Power:",
    "功率:",
    "パワー:",
    "Leistung:",
    "Puissance:",
    "Мощность:",
};
static const char* const input_cutoff_caption[] = {
    "Cut off:",
    "低压保护:",
    "カットオフ:",
    "Cut-off:",
    "Coupure:",
    "Низков.отключ:",
};
static const char* const dashboard_dc_power_titles[] = {
    "DC Power",
    "DC电源",
    "DCパワー ",
    "Gleichstrom",
    "Puiss DC",
    "DС питание",
};
static const char* const dashboard_dc_power_setpoint_captions[] = {
    "Set:",
    "设置:",
    "Set:",
    "Einst:",
    "Réglé:",
    "Установить:",
};
static lv_style_t     dashboard_title_style;
static lv_style_t     dashboard_measurement_style;
static lv_style_t     dashboard_units_style;
static lv_style_t     dashboard_compact_title_style;
static lv_style_t     dashboard_status_style;
static lv_style_t     dc_power_regulation_badge_style;
static lv_style_t     cell_monitor_header_style;
static lv_style_t     cell_monitor_panel_style;
static lv_style_t     cell_monitor_caption_style;
static lv_style_t     charge_setting_header_style;
static lv_style_t     charge_setting_panel_style;
static lv_style_t     charge_setting_text_style;
static lv_style_t     charge_setting_cell_count_style;
static lv_style_t     condition_value_label_style;
static lv_style_t     task_parameters_header_style;
static lv_style_t     task_parameters_title_style;
static lv_style_t     preference_panel_style;
static lv_style_t     preference_text_style;
static lv_style_t     preference_heading_style;
static lv_style_t     dc_power_header_style;
static lv_style_t     dc_power_title_style;
static lv_style_t     dc_power_value_style;
static lv_style_t     battery_meter_alternate_panel_style;
static lv_style_t     system_info_title_style;
static lv_style_t     system_info_header_style;
static lv_style_t     factory_settings_label_style;
static lv_style_t     factory_settings_panel_style;
static lv_style_t     system_upgrade_caption_style;
static lv_style_t     system_upgrade_header_style;
static lv_style_t     startup_warning_panel_style;
static lv_style_t     startup_warning_shadow_style;
static lv_style_t     startup_warning_icon_style;
static lv_style_t     startup_warning_title_style;
static lv_style_t     startup_warning_message_style;
static lv_style_t     startup_warning_hint_style;
static lv_style_t     startup_warning_border_style;
static lv_style_t     regulatory_title_style;
static lv_style_t     regulatory_label_style;
static lv_style_t     regulatory_header_style;
static lv_style_t     dc_input_title_style;
static lv_style_t     dc_input_value_style;
static lv_style_t     dc_input_panel_style;
static lv_style_t     dc_input_profile_popup_style;
static lv_style_t     dc_input_unavailable_profile_style;
static uint8_t        startup_pd_preview_tick_count = 0;
static const uint32_t initial_charging_current_ma   = 0;
static const uint32_t initial_charging_voltage_mv   = 0;

static battery_gauge_t battery_gauge;

/* Calibration has six cell labels and one pack label. The two footer controls
 * are separate widgets and are shared by
 * both calibration layouts. */
static calibration_workflow_t last_displayed_voltage_calibration; /* Stock 0x20002D80-0x20002D82. */
static lv_obj_t*              voltage_reference_labels[B6NEO_MAX_BALANCE_CELLS + 1];
static lv_style_t             voltage_reference_styles[B6NEO_MAX_BALANCE_CELLS + 1];
static lv_obj_t*              voltage_calibration_play_label;
static lv_obj_t*              voltage_calibration_back_label;
static lv_style_t             voltage_calibration_play_style;
static lv_style_t             voltage_calibration_back_style;
static lv_obj_t*              voltage_calibration_status_label;
static lv_style_t             voltage_calibration_status_style;
static lv_style_t             voltage_calibration_panel_style;
static lv_style_t             voltage_calibration_title_style;

/* Stock Stop dialog storage starts at 0x2000DF74. */
typedef struct
{
    lv_obj_t*  root;
    lv_obj_t*  question_label;
    lv_obj_t*  ok_label;
    lv_obj_t*  press_label;
    lv_obj_t*  key_icon_label;
    lv_obj_t*  back_label;
    lv_style_t panel_style;
    lv_style_t question_style;
    lv_style_t ok_style;
    lv_style_t key_icon_style;
} stop_confirmation_dialog_t;

typedef struct
{
    const char* title;
    const char* threshold_format;
    const char* hazard;
    const char* continue_prompt;
} cutoff_warning_text_t;

/* Stock translations are stored in four parallel tables at 0x200029B8-0x20002A17. */
static const cutoff_warning_text_t cutoff_warning_text_by_language[] = {
    {
        "Warning",
        "Cutoff above %s risks",
        "overheating,fire,or explosion.",
        "Continue?",
    },
    {
        "警示",
        "超过%s可能导致过 ",
        "热、起火或爆炸！ ",
        "继续吗?",
    },
    {
        "警告",
        "%s超過で過熱、火",
        "災、爆発の危険！ ",
        "続けますか?",
    },
    {
        "Warnmeldung",
        "Über %s: Gefahr von",
        "Überhitzung, Brand oder",
        "Explosion! Weiter?",
    },
    {
        "Attention",
        "%s : risque de ",
        "surchauffe,incendie ou ",
        "explosion. Continuer ?",
    },
    {
        "Предупреждение",
        "%s: риск перегрева,",
        "пожара или взрыва. ",
        "Продолжить?",
    },
};

/* LVGL retains pointers to these styles for the life of the warning. */
static struct
{
    lv_style_t panel;
    lv_style_t title;
    lv_style_t body;
    lv_style_t ok_button;
    lv_style_t ok_label;
} cutoff_warning_styles;

static stop_confirmation_dialog_t stop_confirmation_dialog;
static main_fault_labels_t        main_fault_labels           = {0};
static const char* const          stop_question_by_language[] = {
    "Stop?",
    "停止工作?",
    "中断する?",
    "Stopp?",
    "STOP?",
    "Остановить?",
};
static const char* const press_caption_by_language[] = {
    "Press",
    "按 ",
    "押す",
    "Drücken",
    "Pressez",
    "Нажмите",
};

static lv_style_t charge_setting_highlight_styles[CHARGE_SETTING_ROW_BACK];
lv_obj_t*         charge_setting_highlights[CHARGE_SETTING_ROW_BACK];
uint8_t           charge_setting_row_visible[CHARGE_SETTING_ROW_BACK];

/* Menus read these stock localization tables and style slots. */
static const char* const dc_power_voltage_row_titles[] = {
    "Voltage:",
    "电压:",
    "デンアツ:",
    "Spannung:",
    "Tension:",
    "Напряжение:",
};
static const char* const current_row_titles[] = {
    "Current:",
    "电流:",
    "デンリュウ:",
    "Strom:",
    "Courant:",
    "Ток:",
};
static const char* const back_row_titles[] = {
    "Back",
    " 返回 ",
    "戻る",
    "Zurück",
    "Retour",
    "Назад",
};
static const char* const language_row_titles[] = {
    "Language:",
    "语言:",
    "ゲンゴ:",
    "Sprache:",
    "Langue:",
    "Язык:",
};
static const char* const backlight_row_titles[] = {
    "LCD BackLight:",
    "屏幕背光亮度:",
    "バックライト:",
    "LCD Licht:",
    "Eclairage LCD:",
    "Свет.экрана:",
};
static const char* const buzzer_row_titles[] = {
    "Volume:",
    "音量:",
    "オンリョウ:",
    "Lautstärke:",
    "Volume:",
    "Громкость:",
};
static const char* const completion_signal_row_titles[] = {
    "Completion Signal:",
    "完成信号:",
    "オト:",
    "Signalton Ende:",
    "Signal de fin:",
    "Сиг.заверш:",
};
static const char* const startup_warning_row_titles[] = {
    "Warning:",
    "警示:",
    "警告:",
    "Warnmeldung:",
    "Attention:",
    "Предупреждение:",
};
static const char* const language_names[] = {
    "English ",
    "简体中文 ",
    "日本語 ",
    "Deutsch ",
    "Français ",
    "Русский",
};
static const char* const lithium_task_picker_text[] = {
    "Balance CHG\nCharge\nStorage\nDischarge",
    "平衡充 \n充电 \n存储 \n放电 ",
    "バランスCHG \nチャージ \nストレージ \nホウデン ",
    "Balance CHG\nLaden\nLagern\nEntladen",
    "CHG-Equil.\nCharge\nStockage\nDécharge",
    "Заряд баланс\nЗарядка\nХранение\nРазрядка",
};
static const char* const nickel_task_picker_text[] = {
    "Charge\nRe-Peak\nCYCLE_C_D\nCYCLE_D_C\nDischarge",
    "充电 \n再次充饱 \n循环充-放 \n循环放-充 \n放电 ",
    "チャージ \nリピーク \nサイクルC_D \nサイクルD_C \nホウデン ",
    "Laden\nRe-Peak\nZyklus L-E\nZyklus E-L\nEntladen",
    "Charge\nRe-Peak\nCycle-C-D\nCycle-D-C\nDécharge",
    "Зарядка\nПовт. CHG\nЗаряд-разряд\nРазряд-заряд\nРазрядка",
};
static const char* const lead_acid_task_picker_text[] = {
    "Normal\nAGM Charge\nCold Charge\nDischarge",
    "标准充电 \nAGM充电 \n低温充电 \n放电 ",
    "ノーマル \nAGMチャージ \nコールドC \nホウデン ",
    "Normal\nLaden AGM\nKalt Laden\nEntladen",
    "Normal\nCharge AGM\nCh. Froid\nDécharge",
    "Стандартный\nЗарядка AGM\nЗаряд.низк.темп\nРазрядка",
};
static const char* const on_off_picker_text[] = {
    "OFF\nON",
    " 关 \n 开 ",
    "OFF\nON",
    "OFF\nON",
    "OFF\nON",
    "Выкл\nВкл",
};
static const char* const backlight_picker_text[] = {
    "Low\nMiddle\nHigh",
    " 低 \n 中 \n 高 ",
    "ロー \nミドル \nハイ ",
    "schwach\nmittel\nhoch",
    "Faible\nMoyen\nHaut",
    "Низкий\nСредний\nВысокий",
};
static const char* const buzzer_picker_text[] = {
    "OFF\nLow\nMiddle\nHigh",
    " 关 \n 低 \n 中 \n 高 ",
    "OFF\nロー \nミドル \nハイ ",
    "OFF\nschwach\nmittel\nhoch",
    "OFF\nFaible\nMoyen\nHaut",
    "Выкл \n Низкий \n Средний \n Высокий ",
};
static const char* const completion_signal_picker_text[] = {
    "Once\nRepeat",
    "一次 \n重复 ",
    "一カイ \nリピート ",
    "Einmal\nWiederhol.",
    "Une fois\nRépéter",
    " Один раз\n  Повторить",
};
static const char* const start_row_titles[] = {
    "Start",
    "启动",
    "スタート ",
    "Start",
    "Démarrage",
    "Запуск",
};
static const char* const battery_type_row_titles[] = {
    "Battery Type:",
    "电池类型:",
    "バッテリーTYP:",
    "Akku Type:",
    "Type batterie:",
    "Тип аккумулят:",
};
static const char* const cell_count_row_titles[] = {
    "Battery Cell:",
    "电池节数:",
    "セルスウ:",
    "Zellen:",
    "Nb. Elements:",
    "Ячейка аккум:",
};
static const char* const task_mode_row_titles[] = {
    "Task:",
    "任务:",
    "タスク:",
    "Funktion:",
    "Tâche:",
    "Задача:",
};
static const char* const condition_row_titles[] = {
    "Condition:",
    "条件:",
    "ドウサ:",
    "Abschaltung:",
    "Condition:",
    "Условие:",
};
static const char* const charge_current_row_titles[] = {
    "Charge Current:",
    "充电电流:",
    "ジュウデンA:",
    "Ladestrom:",
    "Courant charge:",
    "Ток зарядки:",
};
static const char* const discharge_current_row_titles[] = {
    "Discharge Current:",
    "放电电流:",
    "ホウデンA:",
    "Entladestrom:",
    "Courant décharge:",
    "Ток разрядки:",
};
static const char* const cycle_count_row_titles[] = {
    "Cycle:",
    "循环:",
    "サイクル:",
    "Zyklus:",
    "Cycle:",
    "Цикл:",
};
static const char* const cycle_delay_row_titles[] = {
    "Rest Time:",
    "休息时间:",
    "タイキジカン:",
    "Pause:",
    "T. repos:",
    "Время отдыха:",
};
static const char* const temperature_cutoff_row_titles[] = {
    "Temp Cut-off:",
    "截止温度:",
    "オンドカット:",
    "Abschalttemp:",
    "Température de coupure:",
    "Темп.отключ:",
};
static const char* const dc_input_profile_row_titles[] = {
    "DC Input",
    "DC类型 ",
    "DCタイプ ",
    "DC-Typ",
    "Type CC",
    "Тип DC",
};
static const char* const dc_input_power_limit_row_titles[] = {
    "Max Power",
    "最大功率 ",
    "最大出力 ",
    "Max. Leistung",
    "Puissance max.",
    "Макс. мощность",
};
static const char* const dc_input_cutoff_row_titles[] = {
    "Cut-off Voltage",
    "截止电压 ",
    "カット電圧 ",
    "Abschaltspannung",
    "Coupure",
    "Отсечка",
};
static const char* const dc_input_back_row_titles[] = {
    "Back",
    "返回 ",
    "戻る ",
    "Zurück",
    "RETOUR",
    "Назад",
};
static const char charge_current_picker_text[]     = "0.2A\n0.3A\n0.4A\n0.5A\n0.6A\n0.7A\n0.8A\n0.9A\n1.0A\n1.1A\n"
                                                     "1.2A\n1.3A\n1.4A\n1.5A\n1.6A\n1.7A\n1.8A\n1.9A\n2.0A\n2.1A\n"
                                                     "2.2A\n2.3A\n2.4A\n2.5A\n2.6A\n2.7A\n2.8A\n2.9A\n3.0A\n3.1A\n"
                                                     "3.2A\n3.3A\n3.4A\n3.5A\n3.6A\n3.7A\n3.8A\n3.9A\n4.0A\n4.1A\n"
                                                     "4.2A\n4.3A\n4.4A\n4.5A\n4.6A\n4.7A\n4.8A\n4.9A\n5.0A\n5.1A\n"
                                                     "5.2A\n5.3A\n5.4A\n5.5A\n5.6A\n5.7A\n5.8A\n5.9A\n6.0A\n6.1A\n"
                                                     "6.2A\n6.3A\n6.4A\n6.5A\n6.6A\n6.7A\n6.8A\n6.9A\n7.0A\n7.1A\n"
                                                     "7.2A\n7.3A\n7.4A\n7.5A\n7.6A\n7.7A\n7.8A\n7.9A\n8.0A\n8.1A\n"
                                                     "8.2A\n8.3A\n8.4A\n8.5A\n8.6A\n8.7A\n8.8A\n8.9A\n9.0A\n9.1A\n"
                                                     "9.2A\n9.3A\n9.4A\n9.5A\n9.6A\n9.7A\n9.8A\n9.9A\n10.0A";
static const char discharge_current_picker_text[]  = "0.1A\n0.2A\n0.3A\n0.4A\n0.5A\n0.6A\n0.7A\n0.8A\n0.9A\n1.0A\n"
                                                     "1.1A\n1.2A\n1.3A\n1.4A\n1.5A\n1.6A\n1.7A\n1.8A\n1.9A\n2.0A";
static const char cycle_delay_picker_text[]        = "10\n11\n12\n13\n14\n15\n16\n17\n18\n19\n"
                                                     "20\n21\n22\n23\n24\n25\n26\n27\n28\n29\n"
                                                     "30\n31\n32\n33\n34\n35\n36\n37\n38\n39\n"
                                                     "40\n41\n42\n43\n44\n45\n46\n47\n48\n49\n"
                                                     "50\n51\n52\n53\n54\n55\n56\n57\n58\n59\n"
                                                     "60\n61\n62\n63\n64\n65\n66\n67\n68\n69\n"
                                                     "70\n71\n72\n73\n74\n75\n76\n77\n78\n79\n"
                                                     "80\n81\n82\n83\n84\n85\n86\n87\n88\n89\n"
                                                     "90\n91\n92\n93\n94\n95\n96\n97\n98\n99\n"
                                                     "100\n101\n102\n103\n104\n105\n106\n107\n108\n109\n"
                                                     "110\n111\n112\n113\n114\n115\n116\n117\n118\n119\n"
                                                     "120";
static const char temperature_cutoff_picker_text[] = "40\n41\n42\n43\n44\n45\n46\n47\n48\n49\n"
                                                     "50\n51\n52\n53\n54\n55\n56\n57\n58\n59\n"
                                                     "60\n61\n62\n63\n64\n65";
static const char safety_timer_picker_text[] =
    "OFF\n1min\n2min\n3min\n4min\n5min\n6min\n7min\n8min\n9min\n"
    "10min\n11min\n12min\n13min\n14min\n15min\n16min\n17min\n18min\n19min\n"
    "20min\n21min\n22min\n23min\n24min\n25min\n26min\n27min\n28min\n29min\n"
    "30min\n31min\n32min\n33min\n34min\n35min\n36min\n37min\n38min\n39min\n"
    "40min\n41min\n42min\n43min\n44min\n45min\n46min\n47min\n48min\n49min\n"
    "50min\n51min\n52min\n53min\n54min\n55min\n56min\n57min\n58min\n59min\n"
    "60min\n61min\n62min\n63min\n64min\n65min\n66min\n67min\n68min\n69min\n"
    "70min\n71min\n72min\n73min\n74min\n75min\n76min\n77min\n78min\n79min\n"
    "80min\n81min\n82min\n83min\n84min\n85min\n86min\n87min\n88min\n89min\n"
    "90min\n91min\n92min\n93min\n94min\n95min\n96min\n97min\n98min\n99min\n"
    "100min\n101min\n102min\n103min\n104min\n105min\n106min\n107min\n108min\n109min\n"
    "110min\n111min\n112min\n113min\n114min\n115min\n116min\n117min\n118min\n119min\n"
    "120min\n121min\n122min\n123min\n124min\n125min\n126min\n127min\n128min\n129min\n"
    "130min\n131min\n132min\n133min\n134min\n135min\n136min\n137min\n138min\n139min\n"
    "140min\n141min\n142min\n143min\n144min\n145min\n146min\n147min\n148min\n149min\n"
    "150min\n151min\n152min\n153min\n154min\n155min\n156min\n157min\n158min\n159min\n"
    "160min\n161min\n162min\n163min\n164min\n165min\n166min\n167min\n168min\n169min\n"
    "170min\n171min\n172min\n173min\n174min\n175min\n176min\n177min\n178min\n179min\n"
    "180min\n181min\n182min\n183min\n184min\n185min\n186min\n187min\n188min\n189min\n"
    "190min\n191min\n192min\n193min\n194min\n195min\n196min\n197min\n198min\n199min\n"
    "200min\n201min\n202min\n203min\n204min\n205min\n206min\n207min\n208min\n209min\n"
    "210min\n211min\n212min\n213min\n214min\n215min\n216min\n217min\n218min\n219min\n"
    "220min\n221min\n222min\n223min\n224min\n225min\n226min\n227min\n228min\n229min\n"
    "230min\n231min\n232min\n233min\n234min\n235min\n236min\n237min\n238min\n239min\n"
    "240min\n241min\n242min\n243min\n244min\n245min\n246min\n247min\n248min\n249min\n"
    "250min\n251min\n252min\n253min\n254min\n255min\n256min\n257min\n258min\n259min\n"
    "260min\n261min\n262min\n263min\n264min\n265min\n266min\n267min\n268min\n269min\n"
    "270min\n271min\n272min\n273min\n274min\n275min\n276min\n277min\n278min\n279min\n"
    "280min\n281min\n282min\n283min\n284min\n285min\n286min\n287min\n288min\n289min\n"
    "290min\n291min\n292min\n293min\n294min\n295min\n296min\n297min\n298min\n299min\n"
    "300min\n301min\n302min\n303min\n304min\n305min\n306min\n307min\n308min\n309min\n"
    "310min\n311min\n312min\n313min\n314min\n315min\n316min\n317min\n318min\n319min\n"
    "320min\n321min\n322min\n323min\n324min\n325min\n326min\n327min\n328min\n329min\n"
    "330min\n331min\n332min\n333min\n334min\n335min\n336min\n337min\n338min\n339min\n"
    "340min\n341min\n342min\n343min\n344min\n345min\n346min\n347min\n348min\n349min\n"
    "350min\n351min\n352min\n353min\n354min\n355min\n356min\n357min\n358min\n359min\n"
    "360min\n361min\n362min\n363min\n364min\n365min\n366min\n367min\n368min\n369min\n"
    "370min\n371min\n372min\n373min\n374min\n375min\n376min\n377min\n378min\n379min\n"
    "380min\n381min\n382min\n383min\n384min\n385min\n386min\n387min\n388min\n389min\n"
    "390min\n391min\n392min\n393min\n394min\n395min\n396min\n397min\n398min\n399min\n"
    "400min\n401min\n402min\n403min\n404min\n405min\n406min\n407min\n408min\n409min\n"
    "410min\n411min\n412min\n413min\n414min\n415min\n416min\n417min\n418min\n419min\n"
    "420min\n421min\n422min\n423min\n424min\n425min\n426min\n427min\n428min\n429min\n"
    "430min\n431min\n432min\n433min\n434min\n435min\n436min\n437min\n438min\n439min\n"
    "440min\n441min\n442min\n443min\n444min\n445min\n446min\n447min\n448min\n449min\n"
    "450min\n451min\n452min\n453min\n454min\n455min\n456min\n457min\n458min\n459min\n"
    "460min\n461min\n462min\n463min\n464min\n465min\n466min\n467min\n468min\n469min\n"
    "470min\n471min\n472min\n473min\n474min\n475min\n476min\n477min\n478min\n479min\n"
    "480min\n481min\n482min\n483min\n484min\n485min\n486min\n487min\n488min\n489min\n"
    "490min\n491min\n492min\n493min\n494min\n495min\n496min\n497min\n498min\n499min\n"
    "500min\n501min\n502min\n503min\n504min\n505min\n506min\n507min\n508min\n509min\n"
    "510min\n511min\n512min\n513min\n514min\n515min\n516min\n517min\n518min\n519min\n"
    "520min\n521min\n522min\n523min\n524min\n525min\n526min\n527min\n528min\n529min\n"
    "530min\n531min\n532min\n533min\n534min\n535min\n536min\n537min\n538min\n539min\n"
    "540min\n541min\n542min\n543min\n544min\n545min\n546min\n547min\n548min\n549min\n"
    "550min\n551min\n552min\n553min\n554min\n555min\n556min\n557min\n558min\n559min\n"
    "560min\n561min\n562min\n563min\n564min\n565min\n566min\n567min\n568min\n569min\n"
    "570min\n571min\n572min\n573min\n574min\n575min\n576min\n577min\n578min\n579min\n"
    "580min\n581min\n582min\n583min\n584min\n585min\n586min\n587min\n588min\n589min\n"
    "590min\n591min\n592min\n593min\n594min\n595min\n596min\n597min\n598min\n599min\n"
    "600min\n601min\n602min\n603min\n604min\n605min\n606min\n607min\n608min\n609min\n"
    "610min\n611min\n612min\n613min\n614min\n615min\n616min\n617min\n618min\n619min\n"
    "620min\n621min\n622min\n623min\n624min\n625min\n626min\n627min\n628min\n629min\n"
    "630min\n631min\n632min\n633min\n634min\n635min\n636min\n637min\n638min\n639min\n"
    "640min\n641min\n642min\n643min\n644min\n645min\n646min\n647min\n648min\n649min\n"
    "650min\n651min\n652min\n653min\n654min\n655min\n656min\n657min\n658min\n659min\n"
    "660min\n661min\n662min\n663min\n664min\n665min\n666min\n667min\n668min\n669min\n"
    "670min\n671min\n672min\n673min\n674min\n675min\n676min\n677min\n678min\n679min\n"
    "680min\n681min\n682min\n683min\n684min\n685min\n686min\n687min\n688min\n689min\n"
    "690min\n691min\n692min\n693min\n694min\n695min\n696min\n697min\n698min\n699min\n"
    "700min\n701min\n702min\n703min\n704min\n705min\n706min\n707min\n708min\n709min\n"
    "710min\n711min\n712min\n713min\n714min\n715min\n716min\n717min\n718min\n719min\n"
    "720min";
static const char capacity_limit_picker_text[] =
    "OFF\n100mAh\n200mAh\n300mAh\n400mAh\n500mAh\n600mAh\n700mAh\n800mAh\n900mAh\n"
    "1000mAh\n1100mAh\n1200mAh\n1300mAh\n1400mAh\n1500mAh\n1600mAh\n1700mAh\n1800mAh\n1900mAh\n"
    "2000mAh\n2100mAh\n2200mAh\n2300mAh\n2400mAh\n2500mAh\n2600mAh\n2700mAh\n2800mAh\n2900mAh\n"
    "3000mAh\n3100mAh\n3200mAh\n3300mAh\n3400mAh\n3500mAh\n3600mAh\n3700mAh\n3800mAh\n3900mAh\n"
    "4000mAh\n4100mAh\n4200mAh\n4300mAh\n4400mAh\n4500mAh\n4600mAh\n4700mAh\n4800mAh\n4900mAh\n"
    "5000mAh\n5100mAh\n5200mAh\n5300mAh\n5400mAh\n5500mAh\n5600mAh\n5700mAh\n5800mAh\n5900mAh\n"
    "6000mAh\n6100mAh\n6200mAh\n6300mAh\n6400mAh\n6500mAh\n6600mAh\n6700mAh\n6800mAh\n6900mAh\n"
    "7000mAh\n7100mAh\n7200mAh\n7300mAh\n7400mAh\n7500mAh\n7600mAh\n7700mAh\n7800mAh\n7900mAh\n"
    "8000mAh\n8100mAh\n8200mAh\n8300mAh\n8400mAh\n8500mAh\n8600mAh\n8700mAh\n8800mAh\n8900mAh\n"
    "9000mAh\n9100mAh\n9200mAh\n9300mAh\n9400mAh\n9500mAh\n9600mAh\n9700mAh\n9800mAh\n9900mAh\n"
    "10000mAh\n10100mAh\n10200mAh\n10300mAh\n10400mAh\n10500mAh\n10600mAh\n10700mAh\n10800mAh\n10900mAh\n"
    "11000mAh\n11100mAh\n11200mAh\n11300mAh\n11400mAh\n11500mAh\n11600mAh\n11700mAh\n11800mAh\n11900mAh\n"
    "12000mAh\n12100mAh\n12200mAh\n12300mAh\n12400mAh\n12500mAh\n12600mAh\n12700mAh\n12800mAh\n12900mAh\n"
    "13000mAh\n13100mAh\n13200mAh\n13300mAh\n13400mAh\n13500mAh\n13600mAh\n13700mAh\n13800mAh\n13900mAh\n"
    "14000mAh\n14100mAh\n14200mAh\n14300mAh\n14400mAh\n14500mAh\n14600mAh\n14700mAh\n14800mAh\n14900mAh\n"
    "15000mAh\n15100mAh\n15200mAh\n15300mAh\n15400mAh\n15500mAh\n15600mAh\n15700mAh\n15800mAh\n15900mAh\n"
    "16000mAh\n16100mAh\n16200mAh\n16300mAh\n16400mAh\n16500mAh\n16600mAh\n16700mAh\n16800mAh\n16900mAh\n"
    "17000mAh\n17100mAh\n17200mAh\n17300mAh\n17400mAh\n17500mAh\n17600mAh\n17700mAh\n17800mAh\n17900mAh\n"
    "18000mAh\n18100mAh\n18200mAh\n18300mAh\n18400mAh\n18500mAh\n18600mAh\n18700mAh\n18800mAh\n18900mAh\n"
    "19000mAh\n19100mAh\n19200mAh\n19300mAh\n19400mAh\n19500mAh\n19600mAh\n19700mAh\n19800mAh\n19900mAh\n"
    "20000mAh\n20100mAh\n20200mAh\n20300mAh\n20400mAh\n20500mAh\n20600mAh\n20700mAh\n20800mAh\n20900mAh\n"
    "21000mAh\n21100mAh\n21200mAh\n21300mAh\n21400mAh\n21500mAh\n21600mAh\n21700mAh\n21800mAh\n21900mAh\n"
    "22000mAh\n22100mAh\n22200mAh\n22300mAh\n22400mAh\n22500mAh\n22600mAh\n22700mAh\n22800mAh\n22900mAh\n"
    "23000mAh\n23100mAh\n23200mAh\n23300mAh\n23400mAh\n23500mAh\n23600mAh\n23700mAh\n23800mAh\n23900mAh\n"
    "24000mAh\n24100mAh\n24200mAh\n24300mAh\n24400mAh\n24500mAh\n24600mAh\n24700mAh\n24800mAh\n24900mAh\n"
    "25000mAh\n25100mAh\n25200mAh\n25300mAh\n25400mAh\n25500mAh\n25600mAh\n25700mAh\n25800mAh\n25900mAh\n"
    "26000mAh\n26100mAh\n26200mAh\n26300mAh\n26400mAh\n26500mAh\n26600mAh\n26700mAh\n26800mAh\n26900mAh\n"
    "27000mAh\n27100mAh\n27200mAh\n27300mAh\n27400mAh\n27500mAh\n27600mAh\n27700mAh\n27800mAh\n27900mAh\n"
    "28000mAh\n28100mAh\n28200mAh\n28300mAh\n28400mAh\n28500mAh\n28600mAh\n28700mAh\n28800mAh\n28900mAh\n"
    "29000mAh\n29100mAh\n29200mAh\n29300mAh\n29400mAh\n29500mAh\n29600mAh\n29700mAh\n29800mAh\n29900mAh\n"
    "30000mAh\n30100mAh\n30200mAh\n30300mAh\n30400mAh\n30500mAh\n30600mAh\n30700mAh\n30800mAh\n30900mAh\n"
    "31000mAh\n31100mAh\n31200mAh\n31300mAh\n31400mAh\n31500mAh\n31600mAh\n31700mAh\n31800mAh\n31900mAh\n"
    "32000mAh\n32100mAh\n32200mAh\n32300mAh\n32400mAh\n32500mAh\n32600mAh\n32700mAh\n32800mAh\n32900mAh\n"
    "33000mAh\n33100mAh\n33200mAh\n33300mAh\n33400mAh\n33500mAh\n33600mAh\n33700mAh\n33800mAh\n33900mAh\n"
    "34000mAh\n34100mAh\n34200mAh\n34300mAh\n34400mAh\n34500mAh\n34600mAh\n34700mAh\n34800mAh\n34900mAh\n"
    "35000mAh\n35100mAh\n35200mAh\n35300mAh\n35400mAh\n35500mAh\n35600mAh\n35700mAh\n35800mAh\n35900mAh\n"
    "36000mAh\n36100mAh\n36200mAh\n36300mAh\n36400mAh\n36500mAh\n36600mAh\n33700mAh\n36800mAh\n36900mAh\n"
    "37000mAh\n37100mAh\n37200mAh\n37300mAh\n37400mAh\n37500mAh\n37600mAh\n37700mAh\n37800mAh\n37900mAh\n"
    "38000mAh\n38100mAh\n38200mAh\n38300mAh\n38400mAh\n38500mAh\n38600mAh\n38700mAh\n38800mAh\n38900mAh\n"
    "39000mAh\n39100mAh\n39200mAh\n39300mAh\n39400mAh\n39500mAh\n39600mAh\n39700mAh\n39800mAh\n39900mAh\n"
    "40000mAh\n40100mAh\n40200mAh\n40300mAh\n40400mAh\n40500mAh\n40600mAh\n40700mAh\n40800mAh\n40900mAh\n"
    "41000mAh\n41100mAh\n41200mAh\n41300mAh\n41400mAh\n41500mAh\n41600mAh\n41700mAh\n41800mAh\n41900mAh\n"
    "42000mAh\n42100mAh\n42200mAh\n42300mAh\n42400mAh\n42500mAh\n42600mAh\n42700mAh\n42800mAh\n42900mAh\n"
    "43000mAh\n43100mAh\n43200mAh\n43300mAh\n43400mAh\n43500mAh\n43600mAh\n43700mAh\n43800mAh\n43900mAh\n"
    "44000mAh\n44100mAh\n44200mAh\n44300mAh\n44400mAh\n44500mAh\n44600mAh\n44700mAh\n44800mAh\n44900mAh\n"
    "45000mAh\n45100mAh\n45200mAh\n45300mAh\n45400mAh\n45500mAh\n45600mAh\n45700mAh\n45800mAh\n45900mAh\n"
    "46000mAh\n46100mAh\n46200mAh\n46300mAh\n46400mAh\n46500mAh\n46600mAh\n46700mAh\n46800mAh\n46900mAh\n"
    "47000mAh\n47100mAh\n47200mAh\n47300mAh\n47400mAh\n47500mAh\n47600mAh\n47700mAh\n47800mAh\n47900mAh\n"
    "48000mAh\n48100mAh\n48200mAh\n48300mAh\n48400mAh\n48500mAh\n48600mAh\n48700mAh\n48800mAh\n48900mAh\n"
    "49000mAh\n49100mAh\n49200mAh\n49300mAh\n49400mAh\n49500mAh\n49600mAh\n49700mAh\n49800mAh\n49900mAh\n"
    "50000mAh";
static const char language_picker_text[]   = "English\n简体中文 \n日本語 \nDeutsch\nFrançais \nРусский ";
static const char dc_voltage_picker_text[] = "5.0V\n5.1V\n5.2V\n5.3V\n5.4V\n5.5V\n5.6V\n5.7V\n5.8V\n5.9V\n"
                                             "6.0V\n6.1V\n6.2V\n6.3V\n6.4V\n6.5V\n6.6V\n6.7V\n6.8V\n6.9V\n"
                                             "7.0V\n7.1V\n7.2V\n7.3V\n7.4V\n7.5V\n7.6V\n7.7V\n7.8V\n7.9V\n"
                                             "8.0V\n8.1V\n8.2V\n8.3V\n8.4V\n8.5V\n8.6V\n8.7V\n8.8V\n8.9V\n"
                                             "9.0V\n9.1V\n9.2V\n9.3V\n9.4V\n9.5V\n9.6V\n9.7V\n9.8V\n9.9V\n"
                                             "10.0V\n10.1V\n10.2V\n10.3V\n10.4V\n10.5V\n10.6V\n10.7V\n10.8V\n10.9V\n"
                                             "11.0V\n11.1V\n11.2V\n11.3V\n11.4V\n11.5V\n11.6V\n11.7V\n11.8V\n11.9V\n"
                                             "12.0V\n12.1V\n12.2V\n12.3V\n12.4V\n12.5V\n12.6V\n12.7V\n12.8V\n12.9V\n"
                                             "13.0V\n13.1V\n13.2V\n13.3V\n13.4V\n13.5V\n13.6V\n13.7V\n13.8V\n13.9V\n"
                                             "14.0V\n14.1V\n14.2V\n14.3V\n14.4V\n14.5V\n14.6V\n14.7V\n14.8V\n14.9V\n"
                                             "15.0V\n15.1V\n15.2V\n15.3V\n15.4V\n15.5V\n15.6V\n15.7V\n15.8V\n15.9V\n"
                                             "16.0V\n16.1V\n16.2V\n16.3V\n16.4V\n16.5V\n16.6V\n16.7V\n16.8V\n16.9V\n"
                                             "17.0V\n17.1V\n17.2V\n17.3V\n17.4V\n17.5V\n17.6V\n17.7V\n17.8V\n17.9V\n"
                                             "18.0V\n18.1V\n18.2V\n18.3V\n18.4V\n18.5V\n18.6V\n18.7V\n18.8V\n18.9V\n"
                                             "19.0V\n19.1V\n19.2V\n19.3V\n19.4V\n19.5V\n19.6V\n19.7V\n19.8V\n19.9V\n"
                                             "20.0V\n20.1V\n20.2V\n20.3V\n20.4V\n20.5V\n20.6V\n20.7V\n20.8V\n20.9V\n"
                                             "21.0V\n21.1V\n21.2V\n21.3V\n21.4V\n21.5V\n21.6V\n21.7V\n21.8V\n21.9V\n"
                                             "22.0V\n22.1V\n22.2V\n22.3V\n22.4V\n22.5V\n22.6V\n22.7V\n22.8V\n22.9V\n"
                                             "23.0V\n23.1V\n23.2V\n23.3V\n23.4V\n23.5V\n23.6V\n23.7V\n23.8V\n23.9V\n"
                                             "24.0V\n24.1V\n24.2V\n24.3V\n24.4V\n24.5V\n24.6V\n24.7V\n24.8V\n24.9V\n"
                                             "25.0V\n25.1V\n25.2V\n25.3V\n25.4V\n25.5V\n25.6V\n25.7V\n25.8V\n25.9V\n"
                                             "26.0V\n26.1V\n26.2V\n26.3V\n26.4V\n26.5V\n26.6V\n26.7V\n26.8V\n26.9V\n"
                                             "27.0V";
static const char dc_current_picker_text[] = "1.0A\n1.1A\n1.2A\n1.3A\n1.4A\n1.5A\n1.6A\n1.7A\n1.8A\n1.9A\n"
                                             "2.0A\n2.1A\n2.2A\n2.3A\n2.4A\n2.5A\n2.6A\n2.7A\n2.8A\n2.9A\n"
                                             "3.0A\n3.1A\n3.2A\n3.3A\n3.4A\n3.5A\n3.6A\n3.7A\n3.8A\n3.9A\n"
                                             "4.0A\n4.1A\n4.2A\n4.3A\n4.4A\n4.5A\n4.6A\n4.7A\n4.8A\n4.9A\n"
                                             "5.0A\n5.1A\n5.2A\n5.3A\n5.4A\n5.5A\n5.6A\n5.7A\n5.8A\n5.9A\n"
                                             "6.0A\n6.1A\n6.2A\n6.3A\n6.4A\n6.5A\n6.6A\n6.7A\n6.8A\n6.9A\n"
                                             "7.0A\n7.1A\n7.2A\n7.3A\n7.4A\n7.5A\n7.6A\n7.7A\n7.8A\n7.9A\n"
                                             "8.0A\n8.1A\n8.2A\n8.3A\n8.4A\n8.5A\n8.6A\n8.7A\n8.8A\n8.9A\n"
                                             "9.0A\n9.1A\n9.2A\n9.3A\n9.4A\n9.5A\n9.6A\n9.7A\n9.8A\n9.9A\n"
                                             "10.0A";
static const char* const lithium_storage_picker_options[] = {
    "   3.75V\n   3.76V\n   3.77V\n   3.78V\n   3.79V\n   3.80V\n   3.81V\n   3.82V\n   3.83V\n   3.84V\n"
    " 3.85V\n   3.86V\n   3.87V\n   3.88V\n   3.89V\n   3.90V",
    "   3.70V\n   3.71V\n   3.72V\n   3.73V\n   3.74V\n   3.75V\n   3.76V\n   3.77V\n   3.78V\n   3.79V\n"
    " 3.80V\n   3.81V\n   3.82V\n   3.83V\n   3.84V\n   3.85V",
    "   3.25V\n   3.26V\n   3.27V\n   3.28V\n   3.29V\n 3.30V\n   3.31V\n   3.32V\n   3.33V\n   3.34V\n"
    "   3.35V\n   3.36V\n   3.37V\n   3.38V\n   3.39V\n   3.40V",
    "   3.85V\n   3.86V\n   3.87V\n   3.88V\n   3.89V\n 3.90V\n   3.91V\n   3.92V\n   3.93V\n   3.94V\n"
    "   3.95V",
};
static const char* const lead_acid_charge_picker_options[] = {
    "   2.30V\n   2.31V\n   2.32V\n   2.33V\n   2.34V\n   2.35V\n   2.36V\n   2.37V\n   2.38V\n   2.39V\n"
    " 2.40V\n   2.41V\n   2.42V\n   2.43V\n   2.44V\n   2.45V\n   2.46V\n   2.47V\n   2.48V\n   2.49V\n"
    "   2.50V\n   2.51V\n   2.52V\n   2.53V\n   2.54V\n   2.55V\n   2.56V\n   2.57V\n   2.58V\n   2.59V\n"
    "   2.60V\n   2.61V\n   2.62V\n   2.63V\n   2.64V\n   2.65V\n   2.66V\n   2.67V\n   2.68V\n   2.69V\n"
    "   2.70V\n   2.71V\n   2.72V\n   2.73V\n   2.74V\n   2.75V",
    "   2.30V\n   2.31V\n   2.32V\n   2.33V\n   2.34V\n   2.35V\n   2.36V\n   2.37V\n   2.38V\n   2.39V\n"
    "   2.40V\n   2.41V\n   2.42V\n   2.43V\n   2.44V\n 2.45V\n   2.46V\n   2.47V\n   2.48V\n   2.49V\n"
    "   2.50V\n   2.51V\n   2.52V\n   2.53V\n   2.54V\n   2.55V\n   2.56V\n   2.57V\n   2.58V\n   2.59V\n"
    "   2.60V\n   2.61V\n   2.62V\n   2.63V\n   2.64V\n   2.65V\n   2.66V\n   2.67V\n   2.68V\n   2.69V\n"
    "   2.70V\n   2.71V\n   2.72V\n   2.73V\n   2.74V\n   2.75V",
    "   2.30V\n   2.31V\n   2.32V\n   2.33V\n   2.34V\n   2.35V\n   2.36V\n   2.37V\n   2.38V\n   2.39V\n"
    "   2.40V\n   2.41V\n   2.42V\n   2.43V\n   2.44V\n 2.45V\n   2.46V\n   2.47V\n   2.48V\n   2.49V\n"
    "   2.50V\n   2.51V\n   2.52V\n   2.53V\n   2.54V\n   2.55V\n   2.56V\n   2.57V\n   2.58V\n   2.59V\n"
    "   2.60V\n   2.61V\n   2.62V\n   2.63V\n   2.64V\n   2.65V\n   2.66V\n   2.67V\n   2.68V\n   2.69V\n"
    "   2.70V\n   2.71V\n   2.72V\n   2.73V\n   2.74V\n   2.75V",
};
static const char* const condition_discharge_picker_options[] = {
    "   3.00V\n   3.10V\n   3.20V\n 3.30V\n   3.40V",
    "   2.90V\n   3.00V\n   3.10V\n 3.20V\n   3.30V",
    "   2.60V\n   2.70V\n   2.80V\n 2.90V\n   3.00V",
    "   3.10V\n   3.20V\n   3.30V\n 3.40V\n   3.50V",
    "   0.60V\n   0.70V\n   0.80V\n 0.9V\n   1.00V",
    "   0.60V\n   0.70V\n   0.80V\n 0.9V\n   1.00V",
    "   1.80V\n 1.90V\n   2.00V",
};
static const char* const condition_charge_picker_options[] = {
    "   4.15V\n   4.16V\n   4.17V\n   4.18V\n   4.19V\n 4.20V\n   4.21V\n   4.22V\n   4.23V\n   4.24V\n"
    "   4.25V",
    "   4.05V\n   4.06V\n   4.07V\n   4.08V\n   4.09V\n 4.10V\n   4.11V\n   4.12V\n   4.13V\n   4.14V\n"
    "   4.15V\n   4.16V\n   4.17V\n   4.18V\n   4.19V\n   4.20V\n   4.21V\n   4.22V\n   4.23V\n   4.24V\n"
    "   4.25V",
    "   3.58V\n   3.59V\n   3.60V\n   3.61V\n   3.62V\n   3.63V\n   3.64V\n 3.65V\n   3.66V\n   3.67V\n"
    "   3.68V\n   3.69V\n   3.70V",
    "   4.25V\n   4.26V\n   4.27V\n   4.28V\n   4.29V\n   4.30V\n   4.31V\n   4.32V\n   4.33V\n   4.34V\n"
    " 4.35V\n   4.36V\n   4.37V\n   4.38V\n   4.39V\n   4.40V\n   4.41V\n   4.42V\n   4.43V\n   4.44V\n"
    "   4.45V\n   4.46V\n   4.47V\n   4.48V\n   4.49V\n   4.50V",
    "   -3ΔmV\n   -4ΔmV\n   -5ΔmV\n -6ΔmV\n   -7ΔmV\n   -8ΔmV\n   -9ΔmV\n   -10ΔmV\n   -11ΔmV\n   -12ΔmV",
    "   -3ΔmV\n   -4ΔmV\n   -5ΔmV\n -6ΔmV\n   -7ΔmV\n   -8ΔmV\n   -9ΔmV\n   -10ΔmV\n   -11ΔmV\n   -12ΔmV",
    " ",
};
/* Stock 0x0805855C holds five RGB565 values, each in a 32-bit word.
 * The separate palette at 0x08058554 uses the same
 * final two colors. */
static const system_setting_palette_t system_setting_palette = {
    .heading_text_rgb565     = 0xFFFFu,
    .heading_main_rgb565     = 0x1187u,
    .heading_gradient_rgb565 = 0x1187u,
    .unavailable_row_rgb565  = 0xC618u,
    .available_row_rgb565    = 0x3BCCu,
};
static lv_style_t system_setting_heading_style;
static lv_style_t system_setting_heading_label_style;
static lv_obj_t*  system_setting_chevrons[SYSTEM_SETTING_ROW_BACK];

static const char* const system_setting_titles[] = {
    "System Setting",
    "系统设置 ",
    "システムセット ",
    "Systemeinst",
    "Réglage système",
    "Сист.настройки",
};
static const char* const system_setting_row_titles[SYSTEM_SETTING_ROW_COUNT][6] = {
    [SYSTEM_SETTING_ROW_DC_INPUT_SOURCE] =
        {
            "DC Input Source",
            "直流输入源 ",
            "DC入力ソース ",
            "DC-Quelle",
            "Source d’entrée CC",
            "Источник DC-входа",
        },
    [SYSTEM_SETTING_ROW_TASK_PARAMETERS] =
        {
            "Task Parameters",
            "任务设置 ",
            "タスクコウモク ",
            "Funktionseinst",
            "Paramètres de tâche",
            "Параметры задачи",
        },
    [SYSTEM_SETTING_ROW_PREFERENCE] =
        {
            "Preference",
            "系统设置 ",
            "システムセット ",
            "Systemeinst",
            "Réglage système",
            "Сист.настройки",
        },
    [SYSTEM_SETTING_ROW_DC_POWER] =
        {
            "DC Power",
            "DC电源 ",
            "DCパワー ",
            "Gleichstrom",
            "Puiss DC",
            "DС питание",
        },
    [SYSTEM_SETTING_ROW_BATTERY_METER] =
        {
            "Battery Meter",
            "电池测量 ",
            "セルデンアツ",
            "Akku-Meter",
            "Mesures",
            "Измер.аккум",
        },
    [SYSTEM_SETTING_ROW_FACTORY_SETTINGS] =
        {
            "Factory Settings",
            "恢复出厂设置 ",
            "ショキカスル",
            "Werkseinst.",
            "Réglages d'usine",
            "Заводские настройки",
        },
    [SYSTEM_SETTING_ROW_SYSTEM_INFO] =
        {
            "System Info",
            "系统信息 ",
            "システムインフォ ",
            "Sys. Info",
            "Infos système",
            "Сист.инфо",
        },
    [SYSTEM_SETTING_ROW_SYSTEM_UPGRADE] =
        {
            "System Upgrade",
            "系统升级 ",
            "システムコウシン",
            "Sys. Upgrade",
            "Mise à jour système",
            "Обновление системы",
        },
    [SYSTEM_SETTING_ROW_REGULATORY] =
        {
            "Regulatory",
            "认证",
            "規制ラベル ",
            "Zertifizierung",
            "Réglementation",
            "Сертификация",
        },
    [SYSTEM_SETTING_ROW_BACK] =
        {
            "Back",
            " 返回 ",
            "戻る",
            "Zurück",
            "Retour",
            "Назад",
        },
};

static screen_manager_t   screen_manager;
static screen_container_t screen_containers[B6NEO_SCREEN_COUNT]; /* Stock 0x2000BFD8 */

/* Keypad dispatch uses the selected destination immediately. Stock initial ID at 0x20002B08 is zero. */
b6neo_screen_id_t active_screen_id = B6NEO_SCREEN_NONE;

/* The DC Input Source popup owns a separate style block at 0x2000E3EC. */
static menu_list_styles_t dc_input_source_popup_list_styles;

/* These stock root slots start at zero and are assigned at registration. */
lv_obj_t*        main_charger_screen_root;        /* 0x20002B0C */
static lv_obj_t* calibrate_screen_root;           /* 0x20002B48 */
lv_obj_t*        cell_monitor_screen_root;        /* 0x20002B68 */
lv_obj_t*        charge_setting_screen_root;      /* 0x20002B8C */
static lv_obj_t* system_setting_screen_root;      /* 0x20002C38 */
static lv_obj_t* task_parameters_screen_root;     /* 0x20002C50 */
static lv_obj_t* system_settings_screen_root;     /* 0x20002C88 */
lv_obj_t*        dc_power_screen_root;            /* 0x20002CB0 */
lv_obj_t*        battery_meter_screen_root;       /* 0x20002CF8 */
static lv_obj_t* system_info_screen_root;         /* 0x20002D24 */
static lv_obj_t* factory_settings_screen_root;    /* 0x20002D28 */
static lv_obj_t* system_upgrade_screen_root;      /* 0x20002D3C */
static lv_obj_t* voltage_calibration_screen_root; /* 0x20002D4C */
static lv_obj_t* regulatory_screen_root;          /* 0x20002D9C */
static lv_obj_t* dc_input_source_screen_root;     /* 0x20002DA0 */

/* Stock ROM cell-number glyphs, in balance-lead order. */
static const char* const cell_number_text[B6NEO_MAX_BALANCE_CELLS] = {
    "1",
    "2",
    "3",
    "4",
    "5",
    "6",
};

/* Stock minute labels from the initialized table at 0x2000251C. */
static const char* const minute_unit_by_language[] = {
    "Minute ",
    "分钟 ",
    "分   ",
    "Minute ",
    "Minute ",
    "Минута",
};

/* Localized tables at stock RW addresses 0x20002790 and 0x200027A8. */
static const char* const battery_meter_titles[BATTERY_METER_LANGUAGE_COUNT] = {
    ">Battery Meter",
    ">电池测量 ",
    ">セルデンアツ ",
    ">Akku-Meter",
    ">Mesures",
    ">Измер.аккум",
};
static const char* const battery_meter_test_messages[BATTERY_METER_LANGUAGE_COUNT][BATTERY_METER_TEST_STATUS_COUNT] = {
    {"Wait ", "Checking", "End"},
    {"等待 ", "检查中 ", "检查结束 "},
    {"等待 ", "チェック ", "エンド "},
    {"Wait", "Prüfung", "Ende"},
    {"Wait", "Contrôle", "Fin"},
    {"Wait ", "Проверка... ", "Завершение "},
};

/* Stock style templates and the font shared with the other screens. */
static lv_style_t              battery_meter_panel_style; /* Stock 0x2000D628 */
static lv_style_t              battery_meter_title_style; /* Stock 0x2000D6A0 */
static battery_meter_widgets_t battery_meter_widgets = {0};

static cell_monitor_header_t        cell_monitor_header        = {0};
static voltage_calibration_header_t voltage_calibration_header = {0}; /* Stock 0x20002D50. */
static lv_obj_t*                    cell_monitor_input_captions[CELL_MONITOR_SUPPLY_ROW_COUNT];
static lv_obj_t*                    cell_monitor_input_values[CELL_MONITOR_SUPPLY_ROW_COUNT];
static lv_obj_t*                    cell_monitor_charge_cycle_labels[NICKEL_CYCLE_HISTORY_LENGTH];
static lv_obj_t*                    cell_monitor_discharge_cycle_labels[NICKEL_CYCLE_HISTORY_LENGTH];
static lv_task_t*                   voltage_calibration_refresh_timer; /* Stock 0x20002D6C. */
static lv_task_t*                   dashboard_refresh_timer;
static lv_obj_t*                    dashboard_content_panel;

static lv_obj_t*  cell_monitor_cell_labels[B6NEO_MAX_BALANCE_CELLS]; /* Stock 0x2000CA68 */
static lv_obj_t*  cell_monitor_total_label;                          /* Stock 0x20002B6C */
static lv_task_t* cell_monitor_update_task;                          /* Stock 0x20002B7C */
static uint8_t    cell_monitor_cycle_layout;                         /* Stock 0x20000103 */
static uint8_t    dashboard_refresh_count;                           /* Stock 0x20002B47. */
static uint8_t    cell_monitor_refresh_count;                        /* Stock 0x20002B83 */

uint8_t           cell_monitor_page; /* Stock 0x20002B81 */
uint8_t           dashboard_show_cycle_count      = 0;
uint8_t           cell_monitor_error_exit_latched = 0;
struct _lv_obj_t* battery_meter_fault_dialog      = NULL;

uint8_t battery_meter_start_pending;   /* Stock 0x20002D20 */
uint8_t battery_meter_resistance_view; /* Stock 0x20002D22 */
uint8_t battery_meter_test_status;     /* Stock 0x20000208 */

/* Both Calibrate views reuse these labels. The initial diagnostics screen places
 * Vi/Vo first, then the cells. The
 * stock calibration refresh reverses those rows. */
enum
{
    CALIBRATION_DIAGNOSTIC_ROW_COUNT = 7,
    CALIBRATION_STATUS_SCROLL_SPEED  = 50,
};

static struct
{
    lv_obj_t*  title;
    lv_obj_t*  status;
    lv_obj_t*  rows[CALIBRATION_DIAGNOSTIC_ROW_COUNT];
    lv_task_t* refresh_task;
    lv_style_t panel_style;
    lv_style_t title_style;
    lv_style_t measurements_style;
    lv_style_t step_style;
    lv_style_t status_style;
    lv_style_t row_styles[CALIBRATION_DIAGNOSTIC_ROW_COUNT];
} calibration_display;

typedef struct
{
    calibration_status_t status;
    calibration_step_t   step;
    calibration_mode_t   mode;
} factory_calibration_display_snapshot_t;

static factory_calibration_display_snapshot_t last_displayed_factory_calibration;

// -----------------------------------------------------------------------------
// Function Prototypes
// -----------------------------------------------------------------------------

static void                  build_calibrate_screen(lv_obj_t* screen);
static void                  build_calibrate_status_label(lv_obj_t* calibration_panel);
static void                  build_charge_setting_menu(lv_obj_t* menu_panel);
static void                  build_charge_setting_screen(lv_obj_t* screen);
static void                  build_dc_power_menu(lv_obj_t* menu_panel);
static void                  build_main_charger_screen(lv_obj_t* screen);
static void                  build_preference_menu(lv_obj_t* menu_panel);
static void                  refresh_cell_monitor_cycle_or_input_view(void);
static void                  refresh_voltage_calibration_screen(void);
static void                  update_output_debug_screen(void);
static void                  create_screen_containers(void);
static void                  register_application_screens(void);
static void                  initialize_screen_manager(void);
static lv_obj_t*             get_screen_container_by_id(b6neo_screen_id_t screen_id);
static void                  clear_screen_manager_stack(void);
static void                  request_screen_transition(b6neo_screen_id_t screen_id);
static bool                  clear_screen_registration(b6neo_screen_id_t screen_id);
static bool                  register_screen_callbacks(b6neo_screen_id_t       screen_id,
                                                       screen_callback_t       initialize,
                                                       screen_callback_t       update,
                                                       screen_callback_t       cleanup,
                                                       screen_event_callback_t event);
static void                  ignore_screen_event(uint32_t event, uint32_t value);
static void                  register_main_charger_screen(b6neo_screen_id_t screen_id);
static void                  initialize_calibrate_screen(void);
static void                  clear_calibrate_screen(void);
static void                  register_calibrate_screen(b6neo_screen_id_t screen_id);
static void                  initialize_cell_monitor_screen(void);
static void                  clear_cell_monitor_screen(void);
static void                  stop_confirmation_event_cb(lv_obj_t* widget, lv_event_t event);
static void                  register_cell_monitor_screen(b6neo_screen_id_t screen_id);
static void                  register_charge_setting_screen(b6neo_screen_id_t screen_id);
static void                  initialize_system_setting_screen(void);
static void                  clear_system_settings_menu_screen(void);
static void                  register_system_setting_screen(b6neo_screen_id_t screen_id);
static void                  initialize_task_parameters_screen(void);
static void                  clear_task_parameters_screen(void);
static void                  register_task_parameters_screen(b6neo_screen_id_t screen_id);
static void                  register_system_settings_screen(b6neo_screen_id_t screen_id);
static void                  initialize_dc_power_screen(void);
static void                  clear_dc_power_screen(void);
static void                  build_dc_input_source_menu(lv_obj_t* menu_panel);
static void                  update_calibdiag_screen(lv_obj_t* diagnostic_panel);
static void                  register_dc_power_screen(b6neo_screen_id_t screen_id);
static void                  initialize_battery_meter_screen(void);
static void                  clear_battery_meter_screen(void);
static void                  register_battery_meter_screen(b6neo_screen_id_t screen_id);
static void                  initialize_system_info_screen(void);
static void                  clear_system_info_screen(void);
static void                  register_system_info_screen(b6neo_screen_id_t screen_id);
static void                  initialize_factory_settings_screen(void);
static void                  clear_factory_settings_screen(void);
static void                  register_factory_settings_screen(b6neo_screen_id_t screen_id);
static void                  initialize_system_upgrade_screen(void);
static void                  clear_system_upgrade_screen(void);
static void                  register_system_upgrade_screen(b6neo_screen_id_t screen_id);
static void                  initialize_voltage_calibration_screen(void);
static void                  clear_voltage_calibration_screen(void);
static void                  register_voltage_calibration_screen(b6neo_screen_id_t screen_id);
static void                  initialize_regulatory_screen(void);
static void                  clear_regulatory_screen(void);
static void                  register_regulatory_screen(b6neo_screen_id_t screen_id);
static void                  register_dc_input_source_screen(b6neo_screen_id_t screen_id);
static void                  build_cell_monitor_screen(lv_obj_t* screen);
static void                  build_voltage_calibration_reference_readouts(lv_obj_t* panel, lv_obj_t* label_template);
static void                  update_cellmonitor_screen(lv_obj_t* panel, lv_obj_t* label_template);
static void                  refresh_cell_voltage_or_ir_values(uint16_t displayed_pack_mv);
static void                  build_battery_meter_screen(lv_obj_t* screen);
static void                  refresh_battery_meter_screen(void);
static void                  refresh_battery_meter_readouts(void);
static void                  build_battery_meter_cell_readouts(lv_obj_t* label_template);
static void                  build_cell_voltage_grid(lv_obj_t* panel, lv_obj_t* label_template, lv_obj_t** labels);
static void                  set_cell_voltage_label(lv_obj_t* label, unsigned int cell_index, uint16_t millivolts);
static void                  refresh_battery_meter_units(void);
static void                  refresh_dashboard_battery_gauge(uint8_t charge_percent, charger_output_mode_t output_mode);
static void                  refresh_cell_monitor_measurements_or_input_view(void);
static charger_output_mode_t get_dashboard_output_direction(void);
static void
refresh_battery_charge_dashboard(uint32_t elapsed_seconds, uint16_t display_current_ma, uint16_t display_voltage_mv);
static void        refresh_dc_power_dashboard(void);
static void        fit_dashboard_title(bool dc_power);
static void        get_dashboard_pack_voltage(uint16_t* pack_voltage_mv);
static void        refresh_dashboard_battery_values(uint8_t* charge_percent, uint16_t* pack_voltage_mv);
static void        set_dashboard_battery_gauge_colors(uint16_t rgb565);
static void        set_battery_gauge_bar_opacity(unsigned bar, lv_opa_t opacity);
static void        create_charge_setting_row_highlight(lv_obj_t* parent, charge_setting_row_t row);
static const char* get_charger_fault_message(charger_fault_code_t fault);
static void        build_voltage_calibration_footer(lv_obj_t* calibration_panel);
static lv_obj_t*   build_startup_warning_overlay(lv_obj_t* parent);
static void        build_system_settings_menu(lv_obj_t* content_parent);
static void        build_yes_no_prompt_buttons(lv_obj_t* parent, yes_no_prompt_t* prompt);
static void        refresh_calibration_measurements(void);
static void        calibration_display_refresh_task(lv_task_t* task);
static void        voltage_calibration_refresh_task(lv_task_t* task);
static void        battery_meter_refresh_task(lv_task_t* task);
static void        cell_monitor_refresh_task(lv_task_t* task);
static void        main_charger_screen_refresh_task(lv_task_t* task);
static void        update_charging_screen(lv_obj_t* charging_panel);

void build_voltage_calibration_screen(lv_obj_t* screen);
void refresh_usb_pd_contract_display(void);
void update_endofchg_screen(lv_obj_t* screen);
void update_charge_setting_row_visibility(void);

// -----------------------------------------------------------------------------
// Screen Management
// -----------------------------------------------------------------------------

void initialize_and_register_screens(void)

{
    create_screen_containers();
    register_application_screens();
    return;
}

uint32_t push_screen_and_request_transition(b6neo_screen_id_t screen_id)
{
    if ((unsigned int)screen_id >= B6NEO_SCREEN_COUNT || screen_manager.transition_busy ||
        screen_manager.stack_top >= SCREEN_STACK_CAPACITY - 1 ||
        screen_manager.stack[screen_manager.stack_top] == screen_id)
    {
        return 0;
    }

    screen_manager.stack_top++;
    screen_manager.stack[screen_manager.stack_top] = screen_id;
    request_screen_transition(screen_manager.stack[screen_manager.stack_top]);
    return 1;
}

uint32_t pop_screen_and_request_transition(void)
{
    if (screen_manager.transition_busy || screen_manager.stack_top == 0)
    {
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
    if (screen_manager.transition_busy || screen_manager.stack_top < 2)
    {
        return 0;
    }

    screen_manager.stack[screen_manager.stack_top] = B6NEO_SCREEN_NONE;
    screen_manager.stack_top -= 2;
    request_screen_transition(screen_manager.stack[screen_manager.stack_top]);
    return 1;
}

void dispatch_active_screen_event(uint32_t event, uint32_t value)
{
    screen_event_callback_t callback = screen_manager.registrations[screen_manager.active_id].event;
    if (callback != NULL)
    {
        callback(event, value);
    }
}

/* 0x08023084 - Take down the previous screen before initializing the requested
 * screen. The unchanged-screen path
 * clears the busy flag and runs its update. */
void service_screen_manager(void)
{
    if (screen_manager.requested_id != screen_manager.serviced_id)
    {
        screen_manager.transition_busy = 1;
        if (screen_manager.serviced_id < B6NEO_SCREEN_COUNT)
        {
            screen_callback_t cleanup = screen_manager.registrations[screen_manager.serviced_id].cleanup;
            if (cleanup != NULL)
            {
                cleanup();
            }
        }

        screen_manager.previous_id = screen_manager.serviced_id;
        screen_manager.active_id   = screen_manager.requested_id;
        if (screen_manager.requested_id < B6NEO_SCREEN_COUNT)
        {
            screen_callback_t initialize = screen_manager.registrations[screen_manager.requested_id].initialize;
            if (initialize != NULL)
            {
                initialize();
            }
        }
        screen_manager.serviced_id = screen_manager.requested_id;
    }
    else
    {
        screen_manager.transition_busy = 0;
        if (screen_manager.active_id < B6NEO_SCREEN_COUNT)
        {
            screen_callback_t update = screen_manager.registrations[screen_manager.active_id].update;
            if (update != NULL)
            {
                update();
            }
        }
    }
}

// -----------------------------------------------------------------------------
// Screen Registration
// -----------------------------------------------------------------------------

/* Screen 4 is titled "System Setting". Screen 5, reached through
 * its Preference row, is titled ">System Settings".
 */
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
    register_screen_callbacks(screen_id,
                              initialize_charge_setting_screen,
                              NULL,
                              clear_charge_setting_screen,
                              ignore_screen_event);
}

static void register_calibrate_screen(b6neo_screen_id_t screen_id)
{
    calibrate_screen_root = get_screen_container_by_id(screen_id);
    register_screen_callbacks(screen_id,
                              initialize_calibrate_screen,
                              NULL,
                              clear_calibrate_screen,
                              ignore_screen_event);
}

static void register_dc_power_screen(b6neo_screen_id_t screen_id)
{
    dc_power_screen_root = get_screen_container_by_id(screen_id);
    register_screen_callbacks(screen_id, initialize_dc_power_screen, NULL, clear_dc_power_screen, ignore_screen_event);
}

/* Register the main charger dashboard as screen 1. */
static void register_main_charger_screen(b6neo_screen_id_t screen_id)
{
    main_charger_screen_root = get_screen_container_by_id(screen_id);
    register_screen_callbacks(screen_id,
                              initialize_main_charger_screen,
                              NULL,
                              clear_main_charger_screen,
                              ignore_screen_event);
}

static void register_cell_monitor_screen(b6neo_screen_id_t screen_id)
{
    cell_monitor_screen_root = get_screen_container_by_id(screen_id);
    register_screen_callbacks(screen_id,
                              initialize_cell_monitor_screen,
                              NULL,
                              clear_cell_monitor_screen,
                              ignore_screen_event);
}

static void register_system_settings_screen(b6neo_screen_id_t screen_id)
{
    system_settings_screen_root = get_screen_container_by_id(screen_id);
    register_screen_callbacks(screen_id,
                              initialize_system_settings_screen,
                              NULL,
                              clear_system_settings_preference_screen,
                              ignore_screen_event);
}

static void register_regulatory_screen(b6neo_screen_id_t screen_id)
{
    regulatory_screen_root = get_screen_container_by_id(screen_id);
    register_screen_callbacks(screen_id,
                              initialize_regulatory_screen,
                              NULL,
                              clear_regulatory_screen,
                              ignore_screen_event);
}

/* 0x0801F004 - Register screen 12 and its callbacks. */
static void register_battery_meter_screen(b6neo_screen_id_t screen_id)
{
    battery_meter_screen_root = get_screen_container_by_id(screen_id);
    register_screen_callbacks(screen_id,
                              initialize_battery_meter_screen,
                              NULL,
                              clear_battery_meter_screen,
                              ignore_screen_event);
}

/* 0x0801F03C - Register screen 8 and its callbacks. */
static void register_factory_settings_screen(b6neo_screen_id_t screen_id)
{
    factory_settings_screen_root = get_screen_container_by_id(screen_id);
    register_screen_callbacks(screen_id,
                              initialize_factory_settings_screen,
                              NULL,
                              clear_factory_settings_screen,
                              ignore_screen_event);
}

static void register_dc_input_source_screen(b6neo_screen_id_t screen_id)
{
    dc_input_source_screen_root = get_screen_container_by_id(screen_id);
    register_screen_callbacks(screen_id,
                              initialize_dc_input_source_screen,
                              NULL,
                              clear_dc_input_source_screen,
                              ignore_screen_event);
}

static void register_voltage_calibration_screen(b6neo_screen_id_t screen_id)
{
    voltage_calibration_screen_root = get_screen_container_by_id(screen_id);
    register_screen_callbacks(screen_id,
                              initialize_voltage_calibration_screen,
                              NULL,
                              clear_voltage_calibration_screen,
                              ignore_screen_event);
}

static void register_system_setting_screen(b6neo_screen_id_t screen_id)
{
    system_setting_screen_root = get_screen_container_by_id(screen_id);
    register_screen_callbacks(screen_id,
                              initialize_system_setting_screen,
                              NULL,
                              clear_system_settings_menu_screen,
                              ignore_screen_event);
}

/* 0x0801F11C - Register screen 7 and its callbacks. */
static void register_task_parameters_screen(b6neo_screen_id_t screen_id)
{
    task_parameters_screen_root = get_screen_container_by_id(screen_id);
    register_screen_callbacks(screen_id,
                              initialize_task_parameters_screen,
                              NULL,
                              clear_task_parameters_screen,
                              ignore_screen_event);
}

/* 0x0801F154 - Register screen 13 and its callbacks. */
static void register_system_upgrade_screen(b6neo_screen_id_t screen_id)
{
    system_upgrade_screen_root = get_screen_container_by_id(screen_id);
    register_screen_callbacks(screen_id,
                              initialize_system_upgrade_screen,
                              NULL,
                              clear_system_upgrade_screen,
                              ignore_screen_event);
}

static void register_system_info_screen(b6neo_screen_id_t screen_id)
{
    system_info_screen_root = get_screen_container_by_id(screen_id);
    register_screen_callbacks(screen_id,
                              initialize_system_info_screen,
                              NULL,
                              clear_system_info_screen,
                              ignore_screen_event);
}

static bool clear_screen_registration(b6neo_screen_id_t screen_id)
{
    if ((unsigned int)screen_id < B6NEO_SCREEN_COUNT)
    {
        screen_manager.registrations[screen_id] = (screen_registration_t){0};
        return true;
    }
    return false;
}

/* 0x0801EE38 - Write the four callbacks for a screen ID into the screen manager table. */
static bool register_screen_callbacks(b6neo_screen_id_t       screen_id,
                                      screen_callback_t       initialize,
                                      screen_callback_t       update,
                                      screen_callback_t       cleanup,
                                      screen_event_callback_t event)
{
    if ((unsigned int)screen_id < B6NEO_SCREEN_COUNT)
    {
        screen_manager.registrations[screen_id] = (screen_registration_t){
            .initialize = initialize,
            .update     = update,
            .cleanup    = cleanup,
            .event      = event,
        };
        return true;
    }
    return false;
}

// -----------------------------------------------------------------------------
// Screen Initialization
// -----------------------------------------------------------------------------

static void initialize_screen_manager(void)
{
    screen_manager.requested_id    = B6NEO_SCREEN_NONE;
    screen_manager.serviced_id     = B6NEO_SCREEN_NONE;
    screen_manager.transition_busy = 0;
    for (b6neo_screen_id_t screen_id = B6NEO_SCREEN_NONE; screen_id < B6NEO_SCREEN_COUNT; ++screen_id)
    {
        clear_screen_registration(screen_id);
    }
    clear_screen_manager_stack();
}

void initialize_dc_input_source_screen(void)

{
    lv_style_t* title_style_address;
    lv_obj_t*   panel;
    lv_obj_t*   menu_panel;
    lv_obj_t*   label;
    uint16_t    panel_gradient_rgb565;
    uint16_t    panel_main_rgb565;
    uint16_t    value_rgb565;
    uint16_t    title_rgb565;

    dc_input_widgets.selection_seeded = 0;
    lv_obj_move_foreground(dc_input_source_screen_root);
    lv_style_copy(&dc_input_title_style, &lv_style_plain_color);
    dc_input_title_style.text.font       = B6NEO_MENU_FONT;
    title_style_address                  = &dc_input_title_style;
    title_rgb565                         = (uint16_t)dc_input_palette_rgb565[0];
    dc_input_title_style.text.color.full = title_rgb565;
    lv_style_copy(&dc_input_value_style, title_style_address);
    value_rgb565                         = (uint16_t)dc_input_palette_rgb565[1];
    dc_input_value_style.text.color.full = value_rgb565;
    lv_style_copy(&dc_input_panel_style, &lv_style_plain_color);
    panel_main_rgb565                         = (uint16_t)dc_input_palette_rgb565[2];
    dc_input_panel_style.body.main_color.full = panel_main_rgb565;
    panel_gradient_rgb565                     = (uint16_t)dc_input_palette_rgb565[3];
    dc_input_panel_style.body.grad_color.full = panel_gradient_rgb565;
    panel                                     = lv_obj_create(dc_input_source_screen_root, 0);
    lv_obj_set_style(panel, &dc_input_panel_style);
    lv_obj_set_size(panel, 160, 26);
    lv_obj_align(panel, dc_input_source_screen_root, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    menu_panel = lv_obj_create(dc_input_source_screen_root, panel);
    lv_obj_set_size(menu_panel, 160, 100);
    lv_obj_align(menu_panel, dc_input_source_screen_root, LV_ALIGN_IN_BOTTOM_MID, 0, 0);
    label = lv_label_create(panel, 0);
    lv_obj_set_style(label, &dc_input_title_style);
    lv_label_set_text_fmt(label, ">%s", dc_input_source_title[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    lv_obj_align(label, panel, LV_ALIGN_IN_LEFT_MID, 5, 0);
    build_dc_input_source_menu(menu_panel);
    initialize_menu_roller_styles(B6NEO_MENU_FONT);
    dc_input_editor = DC_INPUT_EDITOR_CLOSED;
    return;
}

static void initialize_regulatory_screen(void)

{
    lv_obj_t* content_widget;
    lv_obj_t* panel;
    lv_obj_t* label;
    lv_obj_t* regulatory_label;
    uint16_t  regulatory_text_rgb565;
    uint16_t  header_gradient_rgb565;
    uint16_t  header_main_rgb565;
    uint16_t  title_rgb565;

    lv_obj_move_foreground(regulatory_screen_root);
    lv_style_copy(&regulatory_title_style, &lv_style_plain_color);
    regulatory_title_style.text.font       = B6NEO_MENU_FONT;
    title_rgb565                           = (uint16_t)regulatory_palette_rgb565[0];
    regulatory_title_style.text.color.full = title_rgb565;
    lv_style_copy(&regulatory_header_style, &lv_style_plain_color);
    header_main_rgb565                           = (uint16_t)regulatory_palette_rgb565[1];
    regulatory_header_style.body.main_color.full = header_main_rgb565;
    header_gradient_rgb565                       = (uint16_t)regulatory_palette_rgb565[2];
    regulatory_header_style.body.grad_color.full = header_gradient_rgb565;
    content_widget                               = lv_obj_create(regulatory_screen_root, 0);
    lv_obj_set_style(content_widget, &regulatory_header_style);
    lv_obj_set_size(content_widget, 160, 26);
    lv_obj_align(content_widget, regulatory_screen_root, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    panel = lv_obj_create(regulatory_screen_root, content_widget);
    lv_obj_set_size(panel, 160, 100);
    lv_obj_align(panel, regulatory_screen_root, LV_ALIGN_IN_BOTTOM_MID, 0, 0);
    label = lv_label_create(content_widget, 0);
    lv_obj_set_style(label, &regulatory_title_style);
    lv_label_set_text(label, regulatory_title[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    lv_obj_align(label, content_widget, LV_ALIGN_IN_LEFT_MID, 5, 0);
    lv_style_copy(&regulatory_label_style, &lv_style_plain_color);
    regulatory_label_style.text.font       = B6NEO_DISPLAY_FONT;
    regulatory_text_rgb565                 = (uint16_t)regulatory_palette_rgb565[3];
    regulatory_label_style.text.color.full = regulatory_text_rgb565;
    content_widget                         = lv_label_create(panel, 0);
    lv_obj_set_style(content_widget, &regulatory_label_style);
    lv_label_set_text_fmt(content_widget, "");
    lv_obj_align(content_widget, panel, LV_ALIGN_IN_TOP_LEFT, 40, 10);
    label = lv_label_create(panel, 0);
    lv_obj_set_style(label, &regulatory_label_style);
    lv_label_set_text_fmt(label, "");
    lv_obj_align(label, panel, LV_ALIGN_IN_TOP_LEFT, 90, 10);
    regulatory_label = lv_label_create(panel, 0);
    lv_obj_set_style(regulatory_label, &regulatory_label_style);
    lv_label_set_text_fmt(regulatory_label, "");
    lv_obj_align(regulatory_label, content_widget, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    content_widget = lv_label_create(panel, 0);
    lv_obj_set_style(content_widget, &regulatory_label_style);
    lv_label_set_text_fmt(content_widget, "");
    lv_obj_align(content_widget, label, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    return;
}

static void initialize_voltage_calibration_screen(void)

{
    lv_obj_move_foreground(voltage_calibration_screen_root);
    build_voltage_calibration_screen(voltage_calibration_screen_root);
    return;
}

/* 0x08024618 - Recovered from Thumb disassembly. Build the first
 * System Upgrade prompt. The English header is
 * ">System Upgrade" and the
 * body is "System Upgrade?". Initially highlight NO in the YES/NO row.
 */
static void initialize_system_upgrade_screen(void)

{
    lv_obj_t* screen = (lv_obj_t*)(system_upgrade_screen_root);
    lv_obj_t* header;
    lv_obj_t* title_label;
    lv_obj_t* question_label;

    lv_obj_move_foreground(screen);
    lv_style_copy(&system_upgrade_caption_style, &lv_style_plain_color);
    system_upgrade_caption_style.text.font       = B6NEO_MENU_FONT;
    system_upgrade_caption_style.text.color.full = (uint16_t)system_upgrade_palette_rgb565[0];
    lv_style_copy(&system_upgrade_header_style, &lv_style_plain_color);
    system_upgrade_header_style.body.main_color.full = (uint16_t)system_upgrade_palette_rgb565[1];
    system_upgrade_header_style.body.grad_color.full = system_upgrade_header_style.body.main_color.full;
    header                                           = lv_obj_create(screen, 0);
    lv_obj_set_style(header, &system_upgrade_header_style);
    lv_obj_set_size(header, 160, 26);
    lv_obj_align(header, screen, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    system_upgrade_prompt.content = lv_obj_create(screen, header);
    lv_obj_set_size((lv_obj_t*)(system_upgrade_prompt.content), 160, 100);
    lv_obj_align((lv_obj_t*)(system_upgrade_prompt.content), screen, LV_ALIGN_IN_BOTTOM_MID, 0, 0);
    title_label = lv_label_create(header, 0);
    lv_obj_set_style(title_label, &system_upgrade_caption_style);
    lv_label_set_text(title_label, system_upgrade_title[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    lv_obj_align(title_label, header, LV_ALIGN_IN_LEFT_MID, 5, 0);
    question_label = lv_label_create((lv_obj_t*)(system_upgrade_prompt.content), 0);
    lv_obj_set_style(question_label, &system_upgrade_caption_style);
    lv_label_set_text(question_label, system_upgrade_question[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    lv_obj_align(question_label, (lv_obj_t*)(system_upgrade_prompt.content), LV_ALIGN_IN_TOP_MID, 0, 10);
    lv_obj_set_auto_realign(question_label, 1);
    build_yes_no_prompt_buttons((lv_obj_t*)(system_upgrade_prompt.content), &system_upgrade_prompt.choices);
    system_upgrade_prompt.focused_widget = system_upgrade_prompt.choices.yes_button;
    return;
}

/* 0x080244B8 - Recovered from Thumb. Build >Factory Settings and the
 * localized Restore Factory Settings? prompt. The
 * menu entry is pictured on manual p. 27. */
static void initialize_factory_settings_screen(void)

{
    lv_obj_t* screen = factory_settings_screen_root;
    lv_obj_t* header;
    lv_obj_t* title;
    lv_obj_t* question;

    lv_obj_move_foreground(screen);
    lv_style_copy(&factory_settings_label_style, &lv_style_plain_color);
    factory_settings_label_style.text.font       = B6NEO_MENU_FONT;
    factory_settings_label_style.text.color.full = (uint16_t)factory_settings_palette_rgb565[0];
    lv_style_copy(&factory_settings_panel_style, &lv_style_plain_color);
    factory_settings_panel_style.body.main_color.full = (uint16_t)factory_settings_palette_rgb565[1];
    factory_settings_panel_style.body.grad_color.full = factory_settings_panel_style.body.main_color.full;
    header                                            = lv_obj_create(screen, 0);
    lv_obj_set_style(header, &factory_settings_panel_style);
    lv_obj_set_size(header, 160, 26);
    lv_obj_align(header, screen, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    factory_settings_prompt.content = lv_obj_create(screen, header);
    lv_obj_set_size(factory_settings_prompt.content, 160, 100);
    lv_obj_align(factory_settings_prompt.content, screen, LV_ALIGN_IN_BOTTOM_MID, 0, 0);
    title = lv_label_create(header, 0);
    lv_obj_set_style(title, &factory_settings_label_style);
    lv_label_set_text(title, factory_settings_title[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    lv_obj_align(title, header, LV_ALIGN_IN_LEFT_MID, 5, 0);
    question = lv_label_create(factory_settings_prompt.content, 0);
    lv_obj_set_style(question, &factory_settings_label_style);
    lv_label_set_text(question, factory_reset_question[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    lv_obj_align(question, factory_settings_prompt.content, LV_ALIGN_IN_TOP_MID, 0, 10);
    lv_obj_set_auto_realign(question, 1);
    build_yes_no_prompt_buttons(factory_settings_prompt.content, &factory_settings_prompt.choices);
    factory_settings_prompt.focused_widget = factory_settings_prompt.choices.yes_button;
    return;
}

static void initialize_system_info_screen(void)

{
    uint16_t header_gradient_rgb565;
    uint16_t header_main_rgb565;
    uint16_t title_rgb565;

    lv_obj_move_foreground(system_info_screen_root);
    lv_style_copy(&system_info_title_style, &lv_style_plain_color);
    system_info_title_style.text.font       = B6NEO_MENU_FONT;
    title_rgb565                            = (uint16_t)system_info_palette_rgb565[0];
    system_info_title_style.text.color.full = title_rgb565;
    lv_style_copy(&system_info_header_style, &lv_style_plain_color);
    header_main_rgb565                            = (uint16_t)system_info_palette_rgb565[1];
    system_info_header_style.body.main_color.full = header_main_rgb565;
    header_gradient_rgb565                        = (uint16_t)system_info_palette_rgb565[2];
    system_info_header_style.body.grad_color.full = header_gradient_rgb565;
    lv_obj_t* header                              = lv_obj_create(system_info_screen_root, NULL);
    lv_obj_set_style(header, &system_info_header_style);
    lv_obj_set_size(header, 160, 26);
    lv_obj_align(header, system_info_screen_root, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    lv_obj_t* details_panel = lv_obj_create(system_info_screen_root, header);
    lv_obj_set_size(details_panel, 160, 100);
    lv_obj_align(details_panel, system_info_screen_root, LV_ALIGN_IN_BOTTOM_MID, 0, 0);

    const uint8_t language     = STOCK_SECONDARY_SETTINGS.fields.language_index;
    lv_obj_t*     screen_title = lv_label_create(header, NULL);
    lv_obj_set_style(screen_title, &system_info_title_style);
    lv_label_set_text(screen_title, system_info_title[language]);
    lv_obj_align(screen_title, header, LV_ALIGN_IN_LEFT_MID, 5, 0);

    lv_obj_t* hardware_version_label = lv_label_create(details_panel, NULL);
    lv_obj_set_style(hardware_version_label, &system_info_title_style);
    lv_label_set_text_fmt(hardware_version_label, "%s: %s", hardware_version_caption[language], B6NEO_HARDWARE_VERSION);
    lv_obj_align(hardware_version_label, details_panel, LV_ALIGN_IN_TOP_LEFT, 3, 10);

    lv_obj_t* firmware_version_label = lv_label_create(details_panel, hardware_version_label);
    lv_label_set_text_fmt(firmware_version_label, "%s: %s", firmware_version_caption[language], firmware_version);
    lv_obj_align(firmware_version_label, hardware_version_label, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 6);

    enum
    {
        PRODUCT_ID_DIGITS_PER_LINE = B6NEO_PRODUCT_ID_HEX_LENGTH / 2
    };
    char product_identity[B6NEO_PRODUCT_ID_HEX_LENGTH + 1];
    format_b6neo_product_identity(product_identity);
    lv_obj_t* product_id_label = lv_label_create(details_panel, hardware_version_label);
    lv_obj_set_style(product_id_label, &system_info_title_style);
    lv_label_set_text_fmt(product_id_label,
                          "PID: %.*s\n        %s",
                          PRODUCT_ID_DIGITS_PER_LINE,
                          product_identity,
                          product_identity + PRODUCT_ID_DIGITS_PER_LINE);
    lv_obj_align(product_id_label, firmware_version_label, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 6);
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
    lv_style_t* title_style_address;
    lv_obj_t*   panel;
    lv_obj_t*   menu_panel;
    lv_obj_t*   label;
    uint16_t    panel_gradient_rgb565;
    uint16_t    panel_main_rgb565;
    uint16_t    value_rgb565;
    uint16_t    title_rgb565;

    lv_obj_move_foreground(dc_power_screen_root);
    lv_style_copy(&dc_power_title_style, &lv_style_plain_color);
    dc_power_title_style.text.font       = B6NEO_MENU_FONT;
    title_style_address                  = &dc_power_title_style;
    title_rgb565                         = (uint16_t)dc_power_palette_rgb565[0];
    dc_power_title_style.text.color.full = title_rgb565;
    lv_style_copy(&dc_power_value_style, title_style_address);
    value_rgb565                         = (uint16_t)dc_power_palette_rgb565[1];
    dc_power_value_style.text.color.full = value_rgb565;
    lv_style_copy(&dc_power_header_style, &lv_style_plain_color);
    panel_main_rgb565                          = (uint16_t)dc_power_palette_rgb565[2];
    dc_power_header_style.body.main_color.full = panel_main_rgb565;
    panel_gradient_rgb565                      = (uint16_t)dc_power_palette_rgb565[3];
    dc_power_header_style.body.grad_color.full = panel_gradient_rgb565;
    panel                                      = lv_obj_create(dc_power_screen_root, 0);
    lv_obj_set_style(panel, &dc_power_header_style);
    lv_obj_set_size(panel, 160, 26);
    lv_obj_align(panel, dc_power_screen_root, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    menu_panel = lv_obj_create(dc_power_screen_root, panel);
    lv_obj_set_size(menu_panel, 160, 100);
    lv_obj_align(menu_panel, dc_power_screen_root, LV_ALIGN_IN_BOTTOM_MID, 0, 0);
    label = lv_label_create(panel, 0);
    lv_obj_set_style(label, &dc_power_title_style);
    lv_label_set_text(label, dc_power_menu_title[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    lv_obj_align(label, panel, LV_ALIGN_IN_LEFT_MID, 5, 0);
    build_dc_power_menu(menu_panel);
    initialize_menu_roller_styles(B6NEO_MENU_FONT);
    return;
}

void initialize_system_settings_screen(void)

{
    lv_style_t* title_style_address;
    lv_obj_t*   panel;
    lv_obj_t*   menu_panel;
    lv_obj_t*   label;
    uint16_t    panel_gradient_rgb565;
    uint16_t    panel_main_rgb565;
    uint16_t    title_rgb565;

    lv_obj_move_foreground(system_settings_screen_root);
    lv_style_copy(&preference_text_style, &lv_style_plain_color);
    preference_text_style.text.font       = B6NEO_MENU_FONT;
    title_style_address                   = &preference_text_style;
    title_rgb565                          = (uint16_t)preference_palette_rgb565[0];
    preference_text_style.text.color.full = title_rgb565;
    lv_style_copy(&preference_heading_style, title_style_address);
    preference_heading_style.text.color.full = 0;
    lv_style_copy(&preference_panel_style, &lv_style_plain_color);
    panel_main_rgb565                           = (uint16_t)preference_palette_rgb565[1];
    preference_panel_style.body.main_color.full = panel_main_rgb565;
    panel_gradient_rgb565                       = (uint16_t)preference_palette_rgb565[2];
    preference_panel_style.body.grad_color.full = panel_gradient_rgb565;
    panel                                       = lv_obj_create(system_settings_screen_root, 0);
    lv_obj_set_style(panel, &preference_panel_style);
    lv_obj_set_size(panel, 160, 26);
    lv_obj_align(panel, system_settings_screen_root, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    menu_panel = lv_obj_create(system_settings_screen_root, panel);
    lv_obj_set_size(menu_panel, 160, 100);
    lv_obj_align(menu_panel, system_settings_screen_root, LV_ALIGN_IN_BOTTOM_MID, 0, 0);
    label = lv_label_create(panel, 0);
    lv_obj_set_style(label, &preference_text_style);
    lv_label_set_text(label, system_settings_title[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    lv_obj_align(label, panel, LV_ALIGN_IN_LEFT_MID, 5, 0);
    initialize_menu_roller_styles(B6NEO_MENU_FONT);
    build_preference_menu(menu_panel);
    refresh_preference_menu_highlight();
    return;
}

/* 0x08023F10 - Recovered from Thumb. Build >Task Parameters and the rows
 * illustrated in the manual's System Setting
 * table (p. 30). */
static void initialize_task_parameters_screen(void)

{
    lv_obj_t* screen = task_parameters_screen_root;
    lv_obj_t* header;
    lv_obj_t* content;
    lv_obj_t* title;

    lv_obj_move_foreground(screen);
    lv_style_copy(&task_parameters_title_style, &lv_style_plain_color);
    task_parameters_title_style.text.font       = B6NEO_MENU_FONT;
    task_parameters_title_style.text.color.full = (uint16_t)task_parameters_palette_rgb565[0];
    lv_style_copy(&task_parameters_header_style, &lv_style_plain_color);
    task_parameters_header_style.body.main_color.full = (uint16_t)task_parameters_palette_rgb565[1];
    task_parameters_header_style.body.grad_color.full = (uint16_t)task_parameters_palette_rgb565[2];
    initialize_menu_roller_styles(B6NEO_MENU_FONT);
    header = lv_obj_create(screen, 0);
    lv_obj_set_style(header, &task_parameters_header_style);
    lv_obj_set_size(header, 160, 26);
    lv_obj_align(header, screen, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    content = lv_obj_create(screen, header);
    lv_obj_set_size(content, 160, 100);
    lv_obj_align(content, screen, LV_ALIGN_IN_BOTTOM_MID, 0, 0);
    title = lv_label_create(header, 0);
    lv_obj_set_style(title, &task_parameters_title_style);
    lv_label_set_text(title, task_parameters_title[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    lv_obj_align(title, header, LV_ALIGN_IN_LEFT_MID, 5, 0);
    update_endofchg_screen(content);
    return;
}

static void initialize_system_setting_screen(void)
{
    lv_obj_move_foreground(system_setting_screen_root);
    lv_style_copy(&system_setting_heading_label_style, &lv_style_plain_color);
    system_setting_heading_label_style.text.font       = B6NEO_MENU_FONT;
    system_setting_heading_label_style.text.color.full = system_setting_palette.heading_text_rgb565;
    lv_style_copy(&system_setting_heading_style, &system_setting_heading_label_style);
    system_setting_heading_style.body.main_color.full = system_setting_palette.heading_main_rgb565;
    system_setting_heading_style.body.grad_color.full = system_setting_palette.heading_gradient_rgb565;

    lv_obj_t* heading = lv_obj_create(system_setting_screen_root, NULL);
    lv_obj_set_style(heading, &system_setting_heading_style);
    lv_obj_set_size(heading, 160, 26);
    lv_obj_align(heading, system_setting_screen_root, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    lv_obj_t* menu_panel = lv_obj_create(system_setting_screen_root, heading);
    lv_obj_set_size(menu_panel, 160, 100);
    lv_obj_align(menu_panel, system_setting_screen_root, LV_ALIGN_IN_BOTTOM_MID, 0, 0);

    lv_obj_t* title = lv_label_create(heading, NULL);
    lv_obj_set_style(title, &system_setting_heading_label_style);
    lv_label_set_text(title, system_setting_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    lv_obj_align(title, heading, LV_ALIGN_IN_LEFT_MID, 5, 0);
    build_system_settings_menu(menu_panel);

    const system_setting_row_t last_opened_row = (system_setting_row_t)system_setting_widgets.last_opened_row;
    if (last_opened_row == SYSTEM_SETTING_ROW_DC_INPUT_SOURCE || last_opened_row >= SYSTEM_SETTING_ROW_BACK)
    {
        refresh_system_settings_menu_highlight();
    }
    else
    {
        lv_list_set_btn_selected(system_setting_widgets.list, system_setting_rows[last_opened_row]);
        system_setting_widgets.last_opened_row = SYSTEM_SETTING_ROW_DC_INPUT_SOURCE;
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
    const battery_chemistry_t chemistry = STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
    cell_monitor_cycle_layout = (is_nickel_chemistry_selected() || chemistry == BATTERY_CHEMISTRY_LEAD_ACID) &&
                                input_transition_state != INPUT_TRANSITION_ENTERING_BALANCE_MONITOR;
    /* Page 2 is the input supply readout. Startup PD preview enters directly here. */
    if (startup_pd_preview_active != 0)
    {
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
    output_debug.active = false;
    set_output_pwm_period_profile(OUTPUT_PWM_PROFILE_50_KHZ);
    return;
}

/* Bring the main screen forward, build its widgets and optionally show the startup warning. */
void initialize_main_charger_screen(void)

{
    lv_obj_t* warning_overlay;

    dashboard_dc_view_latched = 0;
    lv_obj_move_foreground(main_charger_screen_root);
    build_main_charger_screen(main_charger_screen_root);
    active_screen_id = B6NEO_SCREEN_MAIN_CHARGER;
    if (((startup_warning_active == 1) && (input_transition_state <= INPUT_TRANSITION_MAIN_SUPPLY_PRESENT)) &&
        (STOCK_SECONDARY_SETTINGS.fields.startup_warning_enabled == 1))
    {
        warning_overlay        = build_startup_warning_overlay(main_charger_screen_root);
        startup_warning_widget = warning_overlay;
    }
    else
    {
        startup_warning_active = 0;
    }
    return;
}

static void create_screen_containers(void)
{
    for (b6neo_screen_id_t screen_id = B6NEO_SCREEN_NONE; screen_id < B6NEO_SCREEN_COUNT; screen_id++)
    {
        screen_container_t* container = &screen_containers[screen_id];
        container->root               = lv_cont_create(lv_scr_act(), NULL);
        lv_coord_t height             = get_active_screen_height();
        lv_coord_t width              = get_active_screen_width();
        lv_obj_set_size(container->root, width, height);
        lv_obj_align(container->root, NULL, LV_ALIGN_CENTER, 0, 0);
        lv_cont_set_fit4(container->root, 0, 0, 0, 0);

        /* Stock lv_style_plain at 0x20004084 and RGB565 at 0x0805809C. */
        lv_style_copy(&container->style, &lv_style_plain);
        container->style.body.main_color.full = 0xffff;
        container->style.body.grad_color      = container->style.body.main_color;
        lv_obj_set_style(container->root, &container->style);
    }
}

// -----------------------------------------------------------------------------
// Screen and Widget Construction
// -----------------------------------------------------------------------------

/* 0x0802C030 - Draw the battery gauge from a five-point outline, a terminal and four fill bars.
 * The battery icon is
 * visible on the dashboard illustrated on manual p. 13. */
static void build_main_battery_icon(lv_obj_t* parent, uint16_t background_rgb565)
{
    static const lv_point_t outline_points[] = {
        {40, 10},
        {70, 10},
        {70, 55},
        {40, 55},
        {40, 10},
    }; /* Stock 0x080580AE. */
    battery_gauge_t* gauge = &battery_gauge;

    lv_style_copy(&gauge->panel_style, &lv_style_plain_color);
    gauge->panel_style.body.main_color.full = background_rgb565;
    gauge->panel_style.body.grad_color.full = background_rgb565;
    gauge->panel_style.body.radius          = 30;
    gauge->panel                            = lv_obj_create(parent, NULL);
    lv_obj_set_style(gauge->panel, &gauge->panel_style);
    lv_obj_set_size(gauge->panel, 150, 60);
    lv_obj_align(gauge->panel, parent, LV_ALIGN_IN_TOP_LEFT, -30, 3);

    gauge->terminal = lv_obj_create(gauge->panel, NULL);
    gauge->outline  = lv_line_create(gauge->panel, NULL);
    lv_style_copy(&gauge->terminal_style, &lv_style_plain_color);
    gauge->terminal_style.body.main_color.full = 0xFFFFu;
    gauge->terminal_style.body.grad_color.full = 0xFFFFu;
    lv_obj_set_size(gauge->terminal, 16, 5);
    lv_obj_align(gauge->terminal, gauge->panel, LV_ALIGN_IN_TOP_LEFT, 48, 5);
    lv_obj_set_style(gauge->terminal, &gauge->terminal_style);
    lv_style_copy(&gauge->outline_style, &lv_style_plain_color);
    gauge->outline_style.line.color.full = 0xFFFFu;
    gauge->outline_style.line.width      = 2;
    gauge->outline_style.line.rounded    = false;
    lv_line_set_points(gauge->outline, outline_points, 5);
    lv_obj_set_style(gauge->outline, &gauge->outline_style);

    gauge->bars[0].widget = lv_obj_create(gauge->panel, NULL);
    lv_style_copy(&gauge->bars[0].style, &lv_style_plain_color);
    gauge->bars[0].style.body.main_color.full = 0xFFFFu;
    gauge->bars[0].style.body.grad_color.full = 0xFFFFu;
    gauge->bars[0].style.body.opa             = LV_OPA_COVER;
    for (unsigned bar = 1; bar < 4; ++bar)
    {
        lv_style_copy(&gauge->bars[bar].style, &gauge->bars[0].style);
    }
    lv_obj_set_style(gauge->bars[0].widget, &gauge->bars[0].style);
    lv_obj_set_size(gauge->bars[0].widget, 24, 7);
    lv_obj_align(gauge->bars[0].widget, gauge->terminal, LV_ALIGN_OUT_BOTTOM_MID, 0, 5);
    for (unsigned bar = 1; bar < 4; ++bar)
    {
        gauge->bars[bar].widget = lv_obj_create(gauge->panel, gauge->bars[0].widget);
        lv_obj_align(gauge->bars[bar].widget, gauge->bars[bar - 1].widget, LV_ALIGN_OUT_BOTTOM_MID, 0, 3);
    }
}

/* 0x0802A1D0 - Build the shared fault message box for DC Power startup and Battery Meter checks. */
lv_obj_t* build_output_validation_fault_dialog(lv_obj_t* parent)

{
    lv_obj_t*                  message_box;
    const charger_fault_code_t fault_code = charger_input_state.fault_code;
    init_fault_dialog_style(&output_validation_fault_box_style);
    message_box = lv_mbox_create(parent, NULL);
    lv_mbox_set_recolor(message_box, true);
    if (fault_code == CHARGER_FAULT_MINIMUM_INPUT_VOLTAGE || fault_code == CHARGER_FAULT_MAXIMUM_INPUT_VOLTAGE)
    {
        char   fault_message[200];
        double limit_v = fault_code == CHARGER_FAULT_MINIMUM_INPUT_VOLTAGE
                             ? STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv / 1000.0
                             : 28.0;
        snprintf(fault_message, sizeof(fault_message), "%s%0.1fV", get_charger_fault_message(fault_code), limit_v);
        lv_mbox_set_text(message_box, fault_message);
    }
    else
    {
        lv_mbox_set_text(message_box, get_charger_fault_message(fault_code));
    }
    lv_obj_set_width(message_box, 160);
    lv_obj_set_height(message_box, 100);
    lv_obj_align(message_box, parent, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_event_cb(message_box, output_validation_fault_event_cb);
    lv_mbox_set_style(message_box, LV_MBOX_STYLE_BG, &output_validation_fault_box_style);
    return message_box;
}

/* 0x08025F98 - Build the 160 x 100 System Setting navigation list. */
static void build_system_settings_menu(lv_obj_t* content_parent)
{
    const uint8_t language = STOCK_SECONDARY_SETTINGS.fields.language_index;
    init_shared_menu_list_styles(B6NEO_MENU_FONT);
    lv_obj_t* list              = lv_list_create(content_parent, NULL);
    system_setting_widgets.list = list;
    lv_obj_set_size(list, 160, 100);
    lv_obj_align(list, content_parent, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    lv_list_set_style(list, LV_LIST_STYLE_BTN_REL, &shared_menu_list_styles.released_row);
    lv_list_set_style(list, LV_LIST_STYLE_BTN_PR, &shared_menu_list_styles.pressed_row);
    lv_list_set_style(list, LV_LIST_STYLE_BG, &shared_menu_list_styles.background);
    lv_list_set_style(list, LV_LIST_STYLE_SCRL, &shared_menu_list_styles.scrollable);

    for (unsigned row = SYSTEM_SETTING_ROW_DC_INPUT_SOURCE; row < SYSTEM_SETTING_ROW_COUNT; ++row)
    {
        const char* icon         = row == SYSTEM_SETTING_ROW_BACK ? LV_SYMBOL_LEFT : NULL;
        system_setting_rows[row] = lv_list_add_btn(list, icon, system_setting_row_titles[row][language]);
    }
    lv_list_set_btn_selected(list, system_setting_rows[SYSTEM_SETTING_ROW_DC_INPUT_SOURCE]);
    lv_page_set_anim_time(list, 0);
    system_setting_widgets.key_target = list;
    lv_obj_set_event_cb(list, system_settings_menu_event_cb);
    for (unsigned row = SYSTEM_SETTING_ROW_DC_INPUT_SOURCE; row < SYSTEM_SETTING_ROW_COUNT; ++row)
    {
        lv_obj_set_event_cb(system_setting_rows[row], system_settings_menu_event_cb);
    }

    lv_obj_t* chevron_template = NULL;
    for (unsigned row = SYSTEM_SETTING_ROW_DC_INPUT_SOURCE; row < SYSTEM_SETTING_ROW_BACK; ++row)
    {
        lv_obj_t* chevron            = lv_label_create(content_parent, chevron_template);
        system_setting_chevrons[row] = chevron;
        if (chevron_template == NULL)
        {
            lv_obj_set_style(chevron, &system_setting_heading_label_style);
            chevron_template = chevron;
        }
        lv_label_set_text(chevron, ">");
        lv_obj_align(chevron, system_setting_rows[row], LV_ALIGN_IN_RIGHT_MID, -5, 0);
        lv_obj_set_auto_realign(chevron, true);
    }
}

void build_voltage_calibration_screen(lv_obj_t* screen)

{
    /* The screen inherits the two stock theme templates and its icon font. */

    lv_style_copy(&voltage_calibration_panel_style, &lv_style_plain_color);
    voltage_calibration_panel_style.body.main_color.full = 0x1187;
    voltage_calibration_panel_style.body.grad_color.full = 0x1187;
    lv_style_copy(&voltage_calibration_title_style, &lv_style_plain);
    voltage_calibration_title_style.text.font  = B6NEO_MENU_FONT;
    voltage_calibration_title_style.text.color = LV_COLOR_WHITE;

    lv_obj_t* header = lv_obj_create(screen, NULL);
    lv_obj_set_style(header, &voltage_calibration_panel_style);
    lv_obj_set_size(header, 160, 27);
    lv_obj_align(header, screen, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    voltage_calibration_header.panel = header;

    lv_obj_t* panel = lv_obj_create(screen, NULL);
    lv_obj_set_style(panel, &voltage_calibration_panel_style);
    lv_obj_set_size(panel, 160, 99);
    lv_obj_align(panel, screen, LV_ALIGN_IN_BOTTOM_MID, 0, 0);

    lv_obj_t* title                        = lv_label_create(header, NULL);
    voltage_calibration_header.title_label = title;
    lv_obj_set_style(title, &voltage_calibration_title_style);

    lv_label_set_text(title, "Calibration");
    lv_obj_align(title, header, LV_ALIGN_IN_LEFT_MID, 10, 0);

    lv_obj_t* mode_label                  = lv_label_create(header, title);
    voltage_calibration_header.mode_label = mode_label;
    lv_label_set_text(mode_label, "V");
    lv_obj_align(mode_label, header, LV_ALIGN_IN_RIGHT_MID, -10, 0);

    lv_obj_t* reference_prompt                        = lv_label_create(panel, title);
    voltage_calibration_header.reference_prompt_label = reference_prompt;
    lv_label_set_text(reference_prompt, "Set Vref:");
    lv_obj_align(reference_prompt, panel, LV_ALIGN_IN_TOP_LEFT, 10, 0);

    build_voltage_calibration_reference_readouts(panel, title);
    build_voltage_calibration_footer(panel);
    voltage_calibration_refresh_timer = lv_task_create(voltage_calibration_refresh_task, 100, LV_TASK_PRIO_MID, NULL);
}

/* 0x08020384 - Build six editable cell reference labels in a 2-by-3 grid under Set Vref.
 * The alternate branch builds
 * one pack reference. Both use three decimal places. Manual p. 25. */
static void build_voltage_calibration_reference_readouts(lv_obj_t* panel, lv_obj_t* label_template)
{
    const lv_style_t* const reference_style = &voltage_calibration_title_style;

    for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
    {
        lv_style_copy(&voltage_reference_styles[cell], reference_style);
        voltage_calibration_editor.reference_mv[cell] = charger_runtime_state.cells.displayed_mv[cell];
    }
    voltage_calibration_editor.reference_mv[VOLTAGE_CALIBRATION_PACK_INDEX] =
        charger_runtime_state.displayed_pack_voltage_mv;
    if (charger_runtime_state.voltage_calibration_mode == VOLTAGE_CALIBRATION_CELLS)
    {
        for (unsigned cell = 0; cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
        {
            lv_obj_t* label = lv_label_create(panel, cell == 0 ? label_template : voltage_reference_labels[0]);
            voltage_reference_labels[cell] = label;
            lv_obj_set_style(label, &voltage_reference_styles[cell]);
            lv_label_set_text_fmt(label,
                                  "%s %0.3f",
                                  cell_number_text[cell],
                                  voltage_calibration_editor.reference_mv[cell] / 1000.0f);
            if (cell == 0)
            {
                lv_obj_align(label, panel, LV_ALIGN_IN_TOP_LEFT, 10, 20);
            }
            else if (cell == 3)
            {
                lv_obj_align(label, panel, LV_ALIGN_IN_TOP_MID, 30, 20);
            }
            else
            {
                lv_obj_align(label, voltage_reference_labels[cell - 1], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);
            }
        }
    }
    else if (charger_runtime_state.voltage_calibration_mode == VOLTAGE_CALIBRATION_PACK)
    {
        lv_obj_t* label                                          = lv_label_create(panel, label_template);
        voltage_reference_labels[VOLTAGE_CALIBRATION_PACK_INDEX] = label;
        lv_style_copy(&voltage_reference_styles[VOLTAGE_CALIBRATION_PACK_INDEX], reference_style);
        lv_obj_set_style(label, &voltage_reference_styles[VOLTAGE_CALIBRATION_PACK_INDEX]);
        lv_label_set_text_fmt(label,
                              "Σ: %0.3fV",
                              voltage_calibration_editor.reference_mv[VOLTAGE_CALIBRATION_PACK_INDEX] / 1000.0f);
        lv_obj_align(label, panel, LV_ALIGN_CENTER, 0, -10);
    }
}

/* 0x0802010C - Build the Battery Meter grid with cells 1-3 on the left and 4-6 on the right.
 * Initially display volts
 * to two decimal places and pack voltage on the Sigma row.
 * The refresh path can reuse the labels for milliohms.
 * Manual p. 27. */
static void build_battery_meter_cell_readouts(lv_obj_t* label_template)
{
    lv_obj_t* panel = battery_meter_widgets.measurement_panel;
    build_cell_voltage_grid(panel, label_template, battery_meter_widgets.cell_labels);
    battery_meter_widgets.total_label = lv_label_create(panel, battery_meter_widgets.cell_labels[0]);
    double pack_volts                 = (double)(charger_runtime_state.displayed_pack_voltage_mv / 1000.0f);
    lv_label_set_text_fmt(battery_meter_widgets.total_label, "Σ: %0.2fV", pack_volts);
    lv_obj_align(battery_meter_widgets.total_label, panel, LV_ALIGN_IN_BOTTOM_LEFT, 10, -5);
    battery_meter_widgets.test_status_label = lv_label_create(panel, battery_meter_widgets.cell_labels[0]);
}

/* 0x0801F97C - Create five charge labels and five discharge labels. The task order determines which column is on the
 * left. */
static void build_cell_monitor_cycle_columns(lv_obj_t*  panel,
                                             lv_obj_t** charge_labels,
                                             lv_obj_t** discharge_labels,
                                             lv_obj_t*  label_template)

{
    lv_obj_t* label;
    unsigned  cycle_index;

    const uint8_t task_mode = STOCK_PRIMARY_SETTINGS.fields.task.task_mode;
    const bool    charge_column_first =
        is_nickel_chemistry_selected()
            ? (task_mode == NICKEL_TASK_CHARGE || task_mode == NICKEL_TASK_REPEAK ||
               task_mode == NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE)
            : (task_mode == LEAD_ACID_TASK_NORMAL_CHARGE || task_mode == LEAD_ACID_TASK_AGM_CHARGE ||
               task_mode == LEAD_ACID_TASK_COLD_CHARGE);

    if (charge_column_first)
    {
        for (cycle_index = 0; cycle_index < 5; cycle_index = cycle_index + 1 & 0xff)
        {
            if (cycle_index == 0)
            {
                label          = lv_label_create(panel, label_template);
                *charge_labels = label;
            }
            else
            {
                label                      = lv_label_create(panel, charge_labels[0]);
                charge_labels[cycle_index] = label;
            }
            lv_label_set_text(charge_labels[cycle_index], "      ");
            if (cycle_index == 0)
            {
                lv_obj_align(charge_labels[0], panel, LV_ALIGN_IN_TOP_LEFT, 10, 0);
            }
            else
            {
                lv_obj_align(charge_labels[cycle_index],
                             charge_labels[cycle_index - 1],
                             LV_ALIGN_OUT_BOTTOM_LEFT,
                             0,
                             0);
            }
            label                         = lv_label_create(panel, charge_labels[0]);
            discharge_labels[cycle_index] = label;
            lv_label_set_text(discharge_labels[cycle_index], "      ");
            if (cycle_index == 0)
            {
                lv_obj_align(discharge_labels[0], panel, LV_ALIGN_IN_TOP_MID, 26, 0);
            }
            else
            {
                lv_obj_align(discharge_labels[cycle_index],
                             discharge_labels[cycle_index - 1],
                             LV_ALIGN_OUT_BOTTOM_LEFT,
                             0,
                             0);
            }
        }
    }
    else
    {
        for (cycle_index = 0; cycle_index < 5; cycle_index = cycle_index + 1 & 0xff)
        {
            if (cycle_index == 0)
            {
                label             = lv_label_create(panel, label_template);
                *discharge_labels = label;
            }
            else
            {
                label                         = lv_label_create(panel, discharge_labels[0]);
                discharge_labels[cycle_index] = label;
            }
            lv_label_set_text(discharge_labels[cycle_index], "      ");
            if (cycle_index == 0)
            {
                lv_obj_align(discharge_labels[0], panel, LV_ALIGN_IN_TOP_LEFT, 10, 0);
            }
            else
            {
                lv_obj_align(discharge_labels[cycle_index],
                             discharge_labels[cycle_index - 1],
                             LV_ALIGN_OUT_BOTTOM_LEFT,
                             0,
                             0);
            }
            label                      = lv_label_create(panel, discharge_labels[0]);
            charge_labels[cycle_index] = label;
            lv_label_set_text(charge_labels[cycle_index], "      ");
            if (cycle_index == 0)
            {
                lv_obj_align(charge_labels[0], panel, LV_ALIGN_IN_TOP_MID, 26, 0);
            }
            else
            {
                lv_obj_align(charge_labels[cycle_index],
                             charge_labels[cycle_index - 1],
                             LV_ALIGN_OUT_BOTTOM_LEFT,
                             0,
                             0);
            }
        }
    }
    return;
}

/* 0x0801F7DC - Create three caption/value pairs for the DC/USB-C input page of Cell Monitor. */
static void build_cell_monitor_input_supply_labels(lv_obj_t* monitor_panel)

{

    cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY] = lv_label_create(monitor_panel, NULL);
    lv_label_set_long_mode(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY], LV_LABEL_LONG_CROP);
    if (STOCK_SECONDARY_SETTINGS.fields.language_index == UI_LANGUAGE_JAPANESE)
    {
        lv_obj_set_size(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY], 90, 22);
    }
    else if (STOCK_SECONDARY_SETTINGS.fields.language_index == UI_LANGUAGE_RUSSIAN)
    {
        lv_obj_set_size(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY], 98, 22);
    }
    else
    {
        lv_obj_set_size(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY], 70, 22);
    }
    lv_obj_set_style(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY], &cell_monitor_caption_style);
    lv_label_set_text(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY], " ");
    lv_label_set_align(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY], LV_LABEL_ALIGN_RIGHT);
    lv_obj_align(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY], monitor_panel, LV_ALIGN_IN_TOP_LEFT, 0, 10);
    cell_monitor_input_captions[CELL_MONITOR_SUPPLY_SECONDARY] =
        lv_label_create(monitor_panel, cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY]);
    lv_label_set_text(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_SECONDARY], " ");
    lv_obj_align(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_SECONDARY],
                 cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY],
                 LV_ALIGN_OUT_BOTTOM_RIGHT,
                 0,
                 0);
    cell_monitor_input_captions[CELL_MONITOR_SUPPLY_CURRENT] =
        lv_label_create(monitor_panel, cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY]);
    lv_label_set_text(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_CURRENT], " ");
    lv_obj_align(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_CURRENT],
                 cell_monitor_input_captions[CELL_MONITOR_SUPPLY_SECONDARY],
                 LV_ALIGN_OUT_BOTTOM_RIGHT,
                 0,
                 0);
    cell_monitor_input_values[CELL_MONITOR_SUPPLY_PRIMARY] =
        lv_label_create(monitor_panel, cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY]);
    lv_obj_set_size(cell_monitor_input_values[CELL_MONITOR_SUPPLY_PRIMARY], 80, 22);
    lv_obj_set_style(cell_monitor_input_values[CELL_MONITOR_SUPPLY_PRIMARY], &cell_monitor_caption_style);
    lv_label_set_text(cell_monitor_input_values[CELL_MONITOR_SUPPLY_PRIMARY], " ");
    lv_label_set_align(cell_monitor_input_values[CELL_MONITOR_SUPPLY_PRIMARY], LV_LABEL_ALIGN_LEFT);
    lv_obj_align(cell_monitor_input_values[CELL_MONITOR_SUPPLY_PRIMARY],
                 cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY],
                 LV_ALIGN_OUT_RIGHT_MID,
                 10,
                 0);
    cell_monitor_input_values[CELL_MONITOR_SUPPLY_SECONDARY] =
        lv_label_create(monitor_panel, cell_monitor_input_values[CELL_MONITOR_SUPPLY_PRIMARY]);
    lv_label_set_text(cell_monitor_input_values[CELL_MONITOR_SUPPLY_SECONDARY], " ");
    lv_label_set_align(cell_monitor_input_values[CELL_MONITOR_SUPPLY_SECONDARY], LV_LABEL_ALIGN_LEFT);
    lv_obj_align(cell_monitor_input_values[CELL_MONITOR_SUPPLY_SECONDARY],
                 cell_monitor_input_captions[CELL_MONITOR_SUPPLY_SECONDARY],
                 LV_ALIGN_OUT_RIGHT_MID,
                 10,
                 0);
    cell_monitor_input_values[CELL_MONITOR_SUPPLY_CURRENT] =
        lv_label_create(monitor_panel, cell_monitor_input_values[CELL_MONITOR_SUPPLY_PRIMARY]);
    lv_label_set_text(cell_monitor_input_values[CELL_MONITOR_SUPPLY_CURRENT], " ");
    lv_label_set_align(cell_monitor_input_values[CELL_MONITOR_SUPPLY_CURRENT], LV_LABEL_ALIGN_LEFT);
    lv_obj_align(cell_monitor_input_values[CELL_MONITOR_SUPPLY_CURRENT],
                 cell_monitor_input_captions[CELL_MONITOR_SUPPLY_CURRENT],
                 LV_ALIGN_OUT_RIGHT_MID,
                 10,
                 0);
    return;
}

/* 0x0801F2B0 - Build the Preference list and its current-value labels. */
static void build_preference_menu(lv_obj_t* menu_panel)

{
    lv_obj_t* menu_widget;

    init_shared_menu_list_styles(B6NEO_MENU_FONT);
    menu_widget             = lv_list_create(menu_panel, 0);
    preference_widgets.list = menu_widget;
    lv_obj_set_size(preference_widgets.list, 160, 100);
    lv_obj_align(preference_widgets.list, menu_panel, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    lv_list_set_style(preference_widgets.list, LV_LIST_STYLE_BTN_REL, &shared_menu_list_styles.released_row);
    lv_list_set_style(preference_widgets.list, LV_LIST_STYLE_BTN_PR, &shared_menu_list_styles.pressed_row);
    lv_list_set_style(preference_widgets.list, LV_LIST_STYLE_BG, &shared_menu_list_styles.background);
    lv_list_set_style(preference_widgets.list, LV_LIST_STYLE_SCRL, &shared_menu_list_styles.scrollable);
    menu_widget = lv_list_add_btn(preference_widgets.list,
                                  0,
                                  language_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    preference_rows[PREFERENCE_ROW_LANGUAGE] = menu_widget;
    menu_widget = lv_list_add_btn(preference_widgets.list,
                                  0,
                                  backlight_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    preference_rows[PREFERENCE_ROW_BRIGHTNESS] = menu_widget;
    menu_widget =
        lv_list_add_btn(preference_widgets.list, 0, buzzer_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    preference_rows[PREFERENCE_ROW_BUZZER_VOLUME] = menu_widget;
    menu_widget = lv_list_add_btn(preference_widgets.list,
                                  0,
                                  completion_signal_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    preference_rows[PREFERENCE_ROW_COMPLETION_SIGNAL] = menu_widget;
    menu_widget = lv_list_add_btn(preference_widgets.list,
                                  0,
                                  startup_warning_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    preference_rows[PREFERENCE_ROW_STARTUP_WARNING] = menu_widget;
    menu_widget = lv_list_add_btn(preference_widgets.list,
                                  LV_SYMBOL_LEFT,
                                  back_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    preference_rows[PREFERENCE_ROW_BACK] = menu_widget;
    menu_widget                          = lv_label_create(menu_panel, 0);
    preference_widgets.language_label    = menu_widget;
    lv_obj_set_style(preference_widgets.language_label, &preference_text_style);
    lv_label_set_text_fmt(preference_widgets.language_label,
                          "%s",
                          language_names[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    lv_obj_align(preference_widgets.language_label,
                 preference_rows[PREFERENCE_ROW_LANGUAGE],
                 LV_ALIGN_IN_RIGHT_MID,
                 0,
                 0);
    lv_obj_set_auto_realign(preference_widgets.language_label, 1);
    menu_widget                         = lv_label_create(menu_panel, preference_widgets.language_label);
    preference_widgets.brightness_label = menu_widget;
    lv_label_set_text_fmt(preference_widgets.brightness_label,
                          "%s",
                          preference_level_labels[STOCK_SECONDARY_SETTINGS.fields.language_index]
                                                 [(STOCK_SECONDARY_SETTINGS.fields.lcd_brightness + 1)]);
    lv_obj_align(preference_widgets.brightness_label,
                 preference_rows[PREFERENCE_ROW_BRIGHTNESS],
                 LV_ALIGN_IN_RIGHT_MID,
                 0,
                 0);
    lv_obj_set_auto_realign(preference_widgets.brightness_label, 1);
    menu_widget                            = lv_label_create(menu_panel, preference_widgets.language_label);
    preference_widgets.buzzer_volume_label = menu_widget;
    lv_label_set_text_fmt(preference_widgets.buzzer_volume_label,
                          "%s",
                          preference_level_labels[STOCK_SECONDARY_SETTINGS.fields.language_index]
                                                 [STOCK_SECONDARY_SETTINGS.fields.buzzer_volume]);
    lv_obj_align(preference_widgets.buzzer_volume_label,
                 preference_rows[PREFERENCE_ROW_BUZZER_VOLUME],
                 LV_ALIGN_IN_RIGHT_MID,
                 0,
                 0);
    lv_obj_set_auto_realign(preference_widgets.buzzer_volume_label, 1);
    menu_widget                                = lv_label_create(menu_panel, preference_widgets.language_label);
    preference_widgets.completion_signal_label = menu_widget;
    lv_label_set_text_fmt(preference_widgets.completion_signal_label,
                          completion_signal_labels[STOCK_SECONDARY_SETTINGS.fields.language_index]
                                                  [STOCK_SECONDARY_SETTINGS.fields.repeat_completion_buzzer]);
    lv_obj_align(preference_widgets.completion_signal_label,
                 preference_rows[PREFERENCE_ROW_COMPLETION_SIGNAL],
                 LV_ALIGN_IN_RIGHT_MID,
                 0,
                 0);
    lv_obj_set_auto_realign(preference_widgets.completion_signal_label, 1);
    menu_widget                              = lv_label_create(menu_panel, preference_widgets.language_label);
    preference_widgets.startup_warning_label = menu_widget;
    lv_label_set_text_fmt(preference_widgets.startup_warning_label,
                          "%s",
                          on_off_labels[STOCK_SECONDARY_SETTINGS.fields.language_index]
                                       [STOCK_SECONDARY_SETTINGS.fields.startup_warning_enabled]);
    lv_obj_align(preference_widgets.startup_warning_label,
                 preference_rows[PREFERENCE_ROW_STARTUP_WARNING],
                 LV_ALIGN_IN_RIGHT_MID,
                 0,
                 0);
    lv_obj_set_auto_realign(preference_widgets.startup_warning_label, 1);
    lv_label_set_align(preference_widgets.startup_warning_label, LV_LABEL_ALIGN_RIGHT);
    lv_obj_set_event_cb(preference_rows[PREFERENCE_ROW_STARTUP_WARNING], preference_menu_event_cb);
    lv_label_set_align(preference_widgets.language_label, LV_LABEL_ALIGN_RIGHT);
    lv_label_set_align(preference_widgets.brightness_label, LV_LABEL_ALIGN_RIGHT);
    lv_label_set_align(preference_widgets.buzzer_volume_label, LV_LABEL_ALIGN_RIGHT);
    lv_label_set_align(preference_widgets.completion_signal_label, LV_LABEL_ALIGN_RIGHT);
    lv_list_set_btn_selected(preference_widgets.list, preference_rows[PREFERENCE_ROW_LANGUAGE]);
    lv_page_set_anim_time(preference_widgets.list, 0);
    preference_widgets.key_target = preference_widgets.list;
    lv_obj_set_event_cb(preference_widgets.list, preference_menu_event_cb);
    lv_obj_set_event_cb(preference_rows[PREFERENCE_ROW_LANGUAGE], preference_menu_event_cb);
    lv_obj_set_event_cb(preference_rows[PREFERENCE_ROW_BRIGHTNESS], preference_menu_event_cb);
    lv_obj_set_event_cb(preference_rows[PREFERENCE_ROW_BUZZER_VOLUME], preference_menu_event_cb);
    lv_obj_set_event_cb(preference_rows[PREFERENCE_ROW_COMPLETION_SIGNAL], preference_menu_event_cb);
    lv_obj_set_event_cb(preference_rows[PREFERENCE_ROW_BACK], preference_menu_event_cb);
    return;
}

/* 0x0801D3C0 - Draw a warning glyph and localized fault text over the dashboard.
 * Uses the same error table as charge
 * start. Includes input-voltage messages. Manual p. 29. */
lv_obj_t* build_main_screen_fault_overlay(lv_obj_t* parent, uint32_t accent_rgb565, int fault_code)

{
    lv_obj_t* fault_overlay;

    fault_overlay                   = lv_obj_create(parent, 0);
    main_fault_labels.icon_label    = lv_label_create(fault_overlay, NULL);
    main_fault_labels.message_label = lv_label_create(fault_overlay, NULL);
    lv_obj_t* warning_icon          = main_fault_labels.icon_label;
    lv_obj_t* warning_text          = main_fault_labels.message_label;
    init_main_screen_fault_overlay_styles((uint16_t)accent_rgb565, B6NEO_DISPLAY_FONT);
    lv_obj_set_width(fault_overlay, 160);
    lv_obj_set_height(fault_overlay, 99);
    lv_obj_set_style(fault_overlay, &main_fault_panel_style);
    lv_obj_align(fault_overlay, parent, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_align(warning_icon, LV_LABEL_ALIGN_LEFT);
    lv_obj_set_style(warning_icon, &main_fault_icon_style);
    lv_label_set_text(warning_icon, LV_SYMBOL_WARNING);
    lv_obj_align(warning_icon, fault_overlay, LV_ALIGN_IN_TOP_MID, 0, 10);
    lv_label_set_long_mode(warning_text, LV_LABEL_LONG_BREAK);
    lv_obj_set_size(warning_text, 140, 0);
    lv_label_set_align(warning_text, LV_LABEL_ALIGN_CENTER);
    lv_obj_set_style(warning_text, &main_fault_text_style);
    if (fault_code == CHARGER_FAULT_MINIMUM_INPUT_VOLTAGE || fault_code == CHARGER_FAULT_MAXIMUM_INPUT_VOLTAGE)
    {
        const uint8_t language = STOCK_SECONDARY_SETTINGS.fields.language_index;
        const bool    separate_line =
            language == UI_LANGUAGE_ENGLISH || (fault_code == CHARGER_FAULT_MAXIMUM_INPUT_VOLTAGE &&
                                                (language == UI_LANGUAGE_FRENCH || language == UI_LANGUAGE_RUSSIAN));
        const double limit_v = fault_code == CHARGER_FAULT_MINIMUM_INPUT_VOLTAGE
                                   ? STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv / 1000.0
                                   : 28.0;
        lv_label_set_text_fmt(warning_text,
                              separate_line ? "%s\n%0.1fV" : "%s%0.1fV",
                              get_charger_fault_message(fault_code),
                              limit_v);
    }
    else if (fault_code == CHARGER_FAULT_INPUT_VOLTAGE_DRIFT)
    {
        lv_label_set_text(warning_text, "Supply Voltage:");
    }
    else
    {
        lv_label_set_text(warning_text, get_charger_fault_message(fault_code));
    }
    lv_obj_align(warning_text, fault_overlay, LV_ALIGN_IN_TOP_LEFT, 8, 50);
    lv_obj_set_auto_realign(warning_text, 1);
    return fault_overlay;
}

/* The Batt IR page pictured on manual p. 25 is part of this screen. It shares the cell grid with voltage mode. */
static void build_cell_monitor_screen(lv_obj_t* screen)

{
    lv_obj_t* header;
    lv_obj_t* panel;
    lv_obj_t* label;
    int       dc_power_mode;
    unsigned  cycle_row;
    uint16_t  label_rgb565;
    uint16_t  panel_gradient_rgb565;
    uint16_t  panel_main_rgb565;
    uint16_t  header_gradient_rgb565;
    uint16_t  header_main_rgb565;

    lv_style_copy(&cell_monitor_header_style, &lv_style_plain_color);
    header_main_rgb565                             = (uint16_t)cell_monitor_palette_rgb565[0];
    cell_monitor_header_style.body.main_color.full = header_main_rgb565;
    header_gradient_rgb565                         = (uint16_t)cell_monitor_palette_rgb565[1];
    cell_monitor_header_style.body.grad_color.full = header_gradient_rgb565;
    lv_style_copy(&cell_monitor_panel_style, &lv_style_plain_color);
    panel_main_rgb565                             = (uint16_t)cell_monitor_palette_rgb565[2];
    cell_monitor_panel_style.body.main_color.full = panel_main_rgb565;
    panel_gradient_rgb565                         = (uint16_t)cell_monitor_palette_rgb565[3];
    cell_monitor_panel_style.body.grad_color.full = panel_gradient_rgb565;
    lv_style_copy(&cell_monitor_caption_style, &lv_style_plain);
    cell_monitor_caption_style.text.font       = B6NEO_MENU_FONT;
    label_rgb565                               = (uint16_t)cell_monitor_palette_rgb565[4];
    cell_monitor_caption_style.text.color.full = label_rgb565;
    header                                     = lv_obj_create(screen, 0);
    lv_obj_set_style(header, &cell_monitor_header_style);
    lv_obj_set_size(header, 160, 27);
    lv_obj_align(header, screen, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    panel = lv_obj_create(screen, 0);
    lv_obj_set_style(panel, &cell_monitor_header_style);
    lv_obj_set_size(panel, 160, 99);
    lv_obj_align(panel, screen, LV_ALIGN_IN_BOTTOM_MID, 0, 0);
    label                           = lv_label_create(header, 0);
    cell_monitor_header.title_label = label;
    lv_obj_set_style(cell_monitor_header.title_label, &cell_monitor_caption_style);

    if (cell_monitor_cycle_layout == 0)
    {
        /* The initial refresh fills the measurement or input-supply header. */
        lv_label_set_text(cell_monitor_header.title_label, "");
        lv_obj_align(cell_monitor_header.title_label, header, LV_ALIGN_IN_LEFT_MID, 10, 0);
        label                           = lv_label_create(header, cell_monitor_header.title_label);
        cell_monitor_header.units_label = label;
        cell_monitor_header.panel       = header;
        update_cellmonitor_screen(panel, cell_monitor_header.title_label);
    }
    else
    {
        lv_label_set_text(cell_monitor_header.title_label, "");
        lv_obj_align(cell_monitor_header.title_label, header, LV_ALIGN_IN_LEFT_MID, 10, 0);
        label                           = lv_label_create(header, cell_monitor_header.title_label);
        cell_monitor_header.units_label = label;
        if (cell_monitor_page == CELL_MONITOR_VALUES_PRIMARY)
        {
            lv_label_set_text(cell_monitor_header.units_label, "mAh");
        }
        else
        {
            lv_label_set_text(cell_monitor_header.units_label, "HH:MM");
        }
        lv_obj_align(cell_monitor_header.units_label, header, LV_ALIGN_IN_RIGHT_MID, -22, 0);
        cell_monitor_header.panel = header;
        build_cell_monitor_cycle_columns(panel,
                                         cell_monitor_charge_cycle_labels,
                                         cell_monitor_discharge_cycle_labels,
                                         cell_monitor_header.title_label);
    }
    build_cell_monitor_input_supply_labels(panel);
    if (input_transition_state == INPUT_TRANSITION_ENTERING_BALANCE_MONITOR)
    {
        cell_monitor_cycle_layout = 0;
        cell_monitor_page         = CELL_MONITOR_VALUES_PRIMARY;
        input_transition_state    = INPUT_TRANSITION_BALANCE_MONITOR_ACTIVE;
    }
    else if ((is_nickel_chemistry_selected() && !is_nickel_cycle_task_selected()) ||
             STOCK_PRIMARY_SETTINGS.fields.task.chemistry == BATTERY_CHEMISTRY_LEAD_ACID)
    {
        cell_monitor_page = CELL_MONITOR_INPUT_SUPPLY;
        for (cycle_row = 0; cycle_row < 5; cycle_row = cycle_row + 1 & 0xff)
        {
            lv_label_set_text(cell_monitor_charge_cycle_labels[cycle_row], "");
            lv_label_set_text(cell_monitor_discharge_cycle_labels[cycle_row], "");
        }
        lv_label_set_text(cell_monitor_header.units_label, " ");
        if (usb_pd_source_active == 0)
        {
            lv_label_set_text_fmt(cell_monitor_header.title_label,
                                  "DC %s",
                                  input_source_caption[STOCK_SECONDARY_SETTINGS.fields.language_index]);
            lv_label_set_text_fmt(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY],
                                  "%s",
                                  dc_power_voltage_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
            lv_label_set_text_fmt(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_SECONDARY],
                                  "%s",
                                  input_cutoff_caption[STOCK_SECONDARY_SETTINGS.fields.language_index]);
            lv_label_set_text(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_CURRENT], " ");
            lv_label_set_text_fmt(cell_monitor_input_values[CELL_MONITOR_SUPPLY_PRIMARY],
                                  "%0.2fV",
                                  (double)charger_input_state.input_voltage_mv / 1000.0);
            lv_label_set_text_fmt(cell_monitor_input_values[CELL_MONITOR_SUPPLY_SECONDARY],
                                  "%0.2fV",
                                  (double)STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv / 1000.0);
            lv_label_set_text(cell_monitor_input_values[CELL_MONITOR_SUPPLY_CURRENT], " ");
        }
        else
        {
            if (STOCK_SECONDARY_SETTINGS.fields.language_index == UI_LANGUAGE_JAPANESE)
            {
                lv_label_set_text_fmt(cell_monitor_header.title_label, "USB-C PD:");
            }
            else
            {
                lv_label_set_text_fmt(cell_monitor_header.title_label,
                                      "USB-C PD %s",
                                      input_source_caption[STOCK_SECONDARY_SETTINGS.fields.language_index]);
            }
            refresh_usb_pd_contract_display();
        }
    }
    dc_power_mode = is_dc_power_mode();
    if (dc_power_mode != 0)
    {
        cell_monitor_page = CELL_MONITOR_INPUT_SUPPLY;
        if (cell_monitor_cycle_layout == 0)
        {
            refresh_cell_monitor_measurements_or_input_view();
        }
        else
        {
            refresh_cell_monitor_cycle_or_input_view();
        }
    }
    cell_monitor_update_task =
        lv_task_create(cell_monitor_refresh_task, TELEMETRY_REFRESH_PERIOD_MS, LV_TASK_PRIO_MID, NULL);
    if (cell_monitor_cycle_layout == 0)
    {
        refresh_cell_monitor_measurements_or_input_view();
    }
    else
    {
        refresh_cell_monitor_cycle_or_input_view();
    }
    return;
}

/* 0x0800D14C - Set the active chemistry-by-task name table for the current UI language. */
static void build_charge_setting_screen(lv_obj_t* screen)

{
    lv_style_t* source_style_address;
    lv_obj_t*   panel;
    lv_obj_t*   menu_panel;
    lv_obj_t*   label;
    unsigned    row_index;
    uint16_t    panel_gradient_rgb565;
    uint16_t    panel_main_rgb565;
    uint16_t    header_gradient_rgb565;
    uint16_t    header_main_rgb565;
    uint16_t    row_highlight_rgb565;
    uint16_t    condition_rgb565;
    uint16_t    value_rgb565;
    uint16_t    title_rgb565;

    lv_style_copy(&charge_setting_text_style, &lv_style_plain_color);
    charge_setting_text_style.text.font       = B6NEO_MENU_FONT;
    source_style_address                      = &charge_setting_text_style;
    title_rgb565                              = (uint16_t)charge_setting_palette_rgb565[0];
    charge_setting_text_style.text.color.full = title_rgb565;
    lv_style_copy(&charge_setting_cell_count_style, source_style_address);
    value_rgb565                                    = (uint16_t)charge_setting_palette_rgb565[1];
    charge_setting_cell_count_style.text.color.full = value_rgb565;
    lv_style_copy(&condition_value_label_style, &charge_setting_text_style);
    condition_rgb565                            = (uint16_t)charge_setting_palette_rgb565[2];
    condition_value_label_style.text.color.full = condition_rgb565;
    lv_style_copy(&charge_setting_highlight_styles[CHARGE_SETTING_ROW_BATTERY_TYPE], &charge_setting_text_style);
    row_highlight_rgb565 = (uint16_t)charge_setting_palette_rgb565[3];
    charge_setting_highlight_styles[CHARGE_SETTING_ROW_BATTERY_TYPE].body.main_color.full = row_highlight_rgb565;
    charge_setting_highlight_styles[CHARGE_SETTING_ROW_BATTERY_TYPE].body.grad_color =
        charge_setting_highlight_styles[CHARGE_SETTING_ROW_BATTERY_TYPE].body.main_color;
    charge_setting_highlight_styles[CHARGE_SETTING_ROW_BATTERY_TYPE].body.opa = LV_OPA_TRANSP;
    for (row_index = CHARGE_SETTING_ROW_CELL_COUNT; row_index < CHARGE_SETTING_ROW_BACK; ++row_index)
    {
        lv_style_copy(&charge_setting_highlight_styles[row_index],
                      &charge_setting_highlight_styles[CHARGE_SETTING_ROW_BATTERY_TYPE]);
    }
    lv_style_copy(&charge_setting_header_style, &lv_style_plain_color);
    header_main_rgb565                               = (uint16_t)charge_setting_palette_rgb565[4];
    charge_setting_header_style.body.main_color.full = header_main_rgb565;
    source_style_address                             = &charge_setting_header_style;
    header_gradient_rgb565                           = (uint16_t)charge_setting_palette_rgb565[5];
    charge_setting_header_style.body.grad_color.full = header_gradient_rgb565;
    source_style_address->text.font                  = B6NEO_MENU_FONT;
    lv_style_copy(&charge_setting_panel_style, source_style_address);
    panel_main_rgb565                               = (uint16_t)charge_setting_palette_rgb565[6];
    charge_setting_panel_style.body.main_color.full = panel_main_rgb565;
    panel_gradient_rgb565                           = (uint16_t)charge_setting_palette_rgb565[7];
    charge_setting_panel_style.body.grad_color.full = panel_gradient_rgb565;
    initialize_menu_roller_styles(B6NEO_MENU_FONT);
    panel = lv_obj_create(screen, 0);
    lv_obj_set_style(panel, &charge_setting_header_style);
    lv_obj_set_size(panel, 160, 26);
    lv_obj_align(panel, screen, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    menu_panel = lv_obj_create(screen, 0);
    lv_obj_set_style(menu_panel, &charge_setting_panel_style);
    lv_obj_set_size(menu_panel, 160, 100);
    lv_obj_align(menu_panel, screen, LV_ALIGN_IN_BOTTOM_MID, 0, 0);
    label = lv_label_create(panel, 0);
    lv_obj_set_style(label, &charge_setting_text_style);
    lv_label_set_text(label, charge_setting_title[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    lv_obj_align(label, panel, LV_ALIGN_IN_LEFT_MID, 5, 0);
    build_charge_setting_menu(menu_panel);
    refresh_charge_setting_row_opacity();
    if (charge_setting_widgets.editor_id != CHARGE_SETTING_EDITOR_NONE &&
        charge_setting_widgets.editor_id < CHARGE_SETTING_EDITOR_START_FAULT)
    {
        lv_list_set_btn_selected(charge_setting_widgets.list,
                                 charge_setting_rows[charge_setting_widgets.editor_id - 1]);
        charge_setting_widgets.editor_id = CHARGE_SETTING_EDITOR_NONE;
    }
    return;
}

/* 0x0800D94C - Build the localized message box used when Start rejects a battery task. Manual p. 29 lists examples. */
lv_obj_t* build_charge_start_fault_dialog(lv_obj_t* parent)

{
    lv_obj_t*            message_box;
    charger_fault_code_t fault_code = CHARGER_FAULT_NONE;

    init_fault_dialog_style(&charge_start_fault_box_style);
    message_box = lv_mbox_create(parent, 0);
    lv_mbox_set_recolor(message_box, true);
    if (charger_input_state.fault_code == 0)
    {
        if (charger_control_state.fault_code != 0)
        {
            fault_code = (unsigned)charger_control_state.fault_code;
        }
    }
    else
    {
        fault_code = (unsigned)charger_input_state.fault_code;
    }
    if (fault_code != CHARGER_FAULT_NONE)
    {
        lv_mbox_set_text(message_box, get_charger_fault_message(fault_code));
    }
    lv_obj_set_width(message_box, 150);
    lv_obj_set_height(message_box, 100);
    lv_obj_align(message_box, parent, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_event_cb(message_box, charge_start_fault_event_cb);
    lv_mbox_set_style(message_box, LV_MBOX_STYLE_BG, &charge_start_fault_box_style);
    return message_box;
}

/* Build the idle/charging dashboard with battery header, volts, amps, watts, mAh, Wh and time.
 * The same screen
 * switches to the DC Power readout and Set row. Manual pp. 13 and 23-24. */
static void build_main_charger_screen(lv_obj_t* screen)

{
    lv_obj_t*   header;
    lv_obj_t*   dashboard_widget;
    lv_obj_t*   label;
    lv_style_t* badge_style_address;
    uint16_t    badge_text_rgb565;
    uint16_t    badge_border_rgb565;
    uint16_t    badge_background_rgb565;
    uint16_t    numeric_readout_rgb565;
    uint16_t    title_rgb565;
    uint16_t    unit_label_rgb565;
    uint16_t    panel_gradient_rgb565;
    uint16_t    panel_main_rgb565;

    lv_style_copy(&dashboard_title_style, &lv_style_plain_color);
    panel_main_rgb565                          = (uint16_t)dashboard_palette_rgb565[0];
    dashboard_title_style.body.main_color.full = panel_main_rgb565;
    panel_gradient_rgb565                      = (uint16_t)dashboard_palette_rgb565[1];
    dashboard_title_style.body.grad_color.full = panel_gradient_rgb565;
    lv_style_copy(&dashboard_measurement_style, &lv_style_plain_color);
    dashboard_measurement_style.text.font       = B6NEO_LARGE_FONT;
    unit_label_rgb565                           = (uint16_t)dashboard_palette_rgb565[2];
    dashboard_measurement_style.text.color.full = unit_label_rgb565;
    lv_style_copy(&dashboard_units_style, &lv_style_plain);
    dashboard_units_style.text.font       = B6NEO_MENU_FONT;
    title_rgb565                          = (uint16_t)dashboard_palette_rgb565[3];
    dashboard_units_style.text.color.full = title_rgb565;
    lv_style_copy(&dashboard_compact_title_style, &dashboard_units_style);
    dashboard_compact_title_style.text.font = B6NEO_SMALL_FONT;
    lv_style_copy(&dashboard_status_style, &dashboard_measurement_style);
    dashboard_status_style.text.font       = B6NEO_DISPLAY_FONT;
    numeric_readout_rgb565                 = (uint16_t)dashboard_palette_rgb565[4];
    dashboard_status_style.text.color.full = numeric_readout_rgb565;
    header                                 = lv_obj_create(screen, 0);
    lv_obj_set_style(header, &dashboard_title_style);
    lv_obj_set_size(header, 160, 27);
    lv_obj_align(header, screen, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    lv_style_copy(&dc_power_regulation_badge_style, &lv_style_plain_color);
    badge_style_address                                    = &dc_power_regulation_badge_style;
    badge_background_rgb565                                = (uint16_t)dashboard_palette_rgb565[5];
    dc_power_regulation_badge_style.body.main_color.full   = badge_background_rgb565;
    badge_style_address->body.grad_color.full              = badge_style_address->body.main_color.full;
    badge_style_address->body.opa                          = LV_OPA_COVER;
    badge_style_address->body.radius                       = 4;
    badge_style_address->body.padding.top                  = 3;
    badge_style_address->body.padding.bottom               = 3;
    badge_style_address                                    = &dc_power_regulation_badge_style;
    badge_border_rgb565                                    = (uint16_t)dashboard_palette_rgb565[6];
    dc_power_regulation_badge_style.body.border.color.full = badge_border_rgb565;
    badge_style_address->body.border.part                  = LV_BORDER_FULL;
    badge_style_address->body.border.width                 = 2;
    badge_style_address->body.border.opa                   = LV_OPA_COVER;
    badge_style_address                                    = &dc_power_regulation_badge_style;
    badge_text_rgb565                                      = (uint16_t)dashboard_palette_rgb565[7];
    dc_power_regulation_badge_style.text.color.full        = badge_text_rgb565;
    badge_style_address->text.font                         = B6NEO_MENU_FONT;
    dashboard_widget                                       = lv_label_create(header, 0);
    dc_power_regulation_badge                              = dashboard_widget;
    lv_label_set_long_mode(dc_power_regulation_badge, LV_LABEL_LONG_BREAK);
    lv_obj_set_size(dc_power_regulation_badge, 30, 18);
    badge_style_address = &dc_power_regulation_badge_style;
    if (dc_power_regulation_mode == DC_POWER_CONSTANT_CURRENT)
    {
        dc_power_regulation_badge_style.body.main_color.full = (short)dashboard_palette_rgb565[8];
        badge_style_address->body.grad_color.full            = badge_style_address->body.main_color.full;
        lv_obj_refresh_style(dc_power_regulation_badge);
        lv_label_set_text(dc_power_regulation_badge, "CC");
    }
    else
    {
        dc_power_regulation_badge_style.body.main_color.full = (short)dashboard_palette_rgb565[9];
        badge_style_address->body.grad_color.full            = badge_style_address->body.main_color.full;
        lv_obj_refresh_style(dc_power_regulation_badge);
        lv_label_set_text(dc_power_regulation_badge, "CV");
    }
    lv_obj_set_style(dc_power_regulation_badge, &dc_power_regulation_badge_style);
    lv_obj_align(dc_power_regulation_badge, header, LV_ALIGN_IN_RIGHT_MID, -5, 0);
    lv_label_set_body_draw(dc_power_regulation_badge, 1);
    lv_label_set_align(dc_power_regulation_badge, LV_LABEL_ALIGN_CENTER);
    lv_obj_set_hidden(dc_power_regulation_badge, 1);
    dashboard_widget = lv_obj_create(screen, 0);
    lv_obj_set_style(dashboard_widget, &dashboard_title_style);
    lv_obj_set_size(dashboard_widget, 160, 99);
    lv_obj_align(dashboard_widget, screen, LV_ALIGN_IN_BOTTOM_MID, 0, 0);
    build_main_battery_icon(dashboard_widget, dashboard_palette_rgb565[10]);
    label                 = lv_label_create(header, 0);
    dashboard_title_label = label;
    lv_obj_set_style(dashboard_title_label, &dashboard_units_style);

    lv_label_set_text_fmt(dashboard_title_label,
                          "%s/%dS/%s",
                          battery_type_names[STOCK_PRIMARY_SETTINGS.fields.task.chemistry],
                          STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells,
                          get_task_mode_label(STOCK_SECONDARY_SETTINGS.fields.language_index,
                                              STOCK_PRIMARY_SETTINGS.fields.task.chemistry,
                                              STOCK_PRIMARY_SETTINGS.fields.task.task_mode));
    fit_dashboard_title(false);
    dashboard.voltage_current_panel = battery_gauge.panel;
    update_charging_screen(dashboard_widget);
    if (get_dashboard_output_direction() == CHARGER_OUTPUT_DISCHARGE)
    {
        set_dashboard_battery_gauge_colors(dashboard_palette_rgb565[0xb]);
    }
    refresh_main_charger_readouts();
    lv_task_t* dashboard_refresh_task = lv_task_create(main_charger_screen_refresh_task, 250, LV_TASK_PRIO_MID, NULL);
    dashboard_refresh_timer           = dashboard_refresh_task;
    if (is_dc_power_mode())
    {
        dashboard_dc_view_latched = 1;
        lv_label_set_text(dashboard_title_label,
                          dashboard_dc_power_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
        fit_dashboard_title(true);
        set_dashboard_battery_widgets_hidden(true);
        lv_obj_set_hidden(dc_power_regulation_badge, 0);
    }
    dashboard_content_panel = dashboard_widget;
    return;
}

static void build_calibrate_screen(lv_obj_t* screen)
{
    const uint16_t panel_color_rgb565 = 0x1187;
    /* These templates and font descriptors still use the stock theme assets. */

    lv_style_copy(&calibration_display.panel_style, &lv_style_plain_color);
    calibration_display.panel_style.body.main_color.full = panel_color_rgb565;
    calibration_display.panel_style.body.grad_color.full = panel_color_rgb565;
    lv_style_copy(&calibration_display.title_style, &lv_style_plain_color);
    calibration_display.title_style.text.font  = B6NEO_MENU_FONT;
    calibration_display.title_style.text.color = LV_COLOR_WHITE;
    lv_style_copy(&calibration_display.measurements_style, &lv_style_plain);
    calibration_display.measurements_style.text.font  = B6NEO_SMALL_FONT;
    calibration_display.measurements_style.text.color = LV_COLOR_WHITE;
    lv_style_copy(&calibration_display.step_style, &calibration_display.title_style);

    lv_obj_t* header = lv_obj_create(screen, NULL);
    lv_obj_set_style(header, &calibration_display.panel_style);
    lv_obj_set_size(header, 160, 20);
    lv_obj_align(header, screen, LV_ALIGN_IN_TOP_LEFT, 0, 0);

    lv_obj_t* panel = lv_obj_create(screen, NULL);
    lv_obj_set_style(panel, &calibration_display.panel_style);
    lv_obj_set_size(panel, 160, 106);
    lv_obj_align(panel, header, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 2);

    lv_obj_t* heading = lv_label_create(header, NULL);
    lv_obj_set_style(heading, &calibration_display.title_style);
    lv_label_set_text(heading, "Calibrate:");
    lv_obj_align(heading, header, LV_ALIGN_IN_TOP_LEFT, 4, 4);
    calibration_display.title = lv_label_create(header, NULL);
    lv_obj_set_style(calibration_display.title, &calibration_display.step_style);
    lv_label_set_text_fmt(calibration_display.title, "S%d E%d", calibration_workflow.step, calibration_workflow.status);
    lv_obj_align(calibration_display.title, heading, LV_ALIGN_OUT_RIGHT_MID, 25, 0);
    update_calibdiag_screen(panel);
    build_calibrate_status_label(panel);
    calibration_display.refresh_task = lv_task_create(calibration_display_refresh_task, 50, LV_TASK_PRIO_MID, NULL);
}

/* 0x0801064C - Create the second confirmation using a recolored YES/NO button matrix. */
void build_yes_no_confirmation_mbox(lv_obj_t*            parent,
                                    confirmation_mbox_t* confirmation,
                                    const char*          question_text,
                                    lv_event_cb_t        event_callback)
{
    static const char* button_labels[] = {
        "#00ff00 YES#",
        "#ff0000 NO#",
        "",
    };
    lv_style_t* styles     = confirmation->styles;
    lv_style_t* background = &styles[LV_MBOX_STYLE_BG];
    lv_style_copy(background, &lv_style_plain_color);
    background->body.main_color        = LV_COLOR_WHITE;
    background->body.grad_color        = background->body.main_color;
    background->body.radius            = 10;
    background->body.border.width      = 0;
    background->body.border.color.full = 0x94B2;
    background->body.shadow.color      = background->body.border.color;
    background->body.shadow.width      = 6;
    background->body.padding.top       = 5;
    background->body.padding.bottom    = 5;
    background->body.padding.inner     = 10;
    background->text.color             = LV_COLOR_BLUE;
    background->text.font              = B6NEO_MENU_FONT;

    lv_style_t* button_background = &styles[LV_MBOX_STYLE_BTN_BG];
    lv_style_copy(button_background, &lv_style_transp_tight);
    button_background->body.padding.inner = 20;
    button_background->body.radius        = LV_RADIUS_CIRCLE;
    lv_style_t* released                  = &styles[LV_MBOX_STYLE_BTN_REL];
    lv_style_copy(released, &lv_style_transp);
    released->body.border.part  = LV_BORDER_FULL;
    released->body.border.width = 2;
    released->body.border.color = background->body.border.color;

    lv_style_t* pressed = &styles[LV_MBOX_STYLE_BTN_PR];
    lv_style_copy(pressed, released);
    pressed->body.opa             = LV_OPA_COVER;
    pressed->body.border.part     = LV_BORDER_FULL;
    pressed->body.main_color.full = 0x9492;
    pressed->body.grad_color      = pressed->body.main_color;
    pressed->text.font            = B6NEO_MENU_FONT;

    lv_obj_t* message_box     = lv_mbox_create(parent, NULL);
    confirmation->message_box = message_box;
    lv_mbox_set_text(message_box, question_text);
    lv_mbox_add_btns(message_box, button_labels);
    lv_mbox_set_recolor(message_box, true);
    lv_obj_set_width(message_box, 150);
    lv_obj_align(message_box, parent, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_event_cb(message_box, event_callback);
    lv_mbox_set_style(message_box, LV_MBOX_STYLE_BG, background);
    lv_mbox_set_style(message_box, LV_MBOX_STYLE_BTN_BG, button_background);
    lv_mbox_set_style(message_box, LV_MBOX_STYLE_BTN_REL, released);
    lv_mbox_set_style(message_box, LV_MBOX_STYLE_BTN_PR, pressed);
    lv_obj_t* button_matrix = lv_mbox_get_btnm(message_box);
    lv_obj_set_size(button_matrix, 100, 25);
    lv_btnm_set_pressed(button_matrix, 1);
}

/* 0x080115A0 - Create YES at prompt state +0x78 and NO at +0x7C. The initial button state highlights NO. */
static void build_yes_no_prompt_buttons(lv_obj_t* parent, yes_no_prompt_t* prompt)
{
    lv_style_copy(&prompt->released, &lv_style_plain_color);
    prompt->released.body.main_color    = LV_COLOR_WHITE;
    prompt->released.body.grad_color    = LV_COLOR_WHITE;
    prompt->released.body.opa           = LV_OPA_COVER;
    prompt->released.body.radius        = 5;
    prompt->released.body.shadow.color  = LV_COLOR_WHITE;
    prompt->released.body.shadow.type   = LV_SHADOW_FULL;
    prompt->released.body.shadow.width  = 3;
    prompt->released.text.color         = LV_COLOR_BLACK;
    prompt->released.text.font          = B6NEO_MENU_FONT;
    prompt->released.body.padding.left  = 5;
    prompt->released.body.padding.right = 5;

    lv_style_copy(&prompt->selected, &lv_style_plain_color);
    prompt->selected.body.opa               = LV_OPA_TRANSP;
    prompt->selected.body.radius            = 5;
    prompt->selected.body.border.color.full = 0xCE59;
    prompt->selected.body.border.part       = LV_BORDER_FULL;
    prompt->selected.body.border.width      = 2;
    prompt->selected.body.border.opa        = LV_OPA_COVER;
    prompt->selected.text.color             = LV_COLOR_WHITE;
    prompt->selected.text.font              = B6NEO_MENU_FONT;
    prompt->selected.body.padding.left      = 5;
    prompt->selected.body.padding.right     = 5;

    lv_obj_t* yes      = lv_btn_create(parent, NULL);
    prompt->yes_button = yes;
    lv_obj_set_size(yes, 50, 25);
    lv_obj_align(yes, parent, LV_ALIGN_CENTER, -35, 10);
    lv_btn_set_toggle(yes, true);
    lv_btn_set_state(yes, LV_BTN_STATE_TGL_REL);
    lv_btn_set_style(yes, LV_BTN_STYLE_TGL_REL, &prompt->selected);
    lv_btn_set_style(yes, LV_BTN_STYLE_TGL_PR, &prompt->selected);
    lv_btn_set_style(yes, LV_BTN_STYLE_REL, &prompt->released);
    lv_btn_set_style(yes, LV_BTN_STYLE_PR, &prompt->released);
    lv_label_set_text(lv_label_create(yes, NULL), "YES");

    lv_obj_t* no      = lv_btn_create(parent, yes);
    prompt->no_button = no;
    lv_obj_align(no, parent, LV_ALIGN_CENTER, 35, 10);
    lv_btn_set_state(no, LV_BTN_STATE_PR);
    lv_label_set_text(lv_label_create(no, NULL), "NO");
}

/* 0x080117D4 - Build the localized DC Power warning and OK button. The Start row creates it before output startup. */
lv_obj_t* build_dc_power_battery_warning_dialog(lv_obj_t* parent)

{
    lv_style_t* active_style;
    lv_obj_t*   warning_panel;
    lv_obj_t*   title_label;
    lv_obj_t*   warning_body_label;
    lv_obj_t*   ok_button;
    lv_obj_t*   ok_text_label;
    uint16_t    ok_text_rgb565;
    uint16_t    button_rgb565;
    uint16_t    body_rgb565;
    uint16_t    title_rgb565;
    uint16_t    border_rgb565;
    uint16_t    background_rgb565;

    lv_style_copy(&cutoff_warning_styles.panel, &lv_style_plain_color);
    active_style                                       = &cutoff_warning_styles.panel;
    background_rgb565                                  = (uint16_t)dc_warning_palette_rgb565[0];
    cutoff_warning_styles.panel.body.main_color.full   = background_rgb565;
    active_style->body.grad_color.full                 = active_style->body.main_color.full;
    active_style->body.radius                          = 0;
    active_style->body.border.width                    = 2;
    active_style                                       = &cutoff_warning_styles.panel;
    border_rgb565                                      = (uint16_t)dc_warning_palette_rgb565[1];
    cutoff_warning_styles.panel.body.border.color.full = border_rgb565;
    active_style->body.shadow.color.full               = active_style->body.border.color.full;
    active_style->body.shadow.width                    = 6;
    active_style->body.padding.top                     = 10;
    active_style->body.padding.bottom                  = 15;
    active_style->body.padding.inner                   = 10;
    lv_style_copy(&cutoff_warning_styles.title, &lv_style_transp);
    cutoff_warning_styles.title.text.font       = B6NEO_MENU_FONT;
    title_rgb565                                = (uint16_t)dc_warning_palette_rgb565[2];
    cutoff_warning_styles.title.text.color.full = title_rgb565;
    lv_style_copy(&cutoff_warning_styles.body, &lv_style_transp);
    cutoff_warning_styles.body.text.font       = B6NEO_MENU_FONT;
    body_rgb565                                = (uint16_t)dc_warning_palette_rgb565[3];
    cutoff_warning_styles.body.text.color.full = body_rgb565;
    warning_panel                              = lv_obj_create(parent, 0);
    lv_obj_set_size(warning_panel, 154, 100);
    lv_obj_set_style(warning_panel, &cutoff_warning_styles.panel);
    lv_obj_align(warning_panel, parent, LV_ALIGN_CENTER, 0, 0);
    title_label = lv_label_create(warning_panel, 0);
    lv_label_set_text_fmt(title_label, "%s", dc_warning_title[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    lv_obj_set_style(title_label, &cutoff_warning_styles.title);
    lv_obj_align(title_label, warning_panel, LV_ALIGN_IN_TOP_MID, 0, 4);
    warning_body_label = lv_label_create(warning_panel, 0);
    lv_label_set_long_mode(warning_body_label, LV_LABEL_LONG_BREAK);
    lv_obj_set_size(warning_body_label, 146, 0);
    lv_label_set_align(warning_body_label, LV_LABEL_ALIGN_LEFT);
    lv_obj_set_style(warning_body_label, &cutoff_warning_styles.body);
    /* English body: "DO NOT use DC mode to charge the battery!" */
    lv_label_set_text_fmt(warning_body_label, dc_warning_message[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    lv_obj_align(warning_body_label, warning_panel, LV_ALIGN_IN_TOP_LEFT, 4, 22);
    lv_style_copy(&cutoff_warning_styles.ok_button, &lv_style_plain_color);
    active_style                                         = &cutoff_warning_styles.ok_button;
    button_rgb565                                        = (uint16_t)dc_warning_palette_rgb565[4];
    cutoff_warning_styles.ok_button.body.main_color.full = button_rgb565;
    active_style->body.grad_color.full                   = active_style->body.main_color.full;
    active_style->body.radius                            = 2;
    lv_style_copy(&cutoff_warning_styles.ok_label, &lv_style_plain_color);
    cutoff_warning_styles.ok_label.text.font       = B6NEO_MENU_FONT;
    ok_text_rgb565                                 = (uint16_t)dc_warning_palette_rgb565[5];
    cutoff_warning_styles.ok_label.text.color.full = ok_text_rgb565;
    ok_button                                      = lv_btn_create(warning_panel, 0);
    lv_obj_set_size(ok_button, 60, 16);
    lv_obj_set_style(ok_button, &cutoff_warning_styles.ok_button);
    ok_text_label = lv_label_create(ok_button, 0);
    lv_label_set_text(ok_text_label, "OK");
    lv_obj_set_style(ok_text_label, &cutoff_warning_styles.ok_label);
    lv_obj_align(ok_button, warning_panel, LV_ALIGN_IN_BOTTOM_MID, 0, -4);
    return warning_panel;
}

/* 0x08011B5C - Build the Voltage, Current, Start and Back rows. */
static void build_dc_power_menu(lv_obj_t* menu_panel)

{
    lv_obj_t* menu_widget;
    unsigned  row_index;

    init_shared_menu_list_styles(B6NEO_MENU_FONT);
    menu_widget           = lv_list_create(menu_panel, 0);
    dc_power_widgets.list = menu_widget;
    lv_obj_set_size(dc_power_widgets.list, 160, 100);
    lv_obj_align(dc_power_widgets.list, menu_panel, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    lv_list_set_style(dc_power_widgets.list, LV_LIST_STYLE_BTN_REL, &shared_menu_list_styles.released_row);
    lv_list_set_style(dc_power_widgets.list, LV_LIST_STYLE_BTN_PR, &shared_menu_list_styles.pressed_row);
    lv_list_set_style(dc_power_widgets.list, LV_LIST_STYLE_BG, &shared_menu_list_styles.background);
    lv_list_set_style(dc_power_widgets.list, LV_LIST_STYLE_SCRL, &shared_menu_list_styles.scrollable);
    menu_widget = lv_list_add_btn(dc_power_widgets.list,
                                  0,
                                  dc_power_voltage_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    dc_power_rows[DC_POWER_ROW_VOLTAGE] = menu_widget;
    menu_widget =
        lv_list_add_btn(dc_power_widgets.list, 0, current_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    dc_power_rows[DC_POWER_ROW_CURRENT] = menu_widget;
    menu_widget = lv_list_add_btn(dc_power_widgets.list,
                                  LV_SYMBOL_PLAY,
                                  start_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    dc_power_rows[DC_POWER_ROW_START] = menu_widget;
    menu_widget                      = lv_list_add_btn(dc_power_widgets.list,
                                                       LV_SYMBOL_LEFT,
                                                       back_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    dc_power_rows[DC_POWER_ROW_BACK] = menu_widget;
    menu_widget                      = lv_label_create(menu_panel, 0);
    dc_power_widgets.voltage_label   = menu_widget;
    lv_obj_set_style(dc_power_widgets.voltage_label, &dc_power_value_style);
    if (STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w != (unsigned)dc_power_widgets.last_input_limit_w)
    {
        dc_power_widgets.last_input_limit_w = (uint8_t)STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w;
        STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv = 12000;
        STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma = 5000;
    }
    if (27000 < STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv)
    {
        STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv = 12000;
    }
    clamp_dc_power_settings_to_input_budget();
    lv_label_set_text_fmt(dc_power_widgets.voltage_label,
                          "%d.%dV",
                          STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv / 1000,
                          ((unsigned)STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv % 1000) / 100);
    lv_obj_align(dc_power_widgets.voltage_label, dc_power_rows[DC_POWER_ROW_VOLTAGE], LV_ALIGN_IN_RIGHT_MID, -5, 0);
    lv_obj_set_auto_realign(dc_power_widgets.voltage_label, 1);
    menu_widget                    = lv_label_create(menu_panel, dc_power_widgets.voltage_label);
    dc_power_widgets.current_label = menu_widget;
    if (10000 < STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma)
    {
        STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma = 5000;
    }
    lv_label_set_text_fmt(dc_power_widgets.current_label,
                          "%d.%dA",
                          STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma / 1000,
                          ((unsigned)STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma % 1000) / 100);
    lv_obj_align(dc_power_widgets.current_label, dc_power_rows[DC_POWER_ROW_CURRENT], LV_ALIGN_IN_RIGHT_MID, -5, 0);
    lv_obj_set_auto_realign(dc_power_widgets.current_label, 1);
    lv_list_set_btn_selected(dc_power_widgets.list, dc_power_rows[DC_POWER_ROW_VOLTAGE]);
    lv_page_set_anim_time(dc_power_widgets.list, 0);
    dc_power_widgets.key_target = dc_power_widgets.list;
    lv_obj_set_event_cb(dc_power_widgets.list, dc_power_menu_event_cb);
    for (row_index = 0; row_index < DC_POWER_ROW_COUNT; ++row_index)
    {
        lv_obj_set_event_cb(dc_power_rows[row_index], dc_power_menu_event_cb);
    }
    return;
}

/* 0x08013BBC - Build the startup safety warning over the main screen. */
static lv_obj_t* build_startup_warning_overlay(lv_obj_t* parent)

{
    lv_obj_t* overlay;
    lv_obj_t* notice_panel;
    lv_obj_t* warning_icon_label;
    lv_obj_t* warning_title_label;
    lv_obj_t* supervision_warning_label;
    lv_obj_t* lipo_notice_label;
    lv_obj_t* notice_divider;
    uint16_t  title_rgb565;
    uint16_t  icon_rgb565;
    uint16_t  panel_gradient_rgb565;
    uint16_t  panel_main_rgb565;
    uint16_t  frame_gradient_rgb565;
    uint16_t  frame_main_rgb565;

    overlay = lv_obj_create(parent, 0);
    lv_style_copy(&startup_warning_panel_style, &lv_style_plain_color);
    frame_main_rgb565                                = (uint16_t)startup_warning_palette_rgb565[0];
    startup_warning_panel_style.body.main_color.full = frame_main_rgb565;
    frame_gradient_rgb565                            = (uint16_t)startup_warning_palette_rgb565[1];
    startup_warning_panel_style.body.grad_color.full = frame_gradient_rgb565;
    lv_obj_set_size(overlay, 160, 128);
    lv_obj_set_style(overlay, &startup_warning_panel_style);
    lv_obj_align(overlay, parent, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    notice_panel = lv_obj_create(overlay, 0);
    lv_style_copy(&startup_warning_shadow_style, &startup_warning_panel_style);
    panel_main_rgb565                                 = (uint16_t)startup_warning_palette_rgb565[2];
    startup_warning_shadow_style.body.main_color.full = panel_main_rgb565;
    panel_gradient_rgb565                             = (uint16_t)startup_warning_palette_rgb565[3];
    startup_warning_shadow_style.body.grad_color.full = panel_gradient_rgb565;
    lv_obj_set_size(notice_panel, 160, 58);
    lv_obj_set_style(notice_panel, &startup_warning_shadow_style);
    lv_obj_align(notice_panel, overlay, LV_ALIGN_IN_TOP_LEFT, 0, 70);
    warning_icon_label        = lv_label_create(overlay, 0);
    warning_title_label       = lv_label_create(overlay, 0);
    supervision_warning_label = lv_label_create(overlay, 0);
    lipo_notice_label         = lv_label_create(notice_panel, 0);
    notice_divider            = lv_obj_create(notice_panel, 0);
    lv_style_copy(&startup_warning_icon_style, &lv_style_transp);
    startup_warning_icon_style.text.font       = B6NEO_DISPLAY_FONT;
    icon_rgb565                                = (uint16_t)startup_warning_palette_rgb565[4];
    startup_warning_icon_style.text.color.full = icon_rgb565;
    lv_label_set_align(warning_icon_label, LV_LABEL_ALIGN_LEFT);
    lv_obj_set_style(warning_icon_label, &startup_warning_icon_style);
    lv_label_set_text(warning_icon_label, LV_SYMBOL_WARNING);
    lv_obj_align(warning_icon_label, overlay, LV_ALIGN_IN_TOP_LEFT, 5, 15);
    lv_style_copy(&startup_warning_title_style, &lv_style_transp);
    startup_warning_title_style.text.font       = B6NEO_LARGE_FONT;
    title_rgb565                                = (uint16_t)startup_warning_palette_rgb565[5];
    startup_warning_title_style.text.color.full = title_rgb565;
    lv_obj_set_style(warning_title_label, &startup_warning_title_style);
    lv_label_set_text(warning_title_label, "WARNING!");
    lv_obj_align(warning_title_label, warning_icon_label, LV_ALIGN_OUT_RIGHT_TOP, 10, -15);
    lv_style_copy(&startup_warning_message_style, &lv_style_transp);
    startup_warning_message_style.text.font       = B6NEO_MENU_FONT;
    startup_warning_message_style.text.color.full = 0;
    startup_warning_message_style.text.line_space = -4;
    lv_label_set_long_mode(supervision_warning_label, LV_LABEL_LONG_EXPAND);
    lv_label_set_align(supervision_warning_label, LV_LABEL_ALIGN_LEFT);
    lv_obj_set_style(supervision_warning_label, &startup_warning_message_style);
    lv_label_set_text(supervision_warning_label, "NEVER USE THE \nCHARGER\nUNSUPERVISED!");
    lv_obj_align(supervision_warning_label, warning_title_label, LV_ALIGN_OUT_BOTTOM_LEFT, -5, -4);
    lv_style_copy(&startup_warning_border_style, &lv_style_plain);
    startup_warning_border_style.body.main_color.full = 0;
    startup_warning_border_style.body.grad_color.full = 0;
    lv_obj_set_size(notice_divider, 160, 2);
    lv_obj_set_style(notice_divider, &startup_warning_border_style);
    lv_obj_align(notice_divider, notice_panel, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    lv_style_copy(&startup_warning_hint_style, &lv_style_transp);
    startup_warning_hint_style.text.font         = B6NEO_SMALL_FONT;
    startup_warning_hint_style.text.color.full   = 0;
    startup_warning_hint_style.text.letter_space = 0;
    startup_warning_hint_style.text.line_space   = -3;
    lv_label_set_long_mode(lipo_notice_label, LV_LABEL_LONG_BREAK);
    lv_obj_set_size(lipo_notice_label, 150, 0);
    lv_label_set_align(lipo_notice_label, LV_LABEL_ALIGN_LEFT);
    lv_obj_set_style(lipo_notice_label, &startup_warning_hint_style);
    lv_label_set_text(lipo_notice_label,
                      "LiPo batteries pose a severe risk of fire explosion, if not properly handled. Before use, read "
                      "and follow instructions, and precautions.");
    lv_obj_align(lipo_notice_label, notice_divider, LV_ALIGN_OUT_BOTTOM_MID, 0, 0);
    return overlay;
}

/* 0x08019528 - Build the value next to "Battery Cell:" using "%dS(%d.%dV)".
 * Settings +3 holds the working series
 * cell count. With no balance connector,
 * load the remembered count from settings +4 + chemistry.
 * Lead-acid uses
 * 3S = 6.0 V, 6S = 12.0 V, 12S = 24.0 V nominal.
 * An unsupported PB count is replaced with 6S in the working
 * setting.
 * The factory per-chemistry defaults at 0x08040854 also store 6S for PB (+0x0a).
 * Other chemistries
 * multiply the series count by their nominal cell voltage.
 */
void build_battery_cell_value_label(lv_obj_t* menu_panel)

{
    lv_obj_t*           value_label;
    battery_chemistry_t chemistry;
    unsigned            nominal_pack_mv;

    chemistry = STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
    if (chemistry >= BATTERY_CHEMISTRY_COUNT)
    {
        chemistry = BATTERY_CHEMISTRY_LIPO;
    }
    value_label                             = lv_label_create(menu_panel, 0);
    charge_setting_widgets.cell_count_label = value_label;
    lv_obj_set_style(charge_setting_widgets.cell_count_label, &charge_setting_cell_count_style);
    if (charger_runtime_state.balance_connected == 0)
    {
        STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells =
            STOCK_PRIMARY_SETTINGS.fields.task.remembered_series_cells[chemistry];
    }
    if ((chemistry <= BATTERY_CHEMISTRY_LIHV) && (6 < STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells))
    {
        STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells = 4;
    }
    else if ((chemistry < BATTERY_CHEMISTRY_LEAD_ACID) &&
             (STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells > 16))
    {
        STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells = 4;
    }
    if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID)
    { /* PB, lead-acid */
        if (STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells == 3)
        {
            nominal_pack_mv = 6000;
        }
        else if (STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells == 6)
        {
            nominal_pack_mv = 12000;
        }
        else if (STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells == 12)
        {
            nominal_pack_mv = 24000;
        }
        else
        {
            STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells = 6;
            nominal_pack_mv                                         = 12000;
        }
    }
    else
    {
        nominal_pack_mv = (unsigned)(uint16_t)(nominal_cell_voltage_mv[chemistry] *
                                               (uint16_t)STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells);
    }
    lv_label_set_text_fmt(charge_setting_widgets.cell_count_label,
                          "%dS(%d.%dV)",
                          STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells,
                          nominal_pack_mv / 1000,
                          (nominal_pack_mv % 1000) / 100);
    lv_obj_align(charge_setting_widgets.cell_count_label,
                 charge_setting_rows[CHARGE_SETTING_ROW_CELL_COUNT],
                 LV_ALIGN_IN_RIGHT_MID,
                 -5,
                 0);
    lv_obj_set_auto_realign(charge_setting_widgets.cell_count_label, 1);
    return;
}

/* 0x08019648 - Attach the value label to the Condition row, then load and format its preset. Manual pp. 14, 18 and 21.
 */
void build_condition_value_label(lv_obj_t* menu_panel)

{
    lv_obj_t* condition_value_label;

    is_battery_discharge_task_selected();
    condition_value_label                  = lv_label_create(menu_panel, 0);
    charge_setting_widgets.condition_label = condition_value_label;
    lv_obj_set_style(charge_setting_widgets.condition_label, &charge_setting_cell_count_style);
    load_condition_preset_and_update_label(1);
    lv_obj_align(charge_setting_widgets.condition_label,
                 charge_setting_rows[CHARGE_SETTING_ROW_CONDITION],
                 LV_ALIGN_IN_RIGHT_MID,
                 -10,
                 0);
    lv_obj_set_auto_realign(charge_setting_widgets.condition_label, 1);
    return;
}

/* 0x080198D4 - Show the configured Charge Current for the selected chemistry.
 * Settings +0x1e is a per-chemistry
 * array in mA. A value above 10000 is reset to 5000.
 * Format whole amps and the tenths digit with "%d.%dA",
 * truncating finer precision. */
void build_charge_current_value_label(lv_obj_t* menu_panel, lv_obj_t* charge_current_row)

{
    lv_obj_t*           value_label;
    battery_chemistry_t chemistry;

    chemistry = STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
    if (chemistry >= BATTERY_CHEMISTRY_COUNT)
    {
        chemistry = BATTERY_CHEMISTRY_LIPO;
    }
    value_label = lv_label_create(menu_panel, charge_setting_widgets.battery_type_label);
    charge_setting_widgets.charge_current_label = value_label;
    if (10000 < STOCK_PRIMARY_SETTINGS.fields.charge_current_by_chemistry_ma[chemistry])
    {
        STOCK_PRIMARY_SETTINGS.fields.charge_current_by_chemistry_ma[chemistry] = 5000;
    }
    lv_label_set_text_fmt(
        charge_setting_widgets.charge_current_label,
        "%d.%dA",
        STOCK_PRIMARY_SETTINGS.fields.charge_current_by_chemistry_ma[chemistry] / 1000,
        ((unsigned)STOCK_PRIMARY_SETTINGS.fields.charge_current_by_chemistry_ma[chemistry] % 1000) / 100);
    lv_obj_align(charge_setting_widgets.charge_current_label, charge_current_row, LV_ALIGN_IN_RIGHT_MID, -10, 0);
    lv_obj_set_auto_realign(charge_setting_widgets.charge_current_label, 1);
    return;
}

/* 0x0801997C - Show the configured Discharge Current for the selected chemistry.
 * Settings +0x2c is a per-chemistry
 * array in mA. Values above 2000 are clamped to 2000.
 * Format whole amps and the tenths digit with "%d.%dA",
 * truncating finer precision. */
void build_discharge_current_value_label(lv_obj_t* menu_panel, lv_obj_t* discharge_current_row)

{
    lv_obj_t*           value_label;
    battery_chemistry_t chemistry;

    chemistry   = STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
    value_label = lv_label_create(menu_panel, charge_setting_widgets.battery_type_label);
    charge_setting_widgets.discharge_current_label = value_label;
    if (2000 < STOCK_PRIMARY_SETTINGS.fields.discharge_current_by_chemistry_ma[chemistry])
    {
        STOCK_PRIMARY_SETTINGS.fields.discharge_current_by_chemistry_ma[chemistry] = 2000;
    }
    lv_label_set_text_fmt(
        charge_setting_widgets.discharge_current_label,
        "%d.%dA",
        STOCK_PRIMARY_SETTINGS.fields.discharge_current_by_chemistry_ma[chemistry] / 1000,
        ((unsigned)STOCK_PRIMARY_SETTINGS.fields.discharge_current_by_chemistry_ma[chemistry] % 1000) / 100);
    lv_obj_align(charge_setting_widgets.discharge_current_label, discharge_current_row, LV_ALIGN_IN_RIGHT_MID, -10, 0);
    lv_obj_set_auto_realign(charge_setting_widgets.discharge_current_label, 1);
    return;
}

/* 0x08019A20 - Show the localized value alongside the "Task:" row in Charge Setting.
 * Settings +0x0b receives the
 * saved mode from +0x0c[chemistry]. The selected language
 * table has five pointer slots per chemistry. "%s" displays
 * the chosen string.
 * English lithium row: Balance CHG, Charge, Storage, Discharge, Parallel.
 * English NiMH/NiCd
 * row: Charge, Re-Peak, Cycle_C_D, Cycle_D_C, Discharge.
 * English lead-acid row: Normal, AGM Charge, Cold Charge,
 * Discharge, NULL. */
void build_task_mode_value_label(lv_obj_t* menu_panel)

{
    lv_obj_t*           value_label;
    battery_chemistry_t chemistry;

    chemistry = STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
    if (chemistry >= BATTERY_CHEMISTRY_COUNT)
    {
        chemistry = BATTERY_CHEMISTRY_LIPO;
    }
    value_label                            = lv_label_create(menu_panel, charge_setting_widgets.battery_type_label);
    charge_setting_widgets.task_mode_label = value_label;
    lv_obj_set_style(charge_setting_widgets.task_mode_label, &charge_setting_cell_count_style);
    STOCK_PRIMARY_SETTINGS.fields.task.task_mode = STOCK_PRIMARY_SETTINGS.fields.task.remembered_task_modes[chemistry];

    lv_label_set_text_fmt(charge_setting_widgets.task_mode_label,
                          "%s",
                          get_task_mode_label(STOCK_SECONDARY_SETTINGS.fields.language_index,
                                              STOCK_PRIMARY_SETTINGS.fields.task.chemistry,
                                              STOCK_PRIMARY_SETTINGS.fields.task.task_mode));
    lv_obj_align(charge_setting_widgets.task_mode_label,
                 charge_setting_rows[CHARGE_SETTING_ROW_TASK_MODE],
                 LV_ALIGN_IN_RIGHT_MID,
                 -10,
                 0);
    lv_obj_set_auto_realign(charge_setting_widgets.task_mode_label, 1);
    return;
}

/* 0x08019AB8 - Add the bottom-center "< Stop >" status label to the Calibrate diagnostics screen.
 *
 * refresh_calibration_measurements later updates this label as calibration progresses. */
static void build_calibrate_status_label(lv_obj_t* calibration_panel)

{

    lv_style_copy(&calibration_display.status_style, &calibration_display.title_style);
    calibration_display.status = lv_label_create(calibration_panel, 0);
    lv_obj_set_style(calibration_display.status, &calibration_display.status_style);
    lv_label_set_long_mode(calibration_display.status, LV_LABEL_LONG_SROLL_CIRC);
    lv_obj_set_size(calibration_display.status, 140, 18);
    lv_label_set_align(calibration_display.status, LV_LABEL_ALIGN_CENTER);
    lv_label_set_text(calibration_display.status, "< Stop >");
    lv_obj_align(calibration_display.status, calibration_panel, LV_ALIGN_IN_BOTTOM_MID, 0, 0);
    return;
}

/* 0x08019B50 - Build three labels for the voltage Calibration screen footer.
 * Left is Back, center is the status, and
 * right is Play.
 * The keypad handler exits when Back is selected or starts calibration on Play. */
static void build_voltage_calibration_footer(lv_obj_t* calibration_panel)
{
    lv_style_copy(&voltage_calibration_status_style, &voltage_calibration_title_style);
    voltage_calibration_status_label = lv_label_create(calibration_panel, NULL);
    lv_obj_set_style(voltage_calibration_status_label, &voltage_calibration_status_style);
    lv_label_set_long_mode(voltage_calibration_status_label, LV_LABEL_LONG_SROLL_CIRC);
    lv_obj_set_size(voltage_calibration_status_label, 100, 20);
    lv_label_set_align(voltage_calibration_status_label, LV_LABEL_ALIGN_CENTER);
    lv_label_set_text(voltage_calibration_status_label, "< Stop >");
    lv_obj_align(voltage_calibration_status_label, calibration_panel, LV_ALIGN_IN_BOTTOM_MID, 0, 0);

    lv_style_copy(&voltage_calibration_play_style, &voltage_calibration_title_style);
    voltage_calibration_play_label = lv_label_create(calibration_panel, NULL);
    lv_obj_set_style(voltage_calibration_play_label, &voltage_calibration_play_style);
    lv_label_set_text(voltage_calibration_play_label, LV_SYMBOL_PLAY);
    lv_obj_align(voltage_calibration_play_label, calibration_panel, LV_ALIGN_IN_BOTTOM_RIGHT, -5, 0);

    lv_style_copy(&voltage_calibration_back_style, &voltage_calibration_title_style);
    voltage_calibration_back_label = lv_label_create(calibration_panel, NULL);
    lv_obj_set_style(voltage_calibration_back_label, &voltage_calibration_back_style);
    lv_label_set_text(voltage_calibration_back_label, LV_SYMBOL_LEFT);
    lv_obj_align(voltage_calibration_back_label, calibration_panel, LV_ALIGN_IN_BOTTOM_LEFT, 5, 0);
}

/* 0x08019C78 - Fill the Battery Type row from the chemistry name table. Manual pp. 13, 17 and 20. */
static void build_battery_type_value_label(lv_obj_t* menu_panel)

{
    lv_obj_t* value_label;

    value_label                               = lv_label_create(menu_panel, NULL);
    charge_setting_widgets.battery_type_label = value_label;
    lv_obj_set_style(charge_setting_widgets.battery_type_label, &charge_setting_cell_count_style);
    if (STOCK_PRIMARY_SETTINGS.fields.task.chemistry >= BATTERY_CHEMISTRY_COUNT)
    {
        STOCK_PRIMARY_SETTINGS.fields.task.chemistry = BATTERY_CHEMISTRY_LIPO;
    }
    lv_label_set_text_fmt(charge_setting_widgets.battery_type_label,
                          "%s",
                          battery_type_names[(unsigned)STOCK_PRIMARY_SETTINGS.fields.task.chemistry]);
    lv_obj_align(charge_setting_widgets.battery_type_label,
                 charge_setting_rows[CHARGE_SETTING_ROW_BATTERY_TYPE],
                 LV_ALIGN_IN_RIGHT_MID,
                 -10,
                 0);
    lv_obj_set_auto_realign(charge_setting_widgets.battery_type_label, 1);
    return;
}

/* 0x0801AB24 - Build the Charge Setting list and its value labels. Task mode selects which current rows appear. */
static void build_charge_setting_menu(lv_obj_t* menu_panel)

{
    lv_obj_t* menu_widget;
    unsigned  row_index;

    init_shared_menu_list_styles(B6NEO_MENU_FONT);
    menu_widget                 = lv_list_create(menu_panel, 0);
    charge_setting_widgets.list = menu_widget;
    lv_obj_set_size(charge_setting_widgets.list, 160, 100);
    lv_obj_align(charge_setting_widgets.list, menu_panel, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    lv_list_set_style(charge_setting_widgets.list, LV_LIST_STYLE_BG, &shared_menu_list_styles.background);
    lv_list_set_style(charge_setting_widgets.list, LV_LIST_STYLE_SCRL, &shared_menu_list_styles.scrollable);
    lv_list_set_style(charge_setting_widgets.list, LV_LIST_STYLE_BTN_REL, &shared_menu_list_styles.released_row);
    lv_list_set_style(charge_setting_widgets.list, LV_LIST_STYLE_BTN_PR, &shared_menu_list_styles.pressed_row);
    for (row_index = CHARGE_SETTING_ROW_BATTERY_TYPE; row_index < CHARGE_SETTING_ROW_COUNT; ++row_index)
    {
        charge_setting_rows[row_index] = NULL;
    }
    for (row_index = CHARGE_SETTING_ROW_BATTERY_TYPE; row_index < CHARGE_SETTING_ROW_BACK; ++row_index)
    {
        charge_setting_row_visible[row_index] =
            row_index <= CHARGE_SETTING_ROW_CONDITION || row_index == CHARGE_SETTING_ROW_START;
    }
    menu_widget = lv_list_add_btn(charge_setting_widgets.list,
                                  0,
                                  battery_type_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    charge_setting_rows[CHARGE_SETTING_ROW_BATTERY_TYPE] = menu_widget;
    menu_widget                                          = lv_list_get_btn_label(menu_widget);
    lv_label_set_long_mode(menu_widget, LV_LABEL_LONG_CROP);
    menu_widget = lv_list_add_btn(charge_setting_widgets.list,
                                  0,
                                  cell_count_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    charge_setting_rows[CHARGE_SETTING_ROW_CELL_COUNT] = menu_widget;
    menu_widget = lv_list_add_btn(charge_setting_widgets.list,
                                  0,
                                  task_mode_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    charge_setting_rows[CHARGE_SETTING_ROW_TASK_MODE] = menu_widget;
    menu_widget = lv_list_add_btn(charge_setting_widgets.list,
                                  0,
                                  condition_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    charge_setting_rows[CHARGE_SETTING_ROW_CONDITION] = menu_widget;
    build_battery_type_value_label(menu_panel);
    build_battery_cell_value_label(menu_panel);
    build_task_mode_value_label(menu_panel);
    build_condition_value_label(menu_panel);
    lv_obj_set_event_cb(charge_setting_widgets.list, charge_setting_menu_event_cb);
    lv_obj_set_event_cb(charge_setting_rows[CHARGE_SETTING_ROW_BATTERY_TYPE], charge_setting_menu_event_cb);
    lv_obj_set_event_cb(charge_setting_rows[CHARGE_SETTING_ROW_CELL_COUNT], charge_setting_menu_event_cb);
    lv_obj_set_event_cb(charge_setting_rows[CHARGE_SETTING_ROW_TASK_MODE], charge_setting_menu_event_cb);
    lv_obj_set_event_cb(charge_setting_rows[CHARGE_SETTING_ROW_CONDITION], charge_setting_menu_event_cb);
    update_charge_setting_row_visibility();
    if (charge_setting_row_visible[CHARGE_SETTING_ROW_CHARGE_CURRENT] == 1)
    {
        menu_widget = lv_list_add_btn(charge_setting_widgets.list,
                                      0,
                                      charge_current_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
        charge_setting_rows[CHARGE_SETTING_ROW_CHARGE_CURRENT] = menu_widget;
        build_charge_current_value_label(menu_panel, charge_setting_rows[CHARGE_SETTING_ROW_CHARGE_CURRENT]);
        lv_obj_set_event_cb(charge_setting_rows[CHARGE_SETTING_ROW_CHARGE_CURRENT], charge_setting_menu_event_cb);
    }
    if (charge_setting_row_visible[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] == 1)
    {
        menu_widget = lv_list_add_btn(charge_setting_widgets.list,
                                      0,
                                      discharge_current_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
        charge_setting_rows[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] = menu_widget;
        build_discharge_current_value_label(menu_panel, charge_setting_rows[CHARGE_SETTING_ROW_DISCHARGE_CURRENT]);
        lv_obj_set_event_cb(charge_setting_rows[CHARGE_SETTING_ROW_DISCHARGE_CURRENT], charge_setting_menu_event_cb);
    }
    if (charge_setting_row_visible[CHARGE_SETTING_ROW_CYCLE_COUNT] == 1)
    {
        menu_widget = lv_list_add_btn(charge_setting_widgets.list,
                                      0,
                                      cycle_count_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
        charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_COUNT] = menu_widget;
        menu_widget = lv_label_create(menu_panel, charge_setting_widgets.battery_type_label);
        charge_setting_widgets.cycle_count_label = menu_widget;
        if (5 < STOCK_PRIMARY_SETTINGS.fields.cycle_count)
        {
            STOCK_PRIMARY_SETTINGS.fields.cycle_count = 1;
        }
        lv_label_set_text_fmt(charge_setting_widgets.cycle_count_label,
                              "%d",
                              STOCK_PRIMARY_SETTINGS.fields.cycle_count);
        lv_obj_align(charge_setting_widgets.cycle_count_label,
                     charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_COUNT],
                     LV_ALIGN_IN_RIGHT_MID,
                     -20,
                     0);
        lv_obj_set_auto_realign(charge_setting_widgets.cycle_count_label, 1);
        lv_obj_set_event_cb(charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_COUNT], charge_setting_menu_event_cb);
    }
    if (charge_setting_row_visible[CHARGE_SETTING_ROW_CYCLE_DELAY] == 1)
    {
        menu_widget = lv_list_add_btn(charge_setting_widgets.list,
                                      0,
                                      cycle_delay_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
        charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_DELAY] = menu_widget;
        menu_widget = lv_label_create(menu_panel, charge_setting_widgets.battery_type_label);
        charge_setting_widgets.cycle_delay_label = menu_widget;
        if (STOCK_PRIMARY_SETTINGS.fields.cycle_delay_minutes > 120)
        {
            STOCK_PRIMARY_SETTINGS.fields.cycle_delay_minutes = 10;
        }
        lv_label_set_text_fmt(menu_widget,
                              "%d %s",
                              (int)STOCK_PRIMARY_SETTINGS.fields.cycle_delay_minutes,
                              localized_minute_unit(STOCK_SECONDARY_SETTINGS.fields.language_index));
        lv_obj_align(charge_setting_widgets.cycle_delay_label,
                     charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_DELAY],
                     LV_ALIGN_IN_RIGHT_MID,
                     -10,
                     0);
        lv_obj_set_auto_realign(charge_setting_widgets.cycle_delay_label, 1);
        lv_obj_set_event_cb(charge_setting_rows[CHARGE_SETTING_ROW_CYCLE_DELAY], charge_setting_menu_event_cb);
    }
    if (charge_setting_row_visible[CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF] == 1)
    {
        menu_widget = lv_list_add_btn(charge_setting_widgets.list,
                                      0,
                                      temperature_cutoff_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
        charge_setting_rows[CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF] = menu_widget;
        menu_widget = lv_label_create(menu_panel, charge_setting_widgets.battery_type_label);
        charge_setting_widgets.temperature_cutoff_label = menu_widget;
        if (STOCK_PRIMARY_SETTINGS.fields.temperature_cutoff_c > 65)
        {
            STOCK_PRIMARY_SETTINGS.fields.temperature_cutoff_c = 50;
        }
        lv_label_set_text_fmt(charge_setting_widgets.temperature_cutoff_label,
                              "%d℃ ",
                              STOCK_PRIMARY_SETTINGS.fields.temperature_cutoff_c);
        lv_obj_align(charge_setting_widgets.temperature_cutoff_label,
                     charge_setting_rows[CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF],
                     LV_ALIGN_IN_RIGHT_MID,
                     -20,
                     0);
        lv_obj_set_auto_realign(charge_setting_widgets.temperature_cutoff_label, 1);
        lv_obj_set_event_cb(charge_setting_rows[CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF], charge_setting_menu_event_cb);
    }
    menu_widget = lv_list_add_btn(charge_setting_widgets.list,
                                  LV_SYMBOL_PLAY,
                                  start_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    charge_setting_rows[CHARGE_SETTING_ROW_START] = menu_widget;
    menu_widget = lv_list_add_btn(charge_setting_widgets.list,
                                  LV_SYMBOL_LEFT,
                                  back_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    charge_setting_rows[CHARGE_SETTING_ROW_BACK] = menu_widget;
    lv_obj_set_event_cb(charge_setting_rows[CHARGE_SETTING_ROW_START], charge_setting_menu_event_cb);
    lv_obj_set_event_cb(charge_setting_rows[CHARGE_SETTING_ROW_BACK], charge_setting_menu_event_cb);
    for (row_index = CHARGE_SETTING_ROW_BATTERY_TYPE; row_index < CHARGE_SETTING_ROW_BACK; ++row_index)
    {
        if (charge_setting_row_visible[row_index] == 1)
        {
            create_charge_setting_row_highlight(menu_panel, row_index);
        }
    }
    lv_list_set_btn_selected(charge_setting_widgets.list, charge_setting_rows[CHARGE_SETTING_ROW_BATTERY_TYPE]);
    lv_page_set_anim_time(charge_setting_widgets.list, 0);
    const uint16_t row_count = lv_list_get_size(charge_setting_widgets.list);

    charge_setting_widgets.key_target = charge_setting_widgets.list;
    refresh_charge_setting_menu_highlight();

    return;
}

/* 0x0801AF90 - Build the DC Input, Max Power, Cut-off Voltage and Back rows. */
static void build_dc_input_source_menu(lv_obj_t* menu_panel)

{
    lv_obj_t* menu_widget;
    unsigned  row_index;

    if (charger_input_state.input_voltage_mv <= 18000 || charger_input_state.input_voltage_mv >= 22000)
    {
        psa100_profile_available            = 0;
        highest_selectable_dc_input_profile = DC_INPUT_PROFILE_BATTERY;
    }
    else
    {
        psa100_profile_available            = 1;
        highest_selectable_dc_input_profile = DC_INPUT_PROFILE_PSA100;
    }
    if ((psa100_profile_available == 0) ||
        (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile != DC_INPUT_PROFILE_PSA100))
    {
        if ((psa100_profile_available == 0) &&
            (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_PSA100))
        {
            STOCK_SECONDARY_SETTINGS.fields.dc_input_profile    = DC_INPUT_PROFILE_ADAPTER;
            STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w = default_secondary_settings.fields.input_power_limit_w;
        }
        else if ((STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_BATTERY) &&
                 (24000 < STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv))
        {
            STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = 24000;
        }
    }
    else
    {
        STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w = 100;
    }
    if (((unsigned)charger_input_state.input_voltage_mv < STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv) &&
        (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_BATTERY))
    {
        if (charger_input_state.input_voltage_mv <= 10000)
        {
            STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = 10000;
        }
        else
        {
            STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = charger_input_state.input_voltage_mv / 100;
            STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv * 100;
        }
    }
    init_shared_menu_list_styles(B6NEO_MENU_FONT);
    menu_widget           = lv_list_create(menu_panel, 0);
    dc_input_widgets.list = menu_widget;
    lv_obj_set_size(dc_input_widgets.list, 160, 100);
    lv_obj_align(dc_input_widgets.list, menu_panel, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    lv_list_set_style(dc_input_widgets.list, LV_LIST_STYLE_BTN_REL, &shared_menu_list_styles.released_row);
    lv_list_set_style(dc_input_widgets.list, LV_LIST_STYLE_BTN_PR, &shared_menu_list_styles.pressed_row);
    lv_list_set_style(dc_input_widgets.list, LV_LIST_STYLE_BG, &shared_menu_list_styles.background);
    lv_list_set_style(dc_input_widgets.list, LV_LIST_STYLE_SCRL, &shared_menu_list_styles.scrollable);
    menu_widget = lv_list_add_btn(dc_input_widgets.list,
                                  0,
                                  dc_input_profile_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    dc_input_rows[DC_INPUT_ROW_PROFILE] = menu_widget;
    menu_widget = lv_list_add_btn(dc_input_widgets.list,
                                  0,
                                  dc_input_power_limit_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    dc_input_rows[DC_INPUT_ROW_POWER_LIMIT] = menu_widget;
    if (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_BATTERY)
    {
        menu_widget = lv_list_add_btn(dc_input_widgets.list,
                                      0,
                                      dc_input_cutoff_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
        dc_input_rows[DC_INPUT_ROW_VOLTAGE_CUTOFF] = menu_widget;
    }
    menu_widget = lv_list_add_btn(dc_input_widgets.list,
                                  LV_SYMBOL_LEFT,
                                  dc_input_back_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    dc_input_rows[DC_INPUT_ROW_BACK] = menu_widget;
    menu_widget                      = lv_label_create(menu_panel, 0);
    dc_input_widgets.profile_label   = menu_widget;
    lv_obj_set_style(dc_input_widgets.profile_label, &dc_input_value_style);
    lv_label_set_text_fmt(dc_input_widgets.profile_label,
                          "%s",
                          dc_input_profile_labels[STOCK_SECONDARY_SETTINGS.fields.language_index]
                                                 [STOCK_SECONDARY_SETTINGS.fields.dc_input_profile]);
    lv_obj_align(dc_input_widgets.profile_label, dc_input_rows[DC_INPUT_ROW_PROFILE], LV_ALIGN_IN_RIGHT_MID, -6, 0);
    lv_obj_set_auto_realign(dc_input_widgets.profile_label, 1);
    menu_widget                      = lv_label_create(menu_panel, dc_input_widgets.profile_label);
    dc_input_widgets.max_power_label = menu_widget;
    if ((200 < STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w) ||
        (STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w < 100))
    {
        STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w = default_secondary_settings.fields.input_power_limit_w;
    }
    lv_label_set_text_fmt(dc_input_widgets.max_power_label,
                          "%dW ",
                          STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w);
    lv_obj_align(dc_input_widgets.max_power_label,
                 dc_input_rows[DC_INPUT_ROW_POWER_LIMIT],
                 LV_ALIGN_IN_RIGHT_MID,
                 -6,
                 0);
    lv_obj_set_auto_realign(dc_input_widgets.max_power_label, 1);
    if (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_BATTERY)
    {
        menu_widget                           = lv_label_create(menu_panel, dc_input_widgets.profile_label);
        dc_input_widgets.cutoff_voltage_label = menu_widget;
        if ((STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv < 10000) ||
            (28000 < STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv))
        {
            STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv = default_secondary_settings.fields.input_cutoff_mv;
        }
        lv_label_set_text_fmt(dc_input_widgets.cutoff_voltage_label,
                              "%d.%dV ",
                              STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv / 1000,
                              (STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv % 1000) / 100);
        lv_obj_align(dc_input_widgets.cutoff_voltage_label,
                     dc_input_rows[DC_INPUT_ROW_VOLTAGE_CUTOFF],
                     LV_ALIGN_IN_RIGHT_MID,
                     -6,
                     0);
        lv_obj_set_auto_realign(dc_input_widgets.cutoff_voltage_label, 1);
    }
    lv_style_copy(&dc_input_unavailable_profile_style, &lv_style_plain_color);
    dc_input_unavailable_profile_style.body.main_color = dc_input_profile_popup_style.body.main_color;
    dc_input_unavailable_profile_style.body.grad_color = dc_input_profile_popup_style.body.grad_color;
    dc_input_unavailable_profile_style.text.color.full = 0x528Au;
    lv_list_set_anim_time(dc_input_widgets.list, 0);
    lv_obj_set_event_cb(dc_input_widgets.list, dc_input_source_menu_event_cb);
    for (row_index = DC_INPUT_ROW_PROFILE; row_index < DC_INPUT_ROW_COUNT; ++row_index)
    {
        if ((row_index != DC_INPUT_ROW_VOLTAGE_CUTOFF) ||
            (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_BATTERY))
        {
            lv_obj_set_event_cb(dc_input_rows[row_index], dc_input_source_menu_event_cb);
        }
    }
    dc_input_widgets.key_target = dc_input_widgets.list;
    lv_list_set_btn_selected(dc_input_widgets.list, dc_input_rows[DC_INPUT_ROW_PROFILE]);
    return;
}

/* 0x08021A54 - Create the Battery Meter widgets and their periodic update task. */
/* The separate >Battery Meter screen pictured on manual p. 27, with V/mOhm units and a Sigma summary. */
static void build_battery_meter_screen(lv_obj_t* screen)
{
    /* Low halfwords of the five RGB565 palette words at stock 0x080585C8. */
    lv_style_copy(&battery_meter_panel_style, &lv_style_plain_color);
    battery_meter_panel_style.body.main_color.full = 0x1187;
    battery_meter_panel_style.body.grad_color.full = 0x1187;
    lv_style_copy(&battery_meter_alternate_panel_style, &lv_style_plain_color);
    battery_meter_alternate_panel_style.body.main_color.full = 0x1B33;
    battery_meter_alternate_panel_style.body.grad_color.full = 0x1B33;
    lv_style_copy(&battery_meter_title_style, &lv_style_plain);
    battery_meter_title_style.text.font       = B6NEO_MENU_FONT;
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

    uint8_t language = STOCK_SECONDARY_SETTINGS.fields.language_index;
    lv_label_set_text_fmt(battery_meter_widgets.title_label, "%s", battery_meter_titles[language]);
    lv_obj_align(battery_meter_widgets.title_label, battery_meter_widgets.header, LV_ALIGN_IN_LEFT_MID, 10, 0);
    battery_meter_widgets.units_label =
        lv_label_create(battery_meter_widgets.header, battery_meter_widgets.title_label);
    refresh_battery_meter_units();
    build_battery_meter_cell_readouts(battery_meter_widgets.title_label);
    battery_meter_widgets.refresh_task =
        lv_task_create(battery_meter_refresh_task, TELEMETRY_REFRESH_PERIOD_MS, LV_TASK_PRIO_MID, NULL);
}

static void build_cell_voltage_grid(lv_obj_t* panel, lv_obj_t* label_template, lv_obj_t** labels)
{
    enum
    {
        FIRST_RIGHT_COLUMN_CELL = 3
    };
    const uint16_t* cell_mv = charger_runtime_state.cells.measured_mv;
    for (unsigned int cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; ++cell_index)
    {
        labels[cell_index] = lv_label_create(panel, cell_index == 0 ? label_template : labels[0]);
        set_cell_voltage_label(labels[cell_index], cell_index, cell_mv[cell_index]);
        if (cell_index == 0)
        {
            lv_obj_align(labels[cell_index], panel, LV_ALIGN_IN_TOP_LEFT, 10, 5);
        }
        else if (cell_index == FIRST_RIGHT_COLUMN_CELL)
        {
            lv_obj_align(labels[cell_index], panel, LV_ALIGN_IN_TOP_MID, 30, 5);
        }
        else
        {
            lv_obj_align(labels[cell_index], labels[cell_index - 1], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 5);
        }
    }
}

static void create_charge_setting_row_highlight(lv_obj_t* parent, charge_setting_row_t row)
{
    lv_obj_t* highlight            = lv_obj_create(parent, NULL);
    charge_setting_highlights[row] = highlight;
    lv_obj_set_style(highlight, &charge_setting_highlight_styles[row]);
    lv_obj_set_size(highlight, 160, 20);
    lv_obj_align(highlight, charge_setting_rows[row], LV_ALIGN_IN_LEFT_MID, 0, 0);
}

// -----------------------------------------------------------------------------
// Screen Refresh and Updates
// -----------------------------------------------------------------------------

void refresh_charge_setting_menu_highlight(void)
{
    lv_obj_t* charge_list  = charge_setting_widgets.list;
    lv_obj_t* selected_row = lv_list_get_btn_selected(charge_list);
    uint16_t  highlight_color;

    if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_INACTIVE)
    {
        highlight_color = 0x3BCCu;
        if (charge_setting_rows[CHARGE_SETTING_ROW_START] == selected_row)
        {
            highlight_color = 0x0400u;
        }
    }
    else
    {
        highlight_color = 0xC618u;
        if (charge_setting_rows[CHARGE_SETTING_ROW_CHARGE_CURRENT] == selected_row ||
            charge_setting_rows[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] == selected_row ||
            charge_setting_rows[CHARGE_SETTING_ROW_BACK] == selected_row)
        {
            highlight_color = 0x3BCCu;
        }
    }

    lv_style_t* pressed_style           = &shared_menu_list_styles.pressed_row;
    pressed_style->body.main_color.full = highlight_color;
    pressed_style->body.grad_color      = pressed_style->body.main_color;
    lv_list_set_style(charge_list, LV_LIST_STYLE_BTN_PR, pressed_style);
}

/* 0x0803FD7C - Adjust the selected-row background in the Preference list. */
void refresh_preference_menu_highlight(void)
{
    lv_obj_t* preference_list = preference_widgets.list;
    lv_list_get_btn_selected(preference_list);
    if (charger_runtime_state.output_mode != CHARGER_OUTPUT_IDLE)
    {
        lv_style_t* pressed_style           = &shared_menu_list_styles.pressed_row;
        pressed_style->body.main_color.full = 0x1B33u;
        pressed_style->body.grad_color      = pressed_style->body.main_color;
        lv_list_set_style(preference_list, LV_LIST_STYLE_BTN_PR, pressed_style);
    }
}

/* 0x08029DC8 - Build a warning for the selected cutoff setting. */
lv_obj_t* update_cutoffvoltagewarning_dialog(lv_obj_t* parent, int cutoff_setting)
{
    const unsigned language_count =
        sizeof(cutoff_warning_text_by_language) / sizeof(cutoff_warning_text_by_language[0]);
    const uint8_t                language = STOCK_SECONDARY_SETTINGS.fields.language_index;
    const cutoff_warning_text_t* text     = &cutoff_warning_text_by_language[language < language_count ? language : 0];

    /* Palette from stock ROM 0x0805853C. */
    const lv_color_t panel_color = {.full = 0x3BCC};
    lv_style_t*      panel_style = &cutoff_warning_styles.panel;
    lv_style_copy(panel_style, &lv_style_plain_color);
    panel_style->body.main_color     = panel_color;
    panel_style->body.grad_color     = panel_color;
    panel_style->body.radius         = 0;
    panel_style->body.border.color   = LV_COLOR_WHITE;
    panel_style->body.border.width   = 2;
    panel_style->body.shadow.color   = panel_style->body.border.color;
    panel_style->body.shadow.width   = 6;
    panel_style->body.padding.top    = 10;
    panel_style->body.padding.bottom = 15;
    panel_style->body.padding.inner  = 10;

    lv_style_copy(&cutoff_warning_styles.title, &lv_style_transp);
    cutoff_warning_styles.title.text.font  = B6NEO_MENU_FONT;
    cutoff_warning_styles.title.text.color = LV_COLOR_RED;
    lv_style_copy(&cutoff_warning_styles.body, &lv_style_transp);
    cutoff_warning_styles.body.text.font  = B6NEO_SMALL_FONT;
    cutoff_warning_styles.body.text.color = LV_COLOR_WHITE;

    lv_obj_t* dialog = lv_obj_create(parent, NULL);
    lv_obj_set_size(dialog, 154, 100);
    lv_obj_set_style(dialog, panel_style);
    lv_obj_align(dialog, parent, LV_ALIGN_CENTER, 0, 0);

    lv_obj_t* warning_title = lv_label_create(dialog, NULL);
    lv_label_set_text(warning_title, text->title);
    lv_obj_set_style(warning_title, &cutoff_warning_styles.title);
    lv_obj_align(warning_title, dialog, LV_ALIGN_IN_TOP_MID, 0, 4);

    char cutoff_text[24];
    /* A cutoff setting up to 100 represents a drop in mV. Larger settings are absolute. */
    if (cutoff_setting <= 100)
    {
        snprintf(cutoff_text, sizeof(cutoff_text), "-%dΔmV", cutoff_setting);
    }
    else
    {
        snprintf(cutoff_text, sizeof(cutoff_text), "%0.2fV", (double)(cutoff_setting / 1000.0f));
    }

    lv_obj_t* cutoff_threshold = lv_label_create(dialog, NULL);
    lv_obj_set_size(cutoff_threshold, 146, 0);
    lv_label_set_align(cutoff_threshold, LV_LABEL_ALIGN_LEFT);
    lv_obj_set_style(cutoff_threshold, &cutoff_warning_styles.body);
    lv_label_set_text_fmt(cutoff_threshold, text->threshold_format, cutoff_text);
    lv_obj_align(cutoff_threshold, dialog, LV_ALIGN_IN_TOP_LEFT, 4, 22);

    lv_obj_t* hazard_label = lv_label_create(dialog, NULL);
    lv_obj_set_size(hazard_label, 146, 0);
    lv_label_set_align(hazard_label, LV_LABEL_ALIGN_LEFT);
    lv_obj_set_style(hazard_label, &cutoff_warning_styles.body);
    lv_label_set_text(hazard_label, text->hazard);
    lv_obj_align(hazard_label, cutoff_threshold, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);

    lv_obj_t* continue_prompt = lv_label_create(dialog, NULL);
    lv_obj_set_size(continue_prompt, 146, 0);
    lv_label_set_align(continue_prompt, LV_LABEL_ALIGN_LEFT);
    lv_obj_set_style(continue_prompt, &cutoff_warning_styles.body);
    lv_label_set_text(continue_prompt, text->continue_prompt);
    lv_obj_align(continue_prompt, hazard_label, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);

    lv_style_copy(&cutoff_warning_styles.ok_button, &lv_style_plain_color);
    cutoff_warning_styles.ok_button.body.main_color = LV_COLOR_WHITE;
    cutoff_warning_styles.ok_button.body.grad_color = LV_COLOR_WHITE;
    cutoff_warning_styles.ok_button.body.radius     = 2;

    lv_style_copy(&cutoff_warning_styles.ok_label, &lv_style_plain_color);
    cutoff_warning_styles.ok_label.text.font  = B6NEO_MENU_FONT;
    cutoff_warning_styles.ok_label.text.color = panel_color;

    lv_obj_t* ok_button = lv_btn_create(dialog, NULL);
    lv_obj_set_size(ok_button, 60, 16);
    lv_obj_set_style(ok_button, &cutoff_warning_styles.ok_button);
    lv_obj_t* ok_label = lv_label_create(ok_button, NULL);
    lv_label_set_text(ok_label, "OK");
    lv_obj_set_style(ok_label, &cutoff_warning_styles.ok_label);
    lv_obj_align(ok_button, dialog, LV_ALIGN_IN_BOTTOM_MID, 0, -4);
    return dialog;
}

/* 0x0802984C - Highlight the selected reference field or control, with a different color during editing. */
void refresh_voltage_calibration_selection_styles(void)
{
    const uint8_t  selected_row    = voltage_calibration_editor.selected_item;
    const uint16_t selected_rgb565 = voltage_calibration_editor.editing_value ? 0x001Fu : 0xFFE0u;
    lv_style_t*    style;
    lv_style_t*    previous_style;
    lv_obj_t*      label;
    lv_obj_t*      previous_label;

    if (charger_runtime_state.voltage_calibration_mode == VOLTAGE_CALIBRATION_CELLS)
    {
        if (selected_row < B6NEO_MAX_BALANCE_CELLS)
        {
            style = &voltage_reference_styles[selected_row];
            label = voltage_reference_labels[selected_row];
            previous_style =
                selected_row ? &voltage_reference_styles[selected_row - 1] : &voltage_calibration_back_style;
            previous_label = selected_row ? voltage_reference_labels[selected_row - 1] : voltage_calibration_back_label;
        }
        else if (selected_row == VOLTAGE_CALIBRATION_CELLS_PLAY_ROW)
        {
            style          = &voltage_calibration_play_style;
            label          = voltage_calibration_play_label;
            previous_style = &voltage_reference_styles[B6NEO_MAX_BALANCE_CELLS - 1];
            previous_label = voltage_reference_labels[B6NEO_MAX_BALANCE_CELLS - 1];
        }
        else if (selected_row == VOLTAGE_CALIBRATION_CELLS_BACK_ROW)
        {
            style          = &voltage_calibration_back_style;
            label          = voltage_calibration_back_label;
            previous_style = &voltage_calibration_play_style;
            previous_label = voltage_calibration_play_label;
        }
        else
        {
            return;
        }
    }
    else if (charger_runtime_state.voltage_calibration_mode == VOLTAGE_CALIBRATION_PACK)
    {
        switch (selected_row)
        {
        case VOLTAGE_CALIBRATION_PACK_REFERENCE_ROW:
            style          = &voltage_reference_styles[VOLTAGE_CALIBRATION_PACK_INDEX];
            label          = voltage_reference_labels[VOLTAGE_CALIBRATION_PACK_INDEX];
            previous_style = &voltage_calibration_back_style;
            previous_label = voltage_calibration_back_label;
            break;
        case VOLTAGE_CALIBRATION_PACK_PLAY_ROW:
            style          = &voltage_calibration_play_style;
            label          = voltage_calibration_play_label;
            previous_style = &voltage_reference_styles[VOLTAGE_CALIBRATION_PACK_INDEX];
            previous_label = voltage_reference_labels[VOLTAGE_CALIBRATION_PACK_INDEX];
            break;
        case VOLTAGE_CALIBRATION_PACK_BACK_ROW:
            style          = &voltage_calibration_back_style;
            label          = voltage_calibration_back_label;
            previous_style = &voltage_calibration_play_style;
            previous_label = voltage_calibration_play_label;
            break;
        default:
            return;
        }
    }
    else
    {
        return;
    }

    style->text.color.full = selected_rgb565;
    lv_obj_refresh_style(label);
    previous_style->text.color.full = 0xFFFFu;
    lv_obj_refresh_style(previous_label);
}

/* 0x08029750 - Refresh the USB-C contract power, voltage and current labels.
 * The current is the reported contract
 * limit. Live current comes from a separate sense path. */
void refresh_usb_pd_contract_display(void)
{
    const usb_pd_input_status_t* status   = &usb_pd_input_status;
    const uint8_t                language = STOCK_SECONDARY_SETTINGS.fields.language_index;
    lv_label_set_text(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY], input_power_caption[language]);
    lv_label_set_text(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_SECONDARY],
                      dc_power_voltage_row_titles[language]);
    lv_label_set_text(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_CURRENT], current_row_titles[language]);
    lv_label_set_text_fmt(cell_monitor_input_values[CELL_MONITOR_SUPPLY_PRIMARY],
                          "%0.2fW",
                          (double)usb_pd_contract_power_mw / 1000.0);
    lv_label_set_text_fmt(cell_monitor_input_values[CELL_MONITOR_SUPPLY_SECONDARY],
                          "%0.2fV",
                          (double)status->contract_voltage_mv / 1000.0);
    lv_label_set_text_fmt(cell_monitor_input_values[CELL_MONITOR_SUPPLY_CURRENT],
                          "%0.2fA",
                          (double)status->contract_current_ma / 1000.0);
}

/* 0x08024D4C - Refresh the factory calibration measurements and status banner. */
static void refresh_calibration_measurements(void)
{
    const charger_runtime_measurements_t* runtime      = &charger_runtime_state;
    const uint16_t*                       cells_mv     = runtime->cells.measured_mv;
    const calibration_status_t            status       = calibration_workflow.status;
    const calibration_step_t              step         = calibration_workflow.step;
    const calibration_mode_t              mode         = calibration_workflow.mode;
    lv_obj_t*                             status_label = calibration_display.status;

    lv_label_set_text_fmt(calibration_display.title, "S%02d C%02d", step, status);
    lv_label_set_text_fmt(calibration_display.rows[0],
                          "1 :%05dmV  2  :%05dmV\n3 :%05dmV  4  :%05dmV\n5 :%05dmV  6  :%05dmV",
                          cells_mv[0],
                          cells_mv[1],
                          cells_mv[2],
                          cells_mv[3],
                          cells_mv[4],
                          cells_mv[5]);
    lv_label_set_text_fmt(calibration_display.rows[1],
                          "Vi:%05dmV  Vo:%05dmV",
                          charger_input_state.input_voltage_mv,
                          runtime->output_voltage_mv);
    lv_label_set_text_fmt(calibration_display.rows[2],
                          "Co:%dmA \nmidC:%dmA",
                          runtime->displayed_output_current_ma,
                          runtime->charge_current_ma);

    if (last_displayed_factory_calibration.step == step && last_displayed_factory_calibration.status == status &&
        last_displayed_factory_calibration.mode == mode)
    {
        return;
    }

    last_displayed_factory_calibration = (factory_calibration_display_snapshot_t){
        .status = status,
        .step   = step,
        .mode   = mode,
    };

    lv_color_t  color;
    const char* text;
    bool        scroll = false;
    if (status >= CALIBRATION_STATUS_CELL_INPUT_RANGE)
    {
        calibration_display.status_style.text.color = LV_COLOR_RED;
        lv_obj_refresh_style(status_label);
        lv_label_set_text_fmt(status_label, "<ERROR Code: C%02d>", status);
        lv_label_set_anim_speed(status_label, CALIBRATION_STATUS_SCROLL_SPEED);
        return;
    }
    if (status == CALIBRATION_STATUS_SUCCESS)
    {
        color = LV_COLOR_BLACK;
        text  = "< SUCCESS >";
    }
    else if (mode == CALIBRATION_MODE_FACTORY)
    {
        color  = LV_COLOR_BLACK;
        text   = "<<<<<<<Calibrating<<<<<<<<";
        scroll = true;
    }
    else if (mode == CALIBRATION_MODE_IDLE)
    {
        color = LV_COLOR_WHITE;
        text  = "< Stop >";
    }
    else
    {
        return;
    }

    calibration_display.status_style.text.color = color;
    lv_obj_refresh_style(status_label);
    lv_label_set_text(status_label, text);
    if (scroll)
    {
        lv_label_set_anim_speed(status_label, CALIBRATION_STATUS_SCROLL_SPEED);
    }
}

/* 0x0802704C - LVGL task created with a 50 ms period. Select Calibrate status or the manual Debug readout. */
static void calibration_display_refresh_task(lv_task_t* task)
{
    (void)task;
    if (!output_debug.active)
    {
        refresh_calibration_measurements();
    }
    else
    {
        update_output_debug_screen();
    }
    return;
}

/* 0x08027040 - LVGL callback registered with a period of 100 ms by build_voltage_calibration_screen. */
static void voltage_calibration_refresh_task(lv_task_t* task)
{
    (void)task;
    refresh_voltage_calibration_screen();
    return;
}

/* 0x08027020 - Refresh Battery Meter every 250 ms and service a pending measurement start. */
static void battery_meter_refresh_task(lv_task_t* task)
{
    (void)task;
    refresh_battery_meter_screen();
    if (battery_meter_start_pending == 1)
    {
        /* Stock passes the pending byte in r0 to request a dialog on failure. */
        try_start_battery_meter_resistance_test(1);
        battery_meter_start_pending = 0;
    }
}

/* 0x08026FB8 - LVGL task created with a 250 ms period. Refresh on every second callback, using the layout selected at
 * screen creation. */
static void cell_monitor_refresh_task(lv_task_t* task)
{
    (void)task;
    if (++cell_monitor_refresh_count == CELL_MONITOR_REFRESH_CALLBACKS)
    {
        cell_monitor_refresh_count = 0;
        if (cell_monitor_cycle_layout == 0)
        {
            refresh_cell_monitor_measurements_or_input_view();
        }
        else
        {
            refresh_cell_monitor_cycle_or_input_view();
        }
    }
    /* The startup PD preview counts every callback, including skipped draws. */
    if (startup_pd_preview_active != 0 && ++startup_pd_preview_tick_count >= STARTUP_PD_PREVIEW_CALLBACKS)
    {
        cell_monitor_page         = CELL_MONITOR_VALUES_PRIMARY;
        startup_pd_preview_active = 0;
        return_from_cell_monitor();
    }
}

/* 0x08026EB4 - Refresh the dashboard on every second 250 ms callback and service its fault overlay. */
static void main_charger_screen_refresh_task(lv_task_t* task)
{
    (void)task;

    ++dashboard_refresh_count;
    if (dashboard_refresh_count == 2)
    {
        dashboard_refresh_count = 0;
        refresh_main_charger_readouts();
    }
    const uint32_t now_ms = HAL_GetTick();
    /* After the startup warning times out, a valid USB-C PD contract can open
     * a temporary preview of the Cell
     * Monitor input page. */
    if ((now_ms > 4000) && (startup_warning_active == 1))
    {
        lv_obj_del(startup_warning_widget);
        startup_warning_active = 0;
        if (charger_input_state.input_voltage_mv > STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv)
        {
            charger_input_state.fault_code = CHARGER_FAULT_NONE;
        }
        if (charger_input_state.fault_code == CHARGER_FAULT_NONE &&
            charger_control_state.fault_code == CHARGER_FAULT_NONE && usb_pd_source_active != 0 &&
            usb_pd_input_status.contract_voltage_mv > 4900 && usb_pd_input_status.contract_voltage_mv < 22000 &&
            usb_pd_input_status.contract_current_ma >= 1000 && usb_pd_input_status.contract_current_ma < 6000)
        {
            startup_pd_preview_active = 1;
            active_screen_id          = B6NEO_SCREEN_CELL_MONITOR;
            push_screen_and_request_transition(active_screen_id);
        }
    }
    show_main_screen_fault_overlay_if_pending(dashboard_content_panel);
    /* Independent input transition used for the balance-port-powered meter. */
    if (input_transition_state == INPUT_TRANSITION_REQUEST_BALANCE_MONITOR)
    {
        input_transition_state = INPUT_TRANSITION_ENTERING_BALANCE_MONITOR;
        active_screen_id       = B6NEO_SCREEN_CELL_MONITOR;
        push_screen_and_request_transition(active_screen_id);
    }
    return;
}

/* 0x08026948 - Build the end-of-charge settings list and its value labels. */
void update_endofchg_screen(lv_obj_t* screen)

{
    task_parameters_menu_t* const menu     = &task_parameters_menu;
    const uint8_t                 language = STOCK_SECONDARY_SETTINGS.fields.language_index;
    lv_obj_t*                     new_widget;

    init_shared_menu_list_styles(B6NEO_MENU_FONT);
    new_widget = lv_list_create(screen, 0);
    menu->list = new_widget;
    lv_obj_set_size(menu->list, 160, 100);
    lv_obj_align(menu->list, screen, LV_ALIGN_IN_TOP_LEFT, 0, 0);
    lv_list_set_style(menu->list, LV_LIST_STYLE_BTN_REL, &shared_menu_list_styles.released_row);
    lv_list_set_style(menu->list, LV_LIST_STYLE_BTN_PR, &shared_menu_list_styles.pressed_row);
    lv_list_set_style(menu->list, LV_LIST_STYLE_BG, &shared_menu_list_styles.background);
    lv_list_set_style(menu->list, LV_LIST_STYLE_SCRL, &shared_menu_list_styles.scrollable);
    /* Menu rows in order are "Safety Timer:", "Max.Capacity:", "Trickle Charge:",
     * "Holding Voltage:" and "Back".
     * Titles come from the active language. */
    new_widget = lv_list_add_btn(menu->list, 0, safety_timer_row_title[language]);
    task_parameters_rows[TASK_PARAMETERS_ROW_SAFETY_TIMER] = new_widget;
    new_widget = lv_list_add_btn(menu->list, 0, max_capacity_row_title[language]);
    task_parameters_rows[TASK_PARAMETERS_ROW_CAPACITY] = new_widget;
    new_widget = lv_list_add_btn(menu->list, 0, trickle_charge_row_title[language]);
    task_parameters_rows[TASK_PARAMETERS_ROW_TRICKLE_CHARGE] = new_widget;
    new_widget = lv_list_add_btn(menu->list, 0, holding_voltage_row_title[language]);
    task_parameters_rows[TASK_PARAMETERS_ROW_HOLDING_VOLTAGE] = new_widget;
    new_widget = lv_list_add_btn(menu->list, LV_SYMBOL_LEFT, back_row_titles[language]);
    task_parameters_rows[TASK_PARAMETERS_ROW_BACK] = new_widget;
    new_widget                                     = lv_label_create(screen, 0);
    /* Safety Timer shows "OFF" or a duration in minutes. Settings +0x0a enables it. */
    menu->value_labels[TASK_PARAMETERS_ROW_SAFETY_TIMER] = new_widget;
    lv_obj_set_style(menu->value_labels[TASK_PARAMETERS_ROW_SAFETY_TIMER], &task_parameters_title_style);
    refresh_task_parameter_value_label(TASK_PARAMETERS_ROW_SAFETY_TIMER);
    lv_obj_align(menu->value_labels[TASK_PARAMETERS_ROW_SAFETY_TIMER],
                 task_parameters_rows[TASK_PARAMETERS_ROW_SAFETY_TIMER],
                 LV_ALIGN_IN_RIGHT_MID,
                 0,
                 0);
    lv_obj_set_auto_realign(menu->value_labels[TASK_PARAMETERS_ROW_SAFETY_TIMER], 1);
    new_widget = lv_label_create(screen, menu->value_labels[TASK_PARAMETERS_ROW_SAFETY_TIMER]);
    /* Max.Capacity shows "OFF" or a limit in mAh. Settings +0x09 enables it. */
    menu->value_labels[TASK_PARAMETERS_ROW_CAPACITY] = new_widget;
    refresh_task_parameter_value_label(TASK_PARAMETERS_ROW_CAPACITY);
    lv_obj_align(menu->value_labels[TASK_PARAMETERS_ROW_CAPACITY],
                 task_parameters_rows[TASK_PARAMETERS_ROW_CAPACITY],
                 LV_ALIGN_IN_RIGHT_MID,
                 0,
                 0);
    lv_obj_set_auto_realign(menu->value_labels[TASK_PARAMETERS_ROW_CAPACITY], 1);
    new_widget = lv_label_create(screen, menu->value_labels[TASK_PARAMETERS_ROW_SAFETY_TIMER]);
    /* Trickle Charge shows "OFF" or "ON" from settings +0x0b. */
    menu->value_labels[TASK_PARAMETERS_ROW_TRICKLE_CHARGE] = new_widget;
    refresh_task_parameter_value_label(TASK_PARAMETERS_ROW_TRICKLE_CHARGE);
    lv_obj_align(menu->value_labels[TASK_PARAMETERS_ROW_TRICKLE_CHARGE],
                 task_parameters_rows[TASK_PARAMETERS_ROW_TRICKLE_CHARGE],
                 LV_ALIGN_IN_RIGHT_MID,
                 0,
                 0);
    lv_obj_set_auto_realign(menu->value_labels[TASK_PARAMETERS_ROW_TRICKLE_CHARGE], 1);
    new_widget = lv_label_create(screen, menu->value_labels[TASK_PARAMETERS_ROW_SAFETY_TIMER]);
    /* Holding Voltage shows "OFF" or "ON" from settings +0x0c. */
    menu->value_labels[TASK_PARAMETERS_ROW_HOLDING_VOLTAGE] = new_widget;
    refresh_task_parameter_value_label(TASK_PARAMETERS_ROW_HOLDING_VOLTAGE);
    lv_obj_align(menu->value_labels[TASK_PARAMETERS_ROW_HOLDING_VOLTAGE],
                 task_parameters_rows[TASK_PARAMETERS_ROW_HOLDING_VOLTAGE],
                 LV_ALIGN_IN_RIGHT_MID,
                 0,
                 0);
    lv_obj_set_auto_realign(menu->value_labels[TASK_PARAMETERS_ROW_HOLDING_VOLTAGE], 1);
    /* Select the first row and wire the menu and all five rows to the same event handler. */
    lv_list_set_btn_selected(menu->list, task_parameters_rows[TASK_PARAMETERS_ROW_SAFETY_TIMER]);
    lv_page_set_anim_time(menu->list, 0);
    menu->key_target = menu->list;
    lv_obj_set_event_cb(menu->list, task_parameters_menu_event_cb);
    for (uint8_t row_index = 0; row_index < TASK_PARAMETERS_ROW_COUNT; row_index++)
    {
        lv_obj_set_event_cb((lv_obj_t*)(task_parameters_rows[row_index]), task_parameters_menu_event_cb);
    }
    return;
}

/* 0x08026494 - Choose the selected-row background and realign the nine chevron labels. */
void refresh_system_settings_menu_highlight(void)
{
    lv_obj_t*                  list         = system_setting_widgets.list;
    lv_obj_t*                  selected_row = lv_list_get_btn_selected(list);
    const system_setting_row_t row          = selected_row == NULL
                                                  ? SYSTEM_SETTING_ROW_COUNT
                                                  : (system_setting_row_t)lv_list_get_btn_index(list, selected_row);
    const bool                 task_active  = STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_ACTIVE;
    bool                       unavailable  = false;

    switch (row)
    {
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

    lv_style_t* pressed_style = &shared_menu_list_styles.pressed_row;
    pressed_style->body.main_color.full =
        unavailable ? system_setting_palette.unavailable_row_rgb565 : system_setting_palette.available_row_rgb565;
    pressed_style->body.grad_color = pressed_style->body.main_color;
    lv_list_set_style(list, LV_LIST_STYLE_BTN_PR, pressed_style);
    for (unsigned row_index = SYSTEM_SETTING_ROW_DC_INPUT_SOURCE; row_index < SYSTEM_SETTING_ROW_BACK; ++row_index)
    {
        lv_obj_align(system_setting_chevrons[row_index], system_setting_rows[row_index], LV_ALIGN_IN_RIGHT_MID, -5, 0);
    }
}

/* 0x08025744 - Build the localized Stop? confirmation dialog. */
void update_stop_confirm_dialog(lv_obj_t* parent, uint16_t accent_rgb565)
{
    const uint8_t                     language = STOCK_SECONDARY_SETTINGS.fields.language_index;
    stop_confirmation_dialog_t* const dialog   = &stop_confirmation_dialog;

    lv_style_copy(&dialog->panel_style, &lv_style_plain_color);
    dialog->panel_style.body.main_color.full   = accent_rgb565;
    dialog->panel_style.body.grad_color.full   = accent_rgb565;
    dialog->panel_style.body.opa               = LV_OPA_COVER;
    dialog->panel_style.body.radius            = 0;
    dialog->panel_style.body.border.color.full = 0xFFFFu;
    dialog->panel_style.body.border.part       = LV_BORDER_FULL;
    dialog->panel_style.body.border.width      = 2;
    dialog->panel_style.body.border.opa        = LV_OPA_COVER;

    lv_style_copy(&dialog->question_style, &lv_style_transp);
    dialog->question_style.body.main_color.full = 0x8410u;
    dialog->question_style.body.grad_color      = main_fault_icon_style.body.main_color;
    dialog->question_style.text.font            = B6NEO_MENU_FONT;
    dialog->question_style.text.color.full      = 0xFFFFu;

    lv_style_copy(&dialog->ok_style, &lv_style_plain_color);
    dialog->ok_style.body.main_color.full = 0xFFFFu;
    dialog->ok_style.body.grad_color.full = 0xFFFFu;
    dialog->ok_style.body.opa             = LV_OPA_COVER;
    dialog->ok_style.body.radius          = 5;
    dialog->ok_style.text.font            = B6NEO_LARGE_FONT;
    dialog->ok_style.text.color.full      = accent_rgb565;

    lv_style_copy(&dialog->key_icon_style, &lv_style_plain);
    dialog->key_icon_style.text.font       = B6NEO_LARGE_FONT;
    dialog->key_icon_style.text.color.full = 0xFFFFu;

    lv_obj_t* root         = lv_obj_create(parent, NULL);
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
    lv_label_set_text(dialog->key_icon_label, LV_SYMBOL_OK);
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

/* 0x08020AA4 - Dispatch to the DC dashboard when DC Power is active or its layout is latched for the current screen. */
void refresh_main_charger_readouts(void)
{
    uint16_t display_current_ma = charger_runtime_state.displayed_output_current_ma;
    uint16_t display_voltage_mv;

    if (charger_runtime_state.output_mode == CHARGER_OUTPUT_IDLE ||
        charger_runtime_state.task_status == CHARGER_TASK_STATUS_COMPLETE ||
        charger_runtime_state.task_state == BATTERY_TASK_PHASE_MEASURE_RESISTANCE)
    {
        display_current_ma = 0;
    }
    get_dashboard_pack_voltage(&display_voltage_mv);

    const uint32_t display_power_uw =
        (uint32_t)display_current_ma * display_voltage_mv + charger_session_totals.balance_power_adjustment_uw;
    /* Match the stock UDIV result when the displayed pack voltage is zero. */
    display_current_ma = display_voltage_mv ? (uint16_t)(display_power_uw / display_voltage_mv) : 0;
    charger_session_totals.displayed_power_w = display_power_uw / 1000000u;
    if (!is_dc_power_mode() && dashboard_dc_view_latched != 1)
    {
        refresh_battery_charge_dashboard(charger_runtime_state.elapsed_seconds, display_current_ma, display_voltage_mv);
    }
    else
    {
        refresh_dc_power_dashboard();
    }
}

/* 0x0801FE94 - Create six cell-voltage labels and the pack total/spread label. */
static void update_cellmonitor_screen(lv_obj_t* panel, lv_obj_t* label_template)
{
    build_cell_voltage_grid(panel, label_template, cell_monitor_cell_labels);
    cell_monitor_total_label                  = lv_label_create(panel, cell_monitor_cell_labels[0]);
    const battery_cell_readings_t* cells      = &charger_runtime_state.cells;
    double                         pack_volts = (double)(charger_runtime_state.displayed_pack_voltage_mv / 1000.0f);
    int                            spread_mv  = (int)cells->max_mv - cells->min_mv;
    lv_label_set_text_fmt(cell_monitor_total_label, "Σ: %0.2fV  Δ:%dmV", pack_volts, spread_mv);
    lv_obj_align(cell_monitor_total_label, cell_monitor_cell_labels[2], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 3);
}

/* 0x0801FAF4 - Create and seed the charging screen readouts.
 * Slot 0 is the existing voltage/current panel. The
 * periodic display
 * refresh reuses the label handles created here.
 */
static void update_charging_screen(lv_obj_t* charging_panel)

{
    lv_obj_t* voltage_current_panel;
    uint32_t  initial_energy_wh;

    voltage_current_panel = dashboard.voltage_current_panel;
    /* Voltage readout and its "V" unit. The numeric label is in slot 3. */
    dashboard.voltage_unit_label = lv_label_create(voltage_current_panel, NULL);
    lv_obj_set_style(dashboard.voltage_unit_label, &dashboard_units_style);
    lv_label_set_text(dashboard.voltage_unit_label, "V");
    lv_obj_align(dashboard.voltage_unit_label, voltage_current_panel, LV_ALIGN_IN_RIGHT_MID, -15, -11);
    dashboard.voltage_label = lv_label_create(voltage_current_panel, 0);
    lv_obj_set_style(dashboard.voltage_label, &dashboard_measurement_style);
    lv_label_set_text_fmt(dashboard.voltage_label,
                          "%02lu.%02lu",
                          initial_charging_voltage_mv / 1000,
                          initial_charging_voltage_mv % 1000);
    lv_obj_align(dashboard.voltage_label, dashboard.voltage_unit_label, LV_ALIGN_OUT_LEFT_BOTTOM, 0, 1);
    /* Current readout and its "A" unit. The numeric label is in slot 1. */
    dashboard.current_unit_label = lv_label_create(voltage_current_panel, dashboard.voltage_unit_label);
    lv_label_set_text(dashboard.current_unit_label, "A");
    lv_obj_align(dashboard.current_unit_label, voltage_current_panel, LV_ALIGN_IN_RIGHT_MID, -15, 11);
    dashboard.current_label = lv_label_create(voltage_current_panel, dashboard.voltage_label);
    lv_obj_set_style(dashboard.current_label, &dashboard_measurement_style);
    lv_label_set_text_fmt(dashboard.current_label,
                          "%02lu.%02lu",
                          initial_charging_current_ma / 1000,
                          initial_charging_current_ma % 1000);
    lv_obj_align(dashboard.current_label, dashboard.current_unit_label, LV_ALIGN_OUT_LEFT_BOTTOM, 0, 1);
    /* Accumulated charge in mAh. Setup seeds this label from the voltage word.
     * The periodic display refresh
     * supplies the actual charge reading. */
    dashboard.capacity_label = lv_label_create(charging_panel, 0);
    lv_obj_set_height(dashboard.capacity_label, 22);
    lv_obj_set_style(dashboard.capacity_label, &dashboard_measurement_style);
    lv_label_set_text_fmt(dashboard.capacity_label, "%lu", initial_charging_voltage_mv);
    lv_obj_align(dashboard.capacity_label, charging_panel, LV_ALIGN_IN_BOTTOM_LEFT, 5, -5);
    /* The "mAh" unit goes next to the accumulated charge label. */
    dashboard.capacity_unit_label = lv_label_create(charging_panel, dashboard.capacity_label);
    lv_obj_set_style(dashboard.capacity_unit_label, &dashboard_units_style);
    lv_label_set_text(dashboard.capacity_unit_label, "mAh");
    lv_obj_align(dashboard.capacity_unit_label, dashboard.capacity_label, LV_ALIGN_OUT_RIGHT_BOTTOM, 2, -2);
    /* Power in W, from the initial voltage and current words. */
    dashboard.power_label = lv_label_create(charging_panel, 0);
    lv_obj_set_height(dashboard.power_label, 22);
    lv_obj_set_style(dashboard.power_label, &dashboard_measurement_style);
    lv_label_set_text_fmt(dashboard.power_label,
                          "%lu",
                          (initial_charging_current_ma * initial_charging_voltage_mv) / 1000000);
    lv_obj_align(dashboard.power_label, charging_panel, LV_ALIGN_IN_TOP_RIGHT, -5, 10);
    /* The "W" unit goes next to the power label. */
    dashboard.power_unit_label = lv_label_create(charging_panel, dashboard.capacity_unit_label);
    lv_label_set_text(dashboard.power_unit_label, "W");
    lv_obj_align(dashboard.power_unit_label, dashboard.power_label, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, 0);
    /* Accumulated energy in Wh. Setup formats it as an integer. */
    dashboard.energy_label = lv_label_create(charging_panel, 0);
    lv_obj_set_height(dashboard.energy_label, 16);
    lv_obj_set_style(dashboard.energy_label, &dashboard_units_style);
    initial_energy_wh = (uint32_t)charger_session_totals.displayed_energy_wh;
    lv_label_set_text_fmt(dashboard.energy_label, "%luWh", initial_energy_wh);
    lv_obj_align(dashboard.energy_label, charging_panel, LV_ALIGN_IN_BOTTOM_RIGHT, -5, -17);
    /* Elapsed time starts at "00:00:00". */
    dashboard.elapsed_or_cycle_label = lv_label_create(charging_panel, 0);
    lv_label_set_text(dashboard.elapsed_or_cycle_label, "00:00:00");
    lv_obj_set_style(dashboard.elapsed_or_cycle_label, &dashboard_units_style);
    lv_obj_align(dashboard.elapsed_or_cycle_label, dashboard.energy_label, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, -2);
    lv_obj_set_auto_realign(dashboard.elapsed_or_cycle_label, 1);
    lv_obj_set_auto_realign(dashboard.current_label, 1);
    lv_obj_set_auto_realign(dashboard.voltage_label, 1);
    lv_obj_set_auto_realign(dashboard.capacity_label, 1);
    lv_obj_set_auto_realign(dashboard.power_label, 1);
    lv_obj_set_auto_realign(dashboard.energy_label, 1);
    /* Localized status text. The English entry is "Rest" and starts hidden. */
    dashboard.status_label = lv_label_create(charging_panel, 0);
    lv_obj_set_style(dashboard.status_label, &dashboard_status_style);
    lv_label_set_text(dashboard.status_label, dashboard_rest_status[STOCK_SECONDARY_SETTINGS.fields.language_index]);
    lv_obj_align(dashboard.status_label, voltage_current_panel, LV_ALIGN_IN_RIGHT_MID, -15, 0);
    lv_obj_set_hidden(dashboard.status_label, 1);
    /* Rest countdown starts blank and hidden. */
    rest_countdown_label = lv_label_create(charging_panel, 0);
    lv_obj_set_style(rest_countdown_label, &dashboard_units_style);
    lv_label_set_text(rest_countdown_label, "");
    lv_obj_align(rest_countdown_label, dashboard.status_label, LV_ALIGN_OUT_BOTTOM_LEFT, 0, -8);
    lv_obj_set_hidden(rest_countdown_label, 1);
    return;
}

/* Refresh the battery task dashboard. The Done status replaces both large readouts. */
static void
refresh_battery_charge_dashboard(uint32_t elapsed_seconds, uint16_t display_current_ma, uint16_t display_voltage_mv)

{
    uint8_t             task_mode;
    battery_chemistry_t chemistry;

    chemistry = STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
    task_mode = STOCK_PRIMARY_SETTINGS.fields.task.task_mode;
    refresh_dashboard_battery_gauge(dashboard_charge_percent, charger_runtime_state.output_mode);
    if (charger_runtime_state.task_status < CHARGER_TASK_STATUS_COMPLETE)
    {
        lv_label_set_text_fmt(dashboard.current_label, "%0.2f", display_current_ma / 1000.0f);
        lv_label_set_text_fmt(dashboard.voltage_label, "%0.2f", display_voltage_mv / 1000.0f);
        lv_obj_align(dashboard.current_label, dashboard.current_unit_label, LV_ALIGN_OUT_LEFT_BOTTOM, -2, 4);
        lv_obj_align(dashboard.voltage_label, dashboard.voltage_unit_label, LV_ALIGN_OUT_LEFT_BOTTOM, -2, 4);
        lv_obj_set_hidden(dashboard.current_label, 0);
        lv_obj_set_hidden(dashboard.voltage_label, 0);
        lv_obj_set_hidden(dashboard.current_unit_label, 0);
        lv_obj_set_hidden(dashboard.voltage_unit_label, 0);
        lv_obj_set_hidden(dashboard.status_label, 1);
        lv_obj_set_hidden(rest_countdown_label, 1);
        const bool    nickel_chemistry = chemistry == BATTERY_CHEMISTRY_NIMH || chemistry == BATTERY_CHEMISTRY_NICD;
        const bool    has_rest_phase   = task_mode == NICKEL_TASK_REPEAK ||
                                         task_mode == NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE ||
                                         task_mode == NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE;
        const uint8_t task_state       = charger_runtime_state.task_state;
        if (nickel_chemistry && has_rest_phase &&
            (task_state == NICKEL_WAIT_AFTER_CHARGE || task_state == NICKEL_WAIT_AFTER_DISCHARGE))
        {
            lv_obj_set_hidden(dashboard.current_label, 1);
            lv_obj_set_hidden(dashboard.voltage_label, 1);
            lv_obj_set_hidden(dashboard.current_unit_label, 1);
            lv_obj_set_hidden(dashboard.voltage_unit_label, 1);
            lv_obj_set_hidden(dashboard.status_label, 0);
            if (STOCK_SECONDARY_SETTINGS.fields.language_index < UI_LANGUAGE_RUSSIAN)
            {
                lv_obj_align(dashboard.status_label, dashboard.voltage_current_panel, LV_ALIGN_IN_RIGHT_MID, -15, -2);
                lv_label_set_text(dashboard.status_label,
                                  dashboard_rest_status[STOCK_SECONDARY_SETTINGS.fields.language_index]);
            }
            else if (STOCK_SECONDARY_SETTINGS.fields.language_index == UI_LANGUAGE_RUSSIAN)
            {
                lv_obj_align(dashboard.status_label, dashboard.voltage_current_panel, LV_ALIGN_IN_RIGHT_MID, -4, -2);
                lv_label_set_text(dashboard.status_label,
                                  dashboard_rest_status[STOCK_SECONDARY_SETTINGS.fields.language_index]);
            }
            lv_obj_set_hidden(rest_countdown_label, 0);
            const int32_t remaining_rest_seconds = STOCK_PRIMARY_SETTINGS.fields.cycle_delay_minutes * 60 -
                                                   charger_runtime_state.nickel_rest_elapsed_seconds;
            lv_label_set_text_fmt(rest_countdown_label,
                                  "%02d:%02d",
                                  (int)(remaining_rest_seconds / 60),
                                  (int)(remaining_rest_seconds % 60));
        }
    }
    /* Terminal display state. Hide the V and A numbers and their unit labels.
     * Show the localized Done label in
     * slot 10 in their place.
     * The footer values and task header continue through the common update below. */
    else
    {
        lv_obj_set_hidden(dashboard.current_label, 1);
        lv_obj_set_hidden(dashboard.voltage_label, 1);
        lv_obj_set_hidden(dashboard.current_unit_label, 1);
        lv_obj_set_hidden(dashboard.voltage_unit_label, 1);
        lv_obj_set_hidden(dashboard.status_label, 0);
        if (STOCK_SECONDARY_SETTINGS.fields.language_index < UI_LANGUAGE_RUSSIAN)
        {
            lv_obj_align(dashboard.status_label, dashboard.voltage_current_panel, LV_ALIGN_IN_RIGHT_MID, -15, 0);
            lv_label_set_text(dashboard.status_label,
                              dashboard_done_status[STOCK_SECONDARY_SETTINGS.fields.language_index]);
        }
        else if (STOCK_SECONDARY_SETTINGS.fields.language_index == UI_LANGUAGE_RUSSIAN)
        {
            lv_obj_align(dashboard.status_label, dashboard.voltage_current_panel, LV_ALIGN_IN_RIGHT_MID, -8, 0);
            lv_obj_set_style(dashboard.status_label, &dashboard_units_style);
            lv_label_set_text(dashboard.status_label,
                              dashboard_done_status[STOCK_SECONDARY_SETTINGS.fields.language_index]);
        }
        lv_obj_set_hidden(rest_countdown_label, 1);
    }
    lv_label_set_text_fmt(dashboard.capacity_label, "%d", charger_runtime_state.displayed_capacity_mah);
    lv_obj_align(dashboard.capacity_unit_label, dashboard.capacity_label, LV_ALIGN_OUT_RIGHT_BOTTOM, 2, -2);
    lv_label_set_text_fmt(dashboard.power_label, "%d", (int)charger_session_totals.displayed_power_w);
    lv_label_set_text_fmt(dashboard.energy_label, "%0.1fWh", charger_session_totals.displayed_energy_wh);
    if (dashboard_show_cycle_count == 0)
    {
        lv_label_set_text_fmt(dashboard.elapsed_or_cycle_label,
                              "%02lu:%02lu:%02lu",
                              (unsigned long)(elapsed_seconds / 3600),
                              (unsigned long)(elapsed_seconds % 3600 / 60),
                              (unsigned long)(elapsed_seconds % 60));
    }
    else
    {
        lv_label_set_text_fmt(dashboard.elapsed_or_cycle_label,
                              "Cycle:%d--%d",
                              STOCK_PRIMARY_SETTINGS.fields.cycle_count,
                              charger_runtime_state.completed_nickel_cycles);
    }

    lv_label_set_text_fmt(dashboard_title_label,
                          "%s/%dS/%s",
                          battery_type_names[STOCK_PRIMARY_SETTINGS.fields.task.chemistry],
                          STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells,
                          get_task_mode_label(STOCK_SECONDARY_SETTINGS.fields.language_index,
                                              STOCK_PRIMARY_SETTINGS.fields.task.chemistry,
                                              STOCK_PRIMARY_SETTINGS.fields.task.task_mode));
    fit_dashboard_title(false);
    return;
}

static void refresh_dashboard_battery_gauge(uint8_t charge_percent, charger_output_mode_t output_mode)

{
    battery_gauge.blink_visible =
        STOCK_PRIMARY_SETTINGS.fields.task.chemistry > BATTERY_CHEMISTRY_LIHV || !battery_gauge.blink_visible;
    if (output_mode != CHARGER_OUTPUT_IDLE)
    {
        if (output_mode == CHARGER_OUTPUT_CHARGE)
        {
            set_dashboard_battery_gauge_colors(0xFFFFu);
        }
        else if (output_mode == CHARGER_OUTPUT_DISCHARGE)
        {
            set_dashboard_battery_gauge_colors(0xF800u);
        }
    }
    if (charge_percent == 0)
    {
        set_battery_gauge_bar_opacity(1, LV_OPA_TRANSP);
        set_battery_gauge_bar_opacity(2, LV_OPA_TRANSP);
        set_battery_gauge_bar_opacity(0, LV_OPA_TRANSP);
        if (output_mode == CHARGER_OUTPUT_IDLE)
        {
            set_battery_gauge_bar_opacity(3, LV_OPA_TRANSP);
        }
        else if (!battery_gauge.blink_visible)
        {
            set_battery_gauge_bar_opacity(3, LV_OPA_TRANSP);
        }
        else
        {
            set_battery_gauge_bar_opacity(3, LV_OPA_COVER);
        }
    }
    else if (charge_percent <= 25)
    {
        set_battery_gauge_bar_opacity(1, LV_OPA_TRANSP);
        set_battery_gauge_bar_opacity(2, LV_OPA_TRANSP);
        set_battery_gauge_bar_opacity(0, LV_OPA_TRANSP);
        if (output_mode == CHARGER_OUTPUT_IDLE)
        {
            set_battery_gauge_bar_opacity(3, LV_OPA_COVER);
        }
        else if (!battery_gauge.blink_visible)
        {
            set_battery_gauge_bar_opacity(3, LV_OPA_TRANSP);
        }
        else
        {
            set_battery_gauge_bar_opacity(3, LV_OPA_COVER);
        }
    }
    else if (charge_percent <= 50)
    {
        set_battery_gauge_bar_opacity(3, LV_OPA_COVER);
        set_battery_gauge_bar_opacity(1, LV_OPA_TRANSP);
        set_battery_gauge_bar_opacity(0, LV_OPA_TRANSP);
        if (output_mode == CHARGER_OUTPUT_IDLE)
        {
            set_battery_gauge_bar_opacity(2, LV_OPA_COVER);
        }
        else if (!battery_gauge.blink_visible)
        {
            set_battery_gauge_bar_opacity(2, LV_OPA_TRANSP);
        }
        else
        {
            set_battery_gauge_bar_opacity(2, LV_OPA_COVER);
        }
    }
    else if (charge_percent <= 75)
    {
        set_battery_gauge_bar_opacity(2, LV_OPA_COVER);
        set_battery_gauge_bar_opacity(3, LV_OPA_COVER);
        set_battery_gauge_bar_opacity(0, LV_OPA_TRANSP);
        if (output_mode == CHARGER_OUTPUT_IDLE)
        {
            set_battery_gauge_bar_opacity(1, LV_OPA_COVER);
        }
        else if (!battery_gauge.blink_visible)
        {
            set_battery_gauge_bar_opacity(1, LV_OPA_TRANSP);
        }
        else
        {
            set_battery_gauge_bar_opacity(1, LV_OPA_COVER);
        }
    }
    else if (charge_percent <= 100)
    {
        set_battery_gauge_bar_opacity(3, LV_OPA_COVER);
        set_battery_gauge_bar_opacity(2, LV_OPA_COVER);
        set_battery_gauge_bar_opacity(1, LV_OPA_COVER);
        if (output_mode == CHARGER_OUTPUT_IDLE)
        {
            set_battery_gauge_bar_opacity(0, LV_OPA_COVER);
        }
        else if (charger_runtime_state.task_status == CHARGER_TASK_STATUS_COMPLETE)
        {
            set_battery_gauge_bar_opacity(0, LV_OPA_COVER);
        }
        else if (!battery_gauge.blink_visible)
        {
            set_battery_gauge_bar_opacity(0, LV_OPA_TRANSP);
        }
        else
        {
            set_battery_gauge_bar_opacity(0, LV_OPA_COVER);
        }
    }
    return;
}

void update_charge_setting_row_visibility(void)

{
    const battery_chemistry_t chemistry = STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
    const uint8_t             task_mode = STOCK_PRIMARY_SETTINGS.fields.task.task_mode;
    for (unsigned row_index = CHARGE_SETTING_ROW_CYCLE_COUNT; row_index <= CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF;
         ++row_index)
    {
        charge_setting_row_visible[row_index] = 0;
    }
    if (chemistry <= BATTERY_CHEMISTRY_LIHV)
    {
        if (task_mode != LITHIUM_TASK_DISCHARGE)
        {
            charge_setting_row_visible[CHARGE_SETTING_ROW_CHARGE_CURRENT] = 1;
        }
        if ((task_mode == LITHIUM_TASK_STORAGE) || (task_mode == LITHIUM_TASK_DISCHARGE))
        {
            charge_setting_row_visible[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] = 1;
        }
    }
    else if (chemistry < BATTERY_CHEMISTRY_LEAD_ACID)
    {
        if (task_mode != NICKEL_TASK_DISCHARGE)
        {
            charge_setting_row_visible[CHARGE_SETTING_ROW_CHARGE_CURRENT] = 1;
        }
        if (((task_mode == NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE) ||
             (task_mode == NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE)) ||
            (task_mode == NICKEL_TASK_DISCHARGE))
        {
            charge_setting_row_visible[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] = 1;
        }
        if ((task_mode == NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE) ||
            (task_mode == NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE))
        {
            charge_setting_row_visible[CHARGE_SETTING_ROW_CYCLE_COUNT] = 1;
        }
        if (((task_mode == NICKEL_TASK_REPEAK) || (task_mode == NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE)) ||
            (task_mode == NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE))
        {
            charge_setting_row_visible[CHARGE_SETTING_ROW_CYCLE_DELAY] = 1;
        }
        charge_setting_row_visible[CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF] = 0;
    }
    else if (task_mode == LEAD_ACID_TASK_DISCHARGE)
    {
        charge_setting_row_visible[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] = 1;
    }
    else
    {
        charge_setting_row_visible[CHARGE_SETTING_ROW_CHARGE_CURRENT] = 1;
    }
    return;
}

/* Update the six values and pack summary on Cell Voltage or Batt IR.
 * This path updates the text. The cell labels
 * keep the styles assigned by update_cellmonitor_screen.
 * The discharge resistors are driven by the separate cell
 * bleed mask at 0x200000A4. */
static void refresh_cell_voltage_or_ir_values(uint16_t displayed_pack_mv)
{
    const charger_runtime_measurements_t* runtime            = &charger_runtime_state;
    unsigned int                          visible_cell_count = STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells;
    if (cell_monitor_page >= CELL_MONITOR_INPUT_SUPPLY || runtime->balance_connected != 1)
    {
        visible_cell_count = 0;
    }
    for (unsigned int cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; ++cell_index)
    {
        lv_obj_t* label = cell_monitor_cell_labels[cell_index];
        if (cell_index >= visible_cell_count)
        {
            lv_label_set_text(label, "  ");
        }
        else if (cell_monitor_page == CELL_MONITOR_VALUES_SECONDARY)
        {
            lv_label_set_text_fmt(label,
                                  "%s %03d",
                                  cell_number_text[cell_index],
                                  (int)runtime->cell_resistance_mohm[cell_index]);
        }
        else
        {
            double cell_volts = (double)(runtime->cells.displayed_mv[cell_index] / 1000.0f);
            lv_label_set_text_fmt(label, "%s %0.3f", cell_number_text[cell_index], cell_volts);
        }
    }

    if (cell_monitor_page == CELL_MONITOR_VALUES_SECONDARY)
    {
        lv_label_set_text_fmt(cell_monitor_total_label, "Σ: %dmΩ", (int)runtime->pack_resistance_mohm);
    }
    else if (cell_monitor_page == CELL_MONITOR_VALUES_PRIMARY)
    {
        int    spread_mv  = (int)runtime->cells.max_mv - runtime->cells.min_mv;
        double pack_volts = (double)(displayed_pack_mv / 1000.0f);
        lv_label_set_text_fmt(cell_monitor_total_label, "Σ: %0.2fV  Δ:%dmV", pack_volts, spread_mv);
    }
    else
    {
        lv_label_set_text(cell_monitor_total_label, "  ");
    }
}

/* 0x0800F888 - Display the stored voltage references in volts for cells or the output port. */
void refresh_voltage_calibration_reference_readouts(void)
{
    if (charger_runtime_state.voltage_calibration_mode == VOLTAGE_CALIBRATION_CELLS)
    {
        const uint8_t series_cells = STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells;
        for (unsigned cell = 0; cell < series_cells && cell < B6NEO_MAX_BALANCE_CELLS; ++cell)
        {
            lv_label_set_text_fmt(voltage_reference_labels[cell],
                                  "%s %0.3f",
                                  cell_number_text[cell],
                                  voltage_calibration_editor.reference_mv[cell] / 1000.0f);
        }
    }
    else if (charger_runtime_state.voltage_calibration_mode == VOLTAGE_CALIBRATION_PACK)
    {
        lv_label_set_text_fmt(voltage_reference_labels[VOLTAGE_CALIBRATION_PACK_INDEX],
                              "Σ: %0.3fV",
                              voltage_calibration_editor.reference_mv[VOLTAGE_CALIBRATION_PACK_INDEX] / 1000.0f);
    }
}

void update_condition_preset_label_color(void)
{
    const battery_task_settings_prefix_t* task = &STOCK_PRIMARY_SETTINGS.fields.task;
    const bool                            warn = charge_condition_warning_required(task->chemistry, task->task_mode);

    /* Stock RGB565 values at 0x080584D8: warning red, normal white. */
    condition_value_label_style.text.color.full = warn ? 0xF800u : 0xFFFFu;
}

/* 0x08012B04 - Refresh the alternate Cell Monitor layout with measured cell values or the input supply readout. */
static void refresh_cell_monitor_measurements_or_input_view(void)

{
    unsigned widget_index;
    uint16_t display_pack_mv;
    get_dashboard_pack_voltage(&display_pack_mv);
    refresh_cell_voltage_or_ir_values(display_pack_mv);
    if (cell_monitor_page < CELL_MONITOR_INPUT_SUPPLY)
    {
        const uint8_t       language_index = STOCK_SECONDARY_SETTINGS.fields.language_index;
        const ui_language_t language       = language_index < UI_LANGUAGE_COUNT ? language_index : UI_LANGUAGE_ENGLISH;
        lv_label_set_text(cell_monitor_header.title_label, cell_monitor_titles[language][cell_monitor_page]);
        lv_label_set_text(cell_monitor_header.units_label,
                          cell_monitor_page == CELL_MONITOR_VALUES_PRIMARY ? "V" : "mΩ");
        lv_obj_align(cell_monitor_header.units_label, cell_monitor_header.panel, LV_ALIGN_IN_RIGHT_MID, -10, 0);
        for (widget_index = 0; widget_index < CELL_MONITOR_SUPPLY_ROW_COUNT; widget_index = widget_index + 1 & 0xff)
        {
            lv_label_set_text(cell_monitor_input_captions[widget_index], " ");
            lv_label_set_text(cell_monitor_input_values[widget_index], " ");
        }
    }
    else if (cell_monitor_page == CELL_MONITOR_INPUT_SUPPLY)
    {
        lv_label_set_text(cell_monitor_header.units_label, " ");
        if (usb_pd_source_active == 0)
        {
            lv_label_set_text_fmt(cell_monitor_header.title_label,
                                  "DC %s",
                                  input_source_caption[STOCK_SECONDARY_SETTINGS.fields.language_index]);
            lv_label_set_text_fmt(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY],
                                  "%s",
                                  dc_power_voltage_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
            lv_label_set_text_fmt(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_SECONDARY],
                                  "%s",
                                  input_cutoff_caption[STOCK_SECONDARY_SETTINGS.fields.language_index]);
            lv_label_set_text(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_CURRENT], " ");
            lv_label_set_text_fmt(cell_monitor_input_values[CELL_MONITOR_SUPPLY_PRIMARY],
                                  "%0.2fV",
                                  (double)charger_input_state.input_voltage_mv / 1000.0);
            lv_label_set_text_fmt(cell_monitor_input_values[CELL_MONITOR_SUPPLY_SECONDARY],
                                  "%0.2fV",
                                  (double)STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv / 1000.0);
            lv_label_set_text(cell_monitor_input_values[CELL_MONITOR_SUPPLY_CURRENT], " ");
        }
        else
        {
            if (STOCK_SECONDARY_SETTINGS.fields.language_index == UI_LANGUAGE_JAPANESE)
            {
                lv_label_set_text_fmt(cell_monitor_header.title_label, "USB-C PD:");
            }
            else
            {
                lv_label_set_text_fmt(cell_monitor_header.title_label,
                                      "USB-C PD %s",
                                      input_source_caption[STOCK_SECONDARY_SETTINGS.fields.language_index]);
            }
            refresh_usb_pd_contract_display();
        }
    }
    if (((input_transition_state == INPUT_TRANSITION_UNOBSERVED) ||
         (input_transition_state == INPUT_TRANSITION_MAIN_SUPPLY_PRESENT)) &&
        ((charger_input_state.fault_code != CHARGER_FAULT_NONE ||
          (charger_control_state.fault_code != CHARGER_FAULT_NONE))))
    {
        return_from_cell_monitor();
    }
    if ((charger_runtime_state.task_status == CHARGER_TASK_STATUS_STOPPED) && (cell_monitor_error_exit_latched == 0))
    {
        return_from_cell_monitor();
        cell_monitor_error_exit_latched = 1;
    }
    if ((charger_runtime_state.task_status != CHARGER_TASK_STATUS_STOPPED) && (cell_monitor_error_exit_latched == 1))
    {
        cell_monitor_error_exit_latched = 0;
    }
    return;
}

/* 0x08012D58 - Refresh the Cell Monitor layout with five charge/discharge cycle slots or the input supply readout. */
static void refresh_cell_monitor_cycle_or_input_view(void)

{
    unsigned cycle_number;
    unsigned history_slot;
    unsigned charge_seconds;
    unsigned discharge_seconds;
    float    measured_input_volts;
    float    input_cutoff_volts;

    const uint8_t task_mode = STOCK_PRIMARY_SETTINGS.fields.task.task_mode;
    const bool    shows_cycle_history =
        task_mode == NICKEL_TASK_CYCLE_CHARGE_THEN_DISCHARGE || task_mode == NICKEL_TASK_CYCLE_DISCHARGE_THEN_CHARGE;

    /* Page 0 shows capacity and page 1 shows time for Cycle-C-D or Cycle-D-C.
     * Settings +0x14 holds the cycle
     * count. Blank unused rows through slot 5. */
    if (cell_monitor_page == CELL_MONITOR_VALUES_PRIMARY)
    {
        if (shows_cycle_history)
        {
            lv_label_set_text(cell_monitor_header.units_label, "mAh");
            for (cycle_number = 1; cycle_number < 6; cycle_number = cycle_number + 1 & 0xff)
            {
                if (STOCK_PRIMARY_SETTINGS.fields.cycle_count < cycle_number)
                {
                    lv_label_set_text(cell_monitor_charge_cycle_labels[(cycle_number - 1)], " ");
                    lv_label_set_text(cell_monitor_discharge_cycle_labels[(cycle_number - 1)], " ");
                }
                else
                {
                    lv_label_set_text_fmt(cell_monitor_charge_cycle_labels[(cycle_number - 1)],
                                          "C%d  %d",
                                          cycle_number,
                                          nickel_cycle_history.charge_capacity_mah[cycle_number - 1]);
                    lv_label_set_text_fmt(cell_monitor_discharge_cycle_labels[(cycle_number - 1)],
                                          "D%d  %d",
                                          cycle_number,
                                          nickel_cycle_history.discharge_capacity_mah[cycle_number - 1]);
                }
            }
        }
    }
    else if (cell_monitor_page == CELL_MONITOR_VALUES_SECONDARY)
    {
        if (shows_cycle_history)
        {
            lv_label_set_text(cell_monitor_header.units_label, "HH:MM");
            for (cycle_number = 1; cycle_number < 6; cycle_number = cycle_number + 1 & 0xff)
            {
                if (STOCK_PRIMARY_SETTINGS.fields.cycle_count < cycle_number)
                {
                    lv_label_set_text(cell_monitor_charge_cycle_labels[(cycle_number - 1)], " ");
                    lv_label_set_text(cell_monitor_discharge_cycle_labels[(cycle_number - 1)], " ");
                }
                else
                {
                    history_slot   = cycle_number - 1;
                    charge_seconds = nickel_cycle_history.charge_seconds[history_slot];
                    lv_label_set_text_fmt(cell_monitor_charge_cycle_labels[history_slot],
                                          "C%d  %02d:%02d",
                                          cycle_number,
                                          charge_seconds / 3600,
                                          (charge_seconds % 3600) / 60);
                    discharge_seconds = nickel_cycle_history.discharge_seconds[history_slot];
                    lv_label_set_text_fmt(cell_monitor_discharge_cycle_labels[history_slot],
                                          "D%d  %02d:%02d",
                                          cycle_number,
                                          discharge_seconds / 3600,
                                          (discharge_seconds % 3600) / 60);
                }
            }
        }
    }
    else
    {
        lv_label_set_text(cell_monitor_header.units_label, " ");
        /* Input page. DC shows Voltage and Cut off. USB-C shows the negotiated
         * power, voltage and current via
         * refresh_usb_pd_contract_display. */
        if (usb_pd_source_active == 0)
        {
            lv_label_set_text_fmt(cell_monitor_header.title_label,
                                  "DC %s",
                                  input_source_caption[STOCK_SECONDARY_SETTINGS.fields.language_index]);
            lv_label_set_text_fmt(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_PRIMARY],
                                  "%s",
                                  dc_power_voltage_row_titles[STOCK_SECONDARY_SETTINGS.fields.language_index]);
            lv_label_set_text_fmt(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_SECONDARY],
                                  "%s",
                                  input_cutoff_caption[STOCK_SECONDARY_SETTINGS.fields.language_index]);
            lv_label_set_text(cell_monitor_input_captions[CELL_MONITOR_SUPPLY_CURRENT], " ");
            /* PA5/IN5 input measurement and the saved DC low-voltage cutoff. */
            measured_input_volts = charger_input_state.input_voltage_mv / 1000.0f;
            lv_label_set_text_fmt(cell_monitor_input_values[CELL_MONITOR_SUPPLY_PRIMARY],
                                  "%0.2fV",
                                  (double)measured_input_volts);
            input_cutoff_volts = STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv / 1000.0f;
            lv_label_set_text_fmt(cell_monitor_input_values[CELL_MONITOR_SUPPLY_SECONDARY],
                                  "%0.2fV",
                                  (double)input_cutoff_volts);
            lv_label_set_text(cell_monitor_input_values[CELL_MONITOR_SUPPLY_CURRENT], " ");
        }
        else
        {
            if (STOCK_SECONDARY_SETTINGS.fields.language_index == UI_LANGUAGE_JAPANESE)
            {
                lv_label_set_text_fmt(cell_monitor_header.title_label, "USB-C PD:");
            }
            else
            {
                lv_label_set_text_fmt(cell_monitor_header.title_label,
                                      "USB-C PD %s",
                                      input_source_caption[STOCK_SECONDARY_SETTINGS.fields.language_index]);
            }
            refresh_usb_pd_contract_display();
        }
        for (cycle_number = 0; cycle_number < 5; cycle_number = cycle_number + 1 & 0xff)
        {
            lv_label_set_text(cell_monitor_charge_cycle_labels[cycle_number], "");
            lv_label_set_text(cell_monitor_discharge_cycle_labels[cycle_number], "");
        }
    }
    /* Exit back to screen 1 on a qualifying input fault. Runtime +1 ==
     * 0xFE also requests exit once per error
     * using the latch below. */
    if (((input_transition_state == INPUT_TRANSITION_UNOBSERVED) ||
         (input_transition_state == INPUT_TRANSITION_MAIN_SUPPLY_PRESENT)) &&
        ((charger_input_state.fault_code != CHARGER_FAULT_NONE ||
          (charger_control_state.fault_code != CHARGER_FAULT_NONE))))
    {
        return_from_cell_monitor();
    }
    if ((charger_runtime_state.task_status == CHARGER_TASK_STATUS_STOPPED) && (cell_monitor_error_exit_latched == 0))
    {
        return_from_cell_monitor();
        cell_monitor_error_exit_latched = 1;
    }
    if ((charger_runtime_state.task_status != CHARGER_TASK_STATUS_STOPPED) && (cell_monitor_error_exit_latched == 1))
    {
        cell_monitor_error_exit_latched = 0;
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
static void refresh_voltage_calibration_screen(void)
{
    const calibration_workflow_t status_snapshot = calibration_workflow;
    refresh_voltage_calibration_reference_readouts();
    refresh_voltage_calibration_selection_styles();
    lv_obj_align(voltage_calibration_header.mode_label,
                 voltage_calibration_header.panel,
                 LV_ALIGN_IN_RIGHT_MID,
                 -10,
                 0);
    if (last_displayed_voltage_calibration.step == status_snapshot.step &&
        last_displayed_voltage_calibration.status == status_snapshot.status &&
        last_displayed_voltage_calibration.mode == status_snapshot.mode)
    {
        return;
    }
    last_displayed_voltage_calibration = status_snapshot;

    lv_obj_t* status_label = voltage_calibration_status_label;
    if (status_snapshot.status >= CALIBRATION_STATUS_CELL_INPUT_RANGE)
    {
        voltage_calibration_status_style.text.color = LV_COLOR_RED;
        lv_obj_refresh_style(status_label);
        /* The stock readback failure has status 17 and displays <C17>. */
        lv_label_set_text_fmt(status_label, "<C%02d>", status_snapshot.status);
        lv_label_set_anim_speed(status_label, CALIBRATION_STATUS_SCROLL_SPEED);
        voltage_calibration_editor.editing_value = false;
    }
    else if (status_snapshot.status == CALIBRATION_STATUS_SUCCESS)
    {
        voltage_calibration_status_style.text.color = LV_COLOR_WHITE;
        lv_obj_refresh_style(status_label);
        lv_label_set_text(status_label, "< SUCCESS >");
        voltage_calibration_editor.editing_value = false;
    }
    else if (status_snapshot.mode == CALIBRATION_MODE_IDLE)
    {
        voltage_calibration_status_style.text.color = LV_COLOR_WHITE;
        lv_obj_refresh_style(status_label);
        lv_label_set_text(status_label, "< Stop >");
    }
}

/* 0x080134B8 - Refresh screen 9 in manual Debug mode. Highlight the selected output control in red. */
static void update_output_debug_screen(void)
{
    enum
    {
        DEBUG_VOLTAGE_ROW = 0,
        DEBUG_CURRENT_ROW,
        DEBUG_FIRST_CONTROL_ROW,
    };
    _Static_assert(DEBUG_FIRST_CONTROL_ROW + OUTPUT_DEBUG_CONTROL_COUNT == CALIBRATION_DIAGNOSTIC_ROW_COUNT,
                   "Debug controls must fill the diagnostics rows");

    lv_obj_t**  rows         = calibration_display.rows;
    const float input_volts  = charger_input_state.input_voltage_mv / 1000.0f;
    const float output_volts = charger_runtime_state.output_voltage_mv / 1000.0f;
    const float output_amps  = charger_runtime_state.displayed_output_current_ma / 1000.0f;
    lv_label_set_text(calibration_display.title, "Debug");
    lv_label_set_text_fmt(rows[DEBUG_VOLTAGE_ROW], "Vi:%0.2fV  Vo:%0.2fV", (double)input_volts, (double)output_volts);
    lv_label_set_text_fmt(rows[DEBUG_CURRENT_ROW], "Co:%0.2fA", (double)output_amps);
    lv_label_set_text_fmt(rows[DEBUG_FIRST_CONTROL_ROW + OUTPUT_DEBUG_BUCK_COMPARE],
                          "Bu:%4d",
                          output_debug.buck_compare_ticks);
    lv_label_set_text_fmt(rows[DEBUG_FIRST_CONTROL_ROW + OUTPUT_DEBUG_BOOST_COMPARE],
                          "Bo:%4d",
                          output_debug.boost_compare_ticks);
    lv_label_set_text_fmt(rows[DEBUG_FIRST_CONTROL_ROW + OUTPUT_DEBUG_VOLTAGE_SETPOINT],
                          "Set_Volt:%5dmV",
                          output_debug.voltage_setpoint_mv);
    lv_label_set_text_fmt(rows[DEBUG_FIRST_CONTROL_ROW + OUTPUT_DEBUG_PWM_ENABLE],
                          "PWM_en:%s",
                          output_debug.pwm_enabled ? "ON" : "OFF");
    lv_label_set_text_fmt(rows[DEBUG_FIRST_CONTROL_ROW + OUTPUT_DEBUG_RELAY_ENABLE],
                          "Rel_en:%s",
                          output_debug.relay_enabled ? "ON" : "OFF");

    charger_fault_code_t fault = charger_input_state.fault_code;
    if (fault == CHARGER_FAULT_NONE)
    {
        fault = charger_control_state.fault_code;
    }
    lv_label_set_text(calibration_display.status, get_charger_fault_message(fault));

    const unsigned selected = output_debug.selected_control;
    if (selected >= OUTPUT_DEBUG_CONTROL_COUNT)
    {
        return;
    }
    const unsigned selected_row = DEBUG_FIRST_CONTROL_ROW + selected;
    const unsigned previous_row =
        DEBUG_FIRST_CONTROL_ROW + (selected + OUTPUT_DEBUG_CONTROL_COUNT - 1) % OUTPUT_DEBUG_CONTROL_COUNT;
    calibration_display.row_styles[selected_row].text.color = LV_COLOR_RED;
    calibration_display.row_styles[previous_row].text.color = LV_COLOR_WHITE;
    lv_obj_refresh_style(rows[selected_row]);
    lv_obj_refresh_style(rows[previous_row]);
    if (selected == OUTPUT_DEBUG_PWM_ENABLE || selected == OUTPUT_DEBUG_RELAY_ENABLE)
    {
        lv_obj_align(rows[DEBUG_FIRST_CONTROL_ROW + OUTPUT_DEBUG_RELAY_ENABLE],
                     rows[DEBUG_FIRST_CONTROL_ROW + OUTPUT_DEBUG_PWM_ENABLE],
                     LV_ALIGN_OUT_RIGHT_MID,
                     5,
                     0);
    }
}

/* 0x080196A0 - Create and seed the calibration diagnostics labels. */
static void update_calibdiag_screen(lv_obj_t* diagnostic_panel)

{
    lv_obj_t**        rows              = calibration_display.rows;
    const uint16_t*   cells_mv          = charger_runtime_state.cells.measured_mv;
    lv_style_t* const base_label_style  = &calibration_display.measurements_style;
    lv_style_t* const relay_label_style = &calibration_display.row_styles[6];
    for (unsigned row = 2; row < CALIBRATION_DIAGNOSTIC_ROW_COUNT; ++row)
    {
        lv_style_copy(&calibration_display.row_styles[row], base_label_style);
    }

    rows[0] = lv_label_create(diagnostic_panel, NULL);
    lv_obj_set_style(rows[0], base_label_style);
    lv_label_set_text_fmt(rows[0],
                          "Vi:%05dmV  Vo:%05dmV",
                          charger_input_state.input_voltage_mv,
                          charger_runtime_state.output_voltage_mv);
    lv_label_set_align(rows[0], LV_LABEL_ALIGN_LEFT);
    lv_obj_align(rows[0], diagnostic_panel, LV_ALIGN_IN_TOP_LEFT, 2, 0);

    rows[1] = lv_label_create(diagnostic_panel, NULL);
    lv_obj_set_style(rows[1], base_label_style);
    lv_label_set_align(rows[1], LV_LABEL_ALIGN_LEFT);
    lv_label_set_text_fmt(rows[1],
                          "1:%04dmV 2:%04dmV\n3:%04dmV 4:%04dmV\n5:%04dmV 6:%04dmV",
                          cells_mv[0],
                          cells_mv[1],
                          cells_mv[2],
                          cells_mv[3],
                          cells_mv[4],
                          cells_mv[5]);
    lv_obj_align(rows[1], rows[0], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);
    lv_obj_set_auto_realign(rows[1], true);

    rows[2] = lv_label_create(diagnostic_panel, rows[1]);
    lv_obj_set_style(rows[2], &calibration_display.row_styles[2]);
    lv_label_set_text_fmt(rows[2],
                          "Co:%dmA \nmidC:%dmA",
                          charger_runtime_state.charge_current_ma,
                          charger_runtime_state.charge_current_ma);
    lv_label_set_align(rows[2], LV_LABEL_ALIGN_LEFT);
    lv_obj_align(rows[2], rows[1], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);

    /* The manual PWM view fills the remaining rows with control readouts. */
    for (unsigned row = 3; row < 6; ++row)
    {
        rows[row] = lv_label_create(diagnostic_panel, rows[1]);
        lv_obj_set_style(rows[row], &calibration_display.row_styles[row]);
        lv_label_set_text(rows[row], "");
        lv_label_set_align(rows[row], LV_LABEL_ALIGN_LEFT);
        lv_obj_align(rows[row], rows[row - 1], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);
    }
    rows[6] = lv_label_create(diagnostic_panel, rows[1]);
    lv_obj_set_style(rows[6], relay_label_style);
    lv_label_set_text(rows[6], "");
    lv_label_set_align(rows[6], LV_LABEL_ALIGN_LEFT);
    lv_obj_align(rows[6], rows[5], LV_ALIGN_OUT_RIGHT_MID, 5, 0);
}

void refresh_charge_setting_row_opacity(void)

{
    unsigned row;

    if (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_INACTIVE)
    {
        for (row = 0; row <= CHARGE_SETTING_ROW_BACK; ++row)
        {
            if (charge_setting_row_visible[row] != 0)
            {
                charge_setting_highlight_styles[row].body.opa = LV_OPA_TRANSP;
            }
        }
    }
    else
    {
        for (row = 0; row < CHARGE_SETTING_ROW_BACK; ++row)
        {
            charge_setting_highlight_styles[row].body.opa = 128;
        }
        if (charge_setting_row_visible[CHARGE_SETTING_ROW_CHARGE_CURRENT] != 0)
        {
            charge_setting_highlight_styles[CHARGE_SETTING_ROW_CHARGE_CURRENT].body.opa = LV_OPA_TRANSP;
        }
        if (charge_setting_row_visible[CHARGE_SETTING_ROW_DISCHARGE_CURRENT] != 0)
        {
            charge_setting_highlight_styles[CHARGE_SETTING_ROW_DISCHARGE_CURRENT].body.opa = LV_OPA_TRANSP;
        }
    }
    for (row = 0; row <= CHARGE_SETTING_ROW_BACK; ++row)
    {
        if (charge_setting_row_visible[row] != 0)
        {
            lv_obj_refresh_style(charge_setting_highlights[row]);
        }
    }
    return;
}

/* 0x0801E6DC (FUN_0801e6dc) - Refresh the main dashboard in its DC Power layout, including the CC/CV badge and
 * configured setpoints.
 * The caller ignores the inferred return value. */
static void refresh_dc_power_dashboard(void)
{
    uint16_t      display_voltage_mv = charger_runtime_state.displayed_pack_voltage_mv;
    uint16_t      display_current_ma = charger_runtime_state.displayed_output_current_ma;
    const uint8_t language           = STOCK_SECONDARY_SETTINGS.fields.language_index;
    const bool    constant_voltage   = dc_power_regulation_mode != DC_POWER_CONSTANT_CURRENT;

    if (charger_runtime_state.output_mode == CHARGER_OUTPUT_IDLE)
    {
        display_voltage_mv = 0;
        display_current_ma = 0;
    }
    if (display_current_ma < 80)
    {
        display_current_ma = 0;
    }
    const int32_t  display_power_uw = (int32_t)((uint32_t)display_voltage_mv * display_current_ma);
    const uint16_t display_power_w  = (uint16_t)(display_power_uw / 1000000);

    dc_power_regulation_badge_style.body.main_color.full = constant_voltage ? 0x280500u : 0xFBE0u;
    dc_power_regulation_badge_style.body.grad_color      = dc_power_regulation_badge_style.body.main_color;
    lv_obj_refresh_style(dc_power_regulation_badge);
    lv_label_set_text(dc_power_regulation_badge, constant_voltage ? "CV" : "CC");
    lv_label_set_text(dashboard_title_label, dashboard_dc_power_titles[language]);
    fit_dashboard_title(true);
    lv_label_set_text_fmt(dashboard.voltage_label, "%0.2f", display_voltage_mv / 1000.0f);
    lv_label_set_text_fmt(dashboard.current_label, "%0.2f", display_current_ma / 1000.0f);
    lv_label_set_text_fmt(dashboard.power_label, "%d", display_power_w);
    lv_label_set_text_fmt(dashboard.elapsed_or_cycle_label,
                          "%s %0.2fV  %0.2fA",
                          dashboard_dc_power_setpoint_captions[language],
                          STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv / 1000.0f,
                          STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma / 1000.0f);
    lv_obj_align(dashboard.elapsed_or_cycle_label, main_charger_screen_root, LV_ALIGN_IN_BOTTOM_MID, 0, -10);
}

static void fit_dashboard_title(bool dc_power)
{
    lv_obj_t* const  header     = lv_obj_get_parent(dashboard_title_label);
    const lv_coord_t inset      = STOCK_SECONDARY_SETTINGS.fields.language_index == UI_LANGUAGE_JAPANESE ? 2 : 10;
    const lv_coord_t right_edge = dc_power ? lv_obj_get_x(dc_power_regulation_badge) - 2 : lv_obj_get_width(header);

    /* The bundled menu font is wider than the stock dashboard font. */
    lv_point_t text_size;
    lv_txt_get_size(&text_size,
                    lv_label_get_text(dashboard_title_label),
                    dashboard_units_style.text.font,
                    dashboard_units_style.text.letter_space,
                    dashboard_units_style.text.line_space,
                    LV_COORD_MAX,
                    LV_TXT_FLAG_EXPAND);
    const lv_style_t* style =
        text_size.x > right_edge - inset ? &dashboard_compact_title_style : &dashboard_units_style;
    if (lv_obj_get_style(dashboard_title_label) != style)
    {
        lv_obj_set_style(dashboard_title_label, style);
    }
    lv_obj_align(dashboard_title_label, header, LV_ALIGN_IN_LEFT_MID, inset, 0);
}

/* 0x08021608 (FUN_08021608) - Refresh the six Battery Meter cell labels, the Sigma total and localized test status. */
static void refresh_battery_meter_readouts(void)
{
    charger_runtime_measurements_t* runtime            = &charger_runtime_state;
    unsigned int                    visible_cell_count = STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells;
    for (unsigned int cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; ++cell_index)
    {
        runtime->cells.displayed_mv[cell_index] = runtime->cells.measured_mv[cell_index];
    }
    if (runtime->balance_connected != 1)
    {
        visible_cell_count = 0;
    }
    for (unsigned int cell_index = 0; cell_index < B6NEO_MAX_BALANCE_CELLS; ++cell_index)
    {
        lv_obj_t* label = battery_meter_widgets.cell_labels[cell_index];
        if (cell_index >= visible_cell_count)
        {
            lv_label_set_text(label, "  ");
        }
        else if (battery_meter_resistance_view == BATTERY_METER_VIEW_RESISTANCE)
        {
            lv_label_set_text_fmt(label,
                                  "%s %03d",
                                  cell_number_text[cell_index],
                                  (int)runtime->cell_resistance_mohm[cell_index]);
        }
        else
        {
            set_cell_voltage_label(label, cell_index, runtime->cells.displayed_mv[cell_index]);
        }
    }
    if (battery_meter_resistance_view == BATTERY_METER_VIEW_RESISTANCE)
    {
        lv_label_set_text_fmt(battery_meter_widgets.total_label, "Σ: %dmΩ", (int)runtime->pack_resistance_mohm);
    }
    else
    {
        uint16_t pack_mv = runtime->displayed_pack_voltage_mv;
        if (pack_mv < BATTERY_METER_MIN_PACK_MV)
        {
            pack_mv = 0;
        }
        lv_label_set_text_fmt(battery_meter_widgets.total_label, "Σ: %0.2fV", (double)(pack_mv / 1000.0f));
    }
    uint8_t language = STOCK_SECONDARY_SETTINGS.fields.language_index;
    lv_label_set_text(battery_meter_widgets.test_status_label,
                      battery_meter_test_messages[language][battery_meter_test_status]);
    lv_obj_align(battery_meter_widgets.test_status_label,
                 battery_meter_widgets.measurement_panel,
                 LV_ALIGN_IN_BOTTOM_RIGHT,
                 -5,
                 -5);
}

static void refresh_dashboard_battery_values(uint8_t* charge_percent, uint16_t* pack_voltage_mv)

{
    uint16_t limited_cell_sum_mv;
    int      nickel_task_selected;
    unsigned cell_index;

    limited_cell_sum_mv = 0;
    if (charger_runtime_state.task_status == CHARGER_TASK_STATUS_STOPPED)
    {
        if (STOCK_PRIMARY_SETTINGS.fields.task.chemistry <= BATTERY_CHEMISTRY_LIHV)
        {
            if ((uint8_t)charger_runtime_state.estimated_charge_percent <= 95)
            {
                *charge_percent = charger_runtime_state.terminal_charge_percent;
            }
            else
            {
                *charge_percent = 100;
            }
        }
        else
        {
            *charge_percent = charger_runtime_state.terminal_charge_percent;
        }
        *pack_voltage_mv = charger_runtime_state.terminal_pack_voltage_mv;
        for (cell_index = 0; cell_index < charger_runtime_state.detected_series_cells; ++cell_index)
        {
            charger_runtime_state.cells.displayed_mv[cell_index] =
                charger_runtime_state.cells.terminal_snapshot_mv[cell_index];
        }
    }
    else if (charger_runtime_state.task_status == CHARGER_TASK_STATUS_COMPLETE)
    {
        *charge_percent  = 100;
        *pack_voltage_mv = charger_runtime_state.terminal_pack_voltage_mv;
        if (!is_nickel_chemistry_selected() && (charger_output_request.pack_voltage_ceiling_mv < *pack_voltage_mv))
        {
            *pack_voltage_mv = charger_output_request.pack_voltage_ceiling_mv;
        }
    }
    else
    {
        if (STOCK_PRIMARY_SETTINGS.fields.task.chemistry <= BATTERY_CHEMISTRY_LIHV)
        {
            estimate_lithium_charge_percentage(&charger_runtime_state, &STOCK_PRIMARY_SETTINGS);
            *charge_percent = charger_runtime_state.estimated_charge_percent;
        }
        else if (charger_runtime_state.output_mode == CHARGER_OUTPUT_CHARGE)
        {
            nickel_task_selected = is_nickel_cycle_task_selected();
            if (((nickel_task_selected == 0) &&
                 (nickel_task_selected = is_nickel_repeak_task_selected(), nickel_task_selected == 0)) ||
                ((charger_runtime_state.task_state != NICKEL_WAIT_AFTER_CHARGE &&
                  (charger_runtime_state.task_state != NICKEL_WAIT_AFTER_DISCHARGE))))
            {
                if (*charge_percent <= 100)
                {
                    *charge_percent = *charge_percent + 25;
                }
                else
                {
                    *charge_percent = 0;
                }
            }
            else
            {
                *charge_percent = 0;
            }
        }
        else if (charger_runtime_state.output_mode == CHARGER_OUTPUT_DISCHARGE)
        {
            nickel_task_selected = is_nickel_cycle_task_selected();
            if ((nickel_task_selected == 0) || ((charger_runtime_state.task_state != NICKEL_WAIT_AFTER_CHARGE &&
                                                 (charger_runtime_state.task_state != NICKEL_WAIT_AFTER_DISCHARGE))))
            {
                if (*charge_percent < 25)
                {
                    *charge_percent = 100;
                }
                else
                {
                    *charge_percent = *charge_percent - 25;
                }
            }
            else
            {
                *charge_percent = 0;
            }
        }
        if (charger_runtime_state.displayed_pack_voltage_mv < 550)
        {
            *pack_voltage_mv = 0;
        }
        else
        {
            *pack_voltage_mv = charger_runtime_state.displayed_pack_voltage_mv;
        }
        for (cell_index = 0; cell_index < charger_runtime_state.detected_series_cells; ++cell_index)
        {
            charger_runtime_state.cells.displayed_mv[cell_index] = charger_runtime_state.cells.measured_mv[cell_index];
        }
        if ((STOCK_PRIMARY_SETTINGS.fields.task.chemistry > BATTERY_CHEMISTRY_LIHV) ||
            (STOCK_PRIMARY_SETTINGS.fields.task.task_mode != LITHIUM_TASK_STORAGE))
        {
            if ((charger_runtime_state.output_mode == CHARGER_OUTPUT_CHARGE) ||
                (charger_runtime_state.output_mode == CHARGER_OUTPUT_CHARGE_VARIANT_4))
            {
                if (charger_runtime_state.balance_connected == 1)
                {
                    for (cell_index = 0; cell_index < charger_runtime_state.detected_series_cells; ++cell_index)
                    {
                        if (STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv <
                            charger_runtime_state.cells.displayed_mv[cell_index])
                        {
                            charger_runtime_state.cells.displayed_mv[cell_index] =
                                STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv;
                        }
                        limited_cell_sum_mv =
                            charger_runtime_state.cells.displayed_mv[cell_index] + limited_cell_sum_mv;
                    }
                    *pack_voltage_mv = limited_cell_sum_mv;
                }
                else if (!is_nickel_chemistry_selected() &&
                         (charger_output_request.pack_voltage_ceiling_mv < *pack_voltage_mv))
                {
                    *pack_voltage_mv = charger_output_request.pack_voltage_ceiling_mv;
                }
            }
            else if ((charger_runtime_state.output_mode == CHARGER_OUTPUT_DISCHARGE) &&
                     (charger_runtime_state.task_state == BATTERY_TASK_PHASE_REGULATE_DISCHARGE))
            {
                if (charger_runtime_state.balance_connected == 1)
                {
                    for (cell_index = 0; cell_index < charger_runtime_state.detected_series_cells; ++cell_index)
                    {
                        if (charger_runtime_state.cells.displayed_mv[cell_index] <
                            STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv)
                        {
                            charger_runtime_state.cells.displayed_mv[cell_index] =
                                STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv;
                        }
                        limited_cell_sum_mv =
                            charger_runtime_state.cells.displayed_mv[cell_index] + limited_cell_sum_mv;
                    }
                    *pack_voltage_mv = limited_cell_sum_mv;
                }
                else if (!is_nickel_chemistry_selected() &&
                         (*pack_voltage_mv < charger_output_request.pack_voltage_ceiling_mv))
                {
                    *pack_voltage_mv = (uint16_t)STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells *
                                       (int16_t)STOCK_PRIMARY_SETTINGS.fields.task_cell_target_mv;
                }
            }
        }
    }
    return;
}

void refresh_dc_input_source_menu_highlight(void)
{
    lv_obj_t* input_source_list      = dc_input_widgets.list;
    lv_obj_t* selected_row           = lv_list_get_btn_selected(input_source_list);
    int       selected_row_index     = lv_list_get_btn_index(input_source_list, selected_row);
    bool      highlight_input_cutoff = (STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_PSA100 ||
                                        STOCK_SECONDARY_SETTINGS.fields.dc_input_profile == DC_INPUT_PROFILE_ADAPTER) &&
                                       selected_row_index == 1;

    lv_style_t* pressed_style           = &shared_menu_list_styles.pressed_row;
    pressed_style->body.main_color.full = (uint16_t)dc_input_highlight_rgb565[highlight_input_cutoff ? 0 : 1];
    pressed_style->body.grad_color      = pressed_style->body.main_color;
    lv_list_set_style(input_source_list, LV_LIST_STYLE_BTN_PR, pressed_style);
}

// -----------------------------------------------------------------------------
// Dialogs and Input Popups
// -----------------------------------------------------------------------------

/* 0x080107E0 - Open the picker for a Charge Setting row. Row 1 is Battery Cell. */
/* The right-side picker shown on manual pp. 13-15 and 17-22 includes the Condition cutoff and current options. */
void open_charge_setting_roller(int row_index)

{
    lv_obj_t*                 roller;
    uint16_t                  selected_cell_option = 0;
    const battery_chemistry_t chemistry            = STOCK_PRIMARY_SETTINGS.fields.task.chemistry;
    roller                                         = lv_roller_create(charge_setting_screen_root, 0);
    initialize_menu_roller_styles(B6NEO_MENU_FONT);
    switch (row_index)
    {
    case CHARGE_SETTING_ROW_BATTERY_TYPE:
        menu_roller_background_style.body.padding.left = 15;
        lv_roller_set_options(roller, "LiPo\nLi-ion\nLiFe\nLiHV\nNiMH\nNiCd\nPB", 0);
        lv_roller_set_selected(roller, STOCK_PRIMARY_SETTINGS.fields.task.chemistry, 0);
        lv_obj_set_event_cb(roller, battery_type_roller_event_cb);
        break;
    case CHARGE_SETTING_ROW_CELL_COUNT:
        menu_roller_background_style.body.padding.left = 30;
        if (chemistry <= BATTERY_CHEMISTRY_LIHV)
        {
            lv_roller_set_options(roller, "1S\n2S\n3S\n4S\n5S\n6S", 0);
        }
        else if (chemistry < BATTERY_CHEMISTRY_LEAD_ACID)
        {
            lv_roller_set_options(roller, "1S\n2S\n3S\n4S\n5S\n6S\n7S\n8S\n9S\n10S\n11S\n12S\n13S\n14S\n15S", 0);
        }
        else
        {
            /* PB offers only 3S and 6S. The 12S mapping below has no third entry in this list. */
            lv_roller_set_options(roller, "3S\n6S", 0);
        }
        if (charger_runtime_state.balance_connected == 0)
        {
            STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells =
                STOCK_PRIMARY_SETTINGS.fields.task.remembered_series_cells[chemistry];
        }
        if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID)
        {
            if (STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells == 6)
            {
                selected_cell_option = 1;
            }
            else if (STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells == 12)
            {
                selected_cell_option = 2;
            }
        }
        else if (STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells != 0)
        {
            selected_cell_option = STOCK_PRIMARY_SETTINGS.fields.task.working_series_cells - 1;
        }
        lv_roller_set_selected(roller, selected_cell_option, LV_ANIM_OFF);
        lv_obj_set_event_cb(roller, commit_battery_cell_selection);
        break;
    case CHARGE_SETTING_ROW_TASK_MODE:
        menu_roller_background_style.body.padding.left = 0;
        if (chemistry <= BATTERY_CHEMISTRY_LIHV)
        {
            lv_roller_set_options(roller, lithium_task_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index], 0);
        }
        else if (chemistry < BATTERY_CHEMISTRY_LEAD_ACID)
        {
            lv_roller_set_options(roller, nickel_task_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index], 0);
        }
        else
        {
            lv_roller_set_options(roller,
                                  lead_acid_task_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index],
                                  0);
        }
        STOCK_PRIMARY_SETTINGS.fields.task.task_mode =
            STOCK_PRIMARY_SETTINGS.fields.task.remembered_task_modes[chemistry];
        lv_roller_set_selected(roller, STOCK_PRIMARY_SETTINGS.fields.task.task_mode, 0);
        lv_obj_set_event_cb(roller, task_mode_roller_event_cb);
        break;
    case CHARGE_SETTING_ROW_CONDITION:
    {
        const primary_settings_record_t*    settings  = &STOCK_PRIMARY_SETTINGS;
        const uint8_t                       task_mode = settings->fields.task.task_mode;
        const battery_condition_direction_t direction =
            is_battery_discharge_task_selected() ? BATTERY_CONDITION_DISCHARGE : BATTERY_CONDITION_CHARGE;
        const char* options;
        uint16_t    selected_preset;

        menu_roller_background_style.body.padding.left = 0;
        lv_roller_set_options_recolor(roller, 1);
        if (chemistry <= BATTERY_CHEMISTRY_LIHV && task_mode == LITHIUM_TASK_STORAGE)
        {
            options         = (lithium_storage_picker_options)[chemistry];
            selected_preset = ((uint32_t)settings->fields.lithium_storage_voltage_mv[chemistry] -
                               lithium_storage_presets_mv[chemistry][0]) /
                                  10 &
                              0xff;
        }
        else if (chemistry == BATTERY_CHEMISTRY_LEAD_ACID && task_mode < LEAD_ACID_TASK_DISCHARGE)
        {
            options         = (lead_acid_charge_picker_options)[task_mode];
            selected_preset = settings->fields.lead_acid_charge_preset_index[task_mode];
        }
        else if (chemistry <= BATTERY_CHEMISTRY_LEAD_ACID)
        {
            const char* const* options_by_chemistry = direction == BATTERY_CONDITION_DISCHARGE
                                                          ? condition_discharge_picker_options
                                                          : condition_charge_picker_options;
            options                                 = options_by_chemistry[chemistry];
            selected_preset = settings->fields.condition_preset_index_by_chemistry[chemistry][direction];
        }
        else
        {
            break;
        }
        lv_roller_set_options(roller, options, LV_ROLLER_MODE_NORMAL);
        lv_roller_set_selected(roller, selected_preset, LV_ANIM_OFF);
        lv_obj_set_event_cb(roller, condition_roller_event_cb);
        break;
    }
    case CHARGE_SETTING_ROW_CYCLE_COUNT:
        menu_roller_background_style.body.padding.left = 30;
        lv_roller_set_options(roller, "1\n2\n3\n4\n5", 0);
        lv_roller_set_selected(roller, STOCK_PRIMARY_SETTINGS.fields.cycle_count - 1, 0);
        lv_obj_set_event_cb(roller, cycle_count_roller_event_cb);
        break;
    case CHARGE_SETTING_ROW_CHARGE_CURRENT:
        menu_roller_background_style.body.padding.left = 30;
        lv_roller_set_style(roller, LV_ROLLER_STYLE_BG, &menu_roller_background_style);
        lv_roller_set_options(roller, charge_current_picker_text, 0);
        lv_roller_set_selected(
            roller,
            (int)(STOCK_PRIMARY_SETTINGS.fields.charge_current_by_chemistry_ma[chemistry] - 200) / 100 & 0xffff,
            0);
        lv_obj_set_event_cb(roller, charge_current_roller_event_cb);
        break;
    case CHARGE_SETTING_ROW_DISCHARGE_CURRENT:
        menu_roller_background_style.body.padding.left = 30;
        lv_roller_set_options(roller, discharge_current_picker_text, 0);
        lv_roller_set_selected(
            roller,
            (int)(STOCK_PRIMARY_SETTINGS.fields.discharge_current_by_chemistry_ma[chemistry] - 100) / 100 & 0xffff,
            0);
        lv_obj_set_event_cb(roller, discharge_current_roller_event_cb);
        break;
    case CHARGE_SETTING_ROW_CYCLE_DELAY:
        menu_roller_background_style.body.padding.left = 30;
        lv_roller_set_options(roller, cycle_delay_picker_text, 0);
        lv_roller_set_selected(roller, STOCK_PRIMARY_SETTINGS.fields.cycle_delay_minutes - 10, 0);
        lv_obj_set_event_cb(roller, cycle_delay_roller_event_cb);
        break;
    case CHARGE_SETTING_ROW_TEMPERATURE_CUTOFF:
        menu_roller_background_style.body.padding.left = 30;
        lv_roller_set_options(roller, temperature_cutoff_picker_text, 0);
        lv_roller_set_selected(roller, STOCK_PRIMARY_SETTINGS.fields.temperature_cutoff_c - 40, 0);
        lv_obj_set_event_cb(roller, temperature_cutoff_roller_event_cb);
    }
    lv_page_set_anim_time(roller, 0);
    lv_roller_set_style(roller, LV_ROLLER_STYLE_BG, &menu_roller_background_style);
    lv_roller_set_style(roller, LV_ROLLER_STYLE_SEL, &menu_roller_selected_style);
    lv_roller_set_visible_row_count(roller, 6);
    lv_roller_set_fix_width(roller, 110);
    lv_roller_set_align(roller, LV_LABEL_ALIGN_CENTER);
    lv_obj_align(roller, charge_setting_screen_root, LV_ALIGN_IN_TOP_RIGHT, 0, 29);
    charge_setting_widgets.key_target = roller;
    return;
}

/* 0x08010D84 - Open the picker for Safety Timer, Max.Capacity, Trickle Charge or Holding Voltage. Manual p. 30. */
void open_task_parameters_roller(int row_index)

{
    const secondary_settings_record_t* const settings = &STOCK_SECONDARY_SETTINGS;
    lv_obj_t*                                roller;

    roller = lv_roller_create(task_parameters_screen_root, NULL);
    if (row_index == TASK_PARAMETERS_ROW_SAFETY_TIMER)
    {
        menu_roller_background_style.body.padding.left = 15;
        lv_roller_set_options(roller, safety_timer_picker_text, 0);
        lv_roller_set_selected(roller, settings->fields.safety_timer_minutes, 0);
        lv_obj_set_event_cb(roller, safety_timer_roller_event_cb);
    }
    else if (row_index == TASK_PARAMETERS_ROW_CAPACITY)
    {
        menu_roller_background_style.body.padding.left = 15;
        lv_roller_set_options(roller, capacity_limit_picker_text, 0);
        lv_roller_set_selected(roller, settings->fields.capacity_limit_mah / 100, 0);
        lv_obj_set_event_cb(roller, capacity_limit_roller_event_cb);
    }
    else if (row_index == TASK_PARAMETERS_ROW_TRICKLE_CHARGE)
    {
        menu_roller_background_style.body.padding.left = 30;
        lv_roller_set_options(roller, on_off_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index], 0);
        lv_roller_set_selected(roller, settings->fields.trickle_charge_current_ma != 0, 0);
        lv_obj_set_event_cb(roller, trickle_charge_roller_event_cb);
    }
    else if (row_index == TASK_PARAMETERS_ROW_HOLDING_VOLTAGE)
    {
        menu_roller_background_style.body.padding.left = 30;
        lv_roller_set_options(roller, on_off_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index], 0);
        lv_roller_set_selected(roller, settings->fields.holding_voltage_enabled != 0, 0);
        lv_obj_set_event_cb(roller, holding_voltage_roller_event_cb);
    }
    lv_page_set_anim_time(roller, 0);
    lv_roller_set_style(roller, LV_ROLLER_STYLE_BG, &menu_roller_background_style);
    lv_roller_set_style(roller, LV_ROLLER_STYLE_SEL, &menu_roller_selected_style);
    lv_roller_set_visible_row_count(roller, 6);
    lv_roller_set_fix_width(roller, 110);
    lv_obj_align(roller, task_parameters_screen_root, LV_ALIGN_IN_TOP_RIGHT, 0, 29);
    task_parameters_menu.key_target = roller;
    return;
}

/* 0x08010F54 - Open the picker for Language, Min.Input Voltage, LCD BackLight, Volume or Completion Signal. Manual
 * p. 30. */
void open_system_settings_roller(preference_row_t row_index)

{
    lv_obj_t* roller;

    roller = lv_roller_create(system_settings_screen_root, NULL);
    switch (row_index)
    {
    case PREFERENCE_ROW_LANGUAGE:
        menu_roller_background_style.body.padding.left = 0;
        lv_roller_set_options(roller, language_picker_text, 0);
        lv_roller_set_selected(roller, STOCK_SECONDARY_SETTINGS.fields.language_index, 1);
        lv_obj_set_event_cb(roller, language_roller_event_cb);
        break;
    case PREFERENCE_ROW_BRIGHTNESS:
        menu_roller_background_style.body.padding.left = 15;
        lv_roller_set_options(roller, backlight_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index], 0);
        lv_roller_set_selected(roller, STOCK_SECONDARY_SETTINGS.fields.lcd_brightness, 1);
        lv_obj_set_event_cb(roller, lcd_backlight_roller_event_cb);
        break;
    case PREFERENCE_ROW_BUZZER_VOLUME:
        menu_roller_background_style.body.padding.left = 15;
        lv_roller_set_options(roller, buzzer_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index], 0);
        lv_roller_set_selected(roller, STOCK_SECONDARY_SETTINGS.fields.buzzer_volume, 1);
        lv_obj_set_event_cb(roller, buzzer_volume_roller_event_cb);
        break;
    case PREFERENCE_ROW_COMPLETION_SIGNAL:
        menu_roller_background_style.body.padding.left = 15;
        lv_roller_set_options(roller, completion_signal_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index], 0);
        lv_roller_set_selected(roller, STOCK_SECONDARY_SETTINGS.fields.repeat_completion_buzzer, 1);
        lv_obj_set_event_cb(roller, completion_signal_roller_event_cb);
        break;
    case PREFERENCE_ROW_STARTUP_WARNING:
        menu_roller_background_style.body.padding.left = 15;
        menu_roller_background_style.body.padding.left = 0;
        lv_roller_set_options(roller, on_off_picker_text[STOCK_SECONDARY_SETTINGS.fields.language_index], 0);
        lv_roller_set_selected(roller, STOCK_SECONDARY_SETTINGS.fields.startup_warning_enabled, 1);
        lv_obj_set_event_cb(roller, startup_warning_roller_event_cb);
    }
    lv_page_set_anim_time(roller, 0);
    lv_roller_set_style(roller, LV_ROLLER_STYLE_BG, &menu_roller_background_style);
    lv_roller_set_style(roller, LV_ROLLER_STYLE_SEL, &menu_roller_selected_style);
    lv_roller_set_visible_row_count(roller, 6);
    lv_roller_set_fix_width(roller, 110);
    lv_obj_align(roller, system_settings_screen_root, LV_ALIGN_IN_TOP_RIGHT, 0, 29);
    preference_widgets.key_target = roller;
    return;
}

/* 0x0801115C - Open the DC Power Voltage or Current picker. Manual p. 24. */
void open_dc_power_setting_roller(dc_power_row_t row_index)

{
    lv_obj_t* roller;

    roller = lv_roller_create(dc_power_screen_root, NULL);
    if (row_index == DC_POWER_ROW_VOLTAGE)
    {
        dc_power_widgets.voltage_roller = roller;
    }
    else if (row_index == DC_POWER_ROW_CURRENT)
    {
        dc_power_widgets.current_roller = roller;
    }
    if (row_index == DC_POWER_ROW_VOLTAGE)
    {
        menu_roller_background_style.body.padding.left = 15;
        lv_roller_set_options(roller, dc_voltage_picker_text, 0);
        lv_roller_set_selected(roller,
                               (int)(STOCK_PRIMARY_SETTINGS.fields.dc_output_voltage_mv - 5000) / 100 & 0xffff,
                               0);
        lv_obj_set_event_cb(roller, dc_power_voltage_roller_event_cb);
    }
    else if (row_index == DC_POWER_ROW_CURRENT)
    {
        menu_roller_background_style.body.padding.left = 15;
        lv_roller_set_style(roller, LV_ROLLER_STYLE_BG, &menu_roller_background_style);
        lv_roller_set_options(roller, dc_current_picker_text, 0);
        lv_roller_set_selected(roller,
                               (int)(STOCK_PRIMARY_SETTINGS.fields.dc_output_current_ma - 1000) / 100 & 0xffff,
                               0);
        lv_obj_set_event_cb(roller, dc_power_current_roller_event_cb);
    }
    lv_page_set_anim_time(roller, 0);
    lv_roller_set_style(roller, LV_ROLLER_STYLE_BG, &menu_roller_background_style);
    lv_roller_set_style(roller, LV_ROLLER_STYLE_SEL, &menu_roller_selected_style);
    lv_roller_set_visible_row_count(roller, 6);
    lv_roller_set_fix_width(roller, 110);
    lv_roller_set_align(roller, LV_LABEL_ALIGN_CENTER);
    lv_obj_align(roller, dc_power_screen_root, LV_ALIGN_IN_TOP_RIGHT, 0, 29);
    dc_power_widgets.key_target = roller;
    return;
}

/* 0x080112B8 (FUN_080112b8) - Open the DC Input Source selector list or one of its two numeric rollers. */
void open_dc_input_source_setting_popup(dc_input_row_t popup_index)

{
    lv_obj_t* popup_widget;

    if (popup_index != DC_INPUT_ROW_PROFILE)
    {
        popup_widget                  = lv_roller_create(dc_input_source_screen_root, NULL);
        dc_input_widgets.limit_roller = popup_widget;
    }
    init_dc_input_source_popup_list_styles(&dc_input_source_popup_list_styles, B6NEO_MENU_FONT);
    if (popup_index == DC_INPUT_ROW_PROFILE)
    {
        lv_style_copy(&dc_input_profile_popup_style, &lv_style_plain_color);
        dc_input_profile_popup_style.body.main_color.full = 0;
        dc_input_profile_popup_style.body.grad_color      = dc_input_profile_popup_style.body.main_color;
        popup_widget                                      = lv_obj_create(dc_input_source_screen_root, 0);
        dc_input_widgets.profile_popup                    = popup_widget;
        lv_obj_set_style(dc_input_widgets.profile_popup, &dc_input_profile_popup_style);
        lv_obj_set_size(dc_input_widgets.profile_popup, 110, 100);
        lv_obj_align(dc_input_widgets.profile_popup, dc_input_source_screen_root, LV_ALIGN_IN_BOTTOM_RIGHT, 0, 0);
        popup_widget                  = lv_list_create(dc_input_widgets.profile_popup, 0);
        dc_input_widgets.profile_list = popup_widget;
        lv_obj_set_size(dc_input_widgets.profile_list, 110, 100);
        lv_obj_align(dc_input_widgets.profile_list, dc_input_widgets.profile_popup, LV_ALIGN_IN_TOP_LEFT, 0, 0);
        lv_list_set_style(dc_input_widgets.profile_list,
                          LV_LIST_STYLE_BG,
                          &dc_input_source_popup_list_styles.background);
        lv_list_set_style(dc_input_widgets.profile_list,
                          LV_LIST_STYLE_SCRL,
                          &dc_input_source_popup_list_styles.scrollable);
        lv_list_set_style(dc_input_widgets.profile_list,
                          LV_LIST_STYLE_BTN_REL,
                          &dc_input_source_popup_list_styles.released_row);
        lv_list_set_style(dc_input_widgets.profile_list,
                          LV_LIST_STYLE_BTN_PR,
                          &dc_input_source_popup_list_styles.pressed_row);
        lv_list_set_scroll_propagation(dc_input_widgets.profile_list, true);
        popup_widget = lv_list_add_btn(
            dc_input_widgets.profile_list,
            0,
            dc_input_profile_labels[STOCK_SECONDARY_SETTINGS.fields.language_index][DC_INPUT_PROFILE_ADAPTER]);
        dc_input_profile_buttons[DC_INPUT_PROFILE_ADAPTER] = popup_widget;
        popup_widget                                       = lv_list_add_btn(
            dc_input_widgets.profile_list,
            0,
            dc_input_profile_labels[STOCK_SECONDARY_SETTINGS.fields.language_index][DC_INPUT_PROFILE_BATTERY]);
        dc_input_profile_buttons[DC_INPUT_PROFILE_BATTERY] = popup_widget;
        popup_widget                                       = lv_list_add_btn(
            dc_input_widgets.profile_list,
            0,
            dc_input_profile_labels[STOCK_SECONDARY_SETTINGS.fields.language_index][DC_INPUT_PROFILE_PSA100]);
        dc_input_profile_buttons[DC_INPUT_PROFILE_PSA100] = popup_widget;
        if (psa100_profile_available == 0)
        {
            lv_obj_set_style(dc_input_profile_buttons[DC_INPUT_PROFILE_PSA100], &dc_input_unavailable_profile_style);
        }
        lv_list_set_btn_selected(dc_input_widgets.profile_list,
                                 dc_input_profile_buttons[STOCK_SECONDARY_SETTINGS.fields.dc_input_profile]);
        lv_list_set_anim_time(dc_input_widgets.profile_popup, 0);
        dc_input_widgets.key_target = dc_input_widgets.profile_popup;
    }
    else if (popup_index == DC_INPUT_ROW_POWER_LIMIT)
    {
        menu_roller_background_style.body.padding.left = 15;
        lv_roller_set_style(dc_input_widgets.limit_roller, LV_ROLLER_STYLE_BG, &menu_roller_background_style);
        lv_roller_set_options(dc_input_widgets.limit_roller, dc_input_widgets.power_limit_options, 0);
        lv_roller_set_selected(dc_input_widgets.limit_roller,
                               (STOCK_SECONDARY_SETTINGS.fields.input_power_limit_w - 100U) / 5 & 0xffff,
                               0);
        lv_obj_set_event_cb(dc_input_widgets.limit_roller, dc_input_max_power_roller_event_cb);
    }
    else if (popup_index == DC_INPUT_ROW_VOLTAGE_CUTOFF)
    {
        menu_roller_background_style.body.padding.left = 15;
        lv_roller_set_style(dc_input_widgets.limit_roller, LV_ROLLER_STYLE_BG, &menu_roller_background_style);
        lv_roller_set_options(dc_input_widgets.limit_roller, dc_input_widgets.cutoff_voltage_options, 0);
        lv_roller_set_selected(dc_input_widgets.limit_roller,
                               (STOCK_SECONDARY_SETTINGS.fields.input_cutoff_mv - 10000U) / 100 & 0xffff,
                               0);
        lv_obj_set_event_cb(dc_input_widgets.limit_roller, dc_input_cutoff_roller_event_cb);
    }
    if (popup_index != DC_INPUT_ROW_PROFILE)
    {
        lv_page_set_anim_time(dc_input_widgets.limit_roller, 0);
        lv_roller_set_style(dc_input_widgets.limit_roller, LV_ROLLER_STYLE_BG, &menu_roller_background_style);
        lv_roller_set_style(dc_input_widgets.limit_roller, LV_ROLLER_STYLE_SEL, &menu_roller_selected_style);
        lv_roller_set_visible_row_count(dc_input_widgets.limit_roller, 6);
        lv_roller_set_fix_width(dc_input_widgets.limit_roller, 110);
        lv_roller_set_align(dc_input_widgets.limit_roller, LV_LABEL_ALIGN_CENTER);
        lv_obj_align(dc_input_widgets.limit_roller, dc_input_source_screen_root, LV_ALIGN_IN_TOP_RIGHT, 0, 29);
        dc_input_widgets.key_target = dc_input_widgets.limit_roller;
    }
    dc_input_editor = (uint8_t)(popup_index + DC_INPUT_EDITOR_PROFILE);
    return;
}

bool is_stop_confirmation_open(void)
{
    return stop_confirmation_dialog.root != NULL;
}

void dismiss_stop_confirmation_dialog(void)
{
    if (stop_confirmation_dialog.root != NULL)
    {
        lv_obj_del(stop_confirmation_dialog.root);
    }
}

static void stop_confirmation_event_cb(lv_obj_t* widget, lv_event_t event)
{
    if (event == LV_EVENT_DELETE && widget == stop_confirmation_dialog.root)
    {
        stop_confirmation_dialog.root = NULL;
    }
}

// -----------------------------------------------------------------------------
// Screen Teardown
// -----------------------------------------------------------------------------

void clear_main_charger_screen(void)

{
    dashboard_dc_view_latched = 0;
    if (dashboard_refresh_timer != 0)
    {
        lv_task_del(dashboard_refresh_timer);
        dashboard_refresh_timer = 0;
    }
    lv_obj_clean(main_charger_screen_root);
    return;
}

static void clear_calibrate_screen(void)

{
    if (calibration_display.refresh_task != NULL)
    {
        lv_task_del(calibration_display.refresh_task);
        calibration_display.refresh_task = NULL;
    }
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
    if (voltage_calibration_refresh_timer != NULL)
    {
        lv_task_del(voltage_calibration_refresh_timer);
        voltage_calibration_refresh_timer = NULL;
    }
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

    if (((charger_input_state.fault_code == CHARGER_FAULT_DC_INPUT_TOO_LOW) ||
         (charger_input_state.fault_code == CHARGER_FAULT_MINIMUM_INPUT_VOLTAGE)) &&
        (STOCK_PRIMARY_SETTINGS.fields.task.active_mode == BATTERY_TASK_INACTIVE))
    {
        charger_input_state.fault_code = CHARGER_FAULT_NONE;
    }
    for (row_index = 0; row_index < DC_INPUT_ROW_COUNT; ++row_index)
    {
        if (dc_input_rows[row_index] != 0)
        {
            lv_obj_set_event_cb(dc_input_rows[row_index], NULL);
            lv_obj_del(dc_input_rows[row_index]);
            dc_input_rows[row_index] = NULL;
        }
    }
    lv_obj_set_event_cb(dc_input_widgets.list, NULL);
    lv_obj_del(dc_input_widgets.list);
    dc_input_widgets.list = 0;
    if (dc_input_widgets.cutoff_voltage_label != 0)
    {
        lv_obj_set_event_cb(dc_input_widgets.cutoff_voltage_label, NULL);
        lv_obj_del(dc_input_widgets.cutoff_voltage_label);
        dc_input_widgets.cutoff_voltage_label = 0;
    }
    lv_obj_clean(dc_input_source_screen_root);
    return;
}

/* 0x08013894 - Recovered from Thumb. Clear the DC Power warning slot, then
 * delete the screen container's children.
 */
static void clear_dc_power_screen(void)

{
    dc_power_widgets.battery_warning_dialog = 0;
    lv_obj_clean(dc_power_screen_root);
    return;
}

// -----------------------------------------------------------------------------
// Supporting Functions
// -----------------------------------------------------------------------------

static lv_obj_t* get_screen_container_by_id(b6neo_screen_id_t screen_id)
{
    if ((unsigned int)screen_id >= B6NEO_SCREEN_COUNT)
    {
        return NULL;
    }
    return screen_containers[screen_id].root;
}

static const char* get_charger_fault_message(charger_fault_code_t fault)
{
    const uint8_t language = STOCK_SECONDARY_SETTINGS.fields.language_index;
    if (fault <= CHARGER_FAULT_NONE || fault > FAULT_MESSAGE_COUNT)
    {
        return "";
    }
    return charger_fault_messages[language < FAULT_MESSAGE_LANGUAGE_COUNT ? language : 0][fault - 1];
}

static charger_output_mode_t get_dashboard_output_direction(void)

{
    charger_output_mode_t direction;

    direction = charger_runtime_state.output_mode;
    if (((STOCK_PRIMARY_SETTINGS.fields.task.chemistry <= BATTERY_CHEMISTRY_LIHV) &&
         (STOCK_PRIMARY_SETTINGS.fields.task.task_mode == LITHIUM_TASK_STORAGE)) &&
        (charger_runtime_state.task_status >= CHARGER_TASK_STATUS_COMPLETE))
    {
        if (lithium_storage_direction == LITHIUM_STORAGE_DIRECTION_DISCHARGE)
        {
            direction = CHARGER_OUTPUT_DISCHARGE;
        }
        else if (lithium_storage_direction == LITHIUM_STORAGE_DIRECTION_CHARGE)
        {
            direction = CHARGER_OUTPUT_CHARGE;
        }
    }
    return direction;
}

static void request_screen_transition(b6neo_screen_id_t screen_id)
{
    if ((unsigned int)screen_id < B6NEO_SCREEN_COUNT && !screen_manager.transition_busy)
    {
        screen_manager.requested_id        = screen_id;
        screen_manager.latest_requested_id = screen_id;
        screen_manager.transition_busy     = 1;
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

/* All 15 stock hooks at 0x080137CA through 0x080137E6 are a single BX LR. */
static void ignore_screen_event(uint32_t event, uint32_t value)
{
    (void)event;
    (void)value;
}

static void set_cell_voltage_label(lv_obj_t* label, unsigned int cell_index, uint16_t millivolts)
{
    /* The stock grid truncates to hundredths of a volt. */
    lv_label_set_text_fmt(label, "%s %d.%02d", cell_number_text[cell_index], millivolts / 1000, millivolts % 1000 / 10);
}

static void set_dashboard_battery_gauge_colors(uint16_t rgb565)
{
    battery_gauge_t* gauge                     = &battery_gauge;
    gauge->terminal_style.body.main_color.full = rgb565;
    gauge->terminal_style.body.grad_color.full = rgb565;
    lv_obj_set_style(gauge->terminal, &gauge->terminal_style);
    gauge->outline_style.line.color.full = rgb565;
    lv_obj_set_style(gauge->outline, &gauge->outline_style);
    for (unsigned bar = 0; bar < 4; ++bar)
    {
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

static void get_dashboard_pack_voltage(uint16_t* pack_voltage_mv)
{
    refresh_dashboard_battery_values(&dashboard_charge_percent, pack_voltage_mv);
}

void set_dashboard_battery_widgets_hidden(bool hidden)
{

    lv_obj_set_hidden(dashboard.capacity_label, hidden);
    lv_obj_set_hidden(dashboard.capacity_unit_label, hidden);
    lv_obj_set_hidden(dashboard.energy_label, hidden);
    lv_obj_set_hidden(dashboard.capacity_unit_label, hidden);
    lv_obj_set_hidden(battery_gauge.terminal, hidden);
    lv_obj_set_hidden(battery_gauge.outline, hidden);
    for (unsigned bar = 0; bar < 4; ++bar)
    {
        lv_obj_set_hidden(battery_gauge.bars[bar].widget, hidden);
    }
}

void apply_condition_preset_label_style(lv_obj_t* label)
{
    lv_obj_set_style(label, &condition_value_label_style);
}

/* 0x0801F1C4 - Recovered from Thumb. Clear the screen stack and reset
 * its depth when no transition is in
 * progress. Literal 0x0801F1F4 is 0x2000C3D8. */
static void clear_screen_manager_stack(void)
{
    if (screen_manager.transition_busy)
    {
        return;
    }

    for (uint8_t index = 0; index < SCREEN_STACK_CAPACITY; index++)
    {
        screen_manager.stack[index] = B6NEO_SCREEN_NONE;
    }
    screen_manager.stack_top = 0;
}

const char* localized_minute_unit(uint8_t language_index)
{
    if (language_index >= sizeof(minute_unit_by_language) / sizeof(minute_unit_by_language[0]))
    {
        language_index = UI_LANGUAGE_ENGLISH;
    }
    return minute_unit_by_language[language_index];
}
