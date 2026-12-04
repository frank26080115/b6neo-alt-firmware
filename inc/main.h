#ifndef B6NEO_MAIN_H
#define B6NEO_MAIN_H

#include <stdbool.h>
#include <stdint.h>

struct _lv_obj_t;

/*
 * Firmware entry point called by the reset handler.
 */

int main(void);

typedef struct
{
    uint8_t           active;
    uint8_t           was_active;
    uint8_t           fault_code;
    struct _lv_obj_t* widget;
} main_fault_overlay_state_t;

extern main_fault_overlay_state_t main_fault_overlay;
extern uint8_t                    charger_second_pending;
extern uint16_t                   active_session_systick_count;
extern uint16_t                   input_supply_baseline_mv;

void service_one_second_housekeeping(void);
void service_active_task_one_second_checks(void);
void show_main_screen_fault_overlay_if_pending(struct _lv_obj_t* parent);
bool dismiss_dashboard_overlays_on_key(void);

#endif /* B6NEO_MAIN_H */
