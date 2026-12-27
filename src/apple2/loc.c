/*
 * ProDOS 8 as the local file system, through its machine language
 * interface. A place is /VOLUME/DIRECTORY/, and "/" by itself lists the
 * volumes that are on line.
 *
 * A ProDOS file has a type and an auxiliary type that a file anywhere
 * else has no room for. Copied out, a file whose name does not already
 * say what it is gets them added as #TTAAAA (HELLO#FC0801, the way
 * CiderPress and others write it); copied in, a name's #TTAAAA is taken
 * off and used. A plain name gets its type from how it ends.
 */
#include "ft.h"

uint8_t __fastcall__ mli(uint8_t call, void *parms);

#define MLI_CREATE   0xC0
#define MLI_DESTROY  0xC1
#define MLI_RENAME   0xC2
#define MLI_GET_INFO 0xC4
#define MLI_ON_LINE  0xC5
#define MLI_GET_PFX  0xC7
#define MLI_OPEN     0xC8
#define MLI_READ     0xCA
#define MLI_WRITE    0xCB
#define MLI_CLOSE    0xCC

#define E_EOF        0x4C
#define E_FULL       0x48

#define T_TXT        0x04
#define T_BIN        0x06
#define T_DIR        0x0F
#define DIR_FILE     0x0D       /* storage type of a directory */

/* ProDOS reads and writes each open file through 1K of ours, on a page */
#pragma bss-name (push, "IOBUF")
uint8_t loc_iob[3][1024];       /* source or listing, destination, the program's own file */
#pragma bss-name (pop)

static char pname[66];          /* a path as ProDOS takes it: its length, then the text */
static char pnew[66];

static struct { uint8_t count; char *path; uint8_t access, type; uint16_t aux;
                uint8_t storage; uint16_t cdate, ctime; } p_create = { 7, pname, 0xC3 };
static struct { uint8_t count; char *path; } p_destroy = { 1, pname };
static struct { uint8_t count; char *path; char *dest; } p_rename = { 2, pname, pnew };
static struct { uint8_t count; char *path; uint8_t access, type; uint16_t aux;
                uint8_t storage; uint16_t blocks, mdate, mtime, cdate, ctime; } p_info = { 10, pname };
static struct { uint8_t count; uint8_t unit; uint8_t *buf; } p_online = { 2, 0, loc_iob[0] };
static struct { uint8_t count; char *buf; } p_prefix = { 1, pname };
static struct { uint8_t count; char *path; uint8_t *iobuf; uint8_t ref; } p_open = { 3, pname };
static struct { uint8_t count; uint8_t ref; uint8_t *buf; uint16_t want, got; } p_rw = { 4 };
static struct { uint8_t count; uint8_t ref; } p_close = { 1 };

static uint8_t refs[2];
static uint8_t lref;            /* the directory being listed */
static uint8_t vols;            /* listing "/": the next volume, from 1 */
static uint8_t elen, eper, eleft;
static uint8_t ent[48];

static uint8_t s_have, s_type;  /* the file open for reading: its type, for its copy */
static uint16_t s_aux;
static uint8_t f_type;          /* the type the last fitted name came with */
static uint16_t f_aux;

static uint8_t call(uint8_t num, void *parms)
{
    ft_oserr = mli(num, parms);
    ft_errfar = 0;
    return ft_oserr ? FT_E_IO : FT_OK;
}

/* a path into out the way ProDOS takes it: capitals, no '/' at the end */
static uint8_t pascal(char *out, const char *path)
{
    uint8_t len = (uint8_t) strlen(path);
    uint8_t pos;

    if (len > 1 && path[len - 1] == '/')
        --len;
    if (len > 64)
        return FT_E_NAME;
    out[0] = (char) len;
    for (pos = 0; pos < len; ++pos)
        out[pos + 1] = (char) txt_upper((uint8_t) path[pos]);
    return FT_OK;
}

static uint8_t get(uint8_t ref, uint8_t *buf, uint16_t len)
{
    p_rw.ref = ref;
    p_rw.buf = buf;
    p_rw.want = len;
    if (call(MLI_READ, &p_rw) != FT_OK)
        return ft_oserr == E_EOF ? FT_EOF : FT_E_IO;
    return p_rw.got == len ? FT_OK : FT_EOF;
}

