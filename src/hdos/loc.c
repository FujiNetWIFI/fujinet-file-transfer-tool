/*
 * HDOS 2.0 as the local file system, through its system calls. A place
 * is a device and unit, "SY0:"; there are no directories. Files are whole
 * 256-byte sectors, so a size is a count of those, and a file written
 * here is filled out with NULs, as HDOS text is.
 *
 * The directory is the file DIRECT.SYS: blocks of 512 bytes, 22 entries
 * of 23 bytes in each. An entry has the file's first and last group and
 * how many sectors of the last are used; GRT.SYS, one sector, chains the
 * groups, and so gives a file's length in groups.
 */
#include "ft.h"

uint8_t hd_call(uint8_t func) __z88dk_fastcall;         /* con.asm */
extern uint8_t  hd_a;
extern uint16_t hd_bc, hd_de, hd_hl;

#define SC_READ   0x04          /* A = channel, DE -> buffer, BC = bytes */
#define SC_WRITE  0x05
#define SC_OPENR  0x22          /* A = channel, HL -> name, DE -> defaults */
#define SC_OPENW  0x23
#define SC_CLOSE  0x26
#define SC_DELETE 0x28          /* HL -> name, DE -> defaults */
#define SC_RENAME 0x29          /* HL -> name, DE -> defaults, BC -> new name */

#define SECTOR    256
#define EC_EOF    1
#define CH_DIR    2             /* the channel directories are read on */

#define DIR_SIZE  23            /* a directory entry */
#define DIR_BLOCK 22            /* of them in a block */
#define D_EXT     8
#define D_FLAGS   14
#define D_FGN     16            /* first group, last group, sectors used of it */
#define D_LGN     17
#define D_LSI     18
#define D_ALD     21            /* date last written */
#define DF_EMPTY  0xFF          /* in the name's first byte: a free entry */
#define DF_CLEAR  0xFE          /* a free entry, and none in use after it */
#define DIF_LOCK  0xE0          /* system, locked or write-protected */

static const char defaults[6] = { 'S', 'Y', '0', 0, 0, 0 };

static uint8_t block[512];              /* a block of the directory */
static uint8_t groups[SECTOR];          /* GRT.SYS */
static uint8_t spg;                     /* the disk's sectors a group */
static uint8_t dpos;                    /* the entry to look at next */

/* the directory's own entry, and the two tables': name and extension, NUL filled */
static const char own[33] = {
    'D', 'I', 'R', 'E', 'C', 'T', 0, 0, 'S', 'Y', 'S',
    'G', 'R', 'T', 0, 0, 0, 0, 0, 'S', 'Y', 'S',
    'R', 'G', 'T', 0, 0, 0, 0, 0, 'S', 'Y', 'S'
};
static uint8_t dopen, dend;
static char spec[20];

static uint8_t part[2][SECTOR];         /* a sector being filled or handed out */
static uint16_t fill[2];
static uint8_t wrote[2];

static uint8_t oops(uint8_t code)
{
    ft_oserr = code;
    ft_errfar = 0;
    return FT_E_IO;
}

static uint8_t open_on(uint8_t chan, const char *name, uint8_t func)
{
    hd_a = chan;
    hd_hl = (uint16_t) name;
    hd_de = (uint16_t) defaults;
    return hd_call(func);
}

static uint8_t shut(uint8_t chan)
{
    hd_a = chan;
    return hd_call(SC_CLOSE);
}

/* len bytes, whole sectors, to or from buf; HDOS's error number */
static uint8_t move(uint8_t chan, uint8_t func, const uint8_t *buf, uint16_t len)
{
    hd_a = chan;
    hd_de = (uint16_t) buf;
    hd_bc = len;
    return hd_call(func);
}

/* "SY0:" and a system file's name into spec */
static void system_file(const char *path, const char *name)
{
    memcpy(spec, path, 4);
    strcpy(spec + 4, name);
}

/* how many groups a file's chain has, from its entry */
static uint8_t chain(const uint8_t *ent)
{
    uint8_t group = ent[D_FGN];
    uint8_t final = ent[D_LGN];         /* (zsdcc loses its place reading this in the loop) */
    uint8_t count = 1;

    while (group != final && group && count < 255) {
        group = groups[group];
        ++count;
    }
    return count;
}

/*
 * A disk's sectors a group are in its label, which is no file. They are
 * worked out from the directory instead: DIRECT.SYS is read through once,
 * for its length and for its own entry, whose chain of groups holds that
 * many sectors.
 */
