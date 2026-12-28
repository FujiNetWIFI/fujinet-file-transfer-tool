/*
 * The host "platform": the core under gcc, for tests. The screen is a
 * grid in memory, keys come from a script, the local disk is a directory
 * (tests/hostloc.c) and the FujiNet is another (tests/fakefn.c).
 * A test build picks its screen with -DSCR_COLS= -DSCR_ROWS= -DLAY_KIND=,
 * or with -DHOST_COLS=80 or 40 the layout that is chosen as it starts.
 */
#ifndef PLAT_H
#define PLAT_H

#ifdef HOST_COLS                /* LAY_BOTH: the width is a variable */
extern uint8_t scr_cols;
#define SCR_COLS scr_cols
#define SCR_MAXC 80
#define SCR_ROWS 24
#define LAY_KIND LAY_BOTH
#define BAR_ROWS (lay_side ? 1 : 2)
#define HLP_WRAP 1
#define HLP_BPE  1
#endif

#ifdef NET_NIO                  /* the fake FujiNet runs fujinet-nio (tests/fakenio.c) */
extern int fake_lost;
#define NIO_LOST() fake_lost
#endif

#ifndef SCR_COLS
#define SCR_COLS 80
#define SCR_ROWS 25
#define LAY_KIND LAY_SIDE
#endif

extern int fake_atari;
#define NET_EOL_9B ((uint8_t) fake_atari)   /* the fake FujiNet can be an Atari's */

#endif
