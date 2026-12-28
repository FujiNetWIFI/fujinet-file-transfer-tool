/*
 * The remote file system: any URL the FujiNet's N: device opens as files
 * (TNFS, FTP, SFTP, SMB, NFS, HTTP, S3, SD...), through fujinet-lib.
 *
 * Handle 0 is unit N1 (a copy's source, and every listing), handle 1 is N2
 * (a copy's destination).
 *
 * Listings take two passes. The first asks for the raw format: exact names,
 * a '/' after directories, nothing else. The second asks for the long
 * format, whose 37-column lines carry a rounded size, and pairs its entries
 * with the first pass in order. Firmware older than the raw format answers
 * both with long lines; those are taken apart here too.
 */
#include "ft.h"
#ifndef NET_NIO                         /* (src/nio/net.c) */
#include <fujinet-network.h>

#ifndef NET_CHUNK
#define NET_CHUNK 128           /* bytes asked for at a time, at most 255 */
#endif

#define DIR_RAW   0x83          /* firmware DIR_FORMAT::RAW */
#define DIR_LONG  0x80          /* firmware DIR_FORMAT::LONG */
#define LONG_WIDE 37            /* width of a long line */
#define KEY_LEN   24            /* leading characters that pair two passes */
#define LINE_LEN  80

#define ERR_EOF   136

#ifndef NET_EOL_9B
#define NET_EOL_9B 0            /* 1 where the FujiNet ends lines in 0x9B */
#endif

uint8_t net_xlat;

#ifndef NET_SPEC
#define NET_SPEC 260
#endif
static char spec[NET_SPEC];     /* "N1:" and a URL; some buses send 256 bytes of it, whatever is there */
static char unit[4] = "N1:";
static uint8_t chunk[NET_CHUNK];
static uint8_t cpos, clen;
static uint8_t cend;            /* the stream has ended */
static char line[LINE_LEN + 1];
static uint8_t over;            /* the last line did not fit */

static uint8_t fail(void)
{
    ft_oserr = nw_status.errcode;
    ft_errfar = 1;
    return FT_E_IO;
}

/*
 * Nothing read is the end only if nothing was waiting. With bytes there,
 * the read's answer was lost on the way (fujinet-lib gives 0 for that
 * too), and to go on would leave a shorter file or list behind with no
 * word said. NET_LOST is the timeout's number.
 */
static uint8_t lost(void)
{
    ft_oserr = NET_LOST;
    ft_errfar = 1;
    return FT_E_IO;
}

/* ask the unit what went wrong */
static uint8_t fail_ask(void)
{
    uint16_t avail;
    uint8_t conn, code;

    code = 0;
    network_status(unit, &avail, &conn, &code);
    ft_oserr = code;
    ft_errfar = 1;
    return FT_E_IO;
}

static uint8_t make_spec(uint8_t hnd, const char *url)
{
    if (!NET_THERE())
        return FT_E_NONET;
    if (strlen(url) > NET_SPEC - 10)
        return FT_E_NAME;
    unit[1] = (char) ('1' + hnd);
    memcpy(spec, unit, 3);
    strcpy(spec + 3, url);
    return FT_OK;
}

#ifdef SEG_LIST                        /* a platform's overlay for listing */
#pragma code-name (push, SEG_LIST)
#pragma rodata-name (push, SEG_LIST)
#endif
/*
 * The next line of a listing into out, at most max characters. Lines end in
 * CR LF, or in 0x9B from an Atari's FujiNet. With split, a 0x9B ends a line
 * anywhere: long entries carry one in the middle, and the caller joins the
 * halves. Empty lines are skipped.
 */
static uint8_t get_line(char *out, uint8_t max, uint8_t *lenp, uint8_t split)
{
    uint8_t len = 0;
    uint8_t chr;
    int16_t got;

    over = 0;
    for (;;) {
        if (cpos == clen) {
            if (cend)
                break;
            got = network_read_nb(unit, chunk, NET_CHUNK);
            if (got <= 0) {
                cend = 1;
                if (got == 0 && nw_status.avail)
                    return lost();
                if (got < 0 || (nw_status.errcode > 1 && nw_status.errcode != ERR_EOF))
                    return fail();
                break;
            }
            clen = (uint8_t) got;
            cpos = 0;
        }
        chr = chunk[cpos++];
        if ((chr == CH_EOL && split) || chr == CH_CR || chr == CH_LF) {
            if (len)
                break;
            continue;
        }
        if (len < max)
            out[len++] = (char) chr;
        else
            over = 1;
    }
    out[len] = 0;
    *lenp = len;
    return len ? FT_OK : FT_EOF;
}

/*
 * The size at the end of a long line: "1234", "12K" or "1.5M", then one
 * space. Sets rec.size and the size flags; 0 if there is no size there.
 */
