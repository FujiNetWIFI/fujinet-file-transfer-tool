/*
 * The keyboard: the matrix (kb.s) turned into keys. The program reads it
 * itself, since the ROM's routine gives RUB OUT and SHIFT-O one code.
 *
 * As on the C1P: SHIFT LOCK down gives capitals, up small letters and
 * capitals with SHIFT; a key's second sign comes with either SHIFT (on
 * K L M N O with SHIFT LOCK down or the right SHIFT); CTRL with a letter
 * is that control code. LINE FEED stands in for TAB. (After Gmail's.)
 */
#include "ft.h"
#include "osi.h"

#define REPEAT_DELAY    450     /* ms */
#define REPEAT_RATE     80
#define GAP_MS          40      /* longer between looks: the program was busy */

#define MOD_LOCK    0x01        /* row 0's columns */
#define MOD_RSHIFT  0x02
#define MOD_LSHIFT  0x04
#define MOD_ESC     0x20
#define MOD_CTRL    0x40

#define CTL(chr)    ((chr) & 0x1F)

static const char key_base[64] = {
    0,    0,    0,    0,    0,    0,    0,    0,
    0,    'P',  ';',  '/',  ' ',  'Z',  'A',  'Q',
    0,    ',',  'M',  'N',  'B',  'V',  'C',  'X',
    0,    'K',  'J',  'H',  'G',  'F',  'D',  'S',
    0,    'I',  'U',  'Y',  'T',  'R',  'E',  'W',
    0,    0,    0,    0x0D, 0x0A, 'O',  'L',  '.',
    0,    0,    0x7F, '-',  ':',  '0',  '9',  '8',
    0,    '7',  '6',  '5',  '4',  '3',  '2',  '1'
};

static const char key_shift[64] = {
    0,    0,    0,    0,    0,    0,    0,    0,
    0,    0,    '+',  '?',  0,    0,    0,    0,
    0,    '<',  ']',  '^',  0,    0,    0,    0,
    0,    '[',  0,    0,    0,    0,    0,    0,
    0,    0,    0,    0,    0,    0,    0,    0,
    0,    0,    0,    0,    0,    '_',  0x5C, '>',
    0,    0,    0,    '=',  '*',  '@',  ')',  '(',
    0,    0x27, '&',  '%',  '$',  '#',  '"',  '!'
};

/* control keys with a meaning of ours; and what the terminal keeps */
static const uint8_t means[] = {
    CTL('E'), KEY_UP, CTL('X'), KEY_DOWN, CTL('S'), KEY_LEFT, CTL('D'), KEY_RIGHT,
    CTL('R'), KEY_PGUP, CTL('C'), KEY_PGDN, CTL('T'), KEY_HOME, CTL('V'), KEY_END,
    CTL('W'), KEY_HELP, CTL('U'), KEY_CLEAR, 0x0A, KEY_TAB, 0x7F, KEY_BKSP, 0
};

unsigned char kbd_raw;
unsigned char kbd_idle;                 /* 1 = waiting for a key: the rig's cue */
unsigned char kbd_taken;                /* counts the keys taken, for the rig too */

#define QUEUE   8
static uint8_t  queue[QUEUE];
static uint8_t  head, tail;
static uint8_t  seen[8];                /* kb_rows at the last look */
static uint8_t  held;                   /* the key repeating, or 0 */
static uint8_t  held_row, held_bit;
static uint16_t held_at;                /* osi_ms when it next comes again */
static uint16_t serviced;               /* osi_ms at the last look */

static void put(uint8_t key)
{
    uint8_t next = (uint8_t) ((tail + 1) & (QUEUE - 1));

    if (next == head)
        return;
    queue[tail] = key;
    tail = next;
}

static uint8_t sign(uint8_t idx)
{
    uint8_t mods = kb_rows[0];
    uint8_t base = (uint8_t) key_base[idx];
    uint8_t alt = (uint8_t) key_shift[idx];
    uint8_t shift = (uint8_t) (mods & (MOD_RSHIFT | MOD_LSHIFT));

    if (base >= 'A' && base <= 'Z') {
        if (mods & MOD_CTRL)
            return CTL(base);
        if (alt && ((mods & MOD_RSHIFT) || (shift && (mods & MOD_LOCK))))
            return alt;
        return (mods & MOD_LOCK) || shift ? base : (uint8_t) (base | 0x20);
    }
    return alt && shift ? alt : base;
}

void kb_service(void)
{
    uint8_t row, bit, col, now, fresh, key;

    /* after a while unscanned a key still held starts its delay again */
    if ((uint16_t) (osi_ms - serviced) > GAP_MS)
        held_at = osi_ms + REPEAT_DELAY;
    serviced = osi_ms;
    if (kb_scan()) {
        now = kb_rows[0];               /* ESC is row 0's one key */
        if ((now & MOD_ESC) && !(seen[0] & MOD_ESC))
            put(KEY_ESC);
        seen[0] = now;
        for (row = 1; row < 8; ++row) {
            now = kb_rows[row];
            fresh = (uint8_t) (now & ~seen[row]);
            seen[row] = now;
            for (col = 0, bit = 1; fresh; ++col, bit <<= 1) {
                if (!(fresh & bit))
                    continue;
                fresh &= (uint8_t) ~bit;
                key = sign((uint8_t) ((row << 3) + col));
                if (!key)
                    continue;
                put(key);
                held = key == KEY_ENTER ? 0 : key;
                held_row = row;
                held_bit = bit;
                held_at = osi_ms + REPEAT_DELAY;
            }
        }
    }
    if (held) {
        if (!(kb_rows[held_row] & held_bit)) {
            held = 0;
        } else if ((int16_t) (osi_ms - held_at) >= 0) {
            held_at += REPEAT_RATE;
            if (head == tail)
                put(held);
        }
    }
}

uint8_t kbd_poll(void)
{
    const uint8_t *ptr;
    uint8_t key;

    osi_poll();
    if (head == tail)
        return 0;
    key = queue[head];
    head = (uint8_t) ((head + 1) & (QUEUE - 1));
    if (kbd_raw) {
        if (key == CTL('B'))
            return KEY_BACK;
        if (key == CTL('Q'))
            return KEY_QUIT;
        return key == 0x7F ? KEY_BKSP : key;
    }
    for (ptr = means; *ptr; ptr += 2)
        if (*ptr == key)
            return ptr[1];
    return key;
}

uint8_t kbd_get(void)
{
    uint8_t key;

    kbd_idle = 1;
    while ((key = kbd_poll()) == 0)
        ;
    kbd_idle = 0;
    ++kbd_taken;
    return key;
}
