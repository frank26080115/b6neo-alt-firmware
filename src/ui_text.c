/* Localized labels recovered as UTF-8 strings from stock v2.17. */
#include "ui_text.h"

#include <stddef.h>

#include "nvm_config.h"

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

/* PSA100 is a SkyRC 20 V power supply. */
const char* const dc_input_profile_labels[UI_LANGUAGE_COUNT][3] = {
    {"Adapter", "Battery", "PSA100"},
    {"适配器 ", "电池 ", "PSA100 "},
    {"アダプタ ", "バッテリ ", "PSA100 "},
    {"Adapter", "Batterie", "PSA100"},
    {"Adaptateur", "Batterie", "PSA100"},
    {"Адаптер", "Батарея", "PSA100"},
    {"Adarker", "Barkery", "PSA100"},
};

/* Lithium and nickel use all five slots. Lead-acid uses four. */
enum
{
    TASK_MODE_LABEL_COUNT = LITHIUM_TASK_PARALLEL_CHARGE + 1
};
static const char* const task_mode_labels[UI_LANGUAGE_COUNT][BATTERY_CHEMISTRY_COUNT][TASK_MODE_LABEL_COUNT] = {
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

ui_language_t ui_selected_language(void)
{
    const uint8_t language = STOCK_SECONDARY_SETTINGS.fields.language_index;
    return language < UI_LANGUAGE_COUNT ? (ui_language_t)language : UI_LANGUAGE_ENGLISH;
}

const char* get_task_mode_label(uint8_t language, battery_chemistry_t chemistry, uint8_t task_mode)
{
    if ((unsigned)chemistry >= BATTERY_CHEMISTRY_COUNT || task_mode >= TASK_MODE_LABEL_COUNT)
    {
        return "";
    }
    const ui_language_t selected = language < UI_LANGUAGE_COUNT ? (ui_language_t)language : UI_LANGUAGE_ENGLISH;
    const char*         label    = ui_text_or_english(task_mode_labels[selected][chemistry][task_mode],
                                                      task_mode_labels[UI_LANGUAGE_ENGLISH][chemistry][task_mode]);
    return label != NULL ? label : "";
}
