/*
 * Host tests. Each scenario runs the whole program in a child process,
 * against a fresh fake network and local disk, driven by a key script;
 * then it checks the screen and the files.
 */
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "ui.h"
#ifdef NET_NIO
#include "fakenio.h"
#else
#include "fakefn.h"
#include "fujinet-network.h"
#endif
#include "hostloc.h"
#include "hostscr.h"

int ft_main(void);

/* fujinet-nio lists directories first, the N: device all names together */
#ifdef NET_NIO
#define TO_GAMES "{DOWN}"               /* in the FujiNet's root */
#define TO_LONG  "{DOWN}{DOWN}"         /* in pub: the long name, the directory */
#define TO_DEEP  "{DOWN}"
#define TO_AUTO  "{DOWN}{DOWN}{DOWN}"   /* in the root with New Folder added */
#define HOST_URL "tnfs://host/"
#else
#define TO_GAMES "{DOWN}{DOWN}"
#define TO_LONG  "{DOWN}"
#define TO_DEEP  "{DOWN}{DOWN}"
#define TO_AUTO  "{DOWN}{DOWN}"
#define HOST_URL "TNFS://host/"
#endif

static int failures;

#define TWO_PANES (LAY_SMALL > 0)       /* both panes' lists are on screen */
#define WIDE (SCR_COLS >= 32)           /* long names show enough to check */

static void check(int good, const char *what)
{
    if (!good) {
        ++failures;
        printf("    FAIL: %s\n", what);
    }
}

static void put_file(const char *path, long size, int seed)
{
    FILE *file = fopen(path, "wb");
    long pos;

    if (!file) {
        perror(path);
        exit(2);
    }
    for (pos = 0; pos < size; ++pos)
        fputc((int) ((pos * 7 + seed) & 0xFF), file);
    fclose(file);
}

static void put_text(const char *path, const char *text)
{
    FILE *file = fopen(path, "wb");

    fputs(text, file);
    fclose(file);
}

static long size_of(const char *path)
{
    struct stat info;

    return stat(path, &info) ? -1 : (long) info.st_size;
}

static int same(const char *one, const char *two)
{
    char cmd[2048];

    snprintf(cmd, sizeof(cmd), "cmp -s '%s' '%s'", one, two);
    return system(cmd) == 0;
}

/* a fresh world: work/net is the network, work/loc holds D1 and D2 */
static void world(void)
{
    if (system("rm -rf work && mkdir -p work/net/SD/FujiNet work/net/SD/games "
               "work/net/host/pub/deep/deeper work/loc/D1/DOCS work/loc/D2"))
        exit(2);
    put_file("work/loc/D1/DOS.SYS", 4875, 1);
    put_file("work/loc/D1/GAME.COM", 12000, 2);
    put_file("work/loc/D1/LETTER.TXT", 700, 3);
    put_file("work/loc/D1/NOTES.TXT", 0, 4);
    put_file("work/loc/D1/DOCS/README.TXT", 2048, 5);
    put_file("work/net/SD/autorun.atr", 92176, 6);
    put_file("work/net/SD/games/Alley Cat (1983)(Synapse).atr", 92176, 7);
    put_file("work/net/SD/games/jumpman.xex", 31000, 8);
    put_file("work/net/host/pub/readme.txt", 300, 9);
    put_file("work/net/host/pub/A Very Long File Name For Testing (v1.2).tar.gz", 1500000, 10);
    put_file("work/net/host/pub/deep/one.bin", 1023, 11);
    put_file("work/net/host/pub/deep/deeper/two.bin", 70000, 12);
    fake_root = "work/net";
    host_root = "work/loc";
#ifdef NET_NIO                         /* (the FujiNet's own disk is always listed first) */
    fake_slots[0] = "tnfs://host/";
    fake_slots[1] = "sd0:/games";
#else
    fake_slots[0] = "SD";
    fake_slots[1] = "host";
#endif
}

/* run the program on a script until the script ends or the program quits */
static void play(const char *script)
{
    scr_script(script);
    memset(panes, 0, sizeof(panes));
    act = 0;
    if (!setjmp(scr_done_jmp))
        ft_main();
}

