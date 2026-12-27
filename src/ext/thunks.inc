/*
 * Part of a platform's ovl.c, not compiled alone: the entry points of the
 * code kept in overlays. Each loads its overlay with the platform's
 * load(num, must) and calls in; a call that came from one overlay and
 * needed another puts the first back before it returns. OVL_BMK, OVL_TRM,
 * OVL_CMD, OVL_ASK and OVL_TREE are the overlays' numbers (OVL_TREE 0:
 * the tree walker is in the program; OVL_NO_FIX: so is loc_fix);
 * hlp_ovl[] has each help topic's (OVL_NO_HELP: help is the platform's).
 */
/* the overlay to put back when this call returns: the caller's, if any */
static uint8_t enter(void)
{
    uint8_t was = depth ? now : 0;

    ++depth;
    return was;
}

static void leave(uint8_t was)
{
    --depth;
    load(was, 1);
}

void bmk_pick(void)
{
    uint8_t was = enter();

    if (load(OVL_BMK, 0))
        ovl_bmk_pick();
    else
        ui_all();
    leave(was);
}

uint8_t bmk_choose(char *path)
{
    uint8_t was = enter();
    uint8_t got = 0;

    if (load(OVL_BMK, 0))
        got = ovl_bmk_choose(path);
    leave(was);
    return got;
}

void trm_run(void)
{
    uint8_t was = enter();

    if (load(OVL_TRM, 0))
        ovl_trm_run();
    leave(was);
}

#ifndef OVL_NO_HELP
void hlp_show(void)
{
    uint8_t was;

    if (asking)
        return;
    was = enter();
    hlp_show_core();
    leave(was);
}

const char *hlp_text(uint8_t topic)
{
    if (!load(hlp_ovl[topic], 0))
        return "Help is on the program disk.\n";
    return hlp_text_raw(topic);
}

#endif

#ifndef OVL_NO_FIX
static char *fix_path;                  /* loc_fix's argument */
#endif

/* the commands of two overlays; which says what to run once it is in */
static uint8_t cmd(uint8_t which, uint8_t arg)
{
    uint8_t was = enter();
    uint8_t got = 0;

    if (!load(which >= 7 && which <= 9 ? OVL_ASK : OVL_CMD, 0)) {
        got = which == 9 ? FT_E_NAME : 0;
    } else {
        switch (which) {
        case 0: ovl_cmd_go(); break;
        case 1: ovl_cmd_filter(); break;
        case 2: ovl_cmd_tag(arg); break;
        case 3: ovl_cmd_drives(); break;
        case 4: ovl_cmd_rename(); break;
        case 5: ovl_cmd_mkdir(); break;
        case 6: got = ovl_cmd_login(); break;
        case 7: got = ovl_cmd_dest(arg); break;
        case 8: got = ovl_cmd_sure(); break;
#ifndef OVL_NO_FIX
        case 9: got = ovl_loc_fix(fix_path); break;
#endif
        default: ovl_cmd_mode(); break;
        }
    }
    leave(was);
    return got;
}

/* a command that could not be loaded leaves the screen as it was */
static void run(uint8_t which, uint8_t arg)
{
    cmd(which, arg);
    if (!now)
        ui_all();
}

void cmd_go(void)           { run(0, 0); }
void cmd_filter(void)       { run(1, 0); }
void cmd_tag(uint8_t how)   { run(2, how); }
void cmd_drives(void)       { run(3, 0); }
void cmd_rename(void)       { run(4, 0); }
void cmd_mkdir(void)        { run(5, 0); }
void cmd_mode(void)         { cmd(10, 0); }
uint8_t cmd_login(void)     { return cmd(6, 0); }
uint8_t cmd_dest(uint8_t move) { return cmd(7, move); }
uint8_t cmd_sure(void)      { return cmd(8, 0); }

#ifndef OVL_NO_FIX
uint8_t loc_fix(char *path)
{
    fix_path = path;
    return cmd(9, 0);
}
#endif

#if OVL_TREE
uint8_t ops_tree(uint8_t what, const char *title)
{
    uint8_t was = enter();
    uint8_t err = FT_E_STOP;

    if (load(OVL_TREE, 0))
        err = ovl_ops_tree(what, title);
    leave(was);
    return err;
}
#endif

/*
 * The words for an error are in an overlay; they are copied out, since the
 * overlay may be gone by the time they are shown. Without the program
 * disk the error's number has to do.
 */
const char *ui_error(uint8_t err)
{
    static char text[40];
    uint8_t was = enter();

    if (load(OVL_ASK, 0)) {
        txt_copy(text, ovl_ui_error(err), sizeof(text) - 1);
    } else {
        strcpy(text, "Error ");
        txt_num(text + 6, err == FT_E_IO ? ft_oserr : err);
    }
    leave(was);
    return text;
}
