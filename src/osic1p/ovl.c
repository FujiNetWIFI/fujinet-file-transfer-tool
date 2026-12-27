/*
 * Overlays: the parts of the program that take turns in one window at the
 * top of memory (ft.cfg), read off the program's disk in drive A when one
 * is wanted and another is in. tools/osi/mkdisk.py puts each on whole
 * tracks after the program, a sector of seven pages a track, and writes
 * where into disk_at. (After Gmail's src/osic1p/ovl.c.)
 *
 *   1  listing and moving about      5  the terminal
 *   2  copy, move, delete            6  whole directories
 *   3  commands that ask, errors     7  help
 *   4  bookmarks
 *
 * An overlay holds code and constants only; its variables are in the
 * program. A call that came from one overlay and needed another puts the
 * first back before it returns.
 */
#include "ui.h"
#include "ops.h"
#include "osi.h"

#define OVLS         7
#define SECTOR_PAGES 7                  /* (eight end too late for the next turn) */
#define TRIES        4

extern uint8_t _OVL1_START__[];

/* "MOVL", each overlay's first track and pages, then the track the boot
   left the head on */
#pragma data-name (push, "OVLTAB")
uint8_t disk_at[4 + 2 * OVLS + 1] = { 'M', 'O', 'V', 'L' };
#pragma data-name (pop)
#define HEAD_AT      disk_at[4 + 2 * OVLS]

static uint8_t now;                     /* overlay in memory, 0 = none */
static uint8_t depth;                   /* overlay code is running */
static uint8_t homed;                   /* the head's place is known */

/* overlay num's tracks into the window: 1 when it all came */
static uint8_t fetch(uint8_t num)
{
    uint8_t track = disk_at[2 + 2 * num];
    uint8_t left = disk_at[3 + 2 * num];
    uint8_t tries = TRIES;

    trk_drive(0);
    if (!homed) {
        trk_now = HEAD_AT;              /* (a wrong guess is found out by the header) */
        homed = 1;
    }
    trk_dest = _OVL1_START__;
    while (left && tries) {
        uint8_t *dest = trk_dest;

        trk_skip = 0;
        trk_sector = 1;
        trk_pages = left > SECTOR_PAGES ? SECTOR_PAGES : left;
        trk_bcd = (uint8_t) (track + 6 * (track / 10));
        if (trk_read(track)) {
            trk_dest = dest;
            --tries;
            trk_home();
            continue;
        }
        left -= trk_pages;
        ++track;
        osi_poll();
    }
    trk_off();
    return !left;
}

/*
 * An overlay for a call about to be made into it, and after the call the
 * one that was there, if it is running and waiting for the answer. Nothing
 * works without them: it asks for the disk until it has it.
 */
static void bring(uint8_t num)
{
    if (num == now || !num)
        return;
    now = 0;
    while (!fetch(num))
        ui_note(STY_ERR, "Put FT's disk in drive A");
    now = num;
}

static uint8_t come(uint8_t num)
{
    uint8_t was = depth ? now : 0;

    ++depth;
    bring(num);
    return was;
}

static uint8_t back(uint8_t was, uint8_t got)
{
    --depth;
    bring(was);
    return got;
}

/* the entry points with one byte to give or none, by number */
typedef uint8_t (__fastcall__ *entry)(uint8_t arg);
#define DOORS(X) \
    X(1, ovl_pan_load) X(1, ovl_pan_enter) X(1, ovl_pan_leave) \
    X(2, ovl_ops_copy) X(2, ovl_ops_delete) \
    X(3, ovl_cmd_go) X(3, ovl_cmd_filter) X(3, ovl_cmd_tag) X(3, ovl_cmd_drives) \
    X(3, ovl_cmd_rename) X(3, ovl_cmd_mkdir) X(3, ovl_cmd_login) X(3, ovl_cmd_mode) \
    X(3, ovl_cmd_dest) X(3, ovl_cmd_sure) \
    X(4, ovl_bmk_pick) X(5, ovl_trm_run) X(7, ovl_hlp_show)
#define PROTO(num, fun) uint8_t __fastcall__ fun(uint8_t arg);
#define WHERE(num, fun) num,
#define WHICH(num, fun) fun,
#define COUNT(num, fun) N_ ## fun,
DOORS(PROTO)
static const uint8_t where[] = { DOORS(WHERE) };
static const entry which[] = { DOORS(WHICH) };
enum { DOORS(COUNT) N_ALL };

