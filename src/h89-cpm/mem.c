/*
 * The memory between the program and the BDOS: pages for the store and
 * names for a drive's listing, more of both where CP/M has more room. The
 * least of each, MEM_MIN bytes in all, is there: guard.asm has seen to it.
 * (This code is under the first overlay: it runs once, before any is in.)
 */
#pragma codeseg code_init

#include "mem.h"

#define LEAST_FRM 3
#define LEAST_DIR 128
#define LEAST_PAG 96
#define PAGE_ROW  5             /* a page's bytes in the store's tables */

#if LEAST_FRM * STO_PAGE + LEAST_DIR * 13 + LEAST_PAG * PAGE_ROW != MEM_MIN
#error MEM_MIN in the Makefile is not what mem.c shares out
#endif

extern const uint16_t mem_base;         /* guard.asm: where the variables end */

uint8_t  (*mem_frm)[STO_PAGE];
uint8_t  mem_frms;
mem_name *mem_dir;
uint16_t mem_dirs;
uint8_t  mem_pags;
uint8_t  *mem_next, *mem_slot, *mem_held;
uint16_t *mem_first;

void mem_init(void)
{
    uint16_t room = *(volatile uint16_t *) 6 - MEM_STACK - mem_base - MEM_MIN;

    /* names and pages, turn about, up to the most there is use for */
    mem_frms = LEAST_FRM;
    mem_dirs = LEAST_DIR;
    mem_pags = LEAST_PAG;
    if (room >= (STO_MAXPG - LEAST_PAG) * PAGE_ROW) {
        room -= (STO_MAXPG - LEAST_PAG) * PAGE_ROW;
        mem_pags = STO_MAXPG;
    }
    while (room >= 64 * sizeof(mem_name) && mem_dirs < CPM_FILES) {
        room -= 64 * sizeof(mem_name);
        mem_dirs += 64;
        if (room >= STO_PAGE && mem_frms < STO_FRAMES) {
            room -= STO_PAGE;
            ++mem_frms;
        }
    }
    while (room >= STO_PAGE && mem_frms < STO_FRAMES) {
        room -= STO_PAGE;
        ++mem_frms;
    }
    mem_frm = (void *) mem_base;
    mem_dir = (mem_name *) (mem_base + (uint16_t) mem_frms * STO_PAGE);
    mem_first = (uint16_t *) (mem_dir + mem_dirs);
    mem_next = (uint8_t *) (mem_first + mem_pags);
    mem_slot = mem_next + mem_pags;
    mem_held = mem_slot + mem_pags;
}