static uint8_t long_size(const char *text, uint8_t len)
{
    uint32_t num = 0;
    uint8_t tenth = 0;
    uint8_t pos;
    char unitc;

    if (len < 2 || text[len - 1] != ' ')
        return 0;
    pos = (uint8_t) (len - 1);
    unitc = text[pos - 1];
    if (unitc == 'K' || unitc == 'M')
        --pos;
    if (!pos || text[pos - 1] < '0' || text[pos - 1] > '9')
        return 0;
    if (unitc == 'M') {
        if (pos < 3 || text[pos - 2] != '.')
            return 0;
        tenth = (uint8_t) (text[pos - 1] - '0');
        pos -= 2;
    }
    len = pos;
    while (pos && text[pos - 1] >= '0' && text[pos - 1] <= '9')
        --pos;
    if (pos == len || (pos && text[pos - 1] != ' '))
        return 0;
    while (pos < len)
        num = num * 10 + (uint8_t) (text[pos++] - '0');
    rec.flags |= REC_SIZE;
    if (unitc == 'K') {
        num <<= 10;
        rec.flags |= REC_ABOUT;
    } else if (unitc == 'M') {
        num = (num << 20) + (uint32_t) (tenth * 104858UL);
        rec.flags |= REC_ABOUT;
    }
    rec.size = num;
    return 1;
}

uint8_t net_list_open(const char *url)
{
    uint8_t err = make_spec(0, url);

    if (err != FT_OK)
        return err;
    cpos = clen = cend = 0;
    if (network_open(spec, OPEN_MODE_DIRECTORY, DIR_RAW) != FN_ERR_OK)
        return fail_ask();
    return FT_OK;
}

uint8_t net_list_next(void)
{
    uint8_t len, err;

    for (;;) {
        err = get_line(rec.name, FT_NAME_LEN, &len, NET_EOL_9B);
        if (err != FT_OK)
            return err;
        rec.flags = 0;
        rec.size = 0;
        if ((len == LONG_WIDE || len == 2 * LONG_WIDE + 1) && rec.name[len - 1] == ' ') {
            /* old firmware: a long line. Its size, then its padding, go. */
            if (rec.name[0] == ' ')
                continue;               /* second half of the entry before */
            if (len > LONG_WIDE && (uint8_t) rec.name[LONG_WIDE] == 0x9B)
                rec.name[LONG_WIDE] = ' ';
            if (long_size(rec.name, len)) {
                --len;
                while (len && rec.name[len - 1] != ' ')
                    --len;
            }
            while (len && rec.name[len - 1] == ' ')
                --len;
            if (!len)
                continue;
        }
        if (rec.name[len - 1] == '/') {
            rec.flags |= REC_DIR;
            rec.flags &= (uint8_t) ~(REC_SIZE | REC_ABOUT);
            --len;
        }
        if (!len || over)
            continue;                   /* a name too long to work with */
        rec.name[len] = 0;
        rec.len = len;
        return FT_OK;
    }
}

void net_list_close(void)
{
    network_close(unit);
}

/*
 * Second pass. Entry by entry the long listing runs in step with the list:
 * an entry whose first characters are not the next record's was filtered
 * out of the list and is skipped. A key press ends the pass early.
 */
uint8_t net_sizes(uint8_t lst)
{
    static char key[KEY_LEN + 1];
    uint16_t idx = 0;
    uint32_t size = 0;
    uint8_t flags = 0;
    uint8_t have = 0;
    uint8_t len, err, cmp;

    if (sto_get(lst, 0) == FT_OK && (rec.flags & REC_UP))
        idx = 1;
    if (idx == sto_count[lst])
        return FT_OK;

    /* spec still holds the directory from net_list_open */
    unit[1] = '1';
    cpos = clen = cend = 0;
    if (network_open(spec, OPEN_MODE_DIRECTORY, DIR_LONG) != FN_ERR_OK)
        return fail_ask();

    for (;;) {
        err = get_line(line, LINE_LEN, &len, 1);
        if (err != FT_OK && err != FT_EOF)
            break;
        if (err == FT_OK && line[0] == ' ') {
            /* second half of a long entry: it carries the size */
            rec.flags = 0;
            if (have && long_size(line, len)) {
                size = rec.size;
                flags = rec.flags;
            }
            continue;
        }
        if (have) {
            /* the entry before is complete: pair it with the list */
            if (idx < sto_count[lst] && sto_get(lst, idx) == FT_OK) {
                cmp = rec.len;
                if (cmp >= KEY_LEN)
                    cmp = KEY_LEN;
                else if (rec.flags & REC_DIR)
                    rec.name[cmp++] = '/';
                if (!memcmp(rec.name, key, cmp)) {
                    if (!(rec.flags & REC_DIR)) {
                        rec.flags |= flags;
                        rec.size = size;
                        sto_set(lst, idx);
                    }
                    ++idx;
                }
            }
            have = 0;
            if (!(idx & 7) && ui_tick(idx)) {
                err = FT_E_STOP;
                break;
            }
        }
        if (err == FT_EOF)
            break;
        memset(key, 0, sizeof(key));
        memcpy(key, line, len < KEY_LEN ? len : KEY_LEN);
        rec.flags = 0;
        rec.size = 0;
        flags = 0;
        size = 0;
        if (!over && long_size(line, len)) {
            size = rec.size;
            flags = rec.flags;
        }
        have = 1;
    }
    network_close(unit);
    return (err == FT_EOF && idx == sto_count[lst]) ? FT_OK : FT_E_STOP;
}

