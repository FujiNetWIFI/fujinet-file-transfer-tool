/*
 * CP/M 2.2 as the local file system, through the BDOS: for every CP/M
 * build of the program (Heathkit H89, Coleco Adam). A place is a drive,
 * "A:"; there are no directories. Files are whole 128-byte records, so a
 * size is a count of those, and a file written here ends in ^Z up to the
 * end of its last record, as CP/M text does.
 */
#include "ft.h"

#define B_RESET   13            /* forget the drives: disks may have been changed */
#define B_SELECT  14
#define B_LOGIN   24            /* the drives the BDOS has taken up */
#define B_OPEN    15
#define B_CLOSE   16
#define B_FIRST   17
#define B_NEXT    18
#define B_DELETE  19
#define B_READ    20
#define B_WRITE   21
#define B_MAKE    22
#define B_RENAME  23
#define B_DRIVE   25
#define B_SETDMA  26

#define RECORD    128
#define CTRL_Z    0x1A

/* our own numbers for ft_oserr: the BDOS says little more than "no" */
#define E_NONE    1             /* no such file */
#define E_FULL    2             /* the disk is full */
#define E_DIR     3             /* the directory is full */
#define E_DRIVE   4             /* no such drive */

#ifndef CPM_FILES
#define CPM_FILES 256           /* names of one drive kept for a listing */
#endif

/* a drive's files, sorted, each with the records its extents add up to */
#ifdef MEM_HEAP                         /* room found at the start, up to CPM_FILES */
#include "mem.h"
#define dir  mem_dir
#define DIRS mem_dirs
#else
#define DIRS CPM_FILES
static struct {
    char     name[11];
    uint16_t recs;
} dir[CPM_FILES];
#endif
static uint16_t dir_count, dir_next;
static uint8_t dir_cut;                 /* there were more */

static uint8_t fcb[2][36];
static uint8_t part[2][RECORD];         /* a record being filled or handed out */
static uint8_t fill[2];                 /* bytes in it */
static uint8_t wrote[2];                /* the file is being written */
static uint8_t opened;                  /* files open now */
static uint8_t one[RECORD];             /* where the BDOS puts directory entries */
static uint8_t ask[36];
static char nam[11];

int cpm_bdos(int func, int arg);        /* bdos.asm */
/* is there such a drive, and safe to select? The machine's own: the BIOS decides what happens if not */
uint8_t cpm_drive_ok(uint8_t drive) __z88dk_fastcall;

static uint8_t oops(uint8_t code)
{
    ft_oserr = code;
    ft_errfar = 0;
    return FT_E_IO;
}

/* "A:NAME.EXT" (or with * and ?) into an FCB; 0 when it cannot be one */
static uint8_t to_fcb(uint8_t *into, const char *file)
{
    uint8_t pos = 1;
    uint8_t chr;

    memset(into, 0, 36);
    memset(into + 1, ' ', 11);
    chr = txt_upper((uint8_t) file[0]);
    if (chr < 'A' || chr > 'P' || file[1] != ':')
        return 0;
    into[0] = (uint8_t) (chr - 'A' + 1);
    for (file += 2; (chr = txt_upper((uint8_t) *file)) != 0; ++file) {
        if (chr == '.') {
            if (pos > 9)
                return 0;
            pos = 9;
        } else if (chr == '*') {
            while (pos != 9 && pos != 12)
                into[pos++] = '?';
        } else {
            if (pos == 9 && file[-1] != '.')
                return 0;               /* more than eight before the period */
            if (pos > 11 || chr <= ' ')
                return 0;
            into[pos++] = chr;
        }
    }
    return 1;
}

