/* Overlay 5: the commands that ask a question first (see ovl.c). */
#pragma code-name ("OVERLAY5")
#pragma rodata-name ("OVERLAY5")

#define cmd_go     ovl_cmd_go
#define cmd_filter ovl_cmd_filter
#define cmd_tag    ovl_cmd_tag
#define cmd_drives ovl_cmd_drives
#define cmd_rename ovl_cmd_rename
#define cmd_mkdir  ovl_cmd_mkdir
#define cmd_login  ovl_cmd_login
#define cmd_mode   ovl_cmd_mode

#include "../ext/cmd.c"
