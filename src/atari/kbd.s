; Keys: the keyboard by its codes, the HELP key, the console
; keys and joystick 1. Bands are brought up to date before a key is waited
; for, so what the user answers is what the screen shows.
;
;   OPTION  KEY_BACK (panes <-> terminal)   SELECT  KEY_TAB (other pane)
;   START   KEY_GO (copy; hang up)          HELP    KEY_HELP
; The 400 and 800 have no HELP key: the inverse-video key is Help too.
; (FK_ here: atari.inc has KEY_ names of its own)
;   stick   arrows                          trigger space (tag)

        .include "atari.inc"

        .export _kbd_get, _kbd_poll, _kbd_idle
        .import _scr_show, scr_loud, scr_tick

FK_ENTER = $0D
FK_ESC   = $1B
FK_TAB   = $09
FK_BKSP  = $08
FK_DEL   = $7F
FK_UP    = $80
FK_DOWN  = $81
FK_LEFT  = $82
FK_RIGHT = $83
FK_END   = $87
FK_HELP  = $88
FK_CLEAR = $89
FK_BACK  = $8A
FK_INS   = $8B
FK_GO    = $8C
INVKEY   = $27                  ; the inverse-video key's code in CH
CAPS     = $3C

FIRST     = 20                  ; frames before a held stick repeats
AGAIN     = 4                   ; frames between repeats

.bss
_kbd_idle: .res 1               ; 1 while waiting for a key: the rig's cue
conlast: .res 1                 ; console keys seen down last time
joylast: .res 1
joytime: .res 1

.rodata
; The keys, by the code the hardware gives (CH): the program's own table. The
; OS's is where its author put it: Atari's 400/800 ROMs have it in one place
; and the XL's in others, and AltirraOS in none of them.
keytab:
         .byte $6C, $6A, $3B, 0, 0, $6B, $2B, $2A   ; lj;..k+*
         .byte $6F, 0, $70, $75, FK_ENTER, $69, $2D, $3D   ; o.pu.i-=
         .byte $76, 0, $63, 0, 0, $62, $78, $7A   ; v.c..bxz
         .byte $34, 0, $33, $36, FK_ESC, $35, $32, $31   ; 4.36.521
         .byte $2C, $20, $2E, $6E, 0, $6D, $2F, 0   ; ,_.n.m/.
         .byte $72, 0, $65, $79, FK_TAB, $74, $77, $71   ; r.ey.twq
         .byte $39, 0, $30, $37, FK_BKSP, $38, $3C, $3E   ; 9.07.8<>
         .byte $66, $68, $64, 0, 0, $67, $73, $61   ; fhd..gsa
; with SHIFT
         .byte $4C, $4A, $3A, 0, 0, $4B, $5C, $5E   ; LJ:..K\^
         .byte $4F, 0, $50, $55, FK_ENTER, $49, $5F, $7C   ; O.PU.I_|
         .byte $56, 0, $43, 0, 0, $42, $58, $5A   ; V.C..BXZ
         .byte $24, 0, $23, $26, FK_ESC, $25, $22, $21   ; $.#&.%"!
         .byte $5B, $20, $5D, $4E, 0, $4D, $3F, 0   ; [_]N.M?.
         .byte $52, 0, $45, $59, 0, $54, $57, $51   ; R.EY.TWQ
         .byte $28, 0, $29, $27, FK_CLEAR, $40, FK_CLEAR, FK_INS   ; (.)'.@..
         .byte $46, $48, $44, 0, 0, $47, $53, $41   ; FHD..GSA
; and the few that CONTROL gives a meaning
ctlkey:  .byte $82, $86, $87, $8C, $8E, $8F, $9C, $A1, $A2, $B4, $B6, $B7
CTLS     = * - ctlkey
ctlval:  .byte $7B, FK_LEFT, FK_RIGHT, FK_ENTER, FK_UP, FK_DOWN, FK_ESC, $20, $60, FK_DEL, FK_CLEAR, FK_INS

.code

; uint8_t kbd_get(void): wait for a key
_kbd_get:
         jsr scr_loud
         lda #1
         sta _kbd_idle
@wait:   jsr _kbd_poll
         cmp #0
         beq @wait
         ldx #0
         stx _kbd_idle
         rts

; uint8_t kbd_poll(void): a key, or 0
_kbd_poll:
         jsr scr_tick
         jsr _scr_show

         lda HELPFG
         beq @con
         lda #0
         sta HELPFG
         lda #FK_HELP
         bne @ret

@con:    lda CONSOL             ; a console key newly down
         and #7
         eor #7
         cmp conlast
         beq @key
         sta conlast
         lsr a
         bcc @sel
         lda #FK_GO
         bne @ret
@sel:    lsr a
         bcc @opt
         lda #FK_TAB
         bne @ret
@opt:    lsr a
         bcc @key
         lda #FK_BACK
         bne @ret

@key:    lda CH
         cmp #$FF
         beq @joy
         and #$3F
         cmp #INVKEY
         bne @char
         lda #$FF               ; taken: K: would only flip its inverse flag
         sta CH
         lda #FK_HELP
         bne @ret
@char:   jsr kget
@ret:    ldx #0
         rts
@none:   lda #0
         beq @ret

@joy:    lda STRIG0             ; stick 1: bit 4 = trigger, 3-0 = directions
         asl a
         asl a
         asl a
         asl a
         ora STICK0
         cmp #$1F
         bne @moved
         sta joylast
         beq @none
@moved:  cmp joylast
         beq @held
         sta joylast
         lda RTCLOK+2
         clc
         adc #FIRST
         sta joytime
         jmp @emit
@held:   lda RTCLOK+2
         sec
         sbc joytime
         bmi @none
         lda RTCLOK+2
         clc
         adc #AGAIN
         sta joytime
@emit:   lda joylast
         lsr a
         bcs @down
         lda #FK_UP
         bne @ret
@down:   lsr a
         bcs @left
         lda #FK_DOWN
         bne @ret
@left:   lsr a
         bcs @right
         lda #FK_LEFT
         bne @ret
@right:  lsr a
         bcs @trig
         lda #FK_RIGHT
         bne @ret
@trig:   lda #' '
         bne @ret

; One key from the code in CH, or 0. Not through K:, whose click is 127 lines
; of WSYNC: a display list interrupt that lands in it comes a line late, so
; the bands would twitch at every key.
kget:    ldy CH
         lda #$FF
         sta CH
         tya
         bmi @ctl
         and #$3F
         cmp #CAPS
         beq @caps
         lda keytab,y
         cmp #'a'
         bcc @done
         cmp #'z'+1
         bcs @done
         bit SHFLOK             ; a letter: CAPS has its say
         bvc @done
         and #$DF
@done:   rts
@caps:   lda #$40               ; SHIFT-CAPS: capitals
         cpy #$40
         bcs @lock
         eor SHFLOK             ; CAPS: small letters and back
         and #$40
@lock:   sta SHFLOK
@nil:    lda #0
         rts
@ctl:    ldx #CTLS-1            ; (with SHIFT too it means nothing: no such code here)
@find:   cmp ctlkey,x
         beq @hit
         dex
         bpl @find
         bmi @nil
@hit:    lda ctlval,x
         rts
