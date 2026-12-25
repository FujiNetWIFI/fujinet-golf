; calls.inc -- calls SCRT can't make by itself (M.U.L.E.'s clients/studio2
; calls.inc): through a register (icall).

; jmp_r9: R3 = R9 and run there; entered with SEP R8 (R8 is spent).
jmp_r9: GHI     R9
        PHI     R3
        GLO     R9
        PLO     R3
        SEP     R3

; icall (ICALL): the routine at R9, as if the caller had FCALLed it: it
; takes over icall's frame, so its FRET goes straight back.
icall:  LDR     R8, jmp_r9
        SEP     R8
