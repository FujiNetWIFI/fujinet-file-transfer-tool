/*
 * The remote file system on fujinet-nio: whatever its FileDevice reaches
 * (persist:, sd0:, flash:, TNFS), through fujinet-nio-lib.
 *
 * Nothing is held open on the FujiNet between calls, so handles here are
 * only a name and a place.
 * Errors are given the N: device's numbers, which net_error() has words for.
 */
#include "nio.h"

#define ERR_IO     144
#define ERR_UNSUP  146
#define ERR_THERE  151
#define ERR_FULL   162
#define ERR_URL    165
#define ERR_DENIED 167
#define ERR_GONE   170
/*
 * No answer, or the FujiNet's own wait ran out. Not NET_LOST, which has
 * pan_load() ask again: FUJINET.SYS has done that by now, 15 seconds each.
 */
#define ERR_TIME   202

uint8_t net_xlat;

uint8_t nio_buf[NIO_BUF];
fn_file_io_t nio_io = { nio_buf, NIO_BUF };

typedef struct {
    char     url[BUF_LEN];
    uint32_t pos;                       /* bytes read or written so far */
    uint32_t size;                      /* what a file being read should have */
    uint8_t  mode;                      /* FM_*, while open */
    uint8_t  xlat;
    uint8_t  cr;                        /* the last byte read, or one held back, is a CR */
} remote;

static remote files[2];
static char here[BUF_LEN];              /* the URL of a call that opens nothing */
static char other[BUF_LEN];             /* a new name */

static uint8_t error(uint8_t code)
{
    ft_oserr = code;
    ft_errfar = 1;
    return FT_E_IO;
}

/* a library result as an error; refused is what a plain "no" means here */
static uint8_t fail(uint8_t res, uint8_t refused)
{
    if (NIO_LOST())
        return error(ERR_TIME);
    switch (res) {
    case FN_ERR_IO:
        return error(refused);
    case FN_ERR_NOT_FOUND:              /* no such file system */
    case FN_ERR_INVALID:
        return error(ERR_URL);
    case FN_ERR_UNSUPPORTED:
        return error(ERR_UNSUP);
    case FN_ERR_BUSY:
    case FN_ERR_NOT_READY:
    case FN_ERR_TIMEOUT:
        return error(ERR_TIME);
    }
    return error(ERR_IO);
}

/*
 * Take a URL into out, its scheme in small letters: the firmware finds the
 * file system of "TNFS://" and then does not know the URL for one of its.
 */
static uint8_t take(char *out, const char *url)
{
    if (!NET_THERE())
        return FT_E_NONET;
    if (strlen(url) >= BUF_LEN)
        return FT_E_NAME;
    strcpy(out, url);
    for (; *out && *out != ':'; ++out)
        if (*out >= 'A' && *out <= 'Z')
            *out += 'a' - 'A';
    return FT_OK;
}

static uint8_t look(const char *url, fn_file_stat_t *info)
{
    uint8_t res;

    res = fn_file_stat(&nio_io, url, info);
    return res == FN_OK ? FT_OK : fail(res, ERR_GONE);
}

/* 1 = there, 0 = not there, or no telling */
static uint8_t there(const char *url)
{
    fn_file_stat_t info;

    return look(url, &info) == FT_OK && (info.flags & FN_FILE_EXISTS);
}

#ifdef __MSDOS__
/* FUJINET.SYS is loaded: is fujinet-nio at the other end of it? */
uint8_t nio_there(void)
{
    static fn_fuji_info_t info;
    uint8_t res = fn_init();

    if (res == FN_OK)
        res = fn_fuji_get_info(&info);
    return res == FN_OK || res == FN_ERR_UNSUPPORTED;
}
#endif

/* ---- listings ---- */

/*
 * The FujiNet sorts a directory and hands it out in pages, as many whole
 * ones as an answer holds. Pages this small always fit, and several come
 * at once when names are short.
 */
#define PAGE_FILES 4
#define PAGES_ROOM (NIO_BUF - 12)       /* an answer less its head */

typedef char pages_fit[3 + PAGE_FILES * (10 + FT_NAME_LEN) <= PAGES_ROOM ? 1 : -1];

