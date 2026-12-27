/*
 * Overlay 2: the files of an OS-65D disk (see loc.c, ovl.c). A file is
 * written as BASIC's PUT does, one sector of eight pages a track (the last
 * as short as its bytes allow, to a page), on the longest run of tracks no
 * directory entry has. A copy's block, XFER_BUF, is such a sector.
 */
#pragma code-name ("OVERLAY2")
#pragma rodata-name ("OVERLAY2")
#include "ft.h"
#include "osi.h"
#include "loc.h"

#if XFER_BUF != 2048
#error a block is a sector of eight pages
#endif

static struct {
    uint8_t drive;
    uint8_t writes;
    uint8_t bad;
    uint8_t first, next, last;          /* tracks; last: the last one it may use */
    char    name[6];
} file[2];

/* path's name, six letters filled with blanks */
static uint8_t to_name(char *out, const char *name)
{
    uint8_t len = (uint8_t) strlen(name);

    if (!len || len > 6)
        return FT_E_NAME;
    memset(out, ' ', 6);
    memcpy(out, name, len);
    return FT_OK;
}

/* the entry called name, or a free one ("######"); 0 when there is none */
static uint8_t *find(const char *name)
{
    uint8_t *ent = ft_iobuf;
    uint8_t left;

    for (left = DIR_SLOTS; left; --left, ent += 8)
        if (!memcmp(ent, name, 6))
            return ent;
    return 0;
}

static const char empty[] = "######";

/* one track of dir_drive's disk, as trk_count and the rest say, from dest */
static uint8_t put_track(uint8_t track, uint8_t *dest)
{
    trk_drive(dir_drive);
    if (trk_seek(track))
        return loc_oops(E_NODISK);
    if (trk_wprot())
        return loc_oops(E_WPROT);
    trk_bcd = loc_bcd(track);
    trk_dest = dest;
    trk_write();
    return FT_OK;
}

/* the directory (loc_dir with all) back onto its track */
static uint8_t put_dir(void)
{
    uint8_t err = put_track(DIR_TRACK, ft_iobuf);

    trk_off();
    return err;
}

/* the longest run of tracks no entry has into file[hnd] */
static uint8_t find_room(uint8_t hnd)
{
    static uint8_t used[LAST_TRACK + 2];
    const uint8_t *ent = ft_iobuf;
    uint8_t left, track, from, best = 0;

    memset(used, 0, sizeof(used));
    used[0] = used[DIR_TRACK] = used[LAST_TRACK + 1] = 1;
    for (left = DIR_SLOTS; left; --left, ent += 8) {
        if (ent[0] == '#')
            continue;
        from = loc_unbcd(ent[7]);
        for (track = loc_unbcd(ent[6]); track <= from && track <= LAST_TRACK; ++track)
            used[track] = 1;
    }
    for (track = 0; track <= LAST_TRACK; ++track) {
        if (used[track])
            continue;
        for (from = track; !used[track]; ++track)
            ;
        if (track - from > best) {
            best = (uint8_t) (track - from);
            file[hnd].first = file[hnd].next = from;
            file[hnd].last = (uint8_t) (track - 1);
        }
    }
    return best ? FT_OK : FT_E_SPACE;
}

uint8_t loc_open(uint8_t hnd, const char *path, uint8_t mode)
{
    uint8_t *ent;
    uint8_t err;

    file[hnd].writes = 0;
    err = to_name(file[hnd].name, path + 2);
    if (err == FT_OK)
        err = loc_dir(path, mode != FM_READ);
    if (err != FT_OK)
        return err;
    file[hnd].drive = dir_drive;
    ent = find(file[hnd].name);
    if (mode == FM_READ) {
        if (!ent)
            return loc_oops(E_NONE);
        file[hnd].next = loc_unbcd(ent[6]);
        file[hnd].last = loc_unbcd(ent[7]);
        return FT_OK;
    }
    if (ent) {                          /* the old one's tracks are free again */
        memcpy(ent, empty, 6);
        ent[6] = ent[7] = 0;
        err = put_dir();
        if (err != FT_OK)
            return err;
    } else if (!find(empty)) {
        return loc_oops(E_FULL);
    }
    err = find_room(hnd);
    if (err == FT_OK) {
        file[hnd].writes = 1;
        file[hnd].bad = 0;
    }
    return err;
}

