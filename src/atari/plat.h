/*
 * Atari 400/800/XL/XE: 40 x 24, panes stacked, bands of color by display
 * list interrupt. Runs under DOS 2.0S/2.5, MyDOS and SpartaDOS.
 */
#ifndef PLAT_H
#define PLAT_H

#define SCR_COLS   40
#define SCR_ROWS   24
#define LAY_KIND   LAY_STACK
#define LAY_SMALL  5
#define BAR_ROWS   2
#define BAR_TEXT   "C Copy|M Move|D Del|R Ren|N MkDir|G Go|B Marks|F Filt|T Term|? Help"

#define NET_EOL_9B 1            /* this FujiNet ends lines in the Atari's EOL */
#define FT_NAME_LEN 79
#define FT_PATH_LEN 127
#define STO_FRAMES 4
#define STO_MAXPG  128
#define XFER_BUF   512

/* the arrow keys without CONTROL, and their neighbors, also move about */
#define NAV_KEYS   '-', KEY_UP, '=', KEY_DOWN, '+', KEY_LEFT, '*', KEY_RIGHT, \
                   '_', KEY_PGUP, '|', KEY_PGDN, '<', KEY_HOME, '>', KEY_END

#define TRM_KEYS   "OPTION back START bye"

/* the terminal waits for the SIO PROCEED line instead of asking (proceed.s) */
void          trm_arm(void);
void          trm_disarm(void);
unsigned char trm_ready(void);
#define TRM_ARM()    trm_arm()
#define TRM_DISARM() trm_disarm()
#define TRM_READY()  trm_ready()

#endif
