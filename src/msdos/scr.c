/*
 * The PC's screen and keyboard: characters and attributes written straight
 * into the text page (B800 for color, B000 for a monochrome adapter), the
 * keyboard through the BIOS.
 */
#include <dos.h>
#include <i86.h>
#include <bios.h>
#include <conio.h>
#include <stdlib.h>
#include "ft.h"

unsigned char plat_mark[2];             /* the rig finds our data by this */
unsigned char kbd_idle;                 /* 1 while waiting for a key: the rig's cue */
unsigned char net_there;
unsigned char fuji_slot[26];            /* by drive: its FujiNet slot, from 1, or 0 */
unsigned char scr_spoilt;               /* something else wrote on the screen */

static unsigned char far *page;
static const uint8_t *attrs;
static uint8_t old_mode;
static uint8_t snow;                    /* IBM's CGA: write only in the retrace */

/* attributes by style: background << 4 | text */
static const uint8_t colors[STY_COUNT] = {
    0x17,       /* a file: light gray on blue */
    0x1F,       /* a directory: white */
    0x1E,       /* tagged: yellow */
    0x30,       /* the cursor bar: black on cyan */
    0x3E,       /* the cursor on a tagged entry */
    0x30,       /* the active pane's title */
    0x1B,       /* the other pane's title */
    0x07,       /* the information line */
    0x30,       /* the key bar */
    0x07,       /* a key's number in it */
    0x70,       /* a dialog: black on gray */
    0x6F,       /* its title: white on brown */
    0x0F,       /* a field being typed into */
    0x4F,       /* bad news: white on red */
    0x1B        /* frames: light cyan on blue */
};

static const uint8_t monos[STY_COUNT] = {
    0x07, 0x0F, 0x01, 0x70, 0x70, 0x70, 0x07, 0x07, 0x07, 0x70,
    0x70, 0x0F, 0x07, 0x70, 0x07
};

/* code page 437 for the glyphs past ASCII */
static const uint8_t glyphs[GLY_COUNT] = {
    0xC4, 0xB3, 0xDA, 0xBF, 0xC0, 0xD9,         /* lines and corners */
    0xFB, 0xAF,                                 /* tag mark, part left out */
    0xDB, 0xB0,                                 /* bar done, to do */
    0x18, 0x19,                                 /* arrows */
    0xC3, 0xB4,                                 /* tees */
    ' ',                                        /* directories are told by color */
    0xB3                                        /* a frame's right side */
};

static void video(union REGS *regs)
{
    int86(0x10, regs, regs);
}

/*
 * One cell. The original Color/Graphics Adapter shows "snow" when its
 * memory is written while it is drawing, so there a write goes in at once
 * between frames, and otherwise waits for the next line's retrace to
 * start.
 */
extern void put_calm(unsigned far *cell, unsigned both);
#pragma aux put_calm = \
    "mov dx, 03DAh" \
    "cli" \
    "in al, dx" \
    "test al, 8" \
    "jnz short putnow" \
    "putbusy: in al, dx" \
    "test al, 1" \
    "jnz short putbusy" \
    "putidle: in al, dx" \
    "test al, 9" \
    "jz short putidle" \
    "putnow: mov ax, bx" \
    "stosw" \
    "sti" \
    parm [es di] [bx] modify [ax dx di];

static void put(unsigned far *cell, unsigned both)
{
    if (snow)
        put_calm(cell, both);
    else
        *cell = both;
}

/* a CGA and nothing newer: no EGA or VGA BIOS, not a PCjr, not a Tandy */
static uint8_t plain_cga(void)
{
    union REGS regs;

    regs.w.ax = 0x1A00;
    video(&regs);
    if (regs.h.al == 0x1A)
        return 0;
    regs.h.ah = 0x12;
    regs.h.bl = 0x10;
    video(&regs);
    if (regs.h.bl != 0x10)
        return 0;
    if (*(unsigned char far *) MK_FP(0xF000, 0xFFFE) == 0xFD)
        return 0;
    if (*(unsigned char far *) MK_FP(0xF000, 0xC000) == 0x21)
        return 0;
    return 1;
}

