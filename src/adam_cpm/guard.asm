;
; Before the program clears its variables: is there memory for them? They
; end well past the end of FT.COM, so the CCP cannot tell, and clearing
; them on a CP/M that is too small would wipe the BDOS and the BIOS. The
; word at 0006H is where a program's memory ends. tools/z80/trimcom.py
; makes the program start here, and go on to the start it had.
;
        SECTION code_user
        PUBLIC  _cpm_guard
        PUBLIC  _cpm_guard_go
        EXTERN  __BSS_END_tail

        defc    STACK = 480

_cpm_guard:
        ld      hl, (6)
        ld      de, __BSS_END_tail + STACK
        or      a
        sbc     hl, de
        jr      c, small
_cpm_guard_go:
        jp      0
small:
        ld      de, sorry
        ld      c, 9
        call    5
        jp      0

        SECTION rodata_user
sorry:  defm    "FT needs more memory than", 13, 10, "this CP/M has.", 13, 10, "$"