uint8_t loc_list_open(const char *path)
{
    const uint8_t *ent;
    uint16_t sectors = 0;
    uint8_t code, pos, count = 0, last = 0;

    dopen = dend = 0;
    spg = 2;
    if (strlen(path) < 4)
        return FT_E_NAME;
    system_file(path, "GRT.SYS");
    code = open_on(CH_DIR, spec, SC_OPENR);
    if (!code) {
        code = move(CH_DIR, SC_READ, groups, SECTOR);
        shut(CH_DIR);
    }
    if (code)
        return oops(code);
    system_file(path, "DIRECT.SYS");
    code = open_on(CH_DIR, spec, SC_OPENR);
    if (code)
        return oops(code);
    while (!move(CH_DIR, SC_READ, block, sizeof(block))) {
        sectors += 2;
        for (pos = 0; pos < DIR_BLOCK; ++pos) {
            ent = block + (uint16_t) pos * DIR_SIZE;
            if (!memcmp(ent, own, 11)) {
                count = chain(ent);
                last = ent[D_LSI];
            }
        }
    }
    shut(CH_DIR);
    if (count > 1 && sectors > last)
        spg = (uint8_t) ((sectors - last) / (uint8_t) (count - 1));
    code = open_on(CH_DIR, spec, SC_OPENR);
    if (code)
        return oops(code);
    dopen = 1;
    dpos = DIR_BLOCK;                   /* nothing read yet */
    return FT_OK;
}

uint8_t loc_list_next(void)
{
    const uint8_t *ent;
    uint16_t when, sectors;
    uint8_t len, pos;

    if (!dopen || dend)
        return FT_EOF;
    for (;;) {
        if (dpos == DIR_BLOCK) {
            if (move(CH_DIR, SC_READ, block, sizeof(block)))
                return FT_EOF;
            dpos = 0;
        }
        ent = block + (uint16_t) dpos * DIR_SIZE;
        ++dpos;
        if (ent[0] == DF_CLEAR) {
            dend = 1;
            return FT_EOF;
        }
        /* (not the three files that are the disk's own bookkeeping) */
        if (ent[0] != DF_EMPTY && ent[0] && memcmp(ent, own, 11) &&
            memcmp(ent, own + 11, 11) && memcmp(ent, own + 22, 11))
            break;
    }
    len = 0;
    for (pos = 0; pos < 8 && ent[pos]; ++pos)
        rec.name[len++] = (char) ent[pos];
    if (ent[D_EXT]) {
        rec.name[len++] = '.';
        for (pos = D_EXT; pos < D_EXT + 3 && ent[pos]; ++pos)
            rec.name[len++] = (char) ent[pos];
    }
    rec.name[len] = 0;
    rec.len = len;
    rec.flags = REC_SIZE;
    if (ent[D_FLAGS] & DIF_LOCK)
        rec.flags |= REC_LOCK;
    /* whole groups up to the last, then the sectors used of the last */
    sectors = (uint16_t) (chain(ent) - 1) * spg + ent[D_LSI];
    rec.size = (uint32_t) sectors << 8;
    /* written: day, month, year from 1970, packed as DOS packs from 1980 */
    when = ent[D_ALD] | ((uint16_t) ent[D_ALD + 1] << 8);
    if (when >= (10u << 9)) {
        rec.date = (uint16_t) (when - (10u << 9));
        rec.time = 0;
        rec.flags |= REC_DATE;
    }
    return FT_OK;
}

void loc_list_close(void)
{
    if (dopen)
        shut(CH_DIR);
    dopen = 0;
}

uint8_t loc_open(uint8_t hnd, const char *file, uint8_t mode)
{
    uint8_t code = open_on(hnd, file, mode == FM_READ ? SC_OPENR : SC_OPENW);

    fill[hnd] = 0;
    wrote[hnd] = mode != FM_READ;
    return code ? oops(code) : FT_OK;
}

/* whole sectors go straight to the caller; a part of one waits in between */
int16_t loc_read(uint8_t hnd, uint8_t *buf, uint16_t len)
{
    uint16_t done = 0;
    uint16_t take;
    uint8_t code;

    while (len) {
        if (fill[hnd]) {
            take = len < fill[hnd] ? len : fill[hnd];
            memcpy(buf, part[hnd] + SECTOR - fill[hnd], take);
            fill[hnd] -= take;
        } else if (len >= SECTOR) {
            code = move(hnd, SC_READ, buf, SECTOR);
            if (code) {
                if (code != EC_EOF && !done) {
                    oops(code);
                    return -1;
                }
                break;
            }
            take = SECTOR;
        } else {
            code = move(hnd, SC_READ, part[hnd], SECTOR);
            if (code) {
                if (code != EC_EOF && !done) {
                    oops(code);
                    return -1;
                }
                break;
            }
            fill[hnd] = SECTOR;
            continue;
        }
        buf += take;
        done += take;
        len -= take;
    }
    return (int16_t) done;
}

