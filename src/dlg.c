/*
 * Dialogs: a question, a line of input, a pick list, a progress bar.
 *
 * Side-by-side screens get a framed box in the middle; stacked ones a band
 * as wide as the screen. Each dialog that waits for keys can draw itself
 * again, so Help can cover it and come back.
 */
#include "ui.h"
#include "dlg.h"

uint8_t dlg_wid;                        /* columns inside: set by dlg_open */

uint8_t dlg_row;                    /* first row inside */

void dlg_open(const char *title, uint8_t rows)
{
    uint8_t top = (uint8_t) ((SCR_ROWS - rows - 2) / 2);
    uint8_t line;

#ifdef SCR_SPOILT
    if (SCR_SPOILT())
        ui_all();
#endif
    dlg_wid = (uint8_t) (DLG_WIDE - 2 * DLG_PAD);
    ui_buf[0] = ' ';
    ui_clip(ui_buf + 1, title, (uint8_t) (DLG_WIDE - 2));
    scr_text(DLG_COL, top, STY_BOXT, ui_buf, DLG_WIDE);
    for (line = 1; line <= rows; ++line) {
        scr_fill(DLG_COL, (uint8_t) (top + line), STY_BOX, ' ', DLG_WIDE);
#if LAY_KIND != LAY_STACK
        if (LAY_PICK(1, 0)) {
            scr_fill(DLG_COL, (uint8_t) (top + line), STY_BOX, GLY_VLINE, 1);
            scr_fill((uint8_t) (DLG_COL + DLG_WIDE - 1), (uint8_t) (top + line),
                     STY_BOX, GLY_VRIGHT, 1);
        }
#endif
    }
    line = (uint8_t) (top + rows + 1);
    scr_fill(DLG_COL, line, STY_BOX, GLY_HLINE, DLG_WIDE);
#if LAY_KIND != LAY_STACK
    if (LAY_PICK(1, 0)) {
        scr_fill(DLG_COL, line, STY_BOX, GLY_BL, 1);
        scr_fill((uint8_t) (DLG_COL + DLG_WIDE - 1), line, STY_BOX, GLY_BR, 1);
    }
#endif
#ifdef SCR_SHADOW
    for (line = 1; line <= rows + 1; ++line)
        scr_shade(DLG_COL + DLG_WIDE, (uint8_t) (top + line), 2);
    scr_shade(DLG_COL + 2, (uint8_t) (top + rows + 2), DLG_WIDE);
#endif
    dlg_row = (uint8_t) (top + 1);
    scr_show();
}

void dlg_text(uint8_t line, const char *text)
{
    ui_clip(ui_buf, text, dlg_wid);
    scr_text(DLG_LEFT, (uint8_t) (dlg_row + line), STY_BOX, ui_buf, dlg_wid);
}

/*
 * A progress bar and the bytes done. With no total there is no bar. Both
 * numbers are shifted down until the arithmetic fits 16 bits.
 */
void dlg_bar(uint8_t line, uint32_t done, uint32_t all)
{
    uint8_t wide = (uint8_t) (dlg_wid - 7);
    uint8_t fill = 0;
    uint32_t part = done;

    memset(ui_buf, ' ', dlg_wid);
    if (all) {
        while (all >= 512) {
            all >>= 1;
            part >>= 1;
        }
        if (part > all)
            part = all;
        fill = (uint8_t) (((uint16_t) part * wide) / (uint16_t) all);
        memset(ui_buf, (char) GLY_PART, wide);
        memset(ui_buf, (char) GLY_FULL, fill);
    }
    txt_size(ui_buf + dlg_wid - 5, done, REC_SIZE);
    ui_buf[dlg_wid] = 0;
    scr_text(DLG_LEFT, (uint8_t) (dlg_row + line), STY_BOX, ui_buf, dlg_wid);
}

/*
 * Wait for one of keys (capitals). Enter answers with the first of them,
 * Esc with 0. Help is passed back as KEY_HELP for the caller to redraw.
 */
uint8_t dlg_key(const char *keys)
{
    uint8_t key;
    const char *ptr;

    for (;;) {
        key = ui_key();
        if (key == KEY_ESC)
            return 0;
        if (key == KEY_HELP)
            return key;
        if (key == KEY_ENTER)
            return (uint8_t) keys[0];
        for (ptr = keys; *ptr; ++ptr)
            if ((uint8_t) *ptr == key)
                return key;
    }
}

/* two lines and a choice of keys; the first key is what Enter means */
uint8_t dlg_ask(const char *title, const char *one, const char *two, const char *keys)
{
    uint8_t key;

    for (;;) {
        dlg_open(title, 2);
        dlg_text(0, one);
        dlg_text(1, two);
        key = dlg_key(keys);
        if (key != KEY_HELP)
            return key;
        hlp_show();
        ui_all();
    }
}

uint8_t dlg_yes(const char *title, const char *text)
{
    return dlg_ask(title, text, "Y Yes   N No", "YN") == 'Y';
}

/*
 * One line of typing. The field scrolls sideways when the text is longer
 * than it is wide. Tab picks a bookmark and puts its path in the field.
 * Returns 1 on Enter, 0 on Esc; buf is changed either way.
 */
uint8_t dlg_input(const char *title, const char *label, char *buf, uint8_t max)
{
    uint8_t len = (uint8_t) strlen(buf);
    uint8_t pos = len;                  /* caret */
    uint8_t left = 0;                   /* first character shown */
    uint8_t wide;
    uint8_t row, key, fresh = 1;

    for (;;) {
        if (fresh) {
            dlg_open(title, 2);
            dlg_text(0, label);
            fresh = 0;
        }
        wide = dlg_wid;                 /* known once a dialog is open */
        row = (uint8_t) (dlg_row + 1);
        if (pos < left)
            left = pos;
        if (pos >= left + wide)
            left = (uint8_t) (pos - wide + 1);
        key = (uint8_t) (len - left);
        if (key > wide)
            key = wide;
        memcpy(ui_buf, buf + left, key);
        ui_buf[key] = 0;
        scr_text(DLG_LEFT, row, STY_EDIT, ui_buf, wide);
        scr_caret((uint8_t) (DLG_LEFT + pos - left), row, 1);
        key = kbd_get();
        scr_caret((uint8_t) (DLG_LEFT + pos - left), row, 0);
        switch (key) {
        case KEY_ENTER:
            return 1;
        case KEY_ESC:
            return 0;
        case KEY_LEFT:
            if (pos)
                --pos;
            break;
        case KEY_RIGHT:
            if (pos < len)
                ++pos;
            break;
        case KEY_HOME:
            pos = 0;
            break;
        case KEY_END:
            pos = len;
            break;
        case KEY_CLEAR:
            buf[0] = 0;
            len = pos = 0;
            break;
        case KEY_BKSP:
            if (!pos)
                break;
            --pos;
            /* fall through */
        case KEY_DEL:
            if (pos < len) {
                memmove(buf + pos, buf + pos + 1, (uint8_t) (len - pos));
                --len;
            }
            break;
        case KEY_HELP:
            hlp_show();
            ui_all();
            fresh = 1;
            break;
        case KEY_TAB:
            if (max >= 64 && bmk_choose(buf)) {
                len = pos = (uint8_t) strlen(buf);
                left = 0;
            }
            ui_all();
            fresh = 1;
            break;
        default:
            if (key >= ' ' && key < 0x7F && len < max) {
                memmove(buf + pos + 1, buf + pos, (uint8_t) (len - pos + 1));
                buf[pos++] = (char) key;
                ++len;
            }
            break;
        }
    }
}

#ifndef NO_PICK
#include "ext/pick.inc"
#endif
