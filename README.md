# FujiNet File Transfer

A two-pane file manager for retro computers with a FujiNet. Each pane is
a place: a disk on the computer, or anything the FujiNet reaches (TNFS,
FTP, SFTP, SMB, NFS, HTTP, the FujiNet's own SD card and more). Files go
from the pane you are in to the other one.

- Copy, move, delete and rename; make and remove directories.
- Tag files one by one or by wildcard; a tagged directory is copied with
  everything in it.
- Bookmarks for the places you go back to, kept on the FujiNet's SD card.
  CONFIG's host slots are listed among them.
- A destination can be the other pane, a bookmark, or a path you type.
- Big directories and long tag lists spill onto the SD card, so a 48K
  machine can walk a directory of thousands of files.
- Help for whatever is on screen.
- A plain terminal, one key away, that keeps its connection while you are
  back in the panes.

## Platforms

| Platform | Program | Status |
|---|---|---|
| Atari 400/800/XL/XE | `FT.COM` + `FT.OVL`, under DOS 2.0S/2.5, MyDOS, SpartaDOS | in testing |
| MS-DOS | `FT.EXE`, DOS 2.0 up, color or monochrome, with FUJINET.SYS or the FujiNet card's ROM | in testing |
| MS-DOS, fujinet-nio firmware | an `FT.EXE` of its own, with fujinet-nio's FUJINET.SYS | in testing |
| Apple II (ProDOS 8) | `FT.SYSTEM`, one file: II+, IIe, IIc, IIgs | in testing |
| Heathkit H89 (CP/M 2.2, 52K or more; HDOS 2.0) | `FT.COM` and `FT.OVL`; `FT.ABS` | in testing |
| Coleco Adam (EOS, CP/M 2.2) | `ft-eos.ddp`, `ft-eos.dsk` (they boot); `FT.COM`, `ft.dsk` | in testing |
| OSI Challenger 1P (24 x 24, 48 x 12) | `ft.65d`, `ft-48.65d` | in testing |

## Keys

Arrows move, Return opens a directory or offers to copy a file, Tab
changes pane. Letters are commands:

    C copy      M move       D delete     R rename    N new directory
    G go to a path or URL    B bookmarks  L local drives
    F filter by wildcard     S read the directory again
    Space tag   W tag by wildcard   X untag by wildcard   I swap tags
    E copy as text or as bytes      T terminal   ? help   Q quit

On the Atari the arrow keys work with or without CONTROL, SELECT changes
pane, START copies, OPTION opens the terminal, and a joystick moves the
cursor.

On a PC the function keys along the bottom do what the letters do (F1
help, F5 copy, F6 move, F8 delete, F9 terminal, F10 quit), and Ins tags.

On an Apple II the left arrow goes up a directory, Ctrl-P and Ctrl-N move
a page, Ctrl-W is help where a `?` would be typed, and Ctrl-] and Ctrl-^
leave the terminal and hang up. With an 80-column card the panes are side
by side, in MouseText frames where the machine has MouseText; a II+ gets
40 columns in capitals. A ProDOS file's type goes with it: a file whose
name does not already say what it is gets `#TTAAAA` added on the way out
(`HELLO#FC0801`), and a name like that is turned back on the way in.

On an H89 the function keys are f1 help, f2 bookmarks, f3 go, f4 copy,
f5 move, BLUE the terminal, RED delete, GRAY quit; the keypad has the
arrows, HOME, IC to tag, and ERASE empties a line being typed. The screen
is the H19: line graphics, reverse video, the key bar on the 25th line.
In the terminal the H19 is handed to the far end as it is.

On an Adam the SmartKeys are Copy, Move, Goto, Mark, Term and Help, and
the MOVE, COPY, DELETE, INSERT (tag), WILD CARD and CLEAR keys do what they
say. Under EOS a file's type shows after a dot: `HELLO.A` is text or BASIC,
`GAME.H` has a header. Q goes back to CP/M's prompt, or to CONFIG under EOS.
The FujiNet has two network channels there: the terminal hangs up when a
copy or a very long directory needs its one.

On a Challenger 1P `,` and `.` move and LINE FEED changes pane; let SHIFT
LOCK up to type small letters. FT's disk stays in drive A: (parts of the
program come off it), and OS-65D V3 disks are read and written in B:. A file
there is whole tracks with a name of six letters. The 24 x 24 and 48 x 12
screens have a disk each; a list holds about 570 long names (a filter shows
the ones wanted); the 630 board's color is used when CONFIG has it on.

## Building

The toolchains are in the `defoogi` container:

    defoogi make atari
    defoogi make msdos
    defoogi make apple2

