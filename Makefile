PRODUCT = ft
PLATFORMS += atari
PLATFORMS += msdos
PLATFORMS += apple2
PLATFORMS += h89-cpm
PLATFORMS += h89-hdos
PLATFORMS += adam
PLATFORMS += adam_cpm

# You can run 'make <platform>' to build for a specific platform,
# or 'make <platform>/<target>' for a platform-specific target.

# SRC_DIRS may use the literal %PLATFORM% token.
# It expands to the chosen PLATFORM plus any of its combos.
SRC_DIRS = src src/%PLATFORM%
INCLUDE_DIRS = src src/%PLATFORM%

# 5.0.0 is the first fujinet-lib with the network_fs_* calls; 5.1.1 is the
# first with every platform this program is built for.
FUJINET_LIB = 5.1.1

# Platforms with room for it all take src/ext as it is; the Atari keeps
# those modules in overlays and includes them from its own files.
PLATFORM_COMBOS = \
  msdos+=ext \
  h89-cpm+=h89,h89ovl,cpm \
  h89-hdos+=h89,h89ovl,hdos \
  adam+=adamhw,eos,ext \
  adam_cpm+=adamhw,cpm,ext

# MS-DOS: Open Watcom, small model, for size; a map for the rig.
CFLAGS_EXTRA_MSDOS = -ms -os -s -zq -w3
LDFLAGS_EXTRA_MSDOS = OPTION map=$(CURDIR)/build/ft-msdos.map OPTION stack=4096

# Atari: the program's own memory map (src/atari/ft.cfg).
CFLAGS_EXTRA_ATARI = -Os -Cl
LDFLAGS_EXTRA_ATARI = -C src/atari/ft.cfg -m $(CURDIR)/build/ft-atari.map \
                      -Ln $(CURDIR)/build/ft-atari.lbl
EXECUTABLE_EXTRA_DEPS_ATARI = src/atari/ft.cfg

# Atari: what a copy never waits on is in overlays (src/atari/ovl.c). The
# linker writes them as ft.com.1 to ft.com.8; tools/mkovl.py packs them
# into FT.OVL, which goes on the disk beside FT.COM.
ATARI_OVL = r2r/atari/FT.OVL
DISK_EXTRA_FILES_ATARI = $(ATARI_OVL)
EXEC_NAME_ATARI = FT.COM

# Apple II: one ProDOS system file, FT.SYSTEM, with its overlays inside it
# (src/apple2/ft.cfg, ovl.c). tools/mka2.py writes the overlays' sums into
# the linked file and makes the plain file beside it.
CFLAGS_EXTRA_APPLE2 = -Os -Cl
LDFLAGS_EXTRA_APPLE2 = -C src/apple2/ft.cfg -m $(CURDIR)/build/ft-apple2.map \
                       -Ln $(CURDIR)/build/ft-apple2.lbl
EXECUTABLE_EXTRA_DEPS_APPLE2 = src/apple2/ft.cfg

# Heathkit H89: z88dk with zsdcc (sccz80's code is a fifth bigger, and too
# big), no C library files or command line (the console is the H19, raw).
# fujinet-lib is built here with the same compiler: `make h89-fnlib` first
# (tools/z80/fnlib_h89.sh, from a fujinet-lib checkout). -SO2: z88dk's -SO3
# peephole rules miscompile. A map for the rig.
FNLIB_H89 ?= $(HOME)/Workspace/fujinet-lib
ifneq ($(filter h89-cpm h89-hdos,$(PLATFORM)),)
  FUJINET_LIB = $(CURDIR)/_cache/fnlib-h89
endif
H89_LINK = -compiler=sdcc -m -pragma-define:CLIB_OPEN_MAX=0 \
           -pragma-define:CRT_ENABLE_STDIO=0 -pragma-define:CRT_ENABLE_COMMANDLINE=0
CFLAGS_EXTRA_H89_CPM = -compiler=sdcc -SO2