/* ---- scenarios ---- */

static void t_start(void)
{
    play("{SHOT:start}");
    check(scr_has("DOS.SYS"), "local file listed");
    check(!TWO_PANES || scr_has("autorun.atr"), "SD file listed");
    check(scr_has("D1:"), "local path shown");
    check(scr_has(NET_HOME), "remote path shown");
    /* the program's first dialog: what is typed has to show */
    play("G{CLEAR}ZQXJ{SHOT:field}");
    check(scr_has("ZQXJ"), "the first dialog's field shows what is typed");
}

static void t_nav(void)
{
    play("{SHOT:nav1}{ENTER}{SHOT:nav2}");
    check(scr_has("README.TXT"), "entered DOCS");
    check(scr_has("D1:DOCS>"), "path shows DOCS");
    play("{ENTER}{DOWN}U{SHOT:nav3}");
    check(scr_has("GAME.COM"), "back at the top");
    play("{TAB}" TO_GAMES "{ENTER}{SHOT:nav4}");
    check(scr_has("jumpman.xex"), "entered games on SD");
    check(scr_has(NET_HOME "games/"), "remote path shows games");
}

static void t_copy_up(void)
{
    play("{DOWN}{DOWN}C{SHOT:copy1}{ENTER}{SHOT:copy2}");
    check(same("work/loc/D1/GAME.COM", "work/net/SD/GAME.COM"), "GAME.COM copied to SD");
    check(scr_has("GAME.COM"), "destination pane shows the copy");
}

static void t_copy_down(void)
{
    play("{TAB}G{CLEAR}tnfs://host/pub{ENTER}{SHOT:down1}" TO_LONG "C{SHOT:down2}{ENTER}{SHOT:down3}");
    check(same("work/net/host/pub/A Very Long File Name For Testing (v1.2).tar.gz",
               "work/loc/D1/AVERYLON.GZ"), "long remote name copied to an 8.3 name");
}

#ifndef NET_NIO
/* a read that fails part way must not leave a short file behind as if all were well */
static void t_lost_read(void)
{
    fake_lose = 700;
    play("{TAB}G{CLEAR}tnfs://host/pub{ENTER}{DOWN}C{ENTER}{SHOT:lost1}");
    fake_lose = 0;
    check(size_of("work/loc/D1/AVERYLON.GZ") < 0, "no part of a file whose read failed is kept");
    check(scr_has("Timed out") || scr_has("Skip"), "the failure is shown");
}
#else
static void t_lost_read(void)
{
    const char *there = "work/net/host/pub/A Very Long File Name For Testing (v1.2).tar.gz";
    const char *here = "work/loc/D1/AVERYLON.GZ";
    const char *copy = "{TAB}G{CLEAR}tnfs://host/pub{ENTER}{DOWN}{DOWN}C{ENTER}{SHOT:lost}";

    play(copy);
    check(same(there, here), "the copy, when all is well");
    unlink(here);
    fake_deaf = 1;
    play(copy);
    fake_deaf = 0;
    check(size_of(here) < 0, "no part of a file whose read failed is kept");
    check(scr_has("Timed out"), "the failure is shown");
    fake_cut = 9000;
    play(copy);
    fake_cut = 0;
    check(size_of(here) < 0, "a file that ends too soon is a failure, not a short file");
}

/* the far disk fills up: nothing is left there, and a move keeps its source */
static void t_full(void)
{
    fake_room = 5000;
    play("{DOWN}{DOWN}M{ENTER}{SHOT:full1}");
    check(scr_has("No space left"), "a full disk is told");
    play("");
    check(size_of("work/net/SD/GAME.COM") < 0, "no part of the file is left");
    check(size_of("work/loc/D1/GAME.COM") == 12000, "the source of a failed move stays");
}

