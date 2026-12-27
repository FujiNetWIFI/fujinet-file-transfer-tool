/*
 * Coleco Adam, under EOS and under CP/M: 40 columns of 6-pixel letters on
 * a Graphics II screen, panes stacked, the SmartKeys' labels along the
 * bottom. The FujiNet has two N: units here, so the second one is shared
 * (NET_SHARE, swap.c).
 */
#ifndef PLAT_H
#define PLAT_H

#define SCR_COLS   40
#define SCR_ROWS   24
#define LAY_KIND   LAY_STACK
#define LAY_SMALL  5
#define BAR_ROWS   2
#define BAR_TEXT   ""                   /* the labels are scr.c's */

#define FT_NAME_LEN 79
#define FT_PATH_LEN 127
#define STO_FRAMES 4
#define STO_MAXPG  200
#define XFER_BUF   1024                 /* an AdamNet packet, an EOS block */
#define NET_CHUNK  255
#define CPM_FILES  128                  /* names of one CP/M drive: two disks' worth */

#define NET_SHARE  1
#define SWP_UNIT   '2'
#define TRM_UNIT   '2'

#define HLP_WRAP   1
#define HLP_BPE    1

#define NAV_KEYS   KEY_F2, 'B', KEY_F3, 'G', KEY_F4, 'C', KEY_F5, 'M', KEY_F8, 'D'

#define TRM_KEYS   "V panes  I hang up"
void scr_line(unsigned char has);       /* the terminal has the bottom row and the keys */
#define TRM_ARM()    scr_line(1)
#define TRM_DISARM() scr_line(0)
#define TRM_READY()  1

unsigned char net_there(void);          /* a FujiNet is on AdamNet */
#define NET_THERE() net_there()

#endif
