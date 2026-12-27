/*
 * Overlays: the parts of the program a copy never waits on live in one
 * file beside it, FT.OVL, and take turns in one piece of memory. Each
 * entry point here loads its overlay and calls in.
 *
 *   1  bookmarks and CONFIG's host slots     5  commands that ask first
 *   2  the terminal                          6  whole directories
 *   3  help text                             7  a job's questions, tidying
 *   4  more help text                           a typed path, error texts
 *                                            8  the rest of the help text
 *
 * An overlay holds code and constants only; its variables are in the
 * program. A call that came from one overlay and needed another puts the
 * first back before it returns.
 *
 * FT.OVL is slots of 2048 bytes (tools/mkovl.py): an 8-byte header, then
 * the overlay. A slot's place on the disk is learned with NOTE the first
 * time the file is read that far, and gone back to with POINT, which is
 * the same on DOS 2, MyDOS and SpartaDOS. The header's stamp matches the
 * program's, so a stale place or another build's file is never run.
 */
#include "ui.h"
#include "ops.h"

uint8_t __fastcall__ cio_open(uint8_t ioc, const char *name, uint8_t aux1, uint8_t aux2);
uint8_t __fastcall__ cio_io(uint8_t ioc, uint8_t cmd, void *buf, uint16_t len);
uint8_t __fastcall__ cio_cmd(uint8_t ioc, uint8_t cmd, const char *name);
uint8_t __fastcall__ cio_pos(uint8_t ioc, uint8_t cmd, uint8_t *pos);
void    loc_quiet(void);                /* loc.c: a fast DOS is about to be called */

extern uint8_t _OVL1_START__[];
extern uint8_t _OVERLAYSIZE__[];        /* its address is the size */
extern const uint8_t hlp_ovl[];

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
uint8_t ovl_loc_fix(char *path);
const char *ovl_ui_error(uint8_t err);
uint8_t ovl_ops_tree(uint8_t what, const char *title);

#define IO_OVL  4
#define OVLS    8
#define GET     7
#define CLOSE   12
#define POINT   37
#define NOTE    38

/* tools/mkovl.py finds "FTOV" in the program and puts the stamp after it */
static const uint8_t stamp[6] = { 'F', 'T', 'O', 'V', 0, 0 };

static struct {
    char     mark[2];
    uint8_t  num;
    uint16_t len;
    uint8_t  stamp[2];
    uint8_t  spare;
} head;

static uint8_t now;                     /* overlay in memory, 0 = none */
static uint8_t depth;                   /* overlay code is running */
static uint8_t asking;
static uint8_t seen;                    /* slots whose place is known */
static uint8_t place[OVLS][3];
static char name[] = "D1:FT.OVL\x9B";
static uint8_t homed;

/* cc65's runtime works out which DOS is loaded: 0 to 2 are Sparta's kin */
extern unsigned char _dos_type;

/*
 * FT.OVL is on the drive the program came from. SpartaDOS leaves the
 * command's own file name, drive first, in COMFNAM (33 bytes into the
 * table DOSVEC points at); other DOSes say nothing, and drive 1 it is.
 */
static void home(void)
{
    const char *from;

    homed = 1;
    if (_dos_type > 2)
        return;
    from = *(const char **) 0x000A + 33;
    if (from[0] == 'D' && from[1] >= '1' && from[1] <= '9' && from[2] == ':')
        name[1] = from[1];
}

/* read overlay num from the file; 1 = it is in memory and is ours */
static uint8_t fetch(uint8_t num)
{
    uint8_t idx = (uint8_t) (num - 1);
    uint8_t slot;
    uint8_t good = 0;

    if (!homed)
        home();
    loc_quiet();
    cio_cmd(IO_OVL, CLOSE, 0);
    if (cio_open(IO_OVL, name, 4, 0) >= 128)
        return 0;
    if (!seen) {
        cio_pos(IO_OVL, NOTE, place[0]);
        seen = 1;
    }
    slot = idx < seen ? idx : (uint8_t) (seen - 1);
    if (!slot || cio_pos(IO_OVL, POINT, place[slot]) < 128) {
        /* read over the slots between the last known one and ours */
        for (; slot < idx; ++slot) {
            if (cio_io(IO_OVL, GET, &head, sizeof(head)) >= 128 ||
                cio_io(IO_OVL, GET, _OVL1_START__, (uint16_t) _OVERLAYSIZE__) >= 128)
                break;
            cio_pos(IO_OVL, NOTE, place[slot + 1]);
            seen = (uint8_t) (slot + 2);
        }
        if (slot == idx && cio_io(IO_OVL, GET, &head, sizeof(head)) < 128 &&
            head.mark[0] == 'F' && head.mark[1] == 'T' && head.num == num &&
            head.stamp[0] == stamp[4] && head.stamp[1] == stamp[5] &&
            head.len <= (uint16_t) _OVERLAYSIZE__ &&
            cio_io(IO_OVL, GET, _OVL1_START__, head.len) < 128)
            good = 1;
    }
    cio_cmd(IO_OVL, CLOSE, 0);
    return good;
}

/*
 * Bring an overlay in. A failure first forgets the places learned (the
 * disk may have changed) and reads from the start; after that the user is
 * asked for the disk. With must set there is no way out but to supply it.
 */
static uint8_t load(uint8_t num, uint8_t must)
{
    uint8_t key;

    if (num == now || !num)
        return 1;
    now = 0;
    for (;;) {
        if (fetch(num) || (seen = 0, fetch(num))) {
            now = num;
            return 1;
        }
        seen = 0;
        asking = 1;
        key = dlg_ask("Program disk", "Put the disk with FT.OVL in its drive",
                      must ? "RETURN when ready" : "RETURN when ready   Esc: never mind", "\r");
        asking = 0;
        if (!key && !must)
            return 0;
    }
}

#define OVL_BMK  1
#define OVL_TRM  2
#define OVL_CMD  5
#define OVL_TREE 6
#define OVL_ASK  7

#include "../ext/thunks.inc"
