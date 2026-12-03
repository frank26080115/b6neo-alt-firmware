/*
 * Shared helpers with no device-specific dependencies.
 *
 * Use this file for small helpers shared by more than one module, such as a bounded formatting wrapper if
 * standard snprintf semantics need adaptation. Document truncation and error behavior at the interface. Keep
 * feature-specific helpers with their callers.
 */

#include "misc_utils.h"

/* Stock v2.17 routines retained for porting review. */
#if 0

/* 0x0803F8C4 - Calculate a bounded fixed-point PID increment from target-minus-measured error and its two previous samples. */
undefined4 compute_incremental_pid_step(int *param_1)

{
  undefined4 uVar1;

  param_1[6] = param_1[1] - param_1[2];
  uVar1 = clamp_signed_range((int)(short)(param_1[5] * (param_1[6] + param_1[7] * -2 + param_1[8]) +
                                    param_1[4] * param_1[6] + (param_1[6] - param_1[7]) * param_1[3]
                                   >> 10),-*param_1,*param_1);
  param_1[8] = param_1[7];
  param_1[7] = param_1[6];
  return uVar1;
}

/* 0x0803F91C - Clamp to signed bounds. A selected bound is sign-extended from 16 bits. */
int clamp_signed_range(int value,int lower_bound,int upper_bound)

{
  if (value < lower_bound) {
    value = (int)(short)lower_bound;
  }
  else if (upper_bound < value) {
    value = (int)(short)upper_bound;
  }
  return value;
}

uint format_bounded_output(code *param_1,int param_2,uint param_3,byte *param_4,uint *param_5)

{
  byte bVar1;
  byte *pbVar2;
  int iVar3;
  int *piVar4;
  uint uVar5;
  undefined4 *puVar6;
  uint uVar7;
  char *pcVar8;
  uint uVar9;
  undefined4 uVar10;
  uint uVar11;
  uint uVar12;
  uint uVar13;
  char *pcVar14;
  int iVar15;
  bool bVar16;
  bool bVar17;
  byte *local_28;

  uVar13 = 0;
  local_28 = param_4;
  if (param_2 == 0) {
    param_1 = DAT_0802bdc4;
  }
LAB_0802bd9a:
  while( true ) {
    if (*local_28 == 0) {
      if (uVar13 < param_3) {
        uVar7 = uVar13;
      }
      else {
        uVar7 = param_3 - 1;
      }
      (*param_1)(0,param_2,uVar7,param_3);
      return uVar13;
    }
    if (*local_28 == 0x25) break;
    (*param_1)(*local_28,param_2,uVar13,param_3);
    local_28 = local_28 + 1;
    uVar13 = uVar13 + 1;
  }
  local_28 = local_28 + 1;
  uVar7 = 0;
  do {
    bVar1 = *local_28;
    if (bVar1 == 0x2b) {
      uVar7 = uVar7 | 4;
      local_28 = local_28 + 1;
      bVar16 = true;
    }
    else if (bVar1 < 0x2c) {
      if (bVar1 == 0x20) {
        uVar7 = uVar7 | 8;
        local_28 = local_28 + 1;
        bVar16 = true;
      }
      else {
        if (bVar1 != 0x23) goto LAB_0802b7cc;
        uVar7 = uVar7 | 0x10;
        local_28 = local_28 + 1;
        bVar16 = true;
      }
    }
    else if (bVar1 == 0x2d) {
      uVar7 = uVar7 | 2;
      local_28 = local_28 + 1;
      bVar16 = true;
    }
    else if (bVar1 == 0x30) {
      uVar7 = uVar7 | 1;
      local_28 = local_28 + 1;
      bVar16 = true;
    }
    else {
LAB_0802b7cc:
      bVar16 = false;
    }
  } while (bVar16);
  uVar11 = 0;
  iVar3 = ascii_is_digit(*local_28);
  if (iVar3 == 0) {
    if (*local_28 == 0x2a) {
      uVar11 = *param_5;
      param_5 = param_5 + 1;
      if ((int)uVar11 < 0) {
        uVar7 = uVar7 | 2;
        uVar11 = -uVar11;
      }
      local_28 = local_28 + 1;
    }
  }
  else {
    uVar11 = parse_ascii_decimal(&local_28);
  }
  uVar12 = 0;
  if (*local_28 == 0x2e) {
    uVar7 = uVar7 | 0x400;
    local_28 = local_28 + 1;
    iVar3 = ascii_is_digit(*local_28);
    if (iVar3 == 0) {
      if (*local_28 == 0x2a) {
        uVar12 = *param_5;
        param_5 = param_5 + 1;
        if ((int)uVar12 < 1) {
          uVar12 = 0;
        }
        local_28 = local_28 + 1;
      }
    }
    else {
      uVar12 = parse_ascii_decimal(&local_28);
    }
  }
  bVar1 = *local_28;
  if (bVar1 == 0x6c) {
    uVar9 = uVar7 | 0x100;
    pbVar2 = local_28 + 1;
    if (local_28[1] == 0x6c) {
      uVar9 = uVar7 | 0x300;
      pbVar2 = local_28 + 2;
    }
  }
  else {
    uVar9 = uVar7;
    pbVar2 = local_28;
    if (bVar1 < 0x6d) {
      if (bVar1 == 0x68) {
        uVar9 = uVar7 | 0x80;
        pbVar2 = local_28 + 1;
        if (local_28[1] == 0x68) {
          uVar9 = uVar7 | 0xc0;
          pbVar2 = local_28 + 2;
        }
      }
      else if (bVar1 == 0x6a) {
        uVar9 = uVar7 | 0x200;
        pbVar2 = local_28 + 1;
      }
    }
    else if (bVar1 == 0x74) {
      uVar9 = uVar7 | 0x100;
      pbVar2 = local_28 + 1;
    }
    else if (bVar1 == 0x7a) {
      uVar9 = uVar7 | 0x100;
      pbVar2 = local_28 + 1;
    }
  }
  local_28 = pbVar2;
  bVar1 = *local_28;
  if (bVar1 != 0x65) {
    if (0x65 < bVar1) {
      if (bVar1 != 0x70) {
        if (bVar1 < 0x71) {
          if (bVar1 == 0x66) {
LAB_0802bb8a:
            if (*local_28 == 0x46) {
              uVar9 = uVar9 | 0x20;
            }
            puVar6 = (undefined4 *)((uint)((int)param_5 + 7) & 0xfffffff8);
            uVar13 = FUN_0802a9d0(param_1,param_2,uVar13,param_3,*puVar6,puVar6[1],uVar12,uVar11,
                                  uVar9);
            local_28 = local_28 + 1;
            param_5 = puVar6 + 2;
            goto LAB_0802bd9a;
          }
          if (bVar1 == 0x67) goto LAB_0802bbd0;
          if (bVar1 != 0x69) {
            bVar16 = bVar1 == 0x6f;
            goto joined_r0x0802b932;
          }
        }
        else {
          if (bVar1 == 0x73) {
            pcVar14 = (char *)*param_5;
            if (uVar12 == 0) {
              uVar7 = 0xffffffff;
            }
            else {
              uVar7 = uVar12;
            }
            pcVar8 = pcVar14;
            while ((*pcVar8 != '\0' && (bVar16 = uVar7 != 0, uVar7 = uVar7 - 1, bVar16))) {
              pcVar8 = pcVar8 + 1;
            }
            uVar7 = (int)pcVar8 - (int)pcVar14;
            if ((uVar9 & 0x400) != 0) {
              if (uVar7 < uVar12) {
              }
              else {
                uVar7 = uVar12;
              }
            }
            uVar5 = uVar7;
            if ((uVar9 & 2) == 0) {
              while (uVar5 = uVar7 + 1, uVar7 < uVar11) {
                (*param_1)(0x20,param_2,uVar13,param_3);
                uVar13 = uVar13 + 1;
                uVar7 = uVar5;
              }
            }
            while ((*pcVar14 != '\0' &&
                   (((uVar9 & 0x400) == 0 || (bVar16 = uVar12 != 0, uVar12 = uVar12 - 1, bVar16)))))
            {
              (*param_1)(*pcVar14,param_2,uVar13,param_3);
              uVar13 = uVar13 + 1;
              pcVar14 = pcVar14 + 1;
            }
            if ((uVar9 & 2) != 0) {
              for (; uVar5 < uVar11; uVar5 = uVar5 + 1) {
                (*param_1)(0x20,param_2,uVar13,param_3);
                uVar13 = uVar13 + 1;
              }
            }
            local_28 = local_28 + 1;
            param_5 = param_5 + 1;
            goto LAB_0802bd9a;
          }
          if (bVar1 != 0x75) {
            bVar16 = bVar1 == 0x78;
joined_r0x0802b932:
            if (!bVar16) goto LAB_0802b8fe;
          }
        }
LAB_0802b942:
        if ((*local_28 == 0x78) || (*local_28 == 0x58)) {
          uVar10 = 0x10;
        }
        else if (*local_28 == 0x6f) {
          uVar10 = 8;
        }
        else if (*local_28 == 0x62) {
          uVar10 = 2;
        }
        else {
          uVar10 = 10;
          uVar9 = uVar9 & 0xffffffef;
        }
        if (*local_28 == 0x58) {
          uVar9 = uVar9 | 0x20;
        }
        if ((*local_28 != 0x69) && (*local_28 != 100)) {
          uVar9 = uVar9 & 0xfffffff3;
        }
        if ((uVar9 & 0x400) != 0) {
          uVar9 = uVar9 & 0xfffffffe;
        }
        if ((*local_28 == 0x69) || (*local_28 == 100)) {
          if ((uVar9 & 0x200) == 0) {
            if ((uVar9 & 0x100) == 0) {
              if ((uVar9 & 0x40) == 0) {
                if ((uVar9 & 0x80) == 0) {
                  uVar7 = *param_5;
                }
                else {
                  uVar7 = (uint)(short)(ushort)*param_5;
                }
              }
              else {
                uVar7 = (uint)(byte)*param_5;
              }
              param_5 = param_5 + 1;
              uVar5 = uVar7 >> 0x1f;
              if ((int)uVar7 < 1) {
                uVar7 = -uVar7;
              }
              uVar13 = format_integer_u32(param_1,param_2,uVar13,param_3,uVar7,uVar5,uVar10,uVar12,uVar11,
                                    uVar9);
            }
            else {
              uVar7 = *param_5;
              uVar5 = uVar7 >> 0x1f;
              if ((int)uVar7 < 1) {
                uVar7 = -uVar7;
              }
              uVar13 = format_integer_u32(param_1,param_2,uVar13,param_3,uVar7,uVar5,uVar10,uVar12,uVar11,
                                    uVar9);
              param_5 = param_5 + 1;
            }
          }
          else {
            piVar4 = (int *)((uint)((int)param_5 + 7) & 0xfffffff8);
            iVar3 = *piVar4;
            iVar15 = piVar4[1];
            bVar16 = iVar15 < 0;
            if ((int)(-(uint)(iVar3 != 0) - iVar15) < 0 ==
                (SBORROW4(0,iVar15) != SBORROW4(-iVar15,(uint)(iVar3 != 0)))) {
              bVar17 = iVar3 != 0;
              iVar3 = -iVar3;
              iVar15 = -(uint)bVar17 - iVar15;
            }
            uVar13 = format_integer_u64(param_1,param_2,uVar13,param_3,iVar3,iVar15,bVar16);
            param_5 = (uint *)(piVar4 + 2);
          }
        }
        else if ((uVar9 & 0x200) == 0) {
          if ((uVar9 & 0x100) == 0) {
            if ((uVar9 & 0x40) == 0) {
              if ((uVar9 & 0x80) == 0) {
                uVar7 = *param_5;
              }
              else {
                uVar7 = (uint)(ushort)*param_5;
              }
            }
            else {
              uVar7 = (uint)(byte)*param_5;
            }
            param_5 = param_5 + 1;
            uVar13 = format_integer_u32(param_1,param_2,uVar13,param_3,uVar7,0,uVar10,uVar12,uVar11,uVar9)
            ;
          }
          else {
            uVar7 = *param_5;
            param_5 = param_5 + 1;
            uVar13 = format_integer_u32(param_1,param_2,uVar13,param_3,uVar7,0,uVar10,uVar12,uVar11,uVar9)
            ;
          }
        }
        else {
          puVar6 = (undefined4 *)((uint)((int)param_5 + 7) & 0xfffffff8);
          param_5 = puVar6 + 2;
          uVar13 = format_integer_u64(param_1,param_2,uVar13,param_3,*puVar6,puVar6[1],0);
        }
        local_28 = local_28 + 1;
        goto LAB_0802bd9a;
      }
      uVar7 = *param_5;
      param_5 = param_5 + 1;
      uVar13 = format_integer_u32(param_1,param_2,uVar13,param_3,uVar7,0,0x10,uVar12,8,uVar9 | 0x21);
      local_28 = local_28 + 1;
      goto LAB_0802bd9a;
    }
    if (bVar1 == 0x58) goto LAB_0802b942;
    if (0x58 < bVar1) {
      if (bVar1 == 0x62) goto LAB_0802b942;
      if (bVar1 != 99) {
        bVar16 = bVar1 == 100;
        goto joined_r0x0802b932;
      }
      uVar7 = 1;
      uVar12 = uVar7;
      uVar5 = uVar13;
      if ((uVar9 & 2) == 0) {
        while( true ) {
          uVar7 = uVar12 + 1;
          uVar5 = uVar13;
          if (uVar11 <= uVar12) break;
          (*param_1)(0x20,param_2,uVar13,param_3);
          uVar12 = uVar7;
          uVar13 = uVar13 + 1;
        }
      }
      uVar13 = uVar5 + 1;
      (*param_1)((byte)*param_5,param_2,uVar5,param_3);
      if ((uVar9 & 2) != 0) {
        for (; uVar7 < uVar11; uVar7 = uVar7 + 1) {
          (*param_1)(0x20,param_2,uVar13,param_3);
          uVar13 = uVar13 + 1;
        }
      }
      local_28 = local_28 + 1;
      param_5 = param_5 + 1;
      goto LAB_0802bd9a;
    }
    if (bVar1 == 0x25) {
      (*param_1)(0x25,param_2,uVar13,param_3);
      local_28 = local_28 + 1;
      uVar13 = uVar13 + 1;
      goto LAB_0802bd9a;
    }
    if (bVar1 != 0x45) {
      if (bVar1 == 0x46) goto LAB_0802bb8a;
      bVar16 = bVar1 == 0x47;
LAB_0802b8fe:
      if (bVar16) goto LAB_0802bbd0;
      (*param_1)(*local_28,param_2,uVar13,param_3);
      local_28 = local_28 + 1;
      uVar13 = uVar13 + 1;
      goto LAB_0802bd9a;
    }
  }
LAB_0802bbd0:
  if ((*local_28 == 0x67) || (*local_28 == 0x47)) {
    uVar9 = uVar9 | 0x800;
  }
  if ((*local_28 == 0x45) || (*local_28 == 0x47)) {
    uVar9 = uVar9 | 0x20;
  }
  puVar6 = (undefined4 *)((uint)((int)param_5 + 7) & 0xfffffff8);
  uVar13 = format_float64_conversion(param_1,param_2,uVar13,param_3,*puVar6,puVar6[1],uVar12,uVar11,uVar9);
  local_28 = local_28 + 1;
  param_5 = puVar6 + 2;
  goto LAB_0802bd9a;
}

