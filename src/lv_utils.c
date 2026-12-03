/*
 * Application helpers for aligning existing LVGL widgets.
 */

#include "lv_utils.h"

/* Stock v2.17 routines retained for porting review. */
#if 0

/* Align the Charge Setting values and captions to their visible list rows. */
void realign_charge_setting_row_labels(void)

{
  uint uVar1;
  
  lv_obj_align((lv_obj_t *)(*DAT_0801bc68),(lv_obj_t *)(*DAT_0801bc64),8,0xfffffff6,0);
  lv_obj_align((lv_obj_t *)(*battery_cell_value_label_slot_0801bc6c),(lv_obj_t *)(DAT_0801bc64[1]),8,0xfffffffb,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bc70),(lv_obj_t *)(DAT_0801bc64[2]),8,0xfffffff6,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bc74),(lv_obj_t *)(DAT_0801bc64[3]),8,0xfffffff6,0);
  if (*(char *)(DAT_0801bc78 + 5) != '\0') {
    lv_obj_align((lv_obj_t *)(*DAT_0801bc7c),(lv_obj_t *)(DAT_0801bc64[5]),8,0xfffffff6,0);
  }
  if (*(char *)(DAT_0801bc78 + 6) != '\0') {
    lv_obj_align((lv_obj_t *)(*DAT_0801bc80),(lv_obj_t *)(DAT_0801bc64[6]),8,0xfffffff6,0);
  }
  if (*(char *)(DAT_0801bc78 + 4) != '\0') {
    lv_obj_align((lv_obj_t *)(*DAT_0801bc84),(lv_obj_t *)(DAT_0801bc64[4]),8,0xfffffff6,0);
  }
  if (*(char *)(DAT_0801bc78 + 7) != '\0') {
    lv_obj_align((lv_obj_t *)(*DAT_0801bc88),(lv_obj_t *)(DAT_0801bc64[7]),8,0xfffffffb,0);
  }
  if (*(char *)(DAT_0801bc78 + 8) != '\0') {
    lv_obj_align((lv_obj_t *)(*DAT_0801bc8c),(lv_obj_t *)(DAT_0801bc64[8]),8,0xfffffff6,0);
  }
  for (uVar1 = 0; uVar1 < 10; uVar1 = uVar1 + 1 & 0xff) {
    if (*(char *)(DAT_0801bc78 + uVar1) != '\0') {
      lv_obj_align((lv_obj_t *)(*(undefined4 *)(DAT_0801bc90 + uVar1 * 4)),(lv_obj_t *)(DAT_0801bc64[uVar1]),7,0,0);
    }
  }
  return;
}

/* 0x0801BC94 - Align the safety timer, capacity, trickle charge and holding
 * voltage values to their End of Charge rows. */
void realign_end_of_charge_value_labels(void)

{
  lv_obj_align((lv_obj_t *)(*DAT_0801bcf0),(lv_obj_t *)(*DAT_0801bcec),8,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bcf4),(lv_obj_t *)(DAT_0801bcec[1]),8,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bcf8),(lv_obj_t *)(DAT_0801bcec[2]),8,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bcfc),(lv_obj_t *)(DAT_0801bcec[3]),8,0,0);
  return;
}

/* 0x0801BD00 - Align the five setting values to their respective list rows. */
void realign_preference_value_labels(void)

{
  lv_obj_align((lv_obj_t *)(*DAT_0801bd70),(lv_obj_t *)(*DAT_0801bd6c),8,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bd74),(lv_obj_t *)(DAT_0801bd6c[1]),8,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bd78),(lv_obj_t *)(DAT_0801bd6c[2]),8,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bd7c),(lv_obj_t *)(DAT_0801bd6c[3]),8,0,0);
  lv_obj_align((lv_obj_t *)(*DAT_0801bd80),(lv_obj_t *)(DAT_0801bd6c[4]),8,0,0);
  return;
}

#endif
