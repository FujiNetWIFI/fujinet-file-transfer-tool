/* Overlay 5: what a job asks first, and the words for errors (see ovl.c). */
#pragma codeseg code_ovl_5
#pragma constseg rodata_ovl_5

#define cmd_dest  ovl_cmd_dest
#define cmd_sure  ovl_cmd_sure
#define ui_error  ovl_ui_error

#include "../ext/ask.c"
#include "../ext/errs.c"
