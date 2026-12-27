/*
 * Can drive (0 = A:) be used? Coleco's BIOS asks "Ignore, Abort" on its own
 * screen, which is not there while this program runs, when a drive it is to
 * select is missing or empty. So AdamNet is asked first. Which device a
 * drive is stands in the BIOS's table, found by the code that reads it:
 * past the SELDSK entry, LD HL,table / ADD HL,BC / LD A,(HL) / LD B,A. The
 * drive's number is first turned round by the byte at 4FH (A: and B:
 * swapped when the machine was started from the second drive). Where that
 * code is not found, only the drives already in use will do.
 */
#include <fujinet-bus-adam.h>
#include "ft.h"

DCB *dcb_find(uint8_t device);          /* fujinet-lib */
uint8_t dcb_io(DCB *dcb, uint8_t mode, void *buffer, size_t length, uint_fast16_t retries);
int cpm_bdos(int func, int arg);        /* src/cpm/bdos.asm */

#define PEEK(at)  (*(const uint8_t *) (at))
#define WORD(at)  (*(const uint16_t *) (at))
#define RAM_DISK  12            /* M:, there when 4DH is 0 */

static const uint8_t *table(void)
{
    const uint8_t *code = (const uint8_t *) WORD(WORD(1) + 0x18 + 1);
    uint8_t left;

    for (left = 64; left; --left, ++code)
        if (code[0] == 0x21 && code[3] == 0x09 && code[4] == 0x7E && code[5] == 0x47)
            return (const uint8_t *) WORD(code + 1);
    return 0;
}

uint8_t cpm_drive_ok(uint8_t drive) __z88dk_fastcall
{
    const uint8_t *devs = table();
    uint16_t bits;
    uint8_t dev, code;
    DCB *dcb;

    if (!devs) {
        bits = (uint16_t) cpm_bdos(24, 0);
        while (drive--)
            bits >>= 1;
        return (uint8_t) bits & 1;
    }
    if (drive == RAM_DISK)
        return PEEK(0x4D) == 0;
    if (drive > 3)
        return 0;
    dev = devs[drive ^ PEEK(0x4F)];
    dcb = dcb_find((uint8_t) (dev & 0x0F));
    if (!dcb || dcb_io(dcb, DCB_COMMAND_STATUS, 0, 0, 3) != DCB_STATUS_FINISH)
        return 0;
    code = dcb->dev_status;
    return (dev & 0xF0 ? code >> 4 : code & 0x0F) == 0;
}
