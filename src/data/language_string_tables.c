/* UI strings. Add Doglish at UI_LANGUAGE_DOGLISH. Unfilled entries use English. */

#include "language_string_tables.h"

/* Screens and dialogs. */

const char* const charger_fault_messages[UI_LANGUAGE_COUNT][FAULT_MESSAGE_COUNT] = {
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
    [UI_LANGUAGE_DOGLISH] =
        {
            "Woof In Too Low!",
            "Bark In Too High!",
            "Arf Arf Break!",
            "Cell Bark Woof!",
            "Batt Type Woof!",
            "Capa Lim Arf!",
            "Time Arf Arf!",
            "Too Hot Arf Woof!",
            "Not",
            "Over Woof Load!",
            "Rev Pol Woof Bark!",
            "Fully Charged Bark Bark!",
            "AC Power Woof!",
            "Outlet Volt. Bark Low!",
            "Outlet OverBark!",
            "Bal Conn Ark Bark!",
            "DC Mode Arf Arf!",
            "Cell Volt Bark Woof!",
            "AC-DC Too Arf Woof!",
            "Set Pwr Woof Woof!",
            "No current arf woof!",
            "Offline",
            "Min. Input Voltarf:",
            "Max. Input Voltarf:",
        },
};

const char* const hardware_version_caption[UI_LANGUAGE_COUNT] = {
    "Hardware Version",
    "硬件版本",
    "ハードウエアVer",
    "HW Vers.",
    "Version matériel",
    "Версия оборуд",
    "Harfware Woofsion",
};

const char* const firmware_version_caption[UI_LANGUAGE_COUNT] = {
    "Firmware Version",
    "软件版本",
    "ソフトウエアVer",
    "SW Vers.",
    "Version logiciel",
    "Версия прошивки",
    "Firmwarf Woofsion",
};

const char* const input_source_caption[UI_LANGUAGE_COUNT] = {
    "Input:",
    "输入:",
    "ニュウリョク:",
    "Eingang:",
    "Entrée:",
    "Вход:",
    "InWoof:",
};

const char* const task_parameters_title[UI_LANGUAGE_COUNT] = {
    ">Task Parameters",
    ">任务设置",
    ">タスクコウモク ",
    ">Funktionseinstellung",
    ">Paramètres de tâche",
    ">Параметры задачи",
    ">Tarf Barkmeters",
};

const char* const safety_timer_row_title[UI_LANGUAGE_COUNT] = {
    "Safety Timer:",
    "时间保护:",
    "Maxタイマ :",
    "Schutz Timer:",
    "Minuterie:",
    "Таймер сохр:",
    "Arfety Timewoof:",
};

const char* const max_capacity_row_title[UI_LANGUAGE_COUNT] = {
    "Max.Capacity:",
    "容量保护:",
    "mAhタイマ :",
    "Max Kapazität:",
    "Capacité Max.:",
    "Макс.емкость:",
    "Max.Arfacity:",
};

const char* const trickle_charge_row_title[UI_LANGUAGE_COUNT] = {
    "Trickle Charge:",
    "涓流充电:",
    "トリクル:",
    "Erhaltungsladung:",
    "Charge d'entretien:",
    "Капель.заряд:",
    "Trickle Charf:",
};

const char* const holding_voltage_row_title[UI_LANGUAGE_COUNT] = {
    "Holding Voltage:",
    "锂电池电压保持:",
    "電圧を維持:",
    "Haltespannung:",
    "Maintien Tension:",
    "Удерж.напр:",
    "Woofing Voltarf:",
};

const char* const system_settings_title[UI_LANGUAGE_COUNT] = {
    ">System Settings",
    ">系统设置",
    ">システムセット ",
    ">Systemeinst.",
    ">Réglage système",
    ">Сист.настройки",
    ">Sysarf Barkings",
};

const char* const factory_settings_title[UI_LANGUAGE_COUNT] = {
    ">Factory Settings",
    ">恢复出厂设置",
    ">ショキカスル",
    ">Werkseinst.",
    ">Réglages d'usine",
    ">Заводские настройки",
    ">Farftory Barkings",
};

const char* const system_info_title[UI_LANGUAGE_COUNT] = {
    ">System Info.",
    ">系统信息",
    ">システムインフォ",
    ">Sys. Info",
    ">Infos système",
    ">Сист.инфо",
    ">Sysarf iWoof.",
};

const char* const system_upgrade_title[UI_LANGUAGE_COUNT] = {
    ">System Upgrade",
    ">系统升级",
    ">システムコウシン",
    "Sys. Upgrade",
    ">Mise à jour système",
    ">Обновление системы",
    ">Sysarf Upbark",
};

