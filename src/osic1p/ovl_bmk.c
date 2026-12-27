/* Overlay 4: bookmarks and CONFIG's host slots (see ovl.c). */
#pragma code-name ("OVERLAY4")
#pragma rodata-name ("OVERLAY4")

#define bmk_pick   ovl_bmk_pick
#define bmk_choose ovl_bmk_choose

#include "ui.h"
#include "dlg.h"
#include "../ext/pick.inc"
#include "../ext/bmk.c"
#include "../ext/slots.c"
