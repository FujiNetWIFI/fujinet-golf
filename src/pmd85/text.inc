; text.inc -- the screen cleared. (The words are words.inc's.)

; CLRSCR: all of video RAM black, the hidden bytes too (words.inc keeps what
; letters there are in them). By PUSH, 512 bytes a turn: no interrupts.
CLRSCR: CALL    pmd_tick
        LD      HL,0
        ADD     HL,SP
        LD      (CSSP),HL
        LD      HL,0            ; (down from the end of memory)
        LD      C,32
CS1:    LD      SP,HL
        LD      DE,0
        LD      B,32
CS2:
        REPT    8
        PUSH    DE
        ENDR
        DEC     B
        JP      NZ,CS2
        LD      HL,0
        ADD     HL,SP
        EX      DE,HL
        LD      HL,(CSSP)
        LD      SP,HL
        PUSH    DE
        PUSH    BC
        CALL    pmd_tick
        POP     BC
        POP     HL
        DEC     C
        JP      NZ,CS1
        LD      HL,(CSSP)
        LD      SP,HL
        RET

        SECTION bss_user
CSSP:   DEFS    2
        SECTION code_user
