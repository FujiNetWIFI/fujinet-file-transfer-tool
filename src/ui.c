/*
 * The main screen: two panes, the information line, the key bar, and the
 * loop that turns keys into commands.
 */
#include "ui.h"

#ifndef BAR_TEXT
#define BAR_TEXT "C Copy|M Move|D Delete|R Rename|N New dir|G Go|B Marks|" \
                 "L Drive|F Filter|S Scan|T Term|? Help|Q Quit"
#endif

#ifdef NET_NIO
#define NO_SWAP "List cut short: no FujiNet disk for more"
#else
#define NO_SWAP "List cut short: no SD card for more"
#endif

char ui_buf[SCR_MAXC + 2];
uint8_t hlp_topic;
uint8_t trm_up;

char ui_work[FT_PATH_LEN + 2];          /* a path or mask being typed */
static uint8_t lcol[2], lrow[2], lwid[2], lhgt[2], trow[2];

#if LAY_KIND != LAY_STACK
static void lay_side_by(void)
{
    uint8_t pan;

    for (pan = 0; pan < 2; ++pan) {
        lcol[pan] = (uint8_t) (pan * (SCR_COLS / 2) + 1);
        lwid[pan] = (uint8_t) (SCR_COLS / 2 - 2);
        trow[pan] = 1;
        lrow[pan] = 2;
        lhgt[pan] = (uint8_t) (SCR_ROWS - 4 - BAR_ROWS);
    }
}
#endif

#if LAY_KIND != LAY_SIDE
static void lay_stacked(void)
{
    uint8_t big = (uint8_t) (SCR_ROWS - 3 - BAR_ROWS - LAY_SMALL);

    lcol[0] = lcol[1] = 0;
    lwid[0] = lwid[1] = SCR_COLS;
    trow[0] = 0;
    lrow[0] = 1;
    lhgt[0] = act ? LAY_SMALL : big;
    trow[1] = (uint8_t) (1 + lhgt[0]);
    lrow[1] = (uint8_t) (trow[1] + 1);
    lhgt[1] = act ? big : LAY_SMALL;
}
#endif

#define lay_out() LAY_PICK(lay_side_by(), lay_stacked())

/*
 * Fit text into wid columns, no NUL; returns the columns used. A name too
 * long loses its middle, so the start and the extension both show.
 */
uint8_t ui_fit(char *out, const char *text, uint8_t wid)
{
    uint8_t len = (uint8_t) strlen(text);
    uint8_t tail;

    if (len <= wid) {
        memcpy(out, text, len);
        return len;
    }
    tail = wid >= 12 ? 4 : 0;
    memcpy(out, text, wid - 1 - tail);
    out[wid - 1 - tail] = (char) GLY_ELL;
    memcpy(out + wid - tail, text + len - tail, tail);
    return wid;
}

/* the same with a NUL, for scr_text */
void ui_clip(char *out, const char *text, uint8_t wid)
{
    out[ui_fit(out, text, wid)] = 0;
}

/* a path too long loses its start: the end is where you are */
void ui_clip_left(char *out, const char *text, uint8_t wid)
{
    uint8_t len = (uint8_t) strlen(text);

    if (len <= wid) {
        strcpy(out, text);
        return;
    }
    out[0] = (char) GLY_ELL;
    memcpy(out + 1, text + len - wid + 1, wid);     /* takes the NUL too */
}

/* "12" entries, or the tag mark, how many are tagged and their size */
static uint8_t tally(uint8_t pan, char *out)
{
    ft_pane *ptr = &panes[pan];
    uint16_t cnt = sto_count[pan];
    char size[5];
    uint8_t len, pos;

    if (ptr->tagged) {
        out[0] = (char) GLY_TAG;
        txt_num(out + 1, ptr->tagged);
        len = (uint8_t) strlen(out);
        out[len++] = ' ';
        txt_size(size, ptr->tagsize, REC_SIZE);
        for (pos = 0; pos < 5; ++pos)
            if (size[pos] != ' ')
                out[len++] = size[pos];
        out[len] = 0;
        return len;
    }
    if (cnt && (uint8_t) strlen(ptr->path) > vfs_root(ptr->rem, ptr->path))
        --cnt;                                  /* the parent entry */
    txt_num(out, cnt);
    if (ptr->state & PAN_CUT)
        strcat(out, "+");
    return (uint8_t) strlen(out);
}

