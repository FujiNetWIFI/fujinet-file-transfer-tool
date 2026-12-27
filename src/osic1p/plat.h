/*
 * Ohio Scientific Challenger 1P with the FujiNet card: 24 x 24 as a TV
 * shows it, or the Series II's 48 x 12 (OSI_LAYOUT; a program for each on
 * the disk). One pane at a time, the other's title kept in view. In color
 * with a 630 board, in plain characters without.
 */
#ifndef PLAT_H
#define PLAT_H

#if OSI_LAYOUT == 48
#define SCR_COLS   48
#define SCR_ROWS   12
#define BAR_ROWS   1
#define BAR_TEXT   "C Copy|M Move|D Del|G Go|B Marks|? Help"
#else
#define SCR_COLS   24
#define SCR_ROWS   24
#define BAR_ROWS   2
#define BAR_TEXT   "C Copy|M Move|D Del|G Go|B Marks|? Help"
#endif
#define LAY_KIND   LAY_STACK
#define LAY_SMALL  0

#define FT_NAME_LEN 63
#define FT_PATH_LEN 95
#define STO_PAGE   256
#define STO_FRAMES 3
#define STO_MAXPG  96
#define BUF_LEN    176
#define XFER_BUF   2048                 /* a track's sector of an OS-65D file */
#define SMALL_BSS  "LOWBSS"

#define HLP_WRAP   1
#define HLP_BPE    1

#define NET_SPEC   176
#define OWN_LOGIN  1                    /* net_login is in an overlay (ovl_cmd.c) */
#define NO_FIT83   1                    /* text.c's 8.3 names are not wanted */
#define NO_PICK    1                    /* dlg_pick is in the bookmarks' overlay */

/* which overlay a part of a module lives in (ovl.c) */
#define SEG_LIST   "OVERLAY1"
#define SEG_JOB    "OVERLAY2"

/* no arrow keys: , and . move, < and > move a page */
#define NAV_KEYS   ',', KEY_UP, '.', KEY_DOWN, '<', KEY_PGUP, '>', KEY_PGDN

#define TRM_KEYS   "^B panes ^Q bye"
extern unsigned char kbd_raw;           /* keys as typed, for the terminal */
#define TRM_ARM()    (kbd_raw = 1)
#define TRM_DISARM() (kbd_raw = 0)
#define TRM_READY()  1

#endif
