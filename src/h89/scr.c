/*
 * The Heathkit H89's screen and keyboard: its built-in H19 terminal, 80
 * columns by 24 lines and a 25th, at 9600 baud. A whole screen is two
 * seconds of sending, so the program draws into a picture of the screen
 * it wants, and only the cells that differ from what the terminal shows
 * are sent, when the program next waits for a key or looks for one.
 *
 * A cell is one byte: bit 7 reverse video; 20h-7Eh a character; 01h-1Fh
 * one of the terminal's graphics characters (^ _ ` a-z { |, less 5Dh).
 *
 * The way of working, and the console calls in con.c, follow the H89
 * layer of fujinet-config and the FujiNet mail and calendar programs.
 */
#include <stdlib.h>
#include "ft.h"
#include "con.h"
#ifdef MEM_HEAP
#include "mem.h"
#endif

#define ESC      0x1B
#define REV      0x80
#define LOST     0xFF           /* a cell the terminal may show anything in */
#define GFX(chr) ((uint8_t) ((chr) - 0x5D))
#define ROWS     SCR_ROWS
#define COLS     SCR_COLS
#define WAIT_ESC 10             /* ticks (20 ms) for what follows an ESC */

unsigned char kbd_idle;         /* 1 while waiting for a key: the test rig's cue */
unsigned char kbd_taken;        /* counts the keys taken, for the rig too */

static uint8_t want[ROWS][COLS];
static uint8_t have[ROWS][COLS];
static uint8_t dirty[ROWS];
static uint8_t some;            /* a row is dirty */
static uint8_t now_rev, now_gfx;        /* the terminal's modes */
static uint8_t at_col, at_row;          /* its cursor; at_row LOST: not known */
static uint8_t car_col, car_row, car_on, car_shown;
static uint8_t raw;             /* the terminal is the far end's (scr_raw) */
static uint8_t last_raw;
static int16_t held = -1;       /* a byte read after an ESC that was the ESC key */

/* styles drawn in reverse: cursor bars, titles, key names, a field, bad news */
static const uint8_t reverse[STY_COUNT] = {
    0, 0, 0, REV, REV, REV, 0, 0, 0, REV, 0, REV, REV, REV, 0
};

/* the glyphs past ASCII as cells */
static const uint8_t glyphs[GLY_COUNT] = {
    GFX('a'), GFX('`'), GFX('f'), GFX('c'), GFX('e'), GFX('d'),     /* lines, corners */
    GFX('^'), '~',                                                  /* tag, part left out */
    REV | ' ', GFX('i'),                                            /* bar done, to do */
    '^', GFX('k'),                                                  /* more above, below */
    GFX('v'), GFX('t'),                                             /* tees */
    ' ', GFX('`')
};

static void esc(uint8_t chr)
{
    con_out(ESC);
    con_out(chr);
}

static void move(uint8_t col, uint8_t row)
{
    if (at_row == row && at_col == col)
        return;
    esc('Y');
    con_out((uint8_t) (32 + row));
    con_out((uint8_t) (32 + col));
    at_row = row;
    at_col = col;
}

static void send(uint8_t cell)
{
    uint8_t rev = cell & REV;
    uint8_t chr = cell & 0x7F;
    uint8_t gfx = chr < ' ';

    if (rev != now_rev) {
        esc(rev ? 'p' : 'q');
        now_rev = rev;
    }
    if (gfx != now_gfx) {
        esc(gfx ? 'F' : 'G');
        now_gfx = gfx;
    }
    con_out(gfx ? (uint8_t) (chr + 0x5D) : chr);
    if (at_col < COLS - 1)
        ++at_col;                       /* at the last column it stays */
}