#if LAY_KIND != LAY_STACK
/* side by side: a frame's top edge with the place in it, the tally below */
static void title_side(uint8_t pan, uint8_t sty, const char *tail, uint8_t tlen)
{
    uint8_t left = (uint8_t) (lcol[pan] - 1);
    uint8_t wide = (uint8_t) (lwid[pan] + 2);
    uint8_t bot = (uint8_t) (lrow[pan] + lhgt[pan]);
    uint8_t len;

    scr_fill(left, trow[pan], STY_FRAME, GLY_HLINE, wide);
    scr_fill(left, trow[pan], STY_FRAME, GLY_TL, 1);
    scr_fill((uint8_t) (left + wide - 1), trow[pan], STY_FRAME, GLY_TR, 1);
    ui_buf[0] = ' ';
    ui_clip_left(ui_buf + 1, ui_work, (uint8_t) (lwid[pan] - 4));
    len = (uint8_t) strlen(ui_buf);
    ui_buf[len] = ' ';
    ui_buf[len + 1] = 0;
    scr_text((uint8_t) (left + 2), trow[pan], sty, ui_buf, (uint8_t) (len + 1));

    scr_fill(left, bot, STY_FRAME, GLY_HLINE, wide);
    scr_fill(left, bot, STY_FRAME, GLY_BL, 1);
    scr_fill((uint8_t) (left + wide - 1), bot, STY_FRAME, GLY_BR, 1);
    ui_buf[0] = ' ';
    memcpy(ui_buf + 1, tail, tlen);
    ui_buf[tlen + 1] = ' ';
    ui_buf[tlen + 2] = 0;
    scr_text((uint8_t) (left + wide - tlen - 4), bot, STY_FRAME, ui_buf, (uint8_t) (tlen + 2));
}
#endif

#if LAY_KIND != LAY_SIDE
/* stacked: one bar across, the place at the left and the tally at the right */
static void title_stack(uint8_t pan, uint8_t sty, const char *tail, uint8_t tlen)
{
    uint8_t len;

    memset(ui_buf, ' ', SCR_COLS);
    ui_clip_left(ui_buf + 1, ui_work, (uint8_t) (SCR_COLS - tlen - 3));
    len = (uint8_t) strlen(ui_buf);
    ui_buf[len] = ' ';
    memcpy(ui_buf + SCR_COLS - 1 - tlen, tail, tlen);
    ui_buf[SCR_COLS] = 0;
    scr_text(0, trow[pan], sty, ui_buf, SCR_COLS);
}
#endif

static void title(uint8_t pan)
{
    ft_pane *ptr = &panes[pan];
    uint8_t sty = pan == act ? STY_TITLE : STY_TITOFF;
    char tail[16];
    uint8_t tlen = tally(pan, tail);

    strcpy(ui_work, ptr->path);
    strcat(ui_work, ptr->mask);
    LAY_PICK(title_side(pan, sty, tail, tlen), title_stack(pan, sty, tail, tlen));
}

