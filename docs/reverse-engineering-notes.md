microcontroller confirmed to be a CKS32F103RET6

the USB-PD negotiator is likely a Southchip SC2021A, there's no available information on the I2C register though, the firmware inside is unknown to us still

there is a RS2228 analog switch on the PCB

## Firmware implications

### Main MCU

The teardown identifies the MCU on the observed board as CKS32F103RET6.
The CKS part-number table specifies 512 KiB flash in a 64-pin LQFP, and
the flash characteristics specify 2 KiB erase pages. This matches the
geometry recovered from v2.17 and used in the [flash map](flash-memory-map.md).
The build uses `STM32F103xE` as its device-header selection for the ST HAL.
[CKS family datasheet](https://datasheet.lcsc.com/lcsc/2209301801_CKS-CKS32F103RCT6_C5185727.pdf)

The CKS family datasheet lists 96 KiB SRAM for xE. Use the stock initial
stack pointer at `0x2000EF58` as the current linker limit. This keeps any
future framebuffer allocation within the address range already used by the
stock application while the higher SRAM range and bootloader handoff are
being characterized. [CKS device comparison](https://datasheet.lcsc.com/lcsc/2209301801_CKS-CKS32F103RCT6_C5185727.pdf#page=2)

### USB-PD controller

The SC2021A is the likely negotiator. Southchip lists an I2C interface and
firmware-controlled DP/DM interfaces. Its published information describes
the chip's capabilities. The B6neo I2C protocol still comes from the v2.17
image. [Southchip SC2021A announcement](https://www.southchip.com/news/1217)

The application uses remapped I2C1 on PB8/PB9 at 100 kHz and addresses the
controller at `0x21` (`0x42` in HAL calls). Keep the startup write, status
read and cache-bit update in [usb_pd.c](../src/usb_pd.c) as the protocol
reference while the controller firmware and register meanings are unresolved.

### USB data switch

Runic describes the RS2228 as a two-pole 1:2 switch for a USB data pair.
With `/OE` low, `S` selects HSD1 or HSD2. With `/OE` high, both paths
are open. One plausible board use is routing the connector's D+/D− pair
between the MCU and the negotiator. The teardown identifies the component.
Its board connections and control levels still need tracing. [Runic RS2228
datasheet](https://en.run-ic.com/upload/goods/20240528/202405281639584842.pdf#page=5)

- On the CKS LQFP64, PA11 is USB D− (pin 44) and PA12 is USB D+ (pin 45).
  Trace these pins and the connector pair to the RS2228 data pins, then
  trace its `S` and `/OE` inputs and locate the D+ pull-up.
  [CKS pinout and alternate functions](https://datasheet.lcsc.com/datasheet/pdf/26cbd78dfa11fc26e9ece4deea73e4a6.pdf)
- PA15 selects the MCU USB path when low on the tested board. Changing it
  from high to low over SWD caused the running CDC firmware to enumerate.
  The factory bootloader drives it low in upgrade mode. The stock v2.17
  application instead drives it high at `0x0803F488`, after initial PD setup.
  The exact RS2228 pin connections remain untraced.
- The cell-voltage mux has a separate firmware mapping. PC2/PC3 select
  cells 3–6 for ADC1 IN2 using the stock scan table at `0x0804065C`.
  Keep the RS2228 routing hypothesis with USB CDC bring-up and the cell
  scan mapping with ADC bring-up.