static uint8_t door(uint8_t num, uint8_t arg)
{
    uint8_t was = come(where[num]);

    return back(was, which[num](arg));
}

uint8_t pan_load(uint8_t pan)   { return door(N_ovl_pan_load, pan); }
uint8_t pan_enter(uint8_t pan)  { return door(N_ovl_pan_enter, pan); }
uint8_t pan_leave(uint8_t pan)  { return door(N_ovl_pan_leave, pan); }
void    ops_copy(uint8_t move)  { door(N_ovl_ops_copy, move); }
void    ops_delete(void)        { door(N_ovl_ops_delete, 0); }
void    cmd_go(void)            { door(N_ovl_cmd_go, 0); }
void    cmd_filter(void)        { door(N_ovl_cmd_filter, 0); }
void    cmd_tag(uint8_t how)    { door(N_ovl_cmd_tag, how); }
void    cmd_drives(void)        { door(N_ovl_cmd_drives, 0); }
void    cmd_rename(void)        { door(N_ovl_cmd_rename, 0); }
void    cmd_mkdir(void)         { door(N_ovl_cmd_mkdir, 0); }
uint8_t cmd_login(void)         { return door(N_ovl_cmd_login, 0); }
void    cmd_mode(void)          { door(N_ovl_cmd_mode, 0); }
uint8_t cmd_dest(uint8_t move)  { return door(N_ovl_cmd_dest, move); }
uint8_t cmd_sure(void)          { return door(N_ovl_cmd_sure, 0); }
void    bmk_pick(void)          { door(N_ovl_bmk_pick, 0); }
void    trm_run(void)           { door(N_ovl_trm_run, 0); }
void    hlp_show(void)          { door(N_ovl_hlp_show, 0); }

/* and those with more */
uint8_t ovl_bmk_choose(char *path);
uint8_t ovl_pan_set(uint8_t pan, const char *text);
void    ovl_pan_tag_mask(uint8_t pan, const char *mask, uint8_t how);
uint8_t ovl_pan_fill(uint8_t rem, const char *path, uint8_t lst);
uint8_t ovl_ops_one(uint8_t what, uint32_t size, uint8_t flags);
uint8_t ovl_ops_carry(uint8_t err, const char *title);
void    ovl_ops_show(const char *verb);
uint8_t ovl_ops_tree(uint8_t what, const char *title);
uint8_t ovl_loc_rename(const char *file, const char *name);
const char *ovl_ui_error(uint8_t err);

uint8_t bmk_choose(char *path)
{
    uint8_t was = come(4);

    return back(was, ovl_bmk_choose(path));
}

uint8_t pan_set(uint8_t pan, const char *text)
{
    uint8_t was = come(1);

    return back(was, ovl_pan_set(pan, text));
}

void pan_tag_mask(uint8_t pan, const char *mask, uint8_t how)
{
    uint8_t was = come(1);

    ovl_pan_tag_mask(pan, mask, how);
    back(was, 0);
}

uint8_t pan_fill(uint8_t rem, const char *path, uint8_t lst)
{
    uint8_t was = come(1);

    return back(was, ovl_pan_fill(rem, path, lst));
}

uint8_t ops_one(uint8_t what, uint32_t size, uint8_t flags)
{
    uint8_t was = come(2);

    return back(was, ovl_ops_one(what, size, flags));
}

uint8_t ops_carry(uint8_t err, const char *title)
{
    uint8_t was = come(2);

    return back(was, ovl_ops_carry(err, title));
}

void ops_show(const char *verb)
{
    uint8_t was = come(2);

    ovl_ops_show(verb);
    back(was, 0);
}

uint8_t ops_tree(uint8_t what, const char *title)
{
    uint8_t was = come(6);

    return back(was, ovl_ops_tree(what, title));
}

uint8_t loc_rename(const char *file, const char *name)
{
    uint8_t was = come(2);

    return back(was, ovl_loc_rename(file, name));
}

/* the words are copied out: their overlay may be gone when they are shown */
const char *ui_error(uint8_t err)
{
    static char text[40];
    uint8_t was = come(3);

    txt_copy(text, ovl_ui_error(err), sizeof(text) - 1);
    back(was, 0);
    return text;
}
