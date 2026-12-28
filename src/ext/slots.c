/*
 * CONFIG's eight host slots, offered among the bookmarks: an entry reads
 * ">name<TAB>URL". "SD" is the card; a bare name is a TNFS server.
 */
#include "ui.h"
#ifndef NET_NIO                         /* (src/nio/slots.c) */
#include <fujinet-fuji.h>

#define SLOTS 8

/* the slots are read into the copy buffer each time the list is built */
uint8_t bmk_slot(uint8_t idx, char *out)
{
    HostSlot *slots = (HostSlot *) ft_iobuf;
    const char *name;
    uint8_t len;

    if (idx >= SLOTS || !NET_THERE())
        return FT_EOF;
    if (!idx && !fuji_get_host_slots(slots, SLOTS))
        memset(slots, 0, SLOTS * sizeof(HostSlot));
    out[0] = 0;
    name = (const char *) slots[idx];
    if (!name[0])
        return FT_OK;
    out[0] = '>';
    txt_copy(out + 1, name, 13);
    len = (uint8_t) strlen(out);
    out[len++] = CH_TAB;
    if (!strcmp(name, "SD")) {
        strcpy(out + len, "SD:///");
    } else if (txt_remote(name)) {
        txt_copy(out + len, name, 40);
    } else {
        strcpy(out + len, "TNFS://");
        txt_copy(out + len + 7, name, 32);
        strcat(out, "/");
    }
    return FT_OK;
}
#endif
