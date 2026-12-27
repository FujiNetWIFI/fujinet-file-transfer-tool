/* Overlay 1: bookmarks and CONFIG's host slots (see ovl.c). */
#pragma code-name ("OVERLAY1")
#pragma rodata-name ("OVERLAY1")

#define bmk_pick   ovl_bmk_pick
#define bmk_choose ovl_bmk_choose

#include "../ext/bmk.c"
#include "../ext/slots.c"
