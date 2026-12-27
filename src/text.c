/*
 * Wildcards and small text helpers. No stdio: printf costs 2K on a 6502.
 */
#include "ft.h"

#ifdef CODE_SEG_TEXT                    /* a platform's own segment for this module */
#pragma code-name (CODE_SEG_TEXT)
#endif

uint8_t txt_upper(uint8_t chr)
{
    if (chr >= 'a' && chr <= 'z')
        return chr - 32;
    return chr;
}

uint8_t wld_has(const char *text)
{
    for (; *text; ++text)
        if (*text == '*' || *text == '?')
            return 1;
    return 0;
}

/*
 * One mask against one name, case ignored. A name with no dot is treated
 * as ending in one, so "*.*" finds README as it does on DOS.
 */
static uint8_t one_mask(const char *mask, uint8_t mlen, const char *name)
{
    const char *star = 0;       /* mask position after the last '*' */
    const char *back = 0;       /* name position to retry from */
    const char *mend = mask + mlen;
    uint8_t dotless = 1;
    uint8_t chr;

    for (back = name; *back; ++back)
        if (*back == '.')
            dotless = 0;
    back = 0;

    for (;;) {
        chr = (uint8_t) *name;
        if (mask != mend && *mask == '*') {
            star = ++mask;
            back = name;
            continue;
        }
        if (chr == 0) {
            if (mask == mend)
                return 1;
            if (dotless && *mask == '.') {
                dotless = 0;    /* the dot a dotless name ends in */
                ++mask;
                continue;
            }
            return 0;
        }
        if (mask != mend &&
            (*mask == '?' || txt_upper((uint8_t) *mask) == txt_upper(chr))) {
            ++mask;
            ++name;
            continue;
        }
        if (!star)
            return 0;
        mask = star;
        name = ++back;
    }
}

/* mask is one pattern or several split by commas; empty matches all */
uint8_t wld_match(const char *mask, const char *name)
{
    const char *end;

    if (!*mask)
        return 1;
    for (;;) {
        for (end = mask; *end && *end != ','; ++end)
            ;
        if (end != mask && one_mask(mask, (uint8_t) (end - mask), name))
            return 1;
        if (!*end)
            return 0;
        mask = end + 1;
    }
}

void txt_long(char *out, uint32_t num)
{
    char tmp[11];
    uint8_t pos = 0;

    do {
        tmp[pos++] = (char) ('0' + (uint8_t) (num % 10));
        num /= 10;
    } while (num);
    while (pos)
        *out++ = tmp[--pos];
    *out = 0;
}

void txt_num(char *out, uint16_t num)
{
    txt_long(out, num);
}

/*
 * A size in five columns, right aligned, no NUL: "  512", " 9999", "  12K",
 * " 999K", " 1.2M", " 123M". Unknown sizes are blank, directories "<DIR>".
 */
void txt_size(char *out, uint32_t size, uint8_t flags)
{
    char tmp[8];
    uint16_t kilo;
    uint8_t len;
    char unit = 0;

    memset(out, ' ', 5);
    if (flags & REC_DIR) {
        memcpy(out, (flags & REC_UP) ? " <UP>" : "<DIR>", 5);
        return;
    }
    if (!(flags & REC_SIZE))
        return;
    if (size < 10000 && !((flags & REC_ABOUT) && size >= 1024)) {
        txt_num(tmp, (uint16_t) size);
    } else if (size < 1024000UL) {
        txt_num(tmp, (uint16_t) (size >> 10));
        unit = 'K';
    } else {
        kilo = (uint16_t) (size >> 10);         /* up to 64G is plenty */
        if (size >= 0x04000000UL) {
            txt_num(tmp, (uint16_t) (size >> 20));
        } else if (kilo < 10189) {       /* under 9.95M: one decimal */
            len = (uint8_t) (((kilo & 1023) * 10 + 512) >> 10);
            kilo >>= 10;
            if (len == 10) {
                len = 0;
                ++kilo;
            }
            tmp[0] = (char) ('0' + kilo);
            tmp[1] = '.';
            tmp[2] = (char) ('0' + len);
            tmp[3] = 0;
        } else {
            txt_num(tmp, kilo >> 10);
        }
        unit = 'M';
    }
    len = (uint8_t) strlen(tmp);
    if (unit)
        tmp[len++] = unit;
    memcpy(out + 5 - len, tmp, len);
}

/* a URL has "://" after a run of letters and digits */
uint8_t txt_remote(const char *text)
{
    uint8_t cnt = 0;

    for (; *text; ++text, ++cnt) {
        if (*text == ':')
            return cnt > 1 && text[1] == '/' && text[2] == '/';
        if (!((*text >= 'A' && *text <= 'Z') || (*text >= 'a' && *text <= 'z') ||
              (*text >= '0' && *text <= '9')))
            return 0;
    }
    return 0;
}

/* copy at most max characters and always end the string */
void txt_copy(char *out, const char *text, uint8_t max)
{
    while (max && *text) {
        *out++ = *text++;
        --max;
    }
    *out = 0;
}

#ifndef NO_FIT83
/*
 * Make a name fit an 8.3 file system, in place: capitals, letters and
 * digits only ('_' too when loose), eight before the last dot and three
 * after. A name that must start with a letter (not loose) gets an X.
 */
void txt_fit83(char *name, uint8_t loose)
{
    char out[13];
    const char *dot = 0;
    const char *ptr;
    uint8_t len = 0, ext = 0, chr, lim = 8;

    for (ptr = name; *ptr; ++ptr)
        if (*ptr == '.')
            dot = ptr;
    for (ptr = name; *ptr; ++ptr) {
        if (ptr == dot) {
            if (!len || !ptr[1])
                break;
            out[len++] = '.';
            ext = len;
            lim = (uint8_t) (len + 3);
            continue;
        }
        chr = txt_upper((uint8_t) *ptr);
        if (!((chr >= 'A' && chr <= 'Z') || (chr >= '0' && chr <= '9') ||
              (loose && chr == '_')))
            continue;
        if (!len && !loose && chr <= '9')
            out[len++] = 'X';
        if (len < lim)
            out[len++] = (char) chr;
    }
    if (ext && ext == len)
        --len;                          /* nothing usable after the dot */
    out[len] = 0;
    strcpy(name, out);
}
#endif
