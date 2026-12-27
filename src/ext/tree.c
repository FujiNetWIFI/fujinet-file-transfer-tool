/*
 * A directory and all below it: copied, moved or deleted level by level.
 * LST_QUE holds the directories still to do (paths from the top, '/'
 * between parts), LST_TMP the directory being worked on.
 */
#include "ops.h"

/* mkdir and rmdir take a directory path without the separator it ends in */
static uint8_t dir_op(uint8_t rem, char *path, uint8_t len, uint8_t make)
{
    char sep = path[len - 1];
    uint8_t err;

    path[len - 1] = 0;
    err = make ? vfs_mkdir(rem, path) : vfs_rmdir(rem, path);
    path[len - 1] = sep;
    path[len] = 0;
    return err;
}

/* set the current directories from a queue entry's path from the top */
static uint8_t set_dirs(const char *rel, uint8_t what)
{
    char *part = dname;                 /* free while directories are set */
    const char *end;
    uint8_t err, len;

    src_path[src_top] = 0;
    dst_path[dst_top] = 0;
    while (*rel) {
        for (end = rel; *end && *end != '/'; ++end)
            ;
        len = (uint8_t) (end - rel);
        memcpy(part, rel, len);
        part[len] = 0;
        err = vfs_down(src_rem, src_path, part);
        if (err != FT_OK)
            return err;
        if (what != OP_DEL) {
            if (!dst_rem)
                loc_fit(part);
            err = vfs_down(dst_rem, dst_path, part);
            if (err != FT_OK)
                return err;
        }
        rel = *end ? end + 1 : end;
    }
    src_len = (uint8_t) strlen(src_path);
    dst_len = (uint8_t) strlen(dst_path);
    return FT_OK;
}

/*
 * Copy, move or delete the directory fname and all below it. Each queue
 * entry is listed whole before any file is touched: the listing and the
 * copy share an N: unit. Directories emptied by a move or delete are
 * removed afterwards, deepest first.
 */
uint8_t ops_tree(uint8_t what, const char *title)
{
    static char rel[FT_NAME_LEN + 1];
    static char verb[] = "Deleting";    /* (not a constant: this may be an overlay's) */
    uint16_t que, idx;
    uint8_t err, len;

    sto_clear(LST_QUE);
    rec.flags = REC_DIR;
    rec.size = 0;
    rec.len = (uint8_t) strlen(fname);
    strcpy(rec.name, fname);
    sto_add(LST_QUE);

    for (que = 0; que < sto_count[LST_QUE]; ++que) {
        if (sto_get(LST_QUE, que) != FT_OK)
            return FT_E_FULL;
        strcpy(rel, rec.name);
        err = set_dirs(rel, what);
        if (err != FT_OK)
            return err;
        if (what != OP_DEL)
            dir_op(dst_rem, dst_path, dst_len, 1);      /* may be there */

        err = pan_fill(src_rem, src_path, LST_TMP);
        if (err != FT_EOF)
            return err;

        len = (uint8_t) strlen(rel);
        for (idx = 0; idx < sto_count[LST_TMP]; ++idx) {
            if (sto_get(LST_TMP, idx) != FT_OK)
                return FT_E_FULL;
            if (rec.flags & REC_DIR) {
                if ((uint16_t) len + rec.len + 1 > FT_NAME_LEN)
                    return FT_E_NAME;
                memmove(rec.name + len + 1, rec.name, (uint8_t) (rec.len + 1));
                memcpy(rec.name, rel, len);
                rec.name[len] = '/';
                rec.len = (uint8_t) (rec.len + len + 1);
                if (sto_add(LST_QUE) != FT_OK)
                    return FT_E_FULL;
                continue;
            }
            strcpy(fname, rec.name);
            if (what == OP_DEL) {
                ops_show(verb);
                strcpy(src_path + src_len, fname);
                err = vfs_delete(src_rem, src_path);
            } else {
                err = ops_one(what, rec.size, rec.flags);
            }
            if (!ops_carry(err, title))
                return FT_E_STOP;
            if (kbd_poll() == KEY_ESC)
                return FT_E_STOP;
        }
    }

    if (what != OP_COPY) {
        que = sto_count[LST_QUE];
        while (que--) {
            if (sto_get(LST_QUE, que) != FT_OK)
                break;
            strcpy(rel, rec.name);
            if (set_dirs(rel, OP_DEL) == FT_OK)
                dir_op(src_rem, src_path, src_len, 0);
        }
    }
    return FT_OK;
}
