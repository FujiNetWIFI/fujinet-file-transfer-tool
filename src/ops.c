/*
 * The work: copy, move and delete.
 *
 * A job takes the tagged entries of the active pane, or the one under the
 * cursor when nothing is tagged. Copy and move send them to a destination
 * that starts as the other pane's place and may be typed over or picked
 * from the bookmarks (ext/ask.c asks). A tagged directory goes as a tree
 * (ext/tree.c).
 */
#include "ui.h"
#include "ops.h"

uint8_t src_rem, dst_rem;
uint8_t src_top, dst_top;
uint8_t src_len, dst_len;
char fname[FT_NAME_LEN + 1];
char dname[FT_NAME_LEN + 1];
uint8_t ops_mode;                       /* XLT_*: how copies treat line ends */
static uint8_t policy;                  /* files already there: */

#define POL_ASK  0
#define POL_ALL  1                      /* write over all of them */
#define POL_NONE 2                      /* skip all of them */

/* what the user sees while a job runs */
void ops_show(const char *verb)
{
    static char text[SCR_MAXC + 2];
    uint8_t len;

    strcpy(text, verb);
    len = (uint8_t) strlen(text);
    text[len++] = ' ';
    ui_clip(text + len, fname, (uint8_t) (dlg_wid - len));
    dlg_text(0, text);
}

/* src_path to dst_path, both complete. A failed copy leaves no half file. */
static uint8_t xfer(uint32_t total)
{
    uint32_t done = 0;
    int16_t got;
    uint8_t err, code, rem, end;

    /* line ends are changed where a file crosses between here and there */
    net_xlat = src_rem != dst_rem ? ops_mode : XLT_NONE;
    err = vfs_open(src_rem, 0, src_path, FM_READ);
    if (err != FT_OK)
        return err;
    err = vfs_open(dst_rem, 1, dst_path, FM_WRITE);
    if (err != FT_OK) {
        code = ft_oserr;
        rem = ft_errfar;
        vfs_close(src_rem, 0);
        ft_oserr = code;
        ft_errfar = rem;
        return err;
    }
    for (;;) {
        got = vfs_read(src_rem, 0, xbuf, XFER_BUF);
        if (got < 0) {
            err = FT_E_IO;
            break;
        }
        if (got == 0)
            break;
        err = vfs_write(dst_rem, 1, xbuf, (uint16_t) got);
        if (err != FT_OK)
            break;
        done += (uint16_t) got;
        dlg_bar(1, done, total);
        if (kbd_poll() == KEY_ESC) {
            err = FT_E_STOP;
            break;
        }
    }
    code = ft_oserr;
    rem = ft_errfar;
    net_xlat = XLT_NONE;
    vfs_close(src_rem, 0);
    end = vfs_close(dst_rem, 1);
    if (err == FT_OK && end != FT_OK)
        return end;
    if (err != FT_OK) {
        vfs_delete(dst_rem, dst_path);
        ft_oserr = code;
        ft_errfar = rem;
    }
    return err;
}

static uint8_t there(void)
{
    if (vfs_open(dst_rem, 1, dst_path, FM_READ) != FT_OK)
        return 0;
    vfs_close(dst_rem, 1);
    return 1;
}

/*
 * Copy or move the file fname from the current source directory to the
 * current destination directory. FT_OK also when the user skips it;
 * FT_E_STOP ends the whole job.
 */
uint8_t ops_one(uint8_t what, uint32_t size, uint8_t flags)
{
    uint8_t err, key;

    if ((uint16_t) src_len + strlen(fname) > PATH_BUF - 6)
        return FT_E_NAME;
    strcpy(src_path + src_len, fname);
    strcpy(dname, fname);
    if (!dst_rem)
        loc_fit(dname);
#ifdef LOC_EXPORT
    else if (!src_rem)
        LOC_EXPORT(src_path, dname);    /* what the name must carry to come back whole */
#endif
    if (!dname[0] || (uint16_t) dst_len + strlen(dname) > PATH_BUF - 6)
        return FT_E_NAME;
    strcpy(dst_path + dst_len, dname);
    if (src_rem == dst_rem && !strcmp(src_path, dst_path))
        return FT_E_SAME;

    ops_show(what == OP_MOVE ? "Moving" : "Copying");
    dlg_bar(1, 0, 0);
    if (policy != POL_ALL && there()) {
        if (policy == POL_NONE)
            return FT_OK;
        key = dlg_ask("Already there", dname, "O Over  S Skip  A All  N None", "SOAN");
        dlg_open(what == OP_MOVE ? "Move" : "Copy", 2);
        if (!key)
            return FT_E_STOP;
        if (key == 'A')
            policy = POL_ALL;
        if (key == 'N')
            policy = POL_NONE;
        if (key == 'S' || key == 'N')
            return FT_OK;
        ops_show(what == OP_MOVE ? "Moving" : "Copying");
    }
    err = xfer((flags & REC_SIZE) ? size : 0);
    if (err == FT_OK) {
        if (what == OP_MOVE)
            err = vfs_delete(src_rem, src_path);
    }
    return err;
}

