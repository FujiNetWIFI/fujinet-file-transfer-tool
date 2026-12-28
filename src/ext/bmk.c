/*
 * Bookmarks: named places, local or remote, kept as lines of
 * "name<TAB>path" in one text file (tab 9, lines ending in 10, whatever
 * the machine: the file can be made or mended on any computer). The file lives on the FujiNet's SD
 * card; with no card it is a file on the local home drive.
 *
 * The picker also lists CONFIG's host slots, marked with '>' in front of
 * the name; they belong to CONFIG and are not saved here.
 */
#include "ui.h"

#if SCR_MAXC < 32
#define PICK_TITLE "Marks  A Add  D Del"
#else
#define PICK_TITLE "Bookmarks  A Add  D Delete"
#endif

#define BMK_FAR  NET_HOME "FujiNet/ft/bookmarks"
#define BMK_NEAR "FT.BMK"

static char file[32];                   /* the bookmark file's name */
static uint8_t rem;                     /* 1 = it is on the SD card */
static uint8_t own;                     /* entries that are ours to save */

#define buf ft_iobuf

/* decide where the bookmark file is, once */
static void locate(void)
{
    if (file[0])
        return;
    strcpy(file, BMK_FAR);
    rem = 1;
    if (net_open(0, file, FM_READ) == FT_OK) {
        net_close(0);
        return;
    }
    if (ft_oserr == 170) {              /* card there, file not yet */
        net_mkdir(NET_HOME "FujiNet");
        net_mkdir(NET_HOME "FujiNet/ft");
        return;
    }
    rem = 0;
    loc_home(file);
    strcat(file, BMK_NEAR);
}

/* read the file into LST_TMP, then add the host slots */
static void fetch(void)
{
    int16_t got;
    uint8_t pos, len = 0;

    locate();
    sto_clear(LST_TMP);
    own = 0;
    if (vfs_open(rem, 0, file, FM_READ) == FT_OK) {
        for (;;) {
            got = vfs_read(rem, 0, buf, 128);
            if (got <= 0)
                break;
            for (pos = 0; pos < (uint8_t) got; ++pos) {
                if (buf[pos] == CH_LF || buf[pos] == CH_CR || buf[pos] == CH_EOL) {
                    if (len) {
                        rec.name[len] = 0;
                        rec.len = len;
                        rec.flags = 0;
                        rec.size = 0;
                        if (sto_add(LST_TMP) == FT_OK)
                            ++own;
                    }
                    len = 0;
                } else if (len < FT_NAME_LEN) {
                    rec.name[len++] = (char) buf[pos];
                }
            }
        }
        vfs_close(rem, 0);
    }
    for (pos = 0; bmk_slot(pos, rec.name) == FT_OK; ++pos) {
        if (!rec.name[0])
            continue;
        rec.len = (uint8_t) strlen(rec.name);
        rec.flags = REC_LOCK;
        rec.size = 0;
        sto_add(LST_TMP);
    }
}

/* write our entries back, leaving out one (NOT_FOUND = keep all) */
static uint8_t store(uint16_t skip)
{
    uint16_t idx;
    uint8_t err;

    err = vfs_open(rem, 0, file, FM_WRITE);
    if (err != FT_OK)
        return err;
    for (idx = 0; idx < own && err == FT_OK; ++idx) {
        if (idx == skip || sto_get(LST_TMP, idx) != FT_OK)
            continue;
        rec.name[rec.len] = CH_LF;
        err = vfs_write(rem, 0, (uint8_t *) rec.name, (uint16_t) (rec.len + 1));
    }
    vfs_close(rem, 0);
    return err;
}

/* add a place under a name the user types */
static void add(const char *path)
{
    static char name[16];
    uint16_t idx;
    uint8_t len, err;

    name[0] = 0;
    if (!dlg_input("Add bookmark", path, name, 14) || !name[0])
        return;
    len = (uint8_t) strlen(name);
    if ((uint16_t) len + strlen(path) + 1 > FT_NAME_LEN) {
        ui_fail(FT_E_NAME, path);
        return;
    }
    name[len++] = CH_TAB;
    /* our entries, then the new one */
    err = vfs_open(rem, 0, file, FM_WRITE);
    if (err == FT_OK) {
        for (idx = 0; idx < own && err == FT_OK; ++idx) {
            if (sto_get(LST_TMP, idx) != FT_OK)
                continue;
            rec.name[rec.len] = CH_LF;
            err = vfs_write(rem, 0, (uint8_t *) rec.name, (uint16_t) (rec.len + 1));
        }
        if (err == FT_OK)
            err = vfs_write(rem, 0, (const uint8_t *) name, len);
        if (err == FT_OK)
            err = vfs_write(rem, 0, (const uint8_t *) path, (uint16_t) strlen(path));
        name[0] = CH_LF;
        if (err == FT_OK)
            err = vfs_write(rem, 0, (const uint8_t *) name, 1);
        vfs_close(rem, 0);
    }
    if (err != FT_OK)
        ui_fail(err, "Bookmarks");
}

/*
 * The picker. Returns 1 with the chosen place in path. A adds the active
 * pane's place, D deletes the entry under the cursor.
 */
uint8_t bmk_choose(char *path)
{
    static char label[16];
    uint16_t pick;
    uint8_t key;
    char *tab;

    hlp_topic = HLP_MARKS;
    for (;;) {
        fetch();
        pick = dlg_pick(PICK_TITLE, LST_TMP, "AD", &key);
        if (key == 'A') {
            ui_all();
            add(panes[act].path);
            ui_all();
            continue;
        }
        if (pick == NOT_FOUND)
            return 0;
        if (key == 'D') {
            if (pick < own && sto_get(LST_TMP, pick) == FT_OK) {
                tab = strchr(rec.name, CH_TAB);
                if (tab)
                    *tab = 0;
                txt_copy(label, rec.name, 15);
                ui_all();
                if (dlg_yes("Delete bookmark", label)) {
                    fetch();
                    store(pick);
                }
            }
            ui_all();
            continue;
        }
        if (sto_get(LST_TMP, pick) != FT_OK)
            return 0;
        tab = strchr(rec.name, CH_TAB);
        strcpy(path, tab ? tab + 1 : rec.name);
        return 1;
    }
}

/* B on the main screen: send the active pane to a bookmark */
void bmk_pick(void)
{
    if (bmk_choose(buf_two)) {
        if (pan_set(act, buf_two) == FT_OK) {
            ui_load(act);
            return;
        }
        ui_fail(FT_E_NAME, buf_two);
    }
    ui_all();
}
