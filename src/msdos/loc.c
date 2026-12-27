/*
 * DOS's own disks: "C:\DIR\" and a name. A directory is read whole, as far
 * as memory allows, and handed out sorted: directories first, then by
 * name. A drive with no disk in it fails the call instead of asking
 * "Abort, Retry, Ignore?" over the screen.
 */
#include <dos.h>
#include <i86.h>
#include <direct.h>
#include <io.h>
#include <fcntl.h>
#include <malloc.h>
#include <stdlib.h>
#include <errno.h>
#include <stdio.h>
#include "ft.h"

#define DRIVE_NOT_READY 21

typedef struct {
    char     name[13];
    uint8_t  attr;
    uint16_t date, time;
    uint32_t size;
} entry;

static entry far *list;                 /* the directory, sorted */
static unsigned held, next, room;
static struct find_t found;
static uint8_t more;                    /* entries past what the list holds */
static int files[2];
static char path[80];

extern unsigned char fuji_slot[26];     /* scr.c: drives that are FUJINET.SYS's */

static uint8_t oops(unsigned code)
{
    ft_oserr = (uint8_t) code;
    ft_errfar = 0;
    return FT_E_IO;
}

static int __far crit(unsigned deverr, unsigned errcode, unsigned __far *devhdr)
{
    (void) deverr;
    (void) errcode;
    (void) devhdr;
    scr_spoilt = 1;                     /* FUJINET.SYS says what went wrong on the screen */
    _hardretn(DRIVE_NOT_READY);
    return 0;
}

static void ready(void)
{
    static uint8_t done;

    if (!done) {
        _harderr(crit);
        done = 1;
    }
}

/* directories before files, then by name */
static int before(const entry far *one, const entry far *two)
{
    uint8_t dir1 = one->attr & _A_SUBDIR, dir2 = two->attr & _A_SUBDIR;

    if (dir1 != dir2)
        return dir1 != 0;
    return _fstrcmp(one->name, two->name) < 0;
}

static void sort(void)
{
    entry tmp;
    unsigned gap, idx, pos;

    for (gap = held / 2; gap; gap /= 2)
        for (idx = gap; idx < held; ++idx) {
            _fmemcpy(&tmp, &list[idx], sizeof(tmp));
            for (pos = idx; pos >= gap && before(&tmp, &list[pos - gap]); pos -= gap)
                _fmemcpy(&list[pos], &list[pos - gap], sizeof(tmp));
            _fmemcpy(&list[pos], &tmp, sizeof(tmp));
        }
}

uint8_t loc_list_open(const char *dir)
{
    unsigned err;

    ready();
    if (strlen(dir) > sizeof(path) - 5)
        return FT_E_NAME;
    strcpy(path, dir);
    strcat(path, "*.*");
    if (!list) {
        for (room = 1500; room >= 100 && !list; room /= 2)
            list = _fmalloc((size_t) room * sizeof(entry));
        if (!list)
            room = 0;
        else
            room *= 2;
    }
    held = next = 0;
    more = 0;
    err = _dos_findfirst(path, _A_SUBDIR | _A_RDONLY | _A_HIDDEN | _A_SYSTEM, &found);
    while (!err) {
        if (found.name[0] != '.') {
            if (held == room) {
                more = 1;               /* the rest come as DOS has them */
                break;
            }
            _fmemcpy(list[held].name, found.name, 13);
            list[held].attr = found.attrib;
            list[held].date = found.wr_date;
            list[held].time = found.wr_time;
            list[held].size = found.size;
            ++held;
        }
        err = _dos_findnext(&found);
    }
    if (err && err != 18 && err != 2 && !(err == 3 && held))
        return oops(err);               /* 18: no more files */
    sort();
    return FT_OK;
}

uint8_t loc_list_next(void)
{
    unsigned err;

    if (next < held) {
        _fmemcpy(rec.name, list[next].name, 13);
        rec.flags = REC_SIZE | REC_DATE;
        rec.size = list[next].size;
        rec.date = list[next].date;
        rec.time = list[next].time;
        if (list[next].attr & _A_SUBDIR) {
            rec.flags = REC_DIR | REC_DATE;
            rec.size = 0;
        }
        if (list[next].attr & _A_RDONLY)
            rec.flags |= REC_LOCK;
        ++next;
    } else if (more) {
        for (;;) {
            if (found.name[0] != '.')
                break;
            if (_dos_findnext(&found)) {
                more = 0;
                return FT_EOF;
            }
        }
        strcpy(rec.name, found.name);
        rec.flags = (found.attrib & _A_SUBDIR) ? REC_DIR | REC_DATE : REC_SIZE | REC_DATE;
        rec.size = (found.attrib & _A_SUBDIR) ? 0 : found.size;
        rec.date = found.wr_date;
        rec.time = found.wr_time;
        err = _dos_findnext(&found);
        if (err)
            more = 0;
    } else {
        return FT_EOF;
    }
    rec.len = (uint8_t) strlen(rec.name);
    return FT_OK;
}

void loc_list_close(void)
{
}