# CP/M: a program has from 100H to the BDOS, wherever that is: E006H in a
# 64K system, 400H less for each K under that, 1100H less with FNDISK
# below the CCP. So the same overlays as HDOS's are in FT.OVL, their window from
# 100H (src/h89-cpm/ovl.c), then the program; the store's pages and a
# drive's names get the rest, MEM_MIN bytes of it at the least (mem.c), and
# the stack MEM_STACK (the rig measures it: 282 bytes were used). guard.asm turns the program away where that does not
# fit. tools/h89/mkcpm.py makes FT.COM and FT.OVL, and checks that a CP/M of
# CPM_LEAST K is enough.
CPM_WIN = 0x0100
CPM_OVL = 0x0980
CPM_LEAST = 52
CPM_DEFS = -DOVL_WIN=$(CPM_WIN) -DOVL_SIZE=$(CPM_OVL) -DMEM_MIN=3680 -DMEM_STACK=480
CFLAGS_EXTRA_H89_CPM += $(CPM_DEFS)
ASFLAGS_EXTRA_H89_CPM = $(CPM_DEFS)
LDFLAGS_EXTRA_H89_CPM = $(H89_LINK) -pragma-define:CPM_BASE_ADDRESS=0 \
    -pragma-define:CRT_ORG_CODE=$(shell printf '0x%X' $$(($(CPM_WIN) + $(CPM_OVL)))) \
    -pragma-define:MMAP=-1 -Ca-Isrc/h89-cpm -pragma-define:OVL_WIN=$(CPM_WIN)

# HDOS: a program has from 2280H to under HDOS, D090H with the FujiNet's
# driver FN: loaded, so the parts a copy never waits on are overlays
# (src/hdos/ovl.c): the overlays' window from 2280H, then the program, and
# the stack from the top down (HDOS's own place for it, under 2280H, is
# 510 bytes: too few for this). tools/h89/mkhdos.py packs the overlays
# after the program in FT.ABS and checks that all of it fits with
# HDOS_STACK bytes left for the stack.
HDOS_WIN = 0x2280
HDOS_OVL = 0x0A00
HDOS_TOP = 0xD090
HDOS_STACK = 900
HDOS_ORG = $(shell printf '0x%X' $$(($(HDOS_WIN) + $(HDOS_OVL))))
CFLAGS_EXTRA_H89_HDOS = -compiler=sdcc -SO2 -DOVL_WIN=$(HDOS_WIN) -DHDOS_TOP=$(HDOS_TOP)
ASFLAGS_EXTRA_H89_HDOS = -DOVL_WIN=$(HDOS_WIN)
LDFLAGS_EXTRA_H89_HDOS = $(H89_LINK) -pragma-define:CLIB_EXIT_STACK_SIZE=0 \
    -pragma-define:CRT_ORG_CODE=$(HDOS_ORG) -pragma-define:REGISTER_SP=$(HDOS_TOP) \
    -pragma-define:MMAP=-1 -Ca-Isrc/hdos -pragma-define:OVL_WIN=$(HDOS_WIN)

# Coleco Adam: zsdcc again, with a fujinet-lib built here (`make
# adam-fnlib`). adam is EOS, a program that boots; adam_cpm is FT.COM.
FNLIB_ADAM ?= $(FNLIB_H89)
ifneq ($(filter adam adam_cpm,$(PLATFORM)),)
  FUJINET_LIB = $(CURDIR)/_cache/fnlib-adam
endif
# (link again when the library was built again)
EXECUTABLE_EXTRA_DEPS_ADAM = _cache/fnlib-adam/VERSION
EXECUTABLE_EXTRA_DEPS_ADAM_CPM = _cache/fnlib-adam/VERSION
CFLAGS_EXTRA_ADAM = -compiler=sdcc -SO2 -D__ADAM__
CFLAGS_EXTRA_ADAM_CPM = $(CFLAGS_EXTRA_ADAM)
LDFLAGS_EXTRA_ADAM = $(H89_LINK)
LDFLAGS_EXTRA_ADAM_CPM = $(H89_LINK)

include mekkogx/toplevel-rules.mk

apple2/executable-post::
	python3 tools/mka2.py r2r/apple2/ft.a2s 'r2r/apple2/FT.SYSTEM#FF2000'

# MekkoGX's disk has cc65's loader as FT.SYSTEM and the program as FT; the
# program is a system file itself, so it takes the loader's place and name.
apple2/disk-post::
	ac -d r2r/apple2/ft.po FT.SYSTEM
	ac -d r2r/apple2/ft.po FT
	ac -as r2r/apple2/ft.po FT.SYSTEM < r2r/apple2/ft.a2s

$(ATARI_OVL): r2r/atari/ft.com tools/mkovl.py
	python3 tools/mkovl.py r2r/atari/ft.com 8 $@