/* a job hit an error on one entry: go on with the rest, or stop */
uint8_t ops_carry(uint8_t err, const char *title)
{
    static char text[SCR_MAXC + 2];
    uint8_t len;

    if (err == FT_OK)
        return 1;
    if (err == FT_E_STOP)
        return 0;
    strcpy(text, ui_error(err));
    len = (uint8_t) strlen(text);
    if (len + 16 < dlg_wid)
        strcpy(text + len, "  S Skip  Esc");
    len = dlg_ask(fname, text, "", "S");
    dlg_open(title, 2);
    return len == 'S';
}

#ifdef SEG_JOB
#pragma code-name (push, "CODE")
#endif
/* how many entries a job will take: the tagged ones, or the cursor's */
uint16_t ops_chosen(void)
{
    ft_pane *ptr = &panes[act];

    if (ptr->tagged)
        return ptr->tagged;
    if (ptr->cur < sto_count[act] && sto_get(act, ptr->cur) == FT_OK &&
        !(rec.flags & REC_UP))
        return 1;
    return 0;
}

#ifdef SEG_JOB
#pragma code-name (pop)
#endif

/* run a job over the chosen entries of the active pane */
static void run(uint8_t what, const char *title)
{
    ft_pane *ptr = &panes[act];
    uint8_t all = ptr->tagged == 0;     /* no tags: only the cursor's entry */
    uint16_t idx;
    uint8_t err = FT_OK;
    uint8_t flags;
    uint32_t size;

    src_rem = ptr->rem;
    strcpy(src_path, ptr->path);
    src_top = (uint8_t) strlen(src_path);
    policy = POL_ASK;
    dlg_open(title, 2);

    for (idx = all ? ptr->cur : 0; idx < sto_count[act]; ++idx) {
        if (sto_get(act, idx) != FT_OK)
            break;
        if (!all && !(rec.flags & REC_TAG))
            continue;
        strcpy(fname, rec.name);
        flags = rec.flags;
        size = rec.size;
        src_len = src_top;
        dst_len = dst_top;
        src_path[src_top] = 0;
        dst_path[dst_top] = 0;
        if (flags & REC_DIR) {
            if (what != OP_DEL && !(vfs_caps(dst_rem, dst_path) & FS_DIRS))
                err = FT_E_UNSUP;
            else
                err = ops_tree(what, title);
        } else if (what == OP_DEL) {
            ops_show("Deleting");
            strcpy(src_path + src_len, fname);
            err = vfs_delete(src_rem, src_path);
        } else {
            err = ops_one(what, size, flags);
        }
        if (err == FT_OK)
            pan_tag(act, idx, TAG_OFF);
        if (!ops_carry(err, title))
            break;
        if (all)
            break;
    }
}

/* after a job: read again what changed, then redraw */
static void settle(uint8_t what)
{
    uint8_t other = act ^ 1;
    ft_pane *ptr = &panes[other];

    if (what != OP_COPY)
        pan_load(act);
    dst_path[dst_top] = 0;
    if (what != OP_DEL && ptr->rem == dst_rem && !strcmp(ptr->path, dst_path))
        pan_load(other);
    ui_all();
}

void ops_copy(uint8_t move)
{
    if (!ops_chosen() || !cmd_dest(move)) {
        ui_all();
        return;
    }
    run(move ? OP_MOVE : OP_COPY, move ? "Move" : "Copy");
    settle(move ? OP_MOVE : OP_COPY);
}

void ops_delete(void)
{
    if (!ops_chosen() || !cmd_sure()) {
        ui_all();
        return;
    }
    dst_rem = 0;
    dst_top = 0;
    dst_path[0] = 0;
    run(OP_DEL, "Delete");
    settle(OP_DEL);
}
