/*
 * The host screen: a grid of characters and styles in memory, dumped as
 * text for tests to read; keys come from a script.
 *
 * A script is plain characters and {NAMES}: {UP} {DOWN} {LEFT} {RIGHT}
 * {PGUP} {PGDN} {HOME} {END} {ENTER} {ESC} {TAB} {BKSP} {DEL} {HELP}
 * {CLEAR} {BACK} {INS}, and {SHOT:name}, which is not a key: it saves the
 * screen as name.txt. When the script runs out the program is stopped.
 */
#include <stdio.h>
#include <stdlib.h>
#include <setjmp.h>
#include "ft.h"
#include "hostscr.h"

static uint8_t chars[SCR_ROWS][SCR_MAXC];
static uint8_t styles[SCR_ROWS][SCR_MAXC];

#ifdef HOST_COLS
uint8_t scr_cols = HOST_COLS;
uint8_t lay_side = HOST_COLS == 80;
#endif
static int caret_col = -1, caret_row = -1;
static const char *script = "";
const char *scr_outdir = ".";
jmp_buf scr_done_jmp;
long scr_writes;

static const char *const glyphs[GLY_COUNT] = {
    "\u2500", "\u2502", "\u250c", "\u2510", "\u2514", "\u2518", "\u2713",
    "\u2026", "\u2588", "\u2591", "\u25b2", "\u25bc", "\u251c", "\u2524", "\u25b8",
    "\u2502"
};

static const char style_code[STY_COUNT + 1] = ".dtCXTuibkBHe!f";

void scr_script(const char *text)
{
    script = text;
}

void scr_init(void)
{
    memset(chars, ' ', sizeof(chars));
    memset(styles, 0, sizeof(styles));
    caret_col = caret_row = -1;
}

void scr_done(void)
{
}

void scr_text(uint8_t col, uint8_t row, uint8_t sty, const char *text, uint8_t wid)
{
    uint8_t pos;

    if (row >= SCR_ROWS || col + wid > SCR_COLS || sty >= STY_COUNT) {
        fprintf(stderr, "scr_text out of bounds: col %d row %d wid %d sty %d\n", col, row, wid, sty);
        abort();
    }
    ++scr_writes;
    for (pos = 0; pos < wid; ++pos) {
        uint8_t chr = ' ';

        if (*text)
            chr = (uint8_t) *text++;
        chars[row][col + pos] = chr;
        styles[row][col + pos] = sty;
    }
}

void scr_fill(uint8_t col, uint8_t row, uint8_t sty, uint8_t chr, uint8_t wid)
{
    if (row >= SCR_ROWS || col + wid > SCR_COLS || sty >= STY_COUNT) {
        fprintf(stderr, "scr_fill out of bounds: col %d row %d wid %d\n", col, row, wid);
        abort();
    }
    ++scr_writes;
    memset(&chars[row][col], chr, wid);
    memset(&styles[row][col], sty, wid);
}

void scr_show(void)
{
}

void scr_caret(uint8_t col, uint8_t row, uint8_t show)
{
    caret_col = show ? col : -1;
    caret_row = show ? row : -1;
}

void scr_scroll(uint8_t top, uint8_t rows)
{
    memmove(chars[top], chars[top + 1], (size_t) (rows - 1) * SCR_COLS);
    memmove(styles[top], styles[top + 1], (size_t) (rows - 1) * SCR_COLS);
    memset(chars[top + rows - 1], ' ', SCR_COLS);
    memset(styles[top + rows - 1], 0, SCR_COLS);
}

/* the screen as text; with_styles adds a second grid of style letters */
void scr_dump(const char *name, int with_styles)
{
    char path[1024];
    FILE *file;
    int row, col;

    snprintf(path, sizeof(path), "%s/%s.txt", scr_outdir, name);
    file = fopen(path, "w");
    if (!file)
        return;
    for (row = 0; row < SCR_ROWS; ++row) {
        for (col = 0; col < SCR_COLS; ++col) {
            uint8_t chr = chars[row][col];

            if (row == caret_row && col == caret_col && chr == ' ')
                fputs("_", file);
            else if (chr >= 0x80 && chr < 0x80 + GLY_COUNT)
                fputs(glyphs[chr - 0x80], file);
            else
                fputc(chr >= ' ' && chr < 0x7F ? chr : '?', file);
        }
        if (with_styles) {
            fputs("  |", file);
            for (col = 0; col < SCR_COLS; ++col)
                fputc(style_code[styles[row][col]], file);
        }
        fputc('\n', file);
    }
    fclose(file);
}

/* does any row of the screen hold this text */
int scr_has(const char *text)
{
    char line[SCR_MAXC + 1];
    int row, col;

    for (row = 0; row < SCR_ROWS; ++row) {
        for (col = 0; col < SCR_COLS; ++col)
            line[col] = chars[row][col] >= ' ' && chars[row][col] < 0x7F ?
                        (char) chars[row][col] : '?';
        line[SCR_COLS] = 0;
        if (strstr(line, text))
            return 1;
    }
    return 0;
}

static const struct {
    const char *name;
    uint8_t key;
} named[] = {
    { "UP", KEY_UP }, { "DOWN", KEY_DOWN }, { "LEFT", KEY_LEFT }, { "RIGHT", KEY_RIGHT },
    { "PGUP", KEY_PGUP }, { "PGDN", KEY_PGDN }, { "HOME", KEY_HOME }, { "END", KEY_END },
    { "ENTER", KEY_ENTER }, { "ESC", KEY_ESC }, { "TAB", KEY_TAB }, { "BKSP", KEY_BKSP },
    { "DEL", KEY_DEL }, { "HELP", KEY_HELP }, { "CLEAR", KEY_CLEAR }, { "BACK", KEY_BACK },
    { "INS", KEY_INS }
};

static uint8_t next_key(int wait)
{
    char name[64];
    const char *end;
    size_t idx, len;

    for (;;) {
        if (!*script) {
            if (wait)
                longjmp(scr_done_jmp, 1);
            return 0;
        }
        if (*script != '{')
            return (uint8_t) *script++;
        end = strchr(script, '}');
        len = (size_t) (end - script - 1);
        memcpy(name, script + 1, len);
        name[len] = 0;
        script = end + 1;
        if (!strncmp(name, "SHOT:", 5)) {
            scr_dump(name + 5, 1);
            continue;
        }
        if (!strcmp(name, "NONE"))
            return 0;                   /* a poll that finds no key */
        for (idx = 0; idx < sizeof(named) / sizeof(named[0]); ++idx)
            if (!strcmp(name, named[idx].name))
                return named[idx].key;
        fprintf(stderr, "script: unknown key {%s}\n", name);
        abort();
    }
}

uint8_t kbd_get(void)
{
    uint8_t key;

    while (!(key = next_key(1)))
        ;
    return key;
}

/*
 * A poll sees a key only when the script marks it with {POLL} first; a
 * {SHOT:name} waiting there is taken. A loop that polls forever with no
 * {POLL} in sight is stopped as the end of the script.
 */
uint8_t kbd_poll(void)
{
    static long idle;
    const char *end;
    char name[64];

    while (!strncmp(script, "{SHOT:", 6)) {
        end = strchr(script, '}');
        memcpy(name, script + 6, (size_t) (end - script - 6));
        name[end - script - 6] = 0;
        scr_dump(name, 1);
        script = end + 1;
    }
    if (!strncmp(script, "{POLL}", 6)) {
        script += 6;
        idle = 0;
        return next_key(0);
    }
    if (++idle > 200000)
        longjmp(scr_done_jmp, 1);
    return 0;
}
