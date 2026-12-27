;
; The console, raw, under HDOS, and the way into HDOS's system calls.
; A call is RST 38H and then the function's number. The console driver is
; put in raw character mode by con_init (.CONSL), and put back by
; con_exit; .SCOUT and .SCIN then pass bytes as they are.
;
; After con.c of fujinet-config's H89 port (Thomas Cherryhomes).
;
        SECTION code_user
        PUBLIC  _con_out
        PUBLIC  _con_in
        PUBLIC  _con_init
        PUBLIC  _con_exit
        PUBLIC  _hd_call
        PUBLIC  _hd_a
        PUBLIC  _hd_bc
        PUBLIC  _hd_de
        PUBLIC  _hd_hl

        defc    S_CSLMD = 0x20D6        ; the console's five mode bytes
        defc    SCIN = 1
        defc    SCOUT = 2
        defc    CONSL = 6

; void con_out(uint8_t chr) __z88dk_fastcall
_con_out:
        ld      a, l
        rst     0x38
        defb    SCOUT
        ret

; int con_in(void): a byte, or -1 when no key is waiting
_con_in:
        rst     0x38
        defb    SCIN            ; carry when nothing waits
        ld      hl, -1
        ret     c
        ld      l, a
        ld      h, 0
        ret

; A = which console byte, B = the bits to set, C = those to change
consl:  rst     0x38
        defb    CONSL
        ret

; raw, a character at a time, no echo, no wrap and no width (HDOS would
; count escape sequences as columns), no change of case
_con_init:
        ld      hl, S_CSLMD
        ld      de, saved
        ld      bc, 5
        ldir
        xor     a               ; S.CSLMD: echo off, raw, no wrap, characters
        ld      bc, 0x8587
        call    consl
        ld      a, 1            ; S.CONTY: no capitals either way, no rubout for backspace
        ld      bc, 0x0032
        call    consl
        ld      a, 3            ; S.CONWI: as wide as can be
        ld      bc, 0xFFFF
        call    consl
        ld      a, 4            ; S.CONFL: neither ^O nor ^S in force
        ld      bc, 0x0081
        jr      consl

_con_exit:
        xor     a
        ld      hl, saved
        call    back
        call    back
        inc     hl              ; (the cursor's column: the terminal's reset homed it)
        inc     a
        call    back
        ld      a, 2
        ld      bc, 0x00FF
        jr      consl
back:   ld      b, (hl)         ; console byte A as it was; on to the next
        inc     hl
        ld      c, 0xFF
        push    af
        push    hl
        call    consl
        pop     hl
        pop     af
        inc     a
        ret

;
; uint8_t hd_call(uint8_t func) __z88dk_fastcall
; A system call with A, BC, DE and HL from hd_a, hd_bc, hd_de and hd_hl;
; they hold what came back. Gives 0, or HDOS's error number.
;
_hd_call:
        ld      a, l
        ld      (func), a
        push    ix
        push    iy
        ld      bc, (_hd_bc)
        ld      de, (_hd_de)
        ld      hl, (_hd_hl)
        ld      a, (_hd_a)
        rst     0x38
func:   defb    0
        ld      (_hd_bc), bc
        ld      (_hd_de), de
        ld      (_hd_hl), hl
        pop     iy
        pop     ix
        ld      l, a
        ld      h, 0
        ret     c
        ld      (_hd_a), a
        ld      l, h
        ret

        SECTION bss_user
saved:  defs    5
_hd_a:  defs    1
_hd_bc: defs    2
_hd_de: defs    2
_hd_hl: defs    2