int elapsed_hal_ticks(int start_tick)

{
  int iVar1;

  iVar1 = HAL_GetTick();
  if (iVar1 < start_tick) {
    start_tick = 0x7fffffff - start_tick;
  }
  else {
    start_tick = -start_tick;
  }
  return iVar1 + start_tick;
}

/* Stock printf wrappers and their formatting helpers. */

undefined4 sprintf_unbounded(undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  undefined4 uVar1;
  undefined4 uStack_10;
  undefined4 local_c;
  undefined4 uStack_8;
  undefined4 uStack_4;

  uStack_10 = param_1;
  local_c = param_2;
  uStack_8 = param_3;
  uStack_4 = param_4;
  uVar1 = vformat_with_output_callback(param_2,&uStack_8,&uStack_10,append_formatted_byte_ptr_0802a38c);
  append_formatted_byte(0,&uStack_10);
  return uVar1;
}

int vformat_with_output_callback(byte *param_1,uint *param_2,undefined4 param_3,code *param_4)

{
  byte bVar1;
  char cVar2;
  int iVar3;
  uint uVar4;
  int iVar5;
  char extraout_r1;
  int *piVar6;
  uint uVar7;
  char *pcVar8;
  undefined1 uVar9;
  uint *puVar10;
  int extraout_r2;
  undefined4 uVar11;
  uint uVar12;
  uint uVar13;
  int iVar14;
  byte *pbVar15;
  char *pcVar16;
  byte *pbVar17;
  uint *puVar18;
  char **unaff_r10;
  uint uVar19;
  undefined4 *puVar20;
  bool bVar21;
  bool bVar22;
  bool bVar23;
  longlong lVar24;
  char *local_88;
  undefined4 local_84;
  char **local_80;
  char *local_7c;
  char **local_78;
  uint local_74;
  undefined1 auStack_70 [32];
  char *local_50;
  char **local_4c;
  char *pcStack_48;
  int local_44;
  byte local_3b [3];
  char *local_38;
  byte *pbStack_34;
  uint *puStack_30;
  undefined4 local_2c;
  code *pcStack_28;

  pcStack_28 = param_4;
  local_2c = param_3;
  puStack_30 = param_2;
  pbStack_34 = param_1;
  iVar14 = 0;
LAB_0802b418:
  uVar4 = (uint)*param_1;
  if (uVar4 == 0) {
    return iVar14;
  }
  if (uVar4 == 0x25) {
    uVar13 = 0;
    pcVar16 = (char *)0x0;
    local_74 = 0;
    while( true ) {
      pbVar15 = param_1 + 1;
      uVar4 = 1 << (*pbVar15 - 0x20 & 0xff);
      if ((uVar4 & DAT_0802b3e4) == 0) break;
      uVar13 = uVar13 | uVar4;
      param_1 = pbVar15;
    }
    if (*pbVar15 == 0x2a) {
      puVar10 = param_2 + 1;
      local_74 = *param_2;
      if ((int)local_74 < 0) {
        uVar13 = uVar13 | 0x2000;
        local_74 = -local_74;
      }
      uVar13 = uVar13 | 2;
      pbVar15 = param_1 + 2;
    }
    else {
      while( true ) {
        puVar10 = param_2;
        if (9 < *pbVar15 - 0x30) break;
        uVar13 = uVar13 | 2;
        local_74 = (uint)*pbVar15 + local_74 * 10 + -0x30;
        pbVar15 = pbVar15 + 1;
      }
    }
    param_1 = pbVar15;
    puVar18 = puVar10;
    if (*pbVar15 == 0x2e) {
      param_1 = pbVar15 + 1;
      uVar13 = uVar13 | 4;
      if (*param_1 == 0x2a) {
        puVar18 = puVar10 + 1;
        pcVar16 = (char *)*puVar10;
        param_1 = pbVar15 + 2;
      }
      else {
        for (; *param_1 - 0x30 < 10; param_1 = param_1 + 1) {
          pcVar16 = (char *)((uint)*param_1 + (int)pcVar16 * 10 + -0x30);
        }
      }
    }
    bVar1 = *param_1;
    if (bVar1 == 0x6c) {
      uVar13 = uVar13 | 0x100000;
LAB_0802b0be:
      if (param_1[1] == bVar1) {
        uVar13 = uVar13 + 0x100000;
        param_1 = param_1 + 1;
      }
    }
    else if (bVar1 < 0x6d) {
      if (bVar1 != 0x4c) {
        if (bVar1 == 0x68) {
          uVar13 = uVar13 | 0x300000;
          goto LAB_0802b0be;
        }
        if (bVar1 != 0x6a) goto LAB_0802b0cc;
        uVar13 = uVar13 | 0x200000;
      }
    }
    else if ((bVar1 != 0x74) && (bVar1 != 0x7a)) goto LAB_0802b0cc;
    param_1 = param_1 + 1;
LAB_0802b0cc:
    uVar4 = (uint)*param_1;
    bVar23 = SBORROW4(uVar4,0x66);
    bVar21 = (int)(uVar4 - 0x66) < 0;
    bVar22 = uVar4 == 0x66;
LAB_0802b0d0:
    while (!bVar22) {
      param_2 = puVar18;
      if (bVar21 == bVar23) {
        if (uVar4 == 0x70) {
          uVar13 = uVar13 | 4;
          pcVar16 = &NMI;
          local_88 = (char *)0x10;
        }
        else if (uVar4 < 0x71) {
          if (uVar4 == 0x67) break;
          if (uVar4 == 0x69) goto LAB_0802b1ea;
          if (uVar4 == 0x6e) {
            uVar4 = (uVar13 & 0x7fffff) >> 0x14;
            if (uVar4 == 2) {
              piVar6 = (int *)*puVar18;
              *piVar6 = iVar14;
              piVar6[1] = iVar14 >> 0x1f;
            }
            else if (uVar4 == 3) {
              *(short *)*puVar18 = (short)iVar14;
            }
            else if (uVar4 == 4) {
              *(char *)*puVar18 = (char)iVar14;
            }
            else {
              *(int *)*puVar18 = iVar14;
            }
            param_2 = puVar18 + 1;
            goto LAB_0802b416;
          }
          if (uVar4 != 0x6f) goto LAB_0802b120;
          local_88 = (char *)0x8;
        }
        else {
          if (uVar4 == 0x73) {
            unaff_r10 = (char **)*puVar18;
            iVar5 = -1;
            goto LAB_0802b17a;
          }
          if (uVar4 == 0x75) {
            local_88 = (char *)0xa;
          }
          else {
            if (uVar4 != 0x78) goto LAB_0802b120;
            local_88 = (char *)0x10;
          }
        }
LAB_0802b288:
        uVar12 = (uVar13 & 0x7fffff) >> 0x14;
        if (uVar12 == 2) {
          puVar10 = (uint *)((uint)((int)puVar18 + 7) & 0xfffffff8);
          param_2 = puVar10 + 2;
          uVar19 = *puVar10;
          uVar7 = puVar10[1];
        }
        else {
          param_2 = puVar18 + 1;
          uVar19 = *puVar18;
          uVar7 = 0;
          if (uVar12 == 3) {
            uVar19 = uVar19 & 0xffff;
          }
          if (uVar12 == 4) {
            uVar19 = uVar19 & 0xff;
          }
        }
        iVar5 = 0;
        if ((int)(uVar13 << 0x1c) < 0) {
          if (uVar4 == 0x70) {
            local_84 = (char *)CONCAT31(local_84._1_3_,0x40);
            iVar5 = 1;
          }
          else if ((local_88 == (char *)0x10) && (uVar19 != 0 || uVar7 != 0)) {
            local_84._0_2_ = CONCAT11(*param_1,0x30);
            iVar5 = 2;
          }
          if ((local_88 == (char *)0x8) &&
             ((uVar19 != 0 || uVar7 != 0 || ((int)(uVar13 << 0x1d) < 0)))) {
            local_84 = (char *)CONCAT31(local_84._1_3_,0x30);
            iVar5 = 1;
            pcVar16 = pcVar16 + -1;
          }
        }
LAB_0802b312:
        lVar24 = CONCAT44(uVar7,uVar19);
        if (uVar4 == 0x58) {
          local_7c = str_0123456789abcdef_0802b3fc;
        }
        else {
          local_7c = str_0123456789abcdef_0802b3e8;
        }
        local_80 = &local_50;
        while( true ) {
          if (lVar24 == 0) break;
          lVar24 = divide_u64_with_remainder((int)lVar24,(int)((ulonglong)lVar24 >> 0x20),local_88,0);
          local_80 = (char **)((int)local_80 + -1);
          *(char *)local_80 = local_7c[extraout_r2];
        }
        pcVar8 = auStack_70 + (0x20 - (int)local_80);
        if ((int)(uVar13 << 0x1d) < 0) {
          uVar13 = uVar13 & 0xfffeffff;
        }
        else {
          pcVar16 = (char *)0x1;
        }
        if ((int)pcVar8 < (int)pcVar16) {
          local_88 = pcVar16 + -(int)pcVar8;
        }
        else {
          local_88 = (char *)0x0;
        }
        local_74 = local_74 - (int)(pcVar8 + (int)(local_88 + iVar5));
        if (-1 < (int)(uVar13 << 0xf)) {
          iVar3 = format_pad_leading_field(local_74,uVar13,local_2c,param_4);
          iVar14 = iVar14 + iVar3;
        }
        for (iVar3 = 0; iVar3 < iVar5; iVar3 = iVar3 + 1) {
          (*param_4)(auStack_70[iVar3 + -0x14],local_2c);
          iVar14 = iVar14 + 1;
        }
        if ((int)(uVar13 << 0xf) < 0) {
          iVar5 = format_pad_leading_field(local_74,uVar13,local_2c,param_4);
          iVar14 = iVar14 + iVar5;
        }
        while (pcVar16 = local_88 + -1, bVar22 = 0 < (int)local_88, local_88 = pcVar16, bVar22) {
          (*param_4)(0x30,local_2c);
          iVar14 = iVar14 + 1;
        }
        while (unaff_r10 = (char **)(pcVar8 + -1), 0 < (int)pcVar8) {
          cVar2 = *(char *)local_80;
          local_80 = (char **)((int)local_80 + 1);
          (*param_4)(cVar2,local_2c);
          iVar14 = iVar14 + 1;
          pcVar8 = (char *)unaff_r10;
        }
        goto LAB_0802b6ae;
      }
      if (uVar4 == 0x58) {
        local_88 = (char *)0x10;
        goto LAB_0802b288;
      }
      if (0x58 < uVar4) {
        if (uVar4 == 99) {
          local_88._0_2_ = (ushort)(byte)*puVar18;
          iVar5 = 1;
          unaff_r10 = &local_88;
LAB_0802b17a:
          param_2 = puVar18 + 1;
          iVar3 = 0;
          if ((int)(uVar13 << 0x1d) < 0) {
            for (; (iVar3 < (int)pcVar16 &&
                   ((iVar3 < iVar5 || (*(char *)((int)unaff_r10 + iVar3) != '\0'))));
                iVar3 = iVar3 + 1) {
            }
          }
          else {
            for (; (iVar3 < iVar5 || (*(char *)((int)unaff_r10 + iVar3) != '\0')); iVar3 = iVar3 + 1
                ) {
            }
          }
          uVar4 = local_74 - iVar3;
          iVar5 = format_pad_leading_field(uVar4,uVar13,local_2c,param_4);
          iVar14 = iVar5 + iVar14 + iVar3;
          while (bVar22 = iVar3 != 0, iVar3 = iVar3 + -1, bVar22) {
            (*param_4)(*(char *)unaff_r10,local_2c);
            unaff_r10 = (char **)((int)unaff_r10 + 1);
          }
          goto LAB_0802b410;
        }
        if (uVar4 == 100) {
LAB_0802b1ea:
          local_88 = (char *)0xa;
          uVar12 = (uVar13 & 0x7fffff) >> 0x14;
          if (uVar12 == 2) {
            puVar10 = (uint *)((uint)((int)puVar18 + 7) & 0xfffffff8);
            param_2 = puVar10 + 2;
            uVar19 = *puVar10;
            uVar7 = puVar10[1];
          }
          else {
            param_2 = puVar18 + 1;
            uVar19 = *puVar18;
            if (uVar12 == 3) {
              uVar19 = (uint)(short)uVar19;
            }
            uVar7 = (int)uVar19 >> 0x1f;
            if (uVar12 == 4) {
              uVar19 = (uint)(char)uVar19;
              uVar7 = (int)uVar19 >> 0x1f;
            }
          }
          if ((int)uVar7 < 0) {
            bVar22 = uVar19 != 0;
            uVar19 = -uVar19;
            uVar7 = -(uint)bVar22 - uVar7;
            uVar9 = 0x2d;
LAB_0802b24a:
            local_84 = (char *)CONCAT31(local_84._1_3_,uVar9);
            iVar5 = 1;
          }
          else {
            if ((int)(uVar13 << 0x14) < 0) {
              uVar9 = 0x2b;
              goto LAB_0802b24a;
            }
            iVar5 = 0;
            if ((uVar13 & 1) != 0) {
              uVar9 = 0x20;
              goto LAB_0802b24a;
            }
          }
          goto LAB_0802b312;
        }
        if (uVar4 != 0x65) goto LAB_0802b120;
        break;
      }
      if (uVar4 == 0) {
        return iVar14;
      }
      bVar23 = SBORROW4(uVar4,0x45);
      bVar21 = (int)(uVar4 - 0x45) < 0;
      bVar22 = uVar4 == 0x45;
      if (!bVar22) goto code_r0x0802b0e2;
    }
    goto LAB_0802b428;
  }
  goto LAB_0802b120;
code_r0x0802b0e2:
  bVar23 = SBORROW4(uVar4,0x46);
  bVar21 = (int)(uVar4 - 0x46) < 0;
  bVar22 = uVar4 == 0x46;
  if (!bVar22) goto code_r0x0802b0e6;
  goto LAB_0802b0d0;
code_r0x0802b0e6:
  if (uVar4 != 0x47) {
LAB_0802b120:
    (*param_4)(uVar4,local_2c);
    iVar14 = iVar14 + 1;
    goto LAB_0802b416;
  }
LAB_0802b428:
  if (-1 < (int)(uVar13 << 0x1d)) {
    pcVar16 = (char *)0x6;
  }
  puVar20 = (undefined4 *)((uint)((int)puVar18 + 7) & 0xfffffff8);
  param_2 = puVar20 + 2;
  uVar11 = *puVar20;
  if ((puVar20[1] & 0x80000000) == 0) {
    if ((int)(uVar13 << 0x14) < 0) {
      local_38 = &DAT_0802b6bc;
    }
    else if ((uVar13 & 1) == 0) {
      local_38 = str_0123456789abcdef_0802b3e8 + 0x10;
    }
    else {
      local_38 = &DAT_0802b6c0;
    }
  }
  else {
    local_38 = &DAT_0802b6b8;
  }
  uVar12 = puVar20[1] & 0x7fffffff;
  if (uVar4 == 0x65) {
LAB_0802b492:
    if ((int)pcVar16 < 0x11) {
      local_88 = pcVar16 + 1;
    }
    else {
      local_88 = (char *)0x11;
    }
    local_84 = (char *)0x0;
    FUN_0802a84c(&local_50,auStack_70,uVar11,uVar12);
    local_7c = pcStack_48;
    local_88 = local_50;
    unaff_r10 = (char **)(pcVar16 + 1);
    local_78 = (char **)0x0;
LAB_0802b55a:
    local_78 = (char **)0x0;
    local_84 = (char *)0x1;
    local_80 = local_4c;
    local_88 = local_50;
    local_7c = pcStack_48;
  }
  else {
    if (uVar4 < 0x66) {
      if (uVar4 == 0x45) goto LAB_0802b492;
      if (uVar4 != 0x46) {
        if (uVar4 == 0x47) goto LAB_0802b504;
        goto LAB_0802b58e;
      }
    }
    else if (uVar4 != 0x66) {
      if (uVar4 != 0x67) goto LAB_0802b58e;
LAB_0802b504:
      if ((int)pcVar16 < 1) {
        pcVar16 = (char *)0x1;
      }
      if ((int)pcVar16 < 0x12) {
        local_88 = pcVar16;
      }
      else {
        local_88 = (char *)0x11;
      }
      local_84 = (char *)0x0;
      FUN_0802a84c(&local_50,auStack_70,uVar11,uVar12);
      local_7c = pcStack_48;
      local_78 = (char **)0x0;
      local_88 = local_50;
      unaff_r10 = (char **)pcVar16;
      if (-1 < (int)(uVar13 << 0x1c)) {
        pcVar8 = pcStack_48;
        if ((int)pcVar16 <= (int)pcStack_48) goto LAB_0802b53e;
        while( true ) {
          unaff_r10 = (char **)pcVar8;
LAB_0802b53e:
          if (((int)unaff_r10 < 2) || (*(char *)((int)unaff_r10 + (int)(local_50 + -1)) != '0'))
          break;
          pcVar8 = (char *)((int)unaff_r10 + -1);
        }
      }
      if (((int)pcVar16 <= (int)local_4c) || ((int)local_4c < -4)) goto LAB_0802b55a;
      if ((int)local_4c < 1) {
        local_78 = local_4c;
        pcVar16 = (char *)((int)unaff_r10 + -(int)local_4c);
LAB_0802b57e:
        unaff_r10 = (char **)pcVar16;
      }
      else {
        pcVar16 = (char *)((int)local_4c + 1);
        if ((int)unaff_r10 < (int)pcVar16) goto LAB_0802b57e;
      }
      local_84 = (char *)((int)local_4c + (1 - (int)local_78));
      local_80 = (char **)0x80000000;
      goto LAB_0802b58e;
    }
    local_84 = (char *)0x1;
    local_80 = (char **)0x80000000;
    local_88 = pcVar16;
    FUN_0802a84c(&local_50,auStack_70,uVar11,uVar12);
    local_7c = pcStack_48;
    local_88 = local_50;
    local_78 = (char **)0x0;
    unaff_r10 = (char **)pcStack_48;
    if (local_44 == 0) {
      unaff_r10 = (char **)((int)local_4c + (int)(pcVar16 + 1));
    }
    iVar5 = (int)pcVar16 - (int)unaff_r10;
    if (-1 < iVar5) {
      unaff_r10 = (char **)(pcVar16 + 1);
      local_78 = (char **)(-1 - iVar5);
    }
    local_84 = (char *)((int)unaff_r10 + -(int)pcVar16);
  }
LAB_0802b58e:
  if ((-1 < (int)(uVar13 << 0x1c)) && ((int)unaff_r10 <= (int)local_84)) {
    local_84 = (char *)0xffffffff;
  }
  local_3b[2] = 0;
  pbVar15 = local_3b + 2;
  if (local_80 != (char **)0x80000000) {
    local_50 = (char *)0x2b;
    iVar5 = 2;
    if ((int)local_80 < 0) {
      local_80 = (char **)-(int)local_80;
      local_50 = (char *)0x2d;
    }
    while ((0 < iVar5 || (local_80 != (char **)0x0))) {
      local_80 = (char **)divide_u32_with_remainder(local_80,10);
      pbVar15 = pbVar15 + -1;
      *pbVar15 = extraout_r1 + 0x30;
      iVar5 = iVar5 + -1;
    }
    pbVar15[-1] = (byte)local_50;
    pbVar15 = pbVar15 + -2;
    *pbVar15 = *param_1 & 0x20 | 0x45;
  }
  pbVar17 = local_3b + (2 - (int)pbVar15);
  local_74 = (local_74 -
             (int)((int)unaff_r10 +
                  (int)(pbVar17 + ((int)local_84 >> 0x1f) + (uint)(*local_38 != '\0')))) - 1;
  if (-1 < (int)(uVar13 << 0xf)) {
    iVar5 = format_pad_leading_field(local_74,uVar13,local_2c,param_4);
    iVar14 = iVar14 + iVar5;
  }
  if (*local_38 != '\0') {
    (*param_4)(*local_38,local_2c);
    iVar14 = iVar14 + 1;
  }
  iVar5 = iVar14;
  pcVar16 = (char *)unaff_r10;
  if ((int)(uVar13 << 0xf) < 0) {
    iVar5 = format_pad_leading_field(local_74,uVar13,local_2c,param_4);
    iVar5 = iVar14 + iVar5;
  }
  while( true ) {
    iVar14 = iVar5;
    unaff_r10 = (char **)(pcVar16 + -1);
    if ((int)pcVar16 < 1) break;
    if (((int)local_78 < 0) || ((int)local_7c <= (int)local_78)) {
      cVar2 = '0';
    }
    else {
      cVar2 = local_88[(int)local_78];
    }
    (*param_4)(cVar2,local_2c);
    local_78 = (char **)((int)local_78 + 1);
    local_84 = local_84 + -1;
    iVar5 = iVar14 + 1;
    pcVar16 = (char *)unaff_r10;
    if (local_84 == (char *)0x0) {
      (*param_4)(0x2e,local_2c);
      iVar5 = iVar14 + 2;
    }
  }
  for (; 0 < (int)pbVar17; pbVar17 = pbVar17 + -1) {
    (*param_4)(*pbVar15,local_2c);
    iVar14 = iVar14 + 1;
    pbVar15 = pbVar15 + 1;
  }
LAB_0802b6ae:
  uVar4 = local_74;
LAB_0802b410:
  iVar5 = format_pad_trailing_spaces(uVar4,uVar13,local_2c,param_4);
  iVar14 = iVar14 + iVar5;
LAB_0802b416:
  param_1 = param_1 + 1;
  goto LAB_0802b418;
}