const char* const regulatory_title[UI_LANGUAGE_COUNT] = {
    ">Regulatory",
    ">认证",
    ">規制ラベル ",
    ">Zertifizierung",
    ">Réglementation",
    ">Сертификация",
    ">Barkatory",
};

const char* const dc_input_source_title[UI_LANGUAGE_COUNT] = {
    "DC Input Source",
    "直流输入源 ",
    "DC入力ソース ",
    "DC-Quelle",
    "Source d’entrée CC",
    "Источник DC-входа",
    "DC In Woofrce",
};

const char* const cell_monitor_titles[UI_LANGUAGE_COUNT][CELL_MONITOR_INPUT_SUPPLY] = {
    [UI_LANGUAGE_ENGLISH]  = {"Cell Voltage", "Batt IR"},
    [UI_LANGUAGE_CHINESE]  = {"单节电池电压", "电池内阻"},
    [UI_LANGUAGE_JAPANESE] = {"セルV", "バッテリーｍΩ"},
    [UI_LANGUAGE_GERMAN]   = {"Volt / Zelle", "Innenwiderst"},
    [UI_LANGUAGE_FRENCH]   = {"Tension élem.", "Res. Int."},
    [UI_LANGUAGE_RUSSIAN]  = {"Напряж.ячеек", "Внутр.сопр.аккум"},
    [UI_LANGUAGE_DOGLISH]  = {"Cwoof Voltarf", "Bark IR"},
};

const char* const charge_setting_title[UI_LANGUAGE_COUNT] = {
    "Charge Setting",
    "充电设置",
    "チャージセット ",
    "LADE-EINST",
    "Réglage de charge",
    "Настройка зарядки",
    "Charf Setbark",
};

const char* const dc_power_menu_title[UI_LANGUAGE_COUNT] = {
    ">DC Power  ",
    ">DC电源 ",
    ">DCパワー  ",
    ">Gleichstrom  ",
    ">Puiss DC  ",
    ">DС питание",
    ">DC Woofer",
};

const char* const dc_warning_title[UI_LANGUAGE_COUNT] = {
    "Warning",
    "警告 ",
    "警告 ",
    "WARNUNG",
    "Attention",
    "Предупреждение",
    "Bark Bark Bark",
};

const char* const dc_warning_message[UI_LANGUAGE_COUNT] = {
    "DO NOT use DC mode to charge the battery!",
    "请勿使用DC模式为 \n电池充电! ",
    "DC Powerモードでは, 充電は禁止です! ",
    "Im DC-Power-Modus ist das Laden verboten!",
    "En mode DC Power, la charge est interdite !",
    "DO NOT use DC mode to charge the battery!",
    "DO NOT use DC mode to charf the barkery!",
};

const char* const dashboard_rest_status[UI_LANGUAGE_COUNT] = {
    "Rest",
    "休息",
    "休み",
    "Pause",
    "Repos",
    "Отдых",
    "Snooze",
};

const char* const dashboard_done_status[UI_LANGUAGE_COUNT] = {
    "Done",
    "完成",
    "終了",
    "Fertig",
    "Fait",
    "Завершено",
    "Arf",
};

const char* const input_power_caption[UI_LANGUAGE_COUNT] = {
    "Power:",
    "功率:",
    "パワー:",
    "Leistung:",
    "Puissance:",
    "Мощность:",
    "Powoof:",
};

const char* const input_cutoff_caption[UI_LANGUAGE_COUNT] = {
    "Cut off:",
    "低压保护:",
    "カットオフ:",
    "Cut-off:",
    "Coupure:",
    "Низков.отключ:",
    "Cut-woff:",
};

const char* const dashboard_dc_power_titles[UI_LANGUAGE_COUNT] = {
    "DC Power",
    "DC电源",
    "DCパワー ",
    "Gleichstrom",
    "Puiss DC",
    "DС питание",
    "DC Powoof",
};

const char* const dashboard_dc_power_setpoint_captions[UI_LANGUAGE_COUNT] = {
    "Set:",
    "设置:",
    "Set:",
    "Einst:",
    "Réglé:",
    "Установить:",
    "Soof:",
};

const cutoff_warning_text_t cutoff_warning_text_by_language[UI_LANGUAGE_COUNT] = {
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
    [UI_LANGUAGE_DOGLISH] =
        {
            "Woof Woof Woof",
            "Cutwoof above %s risks",
            "overheating, fire, or explosion.",
            "Continwoof?",
        },
};

const char* const stop_question_by_language[UI_LANGUAGE_COUNT] = {
    "Stop?",
    "停止工作?",
    "中断する?",
    "Stopp?",
    "STOP?",
    "Остановить?",
    "Stoof?",
};

