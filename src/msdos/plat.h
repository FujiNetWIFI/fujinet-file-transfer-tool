/*
 * MS-DOS: 80 x 25 text, color or monochrome, panes side by side. Needs
 * FUJINET.SYS for anything remote; without it both panes are local.
 */
#ifndef PLAT_H
#define PLAT_H

#define SCR_COLS   80
#define SCR_ROWS   25
#define LAY_KIND   LAY_SIDE
#define BAR_ROWS   1
#define BAR_CELL   8
#define BAR_TEXT   "1 Help|2 Marks|3 Go|4 Filter|5 Copy|6 Move|7 MkDir|8 Delete|9 Term|10 Quit"
#define SCR_SHADOW 1

#define STO_FRAMES 24
#define STO_MAXPG  250
#define XFER_BUF   4096

/* F1 is Help and F9 the terminal everywhere; the rest stand for letters */
#define NAV_KEYS   KEY_F2, 'B', KEY_F3, 'G', KEY_F4, 'F', KEY_F5, 'C', \
                   KEY_F6, 'M', KEY_F7, 'N', KEY_F8, 'D'

#define TRM_KEYS   "F9 panes  F10 hang up"

extern unsigned char net_there;         /* FUJINET.SYS answers INT F5h */
#define NET_THERE() net_there

/* a driver's message over our screen: true once, then the screen is redrawn */
extern unsigned char scr_spoilt;
#define SCR_SPOILT() (scr_spoilt ? (scr_spoilt = 0, 1) : 0)

#endif
