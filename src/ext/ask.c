/*
 * What a job asks before it starts: where a copy or move is to go, and
 * whether a delete is meant.
 */
#include "ops.h"

/*
 * Where a copy or move is to go: the other pane's place, to accept or
 * type over. Leaves the destination in dst_path, dst_rem and dst_top.
 */
uint8_t cmd_dest(uint8_t move)
{
    const char *title = move ? "Move" : "Copy";
    static char label[40];
    uint16_t cnt = ops_chosen();
    uint8_t len;

    hlp_topic = HLP_COPY;
    strcpy(label, title);
    len = (uint8_t) strlen(label);
    label[len++] = ' ';
    txt_num(label + len, cnt);
    strcat(label, cnt == 1 ? " entry to" : " entries to");
    if (ops_mode != XLT_NONE)
        strcat(label, " as text");

    strcpy(dst_path, panes[act ^ 1].path);
    if (!dlg_input(title, label, dst_path, FT_PATH_LEN - 1) || !dst_path[0])
        return 0;
    dst_rem = txt_remote(dst_path);
    len = (uint8_t) strlen(dst_path);
    if (dst_rem) {
        if (dst_path[len - 1] != '/') {
            dst_path[len++] = '/';
            dst_path[len] = 0;
        }
    } else if (loc_fix(dst_path) != FT_OK) {
        ui_fail(FT_E_NAME, dst_path);
        return 0;
    }
    dst_top = (uint8_t) strlen(dst_path);
    return 1;
}

/* "Delete 3 entries?", or the one entry by name; Enter means no */
uint8_t cmd_sure(void)
{
    static char text[40];
    uint16_t cnt = ops_chosen();

    strcpy(text, "Delete ");
    if (cnt == 1 && !panes[act].tagged) {
        ui_clip(text + 7, rec.name, 30);
        strcat(text, "?");
    } else {
        txt_num(text + 7, cnt);
        strcat(text, " entries?");
    }
    return dlg_ask("Delete", text, "N No   Y Yes", "NY") == 'Y';
}
