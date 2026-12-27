/* Overlay 5: what a job asks first, and the words for errors (see ovl.c). */
#pragma code-name ("OVERLAY5")
#pragma rodata-name ("OVERLAY5")

#define cmd_dest  ovl_cmd_dest
#define cmd_sure  ovl_cmd_sure
#define ui_error  ovl_ui_error
#define loc_error ovl_loc_error

#include "../ext/ask.c"

/* ProDOS's errors in words */
const char *ovl_loc_error(void)
{
    switch (ft_oserr) {
    case 0x27: return "Disk error";
    case 0x28: return "No such drive";
    case 0x2B: return "Disk is write protected";
    case 0x40: return "Not a ProDOS name";
    case 0x44: return "No such directory";
    case 0x45: return "No such volume";
    case 0x46: return "File not found";
    case 0x47: return "Already there";
    case 0x48: return "Disk full";
    case 0x49: return "Directory full";
    case 0x4E: return "File is locked";
    case 0x50: return "File is in use";
    }
    return 0;
}

#include "../ext/errs.c"
