/*
 * The two panes: where each one is, what it lists, what is tagged.
 */
#include "ft.h"

ft_pane panes[2];
uint8_t act;
uint8_t ft_oserr;
uint8_t ft_errfar;
#ifdef SMALL_BSS
#pragma bss-name (push, SMALL_BSS)
#endif
char buf_one[BUF_LEN];
char buf_two[BUF_LEN];
#ifdef SMALL_BSS
#pragma bss-name (pop)
#endif
#ifdef BIG_BSS
#pragma bss-name (push, BIG_BSS)
#endif
uint8_t ft_iobuf[XFER_BUF];
#ifdef BIG_BSS
#pragma bss-name (pop)
#endif

static char child[FT_NAME_LEN + 1];

/*
 * Read a pane's directory into its list. Directories always show; files
 * must pass the pane's mask. A remote pane then gets a second pass for
 * sizes, which a key may cut short.
 */
static uint8_t load_once(uint8_t pan)
{
    ft_pane *ptr = &panes[pan];
    uint8_t rem = ptr->rem;
    uint8_t err;

    sto_clear(pan);
    ptr->tagged = 0;
    ptr->tagsize = 0;
    ptr->state = 0;

    if ((uint8_t) strlen(ptr->path) > vfs_root(rem, ptr->path)) {
        rec.flags = REC_DIR | REC_UP;
        rec.size = 0;
        rec.len = 2;
        rec.name[0] = rec.name[1] = '.';
        rec.name[2] = 0;
        sto_add(pan);
    }

    err = vfs_list_open(rem, ptr->path);
    if (err == FT_OK) {
        for (;;) {
            err = vfs_list_next(rem);
            if (err != FT_OK)
                break;
            if (!(rec.flags & REC_DIR) && !wld_match(ptr->mask, rec.name))
                continue;
            err = sto_add(pan);
            if (err != FT_OK) {
                ptr->state |= PAN_CUT;
                err = FT_EOF;
                break;
            }
            if (!(sto_count[pan] & 7) && ui_tick(sto_count[pan])) {
                ptr->state |= PAN_CUT;
                err = FT_EOF;
                break;
            }
        }
        vfs_list_close(rem);
#ifdef LOC_CUTS                         /* loc_list_next may have had to leave names out */
        if (err == FT_E_FULL) {
            ptr->state |= PAN_CUT;
            err = FT_EOF;
        }
#endif
        if (err == FT_EOF)
            err = FT_OK;
    }
    if (err != FT_OK)
        ptr->state |= PAN_FAIL;
    else if (rem && net_sizes(pan) != FT_OK)
        ptr->state |= PAN_BLIND;

    if (ptr->cur >= sto_count[pan])
        ptr->cur = sto_count[pan] ? sto_count[pan] - 1 : 0;
    if (ptr->top > ptr->cur)
        ptr->top = ptr->cur;
    return err;
}

/*
 * Read a pane's directory into its list. A listing costs nothing to ask
 * for again: when the FujiNet's answer was lost on the way, it is asked
 * twice more before the failure is the user's to see.
 */
uint8_t pan_load(uint8_t pan)
{
    uint8_t tries = 3;
    uint8_t err;

    do {
        err = load_once(pan);
    } while (err == FT_E_IO && ft_errfar && ft_oserr == NET_LOST && --tries);
    return err;
}

/*
 * Point a pane at a typed path or URL. A wildcard in the last part becomes
 * the pane's mask: "D1:*.COM", "TNFS://host/disks/A*.atr". The text is
 * worked on in buf_one; the pane changes only if it is a usable place.
 */
uint8_t pan_set(uint8_t pan, const char *text)
{
    ft_pane *ptr = &panes[pan];
    char *path = buf_one;
    uint8_t len, cut, rem;
    char sep;

    if (strlen(text) > FT_PATH_LEN - 1)
        return FT_E_NAME;
    if (text != path)
        strcpy(path, text);
    rem = txt_remote(path);
    if (!rem && loc_fix(path) != FT_OK)
        return FT_E_NAME;
    sep = vfs_sep(rem, path);
    len = (uint8_t) strlen(path);
    cut = len;
    while (cut && path[cut - 1] != sep && path[cut - 1] != ':')
        --cut;
    ptr->mask[0] = 0;
    if (wld_has(path + cut)) {
        txt_copy(ptr->mask, path + cut, FT_MASK_LEN);
        path[cut] = 0;
        len = cut;
    }
    if (rem && (len < net_root(path) || path[len - 1] != '/')) {
        path[len] = '/';
        path[len + 1] = 0;
    }
    if (strlen(path) > FT_PATH_LEN)
        return FT_E_NAME;
    strcpy(ptr->path, path);
    ptr->rem = rem;
    ptr->cur = ptr->top = 0;
    return FT_OK;
}