static void t_no_delete(void)
{
    fake_old = 1;
    play("{TAB}{DOWN}{DOWN}D{SHOT:nodel1}Y{SHOT:nodel2}");
    check(scr_has("Not supported"), "firmware without DeletePath: told so");
    check(size_of("work/net/SD/autorun.atr") == 92176, "and the file is there");
    play("{TAB}{DOWN}{DOWN}R{CLEAR}auto.atr{ENTER}{SHOT:noren}");
    check(scr_has("Not supported"), "firmware without RenamePath: told so");
}

static void t_remote_ops(void)
{
    put_file("work/net/SD/second.atr", 10, 1);
    play("{TAB}{DOWN}{DOWN}R{CLEAR}second.atr{ENTER}{SHOT:rem1}");
    check(scr_has("Already there"), "a rename never replaces a file");
    check(size_of("work/net/SD/second.atr") == 10, "which stays as it was");
    play("{TAB}Ngames{ENTER}{SHOT:rem2}");
    check(scr_has("Already there"), "a directory that is there already");
    /* the driver sends again what got no answer, and it has been done by then */
    fake_twice = 1;
    play("{TAB}{DOWN}{DOWN}R{CLEAR}new.atr{ENTER}{SHOT:rem3}");
    check(!scr_has("Could not") && size_of("work/net/SD/new.atr") == 92176, "a rename done twice");
    play("{TAB}{DOWN} DY{SHOT:rem4}");
    check(!scr_has("Skip") && size_of("work/net/SD/games") < 0, "a tree deleted, each call twice");
    fake_twice = 0;
    play("{TAB}G{CLEAR}TNFS://host/pub/{ENTER}{END}R{CLEAR}Read Me{ENTER}NNew{ENTER}{SHOT:rem7}");
    check(size_of("work/net/host/pub/Read Me") == 300 && size_of("work/net/host/pub/New") >= 0,
          "a URL in capitals: rename and new directory");
    play("G{CLEAR}ftp://host/{ENTER}{SHOT:rem5}");
    check(scr_has("Bad address"), "a kind of place the firmware does not know");
    play("{TAB}{DOWN}{DOWN}C{ENTER}");
    play("G{CLEAR}tnfs://host/nowhere/{ENTER}{SHOT:rem6}");
    check(scr_has("Not found"), "a directory that is not there");
}

/* a file's own date, and one from before there was DOS */
static void t_dates(void)
{
    if (system("touch -d '2024-02-29 23:59:58 UTC' work/net/SD/autorun.atr"))
        exit(2);
    play("{TAB}{DOWN}{DOWN}{SHOT:date1}");
    check(scr_has("2024-02-29") && scr_has("92176"), "date and exact size of a remote file");
    if (system("touch -d '2100-03-01 00:00:00 UTC' work/net/SD/autorun.atr"))
        exit(2);
    play("{TAB}{DOWN}{DOWN}{SHOT:date2}");
    check(scr_has("2100-03-01"), "2100 is no leap year");
    if (system("touch -d '1979-12-31 UTC' work/net/SD/autorun.atr"))
        exit(2);
    play("{TAB}{DOWN}{DOWN}{SHOT:date3}");
    check(!scr_has("1979") && !scr_has("2107") && scr_has("92176"), "no date rather than a wrong one");
}
#endif

static void t_tags(void)
{
    play("+{CLEAR}*.TXT{ENTER}{SHOT:tags1}C{ENTER}{SHOT:tags2}");
    check(same("work/loc/D1/LETTER.TXT", "work/net/SD/LETTER.TXT"), "LETTER.TXT copied");
    check(size_of("work/net/SD/NOTES.TXT") == 0, "empty NOTES.TXT copied");
    check(size_of("work/net/SD/GAME.COM") < 0, "untagged file not copied");
}

static void t_tree(void)
{
    /* remote tree to the local disk, then a local tree to the SD card */
    play("{TAB}G{CLEAR}TNFS://host/pub/{ENTER}" TO_DEEP " C{SHOT:tree1}{ENTER}{SHOT:tree2}");
    check(same("work/net/host/pub/deep/one.bin", "work/loc/D1/DEEP/ONE.BIN"), "tree: one.bin");
    check(same("work/net/host/pub/deep/deeper/two.bin", "work/loc/D1/DEEP/DEEPER/TWO.BIN"),
          "tree: deeper/two.bin");
    play("{DOWN} C{ENTER}{SHOT:tree3}");
    check(same("work/loc/D1/DOCS/README.TXT", "work/net/SD/DOCS/README.TXT"), "tree up: README.TXT");
}

