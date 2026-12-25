; p_test.inc -- the rigs' offline scenes (a TEST build: main.inc TSTART;
; tools/arcsim "test SCENE ARG"). Scene TESTHK+2:
;   1   the picture: bytes of a scene as a rig pokes them (UDC, which no
;       sprite uses here): UDC+0 their number, or $FF: a new one begins
;       (UDC+1 its sv); 0 when taken (tools/arcsim/scenecheck.py)

        BCTA,UN TSCENE          ; E_ENTER

TSCENE: FARPG   PG_WRD,E_SCREEN ; the hole's screen
        STRA,R0 UDC
TS1:    ZBSR    *ZFRAME
        LODA,R0 UDC
        BCTR,EQ TS1
        COMI,R0 $FF
        BCFR,EQ TS2
        LODA,R2 UDC+1
        FARPG   PG_PIC,E_NEW
        BCTR,UN TS4
TS2:    LODI,R3 1
TS3:    STRA,R3 UDC+63
        LODA,R0 UDC,R3
        STRZ    R2
        FARPG   PG_PIC,E_BYTE
        LODA,R3 UDC+63
        LODA,R0 UDC
        COMZ    R3
        BCTR,EQ TS4
        ADDI,R3 1
        BCTR,UN TS3
TS4:    EORZ    R0
        STRA,R0 UDC
        BCTR,UN TS1
