/*
 * The memory between the program and the BDOS, shared out when the program
 * starts (mem.c): CP/M comes in many sizes.
 */
#ifndef MEM_H
#define MEM_H

#include "ft.h"

typedef struct {
    char     name[11];
    uint16_t recs;
} mem_name;

extern uint8_t  (*mem_frm)[STO_PAGE];   /* the store's pages in memory */
extern uint8_t  mem_frms;
extern mem_name *mem_dir;               /* a drive's files, for a listing */
extern uint16_t mem_dirs;
extern uint8_t  mem_pags;               /* pages in all, and the store's tables of them */
extern uint8_t  *mem_next, *mem_slot, *mem_held;
extern uint16_t *mem_first;

void mem_init(void);

#endif
