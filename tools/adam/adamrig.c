/*
 * adamrig.c -- the Coleco Adam live, headless: adamcore's library (the
 * FujiNet Go Adam desktop's core) with FujiNet-PC on its AdamNet link.
 * After FujiNet Golf's tools/tmssim/tmsrun.c.
 *
 *   adamrig MAP SCRIPT OUTDIR
 *
 * FujiNet-PC (an ADAM build) dials our AdamNet-over-IP listener
 * ($ADAMRIG_BOIP, default 9990), which is waited for; EOS then boots
 * whatever it has mounted first. Frames keep wall time. The ROMs come from
 * $ROMS (default ~/Workspace/adam-roms: OS7.rom, EOS.rom, WP.rom). SYM is a
 * name from MAP (z88dk's) or 0x....  The script, a command a line (#
 * comments):
 *
 *   wait N            N frames
 *   until SYM V [N]   frames till the byte at SYM is V (N at most: 3600)
 *   type TEXT         keys from the Adam's keyboard, each once the program
 *                     wants one (kbd_idle) and until it took it (kbd_taken)
 *   press KEY...      the same by name: RETURN ESC TAB BKSP DELETE SPACE UP
 *                     DOWN LEFT RIGHT HOME F1-F6 WILD UNDO MOVE STORE
 *                     INSERT PRINT CLEAR
 *   raw TEXT          keys, one every 6 frames, unasked (\r is RETURN)
 *   hit KEY...        the same by name
 *   settle            till the program wants a key
 *   need TEXT         stop unless TEXT is on the screen
 *   seek TEXT [N]     ...or appears within N frames (600); _ is a space
 *   peek SYM [N]      N bytes in hex
 *   vram FILE         the 16K of video RAM, then the VDP's 8 registers
 *   shot NAME         OUTDIR/NAME.ppm, and NAME.txt from the program's cells
 *   guard             the timing guard's count starts here (after EOS's own)
 *   trap LOW HIGH     from here on, stop when the CPU gets to LOW..HIGH-1 (hex)
 *                     with its stack above there (a system gone back wrong)
 *                     and print the jumps among the last 65,000 instructions
 *   watch SYM         ...or when the byte at SYM changes
 *   regs              the CPU's registers
 *
 * The VDP timing guard is always on: while the display is on and the beam
 * is in the picture, two accesses need 29 T-states between them. adamcore
 * does not model that, so a run with violations exits 3.
 * Exits 0 at the script's end, 2 when a wait runs out.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include "adamcore.h"
#include "adamcore_debug.h"

#define WINDOW 29               /* T-states: 8 us at 3.579545 MHz = 28.6 */
#define COLS 40
#define ROWS 24

static adamcore *core;
static const char *outdir;
static uint64_t frames;
static int line_num;

static struct sym { char *name; uint16_t addr; } *syms;
static int sym_count;

static void read_map(const char *path)
{
    FILE *file = fopen(path, "r");
    char line[512], name[256];
    unsigned addr;

    if (!file) { perror(path); exit(1); }
    while (fgets(line, sizeof line, file))
        if (sscanf(line, "%255s = $%x", name, &addr) == 2) {
            syms = realloc(syms, (sym_count + 1) * sizeof *syms);
            syms[sym_count].name = strdup(name);
            syms[sym_count++].addr = (uint16_t) addr;
        }
    fclose(file);
}

static int find(const char *name)
{
    char under[256];
    int idx;

    if (name[0] == '0' && (name[1] == 'x' || name[1] == 'X'))
        return (int) strtol(name, NULL, 16);
    snprintf(under, sizeof under, "_%s", name);
    for (idx = 0; idx < sym_count; ++idx)
        if (!strcmp(syms[idx].name, name) || !strcmp(syms[idx].name, under))
            return syms[idx].addr;
    return -1;
}

static uint16_t addr_of(const char *name)
{
    int addr = find(name);

    if (addr < 0) { fprintf(stderr, "adamrig: no symbol %s\n", name); exit(1); }
    return (uint16_t) addr;
}

/* ---- the VDP timing guard ---- */
static uint64_t now_cyc, last_cyc, faults, checked;
static int last_data, read_wait, half;

static uint16_t trail[65536], trap_low, trap_high;       /* the "trap" command */
static unsigned trail_pos;
static uint16_t watch_at;                                /* the "watch" command */
static uint8_t watch_was;