static void t_move_delete(void)
{
    play("{DOWN}{DOWN}{DOWN}M{ENTER}{SHOT:move1}");
    check(size_of("work/loc/D1/LETTER.TXT") < 0, "moved file left the source");
    check(size_of("work/net/SD/LETTER.TXT") == 700, "moved file arrived");
    play("{DOWN}D{SHOT:del1}Y{SHOT:del2}");
    check(size_of("work/loc/D1/DOS.SYS") < 0, "deleted file is gone");
    play("{DOWN}D{ENTER}");
    check(size_of("work/loc/D1/GAME.COM") == 12000, "Enter on delete means no");
    play(" D{SHOT:del3}Y{SHOT:del4}");
    check(size_of("work/loc/D1/DOCS") < 0, "deleted directory tree is gone");
}

static void t_rename_mkdir(void)
{
    play("{DOWN}R{CLEAR}boot.sys{ENTER}{SHOT:ren1}");
    check(size_of("work/loc/D1/BOOT.SYS") == 4875, "renamed with the DOS's rules");
    play("Nstuff{ENTER}{SHOT:mkdir1}");
    check(size_of("work/loc/D1/STUFF") >= 0, "local directory made");
    play("{TAB}NNew Folder{ENTER}{SHOT:mkdir2}");
    check(size_of("work/net/SD/New Folder") >= 0, "remote directory made as typed");
    play("{TAB}" TO_AUTO "R{CLEAR}auto.atr{ENTER}{SHOT:ren2}");
    check(size_of("work/net/SD/auto.atr") == 92176, "remote rename");
}

static void t_over(void)
{
    put_file("work/net/SD/GAME.COM", 5, 0);
    play("{DOWN}{DOWN}C{ENTER}{SHOT:over1}S");
    check(size_of("work/net/SD/GAME.COM") == 5, "skip keeps the old file");
    play("{DOWN}{DOWN}C{ENTER}O{SHOT:over2}");
    check(size_of("work/net/SD/GAME.COM") == 12000, "over replaces it");
}

static void t_marks(void)
{
    play("B{SHOT:marks1}Agames{ENTER}{SHOT:marks2}{ESC}");
    check(size_of("work/net/SD/FujiNet/ft/bookmarks") > 0, "bookmark file written");
    play("{TAB}B{SHOT:marks3}{DOWN}{DOWN}{ENTER}{SHOT:marks4}");
    check(scr_has(HOST_URL), "host slot opened as a place");
    play("B{ENTER}{SHOT:marks5}");
    check(scr_has("D1:"), "own bookmark opened");
    play("BDY{SHOT:marks6}{ESC}");
    check(size_of("work/net/SD/FujiNet/ft/bookmarks") == 0, "bookmark deleted");
}

static void t_filter(void)
{
    play("F*.TXT{ENTER}{SHOT:filter1}");
    check(scr_has("LETTER.TXT") && !scr_has("GAME.COM"), "filter hides other files");
    check(scr_has("DOCS"), "filter keeps directories");
    play("{TAB}G{CLEAR}sd:///games/*.xex{ENTER}{SHOT:filter2}");
    check(scr_has("jumpman.xex") && !scr_has("Alley"), "wildcard in a typed URL");
}

#ifndef NET_NIO
static void t_login(void)
{
    put_text("work/net/host/.login", "thom:secret\n");
    play("G{CLEAR}FTP://host/pub/{ENTER}{SHOT:login1}thom{ENTER}secret{ENTER}{SHOT:login2}");
    check(scr_has("readme.txt"), "listing after logging in");
}
#endif

