/*
 * Shared fan, buzzer, and button services.
 *
 * Own the temperature-based fan policy, audible feedback, and keypad
 * debounce and hold handling. Board GPIO and timer setup stay in the
 * hardware layer. The LVGL callback routes actions to the screens.
 */

#include "misc_io.h"

/* Stock v2.17 routines retained for review while their dependencies are ported. */
#if 0

/* 0x0804024C - Advance the PWM tone countdown every SysTick, then check the tone sequences every 200 HAL ticks. */
void service_buzzer(void)

{
  int iVar1;
  undefined4 uVar2;

  if (*(short *)(input_status_addr_080402c8 + 0xc) == 0) {
    HAL_TIM_PWM_Stop(tim2_buzzer_handle_ptr_080402cc,0);
  }
  else {
    *(short *)(input_status_addr_080402c8 + 0xc) = *(short *)(input_status_addr_080402c8 + 0xc) + -1;
    HAL_TIM_PWM_Start(tim2_buzzer_handle_ptr_080402cc,0);
  }
  iVar1 = elapsed_hal_ticks(*last_buzzer_sequence_tick_ptr_080402d0);
  /* Tone durations count SysTicks. Sequence decisions use HAL_GetTick. */
  if (199 < iVar1) {
    step_three_tone_sequence(0);
    step_repeating_buzzer_alert(0);
    step_completion_buzzer_sequence(0);
    if (0xfd < *(byte *)(DAT_080402d4 + 1)) {
      if (((uint)*(ushort *)(DAT_080402d4 + 0x30) <
           ((uint)*(ushort *)(DAT_080402d4 + 0x50) * 5) / 10) && (*completion_buzzer_step_ptr_080402d8 < 0xb)) {
        *completion_buzzer_step_ptr_080402d8 = 0xb;
      }
    }
    uVar2 = HAL_GetTick();
    *last_buzzer_sequence_tick_ptr_080402d0 = uVar2;
  }
  return;
}

/* 0x08013B34 - Convert the sampled temperature and drive PB7 using startup and temperature hysteresis. */
void update_temperature_and_fan_control(void)

{
  undefined2 uVar1;
  uint uVar2;
  short sVar3;

  uVar1 = temperature_from_adc_lookup((*(uint *)(DAT_08013bac + 0x28) & 0xfffff) >> 4);
  **(undefined2 **)(DAT_08013bb0 + 0x10) = uVar1;
  if (8000 < *(ushort *)(DAT_08013bb0 + 8)) {
    if (*DAT_08013bb4 == '\0') {
      sVar3 = 0x96;
    }
    else {
      sVar3 = 0;
    }
    uVar2 = HAL_GetTick();
    if (uVar2 < 3000) {
      HAL_GPIO_WritePin(DAT_08013bb8,0x80,1);
    }
    else if ((ushort)(sVar3 + 0x19aU) < **(ushort **)(DAT_08013bb0 + 0x10)) {
      HAL_GPIO_WritePin(DAT_08013bb8,0x80,1);
    }
    else if (**(ushort **)(DAT_08013bb0 + 0x10) < (ushort)(sVar3 + 0x172U)) {
      HAL_GPIO_WritePin(DAT_08013bb8,0x80,0);
    }
  }
  return;
}

/* 0x08019208 - Sample the keypad if input is at least 7.5 V.
 * Publish the action, request a 2700 Hz key tone and timestamp the event. */
char poll_keypad_action_and_beep(void)

{
  char *action_slot;
  char action;
  undefined4 event_tick;

  if (*(ushort *)(input_status_addr_08019248 + 8) < 0x1d4c) {
    action = '\0';
  }
  else {
    action = scan_debounced_keypad_action(*keypad_hold_rearm_request_ptr_0801924c);
    action_slot = key_action_ptr_08019250;
    *key_action_ptr_08019250 = action;
    if (*action_slot != '\0') {
      set_buzzer_tone(0xa8c,0x32,1);
      event_tick = HAL_GetTick();
      *last_key_action_tick_ptr_08019254 = event_tick;
    }
    action = *key_action_ptr_08019250;
  }
  return action;
}

/* 0x080191F4 - Initialize debounce and default hold timing. */
void initialize_keypad_timing(void)

{
  keypad_timing_ptr_08019204->debounce_ms = 5;
  keypad_timing_ptr_08019204->hold_threshold_ms = 1000;
  return;
}

/* 0x08021E54 - Set the TIM2 CH1 period, PWM duty and tone duration. */
void set_buzzer_tone(int param_1,int param_2,int param_3)

