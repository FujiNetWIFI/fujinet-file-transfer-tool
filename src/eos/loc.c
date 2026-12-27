/*
 * EOS disks and tapes as the local file system, by blocks through AdamNet.
 * A place is a drive, "D1:" to "D4:" or the tapes "T1:" and "T2:"; there are
 * no directories.
 *
 * Block 0 is the boot block and the directory starts at block 1: 39
 * entries of 26 bytes a block. An entry has a name, whose last letter is
 * the file's type, then an attribute, the first block, the blocks set
 * aside, the blocks used and the bytes used of the last one. The first
 * entry is the volume's (its attribute has the directory's length), and
 * one called BLOCKS LEFT ends the list and says where the free blocks are.
 *
 * A type is shown as an extension: HELLO.A is a text or BASIC file, GAME.H
 * one with a header, and .2 stands for control-B, a program for EOS.
 */
#include <fujinet-bus-adam.h>
#include "ft.h"

DCB *dcb_find(uint8_t device);          /* fujinet-lib */
uint8_t dcb_io(DCB *dcb, uint8_t mode, void *buffer, size_t length, uint_fast16_t retries);

#define BLOCK     1024
#define ENT_SIZE  26
#define ENT_MAX   39
#define E_ATTR    12
#define E_START   13            /* four bytes */
#define E_ALLOC   17
#define E_USED    19
#define E_LAST    21
#define E_DATE    23            /* year from 1900, month, day */
#define A_NOFILE  0x01
#define A_GONE    0x04
#define A_SYSTEM  0x08
#define A_LOCKS   0xE0
#define A_KEEP    0xC0          /* write or delete protected */
#define A_USER    0x10

/* our own numbers for ft_oserr, past the drives' (1 to 15) */
#define E_NONE    20
#define E_DIR     21            /* the directory is full */
#define E_LOCK    22
#define E_NODIR   23            /* no EOS directory there */
#define E_DRIVE   24

#define NOWHERE   0xFFFF

static const uint8_t devs[6] = { 0x04, 0x05, 0x06, 0x07, 0x08, 0x18 };

static uint8_t blk[BLOCK];              /* a directory block, or the end of a file being written */
static uint16_t held = NOWHERE;         /* which directory block it is */
static uint8_t drive;                   /* the drive the directory is of: 0 to 5 */
static uint8_t dirs;                    /* blocks in it */
static uint16_t where;                  /* the next entry to list */
static uint8_t dopen;
static char fit[13];                    /* a name as EOS has it, 03H at its end */

static struct {
    uint8_t  dev;
    uint8_t  mode;
    uint8_t  bad;
    uint16_t next;                      /* the next block */
    uint32_t left;                      /* bytes still to read */
    uint16_t start, room;               /* writing: the first block, how many there may be */
    uint16_t slot;                      /* the entry it goes in */
    uint16_t fill;                      /* bytes waiting in blk */
    char     name[12];
} file[2];

static uint8_t oops(uint8_t code)
{
    ft_oserr = code;
    ft_errfar = 0;
    return FT_E_IO;
}

static uint16_t word(const uint8_t *ptr)
{
    return ptr[0] | ((uint16_t) ptr[1] << 8);
}

static void set_word(uint8_t *ptr, uint16_t val)
{
    ptr[0] = (uint8_t) val;
    ptr[1] = (uint8_t) (val >> 8);
}

/* a block to or from buf; 0, or an error */
static uint8_t move(uint8_t num, uint8_t how, uint16_t block, uint8_t *buf)
{
    uint8_t dev = devs[num];
    DCB *dcb = dcb_find((uint8_t) (dev & 0x0F));
    uint8_t tries, code;

    if (!dcb)
        return oops(E_DRIVE);
    for (tries = 3; tries; --tries) {
        dcb->block = block;
        dcb->unit = (uint8_t) (dev >> 4);
        code = dcb_io(dcb, how, buf, BLOCK, MAX_RETRIES);
        if (code == DCB_STATUS_FINISH)
            return FT_OK;
    }
    /* the drive's own reason is in its status: the low half, or the high for a second drive */
    code = dcb->dev_status;
    code = dev & 0xF0 ? (uint8_t) (code >> 4) : (uint8_t) (code & 0x0F);
    return oops(code ? code : 1);
}

