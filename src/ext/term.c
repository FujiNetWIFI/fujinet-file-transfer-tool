/*
 * The terminal: a glass teletype on an N: unit of its own. T opens it; the
 * Back key returns to the panes and leaves the line up, so T again picks
 * up where it was. It knows CR, LF, backspace, tab and bell, nothing more.
 */
#include "ui.h"
#include <fujinet-network.h>

#ifndef TRM_UNIT
#define TRM_UNIT '3'
#endif
#define TRM_ROWS (SCR_ROWS - 1)

static char spec[4] = "N3:";
static char label[24];                  /* the host, for the status line */
static uint8_t tcol, trow;

/*
 * A platform whose FujiNet can signal "something is waiting" gives these;
 * without them the terminal asks the unit on every turn.
 */
#ifndef TRM_READY
#define TRM_ARM()
#define TRM_DISARM()
#define TRM_READY() 1
#endif

#define tbuf ft_iobuf
#define TBUF 64
#define KEYS_LEN ((uint8_t) (sizeof(TRM_KEYS) - 1))

/*
 * A machine whose screen is a terminal in its own right (the H89's H19)
 * gives TRM_RAW(chr): what comes in goes to it as it is, and it keeps its
 * own cursor; TRM_WIPE() clears it.
 */
#ifdef TRM_RAW
#define put(chr) TRM_RAW(chr)
#else
static void put(uint8_t chr)
{
    char one[2];

    if (chr == CH_CR) {
        tcol = 0;
        return;
    }
    if (chr == CH_LF || chr == CH_EOL) {
        if (chr == CH_EOL)
            tcol = 0;
        if (++trow == TRM_ROWS) {
            scr_scroll(0, TRM_ROWS);
            trow = TRM_ROWS - 1;
        }
        return;
    }
    if (chr == 8 || chr == 0x7F) {
        if (tcol)
            --tcol;
        return;
    }
    if (chr == CH_TAB) {
        tcol = (uint8_t) ((tcol | 7) + 1);
        if (tcol >= SCR_COLS)
            tcol = SCR_COLS - 1;
        return;
    }
    if (chr < ' ' || chr > 0x7E)
        return;
    if (tcol == SCR_COLS) {
        tcol = 0;
        put(CH_LF);
    }
    one[0] = (char) chr;
    one[1] = 0;
    scr_text(tcol++, trow, STY_TEXT, one, 1);
}
#endif

static void status(void)
{
    ui_buf[0] = ' ';
    ui_clip(ui_buf + 1, trm_up ? label : "Line closed", (uint8_t) (SCR_COLS - KEYS_LEN - 2));
    scr_text(0, SCR_ROWS - 1, STY_BAR, ui_buf, SCR_COLS);
    scr_text(SCR_COLS - KEYS_LEN, SCR_ROWS - 1, STY_KEY, TRM_KEYS, KEYS_LEN);
}

static void clear(void)
{
#ifdef TRM_RAW
    TRM_WIPE();
#else
    uint8_t line;

    for (line = 0; line < TRM_ROWS; ++line)
        scr_fill(0, line, STY_TEXT, ' ', SCR_COLS);
#endif
    tcol = trow = 0;
}

static void hang_up(void)
{
    if (trm_up)
        network_close(spec);
    trm_up = 0;
}

void trm_run(void)
{
    char *host = buf_two;
    char *url = buf_one;
    int16_t got;
    uint16_t avail;
    uint8_t key, pos, conn, code;
    uint8_t more = 1;                   /* the unit may have something */
    uint8_t turn = 0;
    char one;

    hlp_topic = HLP_TERM;
    spec[1] = TRM_UNIT;
    if (!NET_THERE()) {
        ui_fail(FT_E_NONET, "Terminal");
        return;
    }
    if (!trm_up) {
        host[0] = 0;
        if (!dlg_input("Terminal", MORE("Host or URL", " (Tab: bookmarks)"),
                       host, FT_PATH_LEN - 12) || !host[0])
            return;
        memcpy(url, spec, 3);
        url[3] = 0;
        if (!txt_remote(host))          /* a bare name means telnet */
            strcpy(url + 3, "TELNET://");
        strcat(url, host);
#ifdef NET_SHARE
        net_two();
#endif
        if (network_open(url, OPEN_MODE_RW, OPEN_TRANS_NONE) != FN_ERR_OK) {
            ft_oserr = 200;
            ft_errfar = 1;
            ui_fail(FT_E_IO, host);
            return;
        }
        txt_copy(label, host, sizeof(label) - 1);
        trm_up = 1;
    }
    clear();
    status();
    TRM_ARM();
    for (;;) {
        scr_caret(tcol < SCR_COLS ? tcol : SCR_COLS - 1, trow, 1);
        key = kbd_poll();
        if (key == KEY_BACK) {
            scr_caret(tcol, trow, 0);
            break;
        }
        if (key == KEY_HELP) {
            hlp_show();
            clear();
            status();
        } else if (key == KEY_END || key == KEY_GO || key == KEY_QUIT) {    /* hang up */
            hang_up();
            scr_caret(tcol, trow, 0);
            break;
        } else if (key && key < 0x80) {
            one = (char) key;
            network_write(spec, &one, 1);
        }
        /*
         * Ask the unit only when it has signalled, when the last asking
         * found something, and now and then in case a signal was missed.
         * Ask before reading: a read with nothing waiting would wait.
         */
        if (TRM_READY())
            more = 1;
        if (!more && ++turn)
            continue;
        avail = 0;
        conn = code = 0;
        if (network_status(spec, &avail, &conn, &code) != FN_ERR_OK) {
            more = 0;                   /* the asking failed: ask again later */
            continue;
        }
        more = avail != 0;
        if (avail) {
            got = network_read(spec, tbuf, avail > TBUF ? TBUF : avail);
            scr_caret(tcol < SCR_COLS ? tcol : SCR_COLS - 1, trow, 0);
            for (pos = 0; got > 0 && pos < (uint8_t) got; ++pos)
                put(tbuf[pos]);
        } else if (!conn) {             /* the far end has gone */
            hang_up();
            status();
            kbd_get();
            scr_caret(tcol, trow, 0);
            break;
        }
    }
    TRM_DISARM();
}
