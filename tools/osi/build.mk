# tools/osi/build.mk -- FT for the Challenger 1P with the FujiNet card
# (cc65 -t osic1p). From the Makefile: `make osic1p`.
#
# Two programs of one source, one for each screen (24 x 24, and the Series
# II's 48 x 12), each with seven overlays (src/osic1p/ovl.c) and its own
# disk: one has not the tracks for both. After Gmail's.
CL65 := cl65
FNLIB_OSI ?= $(HOME)/Workspace/fnlib-osic1p
OVLSIZE ?= 0x1100
.DEFAULT_GOAL := all

ifdef LAYOUT
B := build/osic1p/ft-$(LAYOUT)
CFLAGS := -t osic1p -O -Cl -Isrc -Isrc/osic1p -I$(FNLIB_OSI)/include -DOSI_LAYOUT=$(LAYOUT)
SRCS := src/dlg.c src/main.c src/net.c src/store.c src/swap.c src/text.c src/ui.c src/vfs.c \
	$(wildcard src/osic1p/*.c src/osic1p/*.s)
OBJ := $(patsubst %,$(B)/%.o,$(basename $(SRCS)))
LOW := net store swap text ui vfs dlg osic1p/ovl_cmd osic1p/ovl_bmk osic1p/ovl_trm \
	osic1p/ovl_tree osic1p/ovl osic1p/loc osic1p/loc_file osic1p/loc_list \
	osic1p/kbd osic1p/scr osic1p/sys osic1p/fujibus
$(patsubst %,$(B)/src/%.o,$(LOW)): SEG = --bss-name LOWBSS
HDRS := $(wildcard src/*.h src/*.c src/ext/* src/osic1p/*.h src/osic1p/*.inc)

$(B)/%.o: %.c $(HDRS) tools/osi/build.mk
	@mkdir -p $(dir $@)
	$(CL65) -c $(CFLAGS) $(SEG) -o $@ $<
$(B)/%.o: %.s
	@mkdir -p $(dir $@)
	$(CL65) -c -t osic1p -o $@ $<
$(B)/ft.bin: $(OBJ) src/osic1p/ft.cfg $(FNLIB_OSI)/r2r/osic1p/fujinet.osic1p.lib
	$(CL65) -t osic1p -C src/osic1p/ft.cfg -Wl -D,__OVLSIZE__=$(OVLSIZE) -m $(B)/ft.map -Ln $(B)/ft.lbl \
		-o $@ $(OBJ) $(FNLIB_OSI)/r2r/osic1p/fujinet.osic1p.lib osic1p.lib
all: $(B)/ft.bin
else
all:
	$(MAKE) -f tools/osi/build.mk LAYOUT=24
	$(MAKE) -f tools/osi/build.mk LAYOUT=48
	ca65 -o build/osic1p/boot.o tools/osi/boot.s
	ld65 -C tools/osi/boot.cfg -S 0x0E00 -o build/osic1p/boot.bin build/osic1p/boot.o
	@mkdir -p r2r/osic1p
	python3 -I tools/osi/mkdisk.py build/osic1p/boot.bin build/osic1p/ft-24/ft.bin r2r/osic1p/ft.65d
	python3 -I tools/osi/mkdisk.py build/osic1p/boot.bin build/osic1p/ft-48/ft.bin r2r/osic1p/ft-48.65d
endif
.PHONY: all
