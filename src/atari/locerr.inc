/* Part of overlay 7 (ovl_ask.c), not compiled alone: CIO's errors in words. */
const char *ovl_loc_error(void)
{
    switch (ft_oserr) {
    case 138: case 139: return "Drive does not answer";
    case 144: return "Disk is write protected";
    case 150: return "No such directory";
    case 151: return "Already there";
    case 160: return "No such drive";
    case 162: return "Disk full";
    case 165: return "Bad file name";
    case 167: return "File is locked";
    case 169: return "Directory full";
    case 170: return "File not found";
    }
    return 0;
}
