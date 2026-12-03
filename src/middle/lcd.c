/*
 * LVGL display bridge for the charger LCD.
 *
 * Own controller setup, display geometry and orientation, pixel transfers, backlight control, and LVGL flush completion.
 * Coordinate buffer ownership across DMA transfers if used. The screens module owns widgets, formatting, and
 * navigation.
 */

#include "middle/lcd.h"

/* Stock v2.17 routines retained for porting review. */
#if 0

void lcd_reset_and_init(void)

{
  undefined4 *puVar1;
  char *pcVar2;
  char cVar3;

  puVar1 = gpiob_bsrr_addr_08019388;
  *gpiob_bsrr_addr_08019388 = 0x8000;
  puVar1[1] = 0x1000;
  lcd_delay_ms(100);
  *gpiob_bsrr_addr_08019388 = 0x1000;
  lcd_delay_ms(100);
  lcd_write_command(0x11);
  lcd_delay_ms(0x78);
  cVar3 = lcd_read_controller_id();
  pcVar2 = literal_lcd_controller_id_ptr;
  *literal_lcd_controller_id_ptr = cVar3;
  if (*pcVar2 == -0x7d) {
    lcd_init_panel_id_83();
  }
  else if (*literal_lcd_controller_id_ptr == -0x68) {
    lcd_init_panel_id_98();
  }
  return;
}

void lcd_lvgl_flush(undefined4 display_driver,undefined2 *area,undefined4 pixel_buffer)

{
  lcd_write_rect_pixels(*area,area[1],area[2],area[3],pixel_buffer);
  lv_disp_flush_ready(display_driver);
  return;
}

void lcd_fill_rect_color(uint x_start,uint y_start,int x_end_exclusive,int y_end_exclusive,undefined4 rgb565)

{
  uint uVar1;

  lcd_set_write_window(x_start,y_start,x_end_exclusive - 1U & 0xffff,y_end_exclusive - 1U & 0xffff);
  for (; (int)y_start < y_end_exclusive; y_start = y_start + 1 & 0xffff) {
    for (uVar1 = x_start; (int)uVar1 < x_end_exclusive; uVar1 = uVar1 + 1 & 0xffff) {
      lcd_write_data16(rgb565);
    }
  }
  return;
}

void lcd_write_rect_pixels(int x_start,int y_start,int x_end,int y_end,undefined4 pixel_buffer)

{
  *gpiob_brr_addr_080192e4 = 0x800;
  lcd_set_write_window(x_start,y_start,x_end,y_end);
  lcd_write_pixel_buffer(pixel_buffer,((x_end - x_start) + 1U & 0xffff) * ((y_end - y_start) + 1U & 0xffff) &
                       0xffff);
  gpiob_brr_addr_080192e4[-1] = 0x800;
  return;
}

void lcd_set_write_window(undefined4 x_start,undefined4 y_start,undefined4 x_end,undefined4 y_end)

{
  if (*literal_lcd_id_for_window_ptr == -0x7d) {
    lcd_set_window_panel_id_83(x_start,y_start,x_end,y_end);
  }
  else if (*literal_lcd_id_for_window_ptr == -0x68) {
    lcd_set_window_panel_id_98(x_start,y_start,x_end,y_end);
  }
  return;
}

/* Service LCD backlight startup and input-power transitions. */
void lcd_service_backlight(char *param_1)

