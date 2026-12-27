/*
 * The Atari's disks, through CIO, under three families of DOS:
 *
 *   flat     Atari DOS 2.0S and 2.5 and their kin: "D1:NAME.EXT"
 *   MyDOS    directories joined with ':'   "D1:GAMES:NAME.EXT"
 *   Sparta   directories joined with '>'   "D1:>GAMES>NAME.EXT"
 *            (SpartaDOS, SpartaDOS X, BW-DOS, RealDOS)
 *
 * A Sparta path always starts at the disk's root, so it means the same
 * whatever directory the DOS thinks is current.
 *
 * IOCB 1 reads directories and carries the one-shot commands; IOCBs 2 and
 * 3 are a copy's source and destination.
 */
#include "ft.h"

/* cc65's runtime works out which DOS is loaded (atari.h: _dos_type) */
extern unsigned char _dos_type;
#define DT_BWDOS 2              /* SpartaDOS, RealDOS and BW-DOS are 0 to 2 */
#define DT_MYDOS 6

uint8_t __fastcall__ cio_open(uint8_t ioc, const char *name, uint8_t aux1, uint8_t aux2);
uint8_t __fastcall__ cio_io(uint8_t ioc, uint8_t cmd, void *buf, uint16_t len);
uint8_t __fastcall__ cio_cmd(uint8_t ioc, uint8_t cmd, const char *name);
extern uint16_t cio_len;

#define IO_DIR  1
#define IO_FILE 2

#define CMD_GETREC 5
#define CMD_GET    7
#define CMD_PUT    11
#define CMD_CLOSE  12
#define CMD_RENAME 32
#define CMD_DELETE 33
#define CMD_MKDIR_MY 34
#define CMD_MKDIR_SP 42
#define CMD_RMDIR_SP 43

#define DOS_NEW    0            /* not looked at yet */
#define DOS_FLAT   1
#define DOS_MY     2
#define DOS_SPARTA 3

#define FN_LEN 63

static uint8_t dos;
static uint8_t ended[2];                /* a file's end has been read */
static char fname[FN_LEN + 2];          /* a file name for CIO, EOL at its end */
static char line[40];

void scr_quiet(void);

static uint8_t kind(void)
{
    if (dos == DOS_NEW) {
        dos = DOS_FLAT;
        if (_dos_type == DT_MYDOS)
            dos = DOS_MY;
        else if (_dos_type <= DT_BWDOS)
            dos = DOS_SPARTA;
    }
    return dos;
}

static uint8_t done(uint8_t sta)
{
    if (sta < 128)
        return FT_OK;
    ft_oserr = sta;
    ft_errfar = 0;
    return FT_E_IO;
}

/*
 * Every job on a disk starts by naming a file, so this is where a Sparta
 * DOS's fast drives get the screen's interrupts out of their way.
 */
void loc_quiet(void)
{
    if (kind() == DOS_SPARTA)
        scr_quiet();
}

/* path and tail into fname, as CIO wants a name */
static uint8_t set_name(const char *path, const char *tail)
{
    uint8_t len = (uint8_t) strlen(path);
    uint8_t add = (uint8_t) strlen(tail);

    loc_quiet();
    if ((uint16_t) len + add > FN_LEN)
        return FT_E_NAME;
    memcpy(fname, path, len);
    memcpy(fname + len, tail, add);
    fname[len + add] = (char) 0x9B;
    return FT_OK;
}

uint8_t loc_list_open(const char *path)
{
    if (set_name(path, "*.*") != FT_OK)
        return FT_E_NAME;
    cio_cmd(IO_DIR, CMD_CLOSE, 0);
    /* Sparta: aux2 128 asks for its own listing, with sizes and dates */
    return done(cio_open(IO_DIR, fname, 6, kind() == DOS_SPARTA ? 128 : 0));
}

/* a name field of the listing: up to max characters, blanks dropped */
static void field(const char *from, uint8_t max)
{
    while (max-- && *from && *from != ' ')
        rec.name[rec.len++] = *from++;
}

