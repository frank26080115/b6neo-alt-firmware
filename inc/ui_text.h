#ifndef B6NEO_UI_TEXT_H
#define B6NEO_UI_TEXT_H

#include <stdint.h>

#include "b6neo_types.h"

extern const char* const factory_reset_question[6];
extern const char* const system_upgrade_question[6];
extern const char* const battery_type_names[BATTERY_CHEMISTRY_COUNT];
extern const char* const dc_input_profile_labels[6][3];

const char* get_task_mode_label(uint8_t language, battery_chemistry_t chemistry, uint8_t task_mode);

#endif /* B6NEO_UI_TEXT_H */
