;
; Where the CCP starts FT.COM, at 100H: before the program clears its
; variables, is there memory for them? They end well past the end of the
; file, so the CCP cannot tell, and on a CP/M that is too small clearing
; them would wipe the BDOS and the BIOS. The BDOS's entry, the word at
; 0006H, is where a program's memory ends.
;
; NEED is the program's variables, the least mem.c makes do with (MEM_MIN)
; and the stack (MEM_STACK). tools/h89/mkcpm.py checks it against the
; smallest CP/M the program is to run on.
;
; This is only in memory until the first overlay is loaded over it.
;
        SECTION code_guard
        EXTERN  __BSS_END_tail
        EXTERN  _ovl_home

        defc    NEED = __BSS_END_tail + MEM_MIN + MEM_STACK
        defc    BDOS = 5
        defc    BDOS64 = 0xE006         ; the BDOS's entry in a 64K Heath CP/M
        PUBLIC  STACK_ROOM
        defc    STACK_ROOM = MEM_STACK  ; (for the map)
        defc    ROUND = 0x10000 - BDOS64 + 0x3FF
        defc    PAINT = 0xA5

start:
        ld      hl, (BDOS + 1)
        ld      de, NEED
        or      a
        sbc     hl, de
        jr      c, small

; Which drive did the program come from? CP/M does not say, but the CCP
; still has the command line, 8 past its start, and that is 1600H under
; the BIOS: "B:FT" was typed for another drive than the current one. Only
; a hint: ovl.c looks elsewhere too.
        ld      hl, (1)                 ; the BIOS's second entry
        ld      de, 0x10000 - 3 - 0x1600 + 8
        add     hl, de
        ld      b, 16
blank:
        ld      a, (hl)
        inc     hl
        cp      ' '
        jr      nz, letter
        djnz    blank
letter:
        ld      c, a
        ld      a, (hl)
        cp      ':'
        jr      nz, paint
        ld      a, c
        and     0x5F
        sub     'A' - 1                 ; 1 for A:, as in an FCB
        jr      c, paint
        cp      17
        jr      nc, paint
        ld      (_ovl_home), a

; the stack's room painted, for tools/h89/h89sim.py to see how much was used
paint:
        ld      hl, (BDOS + 1)
        ld      bc, MEM_STACK
paint_next:
        dec     hl
        ld      (hl), PAINT
        dec     bc
        ld      a, b
        or      c
        jr      nz, paint_next
        jp      OVL_WIN + OVL_SIZE      ; z88dk's start-up code

small:
        ld      a, (NEED + ROUND) / 0x400
        ld      b, '0' - 1
tens:
        inc     b
        sub     10
        jr      nc, tens
        add     a, '0' + 10
        ld      (digits + 1), a
        ld      a, b
        ld      (digits), a
        ld      de, sorry
        ld      c, 9
        call    BDOS
        jp      0

sorry:  defm    "Not enough memory: FT needs a "
digits: defm    "00K CP/M, or a bigger one with FNDISK", 13, 10
        defm    "or the like loaded.", 13, 10, "$"

; the memory after the program's variables, for mem.c
        SECTION rodata_user
        PUBLIC  _mem_base
_mem_base:
        defw    __BSS_END_tail