/* "FILENAME EXT" at from (gap = 1) or "FILENAMEEXT" (gap = 0) into rec */
static void name_ext(const char *from, uint8_t gap)
{
    rec.len = 0;
    field(from, 8);
    from += 8 + gap;
    if (*from && *from != ' ') {
        rec.name[rec.len++] = '.';
        field(from, 3);
    }
    rec.name[rec.len] = 0;
}

static const char *number(const char *from, uint32_t *out)
{
    uint32_t num = 0;

    while (*from == ' ')
        ++from;
    while (*from >= '0' && *from <= '9')
        num = num * 10 + (uint8_t) (*from++ - '0');
    *out = num;
    return from;
}

/*
 * Sparta's listing:
 *   Volume: NAME / Directory: NAME / (blank)
 *   FILENAME EXT   12345  1-31-85  3:04p
 *   SUBDIR       <DIR>    1-31-85  3:04p
 *     123 FREE SECTORS
 */
static uint8_t sparta_line(uint8_t len)
{
    const char *ptr;
    uint32_t one, two, three;
    uint8_t pos;

    if (len < 14 || line[8] != ' ' || line[0] == ' ')
        return 0;
    for (pos = 0; pos < 12; ++pos)      /* "Volume:", "Directory:" */
        if (line[pos] == ':')
            return 0;
    name_ext(line, 1);
    ptr = line + 12;
    while (*ptr == ' ')
        ++ptr;
    if (*ptr == '<') {
        rec.flags = REC_DIR;
        while (*ptr && *ptr != ' ')
            ++ptr;
    } else {
        rec.flags = REC_SIZE;
        ptr = number(ptr, &rec.size);
    }
    ptr = number(ptr, &one);            /* month-day-year */
    if (*ptr == '-') {
        ptr = number(ptr + 1, &two);
        ptr = number(ptr + 1, &three);
        if (three < 80)                 /* years since 1980 */
            three += 20;
        else
            three -= 80;
        rec.date = (uint16_t) (((uint16_t) three << 9) | ((uint16_t) one << 5) | (uint16_t) two);
        ptr = number(ptr, &one);
        ptr = number(ptr + 1, &two);
        if (*ptr == 'p' && one < 12)
            one += 12;
        if (*ptr == 'a' && one == 12)
            one = 0;
        rec.time = (uint16_t) (((uint16_t) one << 11) | ((uint16_t) two << 5));
        rec.flags |= REC_DATE;
    }
    return 1;
}

/*
 * DOS 2's listing, MyDOS's too:
 *   "  FILENAMEEXT 045"   '*' in front when locked, ':' for a directory
 *   "123 FREE SECTORS"
 */
static uint8_t flat_line(uint8_t len)
{
    if (len < 14 || (line[0] >= '0' && line[0] <= '9') ||
        (line[1] != ' ' && line[1] != ':'))
        return 0;
    name_ext(line + 2, 0);
    rec.flags = REC_SIZE | REC_ABOUT;
    number(line + 13, &rec.size);
    rec.size *= 125;
    if (line[0] == '*')
        rec.flags |= REC_LOCK;
    if (line[0] == ':' || line[1] == ':') {
        rec.flags = REC_DIR;
        rec.size = 0;
    }
    return 1;
}

uint8_t loc_list_next(void)
{
    uint8_t sta, len;

    for (;;) {
        sta = cio_io(IO_DIR, CMD_GETREC, line, sizeof(line) - 1);
        if (sta == 136)
            return FT_EOF;
        if (sta >= 128 && sta != 137)   /* 137: a line longer than ours */
            return done(sta);
        len = (uint8_t) cio_len;
        if (len && line[len - 1] == (char) 0x9B)
            --len;
        line[len] = 0;
        rec.size = 0;
        rec.date = rec.time = 0;
        if (kind() == DOS_SPARTA ? sparta_line(len) : flat_line(len))
            if (rec.len)
                return FT_OK;
    }
}

