; room.inc -- the waiting room (src/room.c) on two pages: the people, 11
; lines a row, then whether we play; the course and the host's settings, ten
; rows. 9 or 7 the other page. On the people's, 4 6: play or watch. The
; host's 2 8 choose a setting, 4 6 change it, 5 plays.
;
; Page 2's rows: 0 the course, 1 its numbers and the help (small), 2-9 the
; settings. WCUR 0 is the course, 1-8 the settings.

; wt_host: D = 0 if we are the host.
        RFIT    25
wt_host:
        GETV    MYSEAT
        XRI     NONE
        BZ      wth1
        GETS    O_HOST
        STR     R2
        GETV    MYSEAT
        XOR
        FRET
wth1:   LDI     1
        FRET

        RFIT    74
wt_enter:
        SETV    WPAGE, 0
        SETV    WCUR, 0
        SETV    CSEL, 0
        SETV    CSHOW, 0
        SETV    CPICKT, 0
        SETV    CPEND, 0
        SETV    WSTART, 0
        SETV    CFIRST, 0
        SETV    CFIRST+1, 0
        FCALL   crs_ask                 ; the list of courses
        FJMP    wt_draw

; crs_ask: the page of courses from CFIRST.
crs_ask:
        SETV    CCNT, NONE
        GETV    TXF
        ORI     TX_ROOMS
        STR     RA
        FRET

; wt_state: a new state: the course it has is the one we show, once it has
;   ours.
        RFIT    110
wt_state:
        GETV    CSHOW
        BZ      wt_draw
        GETV    CPICKT
        BNZ     wt_draw
        GETV    CSEL
        FCALL   crs_at
        LDA     RB
        STR     R2
        SLD     ST+O_COURSE
        XOR
        BNZ     wt_draw
        LDN     RB
        STR     R2
        SLD     ST+O_COURSE+1
        XOR
        BNZ     wt_draw
        SETV    CSHOW, 0
wt_draw:
        HOLD1                           ; the whole page
        FCALL   scr_wipe
        SETV    WROW, 0
wtd1:   FCALL   in_poll                 ; (this is long: the keys meanwhile)
        FCALL   wt_row
        INCV    WROW
        XRI     10
        BNZ     wtd1
        HOLD0
        FRET

; scr_wipe: the screen empty, the picture held (CLS would let it go).
        RFIT    44
scr_wipe:
        OPN     TOP_SPRHIDE
        PARS
        P       0
        P       0
        P       64
        P       120
        P       TM_CLEAR
        GOP     TOP_RECT
        FRET

; wt_row: row WROW of the page.
        RFIT    75
wt_row: FCALL   hl_new
        GETV    WPAGE
        BNZ     wtr5
        GETV    WROW
        BNZ     wtr1
        LDR     R8, s_room              ; "ROOM name"
        FCALL   hl_str
        LDR     R8, SRVTBL
        LDI     ROOM_LEN
        FCALL   hl_fld
        LDI     0
        FJMP    hl_row
wtr1:   XRI     9
        BNZ     wtr2
        FJMP    wt_foot
wtr2:   FJMP    wt_seat
wtr5:   GETV    WROW
        BZ      wtr6
        XRI     1
        BZ      wtr7
        FJMP    wt_set
wtr6:   FJMP    wt_name
wtr7:   FJMP    wt_info
s_room: DB      "ROOM ", 0

; wt_seat: seat WROW - 1: its number, name, HOST; ours lit.
        RFIT    159
wt_seat:
        GETV    WROW
        ADI     '0'
        FCALL   hl_ch
        LDI     ' '
        FCALL   hl_ch
        GETV    WROW
        SMI     1
        FCALL   seat_rec
        GLO     R8
        ADI     S_FLAGS
        PLO     R8
        LDN     R8
        ANI     SF_USED
        BNZ     wts1
        FCALL   free_seat               ; the last empty row: who is watching
        STR     R2
        GETV    WROW
        SMI     1
        XOR
        BNZ     wts0
        LDI     1
        FCALL   tx_ptr
        LDN     R8
        BZ      wts0
        LDI     1
        FCALL   tx_row