int format_float64_conversion(code *param_1,undefined4 param_2,int param_3,undefined4 param_4,undefined4 param_5,
                uint param_6,int param_7,uint param_8,uint param_9)

{
  int iVar1;
  uint uVar2;
  undefined4 uVar3;
  uint uVar4;
  undefined4 uVar5;
  undefined4 uVar6;
  undefined4 uVar7;
  char in_ZR;
  bool bVar8;
  char in_CY;
  char cVar9;
  undefined8 uVar10;
  undefined8 uVar11;
  int local_58;
  uint local_54;
  undefined4 local_40;
  undefined4 local_3c;

  compare_float64_reversed_flags(param_5,param_6,param_5,param_6);
  if (((in_ZR == '\0') || (compare_float64_flags(param_5,param_6,0xffffffff,DAT_0802a7f0), in_CY == '\0')) ||
     (compare_float64_reversed_flags(param_5,param_6,0xffffffff,0xffefffff), in_CY == '\0')) {
    iVar1 = FUN_0802a9d0(param_1,param_2,param_3,param_4,param_5,param_6,param_7,param_8,param_9);
  }
  else {
    compare_float64_reversed_flags(param_5,param_6,0,0);
    if (in_CY == '\0') {
      param_6 = param_6 ^ 0x80000000;
    }
    if ((param_9 & 0x400) == 0) {
      param_7 = 6;
    }
    uVar10 = soft_float64_subtract(param_5,param_6 & DAT_0802a7f4 | DAT_0802a7f8,0,DAT_0802a7fc);
    uVar10 = soft_float64_multiply((int)uVar10,(int)((ulonglong)uVar10 >> 0x20),DAT_0802a800,DAT_0802a804);
    uVar11 = int32_to_float64((param_6 >> 0x14 & 0x7ff) - 0x3ff);
    uVar11 = soft_float64_multiply((int)uVar11,(int)((ulonglong)uVar11 >> 0x20),DAT_0802a808,DAT_0802a80c);
    uVar11 = soft_float64_add((int)uVar11,(int)((ulonglong)uVar11 >> 0x20),DAT_0802a810,DAT_0802a814);
    soft_float64_add((int)uVar11,(int)((ulonglong)uVar11 >> 0x20),(int)uVar10,
                 (int)((ulonglong)uVar10 >> 0x20));
    uVar2 = float64_to_int32();
    uVar10 = int32_to_float64(uVar2);
    uVar10 = soft_float64_multiply((int)uVar10,(int)((ulonglong)uVar10 >> 0x20),DAT_0802a818,DAT_0802a81c);
    soft_float64_add((int)uVar10,(int)((ulonglong)uVar10 >> 0x20),0,DAT_0802a820);
    iVar1 = float64_to_int32();
    uVar10 = int32_to_float64(iVar1);
    uVar10 = soft_float64_multiply((int)uVar10,(int)((ulonglong)uVar10 >> 0x20),DAT_0802a824,DAT_0802a828);
    uVar11 = int32_to_float64(uVar2);
    uVar11 = soft_float64_multiply((int)uVar11,(int)((ulonglong)uVar11 >> 0x20),DAT_0802a82c,DAT_0802a830);
    uVar10 = soft_float64_subtract((int)uVar11,(int)((ulonglong)uVar11 >> 0x20),(int)uVar10,
                          (int)((ulonglong)uVar10 >> 0x20));
    uVar5 = (undefined4)((ulonglong)uVar10 >> 0x20);
    uVar7 = (undefined4)uVar10;
    uVar10 = soft_float64_multiply(uVar7,uVar5,uVar7,uVar5);
    uVar6 = (undefined4)((ulonglong)uVar10 >> 0x20);
    uVar3 = (undefined4)uVar10;
    cVar9 = ((iVar1 + 0x3ff) * 0x80000 & 0x80000000U) != 0;
    uVar10 = soft_float64_divide(uVar3,uVar6,0,DAT_0802a834);
    uVar11 = soft_float64_add((int)uVar10,(int)((ulonglong)uVar10 >> 0x20),0,DAT_0802a838,uVar10);
    uVar10 = soft_float64_divide(uVar3,uVar6,(int)uVar11,(int)((ulonglong)uVar11 >> 0x20),uVar10,uVar11);
    uVar10 = soft_float64_add((int)uVar10,(int)((ulonglong)uVar10 >> 0x20),0,DAT_0802a83c);
    uVar10 = soft_float64_divide(uVar3,uVar6,(int)uVar10,(int)((ulonglong)uVar10 >> 0x20));
    uVar11 = soft_float64_subtract(0,0x40000000,uVar7,uVar5);
    uVar10 = soft_float64_add((int)uVar11,(int)((ulonglong)uVar11 >> 0x20),(int)uVar10,
                          (int)((ulonglong)uVar10 >> 0x20));
    uVar11 = soft_float64_multiply(0,0x40000000,uVar7,uVar5);
    uVar10 = soft_float64_divide((int)uVar11,(int)((ulonglong)uVar11 >> 0x20),(int)uVar10,
                          (int)((ulonglong)uVar10 >> 0x20));
    uVar10 = soft_float64_add((int)uVar10,(int)((ulonglong)uVar10 >> 0x20),0,DAT_0802a7f8);
    uVar10 = soft_float64_multiply(0,(iVar1 + 0x3ff) * 0x100000,(int)uVar10,(int)((ulonglong)uVar10 >> 0x20))
    ;
    uVar7 = (undefined4)((ulonglong)uVar10 >> 0x20);
    compare_float64_reversed_flags(param_5,param_6,(int)uVar10,uVar7);
    if (cVar9 == '\0') {
      uVar2 = uVar2 - 1;
      uVar10 = soft_float64_divide((int)uVar10,uVar7,0,DAT_0802a838);
    }
    local_3c = (undefined4)((ulonglong)uVar10 >> 0x20);
    local_40 = (undefined4)uVar10;
    cVar9 = 99 < uVar2;
    if (((int)uVar2 < 100) && (cVar9 = 0xffffff9b < uVar2, -100 < (int)uVar2)) {
      local_54 = 4;
    }
    else {
      local_54 = 5;
    }
    bVar8 = false;
    if ((param_9 & 0x800) != 0) {
      compare_float64_flags(param_5,param_6,DAT_0802a840,DAT_0802a844);
      if (((bool)cVar9 && !bVar8) || (compare_float64_reversed_flags(param_5,param_6,0,DAT_0802a848), cVar9 != '\0'))
      {
        if ((param_7 != 0) && ((param_9 & 0x400) != 0)) {
          param_7 = param_7 + -1;
        }
      }
      else {
        if ((int)uVar2 < param_7) {
          param_7 = (param_7 - uVar2) + -1;
        }
        else {
          param_7 = 0;
        }
        param_9 = param_9 | 0x400;
        local_54 = 0;
        uVar2 = 0;
      }
    }
    if (local_54 < param_8) {
      local_58 = param_8 - local_54;
    }
    else {
      local_58 = 0;
    }
    if (((param_9 & 2) != 0) && (local_54 != 0)) {
      local_58 = 0;
    }
    if (uVar2 != 0) {
      uVar10 = soft_float64_divide(param_5,param_6,local_40,local_3c);
      param_6 = (uint)((ulonglong)uVar10 >> 0x20);
      param_5 = (undefined4)uVar10;
    }
    if (in_CY == '\0') {
      param_6 = param_6 ^ 0x80000000;
    }
    iVar1 = FUN_0802a9d0(param_1,param_2,param_3,param_4,param_5,param_6,param_7,local_58,
                         param_9 & 0xfffff7ff);
    if (local_54 != 0) {
      if ((param_9 & 0x20) == 0) {
        uVar7 = 0x65;
      }
      else {
        uVar7 = 0x45;
      }
      (*param_1)(uVar7,param_2,iVar1,param_4);
      uVar4 = uVar2 >> 0x1f;
      if ((int)uVar2 < 0) {
        uVar2 = -uVar2;
      }
      iVar1 = format_integer_u32(param_1,param_2,iVar1 + 1,param_4,uVar2,uVar4,10,0,local_54 - 1,5);
      if ((param_9 & 2) != 0) {
        for (; (uint)(iVar1 - param_3) < param_8; iVar1 = iVar1 + 1) {
          (*param_1)(0x20,param_2,iVar1,param_4);
        }
      }
    }
  }
  return iVar1;
}

