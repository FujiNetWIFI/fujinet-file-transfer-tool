;
; What ProDOS runs first: FT.SYSTEM is kept packed (tools/mka2.py), and
; this unpacks it. The file is this code, the packed program, and the
; overlays. All of it is loaded at $2000; the second part below is moved
; to $0800, and there moves the packed program to the top of memory, just
; under ProDOS at $BF00, unpacks it from there down to $2000, and starts
; it. The program is shorter than the room from $2000 to $BF00, so what is
; unpacked never catches up with what is still to be read.
;
; Packed, the program is a run of pieces, each led by one byte:
;   $00-$7F   that many bytes, and one more, follow as they are
;   $80-$BF   copy (the byte less $80) + 3 bytes from 1 to 256 back:
;             one byte follows, the distance less 1
;   $C0-$FE   copy (the byte less $C0) + 4 bytes from further back:
;             two bytes follow, the distance, low byte first
;   $FF       the end
;
        .import __BOOT2_LOAD__, __BOOT2_RUN__, __BOOT2_SIZE__

inp     = $06           ; zero page that ProDOS and the Monitor leave alone
out     = $08
from    = $FA
count   = $FC

LOAD    = $2000
TOP     = $BF00
packed  = __BOOT2_LOAD__ + __BOOT2_SIZE__

        .segment "BOOT"

        ldx #0
@move:  lda __BOOT2_LOAD__,x
        sta __BOOT2_RUN__,x
        inx
        bne @move               ; a page: more than there is of it
        jmp __BOOT2_RUN__

        .segment "BOOT2"

        ; inp: the end of the packed program as loaded; out: the top
        clc
        lda #<packed
        adc plen
        sta inp
        lda #>packed
        adc plen+1
        sta inp+1
        lda #<TOP
        sta out
        lda #>TOP
        sta out+1
        ; whole pages first, from the top down
        ldy #0
        ldx plen+1
        beq rest
page:   dec inp+1
        dec out+1
byte:   dey
        lda (inp),y
        sta (out),y
        tya
        bne byte
        dex
        bne page
rest:   sec                     ; then what is left, below them
        lda inp
        sbc plen
        sta inp
        bcs inok
        dec inp+1
inok:   sec
        lda out
        sbc plen
        sta out
        bcs outok
        dec out+1
outok:  ldy plen
        beq moved
low:    dey
        lda (inp),y
        sta (out),y
        tya
        bne low
moved:  lda out                 ; read from where it now starts
        sta inp
        lda out+1
        sta inp+1
        lda #<LOAD
        sta out
        lda #>LOAD
        sta out+1

next:   jsr get
        cmp #$FF
        beq done
        tax
        bmi copy
        inx                     ; so many bytes as they are
lit:    jsr get
        jsr put
        dex
        bne lit
        beq next
copy:   and #$3F
        sta count
        cpx #$C0
        bcs far
        jsr get                 ; near: the distance less 1 is given
        eor #$FF
        clc
        adc out
        sta from
        lda out+1
        adc #$FF
        sta from+1
        lda #3
        bne length
far:    jsr get
        sta from
        jsr get
        sta from+1
        sec
        lda out
        sbc from
        sta from
        lda out+1
        sbc from+1
        sta from+1
        lda #4
length: clc
        adc count
        tax
        ldy #0
run:    lda (from),y
        jsr put
        inc from
        bne same
        inc from+1
same:   dex
        bne run
        beq next

; the program is told where its overlays start in the file, and run
done:   lda tabat
        sta inp
        lda tabat+1
        sta inp+1
        ldy #0
        lda base
        sta (inp),y
        iny
        lda base+1
        sta (inp),y
        jmp LOAD

get:    ldy #0
        lda (inp),y
        inc inp
        bne got
        inc inp+1
got:    rts

put:    ldy #0
        sta (out),y
        inc out
        bne did
        inc out+1
did:    rts

; tools/mka2.py fills these in: the last six bytes of this part
plen:   .word 0                 ; bytes of packed program
tabat:  .word 0                 ; where the program keeps the overlays' place
base:   .word 0                 ; and that place: this part and the packed program
