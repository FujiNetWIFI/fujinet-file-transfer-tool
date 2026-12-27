/*
 * The screen, straight into its memory. With the 630's color a style is a
 * color; without, the ROM's own graphics tell things apart: an arrow at
 * the cursor's line (a star when it is tagged), a solid bar after the active pane's place and a thin
 * one after the other's, a line under what is typed.
 */
#include "ft.h"
#include "osi.h"

#define G_ARROW 0x12                    /* (the ROM draws its bits right to left) */
#define G_LINE  0x84
#define G_SOLID 0xA1
#define G_UNDER 0x80

static const uint8_t tint[STY_COUNT] = {
    C_PLAIN, C_CYAN, C_YELLOW,
    C_INVERT, C_YELLOW | C_INVERT,
    C_CYAN | C_INVERT, C_CYAN,
    C_PLAIN, C_GREEN, C_GREEN | C_INVERT,
    C_PLAIN, C_YELLOW | C_INVERT, C_INVERT,
    C_RED | C_INVERT, C_CYAN
};

static const uint8_t glyphs[GLY_COUNT] = {
    G_LINE, 0x8B, ' ', ' ', ' ', ' ',
    0xE8, '.', G_SOLID, 0xBB, 0x10, 0x14, ' ', ' ', '/', 0x8B
};

static uint8_t *car_at;                 /* the caret's cell, or 0 */
static uint8_t car_was;

static uint8_t *cell(uint8_t col, uint8_t row)
{
#if OSI_LAYOUT == 48
    return OSI_VRAM + VFIRST + ((uint16_t) row << 6) + col;
#else
    return OSI_VRAM + VFIRST + ((uint16_t) row << 5) + col;
#endif
}

/* a character as this ROM has it: | } ~ are elsewhere */
static uint8_t shape(uint8_t chr)
{
    if (chr >= 0x80)
        return chr < 0x80 + GLY_COUNT ? glyphs[chr - 0x80] : ' ';
    if (chr < ' ' || chr == 0x7F)
        return ' ';
    if (chr == 0x7C)
        return 0x7D;
    if (chr == 0x7D)
        return 0x7C;
    if (chr == 0x7E)
        return 0x7F;
    return chr;
}

void scr_init(void)
{
    sys_init();
}

void scr_done(void)
{
    sys_exit();
}

void scr_text(uint8_t col, uint8_t row, uint8_t sty, const char *text, uint8_t wid)
{
    uint8_t *spot = cell(col, row);
    uint8_t idx, chr, last;
    uint8_t pad = ' ';

    for (idx = 0; idx < wid && text[idx]; ++idx)
        spot[idx] = shape((uint8_t) text[idx]);
    if (!osi_color) {
        if (sty == STY_TITLE)
            pad = G_SOLID;
        else if (sty == STY_TITOFF || sty == STY_BOXT)
            pad = G_LINE;
        else if (sty == STY_EDIT)
            pad = G_UNDER;
    }
    if (pad != ' ')                     /* blanks inside too, but the one after a word */
        for (last = 1; last + 1 < idx; ++last)
            if (spot[last] == ' ' && spot[last + 1] == ' ' && (spot[last - 1] == ' ' || spot[last - 1] == pad))
                spot[last] = pad;
    while (idx < wid)
        spot[idx++] = pad;
    if (!osi_color) {
        if ((sty == STY_CUR || sty == STY_CURTAG) && wid)
            spot[0] = sty == STY_CUR ? G_ARROW : '*';
        return;
    }
    spot += 0x400;
    chr = tint[sty];
    for (idx = 0; idx < wid; ++idx)
        spot[idx] = chr;
}

void scr_fill(uint8_t col, uint8_t row, uint8_t sty, uint8_t chr, uint8_t wid)
{
    uint8_t *spot = cell(col, row);

    memset(spot, shape(chr), wid);
    if (osi_color)
        memset(spot + 0x400, tint[sty], wid);
}

void scr_caret(uint8_t col, uint8_t row, uint8_t show)
{
    uint8_t *spot = show ? cell(col, row) : 0;

    if (car_at == spot && (!spot || *spot == G_SOLID))
        return;
    if (car_at && *car_at == G_SOLID)
        *car_at = car_was;
    car_at = spot;
    if (spot) {
        car_was = *spot;
        *spot = G_SOLID;
    }
}

void scr_scroll(uint8_t top, uint8_t rows)
{
    uint8_t *spot;

    for (; --rows; ++top) {
        spot = cell(0, top);
        memcpy(spot, spot + VSTRIDE, SCR_COLS);
        osi_poll();
    }
    scr_fill(0, top, STY_TEXT, ' ', SCR_COLS);
}

void scr_show(void)
{
}
