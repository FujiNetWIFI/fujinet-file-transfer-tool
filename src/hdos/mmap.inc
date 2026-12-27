;
; The HDOS build's memory map (-pragma-define:MMAP=-1): z88dk's own, then
; the overlays, each linked at the window, OVL_WIN (src/hdos/ovl.c).
; z80asm writes each one out as ft_OVL_<n>.bin; tools/h89/mkhdos.py puts
; them after the program in FT.ABS.
;

    INCLUDE "crt/classic/crt_section_standard.inc"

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
