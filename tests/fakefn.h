#ifndef FAKEFN_H
#define FAKEFN_H

extern const char *fake_root;   /* directory standing in for the network */
extern int fake_atari;          /* lines end in 0x9B, FREE SECTORS trailer */
extern int fake_old;            /* firmware from before the raw format */
extern int fake_nosd;           /* no SD card in the FujiNet */
extern int fake_avail;          /* most bytes a status reports */
extern long fake_opens, fake_bytes;
extern long fake_lose;          /* after so many bytes of files read, one read's answer is lost */
extern const char *fake_slots[8];
extern int fake_trans;          /* translation asked for by the last file opened to write */

#endif