wts0:   GETV    WROW
        FJMP    hl_row11
wts1:   GLO     RB
        PLO     R8
        GETV    HX
        PUTV    T0
        LDI     NAME_LEN
        FCALL   hl_fld
        GETV    WROW
        SMI     1
        STR     R2
        GETS    O_HOST
        XOR
        BNZ     wts2
        LDR     R8, s_host
        GETV    HX                      ; (HOST at the right)
        PUTV    T0
        FCALL   hl_str
        GETV    T0
        FCALL   hl_right
wts2:   GETV    WROW
        FCALL   hl_row11
        GETV    WROW
        SMI     1
        STR     R2
        GETV    MYSEAT
        XOR
        BNZ     wts9
        GETV    WROW
        FJMP    hl_inv11
wts9:   FRET
s_host: DB      "HOST", 0

; wt_foot: under the people: whether we play, and how to change it (the bar
;   is on it: 4 6); the start; the keys; who is watching.
        RFIT    204
wt_foot:
        FCALL   hl_new
        LDR     R8, s_youw
        GETV    MYSEAT
        XRI     NONE
        BZ      wtl1
        LDR     R8, s_youp
wtl1:   FCALL   hl_str
        LDI     101
        FCALL   hl_small
        PARS
        P       0
        P       100
        P       64
        P       7
        P       TM_XOR
        GOP     TOP_RECT
        FCALL   free_seat               ; (all eight taken: the watchers go where
        XRI     NONE                    ;  "WAIT FOR HOST" is)
        BNZ     wtl3
        FCALL   wt_host
        BZ      wtl3
        LDI     1
        FCALL   tx_ptr
        LDN     R8
        BZ      wtl3
        LDI     1
        FCALL   tx_row
        LDI     108
        FCALL   hl_small
        BR      wtl4
wtl3:   LDR     R8, s_play5
        FCALL   wt_host
        BZ      wtl2
        LDR     R8, s_waith
wtl2:   LDI     108
        FCALL   wt_small
wtl4:   LDR     R8, s_page9
        LDI     115
        FJMP    wt_small

; wt_small: the string R8 small on line D.
wt_small:
        PHI     R9
        LDI     0
        PLO     R9
        SETV    TXM, TM_SET+TM_SHORT
        FJMP    txt_at16
s_youp: DB      "YOU: PLAYING 46", 0
s_youw: DB      "YOU: WATCHING 46", 0
s_play5: DB     "5 PLAY", 0
s_waith: DB     "WAIT FOR HOST", 0
s_page9: DB     "9 COURSE 0 LEAVE", 0

; free_seat: D = T3 = the last empty seat, or NONE.
        RFIT    44
free_seat:
        SETV    T3, SEATS-1
frs1:   GETV    T3
        FCALL   seat_rec
        GLO     R8
        ADI     S_FLAGS
        PLO     R8
        LDN     R8
        ANI     SF_USED
        BZ      frs3
        GETV    T3
        BZ      frs2
        SMI     1
        STR     RA
        BR      frs1
frs2:   SETV    T3, NONE
frs3:   GETV    T3
        FRET

; wt_text: words came: the people's page is drawn again if who is watching
;   is another line.
        RFIT    10
wt_text:
        GETV    WPAGE
        BNZ     wtx9
        FJMP    wt_draw
wtx9:   FRET

; seat_chg: sit down, or stand up and watch. The next STATE says if there was
;   a seat.
        RFIT    43
seat_chg:
        GETV    MYSEAT
        XRI     NONE
        BZ      sch1
        SETV    WATCHING, 1
        LDI     ACT_LEAVE
        BR      sch2
sch1:   SETV    WATCHING, 0
        LDI     ACT_SIT
sch2:   PLO     R9
        SETV    ANARG, 0
        GLO     R9
        FCALL   act_q
        SND     UI_TICK
        FRET