/* one line of a pane's list: tag mark, name, size */
static void row(uint8_t pan, uint8_t line)
{
    ft_pane *ptr = &panes[pan];
    uint16_t idx = ptr->top + line;
    uint8_t wid = lwid[pan];
    uint8_t sty = STY_TEXT;

    if (line >= lhgt[pan])
        return;
    if (idx >= sto_count[pan] || sto_get(pan, idx) != FT_OK) {
        scr_fill(lcol[pan], (uint8_t) (lrow[pan] + line), STY_TEXT, ' ', wid);
        return;
    }
    memset(ui_buf, ' ', wid);
    ui_buf[wid] = 0;
    ui_fit(ui_buf + 1, rec.name, (uint8_t) (wid - 7));
    txt_size(ui_buf + wid - 5, rec.size, rec.flags);
    if (rec.flags & REC_TAG) {
        ui_buf[0] = (char) GLY_TAG;
        sty = STY_TAG;
    } else if (rec.flags & REC_DIR) {
        ui_buf[0] = (char) GLY_DIR;
        sty = STY_DIR;
    }
    if (pan == act && idx == ptr->cur)
        sty = (rec.flags & REC_TAG) ? STY_CURTAG : STY_CUR;
    scr_text(lcol[pan], (uint8_t) (lrow[pan] + line), sty, ui_buf, wid);
}

void ui_pane(uint8_t pan)
{
    uint8_t line;

    title(pan);
    for (line = 0; line < lhgt[pan]; ++line)
        row(pan, line);
}

/* the entry under the cursor in full: name, exact size, date */
void ui_info(void)
{
    ft_pane *ptr = &panes[act];
    char num[13];
    uint8_t room = (uint8_t) (SCR_COLS - 2);
    uint8_t len;

    memset(ui_buf, ' ', SCR_COLS);
    ui_buf[SCR_COLS] = 0;
    if (ptr->cur < sto_count[act] && sto_get(act, ptr->cur) == FT_OK &&
        !(rec.flags & REC_UP)) {
        if (rec.flags & REC_DATE) {
#if SCR_MAXC >= 40
            if (SCR_COLS >= 40) {
                txt_num(num, (uint16_t) ((rec.date >> 9) + 1980));
                num[4] = '-';
                num[5] = (char) ('0' + ((rec.date >> 5) & 15) / 10);
                num[6] = (char) ('0' + ((rec.date >> 5) & 15) % 10);
                num[7] = '-';
                num[8] = (char) ('0' + (rec.date & 31) / 10);
                num[9] = (char) ('0' + (rec.date & 31) % 10);
                room -= 11;
                memcpy(ui_buf + 1 + room + 1, num, 10);
            }
#endif
        }
        num[0] = 0;
        if (rec.flags & REC_DIR) {
            strcpy(num, "directory");
        } else if (rec.flags & REC_ABOUT) {
            txt_size(num + 7, rec.size, rec.flags);     /* five, blanks first */
            num[12] = 0;
            for (len = 7; num[len] == ' '; ++len)
                ;
            memmove(num + 6, num + len, (uint8_t) (13 - len));
            memcpy(num, "about ", 6);
        } else if (rec.flags & REC_SIZE) {
            txt_long(num, rec.size);
        }
        len = (uint8_t) strlen(num);
        memcpy(ui_buf + 1 + room - len, num, len);
        ui_fit(ui_buf + 1, rec.name, (uint8_t) (room - len - 1));
    } else if (ptr->state & PAN_CUT) {
        memcpy(ui_buf + 1, "List cut short", 14);
    }
    scr_text(0, INFO_ROW, STY_INFO, ui_buf, SCR_COLS);
}

void ui_note(uint8_t sty, const char *text)
{
    ui_buf[0] = ' ';
    ui_clip(ui_buf + 1, text, SCR_COLS - 2);
    scr_text(0, INFO_ROW, sty, ui_buf, SCR_COLS);
    scr_show();
}

/* called while a directory is read: show the count, look for Stop */
uint8_t ui_tick(uint16_t cnt)
{
    char num[20];

    strcpy(num, "Reading ");
    txt_num(num + 8, cnt);
    ui_note(STY_INFO, num);
    return kbd_poll() == KEY_ESC;
}

/*
 * Key names in one style, what they do in another. Items are split by
 * '|', a key from its label by the first space. With BAR_CELL every item
 * gets that many columns and the label follows its key at once (the
 * function-key bar of an 80-column screen); otherwise items are two
 * spaces apart and wrap over the bar's rows.
 */