const char* const press_caption_by_language[UI_LANGUAGE_COUNT] = {
    "Press",
    "按 ",
    "押す",
    "Drücken",
    "Pressez",
    "Нажмите",
    "Pressss",
};

const char* const dc_power_voltage_row_titles[UI_LANGUAGE_COUNT] = {
    "Voltage:",
    "电压:",
    "デンアツ:",
    "Spannung:",
    "Tension:",
    "Напряжение:",
    "Voltarf:",
};

const char* const current_row_titles[UI_LANGUAGE_COUNT] = {
    "Current:",
    "电流:",
    "デンリュウ:",
    "Strom:",
    "Courant:",
    "Ток:",
    "Currarf:",
};

const char* const back_row_titles[UI_LANGUAGE_COUNT] = {
    "Back",
    " 返回 ",
    "戻る",
    "Zurück",
    "Retour",
    "Назад",
    "Bark",
};

const char* const language_row_titles[UI_LANGUAGE_COUNT] = {
    "Language:",
    "语言:",
    "ゲンゴ:",
    "Sprache:",
    "Langue:",
    "Язык:",
    "Languarf:",
};

const char* const backlight_row_titles[UI_LANGUAGE_COUNT] = {
    "LCD BackLight:",
    "屏幕背光亮度:",
    "バックライト:",
    "LCD Licht:",
    "Eclairage LCD:",
    "Свет.экрана:",
    "LCD BarkLight:",
};

const char* const buzzer_row_titles[UI_LANGUAGE_COUNT] = {
    "Volume:",
    "音量:",
    "オンリョウ:",
    "Lautstärke:",
    "Volume:",
    "Громкость:",
    "Volwoof:",
};

const char* const completion_signal_row_titles[UI_LANGUAGE_COUNT] = {
    "Completion Signal:",
    "完成信号:",
    "オト:",
    "Signalton Ende:",
    "Signal de fin:",
    "Сиг.заверш:",
    "Barkletion Sigwoof:",
};

const char* const startup_warning_row_titles[UI_LANGUAGE_COUNT] = {
    "Warning:",
    "警示:",
    "警告:",
    "Warnmeldung:",
    "Attention:",
    "Предупреждение:",
    "Warnarf:",
};

const char* const language_names[UI_LANGUAGE_COUNT] = {
    "English ",
    "简体中文 ",
    "日本語 ",
    "Deutsch ",
    "Français ",
    "Русский",
    [UI_LANGUAGE_DOGLISH] = "Doglish",
};

const char* const lithium_task_picker_text[UI_LANGUAGE_COUNT] = {
    "Balance CHG\nCharge\nStorage\nDischarge",
    "平衡充 \n充电 \n存储 \n放电 ",
    "バランスCHG \nチャージ \nストレージ \nホウデン ",
    "Balance CHG\nLaden\nLagern\nEntladen",
    "CHG-Equil.\nCharge\nStockage\nDécharge",
    "Заряд баланс\nЗарядка\nХранение\nРазрядка",
    [UI_LANGUAGE_DOGLISH] = "Barklance CHG\nCharf\nStoraf\nDischarf",
};

const char* const nickel_task_picker_text[UI_LANGUAGE_COUNT] = {
    "Charge\nRe-Peak\nCYCLE_C_D\nCYCLE_D_C\nDischarge",
    "充电 \n再次充饱 \n循环充-放 \n循环放-充 \n放电 ",
    "チャージ \nリピーク \nサイクルC_D \nサイクルD_C \nホウデン ",
    "Laden\nRe-Peak\nZyklus L-E\nZyklus E-L\nEntladen",
    "Charge\nRe-Peak\nCycle-C-D\nCycle-D-C\nDécharge",
    "Зарядка\nПовт. CHG\nЗаряд-разряд\nРазряд-заряд\nРазрядка",
    [UI_LANGUAGE_DOGLISH] = "Charf\nRe-Bark\nCycle_C_D\nCycle_D_C\nDischarf",
};

const char* const lead_acid_task_picker_text[UI_LANGUAGE_COUNT] = {
    "Normal\nAGM Charge\nCold Charge\nDischarge",
    "标准充电 \nAGM充电 \n低温充电 \n放电 ",
    "ノーマル \nAGMチャージ \nコールドC \nホウデン ",
    "Normal\nLaden AGM\nKalt Laden\nEntladen",
    "Normal\nCharge AGM\nCh. Froid\nDécharge",
    "Стандартный\nЗарядка AGM\nЗаряд.низк.темп\nРазрядка",
    [UI_LANGUAGE_DOGLISH] = "Norwoof\nAGM Charf\nCold Charf\nDischarf",
};

