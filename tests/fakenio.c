/*
 * A stand-in fujinet-nio for host tests, at the packet level: fn_raw_call()
 * answers FileDevice and HostService requests out of a directory, as
 * docs/file_device_protocol.md has them, so fujinet-nio-lib's own encoders
 * are tested too. "tnfs://host/path" is <root>/host/path and "persist:"
 * (or "sd:") is <root>/SD. The library's TCP calls are faked whole.
 */
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fujinet-nio.h>
#include <fn_protocol.h>
#include <fn_raw.h>
#include "fakenio.h"

#define MOST 512                        /* what FUJINET.SYS carries */

const char *fake_root = ".";
int fake_nosd, fake_old, fake_deaf, fake_twice, fake_lost;
long fake_cut, fake_room = -1;
const char *fake_slots[8];
char fake_sent[256];
int fake_sentlen;

static unsigned get16(const uint8_t *ptr) { return (unsigned) (ptr[0] | (ptr[1] << 8)); }
static unsigned long get32(const uint8_t *ptr) { return get16(ptr) | ((unsigned long) get16(ptr + 2) << 16); }
static void put16(uint8_t *ptr, unsigned long val) { ptr[0] = (uint8_t) val; ptr[1] = (uint8_t) (val >> 8); }
static void put32(uint8_t *ptr, unsigned long val) { put16(ptr, val); put16(ptr + 2, val >> 16); }

/* a URI in a request to a host path; a status */
static uint8_t to_path(const uint8_t *text, unsigned len, char *out, size_t max)
{
    char uri[600];
    const char *rest;

    memcpy(uri, text, len);
    uri[len] = 0;
    rest = strchr(uri, ':');
    if (!rest)
        return FN_ERR_NOT_FOUND;
    ++rest;
    if (!strncasecmp(uri, "persist:", 8) || !strncasecmp(uri, "sd:", 3)) {
        if (fake_nosd)
            return FN_ERR_NOT_FOUND;
        while (*rest == '/')
            ++rest;
        snprintf(out, max, "%s/SD/%s", fake_root, rest);
    } else if (!strncmp(uri, "tnfs://", 7)) {
        snprintf(out, max, "%s/%s", fake_root, rest + 2);
    } else {
        return FN_ERR_NOT_FOUND;
    }
    return FN_OK;
}

typedef struct {
    char name[256];
    struct stat info;
} entry;

static int by_name(const void *one, const void *two)
{
    const entry *left = one, *right = two;
    int dirs = !!S_ISDIR(right->info.st_mode) - !!S_ISDIR(left->info.st_mode);

    return dirs ? dirs : strcasecmp(left->name, right->name);
}

static uint8_t list(const char *path, const uint8_t *arg, uint8_t *out, uint16_t *len)
{
    static entry *all;
    static size_t cnt;
    char full[2048];
    size_t cap = 0, first, idx, num, max;
    unsigned page = get16(arg), size = arg[2], room = get16(arg + 3), cut = arg[6] ? arg[6] : 220;
    uint8_t *at = out + 12, *head;
    struct dirent *ent;
    DIR *dir;

    if (!page) {                        /* the later pages come from the cache */
        dir = opendir(path);
        if (!dir)
            return FN_ERR_IO;
        free(all);
        all = 0;
        cnt = 0;
        while ((ent = readdir(dir))) {
            if (!strcmp(ent->d_name, ".") || !strcmp(ent->d_name, ".."))
                continue;
            if (cnt == cap)
                all = realloc(all, (cap = cap ? cap * 2 : 64) * sizeof(*all));
            snprintf(all[cnt].name, sizeof(all[cnt].name), "%s", ent->d_name);
            snprintf(full, sizeof(full), "%s/%s", path, ent->d_name);
            stat(full, &all[cnt++].info);
        }
        closedir(dir);
        if (cnt)
            qsort(all, cnt, sizeof(*all), by_name);
    }
    memset(out, 0, 12);
    out[0] = 1;
    put32(out + 4, cnt);
    put16(out + 8, page);
    out[10] = (uint8_t) size;
    for (first = (size_t) page * size; first < cnt; first += num) {
        num = cnt - first < size ? cnt - first : size;
        for (max = 3, idx = 0; idx < num; ++idx) {
            size_t nlen = strlen(all[first + idx].name);
            max += 10 + (nlen > cut ? cut : nlen);
        }
        if ((size_t) (at - out) - 12 + max > room) {
            out[1] = 1;
            break;
        }
        head = at;
        at += 3;
        for (idx = 0; idx < num; ++idx) {
            const entry *one = &all[first + idx];
            size_t nlen = strlen(one->name);

            *at = S_ISDIR(one->info.st_mode) ? 1 : 0;
            if (nlen > cut) {
                nlen = cut;
                *at |= 0x80;
            }
            at[1] = (uint8_t) nlen;
            memcpy(at + 2, one->name, nlen);
            at += 2 + nlen;
            put32(at, S_ISDIR(one->info.st_mode) ? 0 : (unsigned long) one->info.st_size);
            put32(at + 4, (unsigned long) one->info.st_mtime);
            at += 8;
        }
        head[0] = (uint8_t) num;
        put16(head + 1, (unsigned long) (at - head - 3));
        ++out[11];
    }
    *len = (uint16_t) (at - out);
    return FN_OK;
}