{
  uint uVar1;

  uVar1 = HAL_GetTick();
  if (((2000 < uVar1) && (*param_1 == '\0')) &&
     ((8000 < *(ushort *)(DAT_0801e044 + 8) ||
      (((*(ushort *)(DAT_0801e044 + 8) < 0x1d4c && (*(char *)(DAT_0801e048 + 0x4a) != '\0')) &&
       (1 < *(byte *)(DAT_0801e048 + 2))))))) {
    HAL_TIM_PWM_Start(DAT_0801e04c,0);
    lcd_apply_saved_backlight_brightness();
    *param_1 = '\x01';
  }
  if (((*(ushort *)(DAT_0801e044 + 8) < 0x1d4c) && (*DAT_0801e050 == '\x01')) &&
     (*param_1 == '\x01')) {
    lcd_set_backlight_duty_percent(0);
    *param_1 = '\x02';
    *DAT_0801e054 = 0x14;
  }
  else if ((8000 < *(ushort *)(DAT_0801e044 + 8)) && (*param_1 == '\x02')) {
    lcd_apply_saved_backlight_brightness();
    *param_1 = '\x01';
    *DAT_0801e054 = 0x14;
  }
  return;
}

/* Apply the saved LCD brightness level. */
void lcd_apply_saved_backlight_brightness(void)

{
  if (*(char *)(DAT_0800d148 + 0x18) == '\0') {
    lcd_set_backlight_duty_percent(0x14);
  }
  else if (*(char *)(DAT_0800d148 + 0x18) == '\x01') {
    lcd_set_backlight_duty_percent(0x32);
  }
  else if (*(char *)(DAT_0800d148 + 0x18) == '\x02') {
    lcd_set_backlight_duty_percent(0x5a);
  }
  return;
}

/* Set LCD backlight brightness through TIM4 CCR1. */
void lcd_set_backlight_duty_percent(undefined4 param_1)

{
  ushort uVar1;
  undefined4 uVar2;
  undefined4 uVar3;

  DAT_0800d110[3] = 199;
  uVar2 = uint32_to_float32(param_1);
  uVar3 = uint32_to_float32(DAT_0800d110[3]);
  uVar2 = soft_float32_multiply(uVar3,uVar2);
  soft_float32_divide(uVar2,DAT_0800d114);
  uVar1 = float32_to_uint32();
  *(uint *)(*DAT_0800d110 + 0x34) = (uint)uVar1;
  return;
}

void lcd_init_panel_id_83(void)

{
  lcd_write_command(0xb1);
  lcd_write_data8(5);
  lcd_write_data8(0x3c);
  lcd_write_data8(0x3c);
  lcd_write_command(0xb2);
  lcd_write_data8(5);
  lcd_write_data8(0x3c);
  lcd_write_data8(0x3c);
  lcd_write_command(0xb3);
  lcd_write_data8(5);
  lcd_write_data8(0x3c);
  lcd_write_data8(0x3c);
  lcd_write_data8(5);
  lcd_write_data8(0x3c);
  lcd_write_data8(0x3c);
  lcd_write_command(0xb4);
  lcd_write_data8(3);
  lcd_write_command(0xc0);
  lcd_write_data8(0x28);
  lcd_write_data8(8);
  lcd_write_data8(4);
  lcd_write_command(0xc1);
  lcd_write_data8(0xc0);
  lcd_write_command(0xc2);
  lcd_write_data8(0xd);
  lcd_write_data8(0);
  lcd_write_command(0xc3);
  lcd_write_data8(0x8d);
  lcd_write_data8(0x2a);
  lcd_write_command(0xc4);
  lcd_write_data8(0x8d);
  lcd_write_data8(0xee);
  lcd_write_command(0xc5);
  lcd_write_data8(0x1a);
  lcd_write_command(0x36);
  lcd_write_data8(0xa8);
  lcd_write_command(0xe0);
  lcd_write_data8(4);
  lcd_write_data8(0x22);
  lcd_write_data8(7);
  lcd_write_data8(10);
  lcd_write_data8(0x2e);
  lcd_write_data8(0x30);
  lcd_write_data8(0x25);
  lcd_write_data8(0x2a);
  lcd_write_data8(0x28);
  lcd_write_data8(0x26);
  lcd_write_data8(0x2e);
  lcd_write_data8(0x3a);
  lcd_write_data8(0);
  lcd_write_data8(1);
  lcd_write_data8(3);
  lcd_write_data8(0x13);
  lcd_write_command(0xe1);
  lcd_write_data8(4);
  lcd_write_data8(0x16);
  lcd_write_data8(6);
  lcd_write_data8(0xd);
  lcd_write_data8(0x2d);
  lcd_write_data8(0x26);
  lcd_write_data8(0x23);
  lcd_write_data8(0x27);
  lcd_write_data8(0x27);
  lcd_write_data8(0x25);
  lcd_write_data8(0x2d);
  lcd_write_data8(0x3b);
  lcd_write_data8(0);
  lcd_write_data8(1);
  lcd_write_data8(4);
  lcd_write_data8(0x13);
  lcd_write_command(0x3a);
  lcd_write_data8(5);
  lcd_write_command(0x29);
  lcd_fill_rect_color(0,0,0xa0,0x80,B6NEO_BOOT_FILL_RGB565);
  return;
}

