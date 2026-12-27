;
; The Apple II's screen and keyboard, and the way into ProDOS.
;
; The text screen is written straight into its memory: 40 columns at
; $0400, or 80 with the odd columns there and the even ones in the same
; place in auxiliary memory (80STORE on, PAGE2 picks which). Three kinds
; of machine (class): 0 a II or II+, capitals only; 1 a IIe without
; MouseText; 2 an enhanced IIe, IIc or IIgs, whose frames, check marks
; and arrows are MouseText.
;
; cc65 runs the program with the language card's RAM in place of the
; ROM, so the ROM is switched in around each look at it.
;

        .export _scr_start, _scr_stop, _scr_text, _scr_fill
        .export _scr_caret, _scr_scroll, _scr_show
        .export _kbd_get, _kbd_poll, _kbd_idle, _kbd_raw
        .export _scr_cols, _lay_side, _a2_class, _mli, _ovl_tab
        .import popa, popax
        .import __MAIN_START__, __MAIN_LAST__
        .import __OVERLAY1_SIZE__, __OVERLAY2_SIZE__, __OVERLAY3_SIZE__
        .import __OVERLAY4_SIZE__, __OVERLAY5_SIZE__
        .importzp ptr1, ptr2, ptr3, tmp1, tmp2, tmp3, tmp4

KBD      = $C000
STROBE   = $C010
OFF80ST  = $C000        ; 80STORE off
ON80ST   = $C001
OFF80    = $C00C        ; 40 columns
ON80     = $C00D
OFFALT   = $C00E        ; primary character set
ONALT    = $C00F        ; alternate: inverse lower case, MouseText
TXTSET   = $C051
PAGE1    = $C054        ; with 80STORE: main memory's half of the screen
PAGE2    = $C055        ; auxiliary memory's half
LORES    = $C056
OAPPLE   = $C061
ROMIN    = $C082
LCBANK2  = $C080
MACHID   = $BF98
PRODOS   = $BF00

K_UP     = $80
K_DOWN   = $81
K_RIGHT  = $83
K_PGUP   = $84
K_PGDN   = $85
K_HELP   = $88
K_CLEAR  = $89
K_BACK   = $8A
K_QUIT   = $8D

GLYPHS   = 16

        .data
_scr_cols:  .byte 40
_lay_side:  .byte 0
_a2_class:  .byte 0
_kbd_idle:  .byte 0
_kbd_raw:   .byte 0

        .bss
inverse:    .res 1      ; $80 while drawing inverse
carat:      .res 1      ; the caret is showing
carcol:     .res 1
carrow:     .res 1
carwas:     .res 1      ; what is under it
count:      .res 1
curcol:     .res 1

        .rodata
rowlo:  .byte $00, $80, $00, $80, $00, $80, $00, $80
        .byte $28, $A8, $28, $A8, $28, $A8, $28, $A8
        .byte $50, $D0, $50, $D0, $50, $D0, $50, $D0
rowhi:  .byte $04, $04, $05, $05, $06, $06, $07, $07
        .byte $04, $04, $05, $05, $06, $06, $07, $07
        .byte $04, $04, $05, $05, $06, $06, $07, $07

; styles drawn inverse: cursor bars, titles, key names, a field, bad news
stinv:  .byte 0, 0, 0, $80, $80, $80, 0, 0, 0, $80, 0, $80, $80, $80, 0

; The glyphs past ASCII, by class. Below $80: a character, drawn in the
; style at hand. From $80: that screen code less $80, as it is (MouseText
; is $40-$5F, an inverse space $20).
glyph0: .byte "-!++++*^", $A0, ".^V++ !"
glyph1: .byte "-|++++*~", $A0, ".^v++ |"
glyph2: .byte $CC, $DA, "    ", $C4, $C9, $A0, $D6, $CB, $CA, "   ", $DF

; the program's length in its file, then each overlay's (ovl.c); the mark
; is for tools/mka2.py
        .byte "FTTB"
_ovl_tab:
        .word __MAIN_LAST__ - __MAIN_START__
        .word __OVERLAY1_SIZE__, __OVERLAY2_SIZE__, __OVERLAY3_SIZE__
        .word __OVERLAY4_SIZE__, __OVERLAY5_SIZE__

        .code

; ---------------------------------------------------------------------
; uint8_t __fastcall__ mli(uint8_t call, void *parms): ProDOS's error, 0 = none
_mli:   sta mparm
        stx mparm+1
        jsr popa
        sta mcall
        jsr PRODOS
mcall:  .byte 0
mparm:  .word 0
        ldx #0
        rts