{
  uint uVar1;

  uVar1 = DAT_08021ef4 / param_1 & 0xffff;
  *(short *)(DAT_08021ef8 + 0xc) = (short)param_2;
  if (*(char *)(DAT_08021efc + 8) == '\0') {
    *DAT_08021f00 = 0;
  }
  else if (*(char *)(DAT_08021efc + 8) == '\x01') {
    *DAT_08021f00 = 2;
    *(short *)(DAT_08021ef8 + 0xc) = (short)((param_2 - (param_2 >> 0x1f) & 0x1ffffU) >> 1);
  }
  else if (*(char *)(DAT_08021efc + 8) == '\x02') {
    *DAT_08021f00 = 5;
  }
  else if (*(char *)(DAT_08021efc + 8) == '\x03') {
    *DAT_08021f00 = 10;
  }
  if (*DAT_08021f00 == 0) {
    *(undefined2 *)(DAT_08021ef8 + 0xc) = 0;
  }
  else {
    *(uint *)(*DAT_08021f04 + 0x2c) = uVar1;
    DAT_08021f04[3] = uVar1;
    if (param_3 == 0) {
      *(undefined2 *)(DAT_08021ef8 + 0xe) = 0;
    }
    else {
      *(short *)(DAT_08021ef8 + 0xe) = (short)((uVar1 * *DAT_08021f00) / 100);
    }
    *(uint *)(*DAT_08021f04 + 0x34) = (uint)*(ushort *)(DAT_08021ef8 + 0xe);
  }
  return;
}

/* 0x08018F98 - Poll three active-low inputs. Qualify a tap on release
 * after 5 ms. Recognize holds and PC15 key combinations at the hold threshold.
 * Menus generally use PC14 for down, PA10 for up and PC15 for confirm. */
char scan_debounced_keypad_action(int rearm_hold)

