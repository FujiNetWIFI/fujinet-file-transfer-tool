#ifndef FAKENIO_H
#define FAKENIO_H

extern const char *fake_root;   /* directory standing in for the network */
extern int fake_nosd;           /* the FujiNet has no disk of its own */
extern int fake_old;            /* firmware without DeletePath and RenamePath */
extern int fake_deaf;           /* no read of a file is answered */
extern long fake_cut;           /* a file seems to end after so many bytes, if not 0 */
extern long fake_room;          /* bytes the disks still take, or -1 for no limit */
extern int fake_twice;          /* each delete and rename is done, unheard, and sent again */
extern const char *fake_slots[8];
extern char fake_sent[256];     /* what the terminal sent */
extern int fake_sentlen;

#endif
