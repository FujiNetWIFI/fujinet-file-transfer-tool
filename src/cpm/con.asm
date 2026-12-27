;
; The console, raw, under CP/M: bytes to the terminal and keys from it by
; the BIOS's CONOUT, CONST and CONIN, straight from its jump table (the
; BDOS's console calls expand tabs, watch for ^S and hold characters
; back). (0001) is the table's WBOOT entry; CONST is 3 on from there,
; CONIN 6, CONOUT 9. The BIOS may use any register.
;
; After con.c of fujinet-config's H89 port (Thomas Cherryhomes).
;
        SECTION code_user
        PUBLIC  _con_out
        PUBLIC  _con_in
        PUBLIC  _con_init
        PUBLIC  _con_exit

; void con_out(uint8_t chr) __z88dk_fastcall
_con_out:
        push    ix
        push    iy
        ld      c, l
        ld      de, 9
        call    bios
        pop     iy
        pop     ix
        ret

; int con_in(void): a byte, or -1 when no key is waiting
_con_in:
        push    ix
        push    iy
        ld      de, 3
        call    bios            ; CONST: A = FFh when one is
        or      a
        ld      hl, -1
        jr      z, none
        ld      de, 6
        call    bios            ; CONIN
        ld      l, a
        ld      h, 0
none:   pop     iy
        pop     ix
        ret

bios:   ld      hl, (1)
        add     hl, de
        jp      (hl)

_con_init:
_con_exit:
        ret
