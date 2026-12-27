/* The part of fujinet-lib's network API the program uses, for host tests. */
#ifndef FAKE_FUJINET_NETWORK_H
#define FAKE_FUJINET_NETWORK_H

#include <stdint.h>

typedef uint8_t FN_ERR;
#define FN_ERR_OK        0
#define FN_ERR_IO_ERROR  1

#define OPEN_MODE_READ      0x04
#define OPEN_MODE_WRITE     0x08
#define OPEN_MODE_RW        0x0C
#define OPEN_MODE_APPEND    0x09
#define OPEN_MODE_DIRECTORY 0x06
#define OPEN_TRANS_NONE     0
#define OPEN_TRANS_CR       1
#define OPEN_TRANS_LF       2
#define OPEN_TRANS_CRLF     3

typedef struct {
    uint16_t avail;
    uint8_t status;
    uint8_t errcode;
} NetworkStatus;

extern NetworkStatus nw_status;

FN_ERR  network_open(const char *devicespec, uint8_t mode, uint8_t trans);
FN_ERR  network_close(const char *devicespec);
FN_ERR  network_status(const char *devicespec, uint16_t *avail, uint8_t *conn, uint8_t *err);
int16_t network_read(const char *devicespec, void *buf, uint16_t len);
int16_t network_read_nb(const char *devicespec, void *buf, uint16_t len);
FN_ERR  network_write(const char *devicespec, const void *buf, uint16_t len);
FN_ERR  network_seek(const char *devicespec, uint32_t pos);
FN_ERR  network_set_username(const char *devicespec, const char *username);
FN_ERR  network_set_password(const char *devicespec, const char *password);
FN_ERR  network_fs_delete(const char *devicespec);
FN_ERR  network_fs_rename(const char *devicespec);
FN_ERR  network_fs_mkdir(const char *devicespec);
FN_ERR  network_fs_rmdir(const char *devicespec);

#endif