const char* const on_off_picker_text[UI_LANGUAGE_COUNT] = {
    "OFF\nON",
    " 关 \n 开 ",
    "OFF\nON",
    "OFF\nON",
    "OFF\nON",
    "Выкл\nВкл",
    [UI_LANGUAGE_DOGLISH] = "WOFF\nARN",
};

const char* const completion_signal_picker_text[UI_LANGUAGE_COUNT] = {
    "Once\nRepeat",
    "一次 \n重复 ",
    "一カイ \nリピート ",
    "Einmal\nWiederhol.",
    "Une fois\nRépéter",
    " Один раз\n  Повторить",
    [UI_LANGUAGE_DOGLISH] = "Wonce\nRepark",
};

const char* const start_row_titles[UI_LANGUAGE_COUNT] = {
    "Start",
    "启动",
    "スタート ",
    "Start",
    "Démarrage",
    "Запуск",
    "Starf",
};

const char* const battery_type_row_titles[UI_LANGUAGE_COUNT] = {
    "Battery Type:",
    "电池类型:",
    "バッテリーTYP:",
    "Akku Type:",
    "Type batterie:",
    "Тип аккумулят:",
    "Barkery Tarf:",
};

const char* const cell_count_row_titles[UI_LANGUAGE_COUNT] = {
    "Battery Cell:",
    "电池节数:",
    "セルスウ:",
    "Zellen:",
    "Nb. Elements:",
    "Ячейка аккум:",
    "Barkery Carf:",
};

const char* const task_mode_row_titles[UI_LANGUAGE_COUNT] = {
    "Task:",
    "任务:",
    "タスク:",
    "Funktion:",
    "Tâche:",
    "Задача:",
    "Tark:",
};

const char* const condition_row_titles[UI_LANGUAGE_COUNT] = {
    "Condition:",
    "条件:",
    "ドウサ:",
    "Abschaltung:",
    "Condition:",
    "Условие:",
    "Condibark:",
};

const char* const charge_current_row_titles[UI_LANGUAGE_COUNT] = {
    "Charge Current:",
    "充电电流:",
    "ジュウデンA:",
    "Ladestrom:",
    "Courant charge:",
    "Ток зарядки:",
    "Charf Curbark:",
};

const char* const discharge_current_row_titles[UI_LANGUAGE_COUNT] = {
    "Discharge Current:",
    "放电电流:",
    "ホウデンA:",
    "Entladestrom:",
    "Courant décharge:",
    "Ток разрядки:",
    "Discharf Curbark:",
};

const char* const cycle_count_row_titles[UI_LANGUAGE_COUNT] = {
    "Cycle:",
    "循环:",
    "サイクル:",
    "Zyklus:",
    "Cycle:",
    "Цикл:",
    "Barkcle:",
};

const char* const cycle_delay_row_titles[UI_LANGUAGE_COUNT] = {
    "Rest Time:",
    "休息时间:",
    "タイキジカン:",
    "Pause:",
    "T. repos:",
    "Время отдыха:",
    "Woof Time:",
};

const char* const temperature_cutoff_row_titles[UI_LANGUAGE_COUNT] = {
    "Temp Cut-off:",
    "截止温度:",
    "オンドカット:",
    "Abschalttemp:",
    "Température de coupure:",
    "Темп.отключ:",
    "Temp Cutwoff:",
};

const char* const dc_input_profile_row_titles[UI_LANGUAGE_COUNT] = {
    "DC Input",
    "DC类型 ",
    "DCタイプ ",
    "DC-Typ",
    "Type CC",
    "Тип DC",
    "DC Inbark",
};

const char* const dc_input_power_limit_row_titles[UI_LANGUAGE_COUNT] = {
    "Max Power",
    "最大功率 ",
    "最大出力 ",
    "Max. Leistung",
    "Puissance max.",
    "Макс. мощность",
    "Max Powoof",
};

const char* const dc_input_cutoff_row_titles[UI_LANGUAGE_COUNT] = {
    "Cut-off Voltage",
    "截止电压 ",
    "カット電圧 ",
    "Abschaltspannung",
    "Coupure",
    "Отсечка",
    "Cutwoff Voltarf",
};

const char* const dc_input_back_row_titles[UI_LANGUAGE_COUNT] = {
    "Back",
    "返回 ",
    "戻る ",
    "Zurück",
    "RETOUR",
    "Назад",
    "Bark",
};

const char* const system_setting_titles[UI_LANGUAGE_COUNT] = {
    "System Setting",
    "系统设置 ",
    "システムセット ",
    "Systemeinst",
    "Réglage système",
    "Сист.настройки",
    "Sysarf Barking",
};