/* a track's sectors, one after another */
int16_t loc_read(uint8_t hnd, uint8_t *buf, uint16_t len)
{
    uint8_t sector, err, page = 0;

    (void) len;
    if (file[hnd].next > file[hnd].last)
        return 0;
    dir_drive = file[hnd].drive;
    for (sector = 1; page < SEC_PAGES; ++sector) {
        err = loc_track(file[hnd].next, sector, (uint8_t) (SEC_PAGES - page), buf + ((uint16_t) page << 8));
        if (err == FT_EOF)
            break;
        if (err != FT_OK) {
            trk_off();
            return -1;
        }
        page += trk_len;
    }
    if (++file[hnd].next > file[hnd].last)
        trk_off();
    return (int16_t) ((uint16_t) page << 8);
}

uint8_t loc_write(uint8_t hnd, const uint8_t *buf, uint16_t len)
{
    uint8_t err = FT_E_SPACE;
    uint8_t pages = (uint8_t) ((len + 255) >> 8);

    memset((uint8_t *) buf + len, 0, ((uint16_t) pages << 8) - len);    /* (it is ft_iobuf) */
    if (file[hnd].next <= file[hnd].last) {
        dir_drive = file[hnd].drive;
        trk_count = trk_secs[0] = 1;
        trk_lens[0] = pages;
        err = put_track(file[hnd].next, (uint8_t *) buf);
        ++file[hnd].next;
    }
    if (err != FT_OK)
        file[hnd].bad = 1;
    return err;
}

uint8_t loc_close(uint8_t hnd)
{
    uint8_t *ent;
    uint8_t err;

    trk_off();
    if (!file[hnd].writes || file[hnd].bad)
        return FT_OK;
    file[hnd].writes = 0;
    if (file[hnd].next == file[hnd].first) {    /* an empty file: a page of nothing */
        memset(ft_iobuf, 0, 256);
        err = loc_write(hnd, ft_iobuf, 256);
        if (err != FT_OK)
            return err;
    }
    err = loc_dir(file[hnd].drive ? "B:" : "A:", 1);
    if (err != FT_OK)
        return err;
    ent = find(empty);
    if (!ent)
        return loc_oops(E_FULL);
    memcpy(ent, file[hnd].name, 6);
    ent[6] = loc_bcd(file[hnd].first);
    ent[7] = loc_bcd((uint8_t) (file[hnd].next - 1));
    return put_dir();
}

/* path's entry, its directory read whole; 0 and the error in *err */
static uint8_t *entry(const char *path, uint8_t *err)
{
    static char name[6];
    uint8_t *ent;

    *err = to_name(name, path + 2);
    if (*err == FT_OK)
        *err = loc_dir(path, 1);
    if (*err != FT_OK)
        return 0;
    ent = find(name);
    if (!ent)
        *err = loc_oops(E_NONE);
    return ent;
}

uint8_t loc_delete(const char *path)
{
    static uint8_t err;
    uint8_t *ent = entry(path, &err);

    if (!ent)
        return err;
    memcpy(ent, empty, 6);
    ent[6] = ent[7] = 0;
    return put_dir();
}

uint8_t ovl_loc_rename(const char *path, const char *name)
{
    static uint8_t err;
    static char fresh[6];
    uint8_t *ent;

    err = to_name(fresh, name);
    if (err != FT_OK)
        return err;
    ent = entry(path, &err);
    if (!ent)
        return err;
    if (find(fresh))
        return FT_E_EXISTS;
    memcpy(ent, fresh, 6);
    return put_dir();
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
