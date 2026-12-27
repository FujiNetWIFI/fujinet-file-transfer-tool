/*
 * The FujiBus call, standing in for fujinet-lib's fuji_bus_call_portio
 * (and with pipe.s for its portio.c and port_slip.c, which are three times
 * the size and slower).
 */
#include <stdbool.h>
#include <fujinet-bus.h>
#include "osi.h"

#define ACK 6

extern uint8_t fb_head[10];     /* device, command, length (2), checksum, fields, aux */
extern uint8_t fb_hlen, fb_out;
extern uint16_t fb_len;
extern const uint8_t *fb_buf;
#pragma zpsym("fb_buf")
uint8_t pipe_call(void);

bool fuji_bus_call_portio(uint8_t device, uint8_t fuji_cmd, uint8_t fields,
                          uint8_t aux1, uint8_t aux2, uint8_t aux3, uint8_t aux4,
                          const void *buf, size_t buf_length)
{
    static const uint8_t aux_bytes[8] = { 0, 1, 2, 3, 4, 2, 4, 4 };
    uint16_t whole;

    fb_head[0] = device;
    fb_head[1] = fuji_cmd;
    fb_head[5] = fields;
    fb_head[6] = aux1;
    fb_head[7] = aux2;
    fb_head[8] = aux3;
    fb_head[9] = aux4;
    fb_hlen = (uint8_t) (6 + aux_bytes[fields & 7]);
    fb_out = !(fields & FUJI_FIELD_REPLY);
    fb_buf = buf;
    fb_len = buf_length;
    whole = fb_hlen;
    if (fb_out)
        whole += buf_length;
    fb_head[2] = (uint8_t) whole;
    fb_head[3] = (uint8_t) (whole >> 8);
    return pipe_call() && fb_head[0] == device && fb_head[1] == ACK;
}
