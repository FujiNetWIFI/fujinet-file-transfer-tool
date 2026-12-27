/* Made by tools/mkhelp.py from help/ft.help: do not edit. */
#include "ui.h"

#pragma rodata-name ("OVERLAY3")

static const char topic0[] =
    "FILE TRANSFER\n"
    "\n"
    "Two panes, each a place: a disk on\n"
    "this computer or anything the FujiNet\n"
    "reaches. SELECT moves between them.\n"
    "Files go from the pane you are in to\n"
    "the other one.\n"
    "\n"
    " Arrows: move. RETURN: open a\n"
    "   directory, or copy a file.\n"
    " U or DELETE: up to the parent\n"
    "   directory.\n"
    " Space: tag or untag. W and X: tag or\n"
    "   untag by wildcard. I: swap the\n"
    "   tags.\n"
    " C: copy. M: move. D: delete. The\n"
    "   tagged entries, or the one under\n"
    "   the cursor when none are tagged.\n"
    " R: rename. N: new directory.\n"
    " G: go to a typed path or URL.\n"
    " B: bookmarks. L: local drives.\n"
    " F: filter, show only names that\n"
    "   match.\n"
    " S: scan, read the directory again.\n"
    " E: copy text files with their line\n"
    "   ends changed to suit the other\n"
    "   side, or every file byte for byte\n"
    "   (as it starts out).\n"
    " T: terminal.\n"
    " Q: quit.\n"
    "\n"
    "Remote places are URLs:\n"
    "TNFS://host/dir/ FTP://host/\n"
    "SMB://host/share/ SD:/// (the\n"
    "FujiNet's card) and more. Sizes of\n"
    "remote files are rounded.\n"
    "\n"
    "HELP gives help wherever you are.\n"
    "\n"
    "ON THE ATARI\n"
    "\n"
    "The arrow keys work with or without\n"
    "CONTROL. SELECT changes pane, START\n"
    "copies, OPTION opens the terminal. A\n"
    "joystick moves the cursor and its\n"
    "button tags. The inverse-video key is\n"
    "Help too, for keyboards with no HELP\n"
    "key.\n"
    "\n"
    "FT.OVL must be on the disk the program\n"
    "came from; it is read when a command,\n"
    "Help or the terminal is first used.\n"
    "\n"
    "Under SpartaDOS the colored bars go\n"
    "plain while a disk is in use and come\n"
    "back when the work is done.\n"
    ;

#pragma rodata-name ("OVERLAY4")

static const char topic1[] =
    "COPY AND MOVE\n"
    "\n"
    "The line shows where the entries will\n"
    "go: the other pane's place. Press\n"
    "RETURN to accept it, or change it\n"
    "first: type a path or URL, SHIFT-CLEAR\n"
    "empties the line, SELECT picks a\n"
    "bookmark.\n"
    "\n"
    "A tagged directory is copied with\n"
    "everything in it, when the destination\n"
    "has directories.\n"
    "\n"
    "A name the destination cannot hold is\n"
    "shortened to fit.\n"
    "\n"
    "Files are copied byte for byte. For\n"
    "text, press E on the main screen\n"
    "first: line ends are then changed\n"
    "between this computer's and the far\n"
    "end's (LF, or CR LF) as files cross.\n"
    "\n"
    "When a file is already there: O writes\n"
    "over it, S skips it, A writes over\n"
    "all, N skips all, Esc stops.\n"
    "\n"
    "Esc during a copy stops it; the\n"
    "unfinished file is removed. Entries\n"
    "lose their tag as they are done, so a\n"
    "second C carries on with the rest.\n"
    ;

static const char topic2[] =
    "PLACES\n"
    "\n"
    "A local place is a drive and\n"
    "directory, written the way this\n"
    "computer's DOS writes it.\n"
    "\n"
    "A remote place is a URL: the kind of\n"
    "server, its name, a directory.\n"
    "\n"
    " TNFS://host/dir/\n"
    " FTP://host/dir/  SFTP://host/dir/\n"
    " SMB://host/share/dir/\n"
    "   NFS://host/dir/\n"
    " HTTP://host/dir/  HTTPS://host/dir/\n"
    " SD:///dir/  the FujiNet's own card\n"
    "\n"
    "End with a wildcard to show only some\n"
    "files: TNFS://host/disks/*.ATR\n"
    "\n"
    "If the server wants a login you are\n"
    "asked for it.\n"
    "\n"
    "SELECT picks a bookmark, SHIFT-CLEAR\n"
    "empties the line.\n"
    ;

static const char topic3[] =
    "BOOKMARKS\n"
    "\n"
    "Places you keep by name. RETURN goes\n"
    "to the one under the cursor.\n"
    "\n"
    " A: add the active pane's place.\n"
    " D: delete the bookmark under the\n"
    "   cursor.\n"
    "\n"
    "Names starting with > are the hosts\n"
    "set up in CONFIG; they are always\n"
    "listed and cannot be deleted here.\n"
    "\n"
    "Bookmarks are kept on the FujiNet's SD\n"
    "card, in /FujiNet/ft. With no card\n"
    "they are kept on this computer's disk.\n"
    ;

static const char topic4[] =
    "WILDCARDS\n"
    "\n"
    " stands for any run of characters, ?\n"
    "   for any one. Several patterns may\n"
    "   be given with commas between:\n"
    "   *.ATR,*.XEX\n"
    "\n"
    "Capitals and small letters count as\n"
    "the same. *.* matches every name.\n"
    "\n"
    "F filters a pane by pattern. W tags\n"
    "the files that match, X untags them.\n"
    "Directories are always shown, and are\n"
    "tagged only with Space.\n"
    ;

#pragma rodata-name ("OVERLAY8")

static const char topic5[] =
    "TERMINAL\n"
    "\n"
    "A plain terminal for a quick look at a\n"
    "server. Give a host, or a URL such as\n"
    "TELNET://host:23 or SSH://host.\n"
    "\n"
    " OPTION: back to the panes. The\n"
    "   connection stays open; T returns to\n"
    "   it.\n"
    " START: hang up.\n"
    "\n"
    "It shows text as it comes: no cursor\n"
    "movement, no colors.\n"
    ;

static const char topic6[] =
    "NAMES\n"
    "\n"
    "Type the name and press RETURN; Esc\n"
    "leaves things as they were.\n"
    "\n"
    "On this computer's disks a name that\n"
    "does not fit the DOS is shortened and\n"
    "put in capitals. Remote names are kept\n"
    "as typed.\n"
    ;

#pragma rodata-name ("RODATA")

/* the overlay each topic's text is in */
const uint8_t hlp_ovl[7] = { 3, 4, 4, 4, 4, 8, 8 };

const char *hlp_text_raw(uint8_t topic)
{
    switch (topic) {
    case 1: return topic1;
    case 2: return topic2;
    case 3: return topic3;
    case 4: return topic4;
    case 5: return topic5;
    case 6: return topic6;
    }
    return topic0;
}
