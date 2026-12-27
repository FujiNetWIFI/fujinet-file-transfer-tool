/* Did the command the FujiNet last took fail? (fnlib_adam.sh says why) */
#include <fujinet-network.h>
#include "fujinet-bus.h"
#include "fujinet-bus-adam.h"

#define ERROR_BIT 0x04          /* a network device: its last error is not "none" */

bool adam_failed(DCB *dcb, uint8_t device, uint8_t cmd)
{
  uint8_t code = dcb->dev_status;
  NetworkStatus now;

  if ((code >> 4) != (code & 0x0F))
    return (code & ADAM_STATUS_CMD_FAILED) != 0;
  if (device < ADAM_ID_NETWORK || device > ADAM_ID_NETWORK + 1)
    return false;
  /* With no file open the code is "not connected" whatever happened, so it
     tells of an open, and of a write by the open file's error bit; a rename,
     delete or mkdir that failed goes unseen there. */
  if (cmd != NETCMD_OPEN && !(cmd == NETCMD_WRITE && (code & ERROR_BIT)))
    return false;
  if (network_unit_status(device - ADAM_ID_NETWORK + 1, &now) != FN_ERR_OK)
    return true;
  return now.errcode > NETWORK_SUCCESS && now.errcode != NETWORK_ERROR_END_OF_FILE;
}
