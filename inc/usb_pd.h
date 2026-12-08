#ifndef B6NEO_USB_PD_H
#define B6NEO_USB_PD_H

#include <stdbool.h>
#include <stddef.h>

#include "b6neo_types.h"
#include "charge_mgnt.h"
#include "nvm_config.h"

/*
 * USB-C PD input setup, service, and capability status interfaces.
 */

/* Last decoded controller report, shared with the display and power budget. */
extern usb_pd_input_status_t usb_pd_input_status;
extern uint8_t               usb_pd_source_active;

typedef struct
{
    uint16_t voltage_mv;
    uint16_t current_ma;
} usb_pd_contract_t;

/* Last complete controller contract since boot. Zero voltage means none seen. */
usb_pd_contract_t usb_pd_last_contract(void);

#if B6NEO_DEBUG
typedef enum
{
    USB_PD_SIMULATION_OFF,
    USB_PD_SIMULATION_DISCONNECTED,
    USB_PD_SIMULATION_27W,
    USB_PD_SIMULATION_65W,
    USB_PD_SIMULATION_100W,
} usb_pd_simulation_t;

void usb_pd_set_simulation(usb_pd_simulation_t mode);
bool usb_pd_simulation_is_active(void);
#endif

void   initialize_usb_pd_input(void);
void   service_usb_pd_input(void);
size_t usb_pd_read_diagnostic(char* output, size_t size);
bool   usb_pd_reports_input_ready(void);
bool   usb_pd_can_use_dc_power_budget(void);
void   restart_dc_input_startup_window(void);
void   refresh_input_source_and_voltage_status(volatile charger_input_status_t* input,
                                               secondary_settings_record_t*     settings);

#endif /* B6NEO_USB_PD_H */
