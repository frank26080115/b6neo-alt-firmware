/*
 * Internal flash access on top of the STM32 HAL.
 *
 * Own bounds and alignment checks, erase-page handling, halfword programming, and operation status.
 * Coordinate partial-page updates with the caller because settings and calibration records may share erase
 * pages. The settings, calibration, and upgrade modules define record formats.
 */

#include "middle/flash_nvm.h"

/* Stock v2.17 decompilation copied here for porting review.
 * The stock erase path only snapshots half of a 2 KiB page before rewriting it.
 * Keep these routines out of the build until complete-page preservation and
 * range checks are in place. The HAL already supplies the flash primitives.
 */
#if 0

/* 0x080236EC - Write a count of halfwords, with page erase and rewrite when required. */
/* The erase path copies 0x400 bytes into scratch but programs 0x400 halfwords.
 * Both calibration records are in the same firmware-defined 0x800-byte page.
 * Page preservation therefore depends on stale scratch for untouched bytes
 * in the upper half. This path is documented as observed in Thumb. */
char write_internal_flash_halfwords(int param_1,uint param_2,uint param_3)

{
  undefined4 *puVar1;
  char *pcVar2;
  char cVar3;
  uint uVar4;
  uint uVar5;
  uint uVar6;
  uint uVar7;
  undefined4 local_28;

  local_28 = 0;
  if ((param_2 < 0x8000000) || (DAT_08023804 <= param_2)) {
    return '\x01';
  }
  HAL_FLASH_Unlock();
  uVar6 = param_2 + 0xf8000000 >> 0xb;
  uVar7 = (param_2 & 0x7ff) >> 1;
  uVar4 = 0x400 - uVar7;
  if ((int)param_3 <= (int)(0x400 - uVar7)) {
    uVar4 = param_3;
  }
  do {
    copy_flash_halfwords(DAT_08023808,uVar6 * 0x800 + 0x8000000,0x400);
    puVar1 = DAT_0802380c;
    uVar5 = 0;
    while (((int)uVar5 < (int)uVar4 && (*(short *)(DAT_08023808 + (uVar7 + uVar5) * 2) == -1))) {
      uVar5 = uVar5 + 1 & 0xffff;
    }
    if ((int)uVar5 < (int)uVar4) {
      *DAT_0802380c = 0;
      puVar1[2] = uVar6 * 0x800 + 0x8000000;
      puVar1[3] = 1;
      cVar3 = HAL_FLASHEx_Erase(DAT_0802380c,&local_28);
      pcVar2 = DAT_08023810;
      *DAT_08023810 = cVar3;
      if (*pcVar2 != '\0') {
code_r0x080237fa:
        HAL_FLASH_Lock();
        return *DAT_08023810;
      }
      for (uVar5 = 0; (int)uVar5 < (int)uVar4; uVar5 = uVar5 + 1 & 0xffff) {
        *(undefined2 *)(DAT_08023808 + (uVar5 + uVar7) * 2) = *(undefined2 *)(param_1 + uVar5 * 2);
      }
      cVar3 = program_flash_halfwords(uVar6 * 0x800 + 0x8000000,DAT_08023808,0x400);
      pcVar2 = DAT_08023810;
      *DAT_08023810 = cVar3;
      cVar3 = *pcVar2;
    }
    else {
      cVar3 = program_flash_halfwords(param_2,param_1,uVar4);
      pcVar2 = DAT_08023810;
      *DAT_08023810 = cVar3;
      cVar3 = *pcVar2;
    }
    if ((cVar3 != '\0') || (param_3 == uVar4)) goto code_r0x080237fa;
    uVar6 = uVar6 + 1;
    uVar7 = 0;
    param_1 = param_1 + uVar4 * 2;
    param_2 = param_2 + uVar4;
    param_3 = param_3 - uVar4 & 0xffff;
    if (param_3 < 0x401) {
      uVar4 = param_3;
    }
    else {
      uVar4 = 0x400;
    }
  } while( true );
}

/* 0x08023814 - Program a sequence of 16-bit values through HAL_FLASH_Program. */
char program_flash_halfwords(int param_1,int param_2,int param_3)

{
  char *pcVar1;
  char cVar2;
  uint uVar3;

  for (uVar3 = 0; (int)uVar3 < param_3; uVar3 = uVar3 + 1 & 0xffff) {
    cVar2 = HAL_FLASH_Program(1,param_1,*(undefined2 *)(param_2 + uVar3 * 2),0);
    pcVar1 = DAT_08023854;
    *DAT_08023854 = cVar2;
    param_1 = param_1 + 2;
    if (*pcVar1 != '\0') break;
  }
  return *DAT_08023854;
}

void copy_flash_halfwords(undefined2 *destination,undefined2 *source,int byte_count)

{
  undefined2 *puVar1;

  puVar1 = (undefined2 *)((int)source + byte_count);
  for (; source < puVar1; source = source + 1) {
    *destination = *source;
    destination = destination + 1;
  }
  return;
}

#endif
