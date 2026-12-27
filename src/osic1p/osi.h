/*
 * The Challenger 1P and the FujiNet card: the memory map. (After Gmail's
 * src/osic1p/osi.h.)
 *
 * The 600 board: a 0.983 MHz 6502, the screen's 1K at $D000 (32 x 32
 * characters, or 64 x 16 with $D800 bit 0), the keyboard matrix at $DF00.
 * A 630 board adds a nibble of color a cell at $D400. The card: 24K of RAM
 * at $2000-$7FFF, the 610's floppy, and the FujiBus pipe at $C200. Nothing
 * interrupts: the clock is the card's TICK, a free-running count of ms.
 */
#ifndef OSI_H
#define OSI_H

#include <stdint.h>

#define OSI_VRAM   ((uint8_t *) 0xD000)
#define OSI_CRAM   ((uint8_t *) 0xD400)
#define OSI_VCTRL  (*(volatile uint8_t *) 0xD800)
#define VCTRL_48   0x01
#define VCTRL_CLR  0x02

/* The pipe. Every register is a constant address, read and written by
   plain LDA and STA: an NMOS 6502's indexed or read-modify-write access
   also reads, and a read of GETC takes a byte. */
#define PIPE_GETC    (*(volatile uint8_t *) 0xC200)
#define PIPE_PUTC    (*(volatile uint8_t *) 0xC200)
#define PIPE_STATUS  (*(volatile uint8_t *) 0xC201)
#define PIPE_CONTROL (*(volatile uint8_t *) 0xC201)
#define PIPE_TICK    (*(volatile uint8_t *) 0xC202)
#define ST_AVAIL     0x80
#define ST_TXFULL    0x01
#define CTL_FLUSH    0x08
#define CTL_INFO     0x60       /* the card's settings: 'C' '1', four bytes */
#define PREF_COLOR   0x02       /* (in the last: CONFIG's screen) */

#define TONE_CONTROL (*(volatile uint8_t *) 0xF7E0)     /* the 630's sound, kept off */

#if OSI_LAYOUT == 48
#define VFIRST     0x8B         /* the first cell a TV shows */
#define VSTRIDE    64
#define VCTRL_LAYOUT VCTRL_48
#else
#define VFIRST     0x85
#define VSTRIDE    32
#define VCTRL_LAYOUT 0
#endif

/* The 630's colors: bit 0 inverts a cell, bits 3-1 are its blue, green and
   red. Unlit dots show a dim version of the color, so only 0 is white on
   black and 1 black on white. */
#define C_PLAIN   0x00
#define C_INVERT  0x01
#define C_RED     0x02
#define C_GREEN   0x04
#define C_YELLOW  0x06
#define C_BLUE    0x08
#define C_CYAN    0x0C

/* sys.c */
extern uint8_t  osi_color;      /* the 630's color is on */
extern uint16_t osi_ms;         /* the card's milliseconds, widened */
extern uint8_t  osi_tick_last;  /* TICK at the last fold (track.s too) */
extern uint16_t osi_ms_pending; /* folded, not yet counted (track.s too) */
void     osi_poll(void);        /* the clock and the keyboard */
void     sys_init(void);
void     sys_exit(void);
uint16_t port_ticks(void);

/* kb.s, kbd.c */
extern uint8_t kb_rows[8];
uint8_t  kb_scan(void);
void     kb_service(void);

/* track.s: the 610's floppy, a track at a time */
extern uint8_t *trk_dest;
#pragma zpsym("trk_dest")
extern uint8_t trk_skip, trk_pages, trk_now, trk_bcd, trk_sector, trk_len;
void    __fastcall__ trk_drive(uint8_t drive);  /* 0 A, 1 B */
uint8_t __fastcall__ trk_read(uint8_t track);   /* sector trk_sector */
uint8_t trk_write(void);        /* the track the head is on, new: trk_bcd, trk_put */
uint8_t __fastcall__ trk_seek(uint8_t track);   /* 1: no disk turning */
uint8_t trk_wprot(void);
void    trk_home(void);
void    trk_off(void);

/* what trk_write lays down: up to 4 sectors, one after another from trk_dest */
extern uint8_t trk_count, trk_secs[4], trk_lens[4];

#endif
