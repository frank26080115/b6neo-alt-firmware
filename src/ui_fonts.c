/* Extend bundled Roboto with symbols used by the stock measurement and preset labels. */

#include "ui_fonts.h"

#if LV_FONT_ROBOTO_12

typedef struct
{
    uint32_t            codepoint;
    lv_font_glyph_dsc_t metrics;
    uint8_t             bitmap[49]; /* Up to 14 x 14 pixels, packed at 2 bpp. */
} ui_glyph_t;

typedef struct
{
    const lv_font_t*  base_font;
    const ui_glyph_t* glyphs;
    unsigned          glyph_count;
} ui_font_data_t;

static bool
get_ui_glyph_metrics(const lv_font_t* font, lv_font_glyph_dsc_t* metrics, uint32_t codepoint, uint32_t next_codepoint);
static const uint8_t*    get_ui_glyph_bitmap(const lv_font_t* font, uint32_t codepoint);
static const ui_glyph_t* find_ui_glyph(const ui_font_data_t* data, uint32_t codepoint);

/* Stock menu glyph shapes scaled to match the Roboto 12 metrics. */
static const ui_glyph_t small_glyphs[] = {
    {
        /* Delta */
        .codepoint = 0x0394,
        .metrics   = {.adv_w = 10, .box_w = 8, .box_h = 8, .ofs_x = 1, .ofs_y = 1, .bpp = 2},
        .bitmap =
            {
                0x00,
                0x00,
                0x02,
                0x80,
                0x06,
                0xD0,
                0x09,
                0x60,
                0x18,
                0x34,
                0x24,
                0x28,
                0x70,
                0x08,
                0xBA,
                0xAE,
            },
    },
    {
        /* Sigma */
        .codepoint = 0x03A3,
        .metrics   = {.adv_w = 8, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 1, .bpp = 2},
        .bitmap =
            {
                0xFA,
                0xA6,
                0x00,
                0x19,
                0x00,
                0x34,
                0x06,
                0x01,
                0xC0,
                0x60,
                0x0F,
                0xAA,
            },
    },
    {
        /* Omega */
        .codepoint = 0x03A9,
        .metrics   = {.adv_w = 10, .box_w = 8, .box_h = 8, .ofs_x = 1, .ofs_y = 1, .bpp = 2},
        .bitmap =
            {
                0x1E,
                0xE0,
                0xB4,
                0x28,
                0xD0,
                0x08,
                0x80,
                0x09,
                0xC0,
                0x09,
                0xA0,
                0x1C,
                0x28,
                0xB0,
                0x7D,
                0xF4,
            },
    },
    {
        /* Degrees Celsius */
        .codepoint = 0x2103,
        .metrics   = {.adv_w = 12, .box_w = 10, .box_h = 10, .ofs_x = 1, .ofs_y = -1, .bpp = 2},
        .bitmap =
            {
                0x10, 0x00, 0x09, 0x02, 0xA0, 0x01, 0x96, 0xD0, 0x24, 0x05, 0x06, 0x00, 0x00,
                0x60, 0x00, 0x06, 0x00, 0x10, 0x34, 0x09, 0x01, 0xE6, 0x80, 0x01, 0x90,
            },
    },
    {
        /* Preset marker */
        .codepoint = 0xE658,
        .metrics   = {.adv_w = 12, .box_w = 10, .box_h = 9, .ofs_x = 1, .ofs_y = 0, .bpp = 2},
        .bitmap =
            {
                0x1F, 0xAF, 0x47, 0xFF, 0xFD, 0xBF, 0xFF, 0xEB, 0xFF, 0xFE, 0x7F, 0xFF,
                0xD2, 0xFF, 0xF8, 0x0B, 0xFE, 0x00, 0x2F, 0x80, 0x00, 0xF0, 0x00,
            },
    },
};

static ui_font_data_t small_font_data = {
    .base_font   = &lv_font_roboto_12,
    .glyphs      = small_glyphs,
    .glyph_count = sizeof(small_glyphs) / sizeof(small_glyphs[0]),
};

const lv_font_t b6neo_small_font = {
    .get_glyph_dsc    = get_ui_glyph_metrics,
    .get_glyph_bitmap = get_ui_glyph_bitmap,
    .line_height      = 14,
    .base_line        = 3,
    .dsc              = &small_font_data,
};

static bool
get_ui_glyph_metrics(const lv_font_t* font, lv_font_glyph_dsc_t* metrics, uint32_t codepoint, uint32_t next_codepoint)
{
    const ui_font_data_t* data  = font->dsc;
    const ui_glyph_t*     glyph = find_ui_glyph(data, codepoint);
    if (glyph != NULL)
    {
        *metrics = glyph->metrics;
        return true;
    }
    return lv_font_get_glyph_dsc(data->base_font, metrics, codepoint, next_codepoint);
}

static const uint8_t* get_ui_glyph_bitmap(const lv_font_t* font, uint32_t codepoint)
{
    const ui_font_data_t* data  = font->dsc;
    const ui_glyph_t*     glyph = find_ui_glyph(data, codepoint);
    return glyph != NULL ? glyph->bitmap : lv_font_get_glyph_bitmap(data->base_font, codepoint);
}

static const ui_glyph_t* find_ui_glyph(const ui_font_data_t* data, uint32_t codepoint)
{
    for (unsigned index = 0; index < data->glyph_count; ++index)
    {
        if (data->glyphs[index].codepoint == codepoint)
        {
            return &data->glyphs[index];
        }
    }
    return NULL;
}

#endif /* LV_FONT_ROBOTO_12 */