uint8_t loc_open(uint8_t hnd, const char *file, uint8_t mode)
{
    unsigned err;

    ready();
    if (mode == FM_READ)
        err = _dos_open(file, O_RDONLY, &files[hnd]);
    else
        err = _dos_creat(file, _A_NORMAL, &files[hnd]);
    return err ? oops(err) : FT_OK;
}

int16_t loc_read(uint8_t hnd, uint8_t *buf, uint16_t len)
{
    unsigned got;
    unsigned err = _dos_read(files[hnd], buf, len, &got);

    if (err) {
        oops(err);
        return -1;
    }
    return (int16_t) got;
}

uint8_t loc_write(uint8_t hnd, const uint8_t *buf, uint16_t len)
{
    unsigned put;
    unsigned err = _dos_write(files[hnd], buf, len, &put);

    if (err)
        return oops(err);
    return put == len ? FT_OK : FT_E_SPACE;
}

uint8_t loc_close(uint8_t hnd)
{
    unsigned err = _dos_close(files[hnd]);

    return err ? oops(err) : FT_OK;
}

uint8_t loc_delete(const char *file)
{
    ready();
    return unlink(file) ? oops(_doserrno) : FT_OK;
}

uint8_t loc_rename(const char *file, const char *name)
{
    const char *cut = strrchr(file, '\\');
    size_t len = cut ? (size_t) (cut - file) + 1 : 0;

    if (len + strlen(name) > sizeof(path) - 1)
        return FT_E_NAME;
    memcpy(path, file, len);
    strcpy(path + len, name);
    return rename(file, path) ? oops(_doserrno) : FT_OK;
}

uint8_t loc_mkdir(const char *dir)
{
    ready();
    return mkdir(dir) ? oops(_doserrno) : FT_OK;
}

uint8_t loc_rmdir(const char *dir)
{
    return rmdir(dir) ? oops(_doserrno) : FT_OK;
}

uint8_t loc_caps(const char *dir)
{
    (void) dir;
    return FS_DIRS | FS_MKDIR | FS_RENAME;
}

uint8_t loc_root(const char *dir)
{
    (void) dir;
    return 3;                           /* "C:\" */
}

char loc_sep(const char *dir)
{
    (void) dir;
    return '\\';
}

void loc_fit(char *name)
{
    txt_fit83(name, 1);
}

/*
 * Tidy a typed path: capitals, '/' as '\', "C:" and "C:DIR" taken from the
 * drive's root, a directory ending in '\'.
 */
uint8_t loc_fix(char *dir)
{
    char *out = path;
    uint8_t pos = 2;
    char chr;

    chr = (char) txt_upper((uint8_t) dir[0]);
    if (chr < 'A' || chr > 'Z' || dir[1] != ':')
        return FT_E_NAME;
    *out++ = chr;
    *out++ = ':';
    *out++ = '\\';
    if (dir[pos] == '\\' || dir[pos] == '/')
        ++pos;
    while ((chr = dir[pos++]) != 0) {
        if (out - path > 70)
            return FT_E_NAME;
        *out++ = chr == '/' ? '\\' : (char) txt_upper((uint8_t) chr);
    }
    *out = 0;
    if (out[-1] != '\\' && !wld_has(path + 3)) {
        *out++ = '\\';
        *out = 0;
    }
    strcpy(dir, path);
    return FT_OK;
}

/* the directory the program was started in */
uint8_t loc_home(char *dir)
{
    uint8_t len;

    if (!getcwd(dir, 64))
        strcpy(dir, "C:\\");
    len = (uint8_t) strlen(dir);
    if (dir[len - 1] != '\\') {
        dir[len] = '\\';
        dir[len + 1] = 0;
    }
    return FT_OK;
}

/*
 * The idx-th drive: every letter DOS has, but B: only when the machine has
 * two floppy drives (with one, DOS would ask for a disk change). A drive
 * is not tried first: one of FUJINET.SYS's with nothing mounted answers
 * only after the driver has said so, at length, across the screen. Those
 * are named for what they are instead.
 */
uint8_t loc_drive(uint8_t idx, char *dir)
{
    unsigned drive, now, total;
    uint8_t floppies = (uint8_t) (((*(unsigned far *) MK_FP(0x40, 0x10)) >> 6) & 3) + 1;

    _dos_getdrive(&now);
    _dos_setdrive(now, &total);
    for (drive = 1; drive <= total && drive <= 26; ++drive) {
        if (drive == 2 && floppies < 2)
            continue;
        if (!idx--) {
            dir[0] = (char) ('A' + drive - 1);
            dir[1] = ':';
            dir[2] = '\\';
            dir[3] = 0;
            if (fuji_slot[drive - 1]) {         /* the picker shows what follows a tab */
                strcpy(dir + 3, "\tFujiNet slot 0");
                dir[3] = CH_TAB;
                dir[17] = (char) ('0' + fuji_slot[drive - 1]);
            }
            return FT_OK;
        }
    }
    return FT_EOF;
}

const char *loc_error(void)
{
    switch (ft_oserr) {
    case 2:  return "File not found";
    case 3:  return "Path not found";
    case 4:  return "Too many open files";
    case 5:  return "Access denied";
    case 15: return "No such drive";
    case 16: return "Directory is in use";
    case 19: return "Disk is write protected";
    case DRIVE_NOT_READY: return "Drive not ready";
    }
    return 0;
}
