/*
 * Heathkit H89, under CP/M or HDOS: the H19 terminal's 80 columns, 24
 * lines and the 25th for the key bar, panes side by side in line
 * graphics, reverse video for the bars. The function keys do the common
 * things; the keypad's arrows, HOME, IC (tag), IL (end), DC and DL (a page
 * up and down) and ERASE (empty a line being typed) the rest.
 */
#ifndef PLAT_H
#define PLAT_H

#define SCR_COLS   80
#define SCR_ROWS   25
#define LAY_KIND   LAY_SIDE
#define BAR_ROWS   1
#define BAR_CELL   10
#define BAR_TEXT   "f1 Help|f2 Marks|f3 Go|f4 Copy|f5 Move|BLUE Term|RED Delete|GRAY Quit"

#define FT_NAME_LEN 79
#define FT_PATH_LEN 127
#define STO_MAXPG  250
#define NET_RETRY  3            /* the card's bus has no second try of its own */
#define NET_CHUNK  255          /* a listing is read this much at a time */

#define HLP_WRAP   1
#define HLP_BPE    1

#ifdef __HDOS__
#define STO_FRAMES 3
#define XFER_BUF   512
#else                           /* CP/M: what there is room for, at most these (mem.c) */
#define XFER_BUF   1024
#define MEM_HEAP   1
#define LOC_CUTS   1            /* a small system may not hold all of a big disk's names */
#define STO_FRAMES 12
#define CPM_FILES  512          /* names of one drive kept for a listing */
#endif

#define NAV_KEYS   KEY_F2, 'B', KEY_F3, 'G', KEY_F4, 'C', KEY_F5, 'M', KEY_F8, 'D'

/* the H19 is a terminal already: in the terminal it is the far end's */
#define TRM_KEYS   "BLUE panes  GRAY hang up"
void scr_raw(unsigned char theirs);
void scr_far(unsigned char chr);
void scr_wipe(void);
#define TRM_RAW(chr)  scr_far(chr)
#define TRM_WIPE()    scr_wipe()
#define TRM_ARM()     scr_raw(1)
#define TRM_DISARM()  scr_raw(0)
#define TRM_READY()   1

#endif
