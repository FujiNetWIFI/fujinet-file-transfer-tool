# tools/atarisim: asim, a scripted Atari for the rig (tools/atari/rig.sh),
# built against a cycle-exact libatari800 with NetSIO. A800 is that tree:
# atari800 configured with --target=libatari800 and built with
# -DNEW_CYCLE_EXACT (the libatari800 target leaves it out, and without it a
# late display list interrupt never shows). `make lib` makes it in _cache
# from A800SRC, a plain libatari800 tree, which it leaves alone.
ROOT    := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../..)
A800    ?= $(ROOT)/_cache/atari800-ce
A800SRC ?= $(HOME)/Workspace/atari800-lib
CEFLAGS  = -O2 -g -DNEW_CYCLE_EXACT -DNETSIO -Wno-error
WRAP = -Wl,--wrap=POKEY_PutByte,--wrap=GTIA_PutByte,--wrap=ANTIC_PutByte

asim: asim.c $(A800)/src/libatari800.a
	gcc -O1 -DNEW_CYCLE_EXACT -I$(A800)/src -I$(A800)/src/libatari800 -o $@ $< $(WRAP) \
	  $(A800)/src/libatari800.a -lm -lpthread -lmp3lame -lz -lpng

lib $(A800)/src/libatari800.a:
	rm -rf $(A800) && mkdir -p $(dir $(A800)) && cp -a $(A800SRC) $(A800)
	cd $(A800) && autoreconf -fi && ./configure --target=libatari800 CFLAGS="$(CEFLAGS)"
	$(MAKE) -C $(A800) clean
	$(MAKE) -C $(A800) CFLAGS="$(CEFLAGS)"

# Atari's own OS ROMs, from MAME's sets: the 800's OS B as one 10K file and
# the 800XL's. Never committed.
MAMEROMS ?= $(HOME)/Workspace/mame/roms
ROMS     ?= $(ROOT)/_cache/roms
roms:
	mkdir -p $(ROMS)/x
	cd $(ROMS)/x && unzip -o -q $(MAMEROMS)/a800.zip co12399b.rom co12499b.rom co14599b.rom \
	  && unzip -o -q $(MAMEROMS)/a800xl.zip co61598b.rom
	cd $(ROMS) && cat x/co12399b.rom x/co12499b.rom x/co14599b.rom > osb.rom \
	  && cp x/co61598b.rom xl.rom && rm -rf x

.PHONY: lib roms
