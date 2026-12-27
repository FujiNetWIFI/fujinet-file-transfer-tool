/*
 * FujiNet File Transfer: what the screen modules share.
 */
#ifndef UI_H
#define UI_H

#include "ft.h"

#ifndef BAR_ROWS
#define BAR_ROWS 1              /* rows the key bar takes */
#endif
#ifndef LAY_SMALL
#define LAY_SMALL 5             /* list rows of the pane not in use (stacked) */
#endif

/* a label, and what more there is room for on 32 columns */
#if SCR_MAXC < 32
#define MORE(label, more) label
#else
#define MORE(label, more) label more
#endif

#define INFO_ROW (SCR_ROWS - BAR_ROWS - 1)

extern char ui_buf[SCR_MAXC + 2];       /* a row being put together */

/* ui.c */
void    ui_main(void);
void    ui_all(void);
void    ui_pane(uint8_t pan);
void    ui_info(void);
void    ui_note(uint8_t sty, const char *text);
uint8_t ui_fail(uint8_t err, const char *what);
const char *ui_error(uint8_t err);
void    ui_load(uint8_t pan);
uint8_t ui_key(void);                   /* a key for moving about, as a capital */
uint8_t ui_fit(char *out, const char *text, uint8_t wid);
void    ui_clip(char *out, const char *text, uint8_t wid);
void    ui_clip_left(char *out, const char *text, uint8_t wid);

/* dlg.c */
extern uint8_t dlg_wid;                 /* columns inside the dialog */
void    dlg_open(const char *title, uint8_t rows);
void    dlg_text(uint8_t line, const char *text);
void    dlg_bar(uint8_t line, uint32_t done, uint32_t all);
uint8_t dlg_key(const char *keys);
uint8_t dlg_ask(const char *title, const char *one, const char *two, const char *keys);
uint8_t dlg_input(const char *title, const char *label, char *buf, uint8_t max);
uint8_t dlg_yes(const char *title, const char *text);
uint16_t dlg_pick(const char *title, uint8_t lst, const char *keys, uint8_t *key);

extern char ui_work[FT_PATH_LEN + 2];   /* a path or mask being typed */

/* ops.c */
void    ops_copy(uint8_t move);
void    ops_delete(void);

/* ext/cmd.c */
void    cmd_go(void);
void    cmd_filter(void);
void    cmd_tag(uint8_t how);
void    cmd_drives(void);
void    cmd_rename(void);
void    cmd_mkdir(void);
uint8_t cmd_login(void);
uint8_t cmd_dest(uint8_t move);
uint8_t cmd_sure(void);
void    cmd_mode(void);

/* bmk.c */
void    bmk_pick(void);
uint8_t bmk_choose(char *path);
uint8_t bmk_slot(uint8_t idx, char *out);       /* a CONFIG host slot as an entry */

/* help.c */
#define HLP_MAIN   0
#define HLP_COPY   1
#define HLP_PATH   2
#define HLP_MARKS  3
#define HLP_TAGS   4
#define HLP_TERM   5
#define HLP_NAME   6
#define HLP_COUNT  7

extern uint8_t hlp_topic;               /* what Help would explain now */
void    hlp_show(void);
const char *hlp_text(uint8_t topic);    /* lines split by \n, wrapped to fit */

/* term.c */
#ifndef TRM_KEYS
#define TRM_KEYS "Back: panes  End: bye"
#endif
extern uint8_t trm_up;                  /* the terminal's line is open */
void    trm_run(void);

#endif