void loc_list_close(void)
{
    cio_cmd(IO_DIR, CMD_CLOSE, 0);
}

uint8_t loc_open(uint8_t hnd, const char *file, uint8_t mode)
{
    if (set_name(file, "") != FT_OK)
        return FT_E_NAME;
    cio_cmd((uint8_t) (IO_FILE + hnd), CMD_CLOSE, 0);
    ended[hnd] = 0;
    return done(cio_open((uint8_t) (IO_FILE + hnd), fname, mode == FM_READ ? 4 : 8, 0));
}

/*
 * DOS 2 hands the last sector out a second time when asked to read past
 * the end of a file, so the end is remembered and not asked about again.
 */
int16_t loc_read(uint8_t hnd, uint8_t *buf, uint16_t len)
{
    uint8_t sta;

    if (ended[hnd])
        return 0;
    sta = cio_io((uint8_t) (IO_FILE + hnd), CMD_GET, buf, len);
    if (sta >= 128 && sta != 136) {
        done(sta);
        return -1;
    }
    if (sta == 136 || sta == 3)
        ended[hnd] = 1;
    return (int16_t) cio_len;
}

uint8_t loc_write(uint8_t hnd, const uint8_t *buf, uint16_t len)
{
    return done(cio_io((uint8_t) (IO_FILE + hnd), CMD_PUT, (void *) buf, len));
}

uint8_t loc_close(uint8_t hnd)
{
    return done(cio_cmd((uint8_t) (IO_FILE + hnd), CMD_CLOSE, 0));
}

static uint8_t named(uint8_t cmd, const char *path, const char *tail)
{
    if (set_name(path, tail) != FT_OK)
        return FT_E_NAME;
    return done(cio_cmd(IO_DIR, cmd, fname));
}

uint8_t loc_delete(const char *file)
{
    return named(CMD_DELETE, file, "");
}

/* CIO takes "D1:OLD.EXT,NEW.EXT" */
uint8_t loc_rename(const char *file, const char *name)
{
    uint8_t len = (uint8_t) strlen(file);

    if ((uint16_t) len + strlen(name) + 1 > FN_LEN)
        return FT_E_NAME;
    set_name(file, ",");
    strcpy(fname + len + 1, name);
    fname[len + 1 + strlen(name)] = (char) 0x9B;
    return done(cio_cmd(IO_DIR, CMD_RENAME, fname));
}

uint8_t loc_mkdir(const char *dir)
{
    if (kind() == DOS_FLAT)
        return FT_E_UNSUP;
    return named(dos == DOS_MY ? CMD_MKDIR_MY : CMD_MKDIR_SP, dir, "");
}

/* MyDOS removes an empty directory as it deletes a file */
uint8_t loc_rmdir(const char *dir)
{
    if (kind() == DOS_FLAT)
        return FT_E_UNSUP;
    return named(dos == DOS_MY ? CMD_DELETE : CMD_RMDIR_SP, dir, "");
}

uint8_t loc_caps(const char *path)
{
    (void) path;
    return kind() == DOS_FLAT ? FS_RENAME : FS_DIRS | FS_MKDIR | FS_RENAME;
}

uint8_t loc_root(const char *path)
{
    (void) path;
    return kind() == DOS_SPARTA ? 4 : 3;
}

char loc_sep(const char *path)
{
    (void) path;
    return kind() == DOS_SPARTA ? '>' : ':';
}

void loc_fit(char *name)
{
    txt_fit83(name, kind() == DOS_SPARTA);
}

uint8_t loc_home(char *path)
{
    return loc_drive(0, path);
}

uint8_t loc_drive(uint8_t idx, char *path)
{
    if (idx > 7)
        return FT_EOF;
    path[0] = 'D';
    path[1] = (char) ('1' + idx);
    path[2] = ':';
    path[3] = 0;
    if (kind() == DOS_SPARTA) {
        path[3] = '>';
        path[4] = 0;
    }
    return FT_OK;
}