/* one row: the cells that differ, and those between two that do when that is cheaper */
static void row_out(uint8_t row)
{
    uint8_t *new = want[row];
    uint8_t *old = have[row];
    uint8_t col, end, last, gap;

    for (last = COLS; last && new[last - 1] == old[last - 1]; --last)
        ;
    for (col = 0; col < last; ++col) {
        if (new[col] == old[col])
            continue;
        /* blank from here on, and enough there to make wiping worth it? */
        for (end = col, gap = 0; end < COLS && new[end] == ' '; ++end)
            if (old[end] != ' ')
                ++gap;
        if (end == COLS && gap > 3) {
            move(col, row);
            if (now_rev) {
                esc('q');
                now_rev = 0;
            }
            esc('K');
            memset(old + col, ' ', COLS - col);
            return;
        }
        move(col, row);
        gap = 0;
        for (; col < last; ++col) {
            if (new[col] == old[col]) {
                if (++gap > 3)
                    break;
            } else {
                gap = 0;
            }
            send(new[col]);
            old[col] = new[col];
        }
    }
}

static void caret(void)
{
    uint8_t show = car_on && !raw;

    if (show)
        move(car_col, car_row);
    if (show != car_shown) {
        esc(show ? 'y' : 'x');
        con_out('5');
        car_shown = show;
    }
}

/* bring the terminal up to date */
static void flush(void)
{
    uint8_t row;

    if (some) {
        some = 0;
        if (raw) {                      /* only the 25th line is ours: keep the cursor */
            if (dirty[ROWS - 1]) {
                esc('j');
                esc('w');               /* (no wrap while its last column is written) */
                at_row = LOST;
                dirty[ROWS - 1] = 0;
                row_out(ROWS - 1);
                if (now_rev)
                    esc('q');
                if (now_gfx)
                    esc('G');
                now_rev = now_gfx = 0;
                esc('v');
                esc('k');
            }
            return;
        }
        if (car_shown) {
            esc('x');
            con_out('5');
            car_shown = 0;
        }
        for (row = 0; row < ROWS; ++row)
            if (dirty[row]) {
                dirty[row] = 0;
                row_out(row);
            }
    }
    if (!raw)
        caret();
}

#ifdef __HDOS__
unsigned char hdos_room(void);          /* hdos/loc.c */
#endif

void scr_init(void)
{
#ifdef __HDOS__
    static const char sorry[] = "FT needs more memory than HDOS has left: load fewer drivers.\r\n";
    const char *ptr;

    if (!hdos_room()) {
        for (ptr = sorry; *ptr; ++ptr)
            con_out((uint8_t) *ptr);
        exit(1);
    }
#endif
#ifdef MEM_HEAP
    mem_init();
#endif
    con_init();
    esc('G');                           /* graphics characters off */
    esc('q');                           /* reverse video off */
    esc('x');                           /* cursor off */
    con_out('5');
    esc('x');                           /* a block cursor, for when it shows */
    con_out('4');
    esc('w');                           /* no wrap at the end of a line */
    esc('t');                           /* keypad shifted: arrows are ESC A-D */
    esc('x');                           /* the 25th line on */
    con_out('1');
    esc('E');                           /* clear the 24 lines */
    esc('Y');                           /* and the 25th */
    con_out(32 + ROWS - 1);
    con_out(32);
    esc('l');
    memset(want, ' ', sizeof(want));
    memset(have, ' ', sizeof(have));
    at_row = LOST;
}

void scr_done(void)
{
    uint16_t then;

    /* back to what the terminal's switches set, on a clear screen */
    esc('y');
    con_out('1');
    esc('z');
    then = TICKS;
    while ((uint16_t) (TICKS - then) < 100)
        ;
    con_exit();
}

void scr_text(uint8_t col, uint8_t row, uint8_t sty, const char *text, uint8_t wid)
{
    uint8_t *cell = want[row] + col;
    uint8_t rev = reverse[sty];
    uint8_t chr;

    while (wid--) {
        chr = ' ';
        if (*text) {
            chr = (uint8_t) *text++;
            if (chr >= 0x80)
                chr = (uint8_t) (chr - 0x80) < GLY_COUNT ? glyphs[chr - 0x80] : ' ';
        }
        chr ^= rev;                     /* (the bar's own reverse turns plain in a reverse row) */
        if (*cell != chr) {
            *cell = chr;
            dirty[row] = some = 1;
        }
        ++cell;
    }
}

