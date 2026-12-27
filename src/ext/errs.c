/*
 * What went wrong, in words: the program's own results, and the N:
 * device's codes. A platform's loc_error() does the same for its DOS.
 */
#include "ui.h"

const char *net_error(void)
{
    switch (ft_oserr) {
    case 138: case 202: return "Timed out";
    case 162: return "No space left";
    case 165: return "Bad address";
    case 167: return "Access denied";
    case 170: return "Not found";
    case 151: return "Already there";
    case 200: return "Could not connect";
    case 201: case 203: return "No network";
    case 207: return "Not connected";
    case 212: return "Login refused";
    case 146: return "Not supported";
    }
    return 0;
}

const char *ui_error(uint8_t err)
{
    static char num[12];
    const char *text = 0;

    switch (err) {
    case FT_E_FULL:   return "No room for the list";
    case FT_E_GONE:   return "Not found";
    case FT_E_EXISTS: return "Already there";
    case FT_E_STOP:   return "Stopped";
    case FT_E_UNSUP:  return "Not possible here";
    case FT_E_NAME:   return "Not a usable name";
    case FT_E_SPACE:  return "No room left";
    case FT_E_SAME:   return "Source is the destination";
    case FT_E_NONET:  return "No FujiNet found";
    }
    text = ft_errfar ? net_error() : loc_error();
    if (text)
        return text;
    strcpy(num, "Error ");
    txt_num(num + 6, ft_oserr);
    return num;
}
