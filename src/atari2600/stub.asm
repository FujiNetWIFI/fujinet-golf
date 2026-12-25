; stub.asm -- a bank with nothing in it (bank 14 of a build that is no
; TEST): if it is ever entered, start over.
        CPU     6502
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "gdefs.inc"
        INCLUDE "tail.inc"
        ORG     $1000
        lda     #ENCOLD
        sta     MENT
        lda     #BKBOOT
        jmp     MGOTO
DSTART:
        END