; wt_name: the course's name: the one being chosen, or the room's.
        RFIT    68
wt_name:
        GETV    CSHOW
        BZ      wtn1
        GETV    CSEL
        FCALL   crs_at
        GLO     RB
        ADI     2
        PLO     R8
        GHI     RB
        ADCI    0
        PHI     R8
        BR      wtn2
wtn1:   LDR     R8, ST+O_CNAME
wtn2:   LDI     COURSE_NAME
        FCALL   hl_fld
        LDI     0
        FCALL   hl_row
; wt_cur: the row's cursor, if it is the host's.
wt_cur: FCALL   wt_host
        BNZ     wtc9
        GETV    WCUR
        BZ      wtc1
        ADI     1
wtc1:   STR     R2
        GETV    WROW
        XOR
        BNZ     wtc9
        GETV    WROW
        FJMP    hl_inv
wtc9:   FRET

; wt_info: "18 HOLES  PAR 72", then the keys, or who drew it.
        RFIT    179
wt_info:
        GETV    CSHOW
        BZ      wti1
        GETV    CSEL
        FCALL   crs_at
        GLO     RB
        ADI     COURSE_REC-2
        PLO     RB
        GHI     RB
        ADCI    0
        PHI     RB
        LDA     RB
        PUTV    T2
        LDN     RB
        PUTV    T3
        BR      wti2
wti1:   GETS    O_CHOLES
        PUTV    T2
        GETS    O_CPAR
        PUTV    T3
wti2:   GETV    T2
        FCALL   hl_byte
        LDR     R8, s_holes
        FCALL   hl_str
        LDR     R8, s_cpar
        GETV    HX
        PUTV    T0
        FCALL   hl_str
        GETV    T3
        FCALL   hl_byte
        GETV    T0
        FCALL   hl_right
        LDI     12
        PHI     R9
        LDI     0
        PLO     R9
        FCALL   hl_at
        LDR     R8, s_change
        FCALL   wt_host
        BZ      wti3
        LDR     R8, s_back9
wti3:   LDI     18
        FJMP    wt_small
s_holes: DB     " HOLES", 0
s_cpar: DB      "PAR ", 0
s_change: DB    "46 CHANGE 5 PLAY", 0
s_back9: DB     "9 BACK", 0

; wt_set: setting WROW - 2: its label, its value; a label too long loses its
;   first word.
        RFIT    130
wt_set: GETV    WROW
        SMI     2
        FCALL   cat_vals                ; its choice
        GETV    WROW
        SMI     2
        ADI     LO(ST+O_SET)
        PLO     RB
        LDI     HI(ST+O_SET)
        ADCI    0
        PHI     RB
        LDN     RB
        PLO     R9
        FCALL   cat_nth
        GLO     R8                      ; (T1-T2: the choice)
        PUTV    T1
        GHI     R8
        PUTV    T2
        LDN     R8
        PUTV    T3
        GETV    WROW
        SMI     2
        FCALL   cat_set
        LDN     R8                      ; label + 1 + choice > 16?
        STR     R2
        GETV    T3
        ADD
        SMI     16
        LDA     R8
        PLO     RC
        BNF     wte2
wte1:   GLO     RC                      ; past its first space
        BZ      wte2
        DEC     RC
        LDA     R8
        XRI     ' '
        BNZ     wte1
wte2:   GLO     RC
        BZ      wte3
        DEC     RC
        LDA     R8
        FCALL   hl_ch
        BR      wte2
wte3:   GETV    HX
        PUTV    T0
        GETV    T1
        PLO     R8
        GETV    T2
        PHI     R8
        FCALL   hl_lp
        GETV    T0
        FCALL   hl_right
        GETV    WROW
        FCALL   hl_row
        FJMP    wt_cur

; wt_again: row D of the page, drawn over what is there.
        RFIT    9
wt_again:
        PUTV    WROW
        FJMP    wt_row

; ---------------------------------------------------------------------------
; wt_pass -- a pass of the waiting room.
; ---------------------------------------------------------------------------
        RFIT    203
