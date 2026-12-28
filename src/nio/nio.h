/*
 * What the fujinet-nio modules share. On that firmware there is no N:
 * device: files are read, written and listed with FileDevice calls, each
 * complete in itself (a URI, a place in the file, some bytes).
 */
#ifndef NIO_H
#define NIO_H

#include "ft.h"
#include <fujinet-nio.h>

/*
 * NIO_LOST(): the last call's answer never came back, as opposed to the
 * FujiNet saying no. The library gives FN_ERR_IO for both.
 */
#ifndef NIO_LOST
#ifdef __MSDOS__
#include <fn_msdos.h>
#define NIO_LOST() (fn_msdos_ioctl_last_diag_error() || \
                    fn_msdos_ioctl_last_detail() == FN_MSDOS_IOCTL_DETAIL_DOS_ERROR)
#else
#error "NIO_LOST is not defined for this platform"
#endif
#endif

#define NIO_BUF 512                     /* the most FUJINET.SYS carries either way */

extern uint8_t nio_buf[NIO_BUF];        /* requests and answers; free between calls */
extern fn_file_io_t nio_io;

/* exactly len bytes at pos of a file; FT_OK or FT_E_IO */
uint8_t nio_get(const char *url, uint32_t pos, uint8_t *buf, uint16_t len);
uint8_t nio_put(const char *url, uint32_t pos, const uint8_t *buf, uint16_t len);

#endif
