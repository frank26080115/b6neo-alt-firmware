#ifndef B6NEO_FACTORY_CALIBRATION_H
#define B6NEO_FACTORY_CALIBRATION_H

#ifndef B6NEO_USE_OLD_FACTORY_CALIBRATION
#include "lvgl.h"
#include "misc_io.h"

void open_factory_calibration_wizard(lv_obj_t* screen);
void close_factory_calibration_wizard(void);
void update_factory_calibration_wizard(void);
void handle_factory_calibration_key(b6neo_keypad_action_t action);
bool factory_calibration_uses_defaults(void);
void service_factory_calibration_capture(void);
void guard_factory_calibration_current(float current_ma);
void drive_factory_calibration_discharge(uint16_t measured_ma);

bool save_factory_calibration_measurements(uint16_t        input_mv,
                                           uint16_t        output_mv,
                                           float           input_count,
                                           float           output_count,
                                           float           loaded_current_count,
                                           float           zero_current_count,
                                           const uint32_t* cell_counts);

#if B6NEO_DEBUG
const char* factory_calibration_selection(void);
bool        factory_calibration_set_reference(int32_t millivolts);
#endif
#endif

#endif