/*
 * Something answers INT F5h. With no FujiNet its vector is whatever the
 * boot left (the PC's BIOS runs its stack across it), so the segment it
 * points into has to start as FUJINET.SYS does, and as the FujiNet card's
 * ROM copies: a block device's header with a FAT BPB, entry points, and
 * 1 to 26 units. Below DOS 3.1 a drive cannot be asked instead: DOS reads
 * the disk first, and an empty slot stops it with Abort, Retry, Ignore.
 */
static uint8_t fuji_there(void)
{
    void __far *vec = (void __far *) _dos_getvect(0xF5);
    unsigned seg = FP_SEG(vec);
    uint8_t units;

    if (!vec || seg < 0x60)
        return 0;
    units = *(uint8_t __far *) MK_FP(seg, 10);
    return (*(unsigned __far *) MK_FP(seg, 4) & 0xA000) == 0x2000
        && *(unsigned __far *) MK_FP(seg, 6) && *(unsigned __far *) MK_FP(seg, 8)
        && units && units <= 26;
}

void scr_init(void)
{
    union REGS regs;
    struct {
        uint8_t ask;
        char    mark[4];
        uint8_t unit;
#ifdef NET_NIO
        uint8_t version, units, slot;
#endif
    } query;
    uint8_t drive;

    regs.h.ah = 0x0F;
    video(&regs);
    old_mode = regs.h.al;
    /* the equipment word, not the mode, says which adapter is the screen */
    if ((*(unsigned far *) MK_FP(0x40, 0x10) & 0x30) == 0x30) {
        page = MK_FP(0xB000, 0);
        attrs = monos;
    } else {
        page = MK_FP(0xB800, 0);
        attrs = colors;
        if (old_mode != 3) {
            regs.w.ax = 0x0003;
            video(&regs);
        }
        snow = plain_cga();
    }
    scr_caret(0, 0, 0);

    net_there = fuji_there();
#ifdef NET_NIO
    if (net_there)
        net_there = nio_there();
#endif
    /* which drives are the FujiNet's: DOS 3.1 on, where asking is safe */
    if (net_there && (_osmajor > 3 || (_osmajor == 3 && _osminor >= 10)))
        for (drive = 1; drive <= 26; ++drive) {
            memset(&query, 0, sizeof(query));
            regs.w.ax = 0x4404;
            regs.h.bl = drive;
            regs.w.cx = sizeof(query);
            regs.w.dx = (unsigned) &query;
            intdos(&regs, &regs);
            if (regs.w.cflag || memcmp(query.mark, "FUJI", 4))
                continue;
            fuji_slot[drive - 1] = (uint8_t) (query.unit + 1);
#ifdef NET_NIO
            /* a drive can be given another slot: ask which it has */
            query.ask = 3;
            regs.w.ax = 0x4404;
            regs.h.bl = drive;
            regs.w.cx = sizeof(query);
            regs.w.dx = (unsigned) &query;
            intdos(&regs, &regs);
            if (!regs.w.cflag)
                fuji_slot[drive - 1] = (uint8_t) (query.slot + 1);
#endif
        }

    plat_mark[0] = 0x3C;
    plat_mark[1] = 0xC3;
}

void scr_done(void)
{
    union REGS regs;

    regs.w.ax = old_mode;
    video(&regs);
    scr_caret(0, 0, 1);
}

void scr_text(uint8_t col, uint8_t row, uint8_t sty, const char *text, uint8_t wid)
{
    unsigned far *cell = (unsigned far *) page + (unsigned) row * SCR_COLS + col;
    unsigned attr = (unsigned) attrs[sty] << 8;
    uint8_t chr;

    while (wid--) {
        chr = ' ';
        if (*text) {
            chr = (uint8_t) *text++;
            if (chr >= 0x80 && chr < 0x80 + GLY_COUNT)
                chr = glyphs[chr - 0x80];
        }
        put(cell++, attr | chr);
    }
}

