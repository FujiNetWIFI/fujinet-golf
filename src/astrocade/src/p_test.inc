; p_test.inc -- the rigs' offline scenes (src/test.c). At start-up a rig
; pokes TESTHK (the main loop waits 20 frames for it): 5AH in [0], the
; scene in [2], its argument in [3]; we answer A5H in [0]. Scenes:
;   1-5  the fixture's scene of that number (fixture.inc, from astrogen
;        -fixture) through the decoder, a few bytes at a time as the link
;        would bring them; then, by the argument: 0 nothing more; 1 the
;        things on it as the game places a hole (the golfer at address on
;        a view, the aim mark, the ball); 2 the gauge up, filled to
;        FXGAUGE with its mark at FXMARK, the golfer half way back; 3 as
;        1, then the gauge up, drawn again fuller, and down (what 1
;        leaves); 4 as 2 by way of a fuller gauge (what 2 leaves).
;        TESTHK+3 = 99 when it is done (tools/astrosim/refcheck.py holds
;        the screen, the bands' table and MAME's frame to the server's)

        JP      TSTART          ; E_ENTER (never comes back)
        RET                     ; E_STATE
        NOP
        NOP
        RET                     ; E_TICK
        NOP
        NOP

TSTART: CALL    PLAYUP
        XOR     A
        LD      (SHSEAT),A
        LD      A,(TESTHK+3)
        LD      (TMP1),A
        GOPAGE  PG_NET,E_VNEW
        LD      A,(TESTHK+2)    ; the scene: 1 to FXSCENES
        DEC     A
        CP      FXSCENES
        JR      C,TST1
        XOR     A
TST1:   ADD     A,A
        LD      E,A
        LD      D,0
        LD      HL,FXLENS
        ADD     HL,DE
        LD      C,(HL)
        INC     HL
        LD      B,(HL)          ; BC = its bytes
        LD      HL,FXTAB
        ADD     HL,DE
        LD      A,(HL)
        INC     HL
        LD      H,(HL)
        LD      L,A             ; HL = the scene
TST2:   LD      A,B             ; 23 bytes at a time (a page may not be
        OR      A               ;  handed a pointer into another: WORK)
        JR      NZ,TST3
        LD      A,C
        OR      A
        JR      Z,TST5
        CP      23
        JR      C,TST4
TST3:   LD      A,23
TST4:   PUSH    HL
        PUSH    BC
        LD      C,A
        LD      B,0
        PUSH    BC
        LD      DE,WORK
        LDIR
        POP     BC
        LD      B,C
        LD      DE,WORK
        PUSH    BC
        GOPAGE  PG_NET,E_VFEED
        CALL    FRAME           ; (a frame between: the picture is seen arriving)
        POP     DE              ; E = the bytes fed
        POP     BC
        POP     HL
        LD      D,0
        ADD     HL,DE
        LD      A,C
        SUB     E
        LD      C,A
        LD      A,B
        SBC     A,0
        LD      B,A
        JR      TST2
TST5:   LD      A,(TMP1)        ; the things
        OR      A
        JP      Z,TST9
        LD      A,(VHDR+SN_KIND)
        CP      SK_MAP
        JP      Z,TST9
        LD      HL,(VHDR+SN_BALLX)
        LD      A,H
        AND     L
        INC     A
        JR      Z,TST7          ; (no ball on it)
        LD      A,L
        LD      (BLX),A
        LD      A,(VHDR+SN_BALLY)
        LD      (BLY),A
        LD      A,2
        LD      (BLON),A
        LD      A,(VHDR+SN_KIND)
        CP      SK_VIEW
        JR      NZ,TST7
        LD      A,(BLX)         ; the golfer beside it
        SUB     GOLFDX
        JR      NC,TST5A
        XOR     A
TST5A:  LD      (GFX),A
        LD      A,(BLY)
        SUB     GOLFDY
        JR      NC,TST5B
        XOR     A
TST5B:  LD      (GFY),A
        LD      A,(TMP1)        ; (half way back with the gauge: 2 and 4)
        CPL
        AND     1
        LD      (GFPOSE),A
        LD      A,1
        LD      (GFON),A
TST7:   LD      A,(TMP1)
        RRCA
        JR      NC,TST8
        LD      HL,(VHDR+SN_AIMX) ; the aim mark: quarter pixels
        SRL     H
        RR      L
        SRL     H
        RR      L
        LD      A,L
        LD      (AMX),A
        LD      A,(VHDR+SN_AIMROW)
        LD      (AMY),A
        LD      A,1
        LD      (AMON),A
        GOPAGE  PG_VIEW,E_TON
        LD      A,(TMP1)
        CP      3
        JR      NZ,TST9
        LD      BC,20*256
        GOPAGE  PG_VIEW,E_GUP
        CALL    FRAME
        LD      BC,FXGAUGE*256+FXMARK+GLOW+1
        GOPAGE  PG_VIEW,E_GUP
        CALL    FRAME
        GOPAGE  PG_VIEW,E_GDN
        JR      TST9
TST8:   LD      A,(TMP1)
        CP      4
        JR      NZ,TST8A
        LD      BC,GMAX*256+5
        GOPAGE  PG_VIEW,E_GUP
        CALL    FRAME
TST8A:  LD      BC,FXGAUGE*256+FXMARK+GLOW+1
        GOPAGE  PG_VIEW,E_GUP
TST9:   LD      HL,FLAGS        ; the picture shows
        SET     3,(HL)          ; FL_SHOW
        LD      A,99
        LD      (TESTHK+3),A
TST6:   CALL    FRAME
        JR      TST6

        INCLUDE "fixture.inc"
