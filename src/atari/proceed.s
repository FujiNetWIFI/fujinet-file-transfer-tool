; The terminal's wake-up call: the FujiNet pulls the SIO PROCEED line when
; a network unit has something to say, so the terminal need not ask over
; the bus on every turn (each asking costs more than a typed key lasts).
;
;   void trm_arm(void);       take the PROCEED interrupt
;   void trm_disarm(void);    give it back
;   uint8_t trm_ready(void);  1 = PROCEED has been seen since the last call

        .include "atari.inc"

        .export _trm_arm, _trm_disarm, _trm_ready

.bss
trip:    .res 1
oldvec:  .res 2
oldbit:  .res 1

.code

irq:     lda #1
         sta trip
         pla
         rti

_trm_arm:
         lda VPRCED
         sta oldvec
         lda VPRCED+1
         sta oldvec+1
         lda PACTL
         and #1
         sta oldbit
         lda PACTL
         and #$FE
         sta PACTL
         lda #<irq
         sta VPRCED
         lda #>irq
         sta VPRCED+1
         lda #1
         sta trip               ; look once at the start, asked or not
         ora PACTL
         sta PACTL
         rts

_trm_disarm:
         lda PACTL
         and #$FE
         sta PACTL
         lda oldvec
         sta VPRCED
         lda oldvec+1
         sta VPRCED+1
         lda PACTL
         ora oldbit
         sta PACTL
         rts

_trm_ready:
         ldx #0
         lda trip
         beq @no
         stx trip
         lda PACTL              ; ready for the next one
         ora #1
         sta PACTL
         lda #1
@no:     rts