static void shut(uint8_t ref)
{
    p_close.ref = ref;
    mli(MLI_CLOSE, &p_close);
}

uint8_t loc_list_open(const char *path)
{
    uint8_t err;

    lref = vols = 0;
    if (!path[1]) {                     /* "/": the volumes */
        p_online.unit = 0;
        err = call(MLI_ON_LINE, &p_online);
        vols = 1;
        return err;
    }
    if (pascal(pname, path) != FT_OK)
        return FT_E_NAME;
    p_open.iobuf = loc_iob[0];
    err = call(MLI_OPEN, &p_open);
    if (err != FT_OK)
        return err;
    /* a directory's first block: two links, then its own entry */
    err = get(p_open.ref, ent, 4 + 39);
    if (err != FT_OK || (ent[4] >> 4) < 0x0E) {
        shut(p_open.ref);
        return err == FT_E_IO ? err : FT_E_NAME;
    }
    lref = p_open.ref;
    elen = ent[4 + 0x1F];
    eper = ent[4 + 0x20];
    eleft = (uint8_t) (eper - 1);
    if (elen < 39 || elen > sizeof(ent) || !eper) {
        loc_list_close();
        return FT_E_NAME;
    }
    return FT_OK;
}

uint8_t loc_list_next(void)
{
    const uint8_t *vol;
    uint16_t when;
    uint8_t len, kind, err;

    if (vols) {
        for (;;) {
            if (vols > 16)
                return FT_EOF;
            vol = loc_iob[0] + ((uint8_t) (vols - 1) << 4);
            ++vols;
            if (!vol[0])
                return FT_EOF;
            len = vol[0] & 15;
            if (len)                    /* 0: a drive with no disk it can read */
                break;
        }
        memcpy(rec.name, vol + 1, len);
        rec.flags = REC_DIR;
        rec.size = 0;
    } else {
        if (!lref)
            return FT_EOF;
        for (;;) {
            if (!eleft) {               /* the rest of this block, the next one's links */
                err = get(lref, ent, (uint16_t) (512 - (uint16_t) eper * elen));
                if (err != FT_OK)
                    return err;
                eleft = eper;
            }
            err = get(lref, ent, elen);
            if (err != FT_OK)
                return err;
            --eleft;
            kind = ent[0] >> 4;
            len = ent[0] & 15;
            if (kind && len)
                break;
        }
        memcpy(rec.name, ent + 1, len);
        if (kind == DIR_FILE) {
            rec.flags = REC_DIR;
            rec.size = 0;
        } else {
            rec.flags = REC_SIZE;
            rec.size = ent[0x15] | ((uint16_t) ent[0x16] << 8) | ((uint32_t) ent[0x17] << 16);
        }
        /* modified: year (from 1900, or 2000 when under 40), month, day; hour, minute */
        when = ent[0x21] | ((uint16_t) ent[0x22] << 8);
        if (when) {
            kind = (uint8_t) (when >> 9);
            kind = kind < 40 ? (uint8_t) (kind + 20) : kind >= 80 ? (uint8_t) (kind - 80) : 0;
            rec.date = (when & 0x01FF) | ((uint16_t) kind << 9);
            rec.time = ((uint16_t) ent[0x24] << 11) | ((uint16_t) ent[0x23] << 5);
            rec.flags |= REC_DATE;
        }
    }
    rec.name[len] = 0;
    rec.len = len;
    return FT_OK;
}

void loc_list_close(void)
{
    if (lref)
        shut(lref);
    lref = vols = 0;
}

uint8_t loc_open(uint8_t hnd, const char *file, uint8_t mode)
{
    uint8_t err;

    if (pascal(pname, file) != FT_OK)
        return FT_E_NAME;
    if (mode != FM_READ) {
        mli(MLI_DESTROY, &p_destroy);           /* whatever had the name */
        p_create.type = s_have ? s_type : f_type;
        p_create.aux = s_have ? s_aux : f_aux;
        p_create.storage = 1;
        err = call(MLI_CREATE, &p_create);
        if (err != FT_OK)
            return err;
    } else if (!hnd) {
        s_have = 0;
        if (mli(MLI_GET_INFO, &p_info) == 0) {
            s_type = p_info.type;
            s_aux = p_info.aux;
            s_have = 1;
        }
    }
    p_open.iobuf = loc_iob[hnd];
    err = call(MLI_OPEN, &p_open);
    refs[hnd] = p_open.ref;
    return err;
}