{
  int pin_state_or_tick;
  undefined4 press_started_ms;

  /* The screen handler can rearm an ongoing hold for repeat input. */
  if (rearm_hold != 0) {
    *keypad_hold_armed_ptr_080191d8 = '\x01';
  }
  if ((*keypad_hold_armed_ptr_080191d8 != '\0') &&
     (((((pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 14), pin_state_or_tick == 0 ||
         (pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioa_base_080191e0,1U << 10), pin_state_or_tick == 0)) ||
        (pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 15), pin_state_or_tick == 0)) ||
       ((pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 15), pin_state_or_tick == 0 &&
        (pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioa_base_080191e0,1U << 10), pin_state_or_tick == 0)))) && (keypad_timing_ptr_080191e4->tracking_press == '\0')))) {
    /* Start timing on the first active-low sample. */
    keypad_timing_ptr_080191e4->tracking_press = 1;
    press_started_ms = HAL_GetTick();
    keypad_timing_ptr_080191e4->press_started_ms = press_started_ms;
  }
  pin_state_or_tick = HAL_GetTick();
  if (((*keypad_hold_armed_ptr_080191d8 != '\0') &&
      ((uint)keypad_timing_ptr_080191e4->debounce_ms <= (uint)(pin_state_or_tick - keypad_timing_ptr_080191e4->press_started_ms))) &&
     (keypad_timing_ptr_080191e4->tracking_press == '\x01')) {
    pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 14);
    if (pin_state_or_tick == 0) {
      *keypad_candidate_action_ptr_080191e8 = B6NEO_KEY_PC14_TAP;
    }
    else {
      pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioa_base_080191e0,1U << 10);
      if (pin_state_or_tick == 0) {
        *keypad_candidate_action_ptr_080191e8 = B6NEO_KEY_PA10_TAP;
      }
      else {
        pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 15);
        if (pin_state_or_tick == 0) {
          *keypad_candidate_action_ptr_080191e8 = B6NEO_KEY_PC15_TAP;
        }
      }
    }
    if ((((*active_screen_id_ptr_080191ec == '\x01') && (pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 15), pin_state_or_tick == 0)) &&
        (pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioa_base_080191e0,1U << 10), pin_state_or_tick != 0)) &&
       (pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 14), pin_state_or_tick != 0)) {
      /* Main screen with PC15 alone uses a five-second hold. */
      keypad_timing_ptr_080191e4->hold_threshold_ms = 5000;
    }
    else {
      if (*keypad_candidate_action_ptr_080191e8 == B6NEO_KEY_PC15_TAP) {
        keypad_timing_ptr_080191e4->hold_threshold_ms = 2000;
      }
      else {
        keypad_timing_ptr_080191e4->hold_threshold_ms = 1000;
      }
    }
    pin_state_or_tick = HAL_GetTick();
    if ((uint)keypad_timing_ptr_080191e4->hold_threshold_ms <= (uint)(pin_state_or_tick - keypad_timing_ptr_080191e4->press_started_ms)) {
      *keypad_hold_armed_ptr_080191d8 = '\0';
      pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 15);
      if (((pin_state_or_tick == 0) && (pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioa_base_080191e0,1U << 10), pin_state_or_tick == 0)) &&
         (pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 14), pin_state_or_tick == 0)) {
        return B6NEO_KEY_ALL_THREE_HOLD;
      }
      pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 15);
      if (((pin_state_or_tick == 0) && (pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioa_base_080191e0,1U << 10), pin_state_or_tick == 0)) &&
         (pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 14), pin_state_or_tick != 0)) {
        return B6NEO_KEY_PC15_PA10_HOLD;
      }
      pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 15);
      if (((pin_state_or_tick == 0) && (pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioa_base_080191e0,1U << 10), pin_state_or_tick != 0)) &&
         (pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 14), pin_state_or_tick == 0)) {
        return B6NEO_KEY_PC15_PC14_HOLD;
      }
      pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 14);
      if (pin_state_or_tick == 0) {
        return B6NEO_KEY_PC14_HOLD;
      }
      pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioa_base_080191e0,1U << 10);
      if (pin_state_or_tick == 0) {
        return B6NEO_KEY_PA10_HOLD;
      }
      pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 15);
      if (pin_state_or_tick == 0) {
        return B6NEO_KEY_PC15_HOLD;
      }
    }
  }
  pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 14);
  if (((pin_state_or_tick == 1) && (pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioa_base_080191e0,1U << 10), pin_state_or_tick == 1)) &&
     (pin_state_or_tick = HAL_GPIO_ReadPin(keypad_gpioc_base_080191dc,1U << 15), pin_state_or_tick == 1)) {
    pin_state_or_tick = HAL_GetTick();
    if ((((uint)keypad_timing_ptr_080191e4->debounce_ms <= (uint)(pin_state_or_tick - keypad_timing_ptr_080191e4->press_started_ms)) &&
        (pin_state_or_tick = HAL_GetTick(),
        (uint)(pin_state_or_tick - keypad_timing_ptr_080191e4->press_started_ms) <= (uint)keypad_timing_ptr_080191e4->hold_threshold_ms)) &&
       (keypad_timing_ptr_080191e4->tracking_press != '\0')) {
      keypad_timing_ptr_080191e4->tracking_press = '\0';
      return *keypad_candidate_action_ptr_080191e8;
    }
    *keypad_hold_armed_ptr_080191d8 = '\x01';
    keypad_timing_ptr_080191e4->tracking_press = '\0';
    *keypad_hold_rearm_request_ptr_080191f0 = 0;
  }
  return B6NEO_KEY_NONE;
}

/* 0x08022110 - Advance the three-tone pattern when the previous tone has ended. */
undefined4 step_three_tone_sequence(uint param_1)

{
  char cVar1;
  undefined4 uVar2;

  if (*DAT_080221b0 == param_1) {
    if (*(char *)(DAT_080221b8 + 8) == '\0') {
      uVar2 = 1;
    }
    else if (*(short *)(DAT_080221bc + 0xc) == 0) {
      cVar1 = *DAT_080221b4;
      if (cVar1 == '\0') {
        set_buzzer_tone(0xa8c,700,1);
        *DAT_080221b4 = *DAT_080221b4 + '\x01';
      }
      else if (cVar1 == '\x01') {
        set_buzzer_tone(0xaf0,600,1);
        *DAT_080221b4 = *DAT_080221b4 + '\x01';
      }
      else if (cVar1 == '\x02') {
        set_buzzer_tone(0xb54,500,1);
        *DAT_080221b4 = *DAT_080221b4 + '\x01';
      }
      else {
        if (cVar1 != '\x03') {
          return 1;
        }
        *DAT_080221b4 = -1;
      }
      uVar2 = 0;
    }
    else {
      uVar2 = 0;
    }
  }
  else {
    *DAT_080221b0 = (byte)param_1;
    uVar2 = 0;
    *DAT_080221b4 = '\0';
  }
  return uVar2;
}

/* 0x08022090 - Advance the alternating tone and silence pattern. */
void step_repeating_buzzer_alert(uint param_1)