void scr_fill(uint8_t col, uint8_t row, uint8_t sty, uint8_t chr, uint8_t wid)
{
    unsigned far *cell = (unsigned far *) page + (unsigned) row * SCR_COLS + col;
    unsigned both;

    if (chr >= 0x80 && chr < 0x80 + GLY_COUNT)
        chr = glyphs[chr - 0x80];
    both = ((unsigned) attrs[sty] << 8) | chr;
    while (wid--)
        put(cell++, both);
}

/* a dialog's shadow: what is there stays, in dark gray on black */
void scr_shade(uint8_t col, uint8_t row, uint8_t wid)
{
    unsigned far *cell;
    unsigned attr = attrs == colors ? 0x0800 : 0x0700;

    if (row >= SCR_ROWS)
        return;
    cell = (unsigned far *) page + (unsigned) row * SCR_COLS + col;
    for (; wid && col < SCR_COLS; --wid, ++col, ++cell)
        put(cell, (*cell & 0xFF) | attr);
}

void scr_caret(uint8_t col, uint8_t row, uint8_t show)
{
    union REGS regs;

    regs.h.ah = 0x02;
    regs.h.bh = 0;
    regs.h.dh = row;
    regs.h.dl = col;
    video(&regs);
    regs.h.ah = 0x01;
    regs.w.cx = show ? (attrs == colors ? 0x0607 : 0x0B0C) : 0x2000;
    video(&regs);
}

void scr_scroll(uint8_t top, uint8_t rows)
{
    union REGS regs;

    regs.w.ax = 0x0601;
    regs.h.bh = attrs[STY_TEXT];
    regs.h.ch = top;
    regs.h.cl = 0;
    regs.h.dh = (uint8_t) (top + rows - 1);
    regs.h.dl = SCR_COLS - 1;
    video(&regs);
}

void scr_show(void)
{
}

/* keys with no character: the BIOS's scan code to ours */
static const uint8_t scans[] = {
    0x48, KEY_UP, 0x50, KEY_DOWN, 0x4B, KEY_LEFT, 0x4D, KEY_RIGHT,
    0x49, KEY_PGUP, 0x51, KEY_PGDN, 0x47, KEY_HOME, 0x4F, KEY_END,
    0x52, KEY_INS, 0x53, KEY_DEL, 0x0F, KEY_TAB,
    0x3B, KEY_HELP, 0x3C, KEY_F2, 0x3D, KEY_F3, 0x3E, KEY_F4, 0x3F, KEY_F5,
    0x40, KEY_F6, 0x41, KEY_F7, 0x42, KEY_F8, 0x43, KEY_BACK, 0x44, KEY_QUIT,
    0
};

uint8_t kbd_poll(void)
{
    unsigned key;
    const uint8_t *ptr;
    uint8_t chr;

    if (!_bios_keybrd(_KEYBRD_READY))
        return 0;
    key = _bios_keybrd(_KEYBRD_READ);
    chr = (uint8_t) key;
    if (chr == 0 || chr == 0xE0) {
        for (ptr = scans; *ptr; ptr += 2)
            if (*ptr == (uint8_t) (key >> 8))
                return ptr[1];
        return 0;
    }
    if (chr == 0x19 || chr == 0x15 || chr == 0x7F)
        return KEY_CLEAR;               /* Ctrl-Y, Ctrl-U, Ctrl-Backspace: empty the field */
    if (chr < ' ' && chr != KEY_ENTER && chr != KEY_ESC && chr != KEY_TAB && chr != KEY_BKSP)
        return 0;
    return chr < 0x7F ? chr : 0;
}

uint8_t kbd_get(void)
{
    uint8_t key;

    kbd_idle = 1;
    while ((key = kbd_poll()) == 0)
        ;
    kbd_idle = 0;
    return key;
}
