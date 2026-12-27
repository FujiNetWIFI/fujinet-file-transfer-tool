#ifndef HOSTSCR_H
#define HOSTSCR_H

#include <setjmp.h>

extern const char *scr_outdir;  /* where {SHOT:name} files go */
extern jmp_buf scr_done_jmp;    /* taken when the script runs out */
extern long scr_writes;

void scr_script(const char *text);
void scr_dump(const char *name, int with_styles);
int  scr_has(const char *text);

#endif
