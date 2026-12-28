#!/usr/bin/env python3
"""Turn help/ft.help into C: one string a topic, wrapped to a screen width.

usage: mkhelp.py [--ovl A,B] [--para] [--bpe] WIDTH OUT.c [NAME=text ...]

WIDTH is the screen's columns; text is wrapped two short of it. NAME=text
gives a key's name on the platform, used for {NAME} in the source.

--ovl A,B,... is for cc65 builds that keep the text in overlays of 2040
bytes: topics fill segment OVERLAYA, then OVERLAYB and so on; hlp_ovl[]
says which overlay each topic is in, and the function is named
hlp_text_raw for the platform's loader to wrap.

--para leaves each paragraph one line, for a program that wraps the text
as it shows it (HLP_WRAP: a screen 40 or 80 columns wide); an item starts
with one space. WIDTH is then not used.

--bpe packs the text (HLP_BPE): the pairs of bytes seen most often become
one byte each, 80h up, again and again; hlp_pairs[] holds what each such
byte stands for.

PLAT=name picks the platform: a source line starting "%name " is kept for
that platform alone (without the mark), and dropped for the others; "%!name "
is for all but that one.
"""
import sys
import textwrap

TOPICS = ["main", "copy", "path", "marks", "tags", "term", "name"]
KEYS = {"TAB": "Tab", "ENTER": "Return", "BKSP": "Backspace", "HELP": "Help",
        "CLEAR": "Clear", "BACK": "Back", "END": "End"}


def wrap(lines, width):
    out, para = [], []

    def flush():
        if not para:
            return
        text = " ".join(part.strip() for part in para)
        if text.startswith("* "):
            out.extend(textwrap.wrap(text[2:], width, initial_indent=" ",
                                     subsequent_indent="   "))
        else:
            out.extend(textwrap.wrap(text, width))
        para.clear()

    for line in lines:
        if not line.strip():
            flush()
            out.append("")
        elif line.startswith("* "):
            flush()
            para.append(line)
        else:
            para.append(line)
    flush()
    while out and not out[-1]:
        out.pop()
    return out


DEPTH = 12      # pairs inside pairs: the program's stack holds 16


def pack(texts):
    """Byte pair encoding of all the texts together: (packed texts, pairs)."""
    data = [list(text.encode("ascii")) for text in texts]
    pairs, deep = [], {}
    for code in range(0x80, 0x100):
        count = {}
        for text in data:
            for pair in zip(text, text[1:]):
                count[pair] = count.get(pair, 0) + 1
        best = None
        for pair, times in sorted(count.items(), key=lambda item: (-item[1], item[0])):
            if times < 4:
                break
            if 1 + max(deep.get(pair[0], 0), deep.get(pair[1], 0)) <= DEPTH:
                best = pair
                break
        if not best:
            break
        deep[code] = 1 + max(deep.get(best[0], 0), deep.get(best[1], 0))
        pairs.append(best)
        for text in data:
            pos = 0
            while pos < len(text) - 1:
                if (text[pos], text[pos + 1]) == best:
                    text[pos:pos + 2] = [code]
                pos += 1
    return data, pairs


def main():
    ovl = None
    para = bpe = False
    while sys.argv[1].startswith("--"):
        if sys.argv[1] == "--ovl":
            ovl = sys.argv[2].split(",")
            del sys.argv[1:3]
        elif sys.argv[1] == "--para":
            para = True
            del sys.argv[1]
        elif sys.argv[1] == "--bpe":
            bpe = True
            del sys.argv[1]
        else:
            sys.exit("unknown option " + sys.argv[1])
    width = 100000 if para else int(sys.argv[1]) - 2
    keys = dict(KEYS)
    for arg in sys.argv[3:]:
        name, text = arg.split("=", 1)
        keys[name] = text
    topics, name = {}, None
    for line in open("help/ft.help", encoding="ascii"):
        line = line.rstrip("\n")
        if line.startswith("#"):
            continue
        if line.startswith("%"):
            mark, line = (line.split(" ", 1) + [""])[:2]
            plats = keys.get("PLAT", "").split(",")
            if (mark[2:] in plats) if mark[1:2] == "!" else (mark[1:] not in plats):
                continue
        if line.startswith("@"):
            name = line[1:].strip()
            topics[name] = []
        elif name:
            for key, text in keys.items():
                line = line.replace("{" + key + "}", text)
            topics[name].append(line)
    texts = [wrap(topics[topic], width) for topic in TOPICS]
    for lines in texts:
        for line in lines:
            assert len(line) <= width, line
    packed, pairs = None, []
    if bpe:
        packed, pairs = pack(["".join(line + "\n" for line in lines) for lines in texts])
        sizes = [len(text) + 1 for text in packed]
        plain = sum(sum(len(line) + 1 for line in lines) + 1 for lines in texts)
        print("help: %d bytes packed into %d and a table of %d"
              % (plain, sum(sizes), 2 * len(pairs)), file=sys.stderr)
    else:
        sizes = [sum(len(line) + 1 for line in lines) + 1 for lines in texts]
    where = []
    if ovl:
        room, slot = 0, -1
        for size in sizes:
            if size > room:
                slot += 1
                room = 2040
                if slot == len(ovl):
                    sys.exit("the help text needs more overlays than --ovl names")
            room -= size
            where.append(ovl[slot])
    with open(sys.argv[2], "w", encoding="ascii") as out:
        out.write("/* Made by tools/mkhelp.py from help/ft.help: do not edit. */\n")
        out.write('#include "ui.h"\n\n')
        for num, lines in enumerate(texts):
            if ovl and (num == 0 or where[num] != where[num - 1]):
                out.write('#pragma rodata-name ("OVERLAY%s")\n\n' % where[num])
            if bpe:
                out.write("static const uint8_t topic%d[] = {" % num)
                for pos, byte in enumerate(packed[num] + [0]):
                    out.write("%s0x%02X," % ("\n    " if pos % 16 == 0 else " ", byte))
                out.write("\n};\n\n")
                continue
            out.write("static const char topic%d[] =\n" % num)
            for line in lines:
                out.write('    "%s\\n"\n' % line.replace("\\", "\\\\").replace('"', '\\"'))
            out.write("    ;\n\n")
        if ovl:
            out.write('#pragma rodata-name ("RODATA")\n\n')
            out.write("/* the overlay each topic's text is in */\n")
            out.write("const uint8_t hlp_ovl[%d] = { %s };\n\n" % (len(where), ", ".join(where)))
        if bpe:
            out.write("/* what the bytes from 80h up stand for: two bytes each */\n")
            out.write("const uint8_t hlp_pairs[%d] = {" % (2 * len(pairs)))
            for pos, pair in enumerate(pairs):
                out.write("%s0x%02X, 0x%02X," % ("\n    " if pos % 8 == 0 else " ", pair[0], pair[1]))
            out.write("\n};\n\n")
        cast = "(const char *) " if bpe else ""
        out.write("const char *%s(uint8_t topic)\n{\n    switch (topic) {\n"
                  % ("hlp_text_raw" if ovl else "hlp_text"))
        for num in range(1, len(TOPICS)):
            out.write("    case %d: return %stopic%d;\n" % (num, cast, num))
        out.write("    }\n    return %stopic0;\n}\n" % cast)


if __name__ == "__main__":
    main()
