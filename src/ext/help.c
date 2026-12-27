/*
 * Help: the topic for whatever is on screen, one page at a time. The text
 * comes from hlp_text(), which a platform may keep in the program or fetch
 * from disk; tools/mkhelp.py wraps it to the screen's width.
 */
#include "ui.h"

#define HLP_ROWS (SCR_ROWS - 2)

#ifdef HLP_WRAP
/*
 * The text is kept as paragraphs, one line each, and wrapped to the screen
 * here: for a machine whose screen is 40 or 80 columns wide. An item
 * starts with a space, and its later lines start three in. With HLP_BPE
 * the text is packed: a byte from 80h up stands for two (hlp_pairs).
 */
static const uint8_t *src;              /* the text still to come */
static char held[SCR_MAXC + 2];         /* the line being filled */
static uint8_t hlen;
static uint8_t hang;                    /* where a paragraph's later lines start */
static uint8_t fresh;                   /* a paragraph is about to start */
static uint8_t bare;                    /* held is only the indent of a line to come */

#ifdef HLP_BPE
extern const uint8_t hlp_pairs[];
static uint8_t stack[16];
static uint8_t depth;

static uint8_t next(void)
{
    uint8_t chr;

    if (depth) {
        chr = stack[--depth];
    } else {
        chr = *src;
        if (!chr)
            return 0;
        ++src;
    }
    while (chr >= 0x80) {
        stack[depth++] = hlp_pairs[(uint8_t) ((chr - 0x80) << 1) + 1];
        chr = hlp_pairs[(uint8_t) ((chr - 0x80) << 1)];
    }
    return chr;
}
#else
static uint8_t next(void)
{
    uint8_t chr = *src;

    if (chr)
        ++src;
    return chr;
}
#endif

static void start(const char *text)
{
    src = (const uint8_t *) text;
    hlen = 0;
    bare = 0;
    fresh = 1;
#ifdef HLP_BPE
    depth = 0;
#endif
}

/* the next line as the screen shows it, into ui_buf from column 1; 0 at the end */
static uint8_t wrapped(void)
{
    uint8_t wid = (uint8_t) (SCR_COLS - 2);
    uint8_t chr, cut, rest;

    for (;;) {
        chr = next();
        if (bare && (chr == 0 || chr == '\n')) {
            bare = 0;                   /* the paragraph ended with the line before */
            hlen = 0;
            fresh = 1;
            if (chr)
                continue;
        }
        if (chr == 0 && !hlen)
            return 0;
        if (chr == 0 || chr == '\n') {
            cut = rest = hlen;
            fresh = 1;
            break;
        }
        if (fresh) {
            hang = chr == ' ' ? 3 : 0;
            fresh = 0;
        }
        bare = 0;
        held[hlen++] = (char) chr;
        if (hlen <= wid)
            continue;
        /* one too many: the line ends at its last space */
        for (cut = wid; cut > hang && held[cut] != ' '; --cut)
            ;
        rest = cut;
        if (held[cut] == ' ')
            ++rest;
        else
            cut = rest = wid;           /* no space to break at */
        break;
    }
    memcpy(ui_buf + 1, held, cut);
    ui_buf[cut + 1] = 0;
    if (rest < hlen) {                  /* what is left starts the next line */
        hlen = (uint8_t) (hlen - rest);
        memmove(held + hang, held + rest, hlen);
        memset(held, ' ', hang);
        hlen = (uint8_t) (hlen + hang);
    } else {
        hlen = 0;
        if (!fresh) {                   /* it ended just at a space: the paragraph goes on */
            memset(held, ' ', hang);
            hlen = hang;
            bare = 1;
        }
    }
    return 1;
}

void hlp_show(void)
{
    const char *text = hlp_text(hlp_topic);
    uint16_t top = 0;
    uint16_t skip;
    uint8_t line, key, more;

    for (;;) {
        scr_text(0, 0, STY_BOXT, " Help", SCR_COLS);
        start(text);
        more = 1;
        for (skip = top; skip && more; --skip)
            more = wrapped();
        for (line = 0; line < HLP_ROWS; ++line) {
            ui_buf[1] = 0;
            if (more)
                more = wrapped();
            ui_buf[0] = ' ';
            scr_text(0, (uint8_t) (1 + line), STY_BOX, ui_buf, SCR_COLS);
        }
        if (more)
            more = wrapped();           /* is there another page? */
        scr_text(0, (uint8_t) (SCR_ROWS - 1), STY_BAR,
                 more ? " Space: more   Esc: back" : " Esc: back", SCR_COLS);
        key = ui_key();
        if (key == KEY_ESC || key == 'Q')
            return;
        if (key == KEY_UP || key == KEY_PGUP)
            top = top > HLP_ROWS - 1 ? top - (HLP_ROWS - 1) : 0;
        else if (more)
            top += HLP_ROWS - 1;
    }
}

#else

/* the start of line num of a text, or 0 past its end */
static const char *seek(const char *text, uint16_t num)
{
    while (num && *text) {
        if (*text == '\n')
            --num;
        ++text;
    }
    return *text ? text : 0;
}

void hlp_show(void)
{
    const char *text = hlp_text(hlp_topic);
    const char *ptr, *end;
    uint16_t top = 0;
    uint8_t line, len, key;

    for (;;) {
        scr_text(0, 0, STY_BOXT, " Help", SCR_COLS);
        ptr = seek(text, top);
        for (line = 0; line < HLP_ROWS; ++line) {
            len = 0;
            if (ptr) {
                for (end = ptr; *end && *end != '\n'; ++end)
                    ;
                len = (uint8_t) (end - ptr);
                if (len > SCR_COLS - 2)
                    len = SCR_COLS - 2;
                memcpy(ui_buf + 1, ptr, len);
                ptr = *end ? end + 1 : 0;
            }
            ui_buf[0] = ' ';
            ui_buf[len + 1] = 0;
            scr_text(0, (uint8_t) (1 + line), STY_BOX, ui_buf, SCR_COLS);
        }
        scr_text(0, SCR_ROWS - 1, STY_BAR,
                 ptr ? " Space: more   Esc: back" : " Esc: back", SCR_COLS);
        key = ui_key();
        if (key == KEY_ESC || key == 'Q')
            return;
        if (key == KEY_UP || key == KEY_PGUP)
            top = top > HLP_ROWS - 1 ? top - (HLP_ROWS - 1) : 0;
        else if (ptr)
            top += HLP_ROWS - 1;
    }
}

#endif
