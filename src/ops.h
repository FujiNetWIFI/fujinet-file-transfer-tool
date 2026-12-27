/*
 * What the job modules share: ops.c runs copy, move and delete, and
 * ext/tree.c takes a directory with everything under it.
 */
#ifndef OPS_H
#define OPS_H

#include "ui.h"

#define OP_COPY 0
#define OP_MOVE 1
#define OP_DEL  2

#define PATH_BUF BUF_LEN
#define xbuf     ft_iobuf
#define src_path buf_one                /* a directory, then a name */
#define dst_path buf_two

extern uint8_t src_rem, dst_rem;
extern uint8_t src_top, dst_top;        /* length of the starting directory */
extern uint8_t src_len, dst_len;        /* length of the current directory */
extern char fname[FT_NAME_LEN + 1];     /* the entry being worked on */
extern char dname[FT_NAME_LEN + 1];     /* its name at the destination */
extern uint8_t ops_mode;                /* XLT_*: how copies treat line ends */

uint16_t ops_chosen(void);
void    ops_show(const char *verb);
uint8_t ops_one(uint8_t what, uint32_t size, uint8_t flags);
uint8_t ops_carry(uint8_t err, const char *title);
uint8_t ops_tree(uint8_t what, const char *title);

#endif