uint8_t loc_write(uint8_t hnd, const uint8_t *buf, uint16_t len)
{
    uint16_t take;
    uint8_t code;

    while (len) {
        if (!fill[hnd] && len >= SECTOR) {
            code = move(hnd, SC_WRITE, buf, SECTOR);
            take = SECTOR;
        } else {
            take = SECTOR - fill[hnd];
            if (len < take)
                take = len;
            memcpy(part[hnd] + fill[hnd], buf, take);
            fill[hnd] += take;
            code = 0;
            if (fill[hnd] == SECTOR) {
                fill[hnd] = 0;
                code = move(hnd, SC_WRITE, part[hnd], SECTOR);
            }
        }
        if (code)
            return oops(code);
        buf += take;
        len -= take;
    }
    return FT_OK;
}

uint8_t loc_close(uint8_t hnd)
{
    uint8_t code = 0;

    if (wrote[hnd] && fill[hnd]) {
        memset(part[hnd] + fill[hnd], 0, SECTOR - fill[hnd]);
        code = move(hnd, SC_WRITE, part[hnd], SECTOR);
    }
    fill[hnd] = 0;
    if (!code)
        code = shut(hnd);
    else
        shut(hnd);
    return code ? oops(code) : FT_OK;
}

uint8_t loc_delete(const char *file)
{
    uint8_t code;

    hd_hl = (uint16_t) file;
    hd_de = (uint16_t) defaults;
    code = hd_call(SC_DELETE);
    return code ? oops(code) : FT_OK;
}

uint8_t loc_rename(const char *file, const char *name)
{
    uint8_t code;

    hd_hl = (uint16_t) file;
    hd_de = (uint16_t) defaults;
    hd_bc = (uint16_t) name;
    code = hd_call(SC_RENAME);
    return code ? oops(code) : FT_OK;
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
    return 4;                           /* "SY0:" */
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

/* tidy a typed path: a device and unit, "sy1:", in capitals */
uint8_t loc_fix(char *path)
{
    uint8_t pos;

    for (pos = 0; path[pos]; ++pos)
        path[pos] = (char) txt_upper((uint8_t) path[pos]);
    if (pos < 4 || path[3] != ':' || path[2] < '0' || path[2] > '7' ||
        path[0] < 'A' || path[0] > 'Z' || path[1] < 'A' || path[1] > 'Z')
        return FT_E_NAME;
    return FT_OK;
}

uint8_t loc_home(char *path)
{
    strcpy(path, "SY0:");
    return FT_OK;
}

/*
 * The program's stack comes down from HDOS_TOP, the most HDOS leaves a
 * program once the FujiNet's driver is loaded. With more drivers in, HDOS
 * has less to give, and would write over the stack: 0 then, and the
 * program says so and stops (scr.c).
 */
uint8_t hdos_room(void)
{
    return (uint16_t) (*(uint16_t *) 0x20D0 - *(uint16_t *) 0x20D4) >= HDOS_TOP;
}

/* the idx-th device with a disk mounted: its directory can be opened */
uint8_t loc_drive(uint8_t idx, char *path)
{
    static const char names[] = "SY0SY1SY2DK0DK1DK2FN0FN1FN2FN3";
    uint8_t num;

    for (num = 0; num < sizeof(names) / 3; ++num) {
        memcpy(path, names + num * 3, 3);
        path[3] = ':';
        path[4] = 0;
        system_file(path, "DIRECT.SYS");
        if (open_on(CH_DIR, spec, SC_OPENR))
            continue;
        shut(CH_DIR);
        if (!idx--)
            return FT_OK;
    }
    return FT_EOF;
}

const char *loc_error(void)
{
    switch (ft_oserr) {
    case 6:  case 13: case 27: return "No such device";
    case 7:  return "Not a file name here";
    case 11: case 25: return "File is in use";
    case 12: return "File not found";
    case 15: return "Directory full";
    case 18: return "Read failure";
    case 19: return "Write failure";
    case 20: case 21: case 24: return "Write protected";
    case 30: case 34: return "No disk mounted there";
    case 2:  return "Disk full";
    }
    return 0;
}
