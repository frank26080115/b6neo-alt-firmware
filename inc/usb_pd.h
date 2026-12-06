#ifndef B6NEO_USB_PD_H
#define B6NEO_USB_PD_H

#include <stdbool.h>

#include "b6neo_types.h"
#include "charge_mgnt.h"
#include "nvm_config.h"
#include "stm32f1xx_hal_def.h"

/*
 * USB-C PD input setup, service, and capability status interfaces.
 */

/* Last decoded controller report, shared with the display and power budget. */
extern usb_pd_input_status_t usb_pd_input_status;
extern uint8_t               usb_pd_setup_result;
extern uint8_t               usb_pd_poll_result;
extern uint8_t               usb_pd_source_active;

HAL_StatusTypeDef configure_usb_pd_input_controller(void);
HAL_StatusTypeDef poll_usb_pd_input_status(void);
bool              usb_pd_reports_input_ready(void);
bool              usb_pd_reports_dc_input(void);
void              restart_dc_input_startup_window(void);
void              refresh_input_source_and_voltage_status(volatile charger_input_status_t* input,
                                                          secondary_settings_record_t*     settings);

#endif /* B6NEO_USB_PD_H */
