/* Overlay 3: the words for this platform's errors. */
#pragma code-name ("OVERLAY3")
#pragma rodata-name ("OVERLAY3")
#include "ft.h"
#include "loc.h"

const char *loc_error(void)
{
    switch (ft_oserr) {
    case E_NODISK: return "No disk there";
    case E_NODIR:  return "Not an OS-65D disk";
    case E_READ:   return "Disk will not read";
    case E_NONE:   return "No such file";
    case E_FULL:   return "Directory is full";
    case E_WPROT:  return "Write protected";
    }
    return 0;
}