uint8_t loc_list_open(const char *path)
{
    const uint8_t *ent;
    uint16_t recs, low, high, mid;
    int16_t cmp;
    uint8_t code, pos, was;

    dir_count = dir_next = 0;
    dir_cut = 0;
    if (!to_fcb(ask, path) || !cpm_drive_ok((uint8_t) (ask[0] - 1)))
        return oops(E_DRIVE);
    /*
     * The drive is selected, as the CCP does for DIR, and searched as the
     * current one: a search that has to log the drive in itself finds one
     * file and stops (Heath CP/M 2.2.04, on a drive's first use). Its disk
     * may have been changed, so the drives are all forgotten first: the
     * reset of one (37) is no use when it is the current one, which a
     * select leaves as it is, not logged in and then read-only.
     */
    was = (uint8_t) cpm_bdos(B_DRIVE, 0);
    if (!opened)
        cpm_bdos(B_RESET, 0);
    cpm_bdos(B_SELECT, ask[0] - 1);
    memset(ask, '?', 13);
    ask[0] = 0;                         /* every extent of every file, on this drive */
    cpm_bdos(B_SETDMA, (int) one);
    for (code = (uint8_t) cpm_bdos(B_FIRST, (int) ask); code < 4;
         code = (uint8_t) cpm_bdos(B_NEXT, (int) ask)) {
        ent = one + ((uint16_t) code << 5);
        for (pos = 0; pos < 11; ++pos)
            nam[pos] = (char) (ent[pos + 1] & 0x7F);    /* less the attribute bits */
        recs = ((((uint16_t) (ent[14] & 0x3F) << 5) | (ent[12] & 0x1F)) << 7) + ent[15];
        /* where the name is in the list, or belongs */
        low = 0;
        high = dir_count;
        cmp = 1;
        while (low < high) {
            mid = (low + high) >> 1;
            cmp = memcmp(nam, dir[mid].name, 11);
            if (!cmp) {
                low = mid;
                break;
            }
            if (cmp < 0)
                high = mid;
            else
                low = mid + 1;
        }
        if (!cmp) {
            if (recs > dir[low].recs)
                dir[low].recs = recs;
        } else if (dir_count < DIRS) {
            memmove(&dir[low + 1], &dir[low], (dir_count - low) * sizeof(dir[0]));
            memcpy(dir[low].name, nam, 11);
            dir[low].recs = recs;
            ++dir_count;
        } else {
            dir_cut = 1;
        }
    }
    cpm_bdos(B_SELECT, was);
    return FT_OK;
}

uint8_t loc_list_next(void)
{
    const char *name;
    uint8_t pos, len = 0;

    if (dir_next >= dir_count)
        return dir_cut ? FT_E_FULL : FT_EOF;
    name = dir[dir_next].name;
    for (pos = 0; pos < 11; ++pos) {
        if (pos == 8 && name[8] != ' ')
            rec.name[len++] = '.';
        if (name[pos] != ' ')
            rec.name[len++] = name[pos];
    }
    rec.name[len] = 0;
    rec.len = len;
    rec.flags = REC_SIZE;
    rec.size = (uint32_t) dir[dir_next].recs << 7;
    ++dir_next;
    return FT_OK;
}

void loc_list_close(void)
{
}

/*
 * A drive (1 for A:) about to be used by a file's name alone: if the BDOS
 * has not taken it up yet, it is selected once here and the old drive
 * selected back, for the reason loc_list_open gives.
 */
void cpm_take_up(uint8_t drive)
{
    uint16_t bit = 1;
    uint8_t was;

    for (was = drive; --was; )
        bit <<= 1;
    if ((uint16_t) cpm_bdos(B_LOGIN, 0) & bit)
        return;
    was = (uint8_t) cpm_bdos(B_DRIVE, 0);
    cpm_bdos(B_SELECT, drive - 1);
    cpm_bdos(B_SELECT, was);
}

uint8_t loc_open(uint8_t hnd, const char *file, uint8_t mode)
{
    if (!to_fcb(fcb[hnd], file))
        return FT_E_NAME;
    cpm_take_up(fcb[hnd][0]);
    fill[hnd] = 0;
    wrote[hnd] = mode != FM_READ;
    if (mode == FM_READ) {
        if ((uint8_t) cpm_bdos(B_OPEN, (int) fcb[hnd]) > 3)
            return oops(E_NONE);
    } else {
        cpm_bdos(B_DELETE, (int) fcb[hnd]);
        fcb[hnd][12] = fcb[hnd][32] = 0;
        if ((uint8_t) cpm_bdos(B_MAKE, (int) fcb[hnd]) > 3)
            return oops(E_DIR);
    }
    ++opened;
    return FT_OK;
}

/* whole records go straight to the caller; a part of one waits in between */
int16_t loc_read(uint8_t hnd, uint8_t *buf, uint16_t len)
{
    uint16_t done = 0;
    uint8_t take;

    while (len) {
        if (fill[hnd]) {
            take = len < fill[hnd] ? (uint8_t) len : fill[hnd];
            memcpy(buf, part[hnd] + RECORD - fill[hnd], take);
            fill[hnd] = (uint8_t) (fill[hnd] - take);
        } else if (len >= RECORD) {
            cpm_bdos(B_SETDMA, (int) buf);
            if (cpm_bdos(B_READ, (int) fcb[hnd]) & 0xFF)
                break;
            take = RECORD;
        } else {
            cpm_bdos(B_SETDMA, (int) part[hnd]);
            if (cpm_bdos(B_READ, (int) fcb[hnd]) & 0xFF)
                break;
            fill[hnd] = RECORD;
            continue;
        }
        buf += take;
        done += take;
        len -= take;
    }
    return (int16_t) done;
}