; ---------------------------------------------------------------------
; void scr_start(void): what kind of machine, then its screen
_scr_start:
        bit ROMIN
        lda $FBB3
        ldx $FBC0
        bit LCBANK2
        ldy #0
        cmp #$06
        bne @known              ; a II or II+
        iny
        cpx #$EA
        beq @known              ; a IIe as first made
        iny                     ; enhanced IIe ($E0), IIc ($00), IIgs
@known: sty _a2_class
        tya
        beq @clear
        sta ONALT
        lda MACHID
        and #$02                ; an 80-column card
        beq @forty
        sta ON80ST
        sta ON80
        lda #80
        sta _scr_cols
        lda #1
        sta _lay_side
        bne @clear
@forty: sta OFF80ST
        sta OFF80
@clear: bit TXTSET
        bit PAGE1
        bit LORES
        lda #0
        sta carat
        ldx #23
@rows:  txa
        pha
        jsr blank
        pla
        tax
        dex
        bpl @rows
        rts

; void scr_stop(void): the screen as the next program expects it
_scr_stop:
        lda _a2_class
        beq @rom
        sta OFF80ST
        sta OFF80
        sta OFFALT
@rom:   bit PAGE1
        bit ROMIN
        jsr $FB2F               ; INIT: text, full window
        jsr $FE89               ; SETKBD
        jsr $FE93               ; SETVID
        jsr $FC58               ; HOME
        bit LCBANK2
        rts

; row X filled with spaces
blank:  jsr setrow
        lda #0
        sta curcol
        lda _scr_cols
        sta count
@next:  lda #$A0
        jsr putc
        dec count
        bne @next
        rts

; ptr2 = the address of row X
setrow: lda rowlo,x
        sta ptr2
        lda rowhi,x
        sta ptr2+1
        rts

; screen code A to column curcol of the row at ptr2; on to the next column
putc:   pha
        lda curcol
        inc curcol
        ldy _lay_side
        beq @forty
        lsr a
        tay
        pla
        bcs @main
        sta PAGE2
        sta (ptr2),y
        sta PAGE1
        rts
@forty: tay
        pla
@main:  sta (ptr2),y
        rts

; the screen code at column A of the row at ptr2
getc:   ldy _lay_side
        beq @forty
        lsr a
        tay
        bcs @main
        sta PAGE2
        lda (ptr2),y
        sta PAGE1
        rts
@forty: tay
@main:  lda (ptr2),y
        rts

; character or glyph A to its screen code, in the style of `inverse`
convert:
        cmp #$80
        bcc @ascii
        and #$7F
        cmp #GLYPHS
        bcs @space
        tax
        ldy _a2_class
        beq @g0
        dey
        beq @g1
        lda glyph2,x
        cmp #$C4                ; the check mark has an inverse of its own
        bne @got
        bit inverse
        bpl @got
        lda #$C5
        bne @got
@g0:    lda glyph0,x
        jmp @got
@g1:    lda glyph1,x
@got:   cmp #$80
        bcc @ascii
        and #$7F                ; a screen code as it is
        rts
@space: lda #' '
@ascii: cmp #$60
        bcc @upper
        ldy _a2_class
        bne @lower
        and #$5F                ; a II+ has capitals only
@upper: bit inverse
        bmi @invup
        ora #$80
        rts
@invup: cmp #$40
        bcc @done               ; $20-$3F as they are
        and #$1F                ; @ A-Z [ \ ] ^ _
@done:  rts
@lower: bit inverse
        bmi @done               ; $60-$7F: inverse lower case
        ora #$80
        rts

; col, row and style from the C stack: row address, column, `inverse`
place:  jsr popa                ; style
        tax
        lda stinv,x
        sta inverse
        jsr popa                ; row
        tax
        jsr setrow
        jsr popa                ; column
        sta curcol
        rts

; ---------------------------------------------------------------------
; void scr_text(uint8_t col, uint8_t row, uint8_t sty, const char *text, uint8_t wid)
_scr_text:
        sta count
        jsr popax
        sta ptr1
        stx ptr1+1
        jsr place
        lda count
        beq @out
@next:  ldy #0
        lda (ptr1),y
        beq @pad                ; past the text: spaces
        inc ptr1
        bne @conv
        inc ptr1+1
        bne @conv
@pad:   lda #' '
@conv:  jsr convert
        jsr putc
        dec count
        bne @next
@out:   rts

; void scr_fill(uint8_t col, uint8_t row, uint8_t sty, uint8_t chr, uint8_t wid)
_scr_fill:
        sta count
        jsr popa
        pha
        jsr place
        pla
        jsr convert
        sta tmp1
        lda count
        beq @out