static uint8_t file_call(uint8_t cmd, const uint8_t *req, uint16_t rlen, uint8_t *out, uint16_t *len)
{
    char path[1024], dest[1024];
    unsigned ulen = get16(req + 1), num;
    const uint8_t *arg = req + 3 + ulen;
    unsigned long pos;
    struct stat info;
    uint8_t res;
    FILE *file;
    int bad;

    if (rlen < 3 + ulen || req[0] != 1 || !ulen)
        return FN_ERR_INVALID;
    if ((cmd == FN_CMD_FILE_DELETE || cmd == FN_CMD_FILE_RENAME) && fake_old)
        return FN_ERR_UNSUPPORTED;
    res = to_path(req + 3, ulen, path, sizeof(path));
    if (res != FN_OK)
        return res;
    bad = stat(path, &info);
    memset(out, 0, 20);
    out[0] = 1;
    *len = 4;
    switch (cmd) {
    case FN_CMD_FILE_STAT:
        if (!bad) {
            out[1] = S_ISDIR(info.st_mode) ? 3 : 2;
            put32(out + 4, S_ISDIR(info.st_mode) ? 0 : (unsigned long) info.st_size);
        }
        *len = 20;
        return FN_OK;
    case FN_CMD_FILE_LIST_PAGES:
        return list(path, arg, out, len);
    case FN_CMD_FILE_READ:
        pos = get32(arg);
        num = get16(arg + 4);
        if (fake_deaf) {
            fake_lost = 1;
            return FN_ERR_IO;
        }
        file = bad || S_ISDIR(info.st_mode) ? 0 : fopen(path, "rb");
        if (!file)
            return FN_ERR_IO;
        fseek(file, (long) pos, SEEK_SET);
        res = num > MOST - 10;
        if (!res) {
            unsigned got = (unsigned) fread(out + 10, 1, num, file);

            if (fake_cut && (long) (pos + got) > fake_cut)
                got = (long) pos < fake_cut ? (unsigned) (fake_cut - (long) pos) : 0;
            out[1] = got < num ? 1 : 2;
            put32(out + 4, pos);
            put16(out + 8, got);
            *len = (uint16_t) (10 + got);
        }
        fclose(file);
        return res ? FN_ERR_INVALID : FN_OK;
    case FN_CMD_FILE_WRITE:
        pos = get32(arg);
        num = get16(arg + 4);
        if (3 + ulen + 6 + num != rlen)
            return FN_ERR_INVALID;
        file = fopen(path, pos ? "r+b" : "wb");
        if (!file)
            return FN_ERR_IO;
        fseek(file, (long) pos, SEEK_SET);
        if (fake_room >= 0 && num > (unsigned long) fake_room)
            num = (unsigned) fake_room;
        num = (unsigned) fwrite(arg + 6, 1, num, file);
        if (fake_room >= 0)
            fake_room -= num;
        fclose(file);
        put32(out + 4, pos);
        put16(out + 8, num);
        *len = 10;
        return FN_OK;
    case FN_CMD_FILE_MKDIR:
        if (arg[0] & 1) {
            char cmdline[1100];

            snprintf(cmdline, sizeof(cmdline), "mkdir -p '%s'", path);
            return system(cmdline) ? FN_ERR_IO : FN_OK;
        }
        return mkdir(path, 0777) ? FN_ERR_IO : FN_OK;
    case FN_CMD_FILE_DELETE:
        if (bad)
            return FN_ERR_IO;
        if (!S_ISDIR(info.st_mode) != !(arg[0] & 1))
            return FN_ERR_INVALID;
        return (arg[0] & 1 ? rmdir(path) : unlink(path)) ? FN_ERR_IO : FN_OK;
    case FN_CMD_FILE_RENAME:
        if (rlen != 3 + ulen + 2 + get16(arg))
            return FN_ERR_INVALID;
        res = to_path(arg + 2, get16(arg), dest, sizeof(dest));
        if (res != FN_OK || bad)
            return res != FN_OK ? res : FN_ERR_IO;
        if (!stat(dest, &info)) {
            out[1] = 1;
            return FN_OK;
        }
        return rename(path, dest) ? FN_ERR_IO : FN_OK;
    }
    return FN_ERR_UNSUPPORTED;
}

