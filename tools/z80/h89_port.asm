;
; h89_port.asm -- the H89 card's port, for fujinet-lib built with zsdcc:
; the lib's bus/h89/portio.c and port_slip.c (and the checksum of
; bus/fujiversal) in assembly, with the same names and behavior.
;
; Why: zsdcc reads the 2 ms tick counter a byte at a time when it notes a
; wait's start. A tick between the two bytes, as the low one wraps, gives a
; start 255 ticks in the future, the wait is over before it began, and the
; reply is cut short: a read "fails" every 20 seconds or so. Here the
; counter is read by one instruction. And a byte costs about 170 cycles in
; place of 1400, so a file moves several times faster.
;
; The 82C55 is in mode 2: port A both ways, its handshake on port C.
; HDOS keeps the tick counter at 201BH, Heath's CP/M at 000BH (-DHDOS).
;
        SECTION code_user
        PUBLIC  _port_init
        PUBLIC  _port_drain
        PUBLIC  _port_getc_timeout
        PUBLIC  _port_putc
        PUBLIC  _port_putbuf_slip
        PUBLIC  _port_getbuf_slip_dual
        PUBLIC  _fuji_calc_checksum

        defc    PORTA = 0xD0
        defc    PORTC = 0xD2
        defc    PCTRL = 0xD3
        defc    IBF = 0x20              ; port C: a byte from the card waits
        defc    MODE = 0xC2             ; active, port A in mode 2, port B an input

IFDEF HDOS
        defc    TICKS = 0x201B
ELSE
        defc    TICKS = 0x000B
ENDIF

        defc    SLIP_END = 0xC0
        defc    SLIP_ESC = 0xDB
        defc    SLIP_ESC_END = 0xDC
        defc    SLIP_ESC_ESC = 0xDD
        defc    SYNC_MAX = 4096         ; bytes passed over looking for a frame's start
        defc    DRAIN_MAX = 1024

; void port_init(void)
_port_init:
        ld      a, MODE
        out     (PCTRL), a
        in      a, (PORTA)
        ret

; void port_drain(void): what waits is thrown away. (No card: port C
; floats high and a byte always "waits", so this stops on a count.)
_port_drain:
        ld      bc, DRAIN_MAX
drain_next:
        in      a, (PORTC)
        and     IBF
        ret     z
        in      a, (PORTA)
        dec     bc
        ld      a, b
        or      c
        jr      nz, drain_next
        ret

; int port_getc_timeout(uint16_t timeout): a byte, or -1 after timeout ticks
_port_getc_timeout:
        pop     bc
        pop     hl
        push    hl
        push    bc
        ld      (limit), hl
        call    get_byte
        ld      l, a
        ld      h, 0
        ret     nc
        ld      hl, -1
        ret

; A byte from the card in A; carry set when none came in (limit) ticks,
; under 32768. Keeps BC and DE.
get_byte:
        in      a, (PORTC)
        and     IBF
        jr      nz, get_now
        push    de
        ld      hl, (TICKS)
        ld      de, (limit)
        add     hl, de
        ex      de, hl                  ; DE: the tick to give up at
get_wait:
        in      a, (PORTC)
        and     IBF
        jr      nz, get_came
        ld      hl, (TICKS)
        or      a
        sbc     hl, de
        jp      m, get_wait
        pop     de
        scf
        ret
get_came:
        pop     de
get_now:
        in      a, (PORTA)
        or      a                       ; (carry clear)
        ret

; void port_putc(uint8_t c)
_port_putc:
        ld      hl, 2
        add     hl, sp
        ld      a, (hl)
; A to the card, once the byte before it has been taken. Keeps all but flags.
put_byte:
        push    af
put_wait:
        in      a, (PORTC)
        rlca                            ; /OBF: high when the card has taken it
        jr      nc, put_wait
        pop     af
        out     (PORTA), a
        ret