void FUN_0802a9d0(undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4,
                 undefined4 param_5,undefined4 param_6,uint param_7,uint param_8,uint param_9)

{
  bool bVar1;
  undefined *puVar2;
  uint uVar3;
  undefined4 *puVar4;
  uint uVar5;
  undefined4 uVar6;
  undefined4 uVar7;
  uint uVar8;
  uint uVar9;
  undefined4 uVar10;
  char cVar11;
  undefined1 uVar12;
  char in_CY;
  bool bVar13;
  undefined8 uVar14;
  undefined8 uVar15;
  char local_58 [36];
  undefined4 local_34;
  undefined4 uStack_30;
  undefined4 uStack_2c;
  undefined4 uStack_28;

  uVar14 = CONCAT44(param_6,param_5);
  uVar8 = 0;
  cVar11 = '\x01';
  local_34 = param_1;
  uStack_30 = param_2;
  uStack_2c = param_3;
  uStack_28 = param_4;
  compare_float64_reversed_flags(param_5,param_6,param_5,param_6);
  if (cVar11 == '\0') {
    emit_reversed_digits_with_padding(local_34,uStack_30,uStack_2c,uStack_28,&DAT_0802acdc,3,param_8,param_9);
  }
  else {
    compare_float64_reversed_flags(param_5,param_6,0xffffffff,0xffefffff);
    if (in_CY == '\0') {
      emit_reversed_digits_with_padding(local_34,uStack_30,uStack_2c,uStack_28,&DAT_0802ace0,4,param_8,param_9);
    }
    else {
      compare_float64_flags(param_5,param_6,0xffffffff,DAT_0802ace8);
      if (in_CY == '\0') {
        if ((param_9 & 4) == 0) {
          uVar6 = 3;
        }
        else {
          uVar6 = 4;
        }
        if ((param_9 & 4) == 0) {
          puVar2 = &DAT_0802acf4;
        }
        else {
          puVar2 = &DAT_0802acec;
        }
        emit_reversed_digits_with_padding(local_34,uStack_30,uStack_2c,uStack_28,puVar2,uVar6,param_8,param_9);
      }
      else {
        compare_float64_flags(param_5,param_6,0,DAT_0802acf8);
        if ((in_CY == '\0') || (compare_float64_reversed_flags(param_5,param_6,0,DAT_0802acfc), in_CY == '\0')) {
          format_float64_conversion(local_34,uStack_30,uStack_2c,uStack_28,param_5,param_6,param_7,param_8,
                       param_9);
        }
        else {
          compare_float64_reversed_flags(param_5,param_6,0,0);
          bVar1 = in_CY == '\0';
          if (bVar1) {
            uVar14 = soft_float64_subtract(0,0,param_5,param_6);
          }
          uVar10 = (undefined4)((ulonglong)uVar14 >> 0x20);
          uVar6 = (undefined4)uVar14;
          if ((param_9 & 0x400) == 0) {
            param_7 = 6;
          }
          for (; (cVar11 = 0x1f < uVar8, !(bool)cVar11 && (cVar11 = 8 < param_7, 9 < param_7));
              param_7 = param_7 - 1) {
            local_58[uVar8] = '0';
            uVar8 = uVar8 + 1;
          }
          uVar3 = float64_to_int32(uVar6,uVar10);
          uVar14 = int32_to_float64(uVar3);
          uVar14 = soft_float64_reverse_subtract((int)uVar14,(int)((ulonglong)uVar14 >> 0x20),uVar6,uVar10);
          puVar4 = (undefined4 *)(DAT_0802ad00 + param_7 * 8);
          uVar14 = soft_float64_multiply(*puVar4,puVar4[1],(int)uVar14,(int)((ulonglong)uVar14 >> 0x20));
          uVar7 = (undefined4)((ulonglong)uVar14 >> 0x20);
          uVar5 = float64_to_uint32((int)uVar14,uVar7);
          uVar15 = uint32_to_float64(uVar5);
          uVar14 = soft_float64_reverse_subtract((int)uVar15,(int)((ulonglong)uVar15 >> 0x20),(int)uVar14,uVar7);
          uVar7 = (undefined4)((ulonglong)uVar14 >> 0x20);
          uVar12 = 1;
          compare_float64_flags((int)uVar14,uVar7,0,DAT_0802ad04);
          if (cVar11 == '\0') {
            uVar5 = uVar5 + 1;
            uVar14 = uint32_to_float64(uVar5);
            puVar4 = (undefined4 *)(DAT_0802ad00 + param_7 * 8);
            compare_float64_flags((int)uVar14,(int)((ulonglong)uVar14 >> 0x20),*puVar4,puVar4[1]);
            if (!(bool)cVar11 || (bool)uVar12) {
              uVar5 = 0;
              uVar3 = uVar3 + 1;
            }
          }
          else {
            compare_float64_reversed_flags((int)uVar14,uVar7,0,DAT_0802ad04);
            if ((cVar11 != '\0') && ((uVar5 == 0 || ((uVar5 & 1) != 0)))) {
              uVar5 = uVar5 + 1;
            }
          }
          cVar11 = '\x01';
          if (param_7 == 0) {
            uVar14 = int32_to_float64(uVar3);
            uVar14 = soft_float64_reverse_subtract((int)uVar14,(int)((ulonglong)uVar14 >> 0x20),uVar6,uVar10);
            uVar6 = (undefined4)((ulonglong)uVar14 >> 0x20);
            compare_float64_reversed_flags((int)uVar14,uVar6,0,DAT_0802ad04);
            if (((cVar11 != '\0') ||
                (compare_float64_flags((int)uVar14,uVar6,0,DAT_0802ad04), cVar11 == '\0')) &&
               ((uVar3 & 1) != 0)) {
              uVar3 = uVar3 + 1;
            }
          }
          else {
            do {
              uVar9 = uVar8;
              if (0x1f < uVar8) break;
              param_7 = param_7 - 1;
              uVar9 = uVar8 + 1;
              local_58[uVar8] = (char)uVar5 + (char)(uVar5 / 10) * -10 + '0';
              uVar5 = uVar5 / 10;
              uVar8 = uVar9;
            } while (uVar5 != 0);
            while ((uVar9 < 0x20 && (bVar13 = param_7 != 0, param_7 = param_7 - 1, bVar13))) {
              local_58[uVar9] = '0';
              uVar9 = uVar9 + 1;
            }
            uVar8 = uVar9;
            if (uVar9 < 0x20) {
              uVar8 = uVar9 + 1;
              local_58[uVar9] = '.';
            }
          }
          do {
            uVar5 = uVar8;
            if (0x1f < uVar8) break;
            uVar5 = uVar8 + 1;
            local_58[uVar8] = (char)((int)uVar3 % 10) + '0';
            uVar3 = (int)uVar3 / 10;
            uVar8 = uVar5;
          } while (uVar3 != 0);
          if (((param_9 & 2) == 0) && ((param_9 & 1) != 0)) {
            if ((param_8 != 0) && ((bVar1 || ((param_9 & 0xc) != 0)))) {
              param_8 = param_8 - 1;
            }
            for (; (uVar5 < param_8 && (uVar5 < 0x20)); uVar5 = uVar5 + 1) {
              local_58[uVar5] = '0';
            }
          }
          uVar8 = uVar5;
          if (uVar5 < 0x20) {
            if (bVar1) {
              local_58[uVar5] = '-';
              uVar8 = uVar5 + 1;
            }
            else if ((param_9 & 4) == 0) {
              if ((param_9 & 8) != 0) {
                uVar8 = uVar5 + 1;
                local_58[uVar5] = ' ';
              }
            }
            else {
              local_58[uVar5] = '+';
              uVar8 = uVar5 + 1;
            }
          }
          emit_reversed_digits_with_padding(local_34,uStack_30,uStack_2c,uStack_28,local_58,uVar8,param_8,param_9);
        }
      }
    }
  }
  return;
}

