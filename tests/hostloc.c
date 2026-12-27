/*
 * A local file system for host tests: drives D1: and D2: are directories
 * under host_root, names are 8.3 capitals, and directories are joined
 * with '>' ("D1:GAMES>"), or switched off with host_flat for a DOS that
 * has none.
 */
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>
#include "ft.h"
#include "hostloc.h"

const char *host_root = ".";
int host_flat;

static FILE *files[2];
static char **names;
static size_t count, next;
static char ldir[1024];

static void to_host(const char *path, char *out, size_t max)
{
    size_t len;

    snprintf(out, max, "%s/%.2s/%s", host_root, path, path + 3);
    for (len = strlen(host_root); out[len]; ++len)
        if (out[len] == '>')
            out[len] = '/';
}

static int by_name(const void *one, const void *two)
{
    return strcmp(*(char *const *) one, *(char *const *) two);
}

static uint8_t oops(uint8_t code)
{
    ft_oserr = code;
    ft_errfar = 0;
    return FT_E_IO;
}

uint8_t loc_list_open(const char *path)
{
    struct dirent *ent;
    size_t cap = 0;
    DIR *hdir;

    to_host(path, ldir, sizeof(ldir));
    hdir = opendir(ldir);
    if (!hdir)
        return oops(170);
    count = next = 0;
    names = 0;
    while ((ent = readdir(hdir))) {
        if (ent->d_name[0] == '.')
            continue;
        if (count == cap) {
            cap = cap ? cap * 2 : 64;
            names = realloc(names, cap * sizeof(*names));
        }
        names[count++] = strdup(ent->d_name);
    }
    closedir(hdir);
    if (count)
        qsort(names, count, sizeof(*names), by_name);
    return FT_OK;
}

uint8_t loc_list_next(void)
{
    char full[2048];
    struct stat info;
    struct tm *when;

    if (next == count)
        return FT_EOF;
    snprintf(full, sizeof(full), "%s/%s", ldir, names[next]);
    stat(full, &info);
    txt_copy(rec.name, names[next], FT_NAME_LEN);
    rec.len = (uint8_t) strlen(rec.name);
    rec.flags = REC_SIZE | REC_DATE;
    rec.size = (uint32_t) info.st_size;
    if (S_ISDIR(info.st_mode)) {
        rec.flags = REC_DIR | REC_DATE;
        rec.size = 0;
    }
    when = gmtime(&info.st_mtime);
    rec.date = (uint16_t) (((when->tm_year - 80) << 9) | ((when->tm_mon + 1) << 5) | when->tm_mday);
    rec.time = (uint16_t) ((when->tm_hour << 11) | (when->tm_min << 5) | (when->tm_sec / 2));
    ++next;
    return FT_OK;
}

void loc_list_close(void)
{
    size_t idx;

    for (idx = 0; idx < count; ++idx)
        free(names[idx]);
    free(names);
    names = 0;
    count = next = 0;
}

uint8_t loc_open(uint8_t hnd, const char *file, uint8_t mode)
{
    char full[1024];
    struct stat info;

    to_host(file, full, sizeof(full));
    if (stat(full, &info) == 0 && S_ISDIR(info.st_mode))
        return oops(170);
    files[hnd] = fopen(full, mode == FM_READ ? "rb" : "wb");
    if (!files[hnd])
        return oops(170);
    return FT_OK;
}

int16_t loc_read(uint8_t hnd, uint8_t *buf, uint16_t len)
{
    return (int16_t) fread(buf, 1, len, files[hnd]);
}

uint8_t loc_write(uint8_t hnd, const uint8_t *buf, uint16_t len)
{
    if (fwrite(buf, 1, len, files[hnd]) != len)
        return oops(162);
    return FT_OK;
}

uint8_t loc_close(uint8_t hnd)
{
    if (files[hnd])
        fclose(files[hnd]);
    files[hnd] = 0;
    return FT_OK;
}

uint8_t loc_delete(const char *file)
{
    char full[1024];

    to_host(file, full, sizeof(full));
    return unlink(full) ? oops(170) : FT_OK;
}

uint8_t loc_rename(const char *file, const char *name)
{
    char full[1024], dest[1100];
    char *slash;

    to_host(file, full, sizeof(full));
    snprintf(dest, sizeof(dest), "%s", full);
    slash = strrchr(dest, '/');
    strcpy(slash + 1, name);
    return rename(full, dest) ? oops(170) : FT_OK;
}

uint8_t loc_mkdir(const char *dir)
{
    char full[1024];

    to_host(dir, full, sizeof(full));
    return mkdir(full, 0777) ? oops(151) : FT_OK;
}

uint8_t loc_rmdir(const char *dir)
{
    char full[1024];

    to_host(dir, full, sizeof(full));
    return rmdir(full) ? oops(167) : FT_OK;
}

uint8_t loc_caps(const char *path)
{
    (void) path;
    return host_flat ? FS_RENAME : FS_DIRS | FS_MKDIR | FS_RENAME;
}

uint8_t loc_root(const char *path)
{
    (void) path;
    return 3;
}

char loc_sep(const char *path)
{
    (void) path;
    return '>';
}

void loc_fit(char *name)
{
    txt_fit83(name, 1);
}

uint8_t loc_fix(char *path)
{
    uint8_t len;

    for (len = 0; path[len]; ++len)
        path[len] = (char) txt_upper((uint8_t) path[len]);
    if (path[0] != 'D' || (path[1] != '1' && path[1] != '2'))
        return FT_E_NAME;
    if (path[2] != ':') {
        if (path[2])
            return FT_E_NAME;
        strcpy(path + 2, ":");
        return FT_OK;
    }
    if (len > 3 && path[len - 1] != '>' && !wld_has(path + 3)) {
        path[len] = '>';
        path[len + 1] = 0;
    }
    return FT_OK;
}

uint8_t loc_home(char *path)
{
    strcpy(path, "D1:");
    return FT_OK;
}

uint8_t loc_drive(uint8_t idx, char *path)
{
    if (idx > 1)
        return FT_EOF;
    strcpy(path, idx ? "D2:" : "D1:");
    return FT_OK;
}

const char *loc_error(void)
{
    switch (ft_oserr) {
    case 170: return "File not found";
    case 162: return "Disk full";
    case 167: return "Locked";
    }
    return 0;
}
