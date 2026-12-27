; pipe.s -- a FujiBus frame out over the card's pipe and its answer back.
;
;   uint8_t pipe_call(void)
;       Sends fb_head (fb_hlen bytes: the header and its aux bytes) and, when
;       fb_out is set, fb_len bytes at fb_buf, SLIP-framed, the checksum put
;       in on the way. The reply's header goes into fb_head and what follows
;       it to fb_buf, fb_len bytes at most (none when fb_out is set). 1 when
;       it came whole (its length and checksum right), else 0. fb_got: the
;       bytes that went to fb_buf.
;
; The registers are read and written with plain LDA and STA: an indexed or
; read-modify-write access would also read GETC and lose a byte. While it
; waits, and every 32 bytes, the clock and the keyboard run (osi_poll). The
; card has 15 seconds for the first byte, about a quarter for each next one.

        .export _pipe_call
        .exportzp _fb_buf
        .export _fb_head, _fb_hlen, _fb_out, _fb_len, _fb_got
        .import _osi_poll

GETC    = $C200
PUTC    = $C200
STATUS  = $C201
TICK    = $C202
FLUSH   = $08

.segment "ZEROPAGE"
_fb_buf: .res 2
ptr:     .res 2

.segment "LOWBSS"
_fb_head: .res 10
_fb_hlen: .res 1
_fb_out:  .res 1
_fb_len:  .res 2
_fb_got:  .res 2
sum:      .res 1
left:     .res 2
wait:     .res 1
laps:     .res 1
index:    .res 1

.segment "CODE"

_pipe_call:
        lda #FLUSH
        sta STATUS
        lda #0
        sta _fb_head+4
        sta sum
        ldy #0                  ; the sum first: it is in the header
@head:  lda _fb_head,y
        jsr add
        iny
        cpy _fb_hlen
        bne @head
        jsr outbuf
        jsr over
        beq @summed
@body:  lda (ptr),y
        jsr add
        jsr next
        bne @body
@summed:
        lda sum
        sta _fb_head+4

        lda #$C0
        jsr putb
        ldy #0
@sendh: lda _fb_head,y
        jsr slip
        iny
        cpy _fb_hlen
        bne @sendh
        jsr outbuf
        jsr over
        beq @sent
@send:  lda (ptr),y
        jsr slip
        jsr next
        bne @send
@sent:  lda #$C0
        jsr putb

; the answer: its first byte has 15 s, 60 laps of the TICK
        lda #0
        sta sum
        sta index
        sta _fb_got
        sta _fb_got+1
        lda _fb_buf
        sta ptr
        lda _fb_buf+1
        sta ptr+1
        lda #60
        sta laps
        jmp @sync
@none:  jmp @bad
@sync:  jsr getb
        bcs @none
        cmp #$C0
        bne @sync
@skip:  jsr getb
        bcs @none
        cmp #$C0
        beq @skip
@byte:  cmp #$DB
        bne @plain
        jsr getb
        bcs @lost
        cmp #$DC
        bne @esc
        lda #$C0
        bne @plain
@esc:   lda #$DB
@plain: ldy index
        cpy #6
        bcs @data
        sta _fb_head,y
        inc index
        cpy #4                  ; (the checksum isn't in the sum)
        beq @more
        jsr add
        jmp @more
@lost:  jmp @bad
@data:  ldy #0
        pha
        jsr add
        pla
        ldx _fb_out             ; bytes there is no room for are only summed
        bne @count
        ldx _fb_got
        cpx _fb_len
        ldx _fb_got+1
        pha
        txa
        sbc _fb_len+1
        pla
        bcs @count
        sta (ptr),y
        inc ptr
        bne @count
        inc ptr+1
@count: inc _fb_got
        bne @more
        inc _fb_got+1
@more:  jsr getb
        bcs @bad
        cmp #$C0
        bne @byte

        lda index               ; whole? its length is 6 and what followed
        cmp #6
        bne @bad
        lda _fb_got
        clc
        adc #6
        tax
        lda _fb_got+1
        adc #0
        cmp _fb_head+3
        bne @bad
        cpx _fb_head+2
        bne @bad
        lda sum
        cmp _fb_head+4
        bne @bad
        lda #1
        ldx #0
        rts
@bad:   lda #0
        tax
        rts

; ptr and left for the bytes to send: none when fb_out is 0
outbuf: ldy #0
        lda _fb_buf
        sta ptr
        lda _fb_buf+1
        sta ptr+1
        lda _fb_out
        beq @none
        lda _fb_len
        sta left
        lda _fb_len+1
        sta left+1
        rts
@none:  sta left
        sta left+1
        rts

; on to the next of them; Z when that was the last
next:   iny
        bne @same
        inc ptr+1
@same:  lda left
        bne @low
        dec left+1
@low:   dec left
        tya
        and #31
        bne over
        jsr poll
over:   lda left
        ora left+1
        rts

add:    clc
        adc sum
        adc #0
        sta sum
        rts

poll:   tya
        pha
        jsr _osi_poll
        pla
        tay
        rts

slip:   cmp #$C0
        beq @end
        cmp #$DB
        bne putb
        jsr putb
        lda #$DD
        bne putb
@end:   lda #$DB
        jsr putb
        lda #$DC
putb:   pha
        ldx #0
@full:  lda STATUS              ; full is advice: after a while it goes anyway
        and #$01
        beq @room
        dex
        bne @full
@room:  pla
        sta PUTC
        rts

; A byte in A, or carry set when none came in time.
getb:   lda STATUS
        bmi @have
@again: lda TICK
        sta wait                ; a lap: 256 ms from here
@look:  lda STATUS
        bmi @have
        jsr poll
        lda TICK
        cmp wait
        beq @look
        sec
        sbc wait
        cmp #$F0                ; nearly round
        bcc @look
        dec laps
        bne @again
        sec
        rts
@have:  lda #2                  ; the rest come at the pipe's pace
        sta laps
        lda GETC
        clc
        rts
