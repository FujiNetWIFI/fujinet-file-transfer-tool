/*
 * FujiNet File Transfer: shared declarations.
 *
 * The core is plain C for cc65, z88dk, Open Watcom and gcc. Each platform
 * supplies plat.h (screen size, layout, limits), a screen and keyboard
 * layer (scr_*, kbd_*) and a local file-system driver (loc_*).
 */
#ifndef FT_H
#define FT_H

#include <stdint.h>
#include <string.h>

/* screen layouts a platform picks from in plat.h */
#define LAY_SIDE  0             /* panes side by side: 80 columns */
#define LAY_STACK 1             /* panes stacked, the active one taller */
#define LAY_BOTH  2             /* either: lay_side says which, set at the start */

#include "plat.h"

/*
 * LAY_PICK(side, stack): the one that fits the layout. Where the layout is
 * fixed the other is not even compiled; with LAY_BOTH (a machine with 40
 * or 80 columns, SCR_COLS then a variable) it is picked as the program runs.
 */
#if LAY_KIND == LAY_BOTH
extern uint8_t lay_side;
#define LAY_PICK(side, stack) (lay_side ? (side) : (stack))
#elif LAY_KIND == LAY_SIDE
#define LAY_PICK(side, stack) (side)
#else
#define LAY_PICK(side, stack) (stack)
#endif
#ifndef SCR_MAXC
#define SCR_MAXC SCR_COLS       /* the most columns: a row buffer's size */
#endif

/*
 * NET_NIO: the FujiNet runs fujinet-nio, and src/nio stands in for net.c,
 * swap.c and ext/slots.c. NET_HOME is the FujiNet's own disk, where the
 * remote pane starts and FT keeps its files.
 */
#ifdef NET_NIO
#define NET_HOME "persist:///"
#else
#define NET_HOME "SD:///"
#endif

/* a platform that can find itself without a FujiNet says so through this */
#ifndef NET_THERE
#define NET_THERE() 1
#endif

/* ---- limits a platform may override in plat.h ---- */

#ifndef FT_NAME_LEN
#define FT_NAME_LEN 95          /* longest file name kept */
#endif
#ifndef FT_PATH_LEN
#define FT_PATH_LEN 191         /* longest directory path or URL */
#endif
#ifndef FT_MASK_LEN
#define FT_MASK_LEN 31          /* longest wildcard list */
#endif
#ifndef STO_PAGE
#define STO_PAGE 512            /* bytes in a store page */
#endif
#ifndef STO_FRAMES
#define STO_FRAMES 6            /* pages held in memory */
#endif
#ifndef STO_MAXPG
#define STO_MAXPG 200           /* pages in all, memory and swap */
#endif
#ifndef XFER_BUF
#define XFER_BUF 1024           /* copy buffer */
#endif
#ifndef NET_UNITS
#define NET_UNITS 8             /* N: units the bus offers */
#endif

/*
 * Bytes on the wire and in files, by number: a compiler may give '\n' and
 * '\t' the machine's own codes (cc65 does on the Atari).
 */
#define CH_TAB 0x09
#define CH_LF  0x0A
#define CH_CR  0x0D
#define CH_EOL 0x9B             /* the Atari's end of line */

/* ---- results ---- */

#define FT_OK        0
#define FT_EOF       1          /* no more entries or bytes */
#define FT_E_IO      2          /* device said no: code in ft_oserr */
#define FT_E_FULL    3          /* the listing store is full */
#define FT_E_GONE    4          /* no such file or directory */
#define FT_E_EXISTS  5
#define FT_E_STOP    6          /* stopped at the keyboard */
#define FT_E_UNSUP   7          /* this file system cannot do that */
#define FT_E_NAME    8          /* not a usable name */
#define FT_E_SPACE   9          /* no room on the destination */
#define FT_E_SAME   10          /* source and destination are one file */
#define FT_E_NONET  11          /* no FujiNet to talk to */

/* scratch shared by the modules: a job's two paths, a typed place */
#ifndef BUF_LEN
#define BUF_LEN 256
#endif
extern char buf_one[BUF_LEN];
extern char buf_two[BUF_LEN];
extern uint8_t ft_iobuf[XFER_BUF];      /* the copy buffer, lent out between jobs */