const char* const system_setting_row_titles[SYSTEM_SETTING_ROW_COUNT][UI_LANGUAGE_COUNT] = {
    [SYSTEM_SETTING_ROW_DC_INPUT_SOURCE] =
        {
            "DC Input Source",
            "直流输入源 ",
            "DC入力ソース ",
            "DC-Quelle",
            "Source d’entrée CC",
            "Источник DC-входа",
            "DC Inwoof Sourff",
        },
    [SYSTEM_SETTING_ROW_TASK_PARAMETERS] =
        {
            "Task Parameters",
            "任务设置 ",
            "タスクコウモク ",
            "Funktionseinst",
            "Paramètres de tâche",
            "Параметры задачи",
            "Tarf Barkmeters",
        },
    [SYSTEM_SETTING_ROW_PREFERENCE] =
        {
            "Preference",
            "系统设置 ",
            "システムセット ",
            "Systemeinst",
            "Réglage système",
            "Сист.настройки",
            "Prefwoofrence",
        },
    [SYSTEM_SETTING_ROW_DC_POWER] =
        {
            "DC Power",
            "DC电源 ",
            "DCパワー ",
            "Gleichstrom",
            "Puiss DC",
            "DС питание",
            "DC Powoof",
        },
    [SYSTEM_SETTING_ROW_SMOKE_STOPPER] = {"Smoke Stopper",
                                          "Smoke Stopper",
                                          "Smoke Stopper",
                                          "Smoke Stopper",
                                          "Smoke Stopper",
                                          "Smoke Stopper",
                                          "Smoof Stobarker"},
    [SYSTEM_SETTING_ROW_BATTERY_METER] =
        {
            "Battery Meter",
            "电池测量 ",
            "セルデンアツ",
            "Akku-Meter",
            "Mesures",
            "Измер.аккум",
            "Barkery Metarf",
        },
    [SYSTEM_SETTING_ROW_FACTORY_SETTINGS] =
        {
            "Factory Settings",
            "恢复出厂设置 ",
            "ショキカスル",
            "Werkseinst.",
            "Réglages d'usine",
            "Заводские настройки",
            "Woofory Barkings",
        },
    [SYSTEM_SETTING_ROW_SYSTEM_INFO] =
        {
            "System Info",
            "系统信息 ",
            "システムインフォ ",
            "Sys. Info",
            "Infos système",
            "Сист.инфо",
            "Sysarf iWoof",
        },
    [SYSTEM_SETTING_ROW_SYSTEM_UPGRADE] =
        {
            "System Upgrade",
            "系统升级 ",
            "システムコウシン",
            "Sys. Upgrade",
            "Mise à jour système",
            "Обновление системы",
            "Sysarf Upbark",
        },
#if B6NEO_ENABLE_REGULATORY
    [SYSTEM_SETTING_ROW_REGULATORY] =
        {
            "Regulatory",
            "认证",
            "規制ラベル ",
            "Zertifizierung",
            "Réglementation",
            "Сертификация",
            "Barkatory",
        },
#endif
    [SYSTEM_SETTING_ROW_BACK] =
        {
            "Back",
            " 返回 ",
            "戻る",
            "Zurück",
            "Retour",
            "Назад",
            "Bark",
        },
};

const char* const cell_number_text[B6NEO_MAX_BALANCE_CELLS] = {
    "\xEE\x9C\x99",
    "\xEE\x98\x8B",
    "\xEE\x98\x99",
    "\xEE\x98\x9B",
    "\xEE\x9C\x9B",
    "\xEE\x9C\x80",
};

const char* const minute_unit_by_language[UI_LANGUAGE_COUNT] = {
    "Minute ",
    "分钟 ",
    "分   ",
    "Minute ",
    "Minute ",
    "Минута",
    "Minbark ",
};

const char* const battery_meter_titles[UI_LANGUAGE_COUNT] = {
    ">Battery Meter",
    ">电池测量 ",
    ">セルデンアツ ",
    ">Akku-Meter",
    ">Mesures",
    ">Измер.аккум",
    [UI_LANGUAGE_DOGLISH] = ">Barkery Metarf",
};

const char* const battery_meter_test_messages[UI_LANGUAGE_COUNT][BATTERY_METER_TEST_STATUS_COUNT] = {
    {"Wait ", "Checking", "End"},
    {"等待 ", "检查中 ", "检查结束 "},
    {"等待 ", "チェック ", "エンド "},
    {"Wait", "Prüfung", "Ende"},
    {"Wait", "Contrôle", "Fin"},
    {"Wait ", "Проверка... ", "Завершение "},
    {"Woofait", "Barking", "Woofend"},
};

const char language_picker_text[] = "English\n简体中文 \n日本語 \nDeutsch\nFrançais \nРусский \nDoglish";

/* Setting values. */

