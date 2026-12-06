#ifndef B6NEO_UI_DEBUG_H
#define B6NEO_UI_DEBUG_H

#if B6NEO_DEBUG
#include "screens.h"

const char* debug_selected_ui_item(b6neo_screen_id_t screen);
/* Returns NULL on success, or an error message for the console. */
const char* debug_set_selected_ui_value(const char* argument);

b6neo_screen_id_t debug_displayed_screen(void);
const char*       debug_screen_name(b6neo_screen_id_t screen);
void              debug_confirm_dc_input_profile(uint8_t profile);
bool              debug_set_voltage_calibration_reference(int32_t millivolts);
#endif

#endif /* B6NEO_UI_DEBUG_H */
