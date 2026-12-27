/*
 * Raw console bytes for the Heathkit H89 under CP/M or HDOS (con.c).
 */
#ifndef CON_H
#define CON_H

#include <stdint.h>

/* the H89's 2 ms clock: HDOS keeps it at 201Bh, the CP/M BIOS at 000Bh */
#ifdef __HDOS__
#define TICKS (*(volatile uint16_t *) 0x201B)
#else
#define TICKS (*(volatile uint16_t *) 0x000B)
#endif

void con_init(void);
void con_exit(void);
void con_out(uint8_t chr) __z88dk_fastcall;     /* one byte to the terminal, as it is */
int  con_in(void);                              /* a byte from the keyboard, or -1 */

#endif
