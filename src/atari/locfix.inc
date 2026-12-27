/*
 * Part of overlay 7 (ovl_ask.c), not compiled alone.
 *
 * Tidy a typed path: capitals, "D:" and "D2" become "D1:" and "D2:", a
 * Sparta path starts at the root, and a directory ends in its separator.
 */
uint8_t ovl_loc_fix(char *path)
{
    char *line = ui_work;
    char sep = loc_sep(path);
    uint8_t sparta = sep == '>';
    uint8_t len = 0, pos = 1;
    char chr;

    if (txt_upper((uint8_t) path[0]) != 'D')
        return FT_E_NAME;
    line[len++] = 'D';
    line[len++] = (path[1] >= '1' && path[1] <= '9') ? path[pos++] : '1';
    line[len++] = ':';
    if (path[pos] == ':')
        ++pos;
    else if (path[pos])
        return FT_E_NAME;
    if (sparta) {
        line[len++] = '>';
        if (path[pos] == '>' || path[pos] == '\\')
            ++pos;
    }
    while ((chr = path[pos++]) != 0) {
        if (len > 60)
            return FT_E_NAME;
        if (chr == '\\' && sparta)
            chr = '>';
        line[len++] = (char) txt_upper((uint8_t) chr);
    }
    line[len] = 0;
    if (line[len - 1] != sep && !wld_has(line + 3)) {
        if (!(loc_caps(path) & FS_DIRS))
            return FT_E_NAME;           /* no directories to go into */
        line[len++] = sep;
        line[len] = 0;
    }
    strcpy(path, line);
    return FT_OK;
}
