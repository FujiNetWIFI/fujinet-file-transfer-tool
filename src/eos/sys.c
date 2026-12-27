/*
 * Leaving under EOS, where there is no system to go back to: the FujiNet is
 * told to offer CONFIG again and EOS starts over, as after a reset.
 */
#include <eos.h>
#include <fujinet-fuji.h>
#include "ft.h"
#include "sys.h"

void sys_init(void)
{
}

void sys_exit(void)
{
    if (net_there())
        fuji_set_boot_mode(FUJI_BOOT_MODE_CONFIG);
    eos_init();
    for (;;)
        ;
}