wt_pass:
        KEYP    9                       ; the other page
        BNZ     wtp0
        KEYP    7
        BZ      wtp1
wtp0:   GETV    WPAGE
        XRI     1
        STR     RA
        SND     UI_TICK
        SETV    KEV, NONE
        FJMP    wt_draw
wtp1:   GETV    WPAGE                   ; the people's page: 4 6, play or watch
        BNZ     wtp1h
        KEYP    4
        BNZ     wtp1c
        KEYP    6
        BZ      wtp1h
wtp1c:  FJMP    seat_chg
wtp1h:  FCALL   wt_host
        BZ      wtp2
        FRET
wtp2:   FCALL   crs_came
        FCALL   crs_time
        GETV    WSTART                  ; the round starts once the course and
        BZ      wtp3                    ;  the settings have gone
        GETV    TXF
        ANI     TX_ACT
        BNZ     wtp3
        SETV    WSTART, 0
        SETV    ANARG, 0
        LDI     ACT_START
        FCALL   act_q
wtp3:   FCALL   key_take
        PLO     RC
        XRI     5
        BNZ     wtp4
        SETV    WSTART, 1
        GETV    CPICKT                  ; (a course not asked for yet: now)
        BZ      wtp3a
        SETV    CPICKT, 1
wtp3a:  SND     UI_GO
        FRET
wtp4:   GETV    WPAGE
        BNZ     wtp5
        FRET
wtp5:   GLO     RC
        XRI     2
        BNZ     wtp6
        GETV    WCUR
        BZ      wtp9
        SMI     1
        FJMP    wt_move
wtp6:   GLO     RC
        XRI     8
        BNZ     wtp7
        GETV    WCUR
        XRI     N_SETTINGS
        BZ      wtp9
        GETV    WCUR
        ADI     1
        FJMP    wt_move
wtp7:   GLO     RC
        XRI     4
        BNZ     wtp8
        LDI     0
        FJMP    wt_chg
wtp8:   GLO     RC
        XRI     6
        BNZ     wtp9
        LDI     1
        FJMP    wt_chg
wtp9:   FRET

; wt_move: the cursor to line D: two rows turned over.
        RFIT    39
wt_move:
        PUTV    T0
        GETV    WCUR
        FCALL   wt_flip
        GETV    T0
        PUTV    WCUR
        FCALL   wt_flip
        SND     UI_TICK
        FRET
wt_flip:                                ; line D's row inverted
        BZ      wtf1
        ADI     1
wtf1:   FJMP    hl_inv

; wt_chg: the cursor's line changed, D 0 the one before, 1 the next.
        RFIT    101
wt_chg: PUTV    T0
        GETV    WCUR
        BNZ     wtg1
        FJMP    crs_step
wtg1:   SMI     1                       ; a setting: act SET line, value
        PUTV    AARGS
        FCALL   cat_vals
        LDN     R8
        PUTV    T1
        GETV    AARGS
        ADI     LO(ST+O_SET)
        PLO     RB
        LDI     HI(ST+O_SET)
        ADCI    0
        PHI     RB
        LDN     RB
        PLO     R9
        GETV    T0
        BZ      wtg2
        INC     R9                      ; up, round to the first
        GETV    T1
        STR     R2
        GLO     R9
        SM
        BNF     wtg3
        LDI     0
        PLO     R9
        BR      wtg3
wtg2:   GLO     R9                      ; down, round to the last
        BNZ     wtg2a
        GETV    T1
        PLO     R9
wtg2a:  DEC     R9
wtg3:   GLO     R9
        PUTV    AARGS+1
        SETV    ANARG, 2
        LDI     ACT_SET
        FCALL   act_q
        SND     UI_TICK
        FRET

; crs_step: the course before or after (T0) in the list: shown at once,
;   asked for when the key rests (crs_time). Past the page's end: the next.
        RFIT    154