static int exec_hook(void *user, adamcore *mach, uint16_t pcnt)
{
    adamcore_z80_regs regs;

    (void) user;
    adamcore_get_regs(mach, &regs);
    now_cyc = regs.cycles;
    if (trap_high) {
        unsigned idx;

        trail[trail_pos++ & 65535] = pcnt;
        if ((pcnt >= trap_low && pcnt < trap_high && regs.sp >= trap_high) ||
            (watch_at && adamcore_peek(mach, watch_at) != watch_was)) {
            printf("TRAP at %04X, sp %04X, by way of", pcnt, regs.sp);
            for (idx = trail_pos - 65535; idx != trail_pos; ++idx)     /* (jumps only) */
                if ((uint16_t) (trail[idx & 65535] - trail[(idx - 1) & 65535]) > 4)
                    printf(" %04X>%04X", trail[(idx - 1) & 65535], trail[idx & 65535]);
            printf("\n");
            exit(4);
        }
    }
    return 0;
}

static void bus_hook(void *user, int kind, uint16_t port, uint8_t val)
{
    int data = !(port & 1), write = kind == ADAMCORE_BUS_IO_W;
    uint8_t vreg[8], stat;
    uint16_t vadr;
    int beam;

    (void) user;
    if ((kind != ADAMCORE_BUS_IO_R && !write) || (port & 0xE0) != 0xA0)
        return;
    if (!data) {
        if (!write)
            half = 0;
        else if (half) {
            half = 0;
            read_wait = !(val & 0xC0);
        } else
            half = 1;
    }
    adamcore_vdp_state(core, vreg, &stat, &vadr);
    adamcore_debug_beam(core, &beam, NULL);
    if (last_cyc && (vreg[1] & 0x40) && beam < 192) {
        unsigned gap = (unsigned) (now_cyc - last_cyc);

        ++checked;
        if ((last_data || (read_wait && data && !write)) && gap < WINDOW && ++faults <= 8) {
            adamcore_z80_regs regs;

            adamcore_get_regs(core, &regs);
            printf("GUARD line %d pc %04X gap %u\n", beam, regs.pc, gap);
        }
    }
    if (data)
        read_wait = 0;
    last_cyc = now_cyc;
    last_data = data;
}

/* ---- running, at the machine's pace ---- */
static void frame(void)
{
    static struct timespec start;
    static uint64_t count;
    struct timespec now, rest;
    double due, gone;
    int chan;

    adamcore_debug_run(core, 0, 0, &chan);
    ++frames;
    if (!count++)
        clock_gettime(CLOCK_MONOTONIC, &start);
    due = (double) count * 59736.0 / 3579545.0;
    clock_gettime(CLOCK_MONOTONIC, &now);
    gone = (double) (now.tv_sec - start.tv_sec) + (double) (now.tv_nsec - start.tv_nsec) / 1e9;
    if (due > gone) {
        rest.tv_sec = (time_t) (due - gone);
        rest.tv_nsec = (long) ((due - gone - (double) rest.tv_sec) * 1e9);
        nanosleep(&rest, NULL);
    }
}

static void shot(const char *name)
{
    char path[1024];
    int wid, hgt, idx, cells = find("scr_cells");
    const uint16_t *pix = adamcore_framebuffer(core, &wid, &hgt);
    FILE *file;

    snprintf(path, sizeof path, "%s/%s.ppm", outdir, name);
    if (!(file = fopen(path, "wb"))) { perror(path); exit(1); }
    fprintf(file, "P6\n%d %d\n255\n", wid, hgt);
    for (idx = 0; idx < wid * hgt; idx++) {
        fputc(((pix[idx] >> 11) & 0x1F) << 3, file);
        fputc(((pix[idx] >> 5) & 0x3F) << 2, file);
        fputc((pix[idx] & 0x1F) << 3, file);
    }
    fclose(file);
    if (cells >= 0) {
        snprintf(path, sizeof path, "%s/%s.txt", outdir, name);
        file = fopen(path, "w");
        for (idx = 0; idx < COLS * ROWS; ++idx) {
            uint8_t chr = adamcore_peek(core, (uint16_t) (cells + idx));

            fputc(chr >= ' ' && chr < 0x7F ? chr : '.', file);
            if (idx % COLS == COLS - 1)
                fputc('\n', file);
        }
        fclose(file);
    }
    printf("SHOT %s\n", name);
}

