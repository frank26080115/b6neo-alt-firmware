# Firmware assets

Store project-owned fonts, artwork, and translation strings here. Keep the
editable source and any generated C assets identifiable, and record the source
and license of imported assets. Use LVGL-compatible formats and let the screens
module select assets by screen, language, and display needs.

Localized UI strings and picker options are compiled from C source. The
stock image was used offline to recover their values. Firmware startup
initializes its own RAM from the linked data and BSS sections.

`stock_menu_font.c` is the stock v2.17 menu face used by `B6NEO_MENU_FONT`.
It was recovered from the archived `3901-0200-23_V217_UPDATEROM.bin` image.
The font object was at `0x20001AF8` after stock startup, with its descriptor
at `0x20001ADC`. Its bitmap, glyph descriptors, character maps, and kerning
descriptor begin at `0x08044300`, `0x080492C8`, `0x0804A4E0`, and
`0x0804AB5C` respectively. The upstream typeface and its license have not
been identified.

The stock data covers the menu text and measurement symbols. The font falls
back to bundled Roboto 16 for LVGL symbols outside the stock maps. Small
text and other display sizes are selected separately in `inc/ui_fonts.h`.

Run this command from the repository root to regenerate the startup images.

```powershell
python tools/png_to_c.py -o src/data/splash.c "src/data/splash_*.png"
```

The generated file is built with the rest of `src/data`. Only the color depth
selected by `LV_COLOR_DEPTH` is compiled into the firmware.
