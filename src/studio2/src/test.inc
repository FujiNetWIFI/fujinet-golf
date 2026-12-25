; test.inc -- the rigs' offline scenes (TEST builds). At the start TESTHK is
; 3C C3 for 20 frames; tools/s2sim's `test 1 SCENE WHAT` pokes TESTHK+1 = 2,
; +2 = SCENE, +3 = WHAT, then $5A, and we answer $A5. The scene (scenes.inc:
; server/cmd/s2gen) is put where the link would have put it, with its STATE
; and the catalog, and the room's loop runs with the link quiet:
;   WHAT 0  our aim    1  the drive played, once    2  the gauge rising at 60
;        3  its mark falling at 20                  4  the scorecard's data
; TSTEP counts the steps done (the rig waits for it). `test 2 ID` plays
; sound ID, `test 3 0 WHAT` the waiting room on STATE 0 (its phase changed).

; t_check: D = the scene asked for (0: none).
        RFIT    52
t_check:
        SETV    TESTHK, 3CH
        SETV    TESTHK+1, 0C3H
        LDI     20
        PLO     R9
qtc1:   GETV    TESTHK
        XRI     5AH
        BZ      qtc2
        FCALL   frame
        DEC     R9
        GLO     R9
        BNZ     qtc1
        SETV    TESTHK, 0
        LDI     0
        FRET
qtc2:   SETV    TESTHK, 0A5H
        GETV    TESTHK+1
        SMI     1
        FRET

        RFIT    108
t_scene:
        XRI     2                       ; a sound alone
        BNZ     tsc1
        GETV    TESTHK+2
        FCALL   snd_play
tsc0:   FCALL   frame
        BR      tsc0
tsc1:   SETV    FLAGS, FL_TEST
        POKEAT  CATBUF                  ; the catalog
        LDR     R8, TCAT
        LDR     R9, TCATLEN
        FCALL   t_copy
        FCALL   cat_index
        FCALL   nhello
        SETV    TXF, 0
        SETV    CATOK, 1
        SETV    NLINK, NL_LINK+NL_JOINED+NL_HEARD
        SETV    MYSEAT, 0
        FJMP    t_scene2

        RFIT    186
t_scene2:
        LDI     1                       ; its scene, its state
        FCALL   t_tab
        POKEAT  ST
        LDR     R9, O_SEATS+SEAT_REC    ; (after it all is 0)
        FCALL   t_copy
        LDI     0
        FCALL   t_tab
        POKEAT  SCN
        LDR     R9, SCN_MAX/2
        FCALL   t_copy
        SETV    SCNSV, 1
        SETV    SCNWH, 1
        SETV    PLACED, 0
        SETV    TESTEV, EV_STATE
        GETV    TESTHK+1                ; test 3: the waiting room
        XRI     4
        BNZ     tsc2
        POKEAT  ST+O_PHASE
        GETV    TESTHK+3
        PKD
        PKEND
tsc2:   FJMP    room2

; t_copy: R9 bytes from R8 into the open stream.
        RFIT    14
t_copy: LDA     R8
        PKD
        DEC     R9
        GLO     R9
        BNZ     t_copy
        GHI     R9
        BNZ     t_copy
        PKEND
        FRET

; t_tab: R8 = scene TESTHK+2's scene (D 0) or state (D 1).
        RFIT    22
t_tab:  SHL
        STR     R2
        GETV    TESTHK+2
        SHL
        SHL
        ADD
        ADI     LO(TSTAB)
        PLO     RC
        LDI     HI(TSTAB)
        ADCI    0
        PHI     RC
        LDA     RC
        PHI     R8
        LDN     RC
        PLO     R8
        FRET

; t_hook: a pass of the hole, once the picture stands: what the scene is for.
        RFIT    191
t_hook: GETV    FLAGS
        ANI     FL_TEST
        BZ      thk9
        GETV    TESTHK+1                ; (once; not the waiting room's)
        XRI     2
        BNZ     thk9
        GETV    PLACED
        BZ      thk9
        GETV    TSTEP
        BNZ     thk5
        INCV    TSTEP
        GETV    TESTHK+3
        SMI     1
        BNZ     thk2
        POKEAT  SCRIPT                  ; 1: the drive
        LDR     R8, TSCRIPT
        LDR     R9, TSCRLEN
        FCALL   t_copy
        SETV    SEGRDY, 1
        FRET
thk2:   SMI     1
        BZ      thk3
        SMI     1
        BNZ     thk9
thk3:   SETV    MODE, P_UP              ; 2, 3: the gauge at 60, 44 per cent
        SETV    LEVEL, 44
        SETV    BROWS, 60
        FCALL   aim_hide
        FCALL   gauge_up
        FCALL   hud_club
        FCALL   gauge_to
        FCALL   bar_pose
        GETV    TESTHK+3
        XRI     3
        BNZ     thk4
        SETV    MODE, P_DOWN
        LDI     20
        FCALL   gauge_mk
thk4:   FCALL   msg_row
thk4a:  FCALL   frame                   ; (and it stays)
        INCV    TSTEP
        BR      thk4a
thk5:   GETV    PLAYING                 ; the drive done: 2
        BNZ     thk9
        SETV    TSTEP, 2
thk9:   FRET
