/*
 * Firmware entry point and top-level application loop.
 *
 * Plan to hand off board bring-up to init.c, then schedule control, input and display updates, and USB
 * service work. Define when each service runs so UI and diagnostics cannot stall the charger control loop.
 *
 * The initial bring-up sends a periodic greeting over USB CDC.
 */

#include "main.h"

#include "middle/usb_cdc.h"
#include "platform/system_clock.h"
#include "stm32f1xx_hal.h"

int main(void)
{
    static const char greeting[] = "hello world\r\n";
    const uint32_t greeting_interval_ms = 1000U;

    if (HAL_Init() == HAL_OK && system_clock_configure_usb() && usb_cdc_init())
    {
        uint32_t last_greeting = HAL_GetTick() - greeting_interval_ms;
        for (;;)
        {
            uint32_t now = HAL_GetTick();
            if (now - last_greeting >= greeting_interval_ms &&
                usb_cdc_write(greeting, sizeof(greeting) - 1U) == sizeof(greeting) - 1U)
            {
                last_greeting = now;
            }
            __WFI();
        }
    }

    for (;;)
    {
        __WFI();
    }
}

void SysTick_Handler(void)
{
    HAL_IncTick();
}

/* Stock v2.17 routine retained for porting review. */
#if 0

undefined4 lv_keypad_read_callback(undefined4 param_1,undefined4 param_2)

{
  poll_keypad_action_and_beep();
  switch(*literal_active_screen_id_ptr) {
  case 1:
    handle_main_charger_screen_input(*DAT_0802c71c,2);
    break;
  case 2:
    handle_cell_monitor_input(*DAT_0802c71c,2);
    break;
  case 3:
    handle_charge_setting_keypad(param_2);
    break;
  case 4:
    handle_system_settings_menu_input(param_2);
    break;
  case 5:
    handle_preference_menu_input(param_2);
    break;
  case 6:
    handle_system_info_input(param_2);
    break;
  case 7:
    handle_task_parameters_input(param_2);
    break;
  case 8:
    handle_factory_settings_input(param_2);
    break;
  case 9:
    handle_calibration_and_output_debug_input(param_2);
    break;
  case 10:
    handle_voltage_calibration_keys(param_2);
    break;
  case 0xb:
    handle_dc_power_menu_input(param_2);
    break;
  case 0xc:
    handle_battery_meter_input(param_2);
    break;
  case 0xd:
    handle_system_upgrade_input(param_2);
    break;
  case 0xe:
    handle_regulatory_input(param_2);
    break;
  case 0xf:
    handle_dc_input_source_menu_input(param_2);
  }
  return 0;
}

/* 0x0802A0B8 - Create the main dashboard fault overlay when a new fault is latched. */
void show_main_screen_fault_overlay_if_pending(lv_obj_t *param_1)

{
  char *pcVar1;
  uint uVar2;
  lv_obj_t *iVar3;
  
  uVar2 = HAL_GetTick();
  if (2000 < uVar2) {
    if (*DAT_0802a140 == '\0') {
      if (*DAT_0802a14c == '\0') {
        *DAT_0802a148 = '\0';
      }
      else {
        *DAT_0802a148 = '\x01';
        *DAT_0802a144 = *DAT_0802a14c;
      }
    }
    else {
      *DAT_0802a144 = *DAT_0802a140;
      pcVar1 = DAT_0802a148;
      *DAT_0802a148 = '\x01';
      *pcVar1 = '\x01';
    }
    if (((*DAT_0802a148 == '\x01') && (*DAT_0802a150 == '\0')) && (*DAT_0802a154 == 0)) {
      iVar3 = build_main_screen_fault_overlay(param_1,*DAT_0802a158,*DAT_0802a144);
      *DAT_0802a154 = iVar3;
      *DAT_0802a15c = 1;
    }
    *DAT_0802a150 = *DAT_0802a148;
  }
  return;
}

/* 0x08027670 - Every 1001 SysTicks, update temperature and fan control, set the second flag and increment the seconds field. */
void service_one_second_housekeeping(void)

{
  ushort *puVar1;
  
  puVar1 = one_second_systick_count_ptr_080276a4;
  *one_second_systick_count_ptr_080276a4 = *one_second_systick_count_ptr_080276a4 + 1;
  if (1000 < *puVar1) {
    update_temperature_and_fan_control();
    /* State machines consume this shared flag at 0x20000088.
     * It is a single pending flag, so events can coalesce. */
    *charger_second_pending_ptr_080276a8 = 1;
    *(int *)(charger_runtime_addr_080276ac + 0x3c) = *(int *)(charger_runtime_addr_080276ac + 0x3c) + 1;
    *one_second_systick_count_ptr_080276a4 = 0;
  }
  return;
}

/* 0x08022FCC - Every 1000 active SysTicks, update power and session totals. Check input voltage drift every 20 such updates. */
void service_active_task_one_second_checks(void)

{
  ushort *puVar1;
  byte *pbVar2;
  
  puVar1 = active_session_systick_count_ptr_08023070;
  if (*primary_settings_mode_byte_ptr_0802306c != '\0') {
    *active_session_systick_count_ptr_08023070 = *active_session_systick_count_ptr_08023070 + 1;
    if (999 < *puVar1) {
      adjust_task_power_limit(charger_runtime_addr_08023074);
      accumulate_session_time_and_capacity(charger_runtime_addr_08023074,primary_settings_mode_byte_ptr_0802306c);
      pbVar2 = input_drift_second_count_ptr_08023078;
      *input_drift_second_count_ptr_08023078 = *input_drift_second_count_ptr_08023078 + 1;
      /* Check input drift every 20 active one-second passes.
       * The comparisons below use the stored input voltage baseline. */
      if (0x13 < *pbVar2) {
        if (((int)(uint)*input_voltage_reference_mv_ptr_08023080 < (int)(*(ushort *)(input_status_addr_0802307c + 8) - 1000)) ||
           (*(ushort *)(input_status_addr_0802307c + 8) + 1000 < (uint)*input_voltage_reference_mv_ptr_08023080)) {
          if ((int)(*(ushort *)(input_status_addr_0802307c + 8) - 4000) <= (int)(uint)*input_voltage_reference_mv_ptr_08023080) {
            if ((uint)*input_voltage_reference_mv_ptr_08023080 <= *(ushort *)(input_status_addr_0802307c + 8) + 4000) {
              stop_charger_output_and_clear_mode();
              *input_status_addr_0802307c = 0x1e;
            }
          }
        }
        else {
          *input_voltage_reference_mv_ptr_08023080 = *(ushort *)(input_status_addr_0802307c + 8);
        }
        *input_drift_second_count_ptr_08023078 = 0;
      }
      *active_session_systick_count_ptr_08023070 = 0;
    }
  }
  return;
}

#endif
