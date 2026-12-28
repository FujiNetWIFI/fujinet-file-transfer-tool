/*
 * Swap on fujinet-nio: store pages that do not fit in memory, in a file on
 * its own disk (see src/swap.c). A write at the start of a file empties it
 * there, so the first page of the file is never one of the store's.
 */
#include "nio.h"

#define SWAP_DIR  NET_HOME "FujiNet/ft"
#define SWAP_FILE SWAP_DIR "/swap"

#define PLACE(slot) (((uint32_t) (slot) + 1) * STO_PAGE)

uint8_t swp_state;

uint8_t swp_need(void)
{
    uint8_t res;

    if (swp_state != SWP_NEW)
        return swp_state == SWP_OPEN;
    swp_state = SWP_NONE;
    if (!NET_THERE())
        return 0;
    res = fn_file_mkdir(&nio_io, SWAP_DIR, FN_FILE_MKDIR_PARENTS | FN_FILE_MKDIR_EXIST_OK);
    if (res != FN_OK)
        return 0;
    /* (what the first page holds does not matter) */
    if (nio_put(SWAP_FILE, 0, ft_iobuf, STO_PAGE) != FT_OK)
        return 0;
    swp_state = SWP_OPEN;
    return 1;
}

void swp_close(void)
{
    if (swp_state == SWP_OPEN)
        net_delete(SWAP_FILE);
    swp_state = SWP_NEW;
}

uint8_t swp_read(uint8_t slot, uint8_t *buf)
{
    return nio_get(SWAP_FILE, PLACE(slot), buf, STO_PAGE);
}

uint8_t swp_write(uint8_t slot, const uint8_t *buf)
{
    return nio_put(SWAP_FILE, PLACE(slot), buf, STO_PAGE);
}