void lcd_init_panel_id_98(void)

{
  lcd_write_command(0xdf);
  lcd_write_data8(0x98);
  lcd_write_data8(0x50);
  lcd_write_command(0xde);
  lcd_write_data8(0);
  lcd_write_command(0xb2);
  lcd_write_data8(0x11);
  lcd_write_data8(0);
  lcd_write_command(0xb7);
  lcd_write_data8(0x1d);
  lcd_write_data8(0x15);
  lcd_write_command(0xb9);
  lcd_write_data8(0x17);
  lcd_write_data8(3);
  lcd_write_data8(0);
  lcd_write_command(0xbb);
  lcd_write_data8(0x38);
  lcd_write_data8(0x42);
  lcd_write_data8(0x80);
  lcd_write_data8(0xbb);
  lcd_write_data8(0x7f);
  lcd_write_data8(0xef);
  lcd_write_command(0xc1);
  lcd_write_data8(0x24);
  lcd_write_data8(3);
  lcd_write_data8(0x82);
  lcd_write_data8(3);
  lcd_write_data8(0x82);
  lcd_write_command(0xc3);
  lcd_write_data8(1);
  lcd_write_data8(0xa8);
  lcd_write_data8(0xfe);
  lcd_write_data8(0x3f);
  lcd_write_data8(0x87);
  lcd_write_data8(0xf2);
  lcd_write_data8(0xa2);
  lcd_write_data8(0xa2);
  lcd_write_command(0xc4);
  lcd_write_data8(0);
  lcd_write_data8(0);
  lcd_write_data8(0x50);
  lcd_write_data8(0x49);
  lcd_write_data8(0x44);
  lcd_write_data8(0x35);
  lcd_write_data8(0x16);
  lcd_write_command(200);
  lcd_write_data8(0x7f);
  lcd_write_data8(0x7d);
  lcd_write_data8(0x76);
  lcd_write_data8(0x6d);
  lcd_write_data8(0x2a);
  lcd_write_data8(0x29);
  lcd_write_data8(0x25);
  lcd_write_data8(0x27);
  lcd_write_data8(0x28);
  lcd_write_data8(0x29);
  lcd_write_data8(0x2a);
  lcd_write_data8(0x26);
  lcd_write_data8(0x26);
  lcd_write_data8(0x26);
  lcd_write_data8(0xa4);
  lcd_write_data8(0xe);
  lcd_write_data8(0x3f);
  lcd_write_data8(0x3d);
  lcd_write_data8(0x36);
  lcd_write_data8(0x2d);
  lcd_write_data8(0x2a);
  lcd_write_data8(0x29);
  lcd_write_data8(0x25);
  lcd_write_data8(0x27);
  lcd_write_data8(0x28);
  lcd_write_data8(0x29);
  lcd_write_data8(0x2a);
  lcd_write_data8(0x26);
  lcd_write_data8(0x26);
  lcd_write_data8(0x26);
  lcd_write_data8(0xa4);
  lcd_write_data8(0xe);
  lcd_write_command(0xd0);
  lcd_write_data8(6);
  lcd_write_data8(0x84);
  lcd_write_data8(0x98);
  lcd_write_data8(0xf);
  lcd_write_command(0xd3);
  lcd_write_data8(0x1f);
  lcd_write_data8(0xff);
  lcd_write_command(0xd7);
  lcd_write_data8(0x6b);
  lcd_write_command(0xde);
  lcd_write_data8(1);
  lcd_write_command(0xb2);
  lcd_write_data8(0x10);
  lcd_write_data8(0xa2);
  lcd_write_command(0xb7);
  lcd_write_data8(0x19);
  lcd_write_data8(0x15);
  lcd_write_data8(0x1d);
  lcd_write_data8(0x20);
  lcd_write_command(0xc2);
  lcd_write_data8(0x16);
  lcd_write_data8(0);
  lcd_write_data8(0xee);
  lcd_write_command(0xc5);
  lcd_write_data8(0x11);
  lcd_write_data8(0);
  lcd_write_command(0x2a);
  lcd_write_data8(0);
  lcd_write_data8(0);
  lcd_write_data8(0);
  lcd_write_data8(0x7f);
  lcd_write_command(0x2b);
  lcd_write_data8(0);
  lcd_write_data8(0);
  lcd_write_data8(0);
  lcd_write_data8(0x9f);
  lcd_write_command(0x35);
  lcd_write_data8(0);
  lcd_write_command(0x36);
  lcd_write_data8(0xa0);
  lcd_write_command(0x3a);
  lcd_write_data8(5);
  lcd_write_command(0x29);
  lcd_write_command(0x2c);
  lcd_fill_rect_color(0,0,0xa0,0x80,B6NEO_BOOT_FILL_RGB565);
  return;
}

