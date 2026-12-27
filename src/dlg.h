/* What the dialogs share: dlg.c, and the pick list in ext/pick.inc. */
#ifndef DLG_H
#define DLG_H

#define DLG_COL  ((uint8_t) LAY_PICK(10, 0))
#define DLG_WIDE ((uint8_t) LAY_PICK(SCR_COLS - 20, SCR_COLS))
#define DLG_PAD  ((uint8_t) LAY_PICK(2, 1))
#define DLG_LEFT ((uint8_t) (DLG_COL + DLG_PAD))

#define PICK_ROWS (SCR_ROWS - 8 > 12 ? 12 : SCR_ROWS - 8)

extern uint8_t dlg_row;                 /* first row inside */

#endif
