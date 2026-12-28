/*
 * The part of fujinet-lib's network API the terminal uses, over a
 * fujinet-nio TCP session (tcp.c). There is one session, so the unit in a
 * device spec means nothing.
 */
#ifndef NIO_FUJINET_NETWORK_H
#define NIO_FUJINET_NETWORK_H

#include <stdint.h>

typedef uint8_t FN_ERR;
#define FN_ERR_OK       0
#define FN_ERR_IO_ERROR 1

#define OPEN_MODE_RW    0x0C
#define OPEN_TRANS_NONE 0

FN_ERR  network_open(const char *spec, uint8_t mode, uint8_t trans);
FN_ERR  network_close(const char *spec);
FN_ERR  network_status(const char *spec, uint16_t *avail, uint8_t *conn, uint8_t *err);
int16_t network_read(const char *spec, void *buf, uint16_t len);
FN_ERR  network_write(const char *spec, const void *buf, uint16_t len);

#endif