int16_t loc_read(uint8_t hnd, uint8_t *buf, uint16_t len)
{
    p_rw.ref = refs[hnd];
    p_rw.buf = buf;
    p_rw.want = len;
    if (call(MLI_READ, &p_rw) != FT_OK)
        return ft_oserr == E_EOF ? 0 : -1;
    return (int16_t) p_rw.got;
}

uint8_t loc_write(uint8_t hnd, const uint8_t *buf, uint16_t len)
{
    p_rw.ref = refs[hnd];
    p_rw.buf = (uint8_t *) buf;
    p_rw.want = len;
    if (call(MLI_WRITE, &p_rw) != FT_OK)
        return ft_oserr == E_FULL ? FT_E_SPACE : FT_E_IO;
    return FT_OK;
}

uint8_t loc_close(uint8_t hnd)
{
    if (!hnd)
        s_have = 0;
    p_close.ref = refs[hnd];
    return call(MLI_CLOSE, &p_close);
}

uint8_t loc_delete(const char *file)
{
    if (pascal(pname, file) != FT_OK)
        return FT_E_NAME;
    return call(MLI_DESTROY, &p_destroy);
}

uint8_t loc_rename(const char *file, const char *name)
{
    const char *cut = strrchr(file, '/');
    uint8_t len = (uint8_t) (cut - file + 1);

    if (pascal(pname, file) != FT_OK || len + strlen(name) > 64)
        return FT_E_NAME;
    memcpy(pnew + 1, pname + 1, len);
    strcpy(pnew + 1 + len, name);
    pascal(pnew, pnew + 1);
    return call(MLI_RENAME, &p_rename);
}

uint8_t loc_mkdir(const char *dir)
{
    if (pascal(pname, dir) != FT_OK)
        return FT_E_NAME;
    p_create.type = T_DIR;
    p_create.aux = 0;
    p_create.storage = DIR_FILE;
    return call(MLI_CREATE, &p_create);
}

uint8_t loc_rmdir(const char *dir)
{
    return loc_delete(dir);
}

/* nothing is made or removed among the volumes themselves */
uint8_t loc_caps(const char *dir)
{
    return dir[1] ? FS_DIRS | FS_MKDIR | FS_RENAME : FS_DIRS;
}

uint8_t loc_root(const char *dir)
{
    (void) dir;
    return 1;
}

char loc_sep(const char *dir)
{
    (void) dir;
    return '/';
}

/* the type a name stands for by how it ends */
static const struct { char end[8]; uint8_t type; uint16_t aux; } kinds[] = {
    { ".SYSTEM", 0xFF, 0x2000 },
    { ".TXT",    T_TXT, 0 },
    { ".BAS",    0xFC, 0x0801 },
    { ".SHK",    0xE0, 0x8002 }
};

static void guess(const char *name)
{
    uint8_t len = (uint8_t) strlen(name);
    uint8_t idx, elen2;

    f_type = T_BIN;
    f_aux = 0;
    for (idx = 0; idx < sizeof(kinds) / sizeof(kinds[0]); ++idx) {
        elen2 = (uint8_t) strlen(kinds[idx].end);
        if (len > elen2 && !strcmp(name + len - elen2, kinds[idx].end)) {
            f_type = kinds[idx].type;
            f_aux = kinds[idx].aux;
        }
    }
}

static uint8_t digit(char chr)
{
    uint8_t val = txt_upper((uint8_t) chr);

    if (val >= '0' && val <= '9')
        return (uint8_t) (val - '0');
    if (val >= 'A' && val <= 'F')
        return (uint8_t) (val - 'A' + 10);
    return 0xFF;
}

/*
 * A name from elsewhere as ProDOS allows it: capitals, digits and
 * periods, a letter first, 15 at most (what the name ends in is kept).
 * Its #TTAAAA, or failing that its ending, becomes the type of the file
 * made next.
 */
