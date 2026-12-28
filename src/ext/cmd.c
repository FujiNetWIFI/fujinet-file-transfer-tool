/*
 * The commands that ask a question first: go to a place, filter, tag by
 * wildcard, pick a drive, rename, make a directory, log in.
 */
#include "ops.h"

void cmd_go(void)
{
    ft_pane *ptr = &panes[act];

    hlp_topic = HLP_PATH;
    strcpy(ui_work, ptr->path);
    strcat(ui_work, ptr->mask);
    if (!dlg_input("Go to", MORE("Path or URL", " (Tab: bookmarks)"), ui_work, FT_PATH_LEN - 1)) {
        ui_all();
        return;
    }
    if (pan_set(act, ui_work) != FT_OK) {
        ui_fail(FT_E_NAME, ui_work);
        ui_all();
        return;
    }
    ui_load(act);
}

void cmd_filter(void)
{
    ft_pane *ptr = &panes[act];

    hlp_topic = HLP_TAGS;
    strcpy(ui_work, ptr->mask);
    if (dlg_input("Filter", MORE("Show only", " (e.g. *.ATR,*.XEX)"), ui_work, FT_MASK_LEN)) {
        strcpy(ptr->mask, ui_work);
        ptr->cur = ptr->top = 0;
        ui_load(act);
    } else {
        ui_all();
    }
}

void cmd_tag(uint8_t how)
{
    hlp_topic = HLP_TAGS;
    strcpy(ui_work, "*");
    if (dlg_input(how == TAG_ON ? "Tag" : "Untag", "Files matching", ui_work, FT_MASK_LEN))
        pan_tag_mask(act, ui_work, how);
    ui_all();
}

#ifndef OWN_DRIVES
void cmd_drives(void)
{
    uint8_t idx, key;
    uint16_t pick;

    sto_clear(LST_TMP);
    for (idx = 0; loc_drive(idx, rec.name) == FT_OK; ++idx) {
        rec.flags = 0;
        rec.size = 0;
        rec.len = (uint8_t) strlen(rec.name);
        if (sto_add(LST_TMP) != FT_OK)
            break;
    }
    pick = dlg_pick("Local drive", LST_TMP, "", &key);
    if (pick != NOT_FOUND && sto_get(LST_TMP, pick) == FT_OK) {
        char *tab = strchr(rec.name, CH_TAB);

        if (tab)
            *tab = 0;                   /* a note for the picker, not the path */
        if (pan_set(act, rec.name) == FT_OK) {
            ui_load(act);
            return;
        }
    }
    ui_all();
}
#endif

#ifndef NET_NIO                         /* (that firmware has no logins) */
/* a server refused us: ask who we are; 1 = a name and password were given */
uint8_t cmd_login(void)
{
    static char user[32], pass[32];

    user[0] = pass[0] = 0;
    if (dlg_input("Log in", "User name", user, 31) &&
        dlg_input("Log in", "Password", pass, 31)) {
        net_login(user, pass);
        return 1;
    }
    return 0;
}
#endif

void cmd_rename(void)
{
    ft_pane *ptr = &panes[act];
    uint8_t err;
    uint16_t idx;

    if (ptr->cur >= sto_count[act] || sto_get(act, ptr->cur) != FT_OK ||
        (rec.flags & REC_UP))
        return;
    hlp_topic = HLP_NAME;
    strcpy(fname, rec.name);
    strcpy(dname, rec.name);
    if (!dlg_input("Rename", fname, dname, FT_NAME_LEN) || !dname[0] ||
        !strcmp(fname, dname)) {
        ui_all();
        return;
    }
    if (!ptr->rem)
        loc_fit(dname);
    strcpy(src_path, ptr->path);
    strcat(src_path, fname);
    err = vfs_rename(ptr->rem, src_path, dname);
    if (err != FT_OK)
        ui_fail(err, fname);
    pan_load(act);
    idx = pan_find(act, dname);
    if (idx != NOT_FOUND)
        ptr->cur = idx;
    ui_all();
}

void cmd_mkdir(void)
{
    ft_pane *ptr = &panes[act];
    uint8_t err;
    uint16_t idx;

    if (!(vfs_caps(ptr->rem, ptr->path) & FS_MKDIR)) {
        ui_fail(FT_E_UNSUP, "New directory");
        ui_all();
        return;
    }
    hlp_topic = HLP_NAME;
    dname[0] = 0;
    if (!dlg_input("New directory", "Name", dname, FT_NAME_LEN) || !dname[0]) {
        ui_all();
        return;
    }
    if (!ptr->rem)
        loc_fit(dname);
    strcpy(src_path, ptr->path);
    strcat(src_path, dname);
    err = vfs_mkdir(ptr->rem, src_path);
    if (err != FT_OK)
        ui_fail(err, dname);
    pan_load(act);
    idx = pan_find(act, dname);
    if (idx != NOT_FOUND)
        ptr->cur = idx;
    ui_all();
}

/* E: whether copies change line ends, said on the information line */
void cmd_mode(void)
{
    if (++ops_mode > XLT_CRLF)
        ops_mode = XLT_NONE;
    ui_note(STY_INFO, ops_mode == XLT_NONE ? "Copies: bytes as they are" :
            ops_mode == XLT_LF ? "Copies: text, LF there" : "Copies: text, CR LF there");
}
