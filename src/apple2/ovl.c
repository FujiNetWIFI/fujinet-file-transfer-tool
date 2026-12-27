/*
 * Overlays: FT.SYSTEM is one file, the program and after it the parts a
 * copy never waits on. ProDOS loads all of it; the program keeps its own
 * part and reads an overlay back from the file when it is wanted, into
 * one piece of memory they take turns in.
 *
 *   1  bookmarks and CONFIG's host slots     4  commands that ask first
 *   2  the terminal                          5  a job's questions, error texts
 *   3  help text
 *
 * An overlay holds code and constants only; its variables are in the
 * program. The file stays open from the first overlay on. ProDOS reads an
 * open file's blocks from whatever disk is in the drive, so each overlay
 * is summed before it is run, and a wrong sum asks for the disk back.
 */
#include "ui.h"
#include "ops.h"

uint8_t __fastcall__ mli(uint8_t call, void *parms);
void scr_start(void);                   /* sys.s */
void scr_stop(void);

extern uint8_t loc_iob[3][1024];        /* loc.c: the third is this file's */
extern const uint16_t ovl_tab[];        /* sys.s: the program's length, the overlays' */
extern uint8_t _OVL1_START__[];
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
const char *ovl_ui_error(uint8_t err);

#define OVLS         5
#define MLI_GET_PFX  0xC7
#define MLI_OPEN     0xC8
#define MLI_READ     0xCA
#define MLI_CLOSE    0xCC
#define MLI_SET_MARK 0xCE

/* tools/mka2.py finds "FTOV" in the file and puts each overlay's sum after it */
static const uint8_t sums[4 + OVLS] = { 'F', 'T', 'O', 'V' };

static char self[66];                   /* the program's file, as ProDOS takes a path */
static uint8_t oref;                    /* open as this, 0 = not open */
static uint8_t now;                     /* overlay in memory, 0 = none */
static uint8_t depth;                   /* overlay code is running */
static uint8_t asking;

static struct { uint8_t count; char *path; uint8_t *iobuf; uint8_t ref; } p_open = { 3, self, loc_iob[2] };
static struct { uint8_t count; uint8_t ref; uint16_t pos; uint8_t high; } p_mark = { 2 };
static struct { uint8_t count; uint8_t ref; uint8_t *buf; uint16_t want, got; } p_read = { 4 };
static struct { uint8_t count; uint8_t ref; } p_close = { 1 };
static struct { uint8_t count; char *buf; } p_prefix = { 1, self };

/*
 * ProDOS, and whatever else started the program, leaves its path at $0280.
 * A name that does not start at a volume is in the prefix of that moment,
 * which is put in front here, before anything changes it.
 */
void scr_init(void)
{
    const char *from = (const char *) 0x0280;
    uint8_t len = (uint8_t) from[0];
    uint8_t lead = 0;

    if (!len || len > 64) {
        from = "\x09" "FT.SYSTEM";
        len = 9;
    }
    if (from[1] != '/' && mli(MLI_GET_PFX, &p_prefix) == 0)
        lead = (uint8_t) self[0];
    if (lead + len > 64)
        lead = 0;
    memcpy(self + 1 + lead, from + 1, len);
    self[0] = (char) (lead + len);
    scr_start();
}

static void shut(void)
{
    p_close.ref = oref;
    mli(MLI_CLOSE, &p_close);
    oref = 0;
}

/* leave nothing open behind: what runs next takes the memory the file's buffer is in */
void scr_done(void)
{
    if (oref)
        shut();
    scr_stop();
}

/* read overlay num from the file; 1 = it is in memory and is ours */
static uint8_t fetch(uint8_t num)
{
    const uint8_t *ptr = _OVL1_START__;
    uint16_t len = ovl_tab[num];
    uint16_t pos = 0;
    uint8_t idx;
    uint8_t sum = 0;

    for (idx = 0; idx < num; ++idx)
        pos += ovl_tab[idx];
    if (!oref) {
        if (mli(MLI_OPEN, &p_open))
            return 0;
        oref = p_open.ref;
    }
    p_mark.ref = p_read.ref = oref;
    p_mark.pos = pos;
    p_read.buf = _OVL1_START__;
    p_read.want = len;
    if (mli(MLI_SET_MARK, &p_mark) == 0 && mli(MLI_READ, &p_read) == 0 && p_read.got == len) {
        for (; len; --len)
            sum = (uint8_t) (sum + *ptr++);
        if (sum == sums[3 + num])
            return 1;
    }
    shut();
    return 0;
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
        key = dlg_ask("Program disk", "Put the disk with FT.SYSTEM back",
                      must ? "RETURN when ready" : "RETURN when ready   Esc: never mind", "\r");
        asking = 0;
        if (!key && !must)
            return 0;
    }
}

#define OVL_BMK  1
#define OVL_TRM  2
#define OVL_CMD  4
#define OVL_ASK  5
#define OVL_TREE 0
#define OVL_NO_FIX 1

#include "../ext/thunks.inc"