static uint8_t  lbuf[NIO_BUF];          /* its own: the store may swap while a list is read */
static char     lurl[BUF_LEN];
static uint16_t lpage;                  /* the next page to ask for */
static uint8_t  lmore;                  /* there are pages after those held */
static uint8_t  lpages, lfiles;         /* pages held, entries left in this one */
static const uint8_t *lptr, *lend;

static uint8_t fetch(uint8_t flags)
{
    static fn_file_io_t io = { lbuf, NIO_BUF };
    fn_list_pages_req_t req;
    fn_list_pages_t got;
    uint8_t res;

    memset(&req, 0, sizeof(req));
    req.start_page = lpage;
    req.page_size = PAGE_FILES;
    req.max_payload = PAGES_ROOM;
    req.flags = (uint8_t) (FN_LIST_SORT | FN_LIST_DIRS_FIRST | flags);
    req.max_name = FT_NAME_LEN;
    lpages = lfiles = lmore = 0;
    res = fn_file_list_pages(&io, lurl, &req, &got);
    if (res != FN_OK)
        return fail(res, ERR_GONE);
    lpages = got.page_count;
    lmore = got.flags & FN_LIST_PAGES_MORE;
    lptr = got.pages;
    lend = lptr + got.pages_len;
    lpage += lpages;
    return lmore && !lpages ? error(ERR_IO) : FT_OK;
}

uint8_t net_list_open(const char *url)
{
    uint8_t err = take(lurl, url);

    if (err != FT_OK)
        return err;
    lpage = 0;
    return fetch(FN_LIST_REFRESH);
}

static uint32_t get32(const uint8_t *ptr)
{
    return (uint32_t) ptr[0] | ((uint32_t) ptr[1] << 8) | ((uint32_t) ptr[2] << 16) |
           ((uint32_t) ptr[3] << 24);
}

