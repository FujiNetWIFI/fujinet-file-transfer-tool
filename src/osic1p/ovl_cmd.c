/* Overlay 3: commands that ask, a job's questions, error texts (see ovl.c). */
#pragma code-name ("OVERLAY3")
#pragma rodata-name ("OVERLAY3")
#define cmd_go     ovl_cmd_go
#define cmd_filter ovl_cmd_filter
#define cmd_tag    ovl_cmd_tag
#define cmd_drives ovl_cmd_drives
#define cmd_rename ovl_cmd_rename
#define cmd_mkdir  ovl_cmd_mkdir
#define cmd_login  ovl_cmd_login
#define cmd_mode   ovl_cmd_mode

#define OWN_DRIVES

#include "../ext/cmd.c"

/* two drives: L goes to the other one, or back from a remote place */
void cmd_drives(void)
{
    ui_work[0] = !panes[act].rem && panes[act].path[0] == 'B' ? 'A' : 'B';
    ui_work[1] = ':';
    ui_work[2] = 0;
    pan_set(act, ui_work);
    ui_load(act);
}

#define cmd_dest ovl_cmd_dest
#define cmd_sure ovl_cmd_sure
#define ui_error ovl_ui_error

#include "../ext/ask.c"
#include "../ext/errs.c"

/* the lib's network_set_username and _password, which would stay in memory */
#include <fujinet-network.h>

void net_login(const char *user, const char *pass)
{
    uint8_t unit;

    for (unit = 1; unit <= 2; ++unit) {
        NETCALL_A1_A2_D(NETCMD_USERNAME, unit, 0, 0, user, NETWORK_FS_LEN(user));
        NETCALL_A1_A2_D(NETCMD_PASSWORD, unit, 0, 0, pass, NETWORK_FS_LEN(pass));
    }
}