/* "D1:" into drive */
static uint8_t which(const char *path)
{
    uint8_t num = (uint8_t) (path[1] - '1');

    if (path[2] != ':')
        return FT_E_NAME;
    if (path[0] == 'D' && num < 4)
        drive = num;
    else if (path[0] == 'T' && num < 2)
        drive = (uint8_t) (num + 4);
    else
        return FT_E_NAME;
    return FT_OK;
}

/* the drive's directory, read afresh: another medium may be in */
static uint8_t begin(const char *path)
{
    uint8_t err = which(path);

    if (err != FT_OK)
        return err;
    held = NOWHERE;
    err = move(drive, DCB_COMMAND_READ, 1, blk);
    if (err != FT_OK)
        return err;
    if (blk[E_START] != 0x55 || blk[E_START + 1] != 0xAA || blk[E_START + 3] != 0xFF)
        return oops(E_NODIR);
    held = 0;
    dirs = blk[E_ATTR] & 0x7F;
    return FT_OK;
}

/* entry num, in blk; 0 past the directory's end or on an error */
static uint8_t *entry(uint16_t num)
{
    uint16_t need = num / ENT_MAX;

    if (need >= dirs)
        return 0;
    if (need != held) {
        held = NOWHERE;
        if (move(drive, DCB_COMMAND_READ, need + 1, blk) != FT_OK)
            return 0;
        held = need;
    }
    return blk + (num - need * ENT_MAX) * ENT_SIZE;
}

static uint8_t put_back(void)
{
    return move(drive, DCB_COMMAND_WRITE, held + 1, blk);
}

/* the program's name for a file into EOS's: "HELLO.A" to HELLOA 03H */
static uint8_t to_eos(const char *name)
{
    uint8_t len = (uint8_t) strlen(name);
    uint8_t type;

    if (len < 3 || len > 12 || name[len - 2] != '.')
        return FT_E_NAME;
    type = (uint8_t) name[len - 1];
    if (type >= '0' && type <= '9')
        type -= '0';
    memset(fit, ' ', 12);
    memcpy(fit, name, len - 2);
    fit[len - 2] = (char) type;
    if (len < 13)
        fit[len - 1] = 0x03;
    return FT_OK;
}

/* the file called fit: its entry in blk, its number in where */
static uint8_t *find(void)
{
    uint8_t *ent;
    uint8_t len = 0;

    while (fit[len] != 0x03)
        ++len;
    for (where = 1; (ent = entry(where)) != 0; ++where) {
        if (ent[E_ATTR] & A_NOFILE)
            break;
        if (!(ent[E_ATTR] & (A_GONE | A_SYSTEM)) && !memcmp(ent, fit, (uint8_t) (len + 1)))
            return ent;
    }
    oops(E_NONE);
    return 0;
}

/* a path "D1:HELLO.A": its drive's directory read, its name in fit */
static uint8_t start(const char *path)
{
    uint8_t err;

    if (strlen(path) < 4)
        return FT_E_NAME;
    err = to_eos(path + 3);
    return err != FT_OK ? err : begin(path);
}

uint8_t loc_list_open(const char *path)
{
    uint8_t err = begin(path);

    where = 1;                          /* (the volume's own entry is the first) */
    dopen = err == FT_OK;
    return err;
}

