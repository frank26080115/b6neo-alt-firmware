/*
 * Persistent user settings.
 *
 * Own settings defaults, record decoding and validation, version handling, and save timing. Coordinate
 * recovery from interrupted writes through middle/flash_nvm.c. Preserve the primary and secondary
 * records together when working with their shared erase page. See docs/flash-memory-map.md.
 */

#include "nvm_config.h"

/* Stock v2.17 decompilation copied here for porting review.
 * The settings records share an erase page. In the stock flow,
 * save_pending_settings handles a factory reset that also restores the active
 * calibration, and load_and_validate_settings can trigger an identity write.
 */
#if 0

void load_and_validate_settings(void)

{
  bool bVar1;
  byte *pbVar2;

  copy_flash_halfwords(primary_settings_ram_ptr,primary_settings_flash_address,0x89);
  copy_flash_halfwords(secondary_settings_ram_ptr,secondary_settings_flash_address,0x23);
  pbVar2 = DAT_0801c030;
  *DAT_0801c030 = secondary_settings_ram_ptr[0x1d];
  pbVar2[1] = secondary_settings_ram_ptr[0x1e];
  bVar1 = false;
  if ((6 < (byte)primary_settings_ram_ptr[2]) || (6 < (byte)primary_settings_ram_ptr[2])) {
    bVar1 = true;
  }
  if ((primary_settings_ram_ptr[3] == '\0') || (0x14 < (byte)primary_settings_ram_ptr[3])) {
    bVar1 = true;
  }
  if ((*(ushort *)(primary_settings_ram_ptr + 0x3a) < 100) || (*(ushort *)(primary_settings_ram_ptr + 0x3a) < 100)) {
    bVar1 = true;
  }
  if (((0x2d < (byte)primary_settings_ram_ptr[0x86]) || (0x2d < (byte)primary_settings_ram_ptr[0x87])) ||
     (0x2d < (byte)primary_settings_ram_ptr[0x88])) {
    bVar1 = true;
  }
  if ((*(ushort *)(primary_settings_ram_ptr + 0x7e) < *voltage_preset_limits_ptr) ||
     (voltage_preset_limits_ptr[0xf] < *(ushort *)(primary_settings_ram_ptr + 0x7e))) {
    bVar1 = true;
  }
  if ((*(ushort *)(primary_settings_ram_ptr + 0x80) < voltage_preset_limits_ptr[0x10]) ||
     (voltage_preset_limits_ptr[0x1f] < *(ushort *)(primary_settings_ram_ptr + 0x80))) {
    bVar1 = true;
  }
  if ((*(ushort *)(primary_settings_ram_ptr + 0x82) < voltage_preset_limits_ptr[0x20]) ||
     (voltage_preset_limits_ptr[0x2f] < *(ushort *)(primary_settings_ram_ptr + 0x82))) {
    bVar1 = true;
  }
  if ((*(ushort *)(primary_settings_ram_ptr + 0x84) < voltage_preset_limits_ptr[0x30]) ||
     (voltage_preset_limits_ptr[0x3a] < *(ushort *)(primary_settings_ram_ptr + 0x84))) {
    bVar1 = true;
  }
  if (bVar1) {
    copy_memory_bytes(primary_settings_ram_ptr,primary_settings_defaults_ptr,0x8a);
    copy_memory_bytes(primary_settings_ram_ptr,primary_settings_defaults_ptr,0x8a);
  }
  bVar1 = false;
  if ((*(uint *)(secondary_settings_ram_ptr + 0x14) < 4000) || (24000 < *(uint *)(secondary_settings_ram_ptr + 0x14))) {
    bVar1 = true;
  }
  if (7 < *secondary_settings_ram_ptr) {
    bVar1 = true;
  }
  if ((*(uint *)(secondary_settings_ram_ptr + 4) < 0x14) || (200 < *(uint *)(secondary_settings_ram_ptr + 4))) {
    bVar1 = true;
  }
  if (bVar1) {
    copy_memory_bytes(secondary_settings_ram_ptr,secondary_settings_defaults_ptr,0x24);
  }
  if (0x80 < DAT_0801c030[1]) {
    DAT_0801c030[1] = 0;
  }
  *primary_settings_ram_ptr = 0;
  initialize_flash_identity_record();
  return;
}

