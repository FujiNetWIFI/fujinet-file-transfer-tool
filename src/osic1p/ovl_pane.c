/* Overlay 1: a pane's listing and moving about (see ovl.c). */
#pragma code-name ("OVERLAY1")
#pragma rodata-name ("OVERLAY1")
#define pan_load     ovl_pan_load
#define pan_set      ovl_pan_set
#define pan_enter    ovl_pan_enter
#define pan_leave    ovl_pan_leave
#define pan_tag_mask ovl_pan_tag_mask
#define pan_fill     ovl_pan_fill

#include "../pane.c"