#ifdef SEG_LIST
#pragma code-name (pop)
#pragma rodata-name (pop)
#endif

/*
 * NET_RETRY, on a bus that has no second try of its own (the H89's): a
 * read or write whose answer was lost is made again, that many times in
 * all, from where the file had come to, which the FujiNet is told with a
 * seek. Only for bytes copied as they are: with line ends being changed
 * the place in the file is not ours to know.
 */
#ifdef NET_RETRY
static uint32_t came[2];                /* bytes of each file read or written */
static uint8_t  plain[2];               /* copied as they are */

static uint8_t again(uint8_t hnd)
{
    return plain[hnd] && network_seek(unit, came[hnd]) == FN_ERR_OK;
}
#endif

uint8_t net_open(uint8_t hnd, const char *url, uint8_t mode)
{
    static const uint8_t trans[3] = { OPEN_TRANS_NONE, OPEN_TRANS_LF, OPEN_TRANS_CRLF };
    uint8_t err = make_spec(hnd, url);

    if (err != FT_OK)
        return err;
#ifdef NET_SHARE
    if (hnd)
        net_two();
#endif
    if (network_open(spec, mode == FM_READ ? OPEN_MODE_READ : OPEN_MODE_WRITE,
                     trans[net_xlat]) != FN_ERR_OK)
        return fail_ask();
#ifdef NET_RETRY
    came[hnd] = 0;
    plain[hnd] = net_xlat == XLT_NONE;
#endif
    return FT_OK;
}

/* bytes read, 0 at the end of the file, -1 on an error */
int16_t net_read(uint8_t hnd, uint8_t *buf, uint16_t len)
{
    int16_t got;

#ifdef NET_RETRY
    uint8_t tries = NET_RETRY;
#endif

    unit[1] = (char) ('1' + hnd);
    for (;;) {
        got = network_read(unit, buf, len);
        if (got != 0 || !nw_status.avail)
            break;
#ifdef NET_RETRY
        if (--tries && again(hnd))
            continue;
#endif
        lost();
        return -1;
    }
    if (got < 0 || (got == 0 && nw_status.errcode > 1 && nw_status.errcode != ERR_EOF)) {
        fail();
        return -1;
    }
#ifdef NET_RETRY
    came[hnd] += (uint16_t) got;
#endif
    return got;
}

uint8_t net_write(uint8_t hnd, const uint8_t *buf, uint16_t len)
{
#ifdef NET_RETRY
    uint8_t tries = NET_RETRY;
#endif

    unit[1] = (char) ('1' + hnd);
    while (network_write(unit, buf, len) != FN_ERR_OK) {
#ifdef NET_RETRY
        if (--tries && again(hnd))
            continue;
#endif
        return fail_ask();
    }
#ifdef NET_RETRY
    came[hnd] += len;
#endif
    return FT_OK;
}

uint8_t net_close(uint8_t hnd)
{
    unit[1] = (char) ('1' + hnd);
    if (network_close(unit) != FN_ERR_OK)
        return fail_ask();
    return FT_OK;
}

uint8_t net_delete(const char *url)
{
    uint8_t err = make_spec(0, url);

    if (err != FT_OK)
        return err;
    if (network_fs_delete(spec) != FN_ERR_OK)
        return fail_ask();
    return FT_OK;
}

/* the device takes "old,new": new is a bare name in the same directory */
uint8_t net_rename(const char *url, const char *name)
{
    uint8_t err = make_spec(0, url);
    uint16_t len;

    if (err != FT_OK)
        return err;
    len = (uint16_t) strlen(spec);
    if (len + strlen(name) > NET_SPEC - 6)
        return FT_E_NAME;
    spec[len] = ',';
    strcpy(spec + len + 1, name);
    if (network_fs_rename(spec) != FN_ERR_OK)
        return fail_ask();
    return FT_OK;
}

uint8_t net_mkdir(const char *url)
{
    uint8_t err = make_spec(0, url);

    if (err != FT_OK)
        return err;
    if (network_fs_mkdir(spec) != FN_ERR_OK)
        return fail_ask();
    return FT_OK;
}

uint8_t net_rmdir(const char *url)
{
    uint8_t err = make_spec(0, url);

    if (err != FT_OK)
        return err;
    if (network_fs_rmdir(spec) != FN_ERR_OK)
        return fail_ask();
    return FT_OK;
}
#endif

/* length of "scheme://host/", the part of a URL that is never left */
uint8_t net_root(const char *url)
{
    uint8_t pos = 0;

    while (url[pos] && url[pos] != ':')
        ++pos;
    if (url[pos])
        pos += 3;
    while (url[pos] && url[pos] != '/')
        ++pos;
    if (url[pos])
        ++pos;
    return pos;
}

#if !defined(OWN_LOGIN) && !defined(NET_NIO)
void net_login(const char *user, const char *pass)
{
    if (!NET_THERE())
        return;
    unit[1] = '1';
    network_set_username(unit, user);
    network_set_password(unit, pass);
    unit[1] = '2';
    network_set_username(unit, user);
    network_set_password(unit, pass);
}
#endif