extern uint8_t ft_oserr;        /* the device's own code for FT_E_IO */
extern uint8_t ft_errfar;       /* 1 = that code came from the N: device */

/* ---- one directory entry ---- */

#define REC_DIR   0x01          /* a directory */
#define REC_TAG   0x02          /* tagged */
#define REC_SIZE  0x04          /* size is known */
#define REC_ABOUT 0x08          /* size is rounded */
#define REC_LOCK  0x10          /* locked or read-only */
#define REC_UP    0x20          /* the parent directory */
#define REC_DATE  0x40          /* date and time are present */

typedef struct {
    uint8_t  flags;
    uint8_t  len;               /* length of name */
    uint32_t size;
    uint16_t date;              /* (year - 1980) << 9 | month << 5 | day */
    uint16_t time;              /* hour << 11 | minute << 5 | second / 2 */
    char     name[FT_NAME_LEN + 1];
} ft_record;

extern ft_record rec;           /* the working record */

/* ---- store: lists of records in pages, in memory or in swap ---- */

#define LST_A     0             /* pane A */
#define LST_B     1             /* pane B */
#define LST_QUE   2             /* directories waiting in a tree copy */
#define LST_TMP   3             /* pickers and one level of a tree */
#define LST_COUNT 4

extern uint16_t sto_count[LST_COUNT];

void    sto_init(void);
void    sto_clear(uint8_t lst);
uint8_t sto_add(uint8_t lst);                   /* append rec */
uint8_t sto_get(uint8_t lst, uint16_t idx);     /* fetch into rec */
uint8_t sto_set(uint8_t lst, uint16_t idx);     /* store rec's flags and size */

#ifdef NET_SHARE
void    net_two(void);                          /* the second N: unit is wanted (swap.c) */
extern uint8_t trm_up;                          /* the terminal has a line (ui.c) */
#endif

/* swap: the store's pages on the FujiNet's SD card (swap.c) */
#define SWP_NEW   0             /* not asked for yet */
#define SWP_OPEN  1
#define SWP_NONE  2             /* no SD card, or it failed */

extern uint8_t swp_state;
uint8_t swp_need(void);         /* open it on first use; 1 = usable */
void    swp_close(void);
uint8_t swp_read(uint8_t slot, uint8_t *buf);
uint8_t swp_write(uint8_t slot, const uint8_t *buf);

/* ---- wildcards and text helpers ---- */

uint8_t wld_match(const char *mask, const char *name);
uint8_t wld_has(const char *text);              /* text holds * or ? */

uint8_t txt_upper(uint8_t chr);
void    txt_size(char *out, uint32_t size, uint8_t flags);  /* 5 columns */
void    txt_num(char *out, uint16_t num);       /* decimal, with NUL */
void    txt_long(char *out, uint32_t num);      /* decimal, with NUL */
uint8_t txt_remote(const char *text);           /* looks like a URL */
void    txt_copy(char *out, const char *text, uint8_t max);
void    txt_fit83(char *name, uint8_t loose);   /* to 8.3 capitals, in place */

/* ---- file systems: loc_* is the platform's, net_* is the N: device ---- */

#define FM_READ   0
#define FM_WRITE  1

#define FS_DIRS   0x01          /* has directories */
#define FS_MKDIR  0x02          /* can make and remove them */
#define FS_RENAME 0x04
#define FS_CASE   0x08          /* names keep their case */

#define XLT_NONE  0             /* copy bytes as they are */
#define XLT_LF    1             /* text, the far end uses LF */
#define XLT_CRLF  2             /* text, the far end uses CR LF */

uint8_t  loc_list_open(const char *path);
uint8_t  loc_list_next(void);
void     loc_list_close(void);
uint8_t  loc_open(uint8_t hnd, const char *file, uint8_t mode);
int16_t  loc_read(uint8_t hnd, uint8_t *buf, uint16_t len);
uint8_t  loc_write(uint8_t hnd, const uint8_t *buf, uint16_t len);
uint8_t  loc_close(uint8_t hnd);
uint8_t  loc_delete(const char *file);
uint8_t  loc_rename(const char *file, const char *name);
uint8_t  loc_mkdir(const char *dir);
uint8_t  loc_rmdir(const char *dir);
uint8_t  loc_caps(const char *path);
uint8_t  loc_root(const char *path);            /* length of the part that stays */
char     loc_sep(const char *path);             /* directory separator */
void     loc_fit(char *name);                   /* make a name legal here */
uint8_t  loc_fix(char *path);                   /* tidy a typed path */
uint8_t  loc_home(char *path);                  /* where a local pane starts */
uint8_t  loc_drive(uint8_t idx, char *path);    /* the idx-th drive, or FT_EOF */
const char *loc_error(void);                    /* text for ft_oserr, or 0 */

