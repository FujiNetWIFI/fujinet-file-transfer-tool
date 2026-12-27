/* OS-65D disks: what loc.c (resident) has for the two overlays' parts. */
#ifndef LOC_H
#define LOC_H

#define DIR_TRACK 12
#define DIR_SLOTS 64            /* 8 bytes each: 6 of name, first and last track (BCD) */
#define LAST_TRACK 39
#define SEC_PAGES 8

/* our own numbers for ft_oserr */
#define E_NODISK  1
#define E_NODIR   2
#define E_READ    3
#define E_NONE    4             /* no such file */
#define E_FULL    5             /* the directory is full */
#define E_WPROT   6

uint8_t loc_oops(uint8_t code);
uint8_t loc_track(uint8_t track, uint8_t sector, uint8_t pages, uint8_t *dest);
uint8_t loc_dir(const char *path, uint8_t all);
uint8_t loc_unbcd(uint8_t val);
uint8_t loc_bcd(uint8_t val);
extern uint8_t dir_drive;       /* 0 A, 1 B: the drive ft_iobuf's directory is of */

#endif
