;
; The AppleSingle header in front of FT.SYSTEM, as cc65 makes it, but with
; the overlays that follow the program counted in the file's length.
;
        .import __MAIN_START__, __MAIN_LAST__, __FILETYPE__
        .import __OVERLAY1_SIZE__, __OVERLAY2_SIZE__, __OVERLAY3_SIZE__
        .import __OVERLAY4_SIZE__, __OVERLAY5_SIZE__

LENGTH = __MAIN_LAST__ - __MAIN_START__ + __OVERLAY1_SIZE__ + __OVERLAY2_SIZE__ + __OVERLAY3_SIZE__ + __OVERLAY4_SIZE__ + __OVERLAY5_SIZE__

        .segment "EXEHDR"

        .byte   $00, $05, $16, $00      ; AppleSingle
        .byte   $00, $02, $00, $00      ; version
        .res    16
        .byte   0, 2                    ; two entries
        .byte   0, 0, 0, 1              ; 1: the data fork
        .byte   0, 0, 0, 58             ;    at 58
        .byte   0, 0
        .dbyt   LENGTH
        .byte   0, 0, 0, 11             ; 11: ProDOS file information
        .byte   0, 0, 0, 50             ;    at 50
        .byte   0, 0, 0, 8
        .byte   0, %11000011            ; access: destroy, rename, write, read
        .byte   0, <__FILETYPE__        ; type: SYS
        .byte   0, 0
        .dbyt   __MAIN_START__          ; auxiliary type: where it loads