uint8_t loc_list_next(void)
{
    uint8_t *ent;
    uint8_t len;
    uint16_t used;

    if (!dopen)
        return FT_EOF;
    do {
        ent = entry(where++);
        if (!ent)
            return held == NOWHERE ? FT_E_IO : FT_EOF;
        if (ent[E_ATTR] & A_NOFILE) {
            dopen = 0;
            return FT_EOF;
        }
    } while (ent[E_ATTR] & (A_GONE | A_SYSTEM));
    for (len = 0; len < 12 && ent[len] != 0x03; ++len)
        rec.name[len] = (char) ent[len];
    if (len < 1)
        len = 1;
    rec.name[len] = rec.name[len - 1];
    if ((uint8_t) rec.name[len] < 10)
        rec.name[len] = (char) (rec.name[len] + '0');
    rec.name[len - 1] = '.';
    rec.name[++len] = 0;
    rec.len = len;
    rec.flags = REC_SIZE;
    if (ent[E_ATTR] & A_LOCKS)
        rec.flags |= REC_LOCK;
    used = word(ent + E_USED);
    rec.size = used ? ((uint32_t) (used - 1) << 10) + word(ent + E_LAST) : 0;
    if (ent[E_DATE] >= 80 && ent[E_DATE + 1] && ent[E_DATE + 2]) {
        rec.date = ((uint16_t) (ent[E_DATE] - 80) << 9) | ((uint16_t) ent[E_DATE + 1] << 5) |
                   ent[E_DATE + 2];
        rec.time = 0;
        rec.flags |= REC_DATE;
    }
    return FT_OK;
}

void loc_list_close(void)
{
    dopen = 0;
}

/*
 * A new file goes in the free blocks at the end, or, when a deleted file
 * left more than there are there, in that one's place, as EOS does.
 */
static uint8_t make_room(uint8_t hnd)
{
    uint8_t *ent;
    uint16_t num, most = 0;

    file[hnd].slot = NOWHERE;
    for (num = 1; (ent = entry(num)) != 0; ++num) {
        if (ent[E_ATTR] & A_NOFILE) {
            /* (the last entry's place has to stay for BLOCKS LEFT) */
            if (word(ent + E_ALLOC) < most || word(ent + E_ALLOC) == 0 ||
                num + 1 >= (uint16_t) dirs * ENT_MAX)
                break;
        } else if (!(ent[E_ATTR] & A_GONE) || word(ent + E_ALLOC) <= most) {
            continue;
        }
        most = file[hnd].room = word(ent + E_ALLOC);
        file[hnd].start = word(ent + E_START);
        file[hnd].slot = num;
        if (ent[E_ATTR] & A_NOFILE)
            break;
    }
    if (held == NOWHERE)
        return FT_E_IO;
    if (file[hnd].slot == NOWHERE)
        return ent && word(ent + E_ALLOC) ? oops(E_DIR) : FT_E_SPACE;
    return FT_OK;
}

static uint8_t strike(uint8_t *ent)
{
    if (ent[E_ATTR] & A_KEEP)
        return oops(E_LOCK);
    ent[E_ATTR] |= A_GONE;
    return put_back();
}

uint8_t loc_open(uint8_t hnd, const char *path, uint8_t mode)
{
    uint8_t *ent;
    uint8_t err = start(path);

    if (err != FT_OK)
        return err;
    ent = find();
    file[hnd].dev = drive;
    file[hnd].mode = mode;
    file[hnd].bad = 0;
    file[hnd].fill = 0;
    if (mode == FM_READ) {
        if (!ent)
            return FT_E_IO;
        file[hnd].next = word(ent + E_START);
        file[hnd].left = word(ent + E_USED);
        if (file[hnd].left)
            file[hnd].left = ((file[hnd].left - 1) << 10) + word(ent + E_LAST);
        return FT_OK;
    }
    file[hnd].mode = FM_READ;           /* (nothing to finish if this fails) */
    if (held == NOWHERE)
        return FT_E_IO;
    if (ent && (err = strike(ent)) != FT_OK)
        return err;
    err = make_room(hnd);
    if (err != FT_OK)
        return err;
    file[hnd].mode = mode;
    file[hnd].next = file[hnd].start;
    memcpy(file[hnd].name, fit, 12);
    held = NOWHERE;                     /* blk is the file's now */
    return FT_OK;
}

