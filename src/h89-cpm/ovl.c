/*
 * Overlays under CP/M: the parts a copy never waits on are in a file of
 * their own, FT.OVL, and take turns in one piece of memory, the window at
 * OVL_WIN, under the program.
 *
 *   1  bookmarks and CONFIG's host slots     4  commands that ask first
 *   2  the terminal                          5  a job's questions, error texts
 *   3  help text                             6  whole directories
 *
 * An overlay holds code and constants only; its variables are in the
 * program (src/h89ovl). tools/h89/mkcpm.py makes the file and fills in
 * ovl_tab: the build's stamp, and each overlay's first record and how many.
 * The file's first record has the stamp too, so another build's FT.OVL is
 * never run.
 */
#include "ui.h"
#include "ops.h"

#define B_OPEN   15
#define B_READ   20
#define B_DRIVE  25
#define B_SETDMA 26
#define RECORD   128

int     cpm_bdos(int func, int arg);                    /* bdos.asm */
uint8_t cpm_drive_ok(uint8_t drive) __z88dk_fastcall;   /* cpmdrv.asm */
void    cpm_take_up(uint8_t drive);                     /* loc.c */

void    ovl_bmk_pick(void);
uint8_t ovl_bmk_choose(char *path);
void    ovl_trm_run(void);
void    hlp_show_core(void);
const char *hlp_text_raw(uint8_t topic);
void    ovl_cmd_go(void);
void    ovl_cmd_filter(void);
void    ovl_cmd_tag(uint8_t how);
void    ovl_cmd_drives(void);
void    ovl_cmd_rename(void);
void    ovl_cmd_mkdir(void);
uint8_t ovl_cmd_login(void);
void    ovl_cmd_mode(void);
uint8_t ovl_cmd_dest(uint8_t move);
uint8_t ovl_cmd_sure(void);
const char *ovl_ui_error(uint8_t err);
uint8_t ovl_ops_tree(uint8_t what, const char *title);

#define OVLS     6

/* tools/h89/mkcpm.py finds "FTOV" and fills in what follows: the stamp
   (four bytes), and for each overlay its first record and its records */
const uint8_t ovl_tab[8 + 2 * OVLS] = { 'F', 'T', 'O', 'V' };

/* every help topic is in overlay 3 */
const uint8_t hlp_ovl[HLP_COUNT] = { 3, 3, 3, 3, 3, 3, 3 };

/* the drive FT.OVL is on, 1 for A:, or 0: guard.asm's guess, then where it was found */
uint8_t ovl_home = 0;

static uint8_t now;                     /* overlay in memory, 0 = none */
static uint8_t depth;                   /* overlay code is running */
static uint8_t asking;
static uint8_t fcb[36];

/* the next count records of the file into the window; 1 = they came */
static uint8_t records(uint8_t count)
{
    uint8_t *to = (uint8_t *) OVL_WIN;

    for (; count; --count) {
        cpm_bdos(B_SETDMA, (int) to);
        if (cpm_bdos(B_READ, (int) fcb) & 0xFF)
            return 0;
        to += RECORD;
    }
    return 1;
}

/* read overlay num from FT.OVL on a drive; 1 = it is in memory and is ours */
static uint8_t fetch(uint8_t num, uint8_t drive)
{
    static const char name[] = "FT      OVL";
    const uint8_t *ent = ovl_tab + 6 + (uint8_t) (num << 1);

    if (!drive || !cpm_drive_ok((uint8_t) (drive - 1)))
        return 0;
    cpm_take_up(drive);
    memset(fcb, 0, sizeof(fcb));
    fcb[0] = drive;
    memcpy(fcb + 1, name, 11);
    if ((uint8_t) cpm_bdos(B_OPEN, (int) fcb) > 3)
        return 0;
    if (!records(1) || memcmp((void *) OVL_WIN, ovl_tab, 8))
        return 0;
    fcb[32] = ent[0];
    if (!records(ent[1]))
        return 0;
    ovl_home = drive;
    now = num;
    return 1;
}

/*
 * Bring an overlay in: from the drive it was on, the current one, or A:.
 * After that the user is asked for the disk or its drive's letter. With
 * must set there is no way out but to supply it.
 */
static uint8_t load(uint8_t num, uint8_t must)
{
    static const char keys[] = "\rABCDEFGHIJKLMNOP";
    uint8_t key;

    if (num == now || !num)
        return 1;
    now = 0;
    if (fetch(num, ovl_home) || fetch(num, (uint8_t) ((cpm_bdos(B_DRIVE, 0) & 15) + 1)) ||
        fetch(num, 1))
        return 1;
    for (;;) {
        asking = 1;
        key = dlg_ask("Program disk", "Which drive has this FT's FT.OVL? Type its letter,",
                      must ? "or put its disk back: RETURN"
                           : "or put its disk back: RETURN   ESC: never mind", keys);
        asking = 0;
        if (!key && !must)
            return 0;
        if (key >= 'A' && key <= 'P')
            key = (uint8_t) (key - 'A' + 1);
        else
            key = ovl_home ? ovl_home : (uint8_t) ((cpm_bdos(B_DRIVE, 0) & 15) + 1);
        if (fetch(num, key))
            return 1;
    }
}

#define OVL_BMK  1
#define OVL_TRM  2
#define OVL_CMD  4
#define OVL_ASK  5
#define OVL_TREE 6
#define OVL_NO_FIX 1

#include "../ext/thunks.inc"
