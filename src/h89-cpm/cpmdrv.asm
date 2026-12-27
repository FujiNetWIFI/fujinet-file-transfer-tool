;
; uint8_t cpm_drive_ok(uint8_t drive) __z88dk_fastcall
;
; Is drive (0 = A:) one this CP/M has? The BIOS's SELDSK, the entry 18h
; past WBOOT, gives HL = 0 for a drive it has not; E bit 0 set says "seen
; before", so it does not go and look at the disk. The BDOS's own select
; would end the program on a drive that is not there. The drive CP/M is on
; is selected again after.
;
        SECTION code_user
        PUBLIC  _cpm_drive_ok

_cpm_drive_ok:
        push    ix
        push    iy
        ld      a, l
        ld      (want), a
        ld      c, 25           ; BDOS: the current drive
        call    5
        ld      (was), a
        ld      a, (want)
        call    seldsk
        ld      a, h
        or      l
        ld      (got), a
        ld      a, (was)
        call    seldsk
        ld      hl, 0
        ld      a, (got)
        or      a
        jr      z, done
        inc     l
done:   pop     iy
        pop     ix
        ret

seldsk: ld      c, a
        ld      hl, (1)
        ld      de, 0x18
        add     hl, de
        ld      e, 1
        jp      (hl)

        SECTION bss_user
want:   defs    1
was:    defs    1
got:    defs    1
