# Firmware assets

Store project-owned fonts, artwork, and translation strings here. Keep the
editable source and any generated C assets identifiable, and record the source
and license of imported assets. Use LVGL-compatible formats and let the screens
module select assets by screen, language, and display needs.

Localized UI strings and picker options are compiled from C source. The
stock image was used offline to recover their values. Firmware startup
initializes its own RAM from the linked data and BSS sections.

The screen styles use the enabled LVGL fonts selected by `inc/ui_fonts.h`.
The bundled fonts have limited glyph coverage for the stock translations
and symbols.
