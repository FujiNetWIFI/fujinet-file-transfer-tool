/*
 * Places offered among the bookmarks: an entry reads ">name<TAB>URL". On
 * fujinet-nio they are its own disk and the hosts last used, which its
 * HostService keeps for CONFIG and FHOST.
 */
#include "ui.h"
#include "nio.h"
#include <fn_raw.h>

#define HOST_DEVICE  0xF0
#define HOST_HISTORY 0x03
#define HOST_MORE    0x01
#define HEAD_LEN     6                  /* version, flags, offset, length */

/* the hosts, a line each ("0 tnfs://host/dir"), into the copy buffer */
static void history(void)
{
    char *text = (char *) ft_iobuf;
    fn_raw_response_t ans;
    uint16_t pos = 0, len, room;
    uint8_t req[5];
    uint8_t res;

    do {
        room = XFER_BUF - 1 - pos;
        if (room > NIO_BUF - HEAD_LEN)
            room = NIO_BUF - HEAD_LEN;
        req[0] = 1;
        req[1] = (uint8_t) pos;
        req[2] = (uint8_t) (pos >> 8);
        req[3] = (uint8_t) room;
        req[4] = (uint8_t) (room >> 8);
        res = fn_raw_call(HOST_DEVICE, HOST_HISTORY, req, sizeof(req),
                          nio_buf, NIO_BUF, &ans);
        if (res != FN_OK || ans.status || ans.payload_length < HEAD_LEN)
            break;
        len = (uint16_t) (nio_buf[4] | (nio_buf[5] << 8));
        if (!len || len > room || len > ans.payload_length - HEAD_LEN)
            break;
        memcpy(text + pos, nio_buf + HEAD_LEN, len);
        pos += len;
    } while ((nio_buf[1] & HOST_MORE) && pos < XFER_BUF - 1);
    text[pos] = 0;
}

/* the hosts are read into the copy buffer each time the list is built */
uint8_t bmk_slot(uint8_t idx, char *out)
{
    const char *line = (const char *) ft_iobuf;
    const char *end, *name, *path;
    uint8_t len;

    if (!NET_THERE())
        return FT_EOF;
    if (!idx) {
        history();
        strcpy(out, ">FujiNet");
        out[8] = CH_TAB;
        strcpy(out + 9, NET_HOME);
        return FT_OK;
    }
    for (;;) {
        end = strchr(line, CH_LF);
        if (!end)
            return FT_EOF;              /* (a line cut short is not used) */
        if (!--idx)
            break;
        line = end + 1;
    }
    out[0] = 0;
    while (line < end && *line != ' ')
        ++line;
    if (line == end)
        return FT_OK;
    ++line;
    path = line;
    while (path < end && *path != ':')
        ++path;
    /* HTTP has no directories to show */
    if (path == end || !memcmp(line, "http", 4))
        return FT_OK;
    ++path;                             /* after "tnfs:" or "sd0:" */
    name = line;
    if (path[0] == '/' && path[1] == '/')
        name = path + 2;
    if (end - line > FT_NAME_LEN - 18)  /* name, tab, "//" and a last '/' */
        return FT_OK;
    out[0] = '>';
    for (len = 1; len < 14 && name < end && *name != '/' && *name != ':'; ++len)
        out[len] = *name++;
    out[len++] = CH_TAB;
    while (line < path)
        out[len++] = *line++;
    if (path[0] != '/' || path[1] != '/') {
        out[len++] = '/';               /* "sd0:/dir" is known for a URL by its "//" */
        out[len++] = '/';
    }
    while (line < end)
        out[len++] = *line++;
    if (out[len - 1] != '/')
        out[len++] = '/';
    out[len] = 0;
    return FT_OK;
}