/* go into the directory under the cursor */
uint8_t pan_enter(uint8_t pan)
{
    ft_pane *ptr = &panes[pan];
    uint8_t err;
    uint8_t len;
    uint16_t cur, top;

    if (sto_get(pan, ptr->cur) != FT_OK)
        return FT_E_GONE;
    if (rec.flags & REC_UP)
        return pan_leave(pan);
    if (!(rec.flags & REC_DIR))
        return FT_E_UNSUP;
    len = (uint8_t) strlen(ptr->path);
    err = vfs_down(ptr->rem, ptr->path, rec.name);
    if (err != FT_OK)
        return err;
    cur = ptr->cur;
    top = ptr->top;
    ptr->cur = ptr->top = 0;
    err = pan_load(pan);
    if (err != FT_OK) {                 /* stay where we were */
        ptr->path[len] = 0;
        ptr->cur = cur;
        ptr->top = top;
        pan_load(pan);
    }
    return err;
}

/* go to the parent directory, cursor on the one just left */
uint8_t pan_leave(uint8_t pan)
{
    ft_pane *ptr = &panes[pan];
    uint8_t err;
    uint16_t idx;

    if (!vfs_up(ptr->rem, ptr->path, child))
        return FT_E_UNSUP;
    ptr->cur = ptr->top = 0;
    err = pan_load(pan);
    idx = pan_find(pan, child);
    if (idx != NOT_FOUND)
        ptr->cur = idx;
    return err;
}

uint16_t pan_find(uint8_t pan, const char *name)
{
    uint16_t idx;

    for (idx = 0; idx < sto_count[pan]; ++idx) {
        if (sto_get(pan, idx) != FT_OK)
            break;
        if (!strcmp(rec.name, name))
            return idx;
    }
    return NOT_FOUND;
}

#ifdef SEG_LIST                        /* (the rest of this is in an overlay there) */
#pragma code-name (push, "CODE")
#endif
/* rec holds entry idx: apply the tag change and write it back */
static void tag_rec(uint8_t pan, uint16_t idx, uint8_t how)
{
    ft_pane *ptr = &panes[pan];
    uint8_t was = rec.flags & REC_TAG;

    if (rec.flags & REC_UP)
        return;
    if (how == TAG_FLIP)
        how = was ? TAG_OFF : TAG_ON;
    if ((how == TAG_ON) == (was != 0))
        return;
    if (how == TAG_ON) {
        rec.flags |= REC_TAG;
        ++ptr->tagged;
        ptr->tagsize += rec.size;
    } else {
        rec.flags &= (uint8_t) ~REC_TAG;
        --ptr->tagged;
        ptr->tagsize -= rec.size;
    }
    sto_set(pan, idx);
}

void pan_tag(uint8_t pan, uint16_t idx, uint8_t how)
{
    if (sto_get(pan, idx) == FT_OK)
        tag_rec(pan, idx, how);
}

#ifdef SEG_LIST
#pragma code-name (pop)
#endif

/* tag, untag or flip every file the mask matches; directories keep theirs */
void pan_tag_mask(uint8_t pan, const char *mask, uint8_t how)
{
    uint16_t idx;

    for (idx = 0; idx < sto_count[pan]; ++idx) {
        if (sto_get(pan, idx) != FT_OK)
            break;
        if ((rec.flags & REC_DIR) || !wld_match(mask, rec.name))
            continue;
        tag_rec(pan, idx, how);
    }
}

/* a whole directory into a list: ext/tree.c's step (FT_EOF: all of it) */
uint8_t pan_fill(uint8_t rem, const char *path, uint8_t lst)
{
    uint8_t err;

    sto_clear(lst);
    err = vfs_list_open(rem, path);
    if (err != FT_OK)
        return err;
    while ((err = vfs_list_next(rem)) == FT_OK)
        if (sto_add(lst) != FT_OK) {
            err = FT_E_FULL;
            break;
        }
    vfs_list_close(rem);
    return err;
}