# Help text, wrapped to each platform's screen (checked in: no Python at
# build time inside the toolchain container).
.PHONY: help-text
help-text:
	python3 tools/mkhelp.py --ovl 3,4,8 40 src/atari/helptext.c TAB=TAB ENTER=RETURN \
	  BKSP=DELETE HELP=HELP CLEAR=SHIFT-CLEAR BACK=OPTION END=START TAB=SELECT \
	  PLAT=atari
	python3 tools/mkhelp.py 80 src/msdos/helptext.inc TAB=Tab ENTER=Enter \
	  BKSP=Backspace HELP=F1 CLEAR=Ctrl-Y BACK=F9 END=F10 PLAT=msdos
	python3 tools/mkhelp.py 80 src/nio/helptext.inc TAB=Tab ENTER=Enter \
	  BKSP=Backspace HELP=F1 CLEAR=Ctrl-Y BACK=F9 END=F10 PLAT=msdos,nio
	python3 tools/mkhelp.py --para --bpe 80 src/h89ovl/helptext.inc TAB=TAB ENTER=RETURN \
	  BKSP="BACK SPACE" HELP=f1 CLEAR=ERASE BACK=BLUE END=GRAY PLAT=h89
	python3 tools/mkhelp.py --ovl 3 --para --bpe 80 src/apple2/helptext.c TAB=Tab \
	  ENTER=Return BKSP=Left-arrow HELP=Ctrl-W CLEAR=Ctrl-X BACK=Ctrl-] END=Ctrl-^ \
	  PLAT=apple2

	python3 tools/mkhelp.py --para --bpe 40 src/eos/helptext.inc TAB=TAB ENTER=RETURN \
	  BKSP=BACKSPACE HELP="SmartKey VI" CLEAR=CLEAR BACK="SmartKey V" END="SmartKey I" \
	  PLAT=adam,eos
	python3 tools/mkhelp.py --para --bpe 40 src/adam_cpm/helptext.inc TAB=TAB ENTER=RETURN \
	  BKSP=BACKSPACE HELP="SmartKey VI" CLEAR=CLEAR BACK="SmartKey V" END="SmartKey I" \
	  PLAT=adam,cpm
	python3 tools/mkhelp.py --para --bpe 24 src/osic1p/helptext.inc TAB="LINE FEED" \
	  ENTER=RETURN BKSP="RUB OUT" HELP=? CLEAR=CTRL-U BACK=CTRL-B END=CTRL-Q PLAT=osi

h89-hdos/executable-post::
	python3 tools/h89/mkhdos.py r2r/h89-hdos/ft $(HDOS_WIN) $(HDOS_OVL) \
	  $$(($(HDOS_TOP) - $(HDOS_STACK)))

h89-cpm/executable-post::
	python3 tools/h89/mkcpm.py r2r/h89-cpm/ft $(CPM_OVL) $(CPM_LEAST) r2r/h89-cpm/FT.OVL
adam_cpm/executable-post::
	python3 tools/z80/trimcom.py r2r/adam_cpm/ft.com r2r/adam_cpm/ft.map

# EOS media that boot FT and have room for files: a tape image and a disk
# image, each with an EOS directory (z88dk's own has none)
adam/r2r-post::
	python3 tools/adam/mkeos.py make r2r/adam/ft-eos.ddp --boot r2r/adam/ft.ddp
	python3 tools/adam/mkeos.py make r2r/adam/ft-eos.dsk --boot r2r/adam/ft.ddp

# (the CP/M disk everybody's build starts from has a hole in it)
adam_cpm/disk-post::
	python3 tools/adam/fixcpm.py r2r/adam_cpm/ft.dsk

# fujinet-lib for the H89, built with zsdcc (run on the host: it exports
# the tag from a fujinet-lib checkout, then compiles in defoogi)
.PHONY: h89-fnlib
h89-fnlib:
	tools/z80/fnlib_h89.sh $(FNLIB_H89) v$(FUJINET_LIB_H89) _cache/fnlib-h89
FUJINET_LIB_H89 = 5.1.1

.PHONY: adam-fnlib
adam-fnlib:
	tools/z80/fnlib_adam.sh $(FNLIB_ADAM) v$(FUJINET_LIB_H89) _cache/fnlib-adam

# MS-DOS with fujinet-nio: r2r/nio/msdos/ft.exe, configured by nio.mk.
# `make nio-fnlib` first, on the host, from a fujinet-nio-lib checkout.
FNLIB_NIO ?= $(or $(FUJINET_NIO_LIB),$(HOME)/Workspace/fujinet-nio-lib)
.PHONY: nio-fnlib msdos-nio
nio-fnlib:
	tools/msdos/fnlib_nio.sh $(FNLIB_NIO) _cache/fnlib-nio
msdos-nio:
	$(MAKE) -f mekkogx/platforms/msdos.mk MEKKO_CONFIG=nio.mk r2r

# OSI Challenger 1P: a cc65 build of its own (tools/osi/build.mk), for its
# overlays and its two screens; fujinet-lib with an osic1p target built.
FNLIB_OSI ?= $(HOME)/Workspace/fnlib-osic1p
.PHONY: osic1p
osic1p:
	$(MAKE) -f tools/osi/build.mk FNLIB_OSI=$(FNLIB_OSI)
