/*
 * A stand-in FujiNet for host tests: the network API over a directory.
 * "SCHEME://host/path" is <root>/host/path and "SD:///path" is
 * <root>/SD/path. Directory listings are built the way the firmware builds
 * them (lib/network-protocol/FS.cpp, util_long_entry), quirks included.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <fnmatch.h>
#include <unistd.h>
#include <sys/stat.h>
#include "fujinet-network.h"
#include "fujinet-fuji.h"
#include "fakefn.h"

const char *fake_root = ".";
int fake_atari;
int fake_old;
int fake_nosd;
int fake_avail = 512;
long fake_lose;                 /* after so many bytes of files read, one read fails */
long fake_opens, fake_bytes;
const char *fake_slots[8];
int fake_trans = -1;

NetworkStatus nw_status;

typedef struct {
    FILE *file;
    char *data;                 /* a directory listing, or telnet text */
    size_t len, pos;
    long left;                  /* bytes of a file not yet read */
    int writing;
    uint8_t err;
    char user[32], pass[32];
} unit_t;

static unit_t units[8];

static unit_t *unit_of(const char *spec)
{
    return &units[(spec[1] - '1') & 7];
}

/* spec to a host path; returns the scheme in upper case */
static int to_path(const char *spec, char *out, size_t max, char *scheme)
{
    const char *ptr = strchr(spec, ':');
    const char *url, *sep;
    size_t len;

    if (!ptr)
        return 0;
    url = ptr + 1;
    sep = strstr(url, "://");
    if (!sep)
        return 0;
    len = (size_t) (sep - url);
    if (len > 15)
        return 0;
    memcpy(scheme, url, len);
    scheme[len] = 0;
    for (len = 0; scheme[len]; ++len)
        if (scheme[len] >= 'a' && scheme[len] <= 'z')
            scheme[len] -= 32;
    sep += 3;
    if (!strcmp(scheme, "SD")) {
        if (fake_nosd)
            return -1;
        snprintf(out, max, "%s/SD%s%s", fake_root, *sep == '/' ? "" : "/", sep);
    } else {
        snprintf(out, max, "%s/%s", fake_root, sep);
    }
    return 1;
}

static int by_name(const void *one, const void *two)
{
    return strcmp(*(char *const *) one, *(char *const *) two);
}

/* the firmware's util_long_entry */
static void long_entry(char *out, const char *name, long size, int is_dir, const char *eol)
{
    enum { WIDTH = 37, RESERVE = 7 };
    char file[600], entry[1300], tmp[16];
    size_t flen, elen, slen;

    snprintf(file, sizeof(file), "%s%s", name, is_dir ? "/" : "");
    flen = strlen(file);
    memset(entry, ' ', WIDTH);
    elen = WIDTH;
    if (flen > WIDTH - RESERVE) {
        entry[WIDTH] = (char) 0x9B;
        memset(entry + WIDTH + 1, ' ', WIDTH);
        elen = 2 * WIDTH + 1;
    }
    if (flen > elen)
        elen = flen;
    memcpy(entry, file, flen);
    if (size > 1048576)
        snprintf(tmp, sizeof(tmp), "%.1fM", (float) size / 1048576.0f);
    else if (size > 1024)
        snprintf(tmp, sizeof(tmp), "%4uK", (unsigned) (size >> 10));
    else
        snprintf(tmp, sizeof(tmp), "%4u", (unsigned) size);
    slen = strlen(tmp);
    memcpy(entry + elen - slen - 1, tmp, slen);
    entry[elen] = 0;
    strcpy(out, entry);
    strcat(out, eol);
}