static void bar(void)
{
    const char *text = BAR_TEXT;
    const char *end;
    uint8_t col = 0;
    uint8_t line = SCR_ROWS - BAR_ROWS;
    uint8_t len, klen;

    for (len = 0; len < BAR_ROWS; ++len)
        scr_fill(0, (uint8_t) (line + len), STY_BAR, ' ', SCR_COLS);
    while (*text) {
        for (end = text; *end && *end != '|'; ++end)
            ;
        len = (uint8_t) (end - text);
        for (klen = 0; text[klen] != ' '; ++klen)
            ;
        memcpy(ui_buf, text, len);
        ui_buf[len] = 0;
#ifdef BAR_CELL
        if (col + BAR_CELL > SCR_COLS)
            return;
        scr_text(col, line, STY_KEY, ui_buf, klen);
        scr_text((uint8_t) (col + klen), line, STY_BAR, ui_buf + klen + 1,
                 (uint8_t) (BAR_CELL - klen));
        col += BAR_CELL;
#else
        if (col + len > SCR_COLS) {
            col = 0;
            if (++line == SCR_ROWS)
                return;
        }
        scr_text(col, line, STY_KEY, ui_buf, klen);
        scr_text((uint8_t) (col + klen), line, STY_BAR, ui_buf + klen, (uint8_t) (len - klen));
        col = (uint8_t) (col + len + 2);
#endif
        text = *end ? end + 1 : end;
    }
}

void ui_all(void)
{
#if LAY_KIND != LAY_STACK
    uint8_t line, pan;
#endif

    lay_out();
#if LAY_KIND != LAY_STACK
    if (LAY_PICK(1, 0)) {
        scr_text(0, 0, STY_TITLE, " FujiNet File Transfer", SCR_COLS);
        for (pan = 0; pan < 2; ++pan)
            for (line = 0; line < lhgt[pan]; ++line) {
                scr_fill((uint8_t) (lcol[pan] - 1), (uint8_t) (lrow[pan] + line),
                         STY_FRAME, GLY_VLINE, 1);
                scr_fill((uint8_t) (lcol[pan] + lwid[pan]), (uint8_t) (lrow[pan] + line),
                         STY_FRAME, GLY_VRIGHT, 1);
            }
    }
#endif
    ui_pane(0);
    ui_pane(1);
    ui_info();
    bar();
    scr_show();
}

/* a failure the user has to see: what was tried, why not; waits for a key */
uint8_t ui_fail(uint8_t err, const char *what)
{
    return dlg_ask("Could not do that", what, ui_error(err), "\r");
}

/*
 * A key where the user moves about or picks a command: letters as
 * capitals, and the platform's stand-ins for arrows (NAV_KEYS) folded in.
 * Typing into a field does not come through here.
 */
uint8_t ui_key(void)
{
    uint8_t key = txt_upper(kbd_get());
#ifdef NAV_KEYS
    static const uint8_t nav[] = { NAV_KEYS, 0 };
    const uint8_t *ptr;

    for (ptr = nav; *ptr; ptr += 2)
        if (*ptr == key)
            return ptr[1];
#endif
    return key;
}

/* read a pane's directory; a refused login asks for one and tries again */
void ui_load(uint8_t pan)
{
    uint8_t err;

    ui_note(STY_INFO, "Reading");
    err = pan_load(pan);
#ifndef NET_NIO
    if (err == FT_E_IO && ft_errfar && (ft_oserr == 212 || ft_oserr == 167) && cmd_login())
        err = pan_load(pan);
#endif
    if (err != FT_OK)
        ui_fail(err, panes[pan].path);
    ui_all();
    if (panes[pan].state & PAN_CUT)
        ui_note(STY_ERR, swp_state == SWP_NONE ? NO_SWAP
                                               : "List cut short");
}