/* seconds since 1970 as the date and time DOS keeps, in rec */
static void dated(uint32_t when)
{
    static const uint8_t months[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    uint16_t days, len, secs;
    uint8_t year = 0, month = 0;

    if (when < 315532800UL)             /* before 1980 */
        return;
    when = (uint32_t) (when - 315532800UL);
    days = (uint16_t) (when / 86400UL);
    when %= 86400UL;
    for (;;) {
        len = (year & 3) || year == 120 ? 365 : 366;    /* 2100 is no leap year */
        if (days < len)
            break;
        days -= len;
        ++year;
    }
    for (;;) {
        secs = months[month];
        if (month == 1 && len == 366)
            ++secs;
        if (days < secs)
            break;
        days -= secs;
        ++month;
    }
    rec.date = (uint16_t) ((year << 9) | ((month + 1) << 5) | (days + 1));
    secs = (uint16_t) (when % 3600);
    rec.time = (uint16_t) (((uint16_t) (when / 3600) << 11) | ((secs / 60) << 5) |
                           ((secs % 60) >> 1));
    rec.flags |= REC_DATE;
}

uint8_t net_list_next(void)
{
    uint8_t flags, len, err;

    for (;;) {
        while (!lfiles) {
            if (!lpages) {
                if (!lmore)
                    return FT_EOF;
                err = fetch(0);
                if (err != FT_OK)
                    return err;
                continue;
            }
            if (lend - lptr < 3)
                return error(ERR_IO);
            lfiles = *lptr;
            lptr += 3;
            --lpages;
        }
        if (lend - lptr < 10 || lend - lptr < 10 + lptr[1])
            return error(ERR_IO);
        flags = lptr[0];
        len = lptr[1];
        lptr += 2 + len;
        --lfiles;
        if ((flags & FN_LIST_ENTRY_NAME_CUT) || !len || len > FT_NAME_LEN) {
            lptr += 8;
            continue;                   /* a name too long to work with */
        }
        memcpy(rec.name, lptr - len, len);
        rec.name[len] = 0;
        rec.len = len;
        rec.flags = (flags & FN_LIST_ENTRY_DIR) ? REC_DIR : REC_SIZE;
        rec.size = (flags & FN_LIST_ENTRY_DIR) ? 0 : get32(lptr);
        dated(get32(lptr + 4));
        lptr += 8;
        if (!strcmp(rec.name, ".") || !strcmp(rec.name, ".."))
            continue;
        return FT_OK;
    }
}

void net_list_close(void)
{
    lpages = lfiles = lmore = 0;
}

/* the listing had the sizes */
uint8_t net_sizes(uint8_t lst)
{
    (void) lst;
    return FT_OK;
}

/* ---- files ---- */

/* up to len bytes; fewer only at the end of the file. A FN_* result. */
static uint8_t get(const char *url, uint32_t pos, uint8_t *buf, uint16_t len, uint16_t *got)
{
    fn_file_read_t ans;
    uint16_t want;
    uint8_t res;

    *got = 0;
    while (*got < len) {
        want = len - *got;
        if (want > NIO_BUF - 10)
            want = NIO_BUF - 10;
        res = fn_file_read(&nio_io, url, pos + *got, buf + *got, want, &ans);
        if (res != FN_OK)
            return res;
        *got += ans.bytes_read;
        if (!ans.bytes_read || (ans.flags & FN_FILE_EOF))
            break;
    }
    return FN_OK;
}

uint8_t nio_get(const char *url, uint32_t pos, uint8_t *buf, uint16_t len)
{
    uint16_t got;
    uint8_t res = get(url, pos, buf, len, &got);

    if (res != FN_OK)
        return fail(res, ERR_IO);
    return got == len ? FT_OK : error(ERR_IO);
}

uint8_t nio_put(const char *url, uint32_t pos, const uint8_t *buf, uint16_t len)
{
    fn_file_write_t ans;
    uint16_t room = (uint16_t) (NIO_BUF - 9 - strlen(url));
    uint16_t part;
    uint8_t res;

    while (len) {
        part = len < room ? len : room;
        res = fn_file_write(&nio_io, url, pos, buf, part, &ans);
        if (res != FN_OK)
            return fail(res, ERR_IO);
        if (!ans.bytes_written)
            return error(ERR_FULL);
        pos += ans.bytes_written;
        buf += ans.bytes_written;
        len -= ans.bytes_written;
    }
    return FT_OK;
}

uint8_t net_open(uint8_t hnd, const char *url, uint8_t mode)
{
    remote *file = &files[hnd];
    fn_file_stat_t info;
    fn_file_write_t ans;
    uint8_t err = take(file->url, url);
    uint8_t res;

    if (err != FT_OK)
        return err;
    url = file->url;
    file->pos = file->size = 0;
    file->xlat = net_xlat;
    file->cr = 0;
    file->mode = mode;
    if (mode == FM_READ) {
        err = look(url, &info);
        if (err != FT_OK)
            return err;
        if (!(info.flags & FN_FILE_EXISTS) || (info.flags & FN_FILE_IS_DIR))
            return error(ERR_GONE);
        if (info.size_bytes_high)
            return error(ERR_UNSUP);
        file->size = info.size_bytes;
        return FT_OK;
    }
    /* nothing written at the start makes the file, or empties it */
    res = fn_file_write(&nio_io, url, 0, 0, 0, &ans);
    return res == FN_OK ? FT_OK : fail(res, ERR_DENIED);
}

/* bytes read, 0 at the end of the file, -1 on an error */
int16_t net_read(uint8_t hnd, uint8_t *buf, uint16_t len)
{
    remote *file = &files[hnd];
    uint16_t want = file->xlat == XLT_LF ? len / 2 : len;
    uint8_t *in = buf + (len - want);
    uint8_t *out = buf;
    uint16_t got, idx;
    uint8_t res;

    res = get(file->url, file->pos, in, want, &got);
    if (res != FN_OK) {
        fail(res, ERR_IO);
        return -1;
    }
    file->pos += got;
    /* the firmware ends a file early when its server goes away: not the end */
    if (got < want && file->pos < file->size) {
        error(ERR_IO);
        return -1;
    }
    if (file->xlat != XLT_LF)
        return (int16_t) got;
    /* LF there, CR LF here: spread out from the back half of the buffer */
    for (idx = 0; idx < got; ++idx) {
        res = in[idx];
        if (res == CH_LF && !file->cr)
            *out++ = CH_CR;
        *out++ = res;
        file->cr = res == CH_CR;
    }
    return (int16_t) (out - buf);
}

static uint8_t put(remote *file, const uint8_t *buf, uint16_t len)
{
    uint8_t err = nio_put(file->url, file->pos, buf, len);

    file->pos += len;
    return err;
}

uint8_t net_write(uint8_t hnd, const uint8_t *buf, uint16_t len)
{
    static uint8_t text[128];
    remote *file = &files[hnd];
    uint8_t cnt = 0;
    uint8_t chr, err;

    if (file->xlat != XLT_LF)
        return put(file, buf, len);
    /* CR LF here, LF there: a CR waits to see what comes after it */
    while (len--) {
        chr = *buf++;
        if (file->cr && chr != CH_LF)
            text[cnt++] = CH_CR;
        file->cr = chr == CH_CR;
        if (!file->cr)
            text[cnt++] = chr;
        if (cnt > sizeof(text) - 2) {
            err = put(file, text, cnt);
            if (err != FT_OK)
                return err;
            cnt = 0;
        }
    }
    return put(file, text, cnt);
}

/* a full disk may show only now: what was written has to be there */
uint8_t net_close(uint8_t hnd)
{
    static const uint8_t last = CH_CR;
    remote *file = &files[hnd];
    fn_file_stat_t info;
    uint8_t err;

    if (file->mode == FM_READ)
        return FT_OK;
    if (file->xlat == XLT_LF && file->cr) {
        err = put(file, &last, 1);
        if (err != FT_OK)
            return err;
    }
    err = look(file->url, &info);
    if (err != FT_OK)
        return err;
    return info.size_bytes == file->pos ? FT_OK : error(ERR_FULL);
}

/*
 * FUJINET.SYS sends a request again when its answer was lost, and the
 * second time the entry is gone already: so on a "no", what is there now
 * decides.
 */
static uint8_t drop(const char *url, uint8_t flags)
{
    uint8_t err = take(here, url);
    uint8_t res;

    if (err != FT_OK)
        return err;
    res = fn_file_delete(&nio_io, here, flags);
    if (res == FN_OK)
        return FT_OK;
    err = fail(res, ERR_DENIED);
    if (ft_oserr == ERR_DENIED) {
        fn_file_stat_t info;

        err = look(here, &info);
        if (err == FT_OK && (info.flags & FN_FILE_EXISTS))
            err = error(ERR_DENIED);
    }
    return err;
}

uint8_t net_delete(const char *url)
{
    return drop(url, 0);
}

uint8_t net_rmdir(const char *url)
{
    return drop(url, FN_FILE_DELETE_DIR);
}

uint8_t net_rename(const char *url, const char *name)
{
    const char *cut;
    uint8_t err = take(here, url);
    uint8_t res, taken;
    uint16_t len;

    if (err != FT_OK)
        return err;
    cut = strrchr(here, '/');
    if (!cut)
        return FT_E_NAME;
    len = (uint16_t) (cut - here) + 1;
    /* both names go in one request */
    if (len + strlen(name) >= BUF_LEN || strlen(here) + len + strlen(name) > NIO_BUF - 5)
        return FT_E_NAME;
    memcpy(other, here, len);
    strcpy(other + len, name);
    res = fn_file_rename(&nio_io, here, other, &taken);
    if (res == FN_OK)
        return taken ? error(ERR_THERE) : FT_OK;
    err = fail(res, ERR_DENIED);
    if (ft_oserr == ERR_DENIED && !there(here))
        return there(other) ? FT_OK : error(ERR_GONE);
    return err;
}

uint8_t net_mkdir(const char *url)
{
    uint8_t err = take(here, url);
    uint8_t res;

    if (err != FT_OK)
        return err;
    res = fn_file_mkdir(&nio_io, here, 0);
    if (res == FN_OK)
        return FT_OK;
    err = fail(res, ERR_DENIED);
    if (ft_oserr == ERR_DENIED && there(here))
        return error(ERR_THERE);
    return ft_oserr == ERR_DENIED ? error(ERR_DENIED) : err;
}