void service_pending_settings(void)

{
  int iVar1;

  save_pending_settings();
  if ((*DAT_08023990 != '\0') && (iVar1 = write_settings_records(), iVar1 == 0)) {
    *DAT_08023990 = '\0';
  }
  return;
}

void save_pending_settings(void)

{
  int iVar1;

  if (*DAT_08021c88 != '\0') {
    copy_memory_bytes(DAT_08021c90,primary_settings_defaults_ptr_08021c8c,0x8a);
    copy_memory_bytes(DAT_08021c98,secondary_settings_defaults_ptr_08021c94,0x24);
    iVar1 = write_settings_records();
    if (iVar1 == 0) {
      *DAT_08021c88 = '\0';
    }
    if (*DAT_08021c88 == '\0') {
      load_factory_calibration_table(0xe);
      write_active_calibration_record();
      if (*calibration_flash_write_status_ptr_08021c9c != '\0') {
        *DAT_08021c88 = '\x01';
      }
    }
    lcd_apply_saved_backlight_brightness();
    iVar1 = DAT_08021c90;
    *(undefined2 *)(DAT_08021c90 + 0x78) = *(undefined2 *)(DAT_08021c90 + 0x48);
    *(undefined2 *)(iVar1 + 0x3a) = *(undefined2 *)(iVar1 + 0x48);
    *DAT_08021ca0 = 1;
  }
  return;
}

char write_settings_records(undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  char *pcVar1;
  char cVar2;
  char cVar3;

  *settings_store_status_ptr = '\0';
  cVar2 = primary_settings_match_flash(DAT_0802395c,primary_settings_comparison_buffer_ptr,param_3,param_4,param_4);
  cVar3 = secondary_settings_match_flash(DAT_08023964,secondary_settings_comparison_buffer_ptr);
  *(undefined1 *)(DAT_0802396c + 0x1d) = *DAT_08023968;
  *(undefined1 *)(DAT_0802396c + 0x1e) = DAT_08023968[1];
  if (cVar2 == '\0') {
    cVar2 = write_internal_flash_halfwords(DAT_08023970,DAT_0802395c,0x45);
    pcVar1 = settings_store_status_ptr;
    *settings_store_status_ptr = cVar2;
    if (*pcVar1 != '\0') {
      return *pcVar1;
    }
  }
  if (cVar3 == '\0') {
    cVar2 = write_internal_flash_halfwords(DAT_0802396c,DAT_08023964,0x12);
    pcVar1 = settings_store_status_ptr;
    *settings_store_status_ptr = cVar2;
    if (*pcVar1 != '\0') {
      return *pcVar1;
    }
  }
  return *settings_store_status_ptr;
}

undefined4 primary_settings_match_flash(undefined4 param_1,int param_2)

{
  uint uVar1;

  copy_flash_halfwords(param_2,param_1,0x89);
  uVar1 = 0;
  while( true ) {
    if (0x88 < uVar1) {
      return 1;
    }
    if (*(char *)(param_2 + uVar1) != *(char *)(DAT_0801011c + uVar1)) break;
    uVar1 = uVar1 + 1 & 0xffff;
  }
  return 0;
}

undefined4 secondary_settings_match_flash(undefined4 param_1,int param_2)

{
  uint uVar1;

  copy_flash_halfwords(param_2,param_1,0x23);
  uVar1 = 0;
  while( true ) {
    if (0x22 < uVar1) {
      return 1;
    }
    if (*(char *)(param_2 + uVar1) != *(char *)(DAT_080105d8 + uVar1)) break;
    uVar1 = uVar1 + 1 & 0xffff;
  }
  return 0;
}

#endif