extern uint8_t net_xlat;                        /* XLT_* for the next open */
#define NET_LOST 138                            /* ft_oserr: an answer never came back */

uint8_t  net_list_open(const char *url);
uint8_t  net_list_next(void);
void     net_list_close(void);
uint8_t  net_sizes(uint8_t lst);                /* second pass: sizes */
uint8_t  net_open(uint8_t hnd, const char *url, uint8_t mode);
int16_t  net_read(uint8_t hnd, uint8_t *buf, uint16_t len);
uint8_t  net_write(uint8_t hnd, const uint8_t *buf, uint16_t len);
uint8_t  net_close(uint8_t hnd);
uint8_t  net_delete(const char *url);
uint8_t  net_rename(const char *url, const char *name);
uint8_t  net_mkdir(const char *url);
uint8_t  net_rmdir(const char *url);
uint8_t  net_root(const char *url);
void     net_login(const char *user, const char *pass);
#ifdef NET_NIO
uint8_t  nio_there(void);                       /* fujinet-nio answers (MS-DOS) */
void     net_done(void);                        /* the program ends */
#endif
const char *net_error(void);

/* one front for both: rem picks net_* */
uint8_t  vfs_list_open(uint8_t rem, const char *path);
uint8_t  vfs_list_next(uint8_t rem);
void     vfs_list_close(uint8_t rem);
uint8_t  vfs_open(uint8_t rem, uint8_t hnd, const char *file, uint8_t mode);
int16_t  vfs_read(uint8_t rem, uint8_t hnd, uint8_t *buf, uint16_t len);
uint8_t  vfs_write(uint8_t rem, uint8_t hnd, const uint8_t *buf, uint16_t len);
uint8_t  vfs_close(uint8_t rem, uint8_t hnd);
uint8_t  vfs_delete(uint8_t rem, const char *file);
uint8_t  vfs_rename(uint8_t rem, const char *file, const char *name);
uint8_t  vfs_mkdir(uint8_t rem, const char *dir);
uint8_t  vfs_rmdir(uint8_t rem, const char *dir);
uint8_t  vfs_caps(uint8_t rem, const char *path);
uint8_t  vfs_root(uint8_t rem, const char *path);
char     vfs_sep(uint8_t rem, const char *path);
uint8_t  vfs_up(uint8_t rem, char *path, char *child);
uint8_t  vfs_down(uint8_t rem, char *path, const char *name);

/* ---- panes ---- */

#define PAN_CUT   0x01          /* the listing was cut short */
#define PAN_BLIND 0x02          /* sizes were not all read */
#define PAN_FAIL  0x04          /* the last read failed */

typedef struct {
    uint8_t  rem;               /* 1 = a URL, 0 = a local path */
    uint8_t  state;
    uint16_t top;               /* first entry on screen */
    uint16_t cur;               /* entry under the cursor */
    uint16_t tagged;            /* entries tagged */
    uint32_t tagsize;           /* and their bytes */
    char     path[FT_PATH_LEN + 1];
    char     mask[FT_MASK_LEN + 1];
} ft_pane;

extern ft_pane panes[2];
extern uint8_t act;             /* the active pane */

#define TAG_OFF  0
#define TAG_ON   1
#define TAG_FLIP 2

uint8_t  pan_load(uint8_t pan);
uint8_t  pan_set(uint8_t pan, const char *text);    /* a typed path or URL */
uint8_t  pan_enter(uint8_t pan);
uint8_t  pan_leave(uint8_t pan);
void     pan_tag(uint8_t pan, uint16_t idx, uint8_t how);
void     pan_tag_mask(uint8_t pan, const char *mask, uint8_t how);
uint8_t  pan_fill(uint8_t rem, const char *path, uint8_t lst);
uint16_t pan_find(uint8_t pan, const char *name);