void FUN_0802a84c(int *param_1,int param_2,int param_3,uint param_4,uint param_5,int param_6)

{
  int iVar1;
  uint uVar2;
  char extraout_r2;
  int iVar3;
  uint uVar4;
  int iVar5;
  undefined4 uVar6;
  undefined4 uVar7;
  undefined4 uVar8;
  bool bVar9;
  undefined1 uVar10;
  longlong lVar11;
  undefined8 uVar12;
  longlong lVar13;

  uVar2 = 0;
  if (param_3 == 0 && param_4 == 0) {
    if (param_6 == 1) {
      uVar2 = ~param_5;
    }
    *param_1 = (int)&DAT_0802a9c4;
    param_1[1] = uVar2;
    param_1[2] = 1;
    param_1[3] = param_6;
  }
  else {
    iVar5 = (int)(((param_4 >> 0x14) - 0x3ff) * 0x4d10) >> 0x10;
    do {
      while( true ) {
        if (param_6 == 1) {
          uVar2 = -param_5;
        }
        else {
          uVar2 = (iVar5 - param_5) + 1;
        }
        lVar11 = (ulonglong)DAT_0802a9bc << 0x20;
        lVar13 = (ulonglong)DAT_0802a9c0 << 0x20;
        if ((int)uVar2 < 0) {
          uVar4 = -uVar2;
        }
        else {
          uVar4 = uVar2;
        }
        iVar1 = DAT_0802a9c0 + uVar4 * 0x100000;
        while( true ) {
          uVar6 = (undefined4)((ulonglong)lVar11 >> 0x20);
          uVar8 = (undefined4)((ulonglong)lVar13 >> 0x20);
          uVar7 = (undefined4)lVar13;
          if (uVar4 == 0) break;
          if ((uVar4 & 1) != 0) {
            lVar13 = soft_float64_multiply(uVar7,uVar8,(int)lVar11,uVar6);
          }
          lVar11 = soft_float64_multiply((int)lVar11,uVar6);
          uVar4 = (int)uVar4 >> 1;
        }
        uVar10 = 1;
        if ((int)uVar2 < 0) {
          uVar12 = soft_float64_multiply();
          uVar12 = soft_float64_multiply((int)uVar12,(int)((ulonglong)uVar12 >> 0x20),uVar7,uVar8);
        }
        else {
          uVar12 = soft_float64_divide(param_3,param_4,0,iVar1);
          uVar12 = soft_float64_divide((int)uVar12,(int)((ulonglong)uVar12 >> 0x20),uVar7,uVar8);
        }
        bVar9 = true;
        compare_float64_flags();
        if ((bool)uVar10 && !bVar9) {
          soft_float64_add((int)uVar12,(int)((ulonglong)uVar12 >> 0x20),0,DAT_0802a9cc);
          lVar13 = float64_to_uint64();
        }
        else {
          lVar13 = -1;
        }
        iVar1 = 0x10;
        while( true ) {
          if ((lVar13 == 0) || (iVar1 < 0)) break;
          lVar13 = divide_u64_with_remainder((int)lVar13,(int)((ulonglong)lVar13 >> 0x20),10,0);
          *(char *)(param_2 + iVar1) = extraout_r2 + '0';
          iVar1 = iVar1 + -1;
        }
        iVar3 = 0x11 - (iVar1 + 1);
        if (param_6 != 1) break;
        if (lVar13 == 0) {
          iVar5 = (iVar3 - param_5) + -1;
          goto LAB_0802a9ac;
        }
        param_5 = 0x11;
        param_6 = 0;
      }
      bVar9 = true;
      if ((lVar13 == 0) && (iVar3 <= (int)param_5)) {
        if (iVar3 < (int)param_5) {
          bVar9 = false;
          iVar5 = iVar5 + -1;
        }
      }
      else {
        bVar9 = false;
        iVar5 = iVar5 + 1;
      }
    } while (!bVar9);
LAB_0802a9ac:
    param_1[2] = iVar3;
    param_1[3] = param_6;
    *param_1 = iVar1 + 1 + param_2;
    param_1[1] = iVar5;
  }
  return;
}

