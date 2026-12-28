/*
 * The terminal's line on fujinet-nio: a TCP session. The firmware knows
 * tcp:// alone, so TELNET's option talk is done here: the far end may echo
 * and leave out go-aheads, everything else is refused.
 */
#include "ui.h"
#include "nio.h"
#include "fujinet-network.h"

#define TEL_SE   240
#define TEL_SB   250
#define TEL_WILL 251
#define TEL_WONT 252
#define TEL_DO   253
#define TEL_DONT 254
#define TEL_IAC  255

#define OPT_ECHO 1
#define OPT_SGA  3

#define HOLD 128

static fn_handle_t line;
static uint32_t came, went;             /* bytes in and out: every call names its place */
static uint8_t held[HOLD];              /* read, and not yet asked for */
static uint8_t hpos, hlen;
static uint8_t telnet;
static uint8_t state;                   /* the last command byte not yet done with */
static uint8_t agreed;                  /* options already said yes to, a bit each */

static uint8_t send(const uint8_t *buf, uint16_t len)
{
    uint16_t put = 0;
    uint8_t res = fn_write(line, went, buf, len, &put);

    went += put;
    return res;
}

/* the far end asks or offers: answer */
static void answer(uint8_t verb, uint8_t option)
{
    uint8_t reply[3];

    reply[0] = TEL_IAC;
    reply[2] = option;
    if (verb == TEL_WILL) {
        reply[1] = TEL_DONT;
        if (option == OPT_ECHO || option == OPT_SGA) {
            if (agreed & (1 << option))
                return;                 /* said once is enough, or it never ends */
            agreed |= (uint8_t) (1 << option);
            reply[1] = TEL_DO;
        }
    } else if (verb == TEL_DO) {
        reply[1] = TEL_WONT;
    } else {
        return;
    }
    send(reply, 3);
}

/* take the commands out of what came in; they may be split between reads */
static uint8_t strip(uint8_t len)
{
    uint8_t in, out = 0, chr;

    for (in = 0; in < len; ++in) {
        chr = held[in];
        switch (state) {
        case 0:
            if (chr == TEL_IAC)
                state = TEL_IAC;
            else
                held[out++] = chr;
            break;
        case TEL_IAC:
            state = 0;
            if (chr >= TEL_SB && chr != TEL_IAC)
                state = chr;
            else if (chr == TEL_IAC)
                held[out++] = chr;
            break;
        case TEL_SB:                    /* skip to IAC SE */
            if (chr == TEL_IAC)
                state = TEL_SE;
            break;
        case TEL_SE:
            state = chr == TEL_SE ? 0 : TEL_SB;
            break;
        default:
            answer(state, chr);
            state = 0;
        }
    }
    return out;
}

/* FN_OK with something held, or a FN_ERR_*; 'E' at the end of the line */
static uint8_t more(void)
{
    uint16_t got = 0;
    uint8_t flags = 0;
    uint8_t res;

    if (hpos < hlen)
        return FN_OK;
    hpos = hlen = 0;
    res = fn_read(line, came, held, HOLD, &got, &flags);
    if (res != FN_OK)
        return res;
    came += got;
    hlen = telnet ? strip((uint8_t) got) : (uint8_t) got;
    if (hlen)
        return FN_OK;
    return (flags & FN_READ_EOF) ? 'E' : FN_ERR_NOT_READY;
}

FN_ERR network_open(const char *spec, uint8_t mode, uint8_t trans)
{
    static char url[FT_PATH_LEN + 8];
    const char *host = strchr(spec, ':') + 1;   /* after "N3:" */
    const char *ptr = host;
    uint8_t port = 0, len = 6, turn, res;

    (void) mode;
    (void) trans;
    network_close(spec);
    while (*ptr && *ptr != ':')
        ++ptr;
    if (ptr - host == 6)
        telnet = 1;                     /* "TELNET" */
    else if (ptr - host == 3)
        telnet = 0;                     /* "TCP" */
    else
        return FN_ERR_IO_ERROR;
    if (txt_upper((uint8_t) host[0]) != 'T' || txt_upper((uint8_t) host[1]) != (telnet ? 'E' : 'C'))
        return FN_ERR_IO_ERROR;
    strcpy(url, "tcp://");
    for (ptr += 3; *ptr && *ptr != '/'; ++ptr) {
        if (len > FT_PATH_LEN)
            return FN_ERR_IO_ERROR;
        if (*ptr == ':')
            port = 1;
        url[len++] = *ptr;
    }
    strcpy(url + len, port ? "" : ":23");
    state = agreed = hpos = hlen = 0;
    came = went = 0;
    if (fn_open(&line, 0, url, 0) != FN_OK) {
        line = FN_INVALID_HANDLE;
        return FN_ERR_IO_ERROR;
    }
    /*
     * The FujiNet goes on connecting after it has answered. A refusal comes
     * soon, so wait a moment for one; a host that never answers shows as a
     * closed line later.
     */
    for (turn = 0; turn < 20; ++turn) {
        res = more();
        if (res == FN_OK)
            break;
        if (res != FN_ERR_NOT_READY && res != FN_ERR_BUSY && !NIO_LOST()) {
            network_close(spec);
            return FN_ERR_IO_ERROR;
        }
    }
    return FN_ERR_OK;
}

FN_ERR network_close(const char *spec)
{
    (void) spec;
    if (line != FN_INVALID_HANDLE)
        fn_close(line);
    line = FN_INVALID_HANDLE;
    return FN_ERR_OK;
}

FN_ERR network_status(const char *spec, uint16_t *avail, uint8_t *conn, uint8_t *err)
{
    uint8_t res = more();

    (void) spec;
    if (res != FN_OK && NIO_LOST())
        return FN_ERR_IO_ERROR;         /* no answer: ask again later */
    *avail = (uint16_t) (hlen - hpos);
    *conn = res == FN_OK || res == FN_ERR_NOT_READY || res == FN_ERR_BUSY;
    *err = 0;
    return FN_ERR_OK;
}

int16_t network_read(const char *spec, void *buf, uint16_t len)
{
    (void) spec;
    if (len > (uint16_t) (hlen - hpos))
        len = (uint16_t) (hlen - hpos);
    memcpy(buf, held + hpos, len);
    hpos += (uint8_t) len;
    return (int16_t) len;
}

/* TELNET sends a return as CR NUL */
FN_ERR network_write(const char *spec, const void *buf, uint16_t len)
{
    static const uint8_t enter[2] = { CH_CR, 0 };

    (void) spec;
    if (telnet && len == 1 && *(const uint8_t *) buf == CH_CR)
        return send(enter, 2) == FN_OK ? FN_ERR_OK : FN_ERR_IO_ERROR;
    return send((const uint8_t *) buf, len) == FN_OK ? FN_ERR_OK : FN_ERR_IO_ERROR;
}

/* the program ends: the FujiNet has few sessions to leave one behind */
void net_done(void)
{
    network_close("");
}