void loc_fit(char *name)
{
    char *from = name;
    char *into = name;
    char *dot;
    uint8_t len = (uint8_t) strlen(name);
    uint8_t chr, pos, tail;
    uint16_t val = 0;
    uint8_t typed = 0;

    if (len > 7 && name[len - 7] == '#') {
        typed = 1;
        for (pos = 6; pos; --pos) {
            chr = digit(name[len - pos]);
            if (chr > 15)
                typed = 0;
            if (pos == 4) {
                f_type = (uint8_t) val;
                val = 0;
            }
            val = (val << 4) | chr;
        }
        if (typed)
            name[len - 7] = 0;
    }
    while ((chr = (uint8_t) *from++) != 0) {
        chr = txt_upper(chr);
        if (!((chr >= 'A' && chr <= 'Z') || (chr >= '0' && chr <= '9')))
            chr = '.';
        if (chr == '.' && (into == name || into[-1] == '.'))
            continue;
        *into++ = (char) chr;
    }
    if (into > name && into[-1] == '.')
        --into;
    *into = 0;
    len = (uint8_t) (into - name);
    if (len && name[0] <= '9') {        /* a letter has to come first */
        if (len < 15) {
            memmove(name + 1, name, len + 1);
            ++len;
        }
        name[0] = 'A';
    }
    if (len > 15) {
        dot = strrchr(name, '.');
        tail = dot ? (uint8_t) (name + len - dot) : 0;
        if (tail > 8)
            tail = 0;
        memmove(name + 15 - tail, name + len - tail, tail + 1);
    }
    if (typed)
        f_aux = val;
    else
        guess(name);
}

/*
 * A file about to be copied out: when its name would not bring back its
 * type and auxiliary type, add them to the name it gets there.
 */
void loc_export(const char *file, char *name)
{
    static const char hex[] = "0123456789ABCDEF";
    char *end;
    uint8_t type;
    uint16_t aux;

    if (pascal(pname, file) != FT_OK || mli(MLI_GET_INFO, &p_info) ||
        p_info.storage == DIR_FILE)
        return;
    type = p_info.type;
    aux = p_info.aux;
    guess(name);
    if ((type == f_type && aux == f_aux) || strlen(name) + 7 > FT_NAME_LEN)
        return;
    end = name + strlen(name);
    end[0] = '#';
    end[1] = hex[type >> 4];
    end[2] = hex[type & 15];
    end[3] = hex[aux >> 12];
    end[4] = hex[(aux >> 8) & 15];
    end[5] = hex[(aux >> 4) & 15];
    end[6] = hex[aux & 15];
    end[7] = 0;
}

/* tidy a typed path: capitals, from a volume down, a '/' after a directory */
uint8_t loc_fix(char *dir)
{
    uint8_t len;

    if (dir[0] != '/')
        return FT_E_NAME;
    for (len = 0; dir[len]; ++len)
        dir[len] = (char) txt_upper((uint8_t) dir[len]);
    if (dir[len - 1] != '/' && !wld_has(dir)) {
        dir[len] = '/';
        dir[len + 1] = 0;
    }
    return FT_OK;
}

/* the prefix the program was started with; without one, the volumes */
uint8_t loc_home(char *dir)
{
    uint8_t len = 0;

    if (mli(MLI_GET_PFX, &p_prefix) == 0)
        len = (uint8_t) pname[0];
    memcpy(dir, pname + 1, len);
    dir[len] = 0;
    if (!len)
        strcpy(dir, "/");
    return FT_OK;
}

/* the idx-th volume on line, and after a tab its slot and drive */
uint8_t loc_drive(uint8_t idx, char *dir)
{
    const uint8_t *vol = loc_iob[0];
    uint8_t num, len;

    if (!idx) {
        p_online.unit = 0;
        if (call(MLI_ON_LINE, &p_online) != FT_OK)
            return FT_EOF;
    }
    for (num = 0; num < 16 && vol[0]; ++num, vol += 16) {
        len = vol[0] & 15;
        if (!len || idx--)
            continue;
        dir[0] = '/';
        memcpy(dir + 1, vol + 1, len);
        strcpy(dir + 1 + len, "/\tS0,D1");
        dir[len + 2] = CH_TAB;
        dir[len + 4] = (char) ('0' + ((vol[0] >> 4) & 7));
        if (vol[0] & 0x80)
            dir[len + 7] = '2';
        return FT_OK;
    }
    return FT_EOF;
}