void format_integer_sign_and_prefix(undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4,
                 int param_5,uint param_6,int param_7,int param_8,uint param_9,uint param_10,
                 uint param_11)

{
  uint uVar1;
  uint uVar2;

  if ((param_11 & 2) == 0) {
    if (((param_10 != 0) && ((param_11 & 1) != 0)) && ((param_7 != 0 || ((param_11 & 0xc) != 0)))) {
      param_10 = param_10 - 1;
    }
    for (; (param_6 < param_9 && (param_6 < 0x20)); param_6 = param_6 + 1) {
      *(undefined1 *)(param_5 + param_6) = 0x30;
    }
    for (; (((param_11 & 1) != 0 && (param_6 < param_10)) && (param_6 < 0x20));
        param_6 = param_6 + 1) {
      *(undefined1 *)(param_5 + param_6) = 0x30;
    }
  }
  if ((param_11 & 0x10) != 0) {
    uVar1 = param_6;
    if (((((param_11 & 0x400) == 0) && (param_6 != 0)) &&
        ((param_6 == param_9 || (param_6 == param_10)))) &&
       ((uVar1 = param_6 - 1, uVar1 != 0 && (param_8 == 0x10)))) {
      uVar1 = param_6 - 2;
    }
    if (((param_8 == 0x10) && ((param_11 & 0x20) == 0)) && (uVar1 < 0x20)) {
      *(undefined1 *)(param_5 + uVar1) = 0x78;
      uVar2 = uVar1 + 1;
    }
    else if (((param_8 == 0x10) && ((param_11 & 0x20) != 0)) && (uVar1 < 0x20)) {
      *(undefined1 *)(param_5 + uVar1) = 0x58;
      uVar2 = uVar1 + 1;
    }
    else {
      uVar2 = uVar1;
      if ((param_8 == 2) && (uVar1 < 0x20)) {
        uVar2 = uVar1 + 1;
        *(undefined1 *)(param_5 + uVar1) = 0x62;
      }
    }
    param_6 = uVar2;
    if (uVar2 < 0x20) {
      param_6 = uVar2 + 1;
      *(undefined1 *)(param_5 + uVar2) = 0x30;
    }
  }
  uVar1 = param_6;
  if (param_6 < 0x20) {
    if (param_7 == 0) {
      if ((param_11 & 4) == 0) {
        if ((param_11 & 8) != 0) {
          uVar1 = param_6 + 1;
          *(undefined1 *)(param_5 + param_6) = 0x20;
        }
      }
      else {
        *(undefined1 *)(param_5 + param_6) = 0x2b;
        uVar1 = param_6 + 1;
      }
    }
    else {
      *(undefined1 *)(param_5 + param_6) = 0x2d;
      uVar1 = param_6 + 1;
    }
  }
  emit_reversed_digits_with_padding(param_1,param_2,param_3,param_4,param_5,uVar1,param_10,param_11);
  return;
}

