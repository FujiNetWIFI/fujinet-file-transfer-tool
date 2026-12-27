/*
 * The Adam's screen: Graphics II as a bitmap, 40 columns of 6 x 8 letters
 * in the middle 240 pixels. What the core draws goes into cells; the rows
 * that changed are drawn when a key is asked for, four letters (three
 * bytes of a line) at a time (vdp.asm). Color goes by bytes, eight
 * pixels, so styles that meet within a row share their letters' color.
 *
 * The program drives the VDP itself, its interrupt off. CP/M's own screen
 * is lost by that, and comes back by the BIOS's cold start (sys.asm).
 */
#include "ft.h"
#include "sys.h"

#define COLS  40
#define ROWS  24
#define PATS  0x0000            /* patterns, colors, names, sprites in VRAM */
#define TINTS 0x2000
#define NAMES 0x1800
#define SPRTS 0x1B00
#define NOCAR 0xFF

uint8_t scr_cells[ROWS * COLS];                 /* letters and glyphs (the rig reads them) */
static uint8_t looks[ROWS * COLS];              /* their styles */
static uint16_t stale[ROWS];                    /* a bit for each four columns to draw */
static uint8_t some;
static uint8_t raw;                             /* the terminal is up: no SmartKeys */
static uint8_t car_col, car_row = NOCAR;        /* the caret as drawn */
static uint8_t new_col, new_row = NOCAR;        /* and as asked for */

/* letters' color and the ground: 1 black 2 green 4 blue 5 light blue 6 dark
   red 7 cyan 8 red 11 light yellow 13 magenta 14 gray 15 white */
static const uint8_t tint[STY_COUNT] = {
    0xF4, 0x74, 0xB4,           /* file, directory, tagged */
    0x1F, 0x1B,                 /* the cursor bar */
    0x17, 0xE5,                 /* titles, active and not */
    0xF1, 0xF5, 0xF5,           /* information, bar, key */
    0xF1, 0x1E, 0xF5,           /* dialog, its title, a field */
    0xF8, 0xF4                  /* bad news, frames */
};

static const char numeral[] = " I   II III  IV  V   VI ";
static const char label[] = "CopyMoveGotoMarkTermHelp";

static void four(uint8_t col, uint8_t row)
{
    uint16_t cell = (uint16_t) row * COLS + col;
    uint16_t vram = ((uint16_t) row << 8) + 8 + (uint8_t) (col >> 2) * 24;

    grp_text = scr_cells + cell;
    grp_vram = vram;
    grp_tint[0] = tint[looks[cell]];
    grp_tint[1] = tint[looks[cell + 1]];
    grp_tint[2] = tint[looks[cell + 3]];
    grp_car = (row == car_row && (uint8_t) (car_col - col) < 4) ? (uint8_t) (car_col - col) : NOCAR;
    grp_draw();
    if (col == 0)                       /* the margins take the row's ground */
        vdp_fill(TINTS + vram - 8, grp_tint[0], 8);
    else if (col == COLS - 4)
        vdp_fill(TINTS + vram + 24, grp_tint[2], 8);
}

/* the SmartKeys' labels, a row of numerals over a row of words */
static void keys_row(uint8_t row)
{
    uint8_t low = row == ROWS - 1;
    uint8_t key;
    uint16_t vram = ((uint16_t) row << 8) + 8;

    vdp_fill(PATS + vram - 8, 0, 256);
    vdp_fill(TINTS + vram - 8, 0xF1, 256);
    grp_car = NOCAR;
    for (key = 0; key < 6; ++key) {
        uint8_t back = (key & 1) ? 0xFD : 0xF5;

        vdp_fill(TINTS + vram, back, 40);
        grp_vram = vram + 8;
        grp_text = (const uint8_t *) (low ? label : numeral) + (uint8_t) (key << 2);
        grp_tint[0] = grp_tint[1] = grp_tint[2] = low ? back : 0xF1;
        grp_draw();
        vram += 40;
    }
}

static void caret_moved(uint8_t col, uint8_t row)
{
    if (row != NOCAR) {
        stale[row] |= 1u << (uint8_t) (col >> 2);
        some = 1;
    }
}

static void flush(void)
{
    uint8_t row, col, bar;
    uint16_t bits;

    if (new_row != car_row || (new_row != NOCAR && new_col != car_col)) {
        caret_moved(car_col, car_row);
        car_col = new_col;
        car_row = new_row;
        caret_moved(car_col, car_row);
    }
    if (!some)
        return;
    some = 0;
    for (row = 0; row < ROWS; ++row) {
        bits = stale[row];
        if (!bits)
            continue;
        stale[row] = 0;
        if (row >= ROWS - BAR_ROWS) {
            /* the core's key bar is left empty: that is where the labels go */
            bar = looks[(uint16_t) row * COLS] == STY_BAR && scr_cells[(uint16_t) row * COLS + 1] == ' ';
            if (bar) {
                keys_row(row);
                continue;
            }
            bits = 0x03FF;              /* (labels may be there) */
        }
        for (col = 0; bits; col += 4) {
            if (bits & 1)
                four(col, row);
            bits >>= 1;
        }
    }
}

