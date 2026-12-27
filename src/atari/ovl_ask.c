/*
 * Overlay 7: what a job asks first, tidying a typed path, and the words
 * for errors (see ovl.c).
 */
#pragma code-name ("OVERLAY7")
#pragma rodata-name ("OVERLAY7")

#define cmd_dest ovl_cmd_dest
#define cmd_sure ovl_cmd_sure
#define loc_fix  ovl_loc_fix
#define ui_error ovl_ui_error
#define loc_error ovl_loc_error

#include "../ext/ask.c"
#include "locfix.inc"
#include "locerr.inc"
#include "../ext/errs.c"