void format_integer_u32(undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4,
                 uint param_5,undefined4 param_6,uint param_7,undefined4 param_8,undefined4 param_9,
                 uint param_10)

{
  char cVar1;
  char cVar2;
  uint uVar3;
  uint uVar4;
  char local_54 [32];
  undefined4 uStack_34;
  undefined4 local_30;
  undefined4 uStack_2c;
  undefined4 uStack_28;

  uVar3 = 0;
  if (param_5 == 0) {
    param_10 = param_10 & 0xffffffef;
  }
  uVar4 = uVar3;
  if (((param_10 & 0x400) == 0) || (param_5 != 0)) {
    do {
      uVar3 = param_5 - param_7 * (param_5 / param_7);
      cVar1 = (char)uVar3;
      if ((uVar3 & 0xff) < 10) {
        cVar1 = cVar1 + '0';
      }
      else {
        if ((param_10 & 0x20) == 0) {
          cVar2 = 'a';
        }
        else {
          cVar2 = 'A';
        }
        cVar1 = cVar2 + cVar1 + -10;
      }
      uVar3 = uVar4 + 1;
      local_54[uVar4] = cVar1;
      param_5 = param_5 / param_7;
    } while ((param_5 != 0) && (uVar4 = uVar3, uVar3 < 0x20));
  }
  uStack_34 = param_1;
  local_30 = param_2;
  uStack_2c = param_3;
  uStack_28 = param_4;
  format_integer_sign_and_prefix(param_1,param_2,param_3,param_4,local_54,uVar3,param_6,param_7,param_8,param_9,
               param_10);
  return;
}

void format_integer_u64(undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4,
                 int param_5,int param_6,undefined4 param_7,undefined4 param_8,undefined4 param_9,
                 undefined4 param_10,undefined4 param_11,undefined4 param_12,uint param_13)

