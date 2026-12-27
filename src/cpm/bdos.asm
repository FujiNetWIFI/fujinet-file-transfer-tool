;
; int cpm_bdos(int func, int arg): the BDOS, its HL back. The BIOS under it
; may use any register, and the Adam's does use IX and IY, which are the
; compiler's.
;
        SECTION code_user
        PUBLIC  _cpm_bdos

_cpm_bdos:
        ld      hl, 2
        add     hl, sp
        ld      c, (hl)
        inc     hl
        inc     hl
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        push    ix
        push    iy
        call    5
        pop     iy
        pop     ix
        ret