**Atari:** `r2r/atari/ft.com` and `FT.OVL`. Copy the two to a DOS disk
and run FT.COM; `FT.OVL` must be on the drive the program is run from.
(The `ft.atr` the build also makes boots the program with no DOS under it,
so it has no local disks to show.) `tools/atari/mkdisks.sh` makes disks
that boot DOS 2.5 or MyDOS straight into the program, from DOS disks you
have.

**MS-DOS:** `r2r/msdos/ft.exe`, by itself.

**MS-DOS with fujinet-nio:** `make nio-fnlib` once, on the host (it builds
fujinet-nio-lib's `msdos-f5` library with Open Watcom, from a checkout:
`FNLIB_NIO=dir`), then

    defoogi make msdos-nio

for `r2r/nio/msdos/ft.exe`. That firmware reaches TNFS servers and its own
disk (`PERSIST:///`, or `SD0:///` and `FLASH:///` by name); it has no FTP,
SMB, NFS or SFTP, and cannot list an HTTP directory. Delete, rename and move
on a remote place need firmware and a fujinet-nio-lib with FileDevice's
DeletePath and RenamePath; without them FT says "Not supported" and a move
leaves its source where it was. The terminal takes `TELNET://` and `TCP://`.

**Apple II:** `r2r/apple2/FT.SYSTEM#FF2000` is the file (type SYS, loaded
at $2000) for any ProDOS disk; `ft.po` is a disk that boots into it. The
program is packed and unpacks itself; its overlays are in the same file.

**Heathkit H89:** `make h89-fnlib` once, on the host (it builds
fujinet-lib with zsdcc, the compiler the program needs for its size, from
a fujinet-lib checkout: `FNLIB_H89=dir`), then

    defoogi make h89-cpm h89-hdos

for `r2r/h89-cpm/ft.com` and `FT.OVL` (CP/M 2.2) and `r2r/h89-hdos/ft.abs` (HDOS 2.0;
its overlays are in the same file, and it fits with the FujiNet's driver
FN: loaded). After a header or the Makefile's sizes have changed, remove
`build/ft/h89-cpm` and `build/ft/h89-hdos`: these two builds follow neither.

Under CP/M `FT.OVL` goes on the same disk as `FT.COM`, from the same build.
FT needs a 52K system; it uses what a bigger one has for longer lists, and
says so and leaves if there is too little. FNDISK, where it loads below the
CCP, takes 4.25K of that. FT looks for `FT.OVL` on the drive it was started
from, the current one and A:, and otherwise asks.

**Coleco Adam:** `make adam-fnlib` once, on the host, then

    defoogi make adam adam_cpm

for `r2r/adam/ft-eos.ddp` and `ft-eos.dsk` (EOS media that boot the program
and have room for files) and `r2r/adam_cpm/ft.com` and `ft.dsk` (a CP/M 2.2
boot disk: type FT). `tools/h89/mkdisks.sh` makes the H89's disk images.

**OSI Challenger 1P:** `make osic1p` on the host, with cc65 and a fujinet-lib
that has the osic1p target built (`FNLIB_OSI=dir`), makes `r2r/osic1p/ft.65d`
and `ft-48.65d`.

`make help-text` rewraps `help/ft.help` for each platform's screen after
the text has changed.

## Tests

    make -C tests

runs the whole program under gcc, with a fake FujiNet and a fake local
disk, on seven screen shapes, and once more as the fujinet-nio build when
there is a fujinet-nio-lib checkout (`FNLIB_NIO=dir`). A scenario is a script of keys;
`{SHOT:name}` in one saves the screen as text in `tests/out/<shape>/`.

Each platform's build is also run live, against a FujiNet of its own in a
network namespace, by a matrix of scenarios that checks the files left
behind. Screenshots land in `build/rig-out/`.

    make -C tools/atarisim asim
    tools/atari/matrix.sh       a cycle-exact Atari (asim, on libatari800)
                                and fujinet-pc over NetSIO, real DOS disks
    tools/msdos/matrix.sh       MAME's IBM PC, DOS 2.1 with FUJINET.SYS,
                                fujinet-pc on its serial port
    tools/apple2/matrix.sh      AppleWin's core with FujiNet on SmartPort
                                (a2rig): enhanced //e, //e, II+
    tools/h89/matrix.sh         fujinet-go-h89-desktop's headless H89 and
                                its FujiNet, under CP/M and under HDOS
    tools/osi/matrix.sh         fujinet-go-osi-desktop's C1P, both screens
    tools/adam/matrix.sh        adamcore and an ADAM fujinet-pc, under EOS
                                and under CP/M

## Layout

    src/            the program: panes, store, copy engine, N: driver, dialogs
    src/ext/        the parts a small machine keeps in overlays
    src/<platform>/ screen, keys, local file system, memory map
    src/nio/        files, swap and terminal line on fujinet-nio (nio.mk)
    help/           the help text, one source for every screen width
    tests/          host tests
    tools/          help, overlay and packing tools; a rig for each platform
