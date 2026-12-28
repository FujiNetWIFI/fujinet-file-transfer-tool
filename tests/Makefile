# Host tests: the core under gcc with a fake FujiNet and a fake local disk.
#   make            build and run every screen shape
#   make side80     one shape
# Screens saved by a script's {SHOT:name} land in out/<shape>/.

CC = gcc
CFLAGS = -std=c99 -g -O1 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion \
         -fsanitize=address,undefined -fno-omit-frame-pointer \
         -Ifake -I. -I../src -I../src/host -Dmain=ft_main
CORE = ../src/text.c ../src/store.c ../src/swap.c ../src/vfs.c ../src/pane.c \
       ../src/net.c ../src/ui.c ../src/dlg.c ../src/ops.c ../src/ext/bmk.c \
       ../src/ext/slots.c ../src/ext/help.c ../src/ext/term.c ../src/ext/cmd.c ../src/ext/ask.c ../src/ext/errs.c \
       ../src/ext/tree.c ../src/main.c \
       ../src/host/scr.c
FAKE = fakefn.c hostloc.c run.c
SHAPES = side80 stack40 stack32 one24 one48 both80 both40

DEF_side80  = -DSCR_COLS=80 -DSCR_ROWS=25 -DLAY_KIND=LAY_SIDE
DEF_stack40 = -DSCR_COLS=40 -DSCR_ROWS=24 -DLAY_KIND=LAY_STACK -DBAR_ROWS=2
DEF_stack32 = -DSCR_COLS=32 -DSCR_ROWS=24 -DLAY_KIND=LAY_STACK -DBAR_ROWS=2
DEF_one24   = -DSCR_COLS=24 -DSCR_ROWS=24 -DLAY_KIND=LAY_STACK -DBAR_ROWS=2 -DLAY_SMALL=0
DEF_one48   = -DSCR_COLS=48 -DSCR_ROWS=12 -DLAY_KIND=LAY_STACK -DBAR_ROWS=1 -DLAY_SMALL=0
DEF_both80  = -DHOST_COLS=80
DEF_both40  = -DHOST_COLS=40
COLS_side80 = 80
COLS_stack40 = 40
COLS_stack32 = 32
COLS_one24 = 24
COLS_one48 = 48
COLS_both80 = --para --bpe 80
COLS_both40 = --para --bpe 40

# The build for fujinet-nio, when there is a fujinet-nio-lib checkout to
# test it with: its FileDevice calls run against a fake (fakenio.c).
FNLIB_NIO ?= $(or $(FUJINET_NIO_LIB),$(HOME)/Workspace/fujinet-nio-lib)
NIO_SRC = $(addprefix $(FNLIB_NIO)/src/common/fn_file_,common.c stat.c read.c write.c \
            mkdir.c delete.c rename.c list_pages.c)
NIO_CORE = $(filter-out ../src/net.c ../src/swap.c ../src/ext/slots.c,$(CORE)) ../src/net.c \
           ../src/nio/net.c ../src/nio/swap.c ../src/nio/slots.c ../src/nio/tcp.c
ifneq ($(wildcard $(FNLIB_NIO)/src/common/fn_file_rename.c),)
  NIO = nio80
else
  $(info nio80 left out: no fujinet-nio-lib with fn_file_rename in $(FNLIB_NIO))
endif

.PHONY: all clean $(SHAPES) nio80
all: $(SHAPES) $(NIO)

$(SHAPES) nio80: %: out/%/ft_test
	cd out/$* && ./ft_test $(ONLY)

out/%/ft_test: $(CORE) $(FAKE) $(wildcard ../src/*.h *.h fake/*.h) ../help/ft.help ../tools/mkhelp.py
	mkdir -p out/$*
	cd .. && python3 tools/mkhelp.py $(COLS_$*) tests/out/$*/helptext.c
	$(CC) $(CFLAGS) $(DEF_$*) -DSTO_FRAMES=4 $(CORE) $(FAKE) out/$*/helptext.c -o $@

out/nio80/ft_test: $(NIO_CORE) fakenio.c hostloc.c run.c $(NIO_SRC) $(wildcard ../src/*.h ../src/nio/*.h *.h) ../help/ft.help ../tools/mkhelp.py
	mkdir -p out/nio80
	cd .. && python3 tools/mkhelp.py 80 tests/out/nio80/helptext.c PLAT=msdos,nio
	cd out/nio80 && $(CC) -g -w -c -I$(abspath $(FNLIB_NIO))/include $(abspath $(NIO_SRC))
	$(CC) $(filter-out -Ifake,$(CFLAGS)) -I../src/nio -isystem $(FNLIB_NIO)/include -DNET_NIO \
	  $(DEF_side80) -DSTO_FRAMES=4 $(NIO_CORE) fakenio.c hostloc.c run.c \
	  $(addprefix out/nio80/,$(notdir $(NIO_SRC:.c=.o))) out/nio80/helptext.c -o $@

clean:
	rm -rf out
