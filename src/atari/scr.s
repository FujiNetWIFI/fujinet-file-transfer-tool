; The Atari screen: ANTIC mode 2 on the OS's own screen memory, a display
; list and character set of our own, and bands of color down the screen.
;
; Every row has a background color and a text brightness, taken from the
; style of the last write that covered the whole row. Where the colors
; change from one row to the next the display list interrupts, and a stub
; in RAM sets the new pair. The stubs follow the rule real hardware needs:
; PHA, one LDA #, then the WSYNC store, colors stored right after it.
; scr_show rebuilds the chain in the vertical blank when rows have changed.

        .include "atari.inc"

        .export _scr_init, _scr_done, _scr_text, _scr_fill
        .export _scr_caret, _scr_scroll, _scr_show
        .export _scr_quiet, scr_loud, scr_tick
        .import popa, popax
        .import __FONT_START__
        .importzp ptr1, ptr2, tmp1, tmp2, tmp3, tmp4

COLS     = 40
ROWS     = 24
STUBMAX  = 10
STUBLEN  = 21
STYLES   = 15

; page 6, the OS's gift to user programs: the stubs must share a page, and
; the display list must not cross a 1K boundary
font     = __FONT_START__
stubs    = $0600
dlist    = $06D8

.bss
quiet:   .res 1                 ; bands are off: counts down while only polled
rowlo:   .res ROWS
rowhi:   .res ROWS
rowbg:   .res ROWS              ; COLPF2 of each row
rowfg:   .res ROWS              ; COLPF1 of each row
dirty:   .res 1
topbg:   .res 1
topfg:   .res 1
curbg:   .res 1
curfg:   .res 1
oldvbi:  .res 2
olddl:   .res 2
oldchb:  .res 1
oldcol:  .res 5
carpos:  .res 2                 ; where the caret is shown, when it is
caron:   .res 1
wid:     .res 1
style:     .res 1
row:     .res 1
col:     .res 1
inv:     .res 1

.rodata
; per style: background, text brightness, inverse video
stybg:   .byte $90, $90, $90, $90, $90, $96, $04, $B2, $00, $00, $22, $28, $22, $34, $90
styfg:   .byte $0C, $0C, $0C, $0C, $0C, $0F, $0A, $0E, $0A, $0A, $0E, $00, $0E, $0F, $0C
styinv:  .byte $00, $00, $00, $80, $80, $00, $00, $00, $00, $80, $00, $00, $80, $00, $00

; screen codes for the glyphs past ASCII ($80 up)
glytab:  .byte 82, 124, 81, 69, 90, 67      ; lines and corners
         .byte 64, 80                       ; tag mark, ellipsis (ours)
         .byte $80, 84                      ; bar done (inverse space), to do
         .byte 92, 93                       ; arrows up and down
         .byte 65, 68                       ; tees
         .byte 66                           ; directory mark (ours)
GLYPHS   = * - glytab

