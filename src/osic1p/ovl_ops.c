/* Overlay 2: copy, move and delete (see ovl.c). */
#pragma code-name ("OVERLAY2")
#pragma rodata-name ("OVERLAY2")
#define ops_copy   ovl_ops_copy
#define ops_delete ovl_ops_delete
#define ops_one    ovl_ops_one
#define ops_carry  ovl_ops_carry
#define ops_show   ovl_ops_show

#include "../ops.c"