@next:  lda tmp1
        jsr putc
        dec count
        bne @next
@out:   rts

; void scr_show(void)
_scr_show:
        rts

; ---------------------------------------------------------------------
; void scr_caret(uint8_t col, uint8_t row, uint8_t show): the cell under
; the caret is shown the other way round, inverse for normal
_scr_caret:
        pha
        jsr popa
        sta tmp2                ; row
        jsr popa
        sta tmp3                ; column
        lda carat
        beq @fresh
        pla
        pha
        beq @take
        lda tmp2                ; showing, and there already?
        cmp carrow
        bne @take
        lda tmp3
        cmp carcol
        bne @take
        pla
        rts
@take:  ldx carrow              ; put back what was under it
        jsr setrow
        lda carcol
        sta curcol
        lda carwas
        jsr putc
        lda #0
        sta carat
@fresh: pla
        beq @out
        ldx tmp2
        stx carrow
        jsr setrow
        lda tmp3
        sta carcol
        sta curcol
        jsr getc
        sta carwas
        bmi @toinv
        cmp #$20                ; inverse to normal
        bcs @set7
        ora #$40                ; $00-$1F: capitals
@set7:  ora #$80
        bne @put
@toinv: and #$7F
        cmp #$60
        bcs @put                ; lower case: $60-$7F
        cmp #$40
        bcc @put                ; $20-$3F
        and #$1F
@put:   jsr putc
        lda #1
        sta carat
@out:   rts

; ---------------------------------------------------------------------
; void scr_scroll(uint8_t top, uint8_t rows): rows from top move up one,
; the last is left blank
_scr_scroll:
        sta tmp4
        jsr popa
        sta tmp3
        clc
        adc tmp4
        sta tmp4                ; the row past the last
@row:   ldx tmp3
        inx
        cpx tmp4
        bcs @last
        lda rowlo,x             ; from the row below
        sta ptr1
        lda rowhi,x
        sta ptr1+1
        dex
        jsr setrow
        jsr @copy
        lda _lay_side
        beq @one
        sta PAGE2
        jsr @copy
        sta PAGE1
@one:   inc tmp3
        bne @row
@last:  ldx tmp3
        jmp blank
@copy:  ldy #39
@byte:  lda (ptr1),y
        sta (ptr2),y
        dey
        bpl @byte
        rts

; ---------------------------------------------------------------------
; uint8_t kbd_poll(void): a key, or 0. Arrows, Delete and a few control
; keys become the program's own codes; with kbd_raw (the terminal) only
; the keys that leave it do.
_kbd_poll:
        ldx #0
        lda KBD
        bmi @down
        txa
        rts
@down:  bit STROBE
        and #$7F
        ldy _kbd_raw
        bne @raw
        ldy _a2_class           ; open-apple, where there is one
        beq @plain
        bit OAPPLE
        bpl @plain
        cmp #$0B
        beq @pgup
        cmp #$0A
        beq @pgdn
        cmp #'?'
        beq @help
        cmp #'/'
        beq @help
@plain: cmp #$0B                ; up, Ctrl-K
        beq @up
        cmp #$0A                ; down, Ctrl-J
        beq @dn
        cmp #$15                ; right
        beq @right
        cmp #$7F                ; Delete rubs out, as the left arrow does
        beq @rub
        cmp #$10                ; Ctrl-P
        beq @pgup
        cmp #$0E                ; Ctrl-N
        beq @pgdn
        cmp #$17                ; Ctrl-W: what?
        beq @help
        cmp #$18                ; Ctrl-X
        beq @clear
@raw:   cmp #$1D                ; Ctrl-]
        beq @back
        cmp #$1E                ; Ctrl-^
        beq @quit
        rts
@up:    lda #K_UP
        rts
@dn:    lda #K_DOWN
        rts
@right: lda #K_RIGHT
        rts
@rub:   lda #$08
        rts
@pgup:  lda #K_PGUP
        rts
@pgdn:  lda #K_PGDN
        rts
@help:  lda #K_HELP
        rts
@clear: lda #K_CLEAR
        rts
@back:  lda #K_BACK
        rts
@quit:  lda #K_QUIT
        rts

; uint8_t kbd_get(void): waits; kbd_idle is 1 meanwhile, for the test rig
_kbd_get:
        lda #1
        sta _kbd_idle
@wait:  jsr _kbd_poll
        cmp #0
        beq @wait
        ldy #0
        sty _kbd_idle
        rts
