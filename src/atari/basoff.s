; First load chunk: turn the XL/XE's built-in BASIC off, so the 8K under
; it is the program's. An older DOS runs the first chunk it loads from its
; first byte, hence the RTS; INITAD points past it.
;
; BASIC stays off when the program ends: reboot to get it back.

        .include "atari.inc"

        .import __BASOFF_LOAD__, __BASOFF_SIZE__

.segment "BASOFFHDR"
        .word   __BASOFF_LOAD__
        .word   __BASOFF_LOAD__ + __BASOFF_SIZE__ - 1

.segment "BASOFF"
        rts
start:  lda     RAMTOP
        cmp     #$C0
        bcs     done            ; nothing sits at $A000
        lda     PORTB           ; the XL/XE's BASIC is in while bit 1 is low (on
        and     #$02            ; a 400/800 that is a joystick's line, high at rest;
        bne     done            ; held low, the test below finds no RAM there)
        lda     PORTB
        ora     #$02
        sta     PORTB
        lda     $A000           ; RAM there now? A cartridge would still be ROM.
        tax
        eor     #$FF
        sta     $A000
        cmp     $A000
        php
        stx     $A000
        plp
        bne     done
        lda     #1
        sta     BASICF
        lda     #$C0
        sta     RAMTOP
        ldx     #0              ; reopen E: so the screen moves to the new top
        lda     #CLOSE
        sta     ICCOM
        jsr     CIOV
        ldx     #0
        lda     #OPEN
        sta     ICCOM
        lda     #<ename
        sta     ICBAL
        lda     #>ename
        sta     ICBAH
        lda     #12
        sta     ICAX1
        stx     ICAX2
        jsr     CIOV
done:   rts
ename:  .byte   "E:", $9B

.segment "BASOFFTRL"
        .word   INITAD
        .word   INITAD + 1
        .word   start
