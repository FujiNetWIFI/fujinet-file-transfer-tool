/* Made by tools/mkhelp.py from help/ft.help: do not edit. */
#include "ui.h"

static const char topic0[] =
    "FILE TRANSFER\n"
    "\n"
    "Two panes, each a place: a disk on this computer or anything the FujiNet\n"
    "reaches. TAB moves between them. Files go from the pane you are in to the\n"
    "other one.\n"
    "\n"
    " Arrows: move. RETURN: open a directory, or copy a file.\n"
    " U or BACK SPACE: up to the parent directory.\n"
    " Space: tag or untag. W and X: tag or untag by wildcard. I: swap the tags.\n"
    " C: copy. M: move. D: delete. The tagged entries, or the one under the cursor\n"
    "   when none are tagged.\n"
    " R: rename. N: new directory.\n"
    " G: go to a typed path or URL.\n"
    " B: bookmarks. L: local drives.\n"
    " F: filter, show only names that match.\n"
    " S: scan, read the directory again.\n"
    " E: copy text files with their line ends changed to suit the other side, or\n"
    "   every file byte for byte (as it starts out).\n"
    " T: terminal.\n"
    " Q: quit.\n"
    "\n"
    "Remote places are URLs: TNFS://host/dir/ FTP://host/ SMB://host/share/ SD:///\n"
    "(the FujiNet's card) and more. Sizes of remote files are rounded.\n"
    "\n"
    "f1 gives help wherever you are.\n"
    "\n"
    "ON THE H89\n"
    "\n"
    "The function keys: f1 help, f2 bookmarks, f3 go, f4 copy, f5 move, BLUE the\n"
    "terminal, RED delete, GRAY quit. On the keypad the arrows move, HOME goes to\n"
    "the top and IL to the end, DC and DL move a page, IC tags, and ERASE empties a\n"
    "line you are typing.\n"
    "\n"
    "In the terminal the screen is the far end's, an H19 as ever; BLUE comes back\n"
    "to the panes and GRAY hangs up.\n"
    "\n"
    "A place on this computer is a drive: A: under CP/M, SY0: under HDOS. Sizes\n"
    "there are whole records (CP/M) or sectors (HDOS).\n"
    ;

static const char topic1[] =
    "COPY AND MOVE\n"
    "\n"
    "The line shows where the entries will go: the other pane's place. Press RETURN\n"
    "to accept it, or change it first: type a path or URL, ERASE empties the line,\n"
    "TAB picks a bookmark.\n"
    "\n"
    "A tagged directory is copied with everything in it, when the destination has\n"
    "directories.\n"
    "\n"
    "A name the destination cannot hold is shortened to fit.\n"
    "\n"
    "Files are copied byte for byte. For text, press E on the main screen first:\n"
    "line ends are then changed between this computer's and the far end's (LF, or\n"
    "CR LF) as files cross.\n"
    "\n"
    "When a file is already there: O writes over it, S skips it, A writes over all,\n"
    "N skips all, Esc stops.\n"
    "\n"
    "Esc during a copy stops it; the unfinished file is removed. Entries lose their\n"
    "tag as they are done, so a second C carries on with the rest.\n"
    ;

static const char topic2[] =
    "PLACES\n"
    "\n"
    "A local place is a drive and directory, written the way this computer's DOS\n"
    "writes it.\n"
    "\n"
    "A remote place is a URL: the kind of server, its name, a directory.\n"
    "\n"
    " TNFS://host/dir/\n"
    " FTP://host/dir/  SFTP://host/dir/\n"
    " SMB://host/share/dir/  NFS://host/dir/\n"
    " HTTP://host/dir/  HTTPS://host/dir/\n"
    " SD:///dir/  the FujiNet's own card\n"
    "\n"
    "End with a wildcard to show only some files: TNFS://host/disks/*.ATR\n"
    "\n"
    "If the server wants a login you are asked for it.\n"
    "\n"
    "TAB picks a bookmark, ERASE empties the line.\n"
    ;

static const char topic3[] =
    "BOOKMARKS\n"
    "\n"
    "Places you keep by name. RETURN goes to the one under the cursor.\n"
    "\n"
    " A: add the active pane's place.\n"
    " D: delete the bookmark under the cursor.\n"
    "\n"
    "Names starting with > are the hosts set up in CONFIG; they are always listed\n"
    "and cannot be deleted here.\n"
    "\n"
    "Bookmarks are kept on the FujiNet's SD card, in /FujiNet/ft. With no card they\n"
    "are kept on this computer's disk.\n"
    ;

static const char topic4[] =
    "WILDCARDS\n"
    "\n"
    " stands for any run of characters, ? for any one. Several patterns may be\n"
    "   given with commas between: *.ATR,*.XEX\n"
    "\n"
    "Capitals and small letters count as the same. *.* matches every name.\n"
    "\n"
    "F filters a pane by pattern. W tags the files that match, X untags them.\n"
    "Directories are always shown, and are tagged only with Space.\n"
    ;

static const char topic5[] =
    "TERMINAL\n"
    "\n"
    "A plain terminal for a quick look at a server. Give a host, or a URL such as\n"
    "TELNET://host:23 or SSH://host.\n"
    "\n"
    " BLUE: back to the panes. The connection stays open; T returns to it.\n"
    " GRAY: hang up.\n"
    "\n"
    "It shows text as it comes: no cursor movement, no colors.\n"
    ;

static const char topic6[] =
    "NAMES\n"
    "\n"
    "Type the name and press RETURN; Esc leaves things as they were.\n"
    "\n"
    "On this computer's disks a name that does not fit the DOS is shortened and put\n"
    "in capitals. Remote names are kept as typed.\n"
    ;

const char *hlp_text(uint8_t topic)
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