static FN_ERR open_dir(unit_t *ptr, const char *path, uint8_t fmt)
{
    char dir[1024], full[2048], line[1400];
    const char *mask = "*";
    const char *eol = fake_atari ? "\x9b" : "\r\n";
    char *slash, **names = 0;
    size_t cnt = 0, idx, cap = 0;
    struct dirent *ent;
    struct stat info;
    DIR *hdir;

    snprintf(dir, sizeof(dir), "%s", path);
    slash = strrchr(dir, '/');
    if (slash && slash[1]) {
        mask = path + (slash - dir) + 1;
        slash[1] = 0;
    }
    hdir = opendir(dir);
    if (!hdir) {
        ptr->err = 170;
        return FN_ERR_IO_ERROR;
    }
    while ((ent = readdir(hdir))) {
        if (ent->d_name[0] == '.')
            continue;
        if (fnmatch(mask, ent->d_name, FNM_CASEFOLD))
            continue;
        if (cnt == cap) {
            cap = cap ? cap * 2 : 64;
            names = realloc(names, cap * sizeof(*names));
        }
        names[cnt++] = strdup(ent->d_name);
    }
    closedir(hdir);
    if (cnt)
        qsort(names, cnt, sizeof(*names), by_name);

    ptr->data = malloc(cnt * 1400 + 64);
    ptr->data[0] = 0;
    ptr->len = 0;
    for (idx = 0; idx < cnt; ++idx) {
        snprintf(full, sizeof(full), "%s%s", dir, names[idx]);
        stat(full, &info);
        if (fmt == 0x83 && !fake_old)
            snprintf(line, sizeof(line), "%s%s%s", names[idx],
                     S_ISDIR(info.st_mode) ? "/" : "", eol);
        else
            long_entry(line, names[idx], S_ISDIR(info.st_mode) ? 0 : (long) info.st_size,
                       S_ISDIR(info.st_mode), eol);
        strcpy(ptr->data + ptr->len, line);
        ptr->len += strlen(line);
        free(names[idx]);
    }
    free(names);
    if (fake_atari && (fmt != 0x83 || fake_old)) {
        strcpy(ptr->data + ptr->len, "999+FREE SECTORS\x9b");
        ptr->len += 17;
    }
    ptr->pos = 0;
    return FN_ERR_OK;
}

FN_ERR network_open(const char *spec, uint8_t mode, uint8_t trans)
{
    unit_t *ptr = unit_of(spec);
    char path[1024], scheme[16], login[1100], want[80], have[80];
    struct stat info;
    FILE *file;
    int got;

    ++fake_opens;
    network_close(spec);
    ptr->err = 1;
    got = to_path(spec, path, sizeof(path), scheme);
    if (got <= 0) {
        ptr->err = got ? 200 : 165;
        return FN_ERR_IO_ERROR;
    }
    if (!strcmp(scheme, "TELNET") || !strcmp(scheme, "TCP")) {
        file = fopen(path, "rb");
        if (!file) {
            ptr->err = 200;
            return FN_ERR_IO_ERROR;
        }
        ptr->data = malloc(65536);
        ptr->len = fread(ptr->data, 1, 65536, file);
        ptr->pos = 0;
        fclose(file);
        return FN_ERR_OK;
    }
    /* a host with a .login file wants that user and password */
    snprintf(login, sizeof(login), "%s", path);
    {
        char *host = login + strlen(fake_root) + 1;
        char *slash = strchr(host, '/');

        if (slash)
            strcpy(slash, "/.login");
        file = fopen(login, "r");
        if (file) {
            want[0] = 0;
            if (fgets(want, sizeof(want), file))
                want[strcspn(want, "\r\n")] = 0;
            fclose(file);
            snprintf(have, sizeof(have), "%s:%s", ptr->user, ptr->pass);
            if (strcmp(want, have)) {
                ptr->err = 212;
                return FN_ERR_IO_ERROR;
            }
        }
    }
    if (mode == OPEN_MODE_DIRECTORY)
        return open_dir(ptr, path, trans);
    if (stat(path, &info) == 0 && S_ISDIR(info.st_mode)) {
        ptr->err = 170;
        return FN_ERR_IO_ERROR;
    }
    ptr->file = fopen(path, mode == OPEN_MODE_READ ? "rb" : mode == OPEN_MODE_WRITE ? "wb" :
                    mode == OPEN_MODE_APPEND ? "ab" : "r+b");
    if (!ptr->file) {
        ptr->err = 170;
        return FN_ERR_IO_ERROR;
    }
    ptr->writing = mode != OPEN_MODE_READ;
    if (mode == OPEN_MODE_WRITE)
        fake_trans = trans;
    ptr->left = mode == OPEN_MODE_WRITE ? 0 : (long) info.st_size;
    return FN_ERR_OK;
}

FN_ERR network_close(const char *spec)
{
    unit_t *ptr = unit_of(spec);

    if (ptr->file)
        fclose(ptr->file);
    free(ptr->data);
    ptr->file = 0;
    ptr->data = 0;
    ptr->len = ptr->pos = 0;
    ptr->writing = 0;
    return FN_ERR_OK;
}

static void poll(unit_t *ptr)
{
    long left = 0;

    if (ptr->data)
        left = (long) (ptr->len - ptr->pos);
    else if (ptr->file)
        left = ptr->left;
    nw_status.avail = (uint16_t) (left > fake_avail ? fake_avail : left);
    nw_status.status = left > 0;
    nw_status.errcode = ptr->err > 1 ? ptr->err : (left > 0 || ptr->writing ? 1 : 136);
}

