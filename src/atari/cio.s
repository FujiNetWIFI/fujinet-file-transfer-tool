; CIO calls for the local file-system driver. Each returns CIO's status:
; 128 and up is an error.
;
;   uint8_t cio_open(uint8_t ioc, const char *name, uint8_t aux1, uint8_t aux2);
;   uint8_t cio_io(uint8_t ioc, uint8_t cmd, void *buf, uint16_t len);
;   uint8_t cio_cmd(uint8_t ioc, uint8_t cmd, const char *name);
;   uint8_t cio_pos(uint8_t ioc, uint8_t cmd, uint8_t *pos);
;   extern uint16_t cio_len;    bytes moved by the last cio_io
;
; cio_pos is NOTE (38) and POINT (37): the three position bytes go in
; before the call and come back after it.

        .include "atari.inc"

        .export _cio_open, _cio_io, _cio_cmd, _cio_pos, _cio_len
        .import popa, popax
        .importzp tmp1, ptr1

.bss
_cio_len: .res 2

.code

; pop the IOCB number and leave it times 16 in X
getx:    jsr popa
         asl a
         asl a
         asl a
         asl a
         tax
         rts

_cio_open:
         pha                    ; aux2
         jsr popa
         pha                    ; aux1
         jsr popax
         pha
         stx tmp1
         jsr getx
         pla
         sta ICBAL,x
         lda tmp1
         sta ICBAH,x
         pla
         sta ICAX1,x
         pla
         sta ICAX2,x
         lda #OPEN
         bne call

_cio_cmd:
         pha                    ; name, low
         stx tmp1
         jsr popa
         pha                    ; cmd
         jsr getx
         lda tmp1
         sta ICBAH,x
         lda #0
         sta ICAX1,x
         sta ICAX2,x
         pla
         tay
         pla
         sta ICBAL,x
         tya
call:    sta ICCOM,x
         jsr CIOV
         tya
         ldx #0
         rts

_cio_io:
         pha                    ; len, low
         stx tmp1
         jsr popax              ; buf
         pha
         txa
         pha
         jsr popa               ; cmd
         pha
         jsr getx
         pla
         sta ICCOM,x
         pla
         sta ICBAH,x
         pla
         sta ICBAL,x
         pla
         sta ICBLL,x
         lda tmp1
         sta ICBLH,x
         jsr CIOV
         lda ICBLL,x
         sta _cio_len
         lda ICBLH,x
         sta _cio_len+1
         tya
         ldx #0
         rts

_cio_pos:
         sta ptr1
         stx ptr1+1
         jsr popa               ; cmd
         pha
         jsr getx
         pla
         sta ICCOM,x
         ldy #0
         lda (ptr1),y
         sta ICAX3,x
         iny
         lda (ptr1),y
         sta ICAX4,x
         iny
         lda (ptr1),y
         sta ICAX5,x
         jsr CIOV
         sty tmp1
         ldy #0
         lda ICAX3,x
         sta (ptr1),y
         iny
         lda ICAX4,x
         sta (ptr1),y
         iny
         lda ICAX5,x
         sta (ptr1),y
         lda tmp1
         ldx #0
         rts
