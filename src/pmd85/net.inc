; net.inc -- the link (docs/PROTOCOL.md): a step a pass that never waits for
; the server. src/net.c's logic, on FujiBlast's DriveWire exchanges (dw.inc).
;
; What we send is put in OBUF as whole frames (SEND) and goes out in the next
; step's WRITE. Then a STATUS says what is waiting, a READ fetches it (RD_MAX
; at the most: the server never has more out), and it is decoded: a frame is
; gathered in FBUF (its COBS undone) and looked at only when its sums are
; right. What was lost is asked for again (NRESYNC).
;
; The STATE is built in STG and becomes ST at a commit. The SCENE's bytes go
; to the picture's decoder (view.inc), which keeps them; with a screen of
; words up they are only kept.
;
; A frame that the screens act on alone (a script whole, an error) ends the
; step: what follows may be for what comes after it.
;
; The clocks count frames (50 a second), DT a step.

PING_EVERY EQU  250             ; frames between keepalives (each is answered)
DEAD_AFTER EQU  750             ; frames without a frame: the link is gone
ASK_AGAIN  EQU  50              ; HELLO, our D, an action unanswered: again
RESYNC_GAP EQU  25              ; frames between RESYNCs
ANSWER     EQU  125             ; frames a RESYNC's STATE or a scene's next piece may take
QUIET_SAY  EQU  50              ; frames of silence before a quiet credit
POLL_EVERY EQU  2               ; frames between STATUSes,
POLL_PLAY  EQU  8               ;  while a shot is played
RD_MAX     EQU  192
CAT_MAX    EQU  768
SCRIPT_BUF EQU  512             ; (caps_pmd85.go's Buf)
TEXT_W     EQU  48
CRS_PAGE   EQU  8
MAX_ROOMS  EQU  8
OB_MAX     EQU  250             ; (a WRITE's length is a byte)
NONE       EQU  0FFH

NL_LINK   EQU   1               ; NLINK: the socket is open
NL_JOINED EQU   2               ;  HELLO sent: in a room
NL_HEARD  EQU   4               ;  a STATE came since
EV_STATE  EQU   1               ; NEVT: what the step brought
EV_ERROR  EQU   2
EV_LOST   EQU   4
EV_TEXT   EQU   8
EV_SCRIPT EQU   10H

; ---- entries ------------------------------------------------------------------------
; NINIT: a fresh link: the counters, the decoder, nothing out or owed.
NINIT:  LD      HL,NET0
        LD      BC,NET2-NET0
        CALL    ZERO
        LD      HL,FBUF
        LD      (FBP),HL
        LD      A,0FFH
        LD      (ROOMN),A
        LD      (CN),A
        RET

; NHELLO: into the room: everything a room holds or owes forgotten, HELLO.
NHELLO: LD      HL,NET1
        LD      BC,NET2-NET1
        CALL    ZERO
        LD      HL,ST
        LD      BC,2*STATE_LEN  ; (and STG)
        CALL    ZERO
        LD      HL,CATP         ; (no catalog: its lists are empty)
        LD      BC,CATALOG+CAT_MAX-CATP
        CALL    ZERO
        LD      A,0FFH
        LD      (CN),A
        LD      (MYSEAT),A
        LD      (ST+O_SEAT),A
        LD      A,(NLINK)
        AND     NL_LINK
        OR      NL_JOINED
        LD      (NLINK),A
; HELLO: version, flags, the room, our name, this machine
SHELLO: LD      DE,RAWBUF+1
        LD      A,PROTO_VERSION
        LD      (DE),A
        INC     DE
        LD      A,(WATCHING)
        LD      (DE),A
        INC     DE
        LD      HL,SRVTBL
        LD      BC,ROOM_LEN
        CALL    COPY
        LD      HL,MYNAME
        LD      BC,NAME_LEN
        CALL    COPY
        LD      HL,HELLO1
        LD      BC,HELLO_LEN_TXT-H_W
        CALL    COPY
        LD      A,SC_HELLO
        JP      SEND
HELLO1: DW      PIC_W           ; the picture, a dot's shape, frames a second
        DB      PIC_H,PIC_PAR,50
        DB      FAM_CELL,6,2,0
        DW      0
        DW      SCRIPT_BUF
        DB      CAP_EXACT,PLAT_PMD85
        DW      0
        DB      TEXT_W

; NDONE: the segment is played: D, again until something comes.
NDONE:  LD      A,(SEGSID)
        LD      (DSID),A
        LD      A,(SEGNO)
        LD      (DSEG),A
        XOR     A
        LD      (SEGRDY),A
SDONE:  LD      DE,RAWBUF+1
        LD      A,(DSID)
        LD      (DE),A
        INC     DE
        LD      A,(DSEG)
        LD      (DE),A
        INC     DE
        CALL    PTAKEN
        LD      A,1
        LD      (DOWED),A
        XOR     A
        LD      (QD),A
        LD      A,SC_DONE
        JP      SEND
; the bytes taken, into a frame: and so credited
PTAKEN: LD      A,(TAKEN)
        LD      (CREDITED),A
        LD      (DE),A
        INC     DE
        RET
SCRED:  LD      DE,RAWBUF+1
        CALL    PTAKEN
        LD      A,SC_CREDIT
        JP      SEND

; NRESYNC: something was lost: the state, the scene and the script again,
; whole; no sooner than RESYNC_GAP frames after the last asking (NTICK).
NRESYNC: LD     A,1
        LD      (ROWED),A
        LD      A,(RHOLD)
        OR      A
        RET     NZ
        LD      (ROWED),A
        LD      H,A
        LD      L,A
        LD      (SEGLEN),HL
        LD      DE,RAWBUF+1
        CALL    PTAKEN
        LD      HL,(CATLEN)
        EX      DE,HL
        LD      (HL),E
        INC     HL
        LD      (HL),D
        INC     HL
        EX      DE,HL
        LD      A,RESYNC_GAP
        LD      (RHOLD),A
        LD      A,ANSWER
        LD      (QSYNC),A
        LD      HL,NRES         ; (counted, for the rigs)
        INC     (HL)
        LD      A,SC_RESYNC
        JP      SEND

; NCRS: the page of the course list from place HL asked for.
NCRS:   LD      (CFIRST),HL
        LD      A,0FFH
        LD      (CN),A
        EX      DE,HL
        LD      HL,RAWBUF+1
        LD      (HL),E
        INC     HL
        LD      (HL),D
        INC     HL
        EX      DE,HL
        LD      A,SC_COURSES
        JP      SEND

; NROOMS: the room list asked for. NBYE: we leave.
NROOMS: LD      DE,RAWBUF+1
        LD      A,SC_ROOMS
        JP      SEND
NBYE:   LD      DE,RAWBUF+1
        LD      A,SC_BYE
        JP      SEND

; ACTQ: an action: B which (ACT_*), its C arguments in AARG. It is said
; again until it is answered (the server knows it by its number). ACT0: one
; of none.
ACT0:   LD      C,0
ACTQ:   LD      HL,ASEQ
        INC     (HL)
        JP      NZ,AQ1
        INC     (HL)            ; (never 0)
AQ1:    LD      A,(HL)
        LD      HL,LACT
        LD      (HL),A
        INC     HL
        LD      (HL),B
        LD      A,C
        ADD     A,2
        LD      (LACTN),A
        LD      A,1
        LD      (NWAITA),A
SACT:   XOR     A
        LD      (QACT),A
        LD      DE,RAWBUF+1
        LD      HL,LACT
        LD      A,(LACTN)
        LD      C,A
        LD      B,0
        CALL    COPY
        LD      A,SC_ACT
; SEND: the frame in RAWBUF, type A, its payload ending at DE, put in OBUF:
; its sums, its COBS, a 0. Clobbers everything.
SEND:   LD      (RAWBUF),A
        EX      DE,HL           ; B: its length
        LD      A,L
        SUB     RAWBUF&0FFH
        LD      B,A
        LD      HL,RAWBUF
        LD      DE,0            ; E: the first sum, D: the second
SN1:    LD      A,E
        ADD     A,(HL)
        ADC     A,0             ; (mod 255, but 255 may stand for 0)
        LD      E,A
        ADD     A,D
        ADC     A,0
        LD      D,A
        INC     HL
        DEC     B
        JP      NZ,SN1
        LD      A,E
        CP      255
        JP      NZ,SN2
        XOR     A
SN2:    LD      (HL),A
        INC     HL
        LD      A,D
        CP      255
        JP      NZ,SN3
        XOR     A
SN3:    LD      (HL),A
        INC     HL
        LD      A,L
        SUB     RAWBUF&0FFH
        LD      B,A             ; B: all of it
        LD      A,(OBN)         ; room for it? (Two more: the first code, the 0)
        ADD     A,B
        RET     C
        CP      OB_MAX-2
        RET     NC              ; (no: it is said again, or not missed)
        LD      HL,OBUF
        LD      A,(OBN)
        CALL    ADDHA
        EX      DE,HL           ; DE: where it goes
        LD      HL,RAWBUF
SN4:    PUSH    DE              ; a run up to a zero, or the end: its length and one
        INC     DE
        LD      C,1
SN5:    LD      A,B
        OR      A
        JP      Z,SN6
        DEC     B
        LD      A,(HL)
        INC     HL
        OR      A
        JP      Z,SN7
        LD      (DE),A
        INC     DE
        INC     C
        JP      SN5
SN7:    EX      (SP),HL
        LD      (HL),C
        POP     HL
        JP      SN4
SN6:    POP     HL
        LD      (HL),C
        XOR     A
        LD      (DE),A
        INC     DE
        LD      HL,-OBUF
        ADD     HL,DE
        LD      A,L
        LD      (OBN),A
        RET

; ---- a step --------------------------------------------------------------------------
; NSTEP: what we have to say, what has come, the clocks. NEVT: EV_*.
NSTEP:  XOR     A
        LD      (NEVT),A
        LD      A,(NLINK)
        AND     NL_LINK
        JP      Z,NLOST
        LD      A,(DLEFT)       ; (some of the last READ is left)
        OR      A
        JP      NZ,NS1
        CALL    NXCHG
        LD      A,(NEVT)
        OR      A
        RET     NZ              ; (lost)
NS1:    LD      A,(DLEFT)
        OR      A
        CALL    NZ,DECODE
        CALL    pmd_tick
        LD      A,(NEVT)
        AND     EV_ERROR
        RET     NZ
        JP      NTICK
NLOST:  XOR     A
        LD      (NLINK),A
        LD      A,(NEVT)
        OR      EV_LOST
        LD      (NEVT),A
        RET

; NXCHG: a WRITE of OBUF; a STATUS, if it is time and nothing is known to be
; waiting; a READ of what is: DLEFT bytes in REPLY.
NXCHG:  CALL    NFLUSH
        LD      HL,(NBW)
        LD      A,H
        OR      L
        JP      NZ,XREAD
        LD      A,(PLAYING)
        OR      A
        LD      B,POLL_EVERY
        JP      Z,NX1
        LD      B,POLL_PLAY
NX1:    LD      HL,POLLT
        LD      A,(_pmd_frames)
        LD      C,A
        SUB     (HL)
        CP      B
        RET     C
        LD      (HL),C
        CALL    DWSTAT
        JP      C,XFAIL
        LD      HL,(DWR)        ; the bytes waiting, high byte first
        LD      A,H
        LD      H,L
        LD      L,A
        LD      (NBW),HL
        OR      H
        JP      NZ,XREAD
        LD      A,(DWR+2)       ; none: is it still connected?
        OR      A
        RET     NZ
        JP      NLOST
XREAD:  LD      DE,RD_MAX
        CALL    CMPHD
        JP      C,XR1
        CALL    SUBHD           ; (RD_MAX of it now)
        LD      A,E
        JP      XR2
XR1:    LD      A,L
        LD      HL,0
XR2:    LD      (NBW),HL
        LD      (DLEFT),A
        LD      B,A
        LD      C,'R'
        LD      HL,REPLY
        CALL    DWASK
        LD      HL,REPLY
        LD      (DRPOS),HL
        JP      NC,XR3
        LD      A,(DLEFT)       ; (some did not come: those that did are decoded)
        SUB     E
        LD      (DLEFT),A
        CALL    XR3
        JP      XFAIL
XR3:    LD      A,(DLEFT)       ; they are taken
        LD      HL,TAKEN
        ADD     A,(HL)
        LD      (HL),A
        RET
; an exchange went wrong: what was waiting is asked again, and everything
XFAIL:  LD      HL,0
        LD      (NBW),HL
        LD      HL,NXFAIL       ; (counted, for the rigs)
        INC     (HL)
        JP      NRESYNC
; NFLUSH: OBUF goes out.
NFLUSH: LD      A,(OBN)
        OR      A
        RET     Z
        LD      E,A
        XOR     A
        LD      (OBN),A
        LD      HL,OBUF
        CALL    DWWRITE
        RET     NC
        JP      XFAIL

; NTICK: the clocks.
NTICK:  LD      A,(TAKEN)       ; a credit every 48 bytes
        LD      HL,CREDITED
        SUB     (HL)
        CP      48
        CALL    NC,SCRED
        LD      HL,RHOLD        ; a RESYNC owed
        CALL    TDOWN
        LD      A,(HL)
        OR      A
        JP      NZ,NK1
        LD      A,(ROWED)
        OR      A
        CALL    NZ,NRESYNC
NK1:    LD      HL,QSYNC        ; a RESYNC lost
        LD      A,(HL)
        OR      A
        JP      Z,NK2
        CALL    TDOWN
        LD      A,(HL)
        OR      A
        CALL    Z,NRESYNC
NK2:    LD      HL,(QUIET)      ; nothing for very long: it is gone
        LD      A,(DT)
        CALL    ADDHA
        LD      (QUIET),HL
        LD      DE,DEAD_AFTER
        CALL    CMPHD
        JP      NC,NLOST
        LD      HL,QSAY         ; nothing for a second: a byte lost on the way was
        CALL    TUP             ;  counted by the server and not by us: say so
        CP      QUIET_SAY
        JP      C,NK3
        LD      (HL),0
        LD      DE,RAWBUF+1
        CALL    PTAKEN
        LD      A,CREDIT_QUIET
        LD      (DE),A
        INC     DE
        LD      A,SC_CREDIT
        CALL    SEND
NK3:    LD      HL,QPING
        CALL    TUP
        CP      PING_EVERY
        JP      C,NK4
        LD      (HL),0
        CALL    SCRED
        LD      DE,RAWBUF+1
        LD      A,SC_PING
        CALL    SEND
NK4:    LD      A,(NLINK)       ; HELLO again, until the first STATE
        AND     NL_JOINED|NL_HEARD
        CP      NL_JOINED
        JP      NZ,NK5
        LD      HL,QASK
        CALL    TUP
        CP      ASK_AGAIN
        RET     C
        LD      (HL),0
        JP      SHELLO
NK5:    LD      A,(NWAITA)      ; an action again
        OR      A
        JP      Z,NK6
        LD      HL,QACT
        CALL    TUP
        CP      ASK_AGAIN
        CALL    NC,SACT
NK6:    LD      A,(DOWED)       ; D again
        OR      A
        JP      Z,NK7
        LD      HL,QD
        CALL    TUP
        CP      ASK_AGAIN
        CALL    NC,SDONE
; the scene the STATE means is not here, or not all of it, and no more comes:
; a piece was lost whole
NK7:    LD      A,(ST+O_PHASE)
        CP      PH_PLAY
        JP      NZ,NK8
        LD      A,(ST+O_SV)
        OR      A
        JP      Z,NK8
        LD      HL,VSV
        CP      (HL)
        JP      NZ,NK9
        LD      A,(VALL)
        OR      A
        JP      Z,NK9
NK8:    XOR     A
        LD      (QVIEW),A
        RET
NK9:    LD      HL,QVIEW
        CALL    TUP
        CP      ANSWER
        RET     C
        LD      (HL),0
        JP      NRESYNC
; TUP: the clock at HL goes on by DT (255 at the most), A: it. TDOWN: it goes
; down, to 0.
TUP:    LD      A,(DT)
        ADD     A,(HL)
        JP      NC,TUP1
        LD      A,255
TUP1:   LD      (HL),A
        RET
TDOWN:  LD      A,(DT)
        LD      B,A
        LD      A,(HL)
        SUB     B
        JP      NC,TUP1
        XOR     A
        JP      TUP1

; ---- the decoder ---------------------------------------------------------------------
; DECODE: the READ's bytes, to their end or to a frame that ends the step.
; In the loop HL is the next, DE where it goes in FBUF, B how many are left,
; C how many of the COBS block.
DECODE: LD      HL,(FBP)
        EX      DE,HL
        LD      HL,(DRPOS)
        LD      A,(DLEFT)
        LD      B,A
        LD      A,(DCODE)
        LD      C,A
DC1:    LD      A,(HL)
        INC     HL
        OR      A
        JP      Z,DCEND
        DEC     C
        JP      M,DCCODE
        LD      (DE),A          ; a byte of it
        INC     DE
DC2:    DEC     B
        JP      NZ,DC1
        LD      (DRPOS),HL
        EX      DE,HL
        LD      (FBP),HL
        LD      A,C
        LD      (DCODE),A
        XOR     A
        LD      (DLEFT),A
        RET
DCCODE: LD      C,A             ; a block: its code less one bytes. A zero came
        DEC     C               ;  before it, unless it is the frame's first. (No
        LD      A,(DFIRST)      ;  frame is so long as to have a block of 254.)
        OR      A
        JP      Z,DCC1
        XOR     A
        LD      (DE),A
        INC     DE
DCC1:   LD      A,E             ; more than any frame has? Then it is a bad one
        SUB     FBUF&0FFH
        ADD     A,C
        JP      C,DCC2
        CP      MAX_FRAME+2
        JP      C,DCC3
DCC2:   LD      DE,FBUF
        LD      A,81H
        JP      DCC4
DCC3:   LD      A,1
DCC4:   PUSH    HL
        LD      HL,DFIRST
        OR      (HL)
        LD      (HL),A
        POP     HL
        LD      A,C             ; (the loop has no more than 127 left in a block)
        OR      A
        JP      P,DC2
        LD      C,127
        JP      DC2
DCEND:  LD      (DRPOS),HL
        DEC     B
        LD      A,B
        LD      (DLEFT),A
        LD      A,E
        SUB     FBUF&0FFH
        LD      (FLEN),A
        CALL    FREND
        LD      HL,FBUF
        LD      (FBP),HL
        XOR     A
        LD      (DCODE),A
        LD      (DFIRST),A
        CALL    pmd_tick
        LD      A,(NEVT)
        AND     EV_ERROR|EV_SCRIPT
        RET     NZ
        LD      A,(DLEFT)
        OR      A
        JP      NZ,DECODE
        RET

; FREND: a frame whole in FBUF, FLEN bytes, the last two its sums: what it is
; for. A bad one asks for everything again.
FREND:  LD      A,(DFIRST)
        OR      A
        JP      M,FRBAD
        LD      A,(FLEN)
        OR      A
        RET     Z               ; (nothing at all: what ends our first)
        SUB     2
        JP      Z,FRBAD
        JP      C,FRBAD
        LD      (FLEN),A        ; (its type and its payload)
        LD      B,A
        LD      HL,FBUF
        LD      DE,0
FR2:    LD      A,E
        ADD     A,(HL)
        ADC     A,0
        LD      E,A
        ADD     A,D
        ADC     A,0
        LD      D,A
        INC     HL
        DEC     B
        JP      NZ,FR2
        LD      A,E             ; (255 is 0)
        INC     A
        JP      NZ,FR3
        LD      E,A
FR3:    LD      A,D
        INC     A
        JP      NZ,FR4
        LD      D,A
FR4:    LD      A,(HL)
        CP      E
        JP      NZ,FRBAD
        INC     HL
        LD      A,(HL)
        CP      D
        JP      NZ,FRBAD
        LD      HL,0            ; a good one: the link is alive, our D heard
        LD      (QUIET),HL
        XOR     A
        LD      (QSAY),A
        LD      (QPING),A
        LD      (QASK),A
        LD      (DOWED),A
        LD      HL,FBUF
        LD      A,(HL)
        INC     HL              ; HL: its payload
        CP      CS_SCENE
        JP      Z,FSCENE
        CP      CS_PATCH
        JP      Z,FPATCH
        CP      CS_COMMIT
        JP      Z,FCOMM
        CP      CS_SCRIPT
        JP      Z,FSCRPT
        CP      CS_TEXT
        JP      Z,FTEXT
        CP      CS_CATALOG
        JP      Z,FCAT
        CP      CS_ROOM
        JP      Z,FROOM
        CP      CS_COURSE
        JP      Z,FCRS
        CP      CS_ERROR
        RET     NZ
        LD      A,(HL)
        LD      (NERR),A
        LD      B,EV_ERROR
NEVSET: LD      A,(NEVT)
        OR      B
        LD      (NEVT),A
        RET
FRBAD:  LD      HL,NBAD         ; (counted, for the rigs)
        INC     (HL)
        JP      NRESYNC

; Q: runs of an offset, a length, bytes, into STG. (B: the frame's bytes left)
FPATCH: LD      A,(FLEN)
        DEC     A
        LD      B,A
        CP      122             ; the STATE from its start: our RESYNC was heard
        JP      C,FQ1
        LD      A,(HL)
        INC     HL
        OR      (HL)
        DEC     HL
        JP      NZ,FQ1
        LD      (QSYNC),A
FQ1:    LD      A,B
        CP      4
        RET     C
        SUB     3
        LD      B,A
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        INC     HL
        LD      C,(HL)          ; C: its length
        INC     HL
        LD      A,C
        OR      A
        JP      Z,FQ1
        LD      A,B
        CP      C
        RET     C               ; (longer than the frame)
        SUB     C
        LD      B,A
        PUSH    BC
        PUSH    HL
        LD      L,C             ; within the state?
        LD      H,0
        ADD     HL,DE
        EX      DE,HL           ; (HL: the offset, DE: its end)
        PUSH    HL
        LD      HL,STATE_LEN
        CALL    CMPHD
        POP     HL
        JP      C,FQBAD
        LD      DE,STG
        ADD     HL,DE
        EX      DE,HL
        POP     HL
        LD      B,0
        CALL    COPY
        POP     BC
        JP      FQ1
FQBAD:  POP     HL
        POP     BC
        RET

; C: the STATE is whole
FCOMM:  LD      A,(NLINK)
        LD      B,A
        AND     NL_JOINED
        RET     Z
        LD      A,B
        OR      NL_HEARD
        LD      (NLINK),A
        LD      A,(ASEQ)        ; the last thing we did is answered?
        CP      (HL)
        JP      NZ,FC1
        XOR     A
        LD      (NWAITA),A
FC1:    LD      HL,STG
        LD      DE,ST
        LD      BC,STATE_LEN
        CALL    COPY
        LD      A,(ST+O_SEAT)
        LD      (MYSEAT),A
        LD      B,EV_STATE
        JP      NEVSET

; V: sv, flags, off16, the scene's bytes
FSCENE: LD      A,(FLEN)
        SUB     5
        RET     C
        RET     Z
        LD      C,A             ; C: its bytes
        XOR     A
        LD      (QVIEW),A
        LD      B,(HL)          ; B: sv
        INC     HL
        LD      A,(HL)
        LD      (VFLG),A
        INC     HL
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        INC     HL
        PUSH    HL
        PUSH    BC
        LD      A,D
        OR      E
        JP      NZ,FV1
        LD      A,B             ; a new one: whatever was coming is dropped
        LD      (VSV),A
        CALL    PNEWSC          ; (play.inc)
        LD      HL,0
        LD      (SCOFF),HL
        LD      DE,0
FV1:    POP     BC
        LD      A,(VSV)         ; ours, and its next bytes?
        CP      B
        JP      NZ,FVGAP
        LD      HL,(SCOFF)
        CALL    CMPHD
        JP      NZ,FVGAP
        LD      B,0
        ADD     HL,BC
        LD      (SCOFF),HL
        POP     HL
        CALL    PFEED           ; (play.inc)
        LD      A,(VFLG)
        AND     V_LAST
        RET     Z
        LD      A,1
        LD      (VALL),A
        JP      PDRAWN          ; (play.inc: it may be whole on the screen)
FVGAP:  POP     HL
        JP      NRESYNC

; S: sid, seg, flags, off16, the script's bytes
FSCRPT: LD      A,(FLEN)
        SUB     6
        RET     C
        LD      C,A             ; C: its bytes
        LD      D,(HL)          ; D: the shot, E: its segment
        INC     HL
        LD      E,(HL)
        INC     HL
        LD      A,(HL)
        LD      (SEGFLG),A
        INC     HL
        LD      A,(HL)
        INC     HL
        LD      B,(HL)
        INC     HL
        PUSH    HL
        LD      L,A             ; HL: the offset
        LD      H,B
        OR      B
        JP      NZ,FS1
        LD      (SEGRDY),A      ; a new one
        LD      (SEGLEN),HL
        LD      A,D
        LD      (SEGSID),A
        LD      A,E
        LD      (SEGNO),A
FS1:    LD      A,(SEGSID)
        CP      D
        JP      NZ,FVGAP
        LD      A,(SEGNO)
        CP      E
        JP      NZ,FVGAP
        EX      DE,HL
        LD      HL,(SEGLEN)
        CALL    CMPHD
        JP      NZ,FVGAP
        LD      B,0
        ADD     HL,BC
        LD      DE,SCRIPT_BUF+1
        CALL    CMPHD
        JP      NC,FVGAP
        LD      DE,(SEGLEN)
        LD      (SEGLEN),HL
        LD      HL,SCRIPT
        ADD     HL,DE
        EX      DE,HL
        POP     HL
        LD      A,C
        OR      A
        CALL    NZ,COPY
        XOR     A               ; (what ends it, if nothing in it does)
        LD      (DE),A
        LD      A,(SEGFLG)
        AND     S_LAST_FRAME
        RET     Z
        LD      (SEGRDY),A
        LD      B,EV_SCRIPT
        JP      NEVSET

; W: a row of the server's words
FTEXT:  LD      A,(FLEN)
        SUB     2
        RET     C
        CP      TEXT_W+1
        RET     NC
        LD      C,A
        LD      A,(HL)
        INC     HL
        LD      DE,TALK
        OR      A
        JP      NZ,FT0
        INC     A
        LD      (TNEW),A
        JP      FT1
FT0:    LD      DE,WATCHW
        DEC     A
        RET     NZ
FT1:    LD      B,0
        LD      A,C
        OR      A
        CALL    NZ,COPY
        XOR     A
        LD      (DE),A
        LD      B,EV_TEXT
        JP      NEVSET

; K: off16, the catalog's bytes
FCAT:   LD      A,(FLEN)
        SUB     3
        RET     C
        RET     Z
        LD      C,A
        LD      B,0
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        INC     HL
        PUSH    HL
        LD      HL,(CATLEN)
        CALL    CMPHD
        JP      Z,FK1
        POP     HL              ; (what we have already, or a piece was lost)
        RET     NC
        JP      NRESYNC
FK1:    ADD     HL,BC
        LD      DE,CAT_MAX+1
        CALL    CMPHD
        JP      NC,FK2          ; (longer than any)
        LD      DE,(CATLEN)
        LD      (CATLEN),HL
        LD      HL,CATALOG
        ADD     HL,DE
        EX      DE,HL
        POP     HL
        JP      COPY
FK2:    POP     HL
        RET

; T: index, count, a room's record
FROOM:  LD      A,(FLEN)
        CP      3
        RET     C
        LD      B,A
        LD      C,(HL)          ; C: its place
        INC     HL
        LD      A,(HL)
        INC     HL
        CP      MAX_ROOMS+1
        JP      C,FT2
        LD      A,MAX_ROOMS
FT2:    LD      (ROOMN),A
        LD      A,B
        CP      3+ROOM_REC
        RET     C
        LD      A,C
        CP      MAX_ROOMS
        RET     NC
        PUSH    HL
        CALL    ROOMAT
        EX      DE,HL
        POP     HL
        PUSH    BC
        LD      BC,ROOM_REC
        CALL    COPY
        POP     BC
        LD      A,80H           ; its bit
        INC     C
FT3:    RLCA
        DEC     C
        JP      NZ,FT3
        LD      HL,ROOMHAVE
        OR      (HL)
        LD      (HL),A
        RET
; ROOMAT: HL = room A's record. Clobbers A, DE.
ROOMAT: ADD     A,A
        ADD     A,A
        ADD     A,A
        LD      E,A
        ADD     A,A
        ADD     A,E
        LD      HL,ROOMS
        JP      ADDHA

; L: index16, count16, a course's record: its number is what we keep (the
; STATE has the rest of the one that is chosen)
FCRS:   LD      A,(FLEN)
        CP      5
        RET     C
        LD      C,A
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        INC     HL
        PUSH    DE
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        INC     HL
        EX      DE,HL
        LD      (CTOTAL),HL
        EX      DE,HL
        POP     DE
        LD      A,(CN)          ; (a page with none is here too)
        INC     A
        JP      NZ,FL1
        LD      (CN),A
FL1:    LD      A,C
        CP      5+COURSE_REC
        RET     C
        PUSH    HL
        LD      HL,(CFIRST)     ; its place in the page: 0-7, or not ours
        EX      DE,HL
        CALL    SUBHD
        EX      DE,HL           ; DE: it
        POP     HL
        RET     C
        LD      A,D
        OR      A
        RET     NZ
        LD      A,E
        CP      CRS_PAGE
        RET     NC
        LD      B,(HL)          ; its number
        INC     HL
        LD      C,(HL)
        LD      HL,CNUM
        ADD     HL,DE
        ADD     HL,DE
        LD      (HL),B
        INC     HL
        LD      (HL),C
        INC     A
        LD      HL,CN
        CP      (HL)
        RET     C
        LD      (HL),A
        RET

        SECTION bss_user
NLINK:  DEFS    1               ; NL_*
ASEQ:   DEFS    1               ; our actions' count (never 0, never begun again)
NET0:                           ; (from here: zeroed when a socket opens)
OBN:    DEFS    1               ; the bytes in OBUF
POLLT:  DEFS    1
NBW:    DEFS    2               ; bytes known to be waiting
TAKEN:  DEFS    1               ; bytes taken from the link, mod 256,
CREDITED: DEFS  1               ;  and what we said of them
QUIET:  DEFS    2               ; frames since a good frame,
QSAY:   DEFS    1               ;  and since we said that it is quiet,
QPING:  DEFS    1
QASK:   DEFS    1
DLEFT:  DEFS    1               ; the READ's bytes not yet decoded,
DRPOS:  DEFS    2               ;  the next one
DCODE:  DEFS    1               ; the COBS block's bytes left
DFIRST: DEFS    1               ; 1: the frame's first block has begun; 80H: it is bad
FLEN:   DEFS    1
ROOMN:  DEFS    1               ; the rooms: how many (0FFH: not known yet),
ROOMHAVE: DEFS  1               ;  a bit for each record that is here
NBAD:   DEFS    1               ; (the rigs': bad frames, failed exchanges, RESYNCs)
NXFAIL: DEFS    1
NRES:   DEFS    1
NET1:                           ; (from here: zeroed at HELLO too)
NEVT:   DEFS    1               ; EV_*
NERR:   DEFS    1               ; an error's code
RHOLD:  DEFS    1               ; frames to the next RESYNC
ROWED:  DEFS    1               ;  one is owed
QSYNC:  DEFS    1               ; frames till ours counts as lost (0: answered)
QVIEW:  DEFS    1               ; frames since a scene's piece
NWAITA: DEFS    1               ; our last action is not answered,
QACT:   DEFS    1               ;  for so many frames
LACT:   DEFS    8               ; it: its number, which, its arguments
AARG    EQU     LACT+2          ;  (put there before ACTQ)
LACTN:  DEFS    1
DOWED:  DEFS    1               ; our D is not answered,
QD:     DEFS    1
DSID:   DEFS    1               ;  and what it said
DSEG:   DEFS    1
SEGSID: DEFS    1               ; the script's segment: its shot, its number, flags,
SEGNO:  DEFS    1
SEGFLG: DEFS    1
SEGRDY: DEFS    1               ;  it is whole, to be played,
SEGLEN: DEFS    2               ;  its bytes so far
VSV:    DEFS    1               ; the scene that is here, or coming (0: none)
VALL:    DEFS    1               ;  it is all here
VCUT:   DEFS    1               ;  its first bytes are not kept any more
VFLG:   DEFS    1
SCOFF:  DEFS    2               ;  its bytes so far
CATLEN: DEFS    2               ; the catalog's bytes that are here
TALK:   DEFS    TEXT_W+1        ; the commentary; who is watching
WATCHW: DEFS    TEXT_W+1
NET2:
FBP:    DEFS    2               ; where the frame's next byte goes
MYSEAT: DEFS    1               ; NONE: watching
WATCHING: DEFS  1               ; we go in to watch (HELLO's flag)
MYNAME: DEFS    NAME_LEN+1
SRVTBL: DEFS    ROOM_LEN+1      ; the room
CFIRST: DEFS    2               ; the course list's page: its first place,
CTOTAL: DEFS    2               ;  how many courses there are,
CN:     DEFS    1               ;  how many of them it has (0FFH: not here yet),
CNUM:   DEFS    CRS_PAGE*2      ;  their numbers
ST:     DEFS    STATE_LEN
STG:    DEFS    STATE_LEN
SCRIPT: DEFS    SCRIPT_BUF+1
CATP:   DEFS    10              ; cat.inc's: where its five lists are
CATALOG: DEFS   CAT_MAX
RAWBUF: DEFS    48
OBUF:   DEFS    OB_MAX
REPLY:  DEFS    256
FBUF:   DEFS    260
ROOMS   EQU     SCRIPT          ; (the rooms' records: no shot is played there)
DWR:    DEFS    4
NUNIT:  DEFS    1
        SECTION code_user
