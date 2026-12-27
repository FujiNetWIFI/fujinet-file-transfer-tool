/* Is there a FujiNet? fujinet-lib looks the SmartPort chain over for one. */
#include "ft.h"

unsigned char sp_get_fuji_id(void);

unsigned char net_there(void)
{
    static unsigned char known, there;

    if (!known) {
        there = sp_get_fuji_id() != 0;
        known = 1;
    }
    return there;
}
