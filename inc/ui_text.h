#ifndef B6NEO_UI_TEXT_H
#define B6NEO_UI_TEXT_H

#include <stddef.h>
#include <stdint.h>

#include "b6neo_types.h"

extern const char* const factory_reset_question[UI_LANGUAGE_COUNT];
extern const char* const system_upgrade_question[UI_LANGUAGE_COUNT];
extern const char* const battery_type_names[BATTERY_CHEMISTRY_COUNT];
extern const char* const dc_input_profile_labels[UI_LANGUAGE_COUNT][3];

ui_language_t ui_selected_language(void);

/* Unfilled translation slots fall back to the matching English string. */
static inline const char* ui_text_or_english(const char* translated, const char* english)
{
    return translated != NULL ? translated : english;
}

#define UI_TEXT(table, language) ui_text_or_english((table)[(language)], (table)[UI_LANGUAGE_ENGLISH])
#define UI_TEXT_OPTION(table, language, option)                                                                        \
    ui_text_or_english((table)[(language)][(option)], (table)[UI_LANGUAGE_ENGLISH][(option)])

const char* get_task_mode_label(uint8_t language, battery_chemistry_t chemistry, uint8_t task_mode);

#endif /* B6NEO_UI_TEXT_H */
