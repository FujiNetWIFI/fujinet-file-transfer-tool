/*
 * AdamNet straight through its device control blocks, which the Adam's
 * network processor serves whether EOS or CP/M is in charge: the keyboard,
 * and whether there is a FujiNet.
 */
#include "ft.h"
#include "sys.h"
#include <fujinet-bus-adam.h>

DCB *dcb_find(uint8_t device);          /* fujinet-lib */

unsigned char net_there(void)
{
    static uint8_t known, there;

    if (!known) {
        there = dcb_find(ADAM_ID_FUJINET) != 0 && dcb_find(ADAM_ID_NETWORK) != 0;
        known = 1;
    }
    return there;
}

/*
 * A read is always on its way: it ends when a key comes. The first one is
 * the system's own, which it had asked for before this program ran, so
 * its key comes in where the system wanted it.
 */
uint8_t key_read(void)
{
    static DCB *kbd;
    static uint8_t *into;
    static uint8_t key;
    uint8_t got = 0;
    uint8_t code;

    if (!kbd) {
        kbd = dcb_find(ADAM_ID_KEYBOARD);
        if (!kbd)
            return 0;
        into = kbd->buf;
        if (!kbd->status || kbd->status >= DCB_STATUS_FINISH)
            into = 0;
    }
    if (into) {
        code = kbd->status;
        if (code < DCB_STATUS_FINISH)
            return 0;                   /* not answered yet */
        if (code == DCB_STATUS_FINISH)
            got = *into;
    }
    into = &key;
    kbd->buf = into;
    kbd->len = 1;
    kbd->status = DCB_COMMAND_READ;
    return got;
}