// WARNING: Removing unreachable block (ram,0x080234b4)
// WARNING: Removing unreachable block (ram,0x08023480)
// WARNING: Removing unreachable block (ram,0x0802344c)

void lcd_set_window_panel_id_83(short x_start,short y_start,short x_end,short y_end)

{
  lcd_write_command(0x2a);
  lcd_write_data16(x_start + 1);
  lcd_write_data16(x_end + 1);
  lcd_write_command(0x2b);
  lcd_write_data16(y_start + 2);
  lcd_write_data16(y_end + 2);
  lcd_write_command(0x2c);
  return;
}

// WARNING: Removing unreachable block (ram,0x0801c538)
// WARNING: Removing unreachable block (ram,0x0801c50c)
// WARNING: Removing unreachable block (ram,0x0801c4e0)

void lcd_set_window_panel_id_98(undefined4 x_start,undefined4 y_start,undefined4 x_end,undefined4 y_end)

{
  lcd_write_command(0x2a);
  lcd_write_data16(x_start);
  lcd_write_data16(x_end);
  lcd_write_command(0x2b);
  lcd_write_data16(y_start);
  lcd_write_data16(y_end);
  lcd_write_command(0x2c);
  return;
}

uint lcd_read_controller_id(void)

{
  uint local_8;

  local_8 = 0;
  lcd_write_command(0xda);
  lcd_set_bus_input();
  lcd_delay_ms(1);
  lcd_read_data8(&local_8);
  lcd_read_data8(&local_8);
  lcd_read_data8(&local_8);
  lcd_delay_ms(1);
  lcd_set_bus_output();
  return local_8 & 0xff;
}

void lcd_write_pixel_buffer(undefined2 *pixel_buffer,uint pixel_count)

{
  bool bVar1;

  while( true ) {
    bVar1 = pixel_count == 0;
    pixel_count = pixel_count - 1 & 0xffff;
    if (bVar1) break;
    lcd_write_data16(*pixel_buffer);
    pixel_buffer = pixel_buffer + 1;
  }
  return;
}

