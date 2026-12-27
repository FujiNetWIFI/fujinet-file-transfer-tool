#!/usr/bin/env python3
"""mkprobe.py OSI_TREE OUT -- the C1P rig's runner, built as OUT: FujiNet Go
OSI's headless one (core/tests/osi_headless.c, from that tree's build-gnome)
with a few more steps (after Gmail's tools/osi/rig/mkprobe.py). The
program's kbd_idle is at IDLE and its kbd_taken at TAKEN, in hex:

    program IDLE TAKEN      where they are
    settle                  until the program waits for a key
    tap TEXT                TEXT's keys, each once the program waits, and
                            until it has taken it
    press NAME              the same for a key by name; ^X is CTRL-X
    ctrl X                  CTRL-X, at once
    peek ADDR N LABEL       N bytes from ADDR (hex) printed
    poke ADDR VALUE         a debugger's write
"""
import os
import subprocess
import sys

VERBS = r'''
        if (!strncmp(p, "program", 7))
            sscanf(p + 7, "%x %x", &s_idle, &s_taken);
        else if (!strncmp(p, "settle", 6))
        {
            if (settle(lineno))
                return 1;
        }
        else if (!strncmp(p, "tap", 3))
        {
            char one[2] = {0, 0};
            arg_text_ex(p + 3, text, sizeof text, 1);
            for (const char *chr = text; *chr; chr++)
            {
                one[0] = *chr;
                if (settle(lineno))
                    return 1;
                uint8_t before = look(s_taken);
                osisession_paste(s_sess, one);
                while (osisession_paste_pending(s_sess) > 0)
                    sleep_ms(5);
                if (taken(before, lineno))
                    return 1;
            }
        }
        else if (!strncmp(p, "press", 5) || !strncmp(p, "ctrl", 4))
        {
            int asked = p[0] == 'p';
            arg_text_ex(p + (asked ? 5 : 4), text, sizeof text, 1);
            int ctl = !asked || (text[0] == '^' && text[1]);
            int target = key_target(ctl && asked ? text + 1 : text);
            if (target < 0)
            {
                fprintf(s_out, "FAIL line %d: no key %s\n", lineno, text);
                return 1;
            }
            if (asked && settle(lineno))
                return 1;
            uint8_t before = look(s_taken);
            if (ctl)
            {
                osisession_press(s_sess, key_target("CTRL"), 1);
                sleep_ms(50);
            }
            osisession_press(s_sess, target, 1);
            sleep_ms(100);
            osisession_press(s_sess, target, 0);
            if (ctl)
            {
                sleep_ms(50);
                osisession_press(s_sess, key_target("CTRL"), 0);
            }
            sleep_ms(60);
            if (asked && taken(before, lineno))
                return 1;
        }
        else if (!strncmp(p, "peek", 4))
        {
            unsigned addr = 0, count = 1;
            char label[64] = "";
            sscanf(p + 4, "%x %u %63s", &addr, &count, label);
            fprintf(s_out, "PEEK %s", label);
            while (count--)
                fprintf(s_out, " %02X", look(addr++));
            fprintf(s_out, "\n");
            fflush(s_out);
        }
        else if (!strncmp(p, "poke", 4))
        {
            unsigned addr = 0, val = 0;
            sscanf(p + 4, "%x %x", &addr, &val);
            osidebug_write(osidebug_get(s_sess), OSI_SPACE_CPU, addr, (uint8_t)val);
        }
        else'''

HELPERS = r'''
static unsigned s_idle, s_taken;

static uint8_t look(unsigned addr)
{
    uint8_t val = 0;
    osidebug_read(osidebug_get(s_sess), OSI_SPACE_CPU, addr, &val, 1);
    return val;
}

static int settle(int lineno)
{
    int waited = 0;
    sleep_ms(30);
    while (look(s_idle) != 1)
    {
        sleep_ms(10);
        if ((waited += 10) > 150000)
        {
            fprintf(s_out, "FAIL line %d: the program never wanted a key\n", lineno);
            dump();
            return 1;
        }
    }
    sleep_ms(50);       /* (the picture is the frame last finished) */
    return 0;
}

static int taken(uint8_t before, int lineno)
{
    int waited = 0;
    while (look(s_taken) == before)
    {
        sleep_ms(5);
        if ((waited += 5) > 5000)
        {
            fprintf(s_out, "FAIL line %d: a key was not taken\n", lineno);
            dump();
            return 1;
        }
    }
    return 0;
}

static int run_steps(void)'''


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    tree, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    src = open(os.path.join(tree, "core", "tests", "osi_headless.c")).read()
    src = src.replace('#include "osisession.h"', '#include "osisession.h"\n#include "osidebug.h"', 1)
    if "static int run_steps(void)" not in src or '        if (!strncmp(p, "wait", 4))' not in src:
        sys.exit("mkprobe: osi_headless.c isn't the one this knows")
    src = src.replace("static int run_steps(void)", HELPERS.strip("\n"), 1)
    src = src.replace('        if (!strncmp(p, "wait", 4))', VERBS.strip("\n") + ' if (!strncmp(p, "wait", 4))', 1)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    csrc = out + ".%d.c" % os.getpid()
    open(csrc, "w").write(src)
    core = os.path.join(tree, "core")
    build = os.path.join(tree, "build-gnome", "core")
    cmd = ["cc", "-O2", "-std=gnu11", "-D_DEFAULT_SOURCE", "-D_GNU_SOURCE",
           "-I" + os.path.join(core, "src"), "-I" + os.path.join(core, "debugger"),
           "-I" + os.path.join(core, "include"), "-I" + os.path.join(core, "osi"),
           "-I" + os.path.join(core, "osi", "fuji-generated"), csrc,
           os.path.join(build, "libosi_session.a"), os.path.join(build, "libosi_core.a"),
           "-lm", "-lSDL3", "-ldl", "-lpthread", "-o", out + ".new"]
    subprocess.run(cmd, check=True)
    os.replace(out + ".new", out)       # (whole, for a run that starts meanwhile)
    os.remove(csrc)


if __name__ == "__main__":
    main()