/* HostService ListHistory: the slots as lines, a few bytes at a time */
static uint8_t host_call(const uint8_t *req, uint8_t *out, uint16_t *len)
{
    char text[1024] = "";
    unsigned pos = get16(req + 1), max = get16(req + 3), left, idx, num = 0;

    for (idx = 0; idx < 8; ++idx)
        if (fake_slots[idx])
            sprintf(text + strlen(text), "%u %s\n", num++, fake_slots[idx]);
    if (max > 20)
        max = 20;                       /* so that several calls are needed */
    left = (unsigned) strlen(text) - pos;
    out[0] = 1;
    out[1] = left > max;
    put16(out + 2, pos);
    put16(out + 4, left > max ? max : left);
    memcpy(out + 6, text + pos, left > max ? max : left);
    *len = (uint16_t) (6 + (left > max ? max : left));
    return FN_OK;
}

uint8_t fn_raw_call(uint8_t device, uint8_t command, const void *payload, uint16_t plen,
                    void *reply, uint16_t room, fn_raw_response_t *ans)
{
    static uint8_t req[MOST + 16], out[8192];
    uint16_t len = 0;

    fake_lost = 0;
    if (plen > MOST) {
        printf("    FAIL: a request of %u bytes is more than the driver takes\n", plen);
        exit(1);
    }
    memset(req, 0, sizeof(req));
    memcpy(req, payload, plen);
    if (device == 0xF0) {
        ans->status = host_call(req, out, &len);
    } else {
        if (fake_twice && (command == FN_CMD_FILE_DELETE || command == FN_CMD_FILE_RENAME))
            file_call(command, req, plen, out, &len);
        ans->status = file_call(command, req, plen, out, &len);
    }
    if (fake_lost)
        return FN_ERR_IO;
    if (ans->status)
        len = 0;
    if (len > MOST || len > room) {
        printf("    FAIL: an answer of %u bytes is more than fits\n", len);
        exit(1);
    }
    memcpy(reply, out, len);
    ans->payload_length = len;
    return FN_OK;
}

/* ---- the terminal's line: a file of what the far end says ---- */

static FILE *line;
static uint32_t came, went;

uint8_t fn_open(fn_handle_t *handle, uint8_t method, const char *url, uint8_t flags)
{
    char path[1024];

    (void) method;
    (void) flags;
    snprintf(path, sizeof(path), "%s/%s", fake_root, url + 6);
    line = strncmp(url, "tcp://", 6) ? 0 : fopen(path, "rb");
    came = went = 0;
    fake_sentlen = 0;
    *handle = 7;
    return line ? FN_OK : FN_ERR_IO;
}

uint8_t fn_read(fn_handle_t handle, uint32_t offset, uint8_t *buf, uint16_t max,
                uint16_t *got, uint8_t *flags)
{
    (void) handle;
    *got = 0;
    *flags = 0;
    if (offset != came)
        return FN_ERR_INVALID;
    *got = (uint16_t) fread(buf, 1, max > 5 ? 5 : max, line);   /* splits commands */
    came += *got;
    return *got ? FN_OK : FN_ERR_NOT_READY;
}

uint8_t fn_write(fn_handle_t handle, uint32_t offset, const uint8_t *data, uint16_t len,
                 uint16_t *written)
{
    (void) handle;
    if (offset != went)
        return FN_ERR_INVALID;
    memcpy(fake_sent + fake_sentlen, data, len);
    fake_sentlen += len;
    went += len;
    *written = len;
    return FN_OK;
}

uint8_t fn_close(fn_handle_t handle)
{
    (void) handle;
    if (line)
        fclose(line);
    line = 0;
    return FN_OK;
}
