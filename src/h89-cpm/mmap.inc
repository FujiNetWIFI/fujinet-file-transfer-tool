;
; The CP/M build's memory map (-pragma-define:MMAP=-1): z88dk's own, then
; the parts linked at the window, OVL_WIN = 100H. OVL_0 is what the CCP
; starts, guard.asm, and what runs but once, mem.c, in the window until the first overlay is
; loaded over it; the rest are the overlays (src/h89-cpm/ovl.c). z80asm
; writes each out as ft_OVL_<n>.bin; tools/h89/mkcpm.py makes FT.COM and
; FT.OVL of them.
;

    INCLUDE "crt/classic/crt_section_standard.inc"

    SECTION OVL_0
    org     OVL_WIN
    SECTION code_guard
    SECTION code_init
    SECTION OVL_1
    org     OVL_WIN
    SECTION code_ovl_1
    SECTION rodata_ovl_1
    SECTION OVL_2
    org     OVL_WIN
    SECTION code_ovl_2
    SECTION rodata_ovl_2
    SECTION OVL_3
    org     OVL_WIN
    SECTION code_ovl_3
    SECTION rodata_ovl_3
    SECTION OVL_4
    org     OVL_WIN
    SECTION code_ovl_4
    SECTION rodata_ovl_4
    SECTION OVL_5
    org     OVL_WIN
    SECTION code_ovl_5
    SECTION rodata_ovl_5
    SECTION OVL_6
    org     OVL_WIN
    SECTION code_ovl_6
    SECTION rodata_ovl_6