static void t_big(void)
{
    char path[256];
    int idx;

    mkdir("work/net/host/big", 0777);
    for (idx = 0; idx < 2000; ++idx) {
        snprintf(path, sizeof(path), "work/net/host/big/File Number %04d (%s).%s", idx,
                 idx % 3 ? "disk image" : "program", idx % 3 ? "atr" : "xex");
        put_file(path, idx * 37 % 5000, idx);
    }
    play("{TAB}G{CLEAR}TNFS://host/big/{ENTER}{SHOT:big1}{END}{SHOT:big2}");
    check(scr_has("2000"), "2000 entries listed");
    check(scr_has(WIDE ? "File Number 1999" : "File Number"), "the last entry comes back from swap");
    play("{TAB}G{CLEAR}TNFS://host/big/{ENTER}"
         "+{CLEAR}*.xex{ENTER}{SHOT:big3}{HOME}{PGDN}{PGDN}{SHOT:big4}");
    check(scr_has("667"), "667 tagged by wildcard");
    check(size_of("work/net/SD/FujiNet/ft/swap") > 0, "the swap file was used");
}

static void t_big_noswap(void)
{
    char path[256];
    int idx;

    mkdir("work/net/host/big", 0777);
    for (idx = 0; idx < 400; ++idx) {
        snprintf(path, sizeof(path), "work/net/host/big/File Number %04d.atr", idx);
        put_file(path, 10, idx);
    }
    fake_nosd = 1;
    play("{TAB}G{CLEAR}TNFS://host/big/{ENTER}{SHOT:noswap1}");
    check(!scr_has("400"), "list was cut short without swap");
    check(scr_has("cut short"), "and says so");
    check(scr_has(WIDE ? "File Number 0000" : "File Number"), "but shows what fits");
}

#ifndef NET_NIO
static void t_old(void)
{
    fake_old = 1;
    play("{TAB}G{CLEAR}TNFS://host/pub/{ENTER}{SHOT:old1}");
    check(scr_has("readme.txt"), "old firmware: short name");
    check(scr_has("deep"), "old firmware: directory");
    check(scr_has(WIDE ? "A Very Long File" : "A Very Lon"), "old firmware: long name");
}

static void t_atari(void)
{
    fake_atari = 1;
    play("{TAB}{SHOT:atari1}{DOWN}{DOWN}{ENTER}{SHOT:atari2}");
    check(scr_has("jumpman.xex"), "Atari line ends: listing");
    check(!scr_has("FREE SECTORS"), "Atari line ends: no trailer entry");
}

static void t_text(void)
{
    play("{DOWN}{DOWN}{DOWN}C{ENTER}");
    check(fake_trans == OPEN_TRANS_NONE, "copies start out byte for byte");
    play("E{SHOT:text1}{DOWN}{DOWN}{DOWN}C{SHOT:text2}{ENTER}O");
    check(fake_trans == OPEN_TRANS_LF, "E: the next copy is opened as text");
    check(scr_has("LETTER.TXT"), "and the panes are back");
}

#else
/* the line ends are changed here: this computer's are CR LF */
static void t_text(void)
{
    static char big[9001];
    int idx;

    put_text("work/loc/D1/LETTER.TXT", "one\r\n\r\nlone\rCR\r\r\nlast\r");
    play("E{DOWN}{DOWN}{DOWN}C{ENTER}");
    put_text("work/want", "one\n\nlone\rCR\r\nlast\r");
    check(same("work/want", "work/net/SD/LETTER.TXT"), "text out: CR LF becomes LF, a lone CR stays");
    put_text("work/net/SD/up.txt", "a\nb\r\n\n");
    play("{TAB}F*.txt{ENTER}{DOWN}{DOWN}{DOWN}C{ENTER}");
    put_text("work/want", "a\r\nb\r\n\r\n");
    check(same("work/want", "work/loc/D1/UP.TXT"), "text in: LF becomes CR LF, CR LF stays");
    /* nothing but line ends, and more of them than a buffer holds */
    for (idx = 0; idx < 9000; ++idx)
        big[idx] = '\n';
    put_text("work/net/SD/up.txt", big);
    play("{TAB}F*.txt{ENTER}{DOWN}{DOWN}{DOWN}C{ENTER}O");
    check(size_of("work/loc/D1/UP.TXT") == 18000, "text in: twice as long");
    play("F*.TXT{ENTER}{END}C{ENTER}");
    check(size_of("work/net/SD/UP.TXT") == 9000, "text out: half as long");
    play("EE{SHOT:text1}");
    check(scr_has("bytes as they are"), "and back to bytes");
}
#endif