void scr_init(void)
{
    static const uint8_t regs[8] = { 0x02, 0x80, 0x06, 0xFF, 0x03, 0x36, 0x07, 0x01 };
    uint8_t num;

    sys_init();
    vdp_stat();                         /* an interrupt left standing goes */
    for (num = 0; num < 8; ++num)
        vdp_reg(num, regs[num]);
    vdp_fill(PATS, 0, 0x1800);
    vdp_fill(TINTS, 0x11, 0x1800);
    vdp_names(NAMES);
    vdp_fill(SPRTS, 0xD0, 8);           /* no sprites */
    memset(scr_cells, ' ', sizeof(scr_cells));
    memset(looks, STY_TEXT, sizeof(looks));
    memset(stale, 0xFF, sizeof(stale));
    for (num = 0; num < ROWS; ++num)
        stale[num] = 0x03FF;
    some = 1;
    vdp_reg(1, 0xC0);                   /* the picture on, no interrupt */
}

void scr_done(void)
{
    vdp_reg(1, 0x80);
    sys_exit();
}

static void put(uint16_t cell, uint8_t bit, uint8_t row, uint8_t chr, uint8_t sty)
{
    if (scr_cells[cell] == chr && looks[cell] == sty)
        return;
    scr_cells[cell] = chr;
    looks[cell] = sty;
    stale[row] |= 1u << bit;
    some = 1;
}

void scr_text(uint8_t col, uint8_t row, uint8_t sty, const char *text, uint8_t wid)
{
    uint16_t cell = (uint16_t) row * COLS + col;
    uint8_t chr;

    for (; wid; --wid) {
        chr = ' ';
        if (*text)
            chr = (uint8_t) *text++;
        if (chr < ' ' || chr >= 0x80 + GLY_COUNT)
            chr = '.';
        put(cell++, (uint8_t) (col >> 2), row, chr, sty);
        ++col;
    }
}

void scr_fill(uint8_t col, uint8_t row, uint8_t sty, uint8_t chr, uint8_t wid)
{
    uint16_t cell = (uint16_t) row * COLS + col;

    for (; wid; --wid) {
        put(cell++, (uint8_t) (col >> 2), row, chr, sty);
        ++col;
    }
}

void scr_caret(uint8_t col, uint8_t row, uint8_t show)
{
    new_col = col;
    new_row = show ? row : NOCAR;
}

void scr_scroll(uint8_t top, uint8_t rows)
{
    uint16_t cell = (uint16_t) top * COLS;
    uint8_t col;

    for (; --rows; ++top)
        for (col = 0; col < COLS; ++col) {
            put(cell, (uint8_t) (col >> 2), top, scr_cells[cell + COLS], looks[cell + COLS]);
            ++cell;
        }
    scr_fill(0, top, STY_TEXT, ' ', COLS);
}

void scr_show(void)
{
}

void scr_line(uint8_t has)
{
    raw = has;
    stale[ROWS - 1] = 0x03FF;
    some = 1;
}

/* ---- the keyboard, asked over AdamNet as EOS and CP/M's BIOS do ---- */

unsigned char kbd_idle;         /* 1 = waiting for a key: the rig's cue */
unsigned char kbd_taken;        /* counts the keys taken, for the rig too */

/* the keys past ASCII */
static const uint8_t codes[] = {
    0xA0, KEY_UP, 0xA1, KEY_RIGHT, 0xA2, KEY_DOWN, 0xA3, KEY_LEFT,
    0xA4, KEY_PGUP, 0xA5, KEY_END, 0xA6, KEY_PGDN, 0xA7, KEY_HOME, 0x80, KEY_HOME,
    0x81, KEY_F4, 0x82, KEY_F5, 0x83, KEY_F3, 0x84, KEY_F2, 0x85, KEY_BACK, 0x86, KEY_HELP,
    0x90, '+', 0x91, KEY_ESC,           /* WILD CARD, UNDO */
    0x92, KEY_F5, 0x9A, KEY_F4,         /* MOVE, COPY */
    0x94, KEY_INS, 0x96, KEY_CLEAR, 0x97, KEY_F8,       /* INSERT, CLEAR, DELETE */
    0
};

uint8_t kbd_poll(void)
{
    const uint8_t *ptr;
    uint8_t key;

    flush();
    key = key_read();
    if (key < 0x80)
        return key;
    if (raw && key == 0x81)
        return KEY_QUIT;                /* the terminal: hang up */
    for (ptr = codes; *ptr; ptr += 2)
        if (*ptr == key)
            return ptr[1];
    return 0;
}

uint8_t kbd_get(void)
{
    uint8_t key = kbd_poll();

    if (!key) {
        kbd_idle = 1;
        while ((key = kbd_poll()) == 0)
            ;
        kbd_idle = 0;
    }
    ++kbd_taken;
    return key;
}