/* XFER_BUF is a block, so blocks go straight to the caller */
int16_t loc_read(uint8_t hnd, uint8_t *buf, uint16_t len)
{
    if (!file[hnd].left || len < BLOCK)
        return 0;
    if (move(file[hnd].dev, DCB_COMMAND_READ, file[hnd].next, buf) != FT_OK)
        return -1;
    ++file[hnd].next;
    len = file[hnd].left < BLOCK ? (uint16_t) file[hnd].left : BLOCK;
    file[hnd].left -= len;
    return (int16_t) len;
}

static uint8_t put_block(uint8_t hnd, uint8_t *from)
{
    uint8_t err = FT_E_SPACE;

    if (file[hnd].next - file[hnd].start < file[hnd].room) {
        err = move(file[hnd].dev, DCB_COMMAND_WRITE, file[hnd].next, from);
        ++file[hnd].next;
    }
    if (err != FT_OK)
        file[hnd].bad = 1;
    return err;
}

uint8_t loc_write(uint8_t hnd, const uint8_t *buf, uint16_t len)
{
    uint16_t take;
    uint8_t err;

    while (len) {
        if (!file[hnd].fill && len >= BLOCK) {
            take = BLOCK;
            err = put_block(hnd, (uint8_t *) buf);
        } else {
            /* (only when all of it is in is the last block written: loc_close) */
            if (file[hnd].fill == BLOCK) {
                err = put_block(hnd, blk);
                file[hnd].fill = 0;
                if (err != FT_OK)
                    return err;
                continue;
            }
            take = BLOCK - file[hnd].fill;
            if (take > len)
                take = len;
            memcpy(blk + file[hnd].fill, buf, take);
            file[hnd].fill += take;
            err = FT_OK;
        }
        if (err != FT_OK)
            return err;
        buf += take;
        len -= take;
    }
    return FT_OK;
}

/* a written file's entry, and after it BLOCKS LEFT when it was that one's */
uint8_t loc_close(uint8_t hnd)
{
    uint8_t *ent;
    uint8_t rest[ENT_SIZE];
    uint16_t used, last, room;
    uint8_t err, tail;

    if (file[hnd].mode == FM_READ)
        return FT_OK;
    file[hnd].mode = FM_READ;
    last = file[hnd].fill ? file[hnd].fill : BLOCK;
    if (file[hnd].fill && !file[hnd].bad) {
        memset(blk + last, 0, BLOCK - last);
        err = put_block(hnd, blk);
        if (err != FT_OK)
            return err;
    }
    if (file[hnd].bad)
        return FT_OK;                   /* (its error has been told) */
    used = file[hnd].next - file[hnd].start;
    if (!used) {                        /* an empty file still has a block */
        used = 1;
        last = 0;
    }
    room = file[hnd].room;
    drive = file[hnd].dev;
    held = NOWHERE;
    ent = entry(file[hnd].slot);
    if (!ent)
        return FT_E_IO;
    tail = ent[E_ATTR] & A_NOFILE;
    memcpy(rest, ent, ENT_SIZE);
    memset(ent, 0, ENT_SIZE);
    memcpy(ent, file[hnd].name, 12);
    ent[E_ATTR] = A_USER;
    set_word(ent + E_START, file[hnd].start);
    set_word(ent + E_ALLOC, tail ? used : room);
    set_word(ent + E_USED, used);
    set_word(ent + E_LAST, last);
    if (!tail)
        return put_back();
    set_word(rest + E_START, file[hnd].start + used);
    set_word(rest + E_ALLOC, room - used);
    /* the end first where it is in the next block: the list never lacks one */
    if ((file[hnd].slot + 1) % ENT_MAX) {
        memcpy(ent + ENT_SIZE, rest, ENT_SIZE);
        return put_back();
    }
    err = put_back();
    if (err != FT_OK)
        return err;
    ent = entry(file[hnd].slot + 1);
    if (!ent)
        return FT_E_IO;
    memcpy(ent, rest, ENT_SIZE);
    return put_back();
}