/* move the cursor to an entry, scrolling only when it leaves the window */
static void go_to(uint16_t idx)
{
    ft_pane *ptr = &panes[act];
    uint16_t old = ptr->cur;
    uint8_t hgt = lhgt[act];

    if (!sto_count[act])
        return;
    if (idx >= sto_count[act])
        idx = sto_count[act] - 1;
    if (idx == old)
        return;
    ptr->cur = idx;
    if (idx < ptr->top || idx >= ptr->top + hgt) {
        if (idx < ptr->top)
            ptr->top = idx;
        else
            ptr->top = (uint16_t) (idx - hgt + 1);
        ui_pane(act);
    } else {
        row(act, (uint8_t) (old - ptr->top));
        row(act, (uint8_t) (idx - ptr->top));
    }
    ui_info();
}

static void step(uint16_t cnt, uint8_t down)
{
    uint16_t cur = panes[act].cur;

    if (down)
        go_to(cur + cnt);
    else
        go_to(cur > cnt ? cur - cnt : 0);
}

static void enter(void)
{
    uint8_t err;

    if (panes[act].cur >= sto_count[act])
        return;
    ui_note(STY_INFO, "Reading");
    err = pan_enter(act);
    if (err == FT_E_UNSUP) {            /* a file: offer to copy it */
        ops_copy(0);
        return;
    }
    if (err != FT_OK)
        ui_fail(err, panes[act].path);
    ui_all();
}

static void leave(void)
{
    uint8_t err;

    ui_note(STY_INFO, "Reading");
    err = pan_leave(act);
    if (err != FT_OK && err != FT_E_UNSUP)
        ui_fail(err, panes[act].path);
    ui_all();
}

void ui_main(void)
{
    uint8_t key;

    lay_out();
    ui_all();
    for (;;) {
        hlp_topic = HLP_MAIN;
        key = ui_key();
        switch (key) {
        case KEY_UP:    step(1, 0); break;
        case KEY_DOWN:  step(1, 1); break;
        case KEY_PGUP:  step(lhgt[act], 0); break;
        case KEY_PGDN:  step(lhgt[act], 1); break;
        case KEY_HOME:  go_to(0); break;
        case KEY_END:   go_to(0xFFFE); break;
        case KEY_TAB:
            act ^= 1;
            ui_all();
            break;
        case KEY_ENTER:
            enter();
            break;
        case KEY_BKSP:
        case KEY_LEFT:
        case 'U':
            leave();
            break;
        case KEY_RIGHT:
            if (panes[act].cur < sto_count[act] && sto_get(act, panes[act].cur) == FT_OK &&
                (rec.flags & REC_DIR))
                enter();
            break;
        case ' ':
        case KEY_INS:
            pan_tag(act, panes[act].cur, TAG_FLIP);
            row(act, (uint8_t) (panes[act].cur - panes[act].top));
            title(act);
            step(1, 1);
            break;
        case 'W':
        case '+':
            cmd_tag(TAG_ON);
            break;
        case 'X':
        case '-':
            cmd_tag(TAG_OFF);
            break;
        case 'I':
        case '*':
            pan_tag_mask(act, "*", TAG_FLIP);
            ui_pane(act);
            break;
        case 'C':
        case KEY_GO:
            ops_copy(0);
            break;
        case 'M': ops_copy(1); break;
        case 'D':
        case KEY_DEL:
            ops_delete();
            break;
        case 'R': cmd_rename(); break;
        case 'N': cmd_mkdir(); break;
        case 'G': cmd_go(); break;
        case 'F': cmd_filter(); break;
        case 'L': cmd_drives(); break;
        case 'S': ui_load(act); break;
        case 'E': cmd_mode(); break;
        case 'B': bmk_pick(); break;
        case 'T':
        case KEY_BACK:
            trm_run();
            ui_all();
            break;
        case '?':
        case KEY_HELP:
            hlp_show();
            ui_all();
            break;
        case 'Q':
        case KEY_QUIT:
        case KEY_ESC:
            if (dlg_yes("Quit", "Leave File Transfer?"))
                return;
            ui_all();
            break;
        }
    }
}
