;
; The Adam's TMS9918A. While the picture is on the chip takes a byte every
; 8 us at the soonest, 29 T-states: the loops here keep to that. It has no
; interrupt on, so an address and its data are never split.
;
        SECTION code_user
        PUBLIC  _grp_draw
        PUBLIC  _vdp_reg
        PUBLIC  _vdp_fill
        PUBLIC  _vdp_names
        PUBLIC  _vdp_stat
        PUBLIC  _grp_text
        PUBLIC  _grp_vram
        PUBLIC  _grp_tint
        PUBLIC  _grp_car
        EXTERN  _font

        defc    DATA = 0xBE
        defc    CTRL = 0xBF

; HL: a VRAM address to write from
set_addr:
        ld      a, l
        out     (CTRL), a
        ld      a, h
        or      0x40
        nop
        nop
        out     (CTRL), a
        ret

; void vdp_reg(uint8_t reg, uint8_t val)
_vdp_reg:
        ld      hl, 3
        add     hl, sp
        ld      a, (hl)
        out     (CTRL), a
        dec     hl
        ld      a, (hl)
        or      0x80
        nop
        nop
        out     (CTRL), a
        ret

_vdp_stat:
        in      a, (CTRL)
        ret

; void vdp_fill(uint16_t addr, uint8_t val, uint16_t len)
_vdp_fill:
        ld      hl, 2
        add     hl, sp
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      a, (hl)                 ; val
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        ex      de, hl
        ld      e, a
        call    set_addr
fill:   ld      a, e
        out     (DATA), a
        dec     bc
        ld      a, b
        or      c
        jp      nz, fill                ; 39 T a byte
        ret

; void vdp_names(uint16_t addr)
_vdp_names:
        ld      hl, 2
        add     hl, sp
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a
        call    set_addr
        ld      bc, 0x0003
name:   ld      a, b
        out     (DATA), a
        nop
        inc     b
        jp      nz, name                ; 33 T
        dec     c
        jr      nz, name
        ret

; void grp_draw(void): four 6-pixel letters into three bytes a line, eight
; lines, and the three bytes' colors
_grp_draw:
        push    ix
        ld      hl, (_grp_text)
        ld      de, shape
        ld      b, 4
fetch:  push    bc
        ld      a, (hl)
        inc     hl
        push    hl
        sub     0x20
        ld      l, a
        ld      h, 0
        add     hl, hl
        add     hl, hl
        add     hl, hl
        ld      bc, _font
        add     hl, bc
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        pop     hl
        pop     bc
        djnz    fetch

        ld      a, (_grp_car)           ; the caret: that letter inside out
        cp      4
        jr      nc, blend
        add     a, a
        add     a, a
        add     a, a
        ld      l, a
        ld      h, 0
        ld      de, shape
        add     hl, de
        ld      b, 8
flip:   ld      a, (hl)
        xor     0xFC
        ld      (hl), a
        inc     hl
        djnz    flip

blend:  ld      ix, shape
        ld      b, 8
line:   ld      a, (ix+8)               ; 1st byte: letter 0, two pixels of 1
        rlca
        rlca
        ld      c, a
        and     0x03
        or      (ix+0)
        ld      (ix+32), a
        ld      a, c                    ; 2nd: the rest of 1, four pixels of 2
        and     0xF0
        ld      c, a
        ld      a, (ix+16)
        rrca
        rrca
        rrca
        rrca
        ld      e, a
        and     0x0F
        or      c
        ld      (ix+40), a
        ld      a, e                    ; 3rd: the rest of 2, letter 3
        and     0xC0
        ld      c, a
        ld      a, (ix+24)
        rrca
        rrca
        and     0x3F
        or      c
        ld      (ix+48), a
        inc     ix
        djnz    line

        ld      hl, (_grp_vram)
        call    set_addr
        ld      hl, shape + 32
        ld      b, 24
        ld      c, DATA
send:   outi
        nop
        jp      nz, send                ; 30 T
        ld      hl, (_grp_vram)
        set     5, h                    ; the colors are 2000H on
        call    set_addr
        ld      hl, _grp_tint
        ld      c, 3
tint:   ld      a, (hl)
        inc     hl
        ld      b, 8
tint8:  out     (DATA), a
        nop
        nop
        djnz    tint8                   ; 32 T
        dec     c
        jr      nz, tint
        pop     ix
        ret

        SECTION bss_user
_grp_text:      defs    2
_grp_vram:      defs    2
_grp_tint:      defs    3
_grp_car:       defs    1
shape:          defs    56              ; four letters, then the three bytes, 8 lines of each