static int on_screen(const char *text)
{
    char all[COLS * ROWS + 1];
    int idx;
    uint16_t cells = addr_of("scr_cells");

    for (idx = 0; idx < COLS * ROWS; ++idx) {
        all[idx] = (char) adamcore_peek(core, (uint16_t) (cells + idx));
        if (!all[idx])
            all[idx] = 1;
    }
    all[idx] = 0;
    return strstr(all, text) != NULL;
}

static void stop(const char *why)
{
    adamcore_z80_regs regs;

    adamcore_get_regs(core, &regs);
    printf("STUCK: %s (line %d; pc %04X sp %04X)\n", why, line_num, regs.pc, regs.sp);
    shot("stuck");
    exit(2);
}

static void settle(void)
{
    uint16_t idle = addr_of("kbd_idle");
    int left = 60 * 90;

    frame();
    frame();
    while (adamcore_peek(core, idle) != 1)
        if (!--left)
            stop("the program never wanted a key");
        else
            frame();
    frame();                    /* (the picture is the one the beam last finished) */
    frame();
}

static const struct { const char *name; uint8_t code; } keys[] = {
    { "RETURN", 0x0D }, { "ESC", 0x1B }, { "TAB", 0x09 }, { "BKSP", 0x08 }, { "SPACE", ' ' },
    { "UP", 0xA0 }, { "RIGHT", 0xA1 }, { "DOWN", 0xA2 }, { "LEFT", 0xA3 }, { "HOME", 0x80 },
    { "F1", 0x81 }, { "F2", 0x82 }, { "F3", 0x83 }, { "F4", 0x84 }, { "F5", 0x85 }, { "F6", 0x86 },
    { "WILD", 0x90 }, { "UNDO", 0x91 }, { "MOVE", 0x92 }, { "STORE", 0x93 }, { "INSERT", 0x94 },
    { "PRINT", 0x95 }, { "CLEAR", 0x96 }, { "DELETE", 0x97 },
};

static uint8_t key_code(const char *name)
{
    size_t idx;

    for (idx = 0; idx < sizeof keys / sizeof *keys; ++idx)
        if (!strcmp(keys[idx].name, name))
            return keys[idx].code;
    fprintf(stderr, "adamrig: no key %s\n", name);
    exit(1);
}

static void tap(uint8_t code, int asked)
{
    int left;

    if (asked) {
        uint16_t taken = addr_of("kbd_taken");
        uint8_t before;

        settle();
        before = adamcore_peek(core, taken);
        adamcore_inject_key(core, code);
        for (left = 600; left && adamcore_peek(core, taken) == before; --left)
            frame();
        if (!left)
            stop("a key was not taken");
    } else {
        adamcore_inject_key(core, code);
        for (left = 0; left < 6; ++left)
            frame();
    }
}

