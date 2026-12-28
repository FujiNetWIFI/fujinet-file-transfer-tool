/*
 * FujiNet File Transfer: move files between this computer's disks and
 * anything the FujiNet can reach.
 */
#include "ui.h"

int main(void)
{
    scr_init();
    sto_init();

    /* pane A: the local disk. Pane B: the FujiNet's own disk. */
    loc_home(panes[0].path);
    if (NET_THERE())
        pan_set(1, NET_HOME);
    else
        loc_home(panes[1].path);
    ui_all();
    pan_load(0);
    pan_load(1);
    ui_main();

    swp_close();
#ifdef NET_NIO
    net_done();
#endif
    scr_done();
    return 0;
}