#define NOT_FOUND 0xFFFF

/* ---- screen and keyboard: the platform's ---- */

/* styles: what a piece of text is, for the platform to color */
#define STY_TEXT    0           /* a file */
#define STY_DIR     1           /* a directory */
#define STY_TAG     2           /* a tagged entry */
#define STY_CUR     3           /* the cursor bar */
#define STY_CURTAG  4           /* the cursor bar on a tagged entry */
#define STY_TITLE   5           /* title of the active pane */
#define STY_TITOFF  6           /* title of the other pane */
#define STY_INFO    7           /* the information line */
#define STY_BAR     8           /* the key bar */
#define STY_KEY     9           /* a key's name in the key bar */
#define STY_BOX    10           /* a dialog */
#define STY_BOXT   11           /* a dialog's title */
#define STY_EDIT   12           /* a field being typed into */
#define STY_ERR    13           /* bad news */
#define STY_FRAME  14           /* frames around the panes */
#define STY_COUNT  15

/* characters past ASCII that every platform draws its own way */
#define GLY_HLINE  0x80
#define GLY_VLINE  0x81
#define GLY_TL     0x82
#define GLY_TR     0x83
#define GLY_BL     0x84
#define GLY_BR     0x85
#define GLY_TAG    0x86         /* marks a tagged entry */
#define GLY_ELL    0x87         /* part of a name left out */
#define GLY_FULL   0x88         /* progress bar, done */
#define GLY_PART   0x89         /* progress bar, to do */
#define GLY_UP     0x8A         /* more above */
#define GLY_DOWN   0x8B         /* more below */
#define GLY_TEEL   0x8C
#define GLY_TEER   0x8D
#define GLY_DIR    0x8E         /* marks a directory */
#define GLY_VRIGHT 0x8F         /* a frame's right side, where it differs from its left */
#define GLY_COUNT  16

/* keys: ASCII, and these */
#define KEY_ENTER  0x0D
#define KEY_ESC    0x1B
#define KEY_TAB    0x09
#define KEY_BKSP   0x08
#define KEY_DEL    0x7F
#define KEY_UP     0x80
#define KEY_DOWN   0x81
#define KEY_LEFT   0x82
#define KEY_RIGHT  0x83
#define KEY_PGUP   0x84
#define KEY_PGDN   0x85
#define KEY_HOME   0x86
#define KEY_END    0x87
#define KEY_HELP   0x88
#define KEY_CLEAR  0x89         /* empty the field */
#define KEY_BACK   0x8A         /* leave the terminal for the panes */
#define KEY_INS    0x8B
#define KEY_GO     0x8C         /* a "do it" key: copy; in the terminal, hang up */
#define KEY_QUIT   0x8D         /* leave the program; in the terminal, hang up */
#define KEY_F2     0x92         /* function keys, for a platform's NAV_KEYS */
#define KEY_F3     0x93
#define KEY_F4     0x94
#define KEY_F5     0x95
#define KEY_F6     0x96
#define KEY_F7     0x97
#define KEY_F8     0x98
#define KEY_F9     0x99
#define KEY_F10    0x9A

void    scr_init(void);
void    scr_done(void);
/* text in a style, cut or padded with spaces to wid columns */
void    scr_text(uint8_t col, uint8_t row, uint8_t sty, const char *text, uint8_t wid);
void    scr_fill(uint8_t col, uint8_t row, uint8_t sty, uint8_t chr, uint8_t wid);
void    scr_caret(uint8_t col, uint8_t row, uint8_t show);
void    scr_scroll(uint8_t top, uint8_t rows);  /* up one line, last line blank */
void    scr_show(void);         /* the drawing is complete: let it be seen */
void    scr_shade(uint8_t col, uint8_t row, uint8_t wid);   /* with SCR_SHADOW: darken cells */
uint8_t kbd_get(void);          /* wait for a key */
uint8_t kbd_poll(void);         /* a key if one is down, else 0 */

/* the core asks the screen to show work in hand; nonzero = stop asked */
uint8_t  ui_tick(uint16_t cnt);

#endif