static void t_help(void)
{
    play("?{SHOT:help1} {SHOT:help2}{ESC}C{HELP}{SHOT:help3}{ESC}{SHOT:help4}{ESC}");
    check(scr_has("DOS.SYS"), "back on the panes after help");
}

/* turns of the terminal, each with a key that means nothing there */
#define POLLS "{POLL}{UP}{POLL}{UP}{POLL}{UP}{POLL}{UP}{POLL}{UP}"

static void t_term(void)
{
#ifdef NET_NIO
    /* WILL ECHO twice, DO TTYPE, a subnegotiation, a doubled 255 */
    put_text("work/net/bbs:23", "\377\373\001\377\373\001\377\375\030Welcome \377\372\030\001x\377\360"
             "to the BBS\377\377\r\nlogin: ");
    play("Tbbs{ENTER}" POLLS POLLS POLLS "{POLL}m{POLL}e{POLL}{ENTER}{SHOT:term0}");
    check(scr_has("Welcome to the BBS") && scr_has("login:"), "the far end's text without its commands");
    check(fake_sentlen == 10 && !memcmp(fake_sent, "\377\375\001\377\374\030me\r\0", 10),
          "one yes to echo, no to the rest, a return as CR NUL");
    play("T{POLL}{END}");
    play("Tnowhere{ENTER}{SHOT:term5}");
    check(scr_has("Could not connect"), "no such host");
    play("Tssh://bbs{ENTER}{SHOT:term6}");
    check(scr_has("Could not connect"), "a kind of line the firmware does not know");
#else
    put_text("work/net/bbs", "Welcome to the BBS\r\nlogin: ");
#endif
    play("Tbbs{ENTER}{SHOT:term1}{POLL}{BACK}{SHOT:term2}T{SHOT:term3}{POLL}{END}{SHOT:term4}");
    check(scr_has("DOS.SYS"), "back on the panes after the terminal");
}

static const struct {
    const char *name;
    void (*run)(void);
} tests[] = {
    { "start", t_start }, { "nav", t_nav }, { "copy_up", t_copy_up },
    { "copy_down", t_copy_down }, { "lost_read", t_lost_read }, { "tags", t_tags }, { "tree", t_tree },
    { "move_delete", t_move_delete }, { "rename_mkdir", t_rename_mkdir },
#ifdef NET_NIO
    { "full", t_full }, { "no_delete", t_no_delete }, { "remote_ops", t_remote_ops },
    { "dates", t_dates },
#else
    { "login", t_login }, { "old", t_old }, { "atari", t_atari },
#endif
    { "over", t_over }, { "marks", t_marks }, { "filter", t_filter },
    { "big", t_big }, { "big_noswap", t_big_noswap },
    { "text", t_text }, { "help", t_help },
    { "term", t_term }
};

#undef main
int main(int argc, char **argv)
{
    size_t idx;
    int bad = 0, status;
    pid_t pid;

    scr_outdir = ".";
    for (idx = 0; idx < sizeof(tests) / sizeof(tests[0]); ++idx) {
        if (argc > 1 && strcmp(argv[1], tests[idx].name))
            continue;
        printf("  %s\n", tests[idx].name);
        fflush(stdout);
        pid = fork();
        if (!pid) {
            world();
            tests[idx].run();
            exit(failures ? 1 : 0);
        }
        waitpid(pid, &status, 0);
        if (!WIFEXITED(status) || WEXITSTATUS(status)) {
            ++bad;
            if (!WIFEXITED(status))
                printf("    CRASHED\n");
        }
    }
    printf("%s\n", bad ? "FAILED" : "all passed");
    return bad != 0;
}
