/*
 * One front for the two kinds of file system: the platform's local one
 * (loc_*) and anything the FujiNet reaches through N: (net_*).
 *
 * A directory path always ends in its separator, so a file's path is the
 * directory path with the name added, on every system here:
 *   D1:  D1:GAMES:  D1:>GAMES>  /VOL/DIR/  C:\DIR\  TNFS://host/dir/
 */
#include "ft.h"

#ifdef CODE_SEG_VFS                    /* a platform's own segment for this module */
#pragma code-name (CODE_SEG_VFS)
#endif

uint8_t vfs_list_open(uint8_t rem, const char *path)
{
    return rem ? net_list_open(path) : loc_list_open(path);
}

uint8_t vfs_list_next(uint8_t rem)
{
    return rem ? net_list_next() : loc_list_next();
}

void vfs_list_close(uint8_t rem)
{
    if (rem)
        net_list_close();
    else
        loc_list_close();
}

uint8_t vfs_open(uint8_t rem, uint8_t hnd, const char *file, uint8_t mode)
{
    return rem ? net_open(hnd, file, mode) : loc_open(hnd, file, mode);
}

int16_t vfs_read(uint8_t rem, uint8_t hnd, uint8_t *buf, uint16_t len)
{
    return rem ? net_read(hnd, buf, len) : loc_read(hnd, buf, len);
}

uint8_t vfs_write(uint8_t rem, uint8_t hnd, const uint8_t *buf, uint16_t len)
{
    return rem ? net_write(hnd, buf, len) : loc_write(hnd, buf, len);
}

uint8_t vfs_close(uint8_t rem, uint8_t hnd)
{
    return rem ? net_close(hnd) : loc_close(hnd);
}

uint8_t vfs_delete(uint8_t rem, const char *file)
{
    return rem ? net_delete(file) : loc_delete(file);
}

uint8_t vfs_rename(uint8_t rem, const char *file, const char *name)
{
    return rem ? net_rename(file, name) : loc_rename(file, name);
}

uint8_t vfs_mkdir(uint8_t rem, const char *dir)
{
    return rem ? net_mkdir(dir) : loc_mkdir(dir);
}

uint8_t vfs_rmdir(uint8_t rem, const char *dir)
{
    return rem ? net_rmdir(dir) : loc_rmdir(dir);
}

uint8_t vfs_caps(uint8_t rem, const char *path)
{
    if (rem)
        return FS_DIRS | FS_MKDIR | FS_RENAME | FS_CASE;
    return loc_caps(path);
}

uint8_t vfs_root(uint8_t rem, const char *path)
{
    return rem ? net_root(path) : loc_root(path);
}

char vfs_sep(uint8_t rem, const char *path)
{
    return rem ? '/' : loc_sep(path);
}

/*
 * Drop the last directory from path. The name dropped goes to child (when
 * given) so the pane can put its cursor back on it. 0 = already at the top.
 */
uint8_t vfs_up(uint8_t rem, char *path, char *child)
{
    uint8_t root = vfs_root(rem, path);
    uint8_t len = (uint8_t) strlen(path);
    char sep = vfs_sep(rem, path);
    uint8_t end;

    if (len <= root)
        return 0;
    end = --len;                        /* the separator that ends it */
    while (len > root && path[len - 1] != sep)
        --len;
    if (child) {
        path[end] = 0;
        txt_copy(child, path + len, FT_NAME_LEN);
    }
    path[len] = 0;
    return 1;
}

/* add a directory to path */
uint8_t vfs_down(uint8_t rem, char *path, const char *name)
{
    uint8_t len = (uint8_t) strlen(path);
    uint8_t add = (uint8_t) strlen(name);

    if ((uint16_t) len + add + 1 > FT_PATH_LEN)
        return FT_E_NAME;
    memcpy(path + len, name, add);
    path[len + add] = vfs_sep(rem, path);
    path[len + add + 1] = 0;
    return FT_OK;
}