const char* const preference_level_labels[UI_LANGUAGE_COUNT][4] = {
    {"OFF ", "Low ", "Middle ", "High "},
    {"关 ", "低 ", "中 ", "高 "},
    {"OFF ", "ロー ", "ミドル ", "ハイ "},
    {"OFF ", "schwach ", "mittel ", "hoch "},
    {"OFF ", "Faible ", "Moyen ", "Haut "},
    {"Выкл ", "Низкий ", "Средний ", "Высокий "},
    {"WOFF ", "Lowk ", "Midark ", "Harf "},
};

const char* const completion_signal_labels[UI_LANGUAGE_COUNT][2] = {
    {"Once ", "Repeat "},
    {"一次 ", "重复 "},
    {"一カイ ", "リピート "},
    {"Einmal ", "Wiederhol."},
    {"Une fois ", "Répéter "},
    {"Один раз ", "Повторить "},
    {"Wonce ", "Repark "},
};

const char* const on_off_labels[UI_LANGUAGE_COUNT][2] = {
    {"OFF ", "ON "},
    {"关 ", "开 "},
    {"OFF ", "ON "},
    {"OFF ", "ON "},
    {"OFF ", "ON "},
    {"Выкл ", "Вкл "},
    {"WOFF ", "ARN "},
};

const char* const task_limit_disabled_labels[UI_LANGUAGE_COUNT] = {
    "OFF ",
    "关闭 ",
    "オフ",
    "AUS ",
    "Fermé",
    "Выкл",
    "WOFF ",
};

/* Shared names and questions. */

const char* const battery_type_names[BATTERY_CHEMISTRY_COUNT] = {
    [BATTERY_CHEMISTRY_LIPO]      = "LiPo",
    [BATTERY_CHEMISTRY_LI_ION]    = "Li-ion",
    [BATTERY_CHEMISTRY_LIFE]      = "LiFe",
    [BATTERY_CHEMISTRY_LIHV]      = "LiHV",
    [BATTERY_CHEMISTRY_NIMH]      = "NiMH",
    [BATTERY_CHEMISTRY_NICD]      = "NiCd",
    [BATTERY_CHEMISTRY_LEAD_ACID] = "PB",
};

const char* const factory_reset_question[UI_LANGUAGE_COUNT] = {
    "Restore Factory Settings?",
    "恢复出厂设置?",
    "ショキカスル?",
    "Werkseinst. Reset?",
    "Réglages d'usine?",
    "Сброс к завод.наст?",
    "Restore Farftory Barkings?",
};

const char* const system_upgrade_question[UI_LANGUAGE_COUNT] = {
    "System Upgrade?",
    "系统升级?",
    "システムコウシン?",
    "Sys. Upgrade?",
    "Mise à jour système?",
    "Обновление системы?",
    "Sysarf Upbark?",
};

const char* const dc_input_profile_labels[UI_LANGUAGE_COUNT][3] = {
    {"Adapter", "Battery", "PSA100"},
    {"适配器 ", "电池 ", "PSA100 "},
    {"アダプタ ", "バッテリ ", "PSA100 "},
    {"Adapter", "Batterie", "PSA100"},
    {"Adaptateur", "Batterie", "PSA100"},
    {"Адаптер", "Батарея", "PSA100"},
    {"Adarker", "Barkery", "PSA100"},
};

