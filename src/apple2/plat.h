/*
 * Apple II under ProDOS 8: one FT.SYSTEM for the II+, IIe, IIc and IIgs.
 * With an 80-column card the panes are side by side, in MouseText frames
 * where the machine has them; otherwise 40 columns, panes stacked, and on
 * a II+ capitals only. Which it is, is found out as the program starts.
 */
#ifndef PLAT_H
#define PLAT_H

extern unsigned char scr_cols;          /* 40 or 80 */
#define SCR_COLS   scr_cols
#define SCR_MAXC   80
#define SCR_ROWS   24
#define LAY_KIND   LAY_BOTH
#define LAY_SMALL  5
#define BAR_ROWS   ((unsigned char) (lay_side ? 1 : 2))
#define BAR_TEXT   (lay_side ? \
    "C Copy|M Move|D Delete|R Rename|N New|G Go|B Marks|T Term|? Help|Q Quit" : \
    "C Copy|M Move|D Delete|R Rename|N New|G Go|B Marks|T Term|? Help")

#define FT_NAME_LEN 79
#define FT_PATH_LEN 127
#define STO_FRAMES 4
#define STO_MAXPG  128
#define XFER_BUF   512                  /* one SmartPort packet */
#define BIG_BSS    "LOWBSS"             /* the room under the program, 0800-1FFF */
#define CODE_SEG_TEXT "LC"              /* these modules go to the language card */
#define CODE_SEG_VFS  "LC"

#define HLP_WRAP   1                    /* help is wrapped to the width at hand */
#define HLP_BPE    1                    /* and kept packed */

/* Ctrl-P and Ctrl-N page (and open-apple with an arrow, where there is one) */
#define TRM_KEYS   "Ctrl-] panes  Ctrl-^ hang up"
extern unsigned char kbd_raw;           /* keys as typed, for the terminal */
#define TRM_ARM()    (kbd_raw = 1)
#define TRM_DISARM() (kbd_raw = 0)
#define TRM_READY()  1

unsigned char net_there(void);          /* a FujiNet answers on SmartPort */
#define NET_THERE() net_there()

/* ProDOS files have a type: kept in a name's #TTAAAA where the FujiNet stores it */
void loc_export(const char *file, char *name);
#define LOC_EXPORT(file, name) loc_export(file, name)

#endif
