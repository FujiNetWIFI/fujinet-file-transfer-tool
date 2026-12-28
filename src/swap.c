/*
 * Swap: store pages that do not fit in memory go to a file on the
 * FujiNet's SD card, on the N: unit kept for it. Opened the first time a
 * page has to leave memory, so a program that never fills up never touches
 * the card. No card, no swap: the store then ends lists early.
 */
#include "ft.h"
#ifndef NET_NIO                         /* (src/nio/swap.c) */
#include <fujinet-network.h>

#ifndef SWP_UNIT
#define SWP_UNIT '4'
#endif

uint8_t swp_state;

static char name[] = "N4:SD:///FujiNet/ft/swap";

#define NAME_ROOT 16            /* length of "N4:SD:///FujiNet" */
#define NAME_DIR  19            /* length of "N4:SD:///FujiNet/ft" */

#ifdef NET_SHARE
/*
 * One N: unit for the swap file, a copy's destination and the terminal.
 * net_two() is called by whoever takes it: the swap file is closed, to be
 * opened again when a page is next wanted (never while a destination is
 * open: a job reads its lists between files), and the terminal hangs up.
 */
static uint8_t parked;

void net_two(void)
{
    if (swp_state == SWP_OPEN && !parked) {
        network_close(name);
        parked = 1;
    }
    if (trm_up) {
        trm_up = 0;
        network_close("N2:");
    }
}

static uint8_t back(void)
{
    if (!parked)
        return 1;
    net_two();
    if (network_open(name, OPEN_MODE_RW, OPEN_TRANS_NONE) != FN_ERR_OK)
        return 0;
    parked = 0;
    return 1;
}
#endif

uint8_t swp_need(void)
{
    if (swp_state != SWP_NEW)
        return swp_state == SWP_OPEN;
    swp_state = SWP_NONE;
    if (!NET_THERE())
        return 0;
    name[1] = SWP_UNIT;
#ifdef NET_SHARE
    net_two();
#endif

    /* the directories may be there already: their errors mean nothing */
    name[NAME_ROOT] = 0;
    network_fs_mkdir(name);
    name[NAME_ROOT] = '/';
    name[NAME_DIR] = 0;
    network_fs_mkdir(name);
    name[NAME_DIR] = '/';

    /* "write" makes the file empty, "read and write" needs it to exist */
    if (network_open(name, OPEN_MODE_WRITE, OPEN_TRANS_NONE) != FN_ERR_OK)
        return 0;
    network_close(name);
    if (network_open(name, OPEN_MODE_RW, OPEN_TRANS_NONE) != FN_ERR_OK)
        return 0;
    swp_state = SWP_OPEN;
    return 1;
}

void swp_close(void)
{
    if (swp_state == SWP_OPEN) {
#ifdef NET_SHARE
        net_two();
        parked = 0;
#else
        network_close(name);
#endif
        network_fs_delete(name);
    }
    swp_state = SWP_NEW;
}

uint8_t swp_read(uint8_t slot, uint8_t *buf)
{
#ifdef NET_SHARE
    if (!back())
        return FT_E_IO;
#endif
    if (network_seek(name, (uint32_t) slot * STO_PAGE) != FN_ERR_OK)
        return FT_E_IO;
    if (network_read(name, buf, STO_PAGE) != STO_PAGE)
        return FT_E_IO;
    return FT_OK;
}

uint8_t swp_write(uint8_t slot, const uint8_t *buf)
{
#ifdef NET_SHARE
    if (!back())
        return FT_E_IO;
#endif
    if (network_seek(name, (uint32_t) slot * STO_PAGE) != FN_ERR_OK)
        return FT_E_IO;
    if (network_write(name, buf, STO_PAGE) != FN_ERR_OK)
        return FT_E_IO;
    return FT_OK;
}
#endif