crs_step:
        GETV    CCNT                    ; the page isn't here
        BZ      crp9
        XRI     NONE
        BZ      crp9
        GETV    CPEND
        BNZ     crp9
        GETV    CSHOW                   ; the room's: where it is in the page
        BNZ     crp1
        FCALL   crs_find
        BNF     crp1                    ; (not here: the page's first)
        SETV    CSEL, 0
        BR      crp5
crp1:   GETV    T0
        BZ      crp3
        GETV    CSEL
        ADI     1
        STR     R2
        GETV    CCNT
        XOR
        BZ      crp2
        INCV    CSEL
        BR      crp5
crp2:   GETV    CFIRST                  ; more after the page?
        ADI     CPAGE_N
        PLO     R9
        GETV    CFIRST+1
        ADCI    0
        PHI     R9
        GETV    CTOT                    ; CTOT - (CFIRST + 8) > 0
        STR     R2
        GLO     R9
        SM
        GETV    CTOT+1
        STR     R2
        GHI     R9
        SMB
        BDF     crp9
        LDI     1
        BR      crp4
crp3:   GETV    CSEL
        BZ      crp3a
        SMI     1
        STR     RA
        BR      crp5
crp3a:  GETV    CFIRST                  ; more before it?
        SMI     CPAGE_N
        PLO     R9
        GETV    CFIRST+1
        SMBI    0
        PHI     R9
        BNF     crp9
        LDI     2
crp4:   PUTV    CPEND
        GLO     R9
        PUTV    CFIRST
        GHI     R9
        PUTV    CFIRST+1
        FJMP    crs_ask
crp5:   FJMP    crs_show
crp9:   FRET

; crs_show: the course chosen on the page's first two rows, its asking put
;   off.
        RFIT    34
crs_show:
        SETV    CSHOW, 1
        SETV    CPICKT, PICK_J
        SND     UI_TICK
        GETV    WPAGE
        BZ      crw9
        LDI     0
        FCALL   wt_again
        LDI     1
        FCALL   wt_again
crw9:   FRET

; crs_find: DF = 0 and CSEL its place if the room's course is in the page.
        RFIT    68
crs_find:
        SETV    T1, 0
crf1:   GETV    T1
        FCALL   crs_at
        LDA     RB
        STR     R2
        SLD     ST+O_COURSE
        XOR
        BNZ     crf2
        LDN     RB
        STR     R2
        SLD     ST+O_COURSE+1
        XOR
        BNZ     crf2
        GETV    T1
        PUTV    CSEL
        ADI     0                       ; (DF = 0)
        FRET
crf2:   INCV    T1
        STR     R2
        GETV    CCNT
        XOR
        BNZ     crf1
        SMI     0                       ; (DF = 1)
        FRET

; crs_came: the page asked for is whole: its first or last is chosen.
        RFIT    68
crs_came:
        GETV    CPEND
        BZ      crc9
        GETV    CCNT
        BZ      crc9
        XRI     NONE
        BZ      crc9
        XRI     NONE!CPAGE_N            ; eight, or the list's last
        BZ      crc1
        GETV    CCNT
        STR     R2
        GETV    CFIRST
        ADD
        STR     R2
        GETV    CTOT
        XOR
        BNZ     crc9
crc1:   GETV    CPEND
        XRI     1
        BZ      crc2
        GETV    CCNT
        SMI     1
crc2:   PUTV    CSEL
        SETV    CPEND, 0
        FJMP    crs_show
crc9:   FRET

; crs_time: the course chosen, asked for once the key has rested.
        RFIT    64
crs_time:
        GETV    CPICKT
        BZ      crt9
        PLO     R9
        GETV    DT
        STR     R2
        GLO     R9
        SM
        BZ      crt1
        BNF     crt1
        PUTV    CPICKT
        FRET
crt1:   SETV    CPICKT, 0
        GETV    CSEL
        FCALL   crs_at
        LDA     RB
        PUTV    AARGS
        LDN     RB
        PUTV    AARGS+1
        SETV    ANARG, 2
        LDI     ACT_COURSE
        FJMP    act_q
crt9:   FRET