const char* const task_mode_labels[UI_LANGUAGE_COUNT][BATTERY_CHEMISTRY_COUNT][TASK_MODE_LABEL_COUNT] = {
    {
        [BATTERY_CHEMISTRY_LIPO]      = {"Balance CHG", "Charge", "Storage", "Discharge", "Parallel"},
        [BATTERY_CHEMISTRY_LI_ION]    = {"Balance CHG", "Charge", "Storage", "Discharge", "Parallel"},
        [BATTERY_CHEMISTRY_LIFE]      = {"Balance CHG", "Charge", "Storage", "Discharge", "Parallel"},
        [BATTERY_CHEMISTRY_LIHV]      = {"Balance CHG", "Charge", "Storage", "Discharge", "Parallel"},
        [BATTERY_CHEMISTRY_NIMH]      = {"Charge", "Re-Peak", "Cycle_C_D", "Cycle_D_C", "Discharge"},
        [BATTERY_CHEMISTRY_NICD]      = {"Charge", "Re-Peak", "Cycle_C_D", "Cycle_D_C", "Discharge"},
        [BATTERY_CHEMISTRY_LEAD_ACID] = {"Normal", "AGM Charge", "Cold Charge", "Discharge", NULL},
    },
    {
        [BATTERY_CHEMISTRY_LIPO]      = {"平衡充 ", "充电 ", "存储 ", "放电 ", "并充 "},
        [BATTERY_CHEMISTRY_LI_ION]    = {"平衡充 ", "充电 ", "存储 ", "放电 ", "并充 "},
        [BATTERY_CHEMISTRY_LIFE]      = {"平衡充 ", "充电 ", "存储 ", "放电 ", "并充 "},
        [BATTERY_CHEMISTRY_LIHV]      = {"平衡充 ", "充电 ", "存储 ", "放电 ", "并充 "},
        [BATTERY_CHEMISTRY_NIMH]      = {"充电 ", "再次充饱 ", "循环充-放 ", "循环放-充 ", "放电 "},
        [BATTERY_CHEMISTRY_NICD]      = {"充电 ", "再次充饱 ", "循环充-放 ", "循环放-充 ", "放电 "},
        [BATTERY_CHEMISTRY_LEAD_ACID] = {"标准充电 ", "AGM充电", "低温充电 ", "放电 ", NULL},
    },
    {
        [BATTERY_CHEMISTRY_LIPO]      = {"バランスCHG", "チャージ ", "ストレージ ", "ホウデン ", "ヘイレツ "},
        [BATTERY_CHEMISTRY_LI_ION]    = {"バランスCHG", "チャージ ", "ストレージ ", "ホウデン ", "ヘイレツ "},
        [BATTERY_CHEMISTRY_LIFE]      = {"バランスCHG", "チャージ ", "ストレージ ", "ホウデン ", "ヘイレツ "},
        [BATTERY_CHEMISTRY_LIHV]      = {"バランスCHG", "チャージ ", "ストレージ ", "ホウデン ", "ヘイレツ "},
        [BATTERY_CHEMISTRY_NIMH]      = {"チャージ ", "リピーク ", "サイクルC_D", "サイクルD_C", "ホウデン "},
        [BATTERY_CHEMISTRY_NICD]      = {"チャージ ", "リピーク ", "サイクルC_D", "サイクルD_C", "ホウデン "},
        [BATTERY_CHEMISTRY_LEAD_ACID] = {"ノーマル ", "AGMチャージ", "コールドC ", "ホウデン ", NULL},
    },
    {
        [BATTERY_CHEMISTRY_LIPO]      = {"Balance CHG", "Laden", "Lagern", "Entladen", "Parallel"},
        [BATTERY_CHEMISTRY_LI_ION]    = {"Balance CHG", "Laden", "Lagern", "Entladen", "Parallel"},
        [BATTERY_CHEMISTRY_LIFE]      = {"Balance CHG", "Laden", "Lagern", "Entladen", "Parallel"},
        [BATTERY_CHEMISTRY_LIHV]      = {"Balance CHG", "Laden", "Lagern", "Entladen", "Parallel"},
        [BATTERY_CHEMISTRY_NIMH]      = {"Laden", "Re-Peak", "Zyklus L-E", "Zyklus E-L", "Entladen"},
        [BATTERY_CHEMISTRY_NICD]      = {"Laden", "Re-Peak", "Zyklus L-E", "Zyklus E-L", "Entladen"},
        [BATTERY_CHEMISTRY_LEAD_ACID] = {"Normal", "Laden AGM", "Kalt Laden", "Entladen", NULL},
    },
    {
        [BATTERY_CHEMISTRY_LIPO]      = {"CHG-Equil.", "Charge", "Stockage", "Décharge", "Parallèle"},
        [BATTERY_CHEMISTRY_LI_ION]    = {"CHG-Equil.", "Charge", "Stockage", "Décharge", "Parallèle"},
        [BATTERY_CHEMISTRY_LIFE]      = {"CHG-Equil.", "Charge", "Stockage", "Décharge", "Parallèle"},
        [BATTERY_CHEMISTRY_LIHV]      = {"CHG-Equil.", "Charge", "Stockage", "Décharge", "Parallèle"},
        [BATTERY_CHEMISTRY_NIMH]      = {"Charge", "Re-Peak", "Cycle-C-D", "Cycle-D-C", "Décharge"},
        [BATTERY_CHEMISTRY_NICD]      = {"Charge", "Re-Peak", "Cycle-C-D", "Cycle-D-C", "Décharge"},
        [BATTERY_CHEMISTRY_LEAD_ACID] = {"Normal", "Charge AGM", "Ch. Froid", "Décharge", NULL},
    },
    {
        [BATTERY_CHEMISTRY_LIPO]      = {"Заряд баланс", "Зарядка", "Хранение", "Разрядка", "Parallèle"},
        [BATTERY_CHEMISTRY_LI_ION]    = {"Заряд баланс", "Зарядка", "Хранение", "Разрядка", "Parallèle"},
        [BATTERY_CHEMISTRY_LIFE]      = {"Заряд баланс", "Зарядка", "Хранение", "Разрядка", "Parallèle"},
        [BATTERY_CHEMISTRY_LIHV]      = {"Заряд баланс", "Зарядка", "Хранение", "Разрядка", "Parallèle"},
        [BATTERY_CHEMISTRY_NIMH]      = {"Зарядка", "Повт. CHG", "Заряд-разряд", "Разряд-заряд", "Разрядка"},
        [BATTERY_CHEMISTRY_NICD]      = {"Зарядка", "Повт. CHG", "Заряд-разряд", "Разряд-заряд", "Разрядка"},
        [BATTERY_CHEMISTRY_LEAD_ACID] = {"Стандартный", "Зарядка AGM", "Хол.Зарядка", "Разрядка", NULL},
    },
    [UI_LANGUAGE_DOGLISH] =
        {
            [BATTERY_CHEMISTRY_LIPO]      = {"Barklance CHG", "Charf", "Storaf", "Discharf", "Pararf"},
            [BATTERY_CHEMISTRY_LI_ION]    = {"Barklance CHG", "Charf", "Storaf", "Discharf", "Pararf"},
            [BATTERY_CHEMISTRY_LIFE]      = {"Barklance CHG", "Charf", "Storaf", "Discharf", "Pararf"},
            [BATTERY_CHEMISTRY_LIHV]      = {"Barklance CHG", "Charf", "Storaf", "Discharf", "Pararf"},
            [BATTERY_CHEMISTRY_NIMH]      = {"Charf", "Re-Bark", "Cycle_C_D", "Cycle_D_C", "Discharf"},
            [BATTERY_CHEMISTRY_NICD]      = {"Charf", "Re-Bark", "Cycle_C_D", "Cycle_D_C", "Discharf"},
            [BATTERY_CHEMISTRY_LEAD_ACID] = {"Norwoof", "AGM Charf", "Cold Charf", "Discharf", NULL},
        },
};

