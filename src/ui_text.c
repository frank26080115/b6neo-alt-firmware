/* Localized labels recovered as UTF-8 strings from stock v2.17. */
#include "ui_text.h"
#include "data/language_string_tables.h"

#include <stddef.h>

#include "nvm_config.h"

ui_language_t ui_selected_language(void)
{
    const uint8_t language = STOCK_SECONDARY_SETTINGS.fields.language_index;
    return language < UI_LANGUAGE_COUNT ? (ui_language_t)language : UI_LANGUAGE_ENGLISH;
}

const char* get_task_mode_label(uint8_t language, battery_chemistry_t chemistry, uint8_t task_mode)
{
    if ((unsigned)chemistry >= BATTERY_CHEMISTRY_COUNT)
    {
        return "";
    }
    if (task_mode == BATTERY_TASK_DISCHARGE_KILL)
    {
        return DISCHARGE_KILL_TASK_LABEL;
    }
    if (task_mode >= TASK_MODE_LABEL_COUNT)
    {
        return "";
    }
    const ui_language_t selected = language < UI_LANGUAGE_COUNT ? (ui_language_t)language : UI_LANGUAGE_ENGLISH;
    const char*         label    = ui_text_or_english(task_mode_labels[selected][chemistry][task_mode],
                                                      task_mode_labels[UI_LANGUAGE_ENGLISH][chemistry][task_mode]);
    return label != NULL ? label : "";
}
