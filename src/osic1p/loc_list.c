/* Overlay 1: an OS-65D directory listed (see loc.c, ovl.c). */
#pragma code-name ("OVERLAY1")
#pragma rodata-name ("OVERLAY1")
#include "ft.h"
#include "osi.h"
#include "loc.h"

static uint8_t slot;                    /* the next entry; DIR_SLOTS at the end */

uint8_t loc_list_open(const char *path)
{
    slot = 0;
    return loc_dir(path, 0);
}

uint8_t loc_list_next(void)
{
    const uint8_t *ent;
    uint8_t len;

    for (; slot < DIR_SLOTS; ) {
        ent = ft_iobuf + ((uint16_t) slot << 3);
        ++slot;
        if (ent[0] == '#' || ent[0] <= ' ' || ent[0] >= 0x7F)
            continue;
        memcpy(rec.name, ent, 6);
        for (len = 6; len && rec.name[len - 1] == ' '; --len)
            ;
        rec.name[len] = 0;
        rec.len = len;
        rec.flags = REC_SIZE | REC_ABOUT;
        rec.size = (uint16_t) ((uint8_t) (loc_unbcd(ent[7]) - loc_unbcd(ent[6]) + 1)) << 11;
        return FT_OK;
    }
    return FT_EOF;
}

void loc_list_close(void)
{
}