{
  char cVar1;
  uint extraout_r2;
  undefined4 uVar2;
  uint uVar3;
  uint uVar4;
  longlong lVar5;
  char local_54 [32];
  undefined4 local_34;
  undefined4 uStack_30;
  undefined4 uStack_2c;
  undefined4 uStack_28;

  uVar3 = 0;
  if (param_5 == 0 && param_6 == 0) {
    param_13 = param_13 & 0xffffffef;
  }
  uVar4 = uVar3;
  local_34 = param_1;
  uStack_30 = param_2;
  uStack_2c = param_3;
  uStack_28 = param_4;
  lVar5 = CONCAT44(param_6,param_5);
  if (((param_13 & 0x400) == 0) || (lVar5 = CONCAT44(param_6,param_5), param_5 != 0 || param_6 != 0)
     ) {
    do {
      uVar2 = (undefined4)((ulonglong)lVar5 >> 0x20);
      divide_u64_with_remainder((int)lVar5,uVar2,param_9,param_10);
      if ((extraout_r2 & 0xff) < 10) {
        cVar1 = (char)extraout_r2 + '0';
      }
      else {
        if ((param_13 & 0x20) == 0) {
          cVar1 = 'a';
        }
        else {
          cVar1 = 'A';
        }
        cVar1 = cVar1 + (char)extraout_r2 + -10;
      }
      uVar3 = uVar4 + 1;
      local_54[uVar4] = cVar1;
      lVar5 = divide_u64_with_remainder((int)lVar5,uVar2,param_9,param_10);
    } while ((lVar5 != 0) && (uVar4 = uVar3, uVar3 < 0x20));
  }
  format_integer_sign_and_prefix(local_34,uStack_30,uStack_2c,uStack_28,local_54,uVar3,param_7,param_9,param_11,
               param_12,param_13);
  return;
}

int emit_reversed_digits_with_padding(code *param_1,undefined4 param_2,int param_3,undefined4 param_4,int param_5,
                uint param_6,uint param_7,uint param_8)

{
  int iVar1;
  uint uVar2;
  code *pcVar3;
  int iVar4;

  iVar1 = param_3;
  pcVar3 = param_1;
  iVar4 = param_3;
  if (((param_8 & 2) == 0) && ((param_8 & 1) == 0)) {
    for (uVar2 = param_6; uVar2 < param_7; uVar2 = uVar2 + 1) {
      (*param_1)(0x20,param_2,iVar1,param_4,pcVar3,param_2,iVar4);
      iVar1 = iVar1 + 1;
    }
  }
  while (param_6 != 0) {
    param_6 = param_6 - 1;
    (*param_1)(*(undefined1 *)(param_5 + param_6),param_2,iVar1,param_4,pcVar3,param_2,iVar4);
    iVar1 = iVar1 + 1;
  }
  if ((param_8 & 2) != 0) {
    for (; (uint)(iVar1 - param_3) < param_7; iVar1 = iVar1 + 1) {
      (*param_1)(0x20,param_2,iVar1,param_4,pcVar3,param_2,iVar4);
    }
  }
  return iVar1;
}

int format_pad_leading_field(int param_1,int param_2,undefined4 param_3,code *param_4)

{
  int iVar1;
  undefined4 uVar2;

  iVar1 = 0;
  if (param_2 << 0xf < 0) {
    uVar2 = 0x30;
  }
  else {
    uVar2 = 0x20;
  }
  if (-1 < param_2 << 0x12) {
    while (param_1 = param_1 + -1, -1 < param_1) {
      (*param_4)(uVar2,param_3);
      iVar1 = iVar1 + 1;
    }
  }
  return iVar1;
}

int format_pad_trailing_spaces(int param_1,int param_2,undefined4 param_3,code *param_4)

{
  int iVar1;

  iVar1 = 0;
  if (param_2 << 0x12 < 0) {
    while (param_1 = param_1 + -1, -1 < param_1) {
      (*param_4)(0x20,param_3);
      iVar1 = iVar1 + 1;
    }
  }
  return iVar1;
}

int parse_ascii_decimal(undefined4 *text_cursor)

{
  int iVar1;
  byte *pbVar2;
  int iVar3;

  iVar3 = 0;
  while (iVar1 = ascii_is_digit(*(undefined1 *)*text_cursor), iVar1 != 0) {
    pbVar2 = (byte *)*text_cursor;
    *text_cursor = pbVar2 + 1;
    iVar3 = (*pbVar2 - 0x30) + iVar3 * 10;
  }
  return iVar3;
}

undefined4 ascii_is_digit(int character)

{
  undefined4 uVar1;

  if ((character < 0x30) || (0x39 < character)) {
    uVar1 = 0;
  }
  else {
    uVar1 = 1;
  }
  return uVar1;
}

void append_formatted_byte(undefined1 param_1,undefined4 *param_2)

{
  undefined1 *puVar1;

  puVar1 = (undefined1 *)*param_2;
  *param_2 = puVar1 + 1;
  *puVar1 = param_1;
  return;
}

void FUN_0802af70(void)

{
  return;
}

/* 0x08010528 - Return 0 inside the tolerance, 1 when the first value is higher or 2 when lower. */
undefined4 compare_with_tolerance(int param_1,int param_2,int param_3)

{
  undefined4 uVar1;

  if (param_2 + param_3 < param_1) {
    uVar1 = 1;
  }
  else if (param_1 + param_3 < param_2) {
    uVar1 = 2;
  }
  else {
    uVar1 = 0;
  }
  return uVar1;
}

/* Return a stock heap block to the address-sorted free list and coalesce adjacent blocks. */
void release_aligned_heap_block(int param_1)

{
  int *piVar1;
  int *piVar2;
  int *piVar3;
  int *piVar4;

  if (param_1 != 0) {
    piVar2 = (int *)(param_1 - 4);
    piVar1 = (int *)*DAT_0802cae4;
    piVar4 = (int *)0x0;
    while ((piVar3 = piVar1, piVar3 != (int *)0x0 && (piVar3 <= piVar2))) {
      piVar4 = piVar3;
      piVar1 = (int *)piVar3[1];
    }
    if (piVar4 == (int *)0x0) {
      *DAT_0802cae4 = (uint)piVar2;
    }
    else if ((int)piVar2 - (int)piVar4 == *piVar4) {
      *piVar4 = *piVar2 + *piVar4;
      piVar2 = piVar4;
    }
    else {
      piVar4[1] = (int)piVar2;
    }
    if ((piVar3 != (int *)0x0) && ((int)piVar3 - (int)piVar2 == *piVar2)) {
      *piVar2 = *piVar2 + *piVar3;
      piVar3 = (int *)piVar3[1];
    }
    piVar2[1] = (int)piVar3;
  }
  return;
}

uint * allocate_aligned_heap_block(int byte_count)

{
  int *piVar1;
  uint *puVar2;
  uint uVar3;
  uint *puVar4;
  uint uVar5;
  int *piVar6;
  uint uVar7;

  piVar1 = DAT_0803f58c;
  uVar3 = byte_count + 0xbU & 0xfffffff8;
  do {
    puVar4 = DAT_0803f590;
    while (puVar2 = (uint *)*puVar4, puVar2 != (uint *)0x0) {
      uVar5 = *puVar2;
      if (uVar3 <= uVar5) {
        if (uVar3 < uVar5) {
          piVar6 = (int *)((int)puVar2 + uVar3);
          uVar7 = puVar2[1];
          *piVar6 = uVar5 - uVar3;
          piVar6[1] = uVar7;
        }
        else {
          piVar6 = (int *)puVar2[1];
        }
        *puVar4 = (uint)piVar6;
        *puVar2 = uVar3;
        puVar2 = puVar2 + 1;
        goto LAB_0803f568;
      }
      puVar4 = puVar2 + 1;
    }
    puVar2 = (uint *)0x0;
LAB_0803f568:
    puVar4 = DAT_0803f594;
    if (puVar2 != (uint *)0x0) {
      return puVar2;
    }
    if (*piVar1 != 0) {
      return (uint *)0x0;
    }
    *DAT_0803f590 = (uint)DAT_0803f594;
    *puVar4 = DAT_0803f598 - (int)puVar4 & 0xfffffff8;
    puVar4[1] = 0;
    *piVar1 = 1;
  } while( true );
}

/* Sort unsigned 16-bit values in descending order for the ADC filter. */
void sort_u16_descending(int param_1,int param_2)

{
  undefined2 uVar1;
  uint uVar2;
  uint uVar3;

  for (uVar3 = 0; (int)uVar3 < param_2 + -1; uVar3 = uVar3 + 1 & 0xffff) {
    for (uVar2 = 0; (int)uVar2 < (int)((param_2 + -1) - uVar3); uVar2 = uVar2 + 1 & 0xffff) {
      if (*(ushort *)(param_1 + uVar2 * 2) < *(ushort *)(param_1 + (uVar2 + 1) * 2)) {
        uVar1 = *(undefined2 *)(param_1 + uVar2 * 2);
        *(undefined2 *)(param_1 + uVar2 * 2) = *(undefined2 *)(param_1 + (uVar2 + 1) * 2);
        *(undefined2 *)(param_1 + (uVar2 + 1) * 2) = uVar1;
      }
    }
  }
  return;
}

#endif