FN_ERR network_status(const char *spec, uint16_t *avail, uint8_t *conn, uint8_t *err)
{
    poll(unit_of(spec));
    *avail = nw_status.avail;
    *conn = nw_status.status;
    *err = nw_status.errcode;
    return FN_ERR_OK;
}

int16_t network_read_nb(const char *spec, void *buf, uint16_t len)
{
    unit_t *ptr = unit_of(spec);

    poll(ptr);
    if (!nw_status.avail)
        return 0;
    /* a read whose answer never comes back: the status had bytes waiting,
       and fujinet-lib gives 0, as it does at the end */
    if (fake_lose > 0 && !ptr->data && (fake_lose -= len) <= 0) {
        fake_lose = 0;
        return 0;
    }
    if (len > nw_status.avail)
        len = nw_status.avail;
    if (ptr->data) {
        memcpy(buf, ptr->data + ptr->pos, len);
        ptr->pos += len;
    } else {
        len = (uint16_t) fread(buf, 1, len, ptr->file);
        ptr->left -= len;
    }
    fake_bytes += len;
    return (int16_t) len;
}

int16_t network_read(const char *spec, void *buf, uint16_t len)
{
    int16_t total, got = 0;

    for (total = 0; len; total += got, len -= (uint16_t) got) {
        got = network_read_nb(spec, (uint8_t *) buf + total, len);
        if (got < 1)
            break;
    }
    if (!total && got < 0)
        return got;
    return total;
}

FN_ERR network_write(const char *spec, const void *buf, uint16_t len)
{
    unit_t *ptr = unit_of(spec);

    if (ptr->data)
        return FN_ERR_OK;               /* telnet: typed characters vanish */
    if (!ptr->file || fwrite(buf, 1, len, ptr->file) != len) {
        ptr->err = 162;
        return FN_ERR_IO_ERROR;
    }
    fake_bytes += len;
    return FN_ERR_OK;
}

FN_ERR network_seek(const char *spec, uint32_t pos)
{
    unit_t *ptr = unit_of(spec);
    struct stat info;

    if (!ptr->file || fseek(ptr->file, (long) pos, SEEK_SET))
        return FN_ERR_IO_ERROR;
    fflush(ptr->file);
    fstat(fileno(ptr->file), &info);
    ptr->left = (long) info.st_size - (long) pos;
    return FN_ERR_OK;
}

FN_ERR network_set_username(const char *spec, const char *name)
{
    snprintf(unit_of(spec)->user, 32, "%s", name);
    return FN_ERR_OK;
}

FN_ERR network_set_password(const char *spec, const char *pass)
{
    snprintf(unit_of(spec)->pass, 32, "%s", pass);
    return FN_ERR_OK;
}

static FN_ERR fs_op(const char *spec, int what)
{
    unit_t *ptr = unit_of(spec);
    char path[1024], scheme[16], dest[1100];
    char *comma, *slash;
    int got = to_path(spec, path, sizeof(path), scheme);

    ptr->err = 1;
    if (got <= 0) {
        ptr->err = got ? 200 : 165;
        return FN_ERR_IO_ERROR;
    }
    switch (what) {
    case 0:
        got = unlink(path);
        break;
    case 1:
        comma = strchr(path, ',');
        if (!comma) {
            ptr->err = 165;
            return FN_ERR_IO_ERROR;
        }
        *comma = 0;
        snprintf(dest, sizeof(dest), "%s", path);
        slash = strrchr(dest, '/');
        strcpy(slash ? slash + 1 : dest, comma + 1);
        got = rename(path, dest);
        break;
    case 2:
        got = mkdir(path, 0777);
        break;
    default:
        got = rmdir(path);
        break;
    }
    if (got) {
        ptr->err = 170;
        return FN_ERR_IO_ERROR;
    }
    return FN_ERR_OK;
}

FN_ERR network_fs_delete(const char *spec) { return fs_op(spec, 0); }
FN_ERR network_fs_rename(const char *spec) { return fs_op(spec, 1); }
FN_ERR network_fs_mkdir(const char *spec)  { return fs_op(spec, 2); }
FN_ERR network_fs_rmdir(const char *spec)  { return fs_op(spec, 3); }

bool fuji_get_host_slots(HostSlot *slots, size_t size)
{
    size_t idx;

    memset(slots, 0, size * sizeof(HostSlot));
    for (idx = 0; idx < size && idx < 8; ++idx)
        if (fake_slots[idx])
            snprintf((char *) slots[idx], 32, "%s", fake_slots[idx]);
    return true;
}
