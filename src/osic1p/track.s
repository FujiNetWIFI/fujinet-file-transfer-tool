; track.s -- the 610's floppy, a track at a time: the overlays come off
; the program's disk in drive A (ovl.c), and OS-65D disks are read and
; written in either drive (loc_*.c). After Gmail's (M.U.L.E.'s) reader.
;
;   void trk_drive(uint8_t drive)   0 A, 1 B; the head's place is kept for each
;   uint8_t trk_seek(uint8_t track) the head there, and the index waited for;
;                                   1: no index came (no disk in the drive)
;   uint8_t trk_read(uint8_t track)
;       trk_seek, then the track's OS-65D sector trk_sector (43 57 track 58,
;       then 76 number pages ... 47 53 for each): passes over trk_skip of its
;       pages, keeps up to trk_pages at trk_dest (which moves on), and leaves
;       the sector's length in trk_len. 0: done; 1: no index; 2: no such
;       sector; 3: another track's header (its number isn't trk_bcd, the
;       caller's: the head wasn't where it was taken to be).
;   uint8_t trk_write(void)
;       The track the head is on, after trk_seek, written whole: its header
;       (trk_bcd), then trk_count sectors, numbers trk_secs and pages
;       trk_lens, their bytes one after another from trk_dest; the write is
;       held to the next index, which wipes what was there. 0: done.
;   uint8_t trk_wprot(void)         1: the disk is write protected
;   void trk_home(void)             the head out to track 0
;   void trk_off(void)              the head up
;
; The 610: the PIA's port A reads the drive (bit 1 low at track 0, bit 5 low
; when write protected, bit 7 low in the index hole) and its bit 6 with port
; B's bit 5 picks it (A: 40 FF, B: 00 FF); port B drives it (bit 0 write,
; bit 1 erase, both low to write; bit 2 the direction, 1 out toward track 0;
; bit 3 steps on 1 -> 0; bit 7 the head, 0 down); the ACIA has the track's
; bytes, 8E1, one every 88 us from the index on. The card that plays the
; disk holds the index off until it has the track.
;
; Nothing else runs while a track goes by: the card's TICK is folded into
; sys.c's count at each page and while waiting; between steps osi_poll runs.

        .export _trk_read, _trk_home, _trk_off
        .export _trk_now, _trk_dest, _trk_skip, _trk_pages, _trk_bcd
        .export _trk_drive, _trk_seek, _trk_write, _trk_wprot
        .export _trk_sector, _trk_len, _trk_count, _trk_secs, _trk_lens
        .import _osi_tick_last, _osi_ms_pending, _osi_poll

FLOPIN  = $C000                 ; PIA port A
FLOPOT  = $C002                 ; PIA port B
ACIA    = $C010
ACIADAT = $C011
TICK    = $C202

PB_IDLE = $FF                   ; head up
PB_IN   = $7B                   ; head down, stepping in
PB_OUT  = $7F                   ; head down, stepping out
PB_STEP = $08

INDEX_WAIT = 20                 ; x 256 ms for the index (the card may fetch the track)

.segment "ZEROPAGE"
_trk_dest: .res 2

.segment "BSS"
_trk_now:   .res 1
_trk_bcd:   .res 1             ; the track asked for, in BCD (as its header has it)
_trk_skip:  .res 1
_trk_pages: .res 1
target:     .res 1
_trk_sector: .res 1            ; which sector trk_read wants
_trk_len:   .res 1             ; the pages it has
_trk_count: .res 1             ; trk_write's sectors
_trk_secs:  .res 4
_trk_lens:  .res 4
other:      .res 1             ; the head's place on the drive not picked
drive:      .res 1
count:      .res 1
waited:     .res 2
tries:      .res 2

.segment "CODE"

; The TICK since the last look, added to the ms plat.c hasn't counted.
; Keeps X and Y.
fold:   lda TICK
        pha
        sec
        sbc _osi_tick_last
        clc
        adc _osi_ms_pending
        sta _osi_ms_pending
        bcc @same
        inc _osi_ms_pending+1
@same:  pla
        sta _osi_tick_last
        rts

; plat.c's osi_poll -- the clock and the keyboard -- between the head's
; steps, where nothing is timed (ovl.c runs it between tracks too), so a
; key tapped while an overlay comes in is taken more often than not. Not
; in a sector (the ACIA has a byte every 88 us, and a scan takes longer),
; nor in the wait for the index (a scan can outlast its pulse: the read
; then starts mid-track and finds no sector). Keeps X and Y.
poll:   txa
        pha
        tya
        pha
        jsr _osi_poll
        pla
        tay
        pla
        tax
        rts

; About 1.3 ms times X (at 1 MHz).
delay:  ldy #$F8
@inner: dey
        bne @inner
        jsr poll
        dex
        bne delay
        rts

; One step: A is PB_IN or PB_OUT.
step:   sta FLOPOT
        eor #PB_STEP
        sta FLOPOT
        eor #PB_STEP
        sta FLOPOT
        ldx #10
        jmp delay

_trk_off:
        lda #PB_IDLE
        sta FLOPOT
        rts

_trk_home:
        lda #PB_OUT
        sta FLOPOT
        ldx #32
        jsr delay
        lda #90                 ; (more than any disk has)
        sta count
@out:   lda FLOPIN
        and #$02
        beq @there
        lda #PB_OUT
        jsr step
        dec count
        bne @out
@there: lda #0
        sta _trk_now
        rts

