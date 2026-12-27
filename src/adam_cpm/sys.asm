;
; Leaving for CP/M. Its screen and letters were in the video RAM this
; program drew over, so it is not a warm start but the BIOS's cold one (the
; entry before the warm start's in its jump table) that is taken: that
; sets the screen up again, says hello and gives the prompt.
;
        SECTION code_user
        PUBLIC  _sys_init
        PUBLIC  _sys_exit

_sys_init:
        ret

_sys_exit:
        ld      hl, (1)
        dec     hl
        dec     hl
        dec     hl
        jp      (hl)