void lcd_set_bus_input(undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  int iVar1;
  undefined4 local_14;
  undefined4 local_10;
  undefined4 local_c;
  undefined4 local_8;

  iVar1 = DAT_08019424;
  local_c = 0;
  local_8 = 0;
  *(uint *)(DAT_08019424 + 0x18) = *(uint *)(DAT_08019424 + 0x18) | 0x10;
  local_14 = 0x3fc0;
  local_10 = 0;
  HAL_GPIO_Init(DAT_08019428,&local_14,param_3,param_4,*(uint *)(iVar1 + 0x18) & 0x10);
  return;
}

void lcd_set_bus_output(undefined4 param_1,undefined4 param_2,undefined4 param_3,undefined4 param_4)

{
  int iVar1;
  undefined4 local_14;
  undefined4 local_10;
  undefined4 local_c;
  undefined4 local_8;

  iVar1 = DAT_08019470;
  local_c = 0;
  *(uint *)(DAT_08019470 + 0x18) = *(uint *)(DAT_08019470 + 0x18) | 0x10;
  local_14 = 0x3fc0;
  local_10 = 1;
  local_8 = 3;
  HAL_GPIO_Init(DAT_08019474,&local_14,param_3,param_4,*(uint *)(iVar1 + 0x18) & 0x10);
  return;
}

void lcd_read_data8(undefined1 *out_byte)

{
  undefined4 *puVar1;

  *gpiob_brr_addr_080193d8 = 0x800;
  *gpiod_bsrr_addr_080193dc = 4;
  puVar1 = gpiob_brr_addr_080193d8;
  gpiob_brr_addr_080193d8[-1] = 8;
  *puVar1 = 0x8000;
  lcd_delay_ms(1);
  *out_byte = (char)((*(uint *)(DAT_080193e0 + 8) & 0x3fff) >> 6);
  lcd_delay_ms(1);
  puVar1 = gpiob_brr_addr_080193d8 + -1;
  *puVar1 = 0x8000;
  *puVar1 = 0x800;
  return;
}

void lcd_write_data16(int value)

{
  undefined1 extraout_r3;

  lcd_write_data8(value >> 8);
  lcd_write_data8(extraout_r3);
  return;
}

void lcd_write_data8(int value)

{
  undefined4 *puVar1;
  int iVar2;

  puVar1 = gpiob_bsrr_addr_080194c4;
  *gpiob_bsrr_addr_080194c4 = 8;
  puVar1[1] = 0x800;
  iVar2 = DAT_080194c8;
  *(uint *)(DAT_080194c8 + 0xc) = *(uint *)(DAT_080194c8 + 0xc) & 0xc03f;
  *(uint *)(iVar2 + 0xc) = *(uint *)(iVar2 + 0xc) | value << 6;
  puVar1 = gpiod_brr_addr_080194cc;
  *gpiod_brr_addr_080194cc = 4;
  puVar1[-1] = 4;
  *gpiob_bsrr_addr_080194c4 = 0x800;
  return;
}

void lcd_write_command(int command)

{
  undefined4 *puVar1;
  int iVar2;

  puVar1 = gpiob_brr_addr_08019508;
  *gpiob_brr_addr_08019508 = 8;
  *puVar1 = 0x800;
  iVar2 = DAT_0801950c;
  *(uint *)(DAT_0801950c + 0xc) = *(uint *)(DAT_0801950c + 0xc) & 0xc03f;
  *(uint *)(iVar2 + 0xc) = *(uint *)(iVar2 + 0xc) | command << 6;
  puVar1 = gpiod_brr_addr_08019510;
  *gpiod_brr_addr_08019510 = 4;
  puVar1[-1] = 4;
  gpiob_brr_addr_08019508[-1] = 0x800;
  return;
}

void lcd_delay_ms(undefined4 delay_ms)

{
  HAL_Delay(delay_ms);
  return;
}

/* 0x0802C486 - Empty firmware hook called from lv_port_disp_init before the display buffers and driver are registered. */
void lv_port_disp_hardware_init_stub(void)

{
  return;
}

#endif