uint8_t loc_delete(const char *path)
{
    uint8_t *ent;
    uint8_t err = start(path);

    if (err != FT_OK)
        return err;
    ent = find();
    return ent ? strike(ent) : FT_E_IO;
}

uint8_t loc_rename(const char *path, const char *name)
{
    uint8_t *ent;
    uint8_t err;
    uint16_t was;

    err = start(path);
    if (err != FT_OK)
        return err;
    if (!find())
        return FT_E_IO;
    was = where;
    err = to_eos(name);
    if (err != FT_OK)
        return err;
    if (find())
        return FT_E_EXISTS;
    ent = entry(was);
    if (!ent)
        return FT_E_IO;
    if (ent[E_ATTR] & 0x40)
        return oops(E_LOCK);
    memcpy(ent, fit, 12);
    return put_back();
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
    return FS_RENAME | FS_CASE;
}

uint8_t loc_root(const char *path)
{
    (void) path;
    return 3;                           /* "D1:" */
}

char loc_sep(const char *path)
{
    (void) path;
    return ':';
}

/*
 * Any name to one EOS takes: ten letters and a type. An extension of one
 * letter is the type; text gets A, anything else H.
 */
void loc_fit(char *name)
{
    char *dot = strrchr(name, '.');
    uint8_t from, len = 0;
    char type = 'H';
    uint8_t chr;

    if (dot && dot != name) {
        if (dot[1] && !dot[2]) {
            type = dot[1];
        } else {
            txt_copy(fit, dot + 1, 3);
            for (from = 0; fit[from]; ++from)
                fit[from] = (char) txt_upper((uint8_t) fit[from]);
            if (!strcmp(fit, "TXT") || !strcmp(fit, "BAS") || !strcmp(fit, "DOC") ||
                !strcmp(fit, "ASC") || !strcmp(fit, "MD"))
                type = 'A';
        }
        *dot = 0;
    }
    for (from = 0; name[from] && len < 10; ++from) {
        chr = txt_upper((uint8_t) name[from]);
        if ((chr == '(' || chr == '[') && len)
            break;                      /* what follows the title is left out */
        if ((chr >= 'A' && chr <= 'Z') || (chr >= '0' && chr <= '9') || chr == '-' || chr == '_')
            name[len++] = (char) chr;
    }
    if (!len)
        name[len++] = 'X';
    name[len++] = '.';
    name[len++] = type;
    name[len] = 0;
}

uint8_t loc_fix(char *path)
{
    path[0] = (char) txt_upper((uint8_t) path[0]);
    return which(path);
}

uint8_t loc_home(char *path)
{
    uint8_t num;

    for (num = 0; loc_drive(num, path) == FT_OK; ++num) {
        path[3] = 0;                    /* (the picker's note goes) */
        if (begin(path) == FT_OK)
            return FT_OK;
    }
    strcpy(path, "D1:");
    return FT_OK;
}

/* the drives on AdamNet, each with a note for the picker after a TAB */
uint8_t loc_drive(uint8_t idx, char *path)
{
    uint8_t num;

    for (num = 0; num < 6; ++num) {
        if (!dcb_find((uint8_t) (devs[num] & 0x0F)) || idx--)
            continue;
        path[0] = num < 4 ? 'D' : 'T';
        path[1] = (char) ('1' + (num & 3));
        path[2] = ':';
        path[3] = CH_TAB;
        strcpy(path + 4, num < 4 ? "disk" : "tape");
        return FT_OK;
    }
    return FT_EOF;
}

const char *loc_error(void)
{
    switch (ft_oserr) {
    case 1: return "The medium has a fault";
    case 2: return "No such block";
    case 3: return "Nothing in the drive";
    case 4: return "No drive there";
    case 5: return "Write protected";
    case 6: return "The drive has a fault";
    case E_NONE:  return "No such file";
    case E_DIR:   return "The directory is full";
    case E_LOCK:  return "The file is protected";
    case E_NODIR: return "No EOS directory there";
    case E_DRIVE: return "No such drive";
    }
    return 0;
}