static uint8_t put_record(uint8_t hnd, const uint8_t *from)
{
    cpm_bdos(B_SETDMA, (int) from);
    return (cpm_bdos(B_WRITE, (int) fcb[hnd]) & 0xFF) ? FT_E_SPACE : FT_OK;
}

uint8_t loc_write(uint8_t hnd, const uint8_t *buf, uint16_t len)
{
    uint8_t take;

    while (len) {
        if (!fill[hnd] && len >= RECORD) {
            if (put_record(hnd, buf) != FT_OK)
                return FT_E_SPACE;
            take = RECORD;
        } else {
            take = (uint8_t) (RECORD - fill[hnd]);
            if (len < take)
                take = (uint8_t) len;
            memcpy(part[hnd] + fill[hnd], buf, take);
            fill[hnd] = (uint8_t) (fill[hnd] + take);
            if (fill[hnd] == RECORD) {
                fill[hnd] = 0;
                if (put_record(hnd, part[hnd]) != FT_OK)
                    return FT_E_SPACE;
            }
        }
        buf += take;
        len -= take;
    }
    return FT_OK;
}

uint8_t loc_close(uint8_t hnd)
{
    uint8_t err = FT_OK;

    if (wrote[hnd] && fill[hnd]) {
        memset(part[hnd] + fill[hnd], CTRL_Z, RECORD - fill[hnd]);
        err = put_record(hnd, part[hnd]);
    }
    fill[hnd] = 0;
    if (opened)
        --opened;
    if ((uint8_t) cpm_bdos(B_CLOSE, (int) fcb[hnd]) > 3 && wrote[hnd])
        return oops(E_FULL);
    return err;
}

uint8_t loc_delete(const char *file)
{
    if (!to_fcb(ask, file))
        return FT_E_NAME;
    cpm_take_up(ask[0]);
    return (uint8_t) cpm_bdos(B_DELETE, (int) ask) > 3 ? oops(E_NONE) : FT_OK;
}

/* the new name goes in the second half of the FCB the old one is in */
uint8_t loc_rename(const char *file, const char *name)
{
    static char full[20];

    if (!to_fcb(ask, file) || strlen(name) > 12)
        return FT_E_NAME;
    full[0] = file[0];
    full[1] = ':';
    strcpy(full + 2, name);
    if (!to_fcb(one, full))
        return FT_E_NAME;
    memcpy(ask + 16, one, 16);
    ask[16] = 0;
    cpm_take_up(ask[0]);
    return (uint8_t) cpm_bdos(B_RENAME, (int) ask) > 3 ? oops(E_NONE) : FT_OK;
}

uint8_t loc_mkdir(const char *path)
{
    (void) path;
    return FT_E_UNSUP;
}

uint8_t loc_rmdir(const char *path)
{
    (void) path;
    return FT_E_UNSUP;
}

uint8_t loc_caps(const char *path)
{
    (void) path;
    return FS_RENAME;
}

uint8_t loc_root(const char *path)
{
    (void) path;
    return 2;                           /* "A:" */
}

char loc_sep(const char *path)
{
    (void) path;
    return ':';
}

void loc_fit(char *name)
{
    txt_fit83(name, 0);
}

/* tidy a typed path: a drive that is there, in capitals, and a mask if any */
uint8_t loc_fix(char *path)
{
    uint8_t pos;

    path[0] = (char) txt_upper((uint8_t) path[0]);
    if (path[0] < 'A' || path[0] > 'P' || path[1] != ':' ||
        !cpm_drive_ok((uint8_t) (path[0] - 'A')))
        return FT_E_NAME;
    for (pos = 2; path[pos]; ++pos)
        path[pos] = (char) txt_upper((uint8_t) path[pos]);
    return FT_OK;
}

uint8_t loc_home(char *path)
{
    path[0] = (char) ('A' + (cpm_bdos(B_DRIVE, 0) & 15));
    path[1] = ':';
    path[2] = 0;
    return FT_OK;
}

uint8_t loc_drive(uint8_t idx, char *path)
{
    uint8_t drive;

    for (drive = 0; drive < 16; ++drive) {
        if (!cpm_drive_ok(drive) || idx--)
            continue;
        path[0] = (char) ('A' + drive);
        path[1] = ':';
        path[2] = 0;
        return FT_OK;
    }
    return FT_EOF;
}

const char *loc_error(void)
{
    switch (ft_oserr) {
    case E_NONE:  return "File not found";
    case E_FULL:  return "Disk full";
    case E_DIR:   return "Directory full";
    case E_DRIVE: return "No such drive";
    }
    return 0;
}