int main(int argc, char **argv)
{
    static char rom[3][1100];
    static const char *const names[3] = { "OS7", "EOS", "WP" };
    adamcore_config cfg;
    char line[1024], dir[1000], *word, *rest;
    FILE *script;
    int idx, tries = 0;

    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc != 4) { fprintf(stderr, "usage: adamrig MAP SCRIPT OUTDIR\n"); return 1; }
    read_map(argv[1]);
    outdir = argv[3];
    if (getenv("ROMS"))
        snprintf(dir, sizeof dir, "%s", getenv("ROMS"));
    else
        snprintf(dir, sizeof dir, "%s/Workspace/adam-roms", getenv("HOME"));
    for (idx = 0; idx < 3; ++idx)
        snprintf(rom[idx], sizeof rom[idx], "%s/%s.rom", dir, names[idx]);
    memset(&cfg, 0, sizeof cfg);
    cfg.os7_rom_path = rom[0];
    cfg.eos_rom_path = rom[1];
    cfg.wp_rom_path = rom[2];
    cfg.start_machine = ADAMCORE_MACHINE_ADAM;
    cfg.boip_listen_port = getenv("ADAMRIG_BOIP") ? atoi(getenv("ADAMRIG_BOIP")) : 9990;
    cfg.joystick_mode = 1;
    cfg.audio_rate = 44100;
    if (!(core = adamcore_create(&cfg))) { fprintf(stderr, "adamrig: no machine (the ROMs?)\n"); return 1; }
    while (!adamcore_boip_connected(core) && ++tries < 1200)
        frame();
    if (!adamcore_boip_connected(core)) { fprintf(stderr, "adamrig: no FujiNet-PC came\n"); return 1; }
    adamcore_set_exec_hook(core, exec_hook, NULL);
    adamcore_set_bus_hook(core, bus_hook, NULL);
    if (!(script = fopen(argv[2], "r"))) { perror(argv[2]); return 1; }
    while (fgets(line, sizeof line, script)) {
        ++line_num;
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0] || line[0] == '#')
            continue;
        rest = strchr(line, ' ');
        if (rest)
            *rest++ = 0;
        else
            rest = line + strlen(line);
        if (!strcmp(line, "wait")) {
            for (idx = atoi(rest); idx > 0; --idx)
                frame();
        } else if (!strcmp(line, "until")) {
            char name[256];
            unsigned val;
            int most = 3600;

            sscanf(rest, "%255s %i %d", name, (int *) &val, &most);
            while (adamcore_peek(core, addr_of(name)) != (uint8_t) val)
                if (!most--)
                    stop("until ran out");
                else
                    frame();
        } else if (!strcmp(line, "type")) {
            for (; *rest; ++rest)
                tap((uint8_t) *rest, 1);
        } else if (!strcmp(line, "raw")) {
            for (; *rest; ++rest)
                if (*rest == '\\' && rest[1] == 'r') {
                    tap(0x0D, 0);
                    ++rest;
                } else
                    tap((uint8_t) *rest, 0);
        } else if (!strcmp(line, "press") || !strcmp(line, "hit")) {
            for (word = strtok(rest, " "); word; word = strtok(NULL, " "))
                tap(key_code(word), line[0] == 'p');
        } else if (!strcmp(line, "settle")) {
            settle();
        } else if (!strcmp(line, "need")) {
            if (!on_screen(rest))
                stop(rest);
        } else if (!strcmp(line, "seek")) {
            char text[256];
            int most = 600;

            sscanf(rest, "%255s %d", text, &most);
            for (word = text; *word; ++word)
                if (*word == '_')
                    *word = ' ';
            while (!on_screen(text))
                if (!most--)
                    stop(text);
                else
                    frame();
        } else if (!strcmp(line, "peek")) {
            char name[256];
            int many = 1;
            uint16_t addr;

            sscanf(rest, "%255s %d", name, &many);
            addr = addr_of(name);
            printf("PEEK %s", name);
            for (idx = 0; idx < many; ++idx)
                printf(" %02X", adamcore_peek(core, (uint16_t) (addr + idx)));
            printf("\n");
        } else if (!strcmp(line, "vram")) {
            char path[1024];
            uint8_t vreg[8], stat;
            uint16_t vadr;
            FILE *file;

            snprintf(path, sizeof path, "%s/%s", outdir, rest);
            file = fopen(path, "wb");
            fwrite(adamcore_vdp_vram(core), 1, 16384, file);
            adamcore_vdp_state(core, vreg, &stat, &vadr);
            fwrite(vreg, 1, 8, file);
            fclose(file);
        } else if (!strcmp(line, "shot")) {
            shot(rest);
        } else if (!strcmp(line, "trap")) {
            unsigned low, high;

            sscanf(rest, "%x %x", &low, &high);
            trap_low = (uint16_t) low;
            trap_high = (uint16_t) high;
        } else if (!strcmp(line, "watch")) {
            watch_at = addr_of(rest);
            watch_was = adamcore_peek(core, watch_at);
            if (!trap_high)
                trap_high = trap_low = 1;
        } else if (!strcmp(line, "guard")) {
            faults = checked = 0;
        } else if (!strcmp(line, "regs")) {
            adamcore_z80_regs regs;

            adamcore_get_regs(core, &regs);
            printf("PC %04X SP %04X IX %04X IY %04X\n", regs.pc, regs.sp, regs.ix, regs.iy);
        } else {
            fprintf(stderr, "adamrig: what is \"%s\"?\n", line);
            return 1;
        }
    }
    printf("GUARD %llu violations of %llu\n", (unsigned long long) faults, (unsigned long long) checked);
    printf("DONE\n");
    return faults ? 3 : 0;
}
