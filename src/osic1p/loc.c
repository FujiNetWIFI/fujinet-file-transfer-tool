/*
 * OS-65D V3 disks as the local file system: drives "A:" and "B:". The
 * directory is track 12's sectors 1 and 2, a page each: 64 entries, a name
 * of six letters and the file's first and last track. A file is whole
 * tracks, and how long the last one is only the track itself says, so
 * sizes are about right: 2K a track. This is the part that stays in
 * memory; listing is loc_list.c, and the files loc_file.c.
 *
 * The directory is read into ft_iobuf, which is free whenever it is
 * wanted: before a job's first block is read and after its last is written.
 */
#include "ft.h"
#include "osi.h"
#include "loc.h"

#define TRIES 3

uint8_t dir_drive;
static uint8_t known[2];                /* where a drive's head is, is known */

uint8_t loc_oops(uint8_t code)
{
    ft_oserr = code;
    ft_errfar = 0;
    return FT_E_IO;
}

uint8_t loc_unbcd(uint8_t val)
{
    uint8_t tens = 0;

    for (; val >= 0x10; val -= 0x10)
        tens += 10;
    return tens + val;
}

uint8_t loc_bcd(uint8_t val)
{
    uint8_t tens = 0;

    for (; val >= 10; val -= 10)
        tens += 0x10;
    return tens + val;
}

/*
 * One sector of a track of dir_drive's disk, up to pages of it, to dest:
 * FT_OK (its length is in trk_len), FT_EOF when the track has no such
 * sector, or the error.
 */
uint8_t loc_track(uint8_t track, uint8_t sector, uint8_t pages, uint8_t *dest)
{
    uint8_t tries, code;

    trk_drive(dir_drive);
    for (tries = TRIES; tries; --tries) {
        if (!known[dir_drive]) {
            trk_home();
            known[dir_drive] = 1;
        }
        trk_bcd = loc_bcd(track);
        trk_sector = sector;
        trk_skip = 0;
        trk_pages = pages;
        trk_dest = dest;
        code = trk_read(track);
        if (!code)
            return FT_OK;
        if (code == 1) {
            known[dir_drive] = 0;
            return loc_oops(E_NODISK);
        }
        if (code == 2 && sector > 1)
            return FT_EOF;
        known[dir_drive] = 0;
    }
    return loc_oops(E_READ);
}

/*
 * path's drive's directory into ft_iobuf; with all, every sector of its
 * track, one after another, with trk_count, trk_secs and trk_lens set as
 * trk_write wants them to put it all back.
 */
uint8_t loc_dir(const char *path, uint8_t all)
{
    uint8_t err, sector, page = 0;

    dir_drive = path[0] == 'B';
    for (sector = 1; all ? sector <= 4 && page < SEC_PAGES : sector <= 2; ++sector) {
        err = loc_track(DIR_TRACK, sector, (uint8_t) (SEC_PAGES - page), ft_iobuf + ((uint16_t) page << 8));
        if (err == FT_EOF && sector > 2)
            break;
        if (err != FT_OK || (sector < 3 && trk_len != 1)) {
            trk_off();
            return err == FT_E_IO && ft_oserr == E_NODISK ? err : loc_oops(E_NODIR);
        }
        trk_secs[sector - 1] = sector;
        trk_lens[sector - 1] = trk_len;
        page += trk_len;
    }
    trk_count = (uint8_t) (sector - 1);
    trk_off();
    return FT_OK;
}

uint8_t loc_caps(const char *path)
{
    (void) path;
    return FS_RENAME;
}

uint8_t loc_root(const char *path)
{
    (void) path;
    return 2;                           /* "B:" */
}

char loc_sep(const char *path)
{
    (void) path;
    return ':';
}

uint8_t loc_home(char *path)
{
    strcpy(path, "B:");
    return FT_OK;
}

uint8_t loc_fix(char *path)
{
    uint8_t pos;

    for (pos = 0; path[pos]; ++pos)
        path[pos] = (char) txt_upper((uint8_t) path[pos]);
    return (path[0] == 'A' || path[0] == 'B') && path[1] == ':' ? FT_OK : FT_E_NAME;
}

/* any name to one OS-65D takes: six letters and digits, a letter first */
void loc_fit(char *name)
{
    uint8_t from, chr, len = 0;

    for (from = 0; name[from] && len < 6; ++from) {
        chr = txt_upper((uint8_t) name[from]);
        if (chr == '.' && len)
            break;
        if ((chr >= 'A' && chr <= 'Z') || (len && chr >= '0' && chr <= '9'))
            name[len++] = (char) chr;
    }
    if (!len)
        name[len++] = 'X';
    name[len] = 0;
}
