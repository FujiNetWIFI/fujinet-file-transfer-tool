/* one row of a pick list: the label, and after a tab what it stands for */
static void pick_row(uint8_t lst, uint16_t idx, uint8_t line, uint8_t cur)
{
    char *tab;

    memset(ui_buf, ' ', dlg_wid);
    ui_buf[dlg_wid] = 0;
    if (idx < sto_count[lst] && sto_get(lst, idx) == FT_OK) {
        tab = strchr(rec.name, CH_TAB);
        if (tab) {
            *tab = 0;
            ui_fit(ui_buf + 1, rec.name, 14);
            ui_fit(ui_buf + 16, tab + 1, (uint8_t) (dlg_wid - 17));
        } else {
            ui_fit(ui_buf + 1, rec.name, (uint8_t) (dlg_wid - 2));
        }
    }
    scr_text(DLG_LEFT, (uint8_t) (dlg_row + line), cur ? STY_CUR : STY_BOX,
             ui_buf, dlg_wid);
}

/*
 * Pick an entry of a list. Enter returns its index with *key = KEY_ENTER;
 * one of keys returns the index under the cursor with *key set to it; Esc
 * returns NOT_FOUND. An empty list can still answer to keys.
 */
uint16_t dlg_pick(const char *title, uint8_t lst, const char *keys, uint8_t *key)
{
    uint16_t cur = 0, top = 0;
    uint8_t rows = PICK_ROWS;
    uint8_t line, got, fresh = 1;
    const char *ptr;

    if (sto_count[lst] < rows)
        rows = (uint8_t) (sto_count[lst] ? sto_count[lst] : 1);
    for (;;) {
        if (cur < top) {
            top = cur;
            fresh = 1;
        }
        if (cur >= top + rows) {
            top = (uint16_t) (cur - rows + 1);
            fresh = 1;
        }
        if (fresh) {
            dlg_open(title, rows);
            for (line = 0; line < rows; ++line)
                pick_row(lst, top + line, line, top + line == cur);
            fresh = 0;
        }
        got = ui_key();
        *key = got;
        switch (got) {
        case KEY_ESC:
            return NOT_FOUND;
        case KEY_ENTER:
            if (sto_count[lst])
                return cur;
            break;
        case KEY_UP:
            if (cur) {
                pick_row(lst, cur, (uint8_t) (cur - top), 0);
                --cur;
                if (cur >= top)
                    pick_row(lst, cur, (uint8_t) (cur - top), 1);
            }
            break;
        case KEY_DOWN:
            if (cur + 1 < sto_count[lst]) {
                pick_row(lst, cur, (uint8_t) (cur - top), 0);
                ++cur;
                if (cur < top + rows)
                    pick_row(lst, cur, (uint8_t) (cur - top), 1);
            }
            break;
        case KEY_HELP:
            hlp_show();
            ui_all();
            fresh = 1;
            break;
        default:
            for (ptr = keys; *ptr; ++ptr)
                if ((uint8_t) *ptr == got)
                    return cur;
            break;
        }
    }
}
