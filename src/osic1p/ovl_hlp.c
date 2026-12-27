/* Overlay 7: help, the viewer and its text, packed (see ovl.c). */
#pragma code-name ("OVERLAY7")
#pragma rodata-name ("OVERLAY7")
#pragma bss-name ("OVERLAY7")        /* (nothing else comes in while it runs) */

#define hlp_show ovl_hlp_show

#include "../ext/help.c"
#include "helptext.inc"
