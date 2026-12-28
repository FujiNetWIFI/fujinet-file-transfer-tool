# FT.EXE for MS-DOS on fujinet-nio: the same program with src/nio in place of
# the N: device's modules, and fujinet-nio-lib for fujinet-lib. It has a
# config of its own (`make msdos-nio` uses it) because it is a second build
# for one platform: r2r/nio/msdos/ft.exe.
PRODUCT = ft
PLATFORMS = msdos

SRC_DIRS = src src/msdos src/ext src/nio
INCLUDE_DIRS = src src/msdos src/nio $(FNLIB)/include

# made by `make nio-fnlib`
FNLIB = _cache/fnlib-nio

CFLAGS_EXTRA_MSDOS = -ms -os -s -zq -w3 -DNET_NIO
LDFLAGS_EXTRA_MSDOS = OPTION map=$(CURDIR)/build/ft-msdos-nio.map OPTION stack=4096 \
                      LIBRARY $(FNLIB)/fujinet-nio-msdos-f5.lib
EXECUTABLE_EXTRA_DEPS_MSDOS = $(FNLIB)/fujinet-nio-msdos-f5.lib

include mekkogx/toplevel-rules.mk

R2R_DIR = r2r/nio
BUILD_DIR = build/nio
CACHE_DIR = _cache/nio