; uint16_t port_putbuf_slip(const void *buf, uint16_t len): the bytes sent
_port_putbuf_slip:
        ld      hl, 2
        add     hl, sp
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        ld      hl, 0
put_next:
        ld      a, b
        or      c
        ret     z
        ld      a, (de)
        cp      SLIP_END
        jr      nz, put_plain
        ld      a, SLIP_ESC
        call    put_byte
        inc     hl
        ld      a, SLIP_ESC_END
        jr      put_one
put_plain:
        cp      SLIP_ESC
        jr      nz, put_one
        call    put_byte
        inc     hl
        ld      a, SLIP_ESC_ESC
put_one:
        call    put_byte
        inc     hl
        inc     de
        dec     bc
        jr      put_next

; uint16_t port_getbuf_slip_dual(void *hdr, uint16_t hdr_len,
;                                void *data, uint16_t data_len, uint16_t timeout)
; A frame, unescaped, into hdr and then data; the bytes stored. Whatever
; comes before the frame's first END is passed over; the frame ends at the
; next END, at a timeout, or when both are full.
_port_getbuf_slip_dual:
        push    ix
        ld      ix, 0
        add     ix, sp
        ld      l, (ix+12)
        ld      h, (ix+13)
        ld      (limit), hl
        exx
        ld      hl, 0                   ; HL': the bytes stored
        exx
        ld      e, (ix+4)
        ld      d, (ix+5)               ; DE: where the next byte goes
        ld      c, (ix+6)
        ld      b, (ix+7)               ; BC: room left there
        ld      a, b
        or      c
        call    z, to_data
        jr      z, get_done             ; nowhere to put anything

        ld      hl, SYNC_MAX
        ld      (skips), hl
sync:
        call    get_byte
        jr      c, get_done
        cp      SLIP_END
        jr      z, synced
        ld      hl, (skips)
        dec     hl
        ld      (skips), hl
        ld      a, h
        or      l
        jr      nz, sync
        jr      get_done
synced:
        call    get_byte
        jr      c, get_done
        cp      SLIP_END
        jr      z, synced
body:
        cp      SLIP_ESC
        jr      nz, store
        call    get_byte
        jr      c, get_done
        cp      SLIP_ESC_END
        jr      nz, not_end
        ld      a, SLIP_END
        jr      store
not_end:
        cp      SLIP_ESC_ESC
        jr      nz, store
        ld      a, SLIP_ESC
store:
        ld      (de), a
        inc     de
        exx
        inc     hl
        exx
        dec     bc
        ld      a, b
        or      c
        call    z, to_data
        jr      z, get_done             ; both full
        call    get_byte
        jr      c, get_done
        cp      SLIP_END
        jr      nz, body
get_done:
        exx
        push    hl
        exx
        pop     hl
        pop     ix
        ret

; On to the data buffer, once: DE and BC are its start and size, and Z is
; set when there is none (or it has been used).
to_data:
        ld      c, (ix+10)
        ld      b, (ix+11)
        ld      e, (ix+8)
        ld      d, (ix+9)
        xor     a
        ld      (ix+10), a
        ld      (ix+11), a
        ld      a, b
        or      c
        ret

; uint16_t fuji_calc_checksum(const void *ptr, uint16_t len, uint16_t seed)
; The sum of the bytes, each carry added back in.
_fuji_calc_checksum:
        ld      hl, 2
        add     hl, sp
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        inc     hl
        ld      a, (hl)
        ex      de, hl                  ; HL: the bytes; E: the sum so far
        ld      e, a
sum_next:
        ld      a, b
        or      c
        jr      z, sum_done
        ld      a, e
        add     a, (hl)
        adc     a, 0
        ld      e, a
        inc     hl
        dec     bc
        jr      sum_next
sum_done:
        ld      l, e
        ld      h, 0
        ret

        SECTION bss_user
limit:  defs    2                       ; ticks a byte is waited for
skips:  defs    2