/* Prompts, warnings, and captions that currently have English text only. */

const char* const calibration_caption[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "Calibration",
};

const char* const calibration_reference_caption[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "Set Vref:",
};

const char* const supply_voltage_caption[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "Supply Voltage:",
};

const char* const calibrate_caption[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "Calibrate:",
};

const char* const confirmation_yes[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "YES",
};

const char* const confirmation_no[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "NO",
};

const char* const confirmation_yes_colored[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "#00ff00 YES#",
};

const char* const confirmation_no_colored[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "#ff0000 NO#",
};

const char* const dc_output_follows_input_warning[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "Output follows input.\nDo not connect a battery.",
};

const char* const dc_output_battery_warning[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "Do not connect a battery.",
};

const char* const passthru_caption[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "Passthru",
};

const char* const startup_warning_title[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "WARNING!",
};

const char* const startup_supervision_warning[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "NEVER USE THE \nCHARGER\nUNSUPERVISED!",
};

const char* const startup_battery_warning[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] =
        "Batteries pose a risk of fire & explosion if not properly handled. Follow instructions and precautions.",
};

const char* const calibration_stopped_caption[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "< Stop >",
};

const char* const calibration_success_caption[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "< SUCCESS >",
};

const char* const resistance_test_question[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "Start internal\nresistance test?",
};

const char* const resistance_test_busy_message[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "Output is active.\nStop it before\nstarting a test.",
};

const char* const adc_fault_message[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "ADC fault. Power cycle.",
};

const char* const adc2_timeout_message[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "ADC2 voltage sensor stopped.\nPower cycle.",
};

const char* const temperature_sensor_fault_message[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "Temperature sensor fault.\nCheck sensor and power cycle.",
};

const char* const no_available_power_message[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "No output power available.",
};

const char* const smoke_stopper_tripped_message[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "Smoke Stopper tripped.",
};

const char* const smoke_stopper_backfeed_message[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "Output voltage is above input voltage.",
};

const char* const upgrade_simulated_message[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "Upgrade simulated. Flash is frozen.",
};

const char* const upgrade_write_failed_message[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH] = "Upgrade write failed. Retry?",
};

/* Stable English names used by the USB settings dump. */
const char* const language_names_english[UI_LANGUAGE_COUNT] = {
    [UI_LANGUAGE_ENGLISH]  = "English",
    [UI_LANGUAGE_CHINESE]  = "Chinese",
    [UI_LANGUAGE_JAPANESE] = "Japanese",
    [UI_LANGUAGE_GERMAN]   = "German",
    [UI_LANGUAGE_FRENCH]   = "French",
    [UI_LANGUAGE_RUSSIAN]  = "Russian",
    [UI_LANGUAGE_DOGLISH]  = "Doglish",
};