; characters redrawn: screen code, then eight rows
shapes:  .byte 64, $00, $01, $03, $06, $8C, $D8, $70, $20      ; tag mark
         .byte 80, $00, $00, $00, $00, $00, $00, $DB, $DB      ; ellipsis
         .byte 84, $00, $00, $00, $3C, $3C, $00, $00, $00      ; bar to do
         .byte 66, $00, $70, $7E, $42, $42, $42, $7E, $00      ; directory
         .byte 96, $30, $18, $0C, $00, $00, $00, $00, $00      ; `
         .byte 123, $0E, $18, $18, $70, $18, $18, $0E, $00     ; {
         .byte 125, $70, $18, $18, $0E, $18, $18, $70, $00     ; }
         .byte 126, $00, $00, $32, $7E, $4C, $00, $00, $00     ; ~
SHAPES   = (* - shapes) / 9

stub:    pha
         lda #0
         sta WSYNC
         sta COLPF2
         lda #0
         sta COLPF1
         lda #0
         sta VDSLST
         pla
         rti

.code

; ---- the vertical blank: restart the stub chain, set the top band ----

vbi:     lda #<stubs
         sta VDSLST
         lda #>stubs
         sta VDSLST+1
         lda topbg
         sta COLPF2
         lda topfg
         sta COLPF1
         jmp (oldvbi)

; ---- void scr_init(void) ----

_scr_init:
         lda SDLSTL
         sta olddl
         lda SDLSTH
         sta olddl+1
         lda CHBAS
         sta oldchb
         ldx #4
@col:    lda COLOR0,x
         sta oldcol,x
         dex
         bpl @col
         lda VVBLKI
         sta oldvbi
         lda VVBLKI+1
         sta oldvbi+1

         ; the address of each row, and the rows' first colors
         lda SAVMSC
         sta ptr1
         lda SAVMSC+1
         sta ptr1+1
         ldx #0
@row:    lda ptr1
         sta rowlo,x
         lda ptr1+1
         sta rowhi,x
         lda stybg
         sta rowbg,x
         lda styfg
         sta rowfg,x
         clc
         lda ptr1
         adc #COLS
         sta ptr1
         bcc @rw1
         inc ptr1+1
@rw1:    inx
         cpx #ROWS
         bne @row

         jsr clear

         ; the character set: the ROM's, with a few shapes of our own
         lda #0
         sta ptr1
         sta ptr2
         lda oldchb
         sta ptr1+1
         lda #>font
         sta ptr2+1
         ldx #4
         ldy #0
@font:   lda (ptr1),y
         sta (ptr2),y
         iny
         bne @font
         inc ptr1+1
         inc ptr2+1
         dex
         bne @font
         ldx #0                 ; index into shapes
         lda #SHAPES
         sta tmp1
@shape:  lda shapes,x           ; screen code * 8 + font
         sta ptr2
         lda #0
         asl ptr2
         rol a
         asl ptr2
         rol a
         asl ptr2
         rol a
         adc #>font
         sta ptr2+1
         ldy #0
@shrow:  inx
         lda shapes,x
         sta (ptr2),y
         iny
         cpy #8
         bne @shrow
         inx
         dec tmp1
         bne @shape

         ; the stubs: ten copies, each pointing VDSLST at the next
         ldx #0
@stubs:  ldy #0
@stub:   lda stub,y
         sta stubs,x
         inx
         iny
         cpy #STUBLEN
         bne @stub
         txa                    ; low byte of the next stub
         clc
         adc #<stubs
         sta stubs-STUBLEN+15,x
         cpx #STUBMAX*STUBLEN
         bne @stubs

         ; the display list
         lda #$70
         sta dlist
         sta dlist+1
         sta dlist+2
         lda #$42
         sta dlist+3
         lda SAVMSC
         sta dlist+4
         lda SAVMSC+1
         sta dlist+5
         ldx #ROWS-2
         lda #$02
@dl:     sta dlist+6,x
         dex
         bpl @dl
         lda #$41
         sta dlist+ROWS+5
         lda #<dlist
         sta dlist+ROWS+6
         lda #>dlist
         sta dlist+ROWS+7

         lda #1
         sta CRSINH
         sta dirty
         lda #0
         sta caron
         sta COLOR4
         jsr _scr_show

         ldy #<vbi
         ldx #>vbi
         lda #6
         jsr SETVBV
@sync:   lda VCOUNT             ; swap display lists in mid-screen
         cmp #80
         bne @sync
         lda #<dlist
         sta SDLSTL
         lda #>dlist
         sta SDLSTH
         lda #>font
         sta CHBAS
         lda #$C0
         sta NMIEN
         rts

; ---- void scr_done(void) ----

_scr_done:
         lda #$40
         sta NMIEN
         ldy oldvbi
         ldx oldvbi+1
         lda #6
         jsr SETVBV
         jsr clear
@sync:   lda VCOUNT
         cmp #80
         bne @sync
         lda olddl
         sta SDLSTL
         lda olddl+1
         sta SDLSTH
         lda oldchb
         sta CHBAS
         ldx #4
@col:    lda oldcol,x
         sta COLOR0,x
         dex
         bpl @col
         lda #0
         sta CRSINH
         rts

; the whole screen to spaces
clear:   lda SAVMSC
         sta ptr1
         lda SAVMSC+1
         sta ptr1+1
         ldx #4                 ; 960 bytes: three pages and 192
         ldy #0
         tya
@clr:    sta (ptr1),y
         iny
         bne @clr
         inc ptr1+1
         dex
         beq @done
         cpx #1
         bne @clr
@last:   sta (ptr1),y
         iny
         cpy #192
         bne @last
@done:   rts

; pop row and col, leave the cell's address in ptr1 and the style's inverse
; bit in inv; style and wid are set by the caller
place:   jsr popa
         sta row
         tax
         jsr popa
         sta col
         clc
         adc rowlo,x
         sta ptr1
         lda rowhi,x
         adc #0
         sta ptr1+1
         ldx style
         lda styinv,x
         sta inv
         rts

; a write that covered a whole row sets that row's band
band:    lda col
         bne @out
         lda wid
         cmp #COLS
         bne @out
         ldx style
         ldy row
         lda stybg,x
         cmp rowbg,y
         beq @fg
         sta rowbg,y
         lda #1
         sta dirty
@fg:     lda styfg,x
         cmp rowfg,y
         beq @out
         sta rowfg,y
         lda #1
         sta dirty
@out:    rts

; ---- void scr_text(col, row, sty, text, wid) ----

_scr_text:
         sta wid
         jsr popax
         sta ptr2
         stx ptr2+1
         jsr popa
         sta style
         jsr place
         ldy #0
@loop:   cpy wid
         bcs @band
         lda (ptr2),y
         beq @pad
         bmi @glyph
         cmp #$60
         bcs @put               ; small letters keep their codes
         cmp #$20
         bcs @sub
         adc #$40               ; control characters
         bcc @put
@sub:    sbc #$20
@put:    ora inv
@raw:    sta (ptr1),y
         iny
         bne @loop
@glyph:  and #$7F
         tax
         lda glytab,x
         eor inv
         jmp @raw
@pad:    lda inv
@padl:   cpy wid
         bcs @band
         sta (ptr1),y
         iny
         bne @padl
@band:   jmp band

; ---- void scr_fill(col, row, sty, chr, wid) ----

_scr_fill:
         sta wid
         jsr popa
         sta tmp1
         jsr popa
         sta style
         jsr place
         lda tmp1
         bmi @glyph
         cmp #$60
         bcs @put
         cmp #$20
         bcs @sub
         adc #$40
         bcc @put
@sub:    sbc #$20
@put:    ora inv
         jmp @go
@glyph:  and #$7F
         tax
         lda glytab,x
         eor inv
@go:     ldy wid
         beq @band
@loop:   dey
         sta (ptr1),y
         bne @loop
@band:   jmp band

; ---- void scr_caret(col, row, show) ----

_scr_caret:
         sta tmp1
         lda caron              ; take the old one off first
         beq @off
         lda carpos
         sta ptr1
         lda carpos+1
         sta ptr1+1
         ldy #0
         lda (ptr1),y
         eor #$80
         sta (ptr1),y
         sty caron
@off:    lda #0
         sta style
         jsr place
         lda tmp1
         beq @out
         ldy #0
         lda (ptr1),y
         eor #$80
         sta (ptr1),y
         lda ptr1
         sta carpos
         lda ptr1+1
         sta carpos+1
         lda #1
         sta caron
@out:    rts

; ---- void scr_scroll(top, rows): up one line, the last line blank ----

_scr_scroll:
         sta tmp1               ; rows
         jsr popa
         tax                    ; top
         dec tmp1
         beq @blank
@line:   lda rowlo,x
         sta ptr1
         lda rowhi,x
         sta ptr1+1
         lda rowlo+1,x
         sta ptr2
         lda rowhi+1,x
         sta ptr2+1
         ldy #COLS-1
@copy:   lda (ptr2),y
         sta (ptr1),y
         dey
         bpl @copy
         inx
         dec tmp1
         bne @line
@blank:  lda rowlo,x
         sta ptr1
         lda rowhi,x
         sta ptr1+1
         ldy #COLS-1
         lda #0
@zero:   sta (ptr1),y
         dey
         bpl @zero
         rts

; ---- void scr_quiet(void): bands off while a fast disk is in use ----
;
; SpartaDOS talks to its drives at high speed with code of its own, and
; our interrupts in the middle of it cost it dearly: with the display list
; interrupts on, a directory came in at an entry every ten seconds; with
; only our vertical blank routine left, a sector read now and then never
; ended. So before such a DOS is called both are taken away and every row
; has the list's colors; they come back when the program next waits for a
; key (scr_loud), or has polled for one a while with no disk in between
; (scr_tick).

_scr_quiet:
         lda quiet
         bne @set
         lda #$40
         sta NMIEN
         ldy oldvbi             ; the OS's vertical blank alone
         ldx oldvbi+1
         lda #6
         jsr SETVBV
         lda stybg
         sta topbg
         sta COLOR2
         sta COLPF2
         lda styfg
         sta topfg
         sta COLOR1
         sta COLPF1
@set:    lda #$FF
         sta quiet
         rts

scr_tick:
         lda quiet
         beq tickout
         dec quiet
         beq loud
tickout: rts

scr_loud:
         lda quiet
         beq tickout
loud:    lda #0
         sta quiet
         lda #1
         sta dirty
         jsr _scr_show
         ldy #<vbi
         ldx #>vbi
         lda #6
         jsr SETVBV
         lda #$C0
         sta NMIEN
         rts

; ---- void scr_show(void): make the bands match the rows ----

_scr_show:
         lda quiet              ; not while the bands are off
         bne @no
         lda dirty
         bne @go
@no:     rts
@go:     lda #0
         sta dirty
@wait:   lda VCOUNT             ; below the last row: no stub will run
         cmp #116
         bcc @wait
         lda rowbg
         sta curbg
         sta topbg
         sta COLOR2
         lda rowfg
         sta curfg
         sta topfg
         sta COLOR1
         ldx #0                 ; offset of the next free stub
         ldy #1                 ; row
@row:    tya                    ; where row y-1 sits in the display list
         clc
         adc #4
         cpy #1
         bne @at
         lda #3
@at:     sta tmp1
         lda rowbg,y
         cmp curbg
         bne @new
         lda rowfg,y
         cmp curfg
         beq @same
@new:    cpx #STUBMAX*STUBLEN
         bcs @same
         lda rowbg,y
         sta curbg
         sta stubs+2,x
         lda rowfg,y
         sta curfg
         sta stubs+10,x
         txa
         clc
         adc #STUBLEN
         sta tmp2
         ldx tmp1
         lda dlist,x
         ora #$80
         bne @set
@same:   stx tmp2
         ldx tmp1
         lda dlist,x
         and #$7F
@set:    sta dlist,x
         ldx tmp2
         iny
         cpy #ROWS
         bne @row
         rts