{
  byte bVar1;
  byte *pbVar2;

  pbVar2 = DAT_08022104;
  if (*DAT_08022100 == param_1) {
    if ((*(char *)(DAT_08022108 + 8) != '\0') && (*(short *)(DAT_0802210c + 0xc) == 0)) {
      bVar1 = *DAT_08022104;
      *DAT_08022104 = *DAT_08022104 + 1;
      if (bVar1 < 0x10) {
        if ((uint)*DAT_08022104 + ((int)(uint)*DAT_08022104 >> 1) * -2 == 1) {
          set_buzzer_tone(0xa8c,200,1);
        }
        else {
          set_buzzer_tone(0xa8c,100,0);
        }
      }
      else {
        *pbVar2 = 0x10;
      }
    }
  }
  else {
    *DAT_08022100 = (byte)param_1;
    *DAT_08022104 = 0;
  }
  return;
}

/* 0x08021F08 - Advance the multi-tone completion pattern. Preference settings control repeat behavior. */
void step_completion_buzzer_sequence(uint param_1)

{
  uint *puVar1;

  puVar1 = DAT_0802208c;
  if (*DAT_0802207c == param_1) {
    if ((*(char *)(DAT_08022084 + 8) != '\0') && (*(short *)(DAT_08022088 + 0xc) == 0)) {
      switch(*DAT_08022080) {
      case '\0':
        *DAT_0802208c = 0;
        set_buzzer_tone(0xb86,0xfa,1);
        *DAT_08022080 = *DAT_08022080 + '\x01';
        break;
      case '\x01':
        set_buzzer_tone(0xb22,0xfa,1);
        *DAT_08022080 = *DAT_08022080 + '\x01';
        break;
      case '\x02':
        set_buzzer_tone(0xabe,0xfa,1);
        *DAT_08022080 = *DAT_08022080 + '\x01';
        break;
      case '\x03':
        set_buzzer_tone(0xb86,0xfa,1);
        *DAT_08022080 = *DAT_08022080 + '\x01';
        break;
      case '\x04':
        set_buzzer_tone(0xb22,600,1);
        *DAT_08022080 = *DAT_08022080 + '\x01';
        break;
      case '\x05':
        set_buzzer_tone(0xb86,0xfa,1);
        *DAT_08022080 = *DAT_08022080 + '\x01';
        break;
      case '\x06':
        set_buzzer_tone(0xb22,0xfa,1);
        *DAT_08022080 = *DAT_08022080 + '\x01';
        break;
      case '\a':
        set_buzzer_tone(0xabe,0xfa,1);
        *DAT_08022080 = *DAT_08022080 + '\x01';
        break;
      case '\b':
        set_buzzer_tone(0xb86,0xfa,1);
        *DAT_08022080 = *DAT_08022080 + '\x01';
        break;
      case '\t':
        set_buzzer_tone(0xb22,600,1);
        *DAT_08022080 = *DAT_08022080 + '\x01';
        break;
      case '\n':
        if (*(char *)(DAT_08022084 + 0x1c) == '\x01') {
          *DAT_0802208c = *DAT_0802208c + 1;
          if (8999 < *puVar1) {
            *DAT_08022080 = '\0';
          }
        }
        else {
          *DAT_08022080 = -1;
        }
      }
    }
  }
  else {
    *DAT_0802207c = (byte)param_1;
    *DAT_08022080 = '\0';
  }
  return;
}

/* 0x0800E778 - Interpolate the temperature lookup table. */
int temperature_from_adc_lookup(int param_1)

{
  uint uVar1;
  int iVar2;
  uint uVar3;

  uVar3 = 0;
  while ((uVar3 < 0x6f && (param_1 <= (int)((uint)*(ushort *)(DAT_0800e7e0 + uVar3 * 2) * 4)))) {
    uVar3 = uVar3 + 1 & 0xff;
  }
  if (uVar3 == 0) {
    iVar2 = 0;
  }
  else {
    if (uVar3 == 0x6f) {
      uVar3 = 0x6e;
    }
    uVar1 = *(ushort *)(DAT_0800e7e0 + (uVar3 - 1) * 2) & 0x3fff;
    iVar2 = (uVar3 - 1 & 0xff) * 10 +
            ((int)((param_1 + uVar1 * -4) * 10) /
             (int)((*(ushort *)(DAT_0800e7e0 + uVar3 * 2) & 0x3fff) * 4 + uVar1 * -4) & 0xffU);
  }
  return iVar2;
}

#endif