void scr_fill(uint8_t col, uint8_t row, uint8_t sty, uint8_t chr, uint8_t wid)
{
    uint8_t *cell = want[row] + col;

    if (chr >= 0x80)
        chr = (uint8_t) (chr - 0x80) < GLY_COUNT ? glyphs[chr - 0x80] : ' ';
    chr ^= reverse[sty];
    while (wid--) {
        if (*cell != chr) {
            *cell = chr;
            dirty[row] = some = 1;
        }
        ++cell;
    }
}

void scr_caret(uint8_t col, uint8_t row, uint8_t show)
{
    car_col = col;
    car_row = row;
    car_on = show;
}

/* rows from top move up one; the terminal does it itself for its 24 lines */
void scr_scroll(uint8_t top, uint8_t rows)
{
    uint8_t last = (uint8_t) (top + rows - 1);

    flush();
    memmove(want[top], want[top + 1], (uint16_t) (rows - 1) * COLS);
    memset(want[last], ' ', COLS);
    if (top == 0 && rows == ROWS - 1) {
        move(0, last);
        con_out(CH_LF);
        memmove(have[0], have[1], (uint16_t) (rows - 1) * COLS);
        memset(have[last], ' ', COLS);
    } else {
        for (; top <= last; ++top)
            dirty[top] = 1;
        some = 1;
    }
}

void scr_show(void)
{
}

/*
 * The terminal handed to the far end and taken back. While it is theirs
 * only the 25th line is drawn here; when it comes back nothing on it is
 * known, and all of it is drawn again.
 */
void scr_raw(uint8_t theirs)
{
    uint8_t row;

    flush();
    raw = theirs;
    if (theirs) {
        esc('H');
        esc('v');                       /* wrap at the end of a line */
        esc('y');
        con_out('5');
        car_shown = 1;
        last_raw = 0;
    } else {
        esc('G');
        esc('q');
        esc('w');
        esc('t');
        esc('x');
        con_out('1');
        now_rev = now_gfx = 0;
        at_row = LOST;
        memset(have, LOST, sizeof(have) - COLS);
        for (row = 0; row < ROWS; ++row)
            dirty[row] = 1;
        some = 1;
    }
}

/* a byte from the far end, as it is; a line feed alone gets its return */
void scr_far(uint8_t chr)
{
    if (chr == CH_LF && last_raw != CH_CR)
        con_out(CH_CR);
    con_out(chr);
    last_raw = chr;
}

/* the far end's screen cleared (ours, before it is handed over) */
void scr_wipe(void)
{
    uint8_t row;

    for (row = 0; row < ROWS - 1; ++row)
        scr_fill(0, row, STY_TEXT, ' ', COLS);
}

/* the byte after an ESC, or -1 if none comes in time: then it was the ESC key */
static int16_t follower(void)
{
    uint16_t then = TICKS;
    int16_t got;

    do {
        got = con_in();
        if (got >= 0)
            return got;
    } while ((uint16_t) (TICKS - then) < WAIT_ESC);
    return -1;
}

/* the keypad (shifted) and the function keys come as ESC and a letter */
static const uint8_t after[] = {
    'A', KEY_UP, 'B', KEY_DOWN, 'C', KEY_RIGHT, 'D', KEY_LEFT,
    'H', KEY_HOME, '@', KEY_INS, 'O', KEY_INS, 'L', KEY_END,
    'N', KEY_PGUP, 'M', KEY_PGDN, 'J', KEY_CLEAR, 'E', KEY_CLEAR,
    'S', KEY_HELP, 'T', KEY_F2, 'U', KEY_F3, 'V', KEY_F4, 'W', KEY_F5,
    'P', KEY_BACK, 'Q', KEY_F8, 'R', KEY_QUIT,
    0
};

uint8_t kbd_poll(void)
{
    const uint8_t *ptr;
    int16_t got;

    flush();
    if (held >= 0) {
        got = held;
        held = -1;
    } else {
        got = con_in();
    }
    if (got < 0)
        return 0;
    got &= 0x7F;
    if (got != ESC)
        return (uint8_t) got;
    got = follower();
    for (ptr = after; *ptr; ptr += 2)
        if (*ptr == got)
            return ptr[1];
    held = got;                         /* ESC, then an ordinary key: that one next time */
    return KEY_ESC;
}

/* (idle only once the screen is all sent: the first look for a key sends it) */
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
