; stack.s -- cc65's C stack, moved below the program.
;
;   void stack_low(void)
;       The C stack's top to $1000: it grows down over $0F00-$0FFF
;       (ft.cfg keeps LOWBSS under $0F00; Gmail has seen it 56 bytes
;       deep), instead of taking bytes of MAIN, where every byte is
;       want them. sys_init calls it
;       first of all, before anything has been put on the stack: main
;       takes no arguments and, built -Cl, keeps its locals static.

        .export _stack_low
        .importzp c_sp

STACK_TOP = $1000

_stack_low:
        lda #<STACK_TOP
        sta c_sp
        lda #>STACK_TOP
        sta c_sp+1
        rts