; The drive's own select bit goes out with every look at port A.
_trk_drive:
        cmp drive
        beq @same
        sta drive
        tax
        lda #PB_IDLE
        sta FLOPOT
        lda #0                  ; port A's bit 6 an output (the ROM's boot may
        sta FLOPIN+1            ; have left it so)
        lda #$40
        sta FLOPIN
        lda #4
        sta FLOPIN+1
        lda select,x
        sta FLOPIN
        lda _trk_now            ; each drive's head stays where it is
        ldx other
        stx _trk_now
        sta other
@same:  rts
select: .byte $40, $00
notrdy: .byte $01, $10          ; port A, low when the drive is ready

_trk_wprot:
        lda FLOPIN
        and #$20
        beq @yes
        lda #0
        tax
        rts
@yes:   lda #1
        ldx #0
        rts

_trk_seek:
        sta target
        ldx drive               ; no disk: no wait for its index
        lda FLOPIN
        and notrdy,x
        beq @ready
        lda #1
        ldx #0
        rts
@ready:
        lda #PB_OUT             ; head down
        sta FLOPOT
@seek:  lda _trk_now
        cmp target
        beq @on
        bcc @in
        dec _trk_now
        lda #PB_OUT
        jsr step
        jmp @seek
@in:    inc _trk_now
        lda #PB_IN
        jsr step
        jmp @seek

; The index, then its end: about five seconds at most
@on:    ldx #10
        jsr delay
        lda #0
        sta waited
        sta waited+1
@hole:  jsr wait1
        bcs @late
        lda FLOPIN
        bmi @hole
@after: jsr wait1
        bcs @late
        lda FLOPIN
        bpl @after
        lda #$03                ; the ACIA reset, then 8E1
        sta ACIA
        lda #$58
        sta ACIA
        lda #0
        tax
        rts
@late:  lda #1
        ldx #0
        rts

_trk_read:
        jsr _trk_seek
        tax
        bne @none
; 43 57 (track) 58, within a few hundred bytes
        lda #0
        sta tries
        lda #2
        sta tries+1
@mark:  jsr more
        bcs @nosec
        jsr getb
        cmp #$43
        bne @mark
        jsr getb
        cmp #$57
        bne @mark
        jsr getb                ; the track (BCD): the one meant?
        cmp _trk_bcd
        bne @wrong
        jsr getb
@sect:  jsr more
        bcs @nosec
        jsr getb                ; 76 (number) (pages)
        cmp #$76
        bne @sect
        jsr getb
        sta target
        jsr getb
        cmp #9                  ; (eight at most: not a sector)
        bcs @nosec
        sta count
        sta _trk_len
        jsr fold
        lda target
        cmp _trk_sector
        beq @mine
        ldx count               ; another sector: past it, and on
        beq @nosec
        ldy #0
@past:  jsr getb
        iny
        bne @past
        jsr fold
        dex
        bne @past
        lda #0
        sta tries
        lda #1
        sta tries+1
        bne @sect
@done:  lda #0
        beq @out
@none:  lda #1
        bne @out
@nosec: lda #2
        bne @out
@wrong: lda #3
@out:   ldx #0
        rts
@mine:

; The pages passed over, then the ones kept
        ldx _trk_skip
        beq @keep
@drop:  ldy #0
@dropb: jsr getb
        iny
        bne @dropb
        jsr fold
        dec count
        beq @done
        dex
        bne @drop
@keep:  ldx _trk_pages
        beq @done
@page:  ldy #0
@byte:  lda ACIA
        lsr a
        bcc @byte
        lda ACIADAT
        sta (_trk_dest),y
        iny
        bne @byte
        jsr fold
        inc _trk_dest+1
        dec count
        beq @done
        dex
        bne @page
        beq @done

; Carry set when the index wait is over: a ms at a time (the TICK moved).
wait1:  lda TICK
        cmp _osi_tick_last
        beq @same
        jsr fold
        inc waited
        bne @same
        inc waited+1
        lda waited+1
        cmp #INDEX_WAIT
        bcs @over
@same:  clc
        rts
@over:  sec
        rts

; Carry set once the search has looked at too many bytes.
more:   lda tries
        bne @dec
        lda tries+1
        beq @over
        dec tries+1
@dec:   dec tries
        clc
        rts
@over:  sec
        rts

getb:   lda ACIA
        lsr a
        bcc getb
        lda ACIADAT
        rts

; The write: the gate low from just after the index to the next one.
_trk_write:
        lda #PB_OUT & $FC       ; head down, write and erase on
        sta FLOPOT
        ldx #8                  ; 10 ms, as OS-65D leaves before the header
        jsr quiet
        lda #$43
        jsr putb
        lda #$57
        jsr putb
        lda _trk_bcd
        jsr putb
        lda #$58
        jsr putb
        ldx #0
        stx target
@sect:  ldx target
        cpx _trk_count
        beq @tail
        lda #$76
        jsr putb
        lda _trk_secs,x
        jsr putb
        lda _trk_lens,x
        sta count
        jsr putb
        inc target
        ldy #0
@byte:  lda ACIA
        and #$02
        beq @byte
        lda (_trk_dest),y
        sta ACIADAT
        iny
        bne @byte
        jsr fold
        inc _trk_dest+1
        dec count
        bne @byte
        lda #$47
        jsr putb
        lda #$53
        jsr putb
        jmp @sect
@tail:  lda FLOPIN              ; to the index
        bmi @tail
        lda #PB_OUT             ; the write off, the head still down
        sta FLOPOT
        lda #0
        tax
        rts

; A to the disk, when the ACIA has room. Keeps A, X and Y.
putb:   pha
@full:  lda ACIA
        and #$02
        beq @full
        pla
        sta ACIADAT
        rts

; delay's time with nothing else run
quiet:  ldy #$F8
@inner: dey
        bne @inner
        dex
        bne quiet
        jmp fold
