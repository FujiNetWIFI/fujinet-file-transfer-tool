/*
 * Overlays under HDOS: the parts a copy never waits on are kept after the
 * program in FT.ABS and take turns in one piece of memory, the window at
 * OVL_WIN. HDOS leaves the program's own file open on channel -1, so an
 * overlay is read from there with .POSIT and .READ, from whatever disk the
 * program was run from.
 *
 *   1  bookmarks and CONFIG's host slots     4  commands that ask first
 *   2  the terminal                          5  a job's questions, error texts
 *   3  help text                             6  whole directories
 *
 * An overlay holds code and constants only; its variables are in the
 * program (src/h89ovl). tools/h89/mkhdos.py packs the file and fills in ovl_tab: each
 * overlay's first sector in the file, and how many.
 */
#include "ui.h"
#include "ops.h"

uint8_t hd_call(uint8_t func) __z88dk_fastcall;         /* con.asm */
extern uint8_t  hd_a;
extern uint16_t hd_bc, hd_de;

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
#define SC_READ  0x04
#define SC_POSIT 0x27
#define SELF     0xFF           /* the channel HDOS loaded the program on */

/* tools/h89/mkhdos.py finds "FTOV" and fills in what follows: for each
   overlay its first sector (two bytes) and its sectors (one) */
const uint8_t ovl_tab[4 + 3 * OVLS] = { 'F', 'T', 'O', 'V' };

/* every help topic is in overlay 3 */
const uint8_t hlp_ovl[HLP_COUNT] = { 3, 3, 3, 3, 3, 3, 3 };

static uint8_t now;                     /* overlay in memory, 0 = none */
static uint8_t depth;                   /* overlay code is running */
static uint8_t asking;

/* read overlay num from the file; 1 = it is in memory */
static uint8_t fetch(uint8_t num)
{
    const uint8_t *ent = ovl_tab + 4 + (uint8_t) (num - 1) * 3;

    hd_a = SELF;
    hd_bc = ent[0] | ((uint16_t) ent[1] << 8);
    if (hd_call(SC_POSIT))
        return 0;
    hd_a = SELF;
    hd_de = OVL_WIN;
    hd_bc = (uint16_t) ent[2] << 8;
    return hd_call(SC_READ) == 0;
}

/* bring an overlay in; with must set there is no way out but to supply the disk */
static uint8_t load(uint8_t num, uint8_t must)
{
    uint8_t key;

    if (num == now || !num)
        return 1;
    now = 0;
    for (;;) {
        if (fetch(num) || fetch(num)) {
            now = num;
            return 1;
        }
        asking = 1;
        key = dlg_ask("Program disk", "Put the disk with FT.ABS back",
                      must ? "RETURN when ready" : "RETURN when ready   ESC: never mind", "\r");
        asking = 0;
        if (!key && !must)
            return 0;
    }
}

#define OVL_BMK  1
#define OVL_TRM  2
#define OVL_CMD  4
#define OVL_ASK  5
#define OVL_TREE 6
#define OVL_NO_FIX 1

#include "../ext/thunks.inc"
