; ---------------------------------------------------------------------------
; net.inc -- the link (src/net.c over the cart's mailbox): one step a pass
; that never waits. FujiBarrage's src/channelf net.inc, with golf's frames
; (docs/PROTOCOL.md). Resident.
;
; The FujiNet's TCP socket is driven one transaction at a time, each posted
; in one pass and seen answered in a later one. The order: a WRITE of
; whatever is to be sent; else, with bytes known waiting (NBW), a READ of
; them, up to RD_MAX; else a STATUS (the bytes waiting; is the socket still
; up). A READ never asks for more than is waiting: firmware before
; 2026-10-30 drops a short read's bytes.
;
; What is to be sent is kept as intents (TXF: HELLO, an action, a D, a
; credit...) and encoded only when a WRITE goes out: each frame built in
; RAWBUF (type, payload, Fletcher-16), its COBS stored into the
; transaction, then a 0. Actions queue (AQB): one goes with each WRITE.
;
; The server's frames are decoded in two steps: a chunk of the READ's bytes
; a pass is COBS-decoded into FBUF; at a frame's 0 its sums are checked and
; only then is it applied (FREND): a patch's runs into STAGE (Q), which a
; commit makes the STATE (C); a room (T), a course (L), an error (E); the
; catalog (K), the scene (V: view.inc draws it), a script's segment (S). A
; bad frame, or a piece missing, asks for everything again (R).
; ---------------------------------------------------------------------------

PING_EVERY EQU 300              ; jiffies between keepalives (each is answered)
DEAD_AFTER EQU 900              ; jiffies without a frame: the link is gone
ASK_AGAIN  EQU 60               ; HELLO or a D unanswered: again
QUIET_SAY  EQU 60               ; jiffies of silence before a quiet credit (and
                                ;  every 256 after)
RESYNC_GAP EQU 30               ; jiffies between RESYNCs
NTIMEOUT   EQU 240              ; passes a transaction may be out
JOIN_WAIT  EQU 900              ; jiffies in a room with no state: no answer
RD_MAX     EQU 192              ; the most a READ asks for
DCHUNK     EQU 32               ; encoded bytes decoded a pass
FBMAX      EQU MAX_FRAME+4      ; FBUF: a decoded frame

NK_READ  EQU 1                  ; NKIND: the transaction out
NK_STATUS EQU 2
NK_WRITE EQU 3
NL_LINK  EQU 1                  ; NLINK: the socket is open
NL_JOINED EQU 2                 ;   HELLO sent: in a room
NL_HEARD EQU 4                  ;   a commit came since
EV_STATE EQU 1                  ; NEVT: what this pass's step brought
EV_ERROR EQU 2
EV_LOST  EQU 4
EV_NOANS EQU 8                  ;   no state in JOIN_WAIT jiffies
EV_SCRIPT EQU 10H               ;   a segment is whole in SCRIPT (SEGRDY)
EV_TEXT  EQU 20H                ;   a row of the server's words (TALK, WATCHT)
TALKTM   EQU 240                ; jiffies the commentary has the row
TX_HELLO EQU 01H                ; TXF: what the next WRITE carries
TX_ACT   EQU 02H
TX_DONE  EQU 04H
TX_CREDIT EQU 08H
TX_PING  EQU 10H
TX_RESYNC EQU 20H
TX_LIST  EQU 40H                ;   the rooms; in a room, the courses
TX_BYE   EQU 80H

; ---------------------------------------------------------------------------
; NINIT -- a fresh link: nothing out, owed or half-decoded.  Leaf.
;   Clobbers A, r0, DC0.
; ---------------------------------------------------------------------------
NINIT:  DCI NZERO
        LI NZEND-NZERO
        LR 0,A
NI1:    CLR
        ST
        DS 0
        BNZ NI1
        LI 0FFH
        STB ROOMN
        POP

; NHELLO -- sit down in the room: the link's counters, the state being built
;   zeroed (it comes whole), no picture, HELLO due, no seat yet.
;   Clobbers A, r0, r1, DC0.
NHELLO: ENTER
        PI NINIT
        DCI STAGE
        LI (STATE_LEN+255)>>8
        LR 1,A
        LI STATE_LEN&0FFH
        LR 0,A
NH1:    CLR
        ST
        DS 0
        BNZ NH1
        DS 1
        BNZ NH1
        CLR                     ; (the words are sent again)
        STB TALK
        STB WATCHT
        STB TALKJ
        LR 0,A
        PI VBEGIN
        LDB NLINK
        NI NL_LINK
        OI NL_JOINED
        STB NLINK
        LIS TX_HELLO
        STB TXF
        LI 0FFH
        STB MYSEAT
        CLR
        STB JOINT
        STB JOINT+1
        LEAVE

; ---------------------------------------------------------------------------
; NSTEP -- a pass of the link: the transaction out answered, a chunk
;   decoded, the next posted, the clocks (DT jiffies); our seat found at a
;   commit; no state in JOIN_WAIT jiffies is EV_NOANS.  NEVT: what came.
; ---------------------------------------------------------------------------
NSTEP:  ENTER
        CLR
        STB NEVT
        IF TEST
        LDB FLAGS               ; an offline scene: nothing comes or goes but
        NI FL_TEST              ;  what the rig puts there
        BZ NS0
        PI NFIX
        LEAVE
        ENDIF
NS0:    LDB NLINK
        NI NL_LINK
        BNZ NS1
        LIS EV_LOST
        STB NEVT
        LEAVE
NS1:    PI NTXN                 ; 1. the transaction out
        LDB NEVT
        NI 0FFH
        BZ NS1A
        LEAVE                   ; (lost)
NS1A:   LDB DLEFT               ; 2. a chunk decoded
        NI 0FFH
        BZ NS2
        PI DECODE
        LDB NEVT
        NI EV_ERROR
        BZ NS2
        LEAVE                   ; (an E frame: the caller's)
NS2:    PI NPOST                ; 3. the next transaction
        PI NTICK                ; 4. the clocks
        LDB NEVT                ; a commit: which seat is ours
        NI EV_STATE
        BZ NS3
        LDB ST+O_SEAT
        STB MYSEAT
NS3:    LDB NLINK               ; joined, nothing heard: JOIN_WAIT
        NI NL_JOINED+NL_HEARD
        CI NL_JOINED
        BNZ NS9
        LDB DT
        LR 0,A
        DCI JOINT
        LM
        AS 0
        LR 1,A
        LM
        LNK
        LR 2,A
        DCI JOINT
        LR A,1
        ST
        LR A,2
        ST
        LR A,1                  ; JOINT >= JOIN_WAIT: no answer
        AI 256-(JOIN_WAIT&0FFH)
        LR A,2
        LNK
        AI 255-(JOIN_WAIT>>8)
        BNC NS9
        LDB NEVT
        OI EV_NOANS
        STB NEVT
NS9:    LEAVE

        IF TEST
; NFIX -- an offline pass: a scene the rig has put in FIXBUF (FIXLEN bytes,
;   FIXRDY 1) fed to the picture in pieces as frames bring them; NEVT = what
;   the rig says came (TESTEV, once), our seat from ST.
NFIX:   ENTER
        CLR
        STB TXF
        STB AQN
        LDB FIXRDY
        NI 0FFH
        BNZ NFX0
        JMP NFX9
NFX0:   LDB FIXBUF
        LR 0,A
        PI VBEGIN
        LI FIXBUF>>8
        STB DRP2
        LI FIXBUF&0FFH
        STB DRP2+1
NFX1:   LDB FIXLEN+1            ; a piece: 120 bytes, or what is left
        NI 0FFH
        LI 120
        BNZ NFX2
        LDB FIXLEN
        NI 0FFH
        BZ NFX8
        CI 120
        BC NFX2
        LI 120
NFX2:   LR 1,A
        STB VLEFT
        DCI DRP2                ; from the running pointer, moved on
        LM
        LR 2,A
        LM
        LR 3,A
        DCI VPTR
        LR A,2
        ST
        LR A,3
        ST
        DCI DRP2+1
        LR A,3
        AS 1
        ST
        LR A,2
        LNK
        DCI DRP2
        ST
        LR A,1                  ; FIXLEN -= it
        COM
        INC
        LR 1,A
        LDB FIXLEN
        AS 1
        DCI FIXLEN
        ST
        DCI FIXLEN+1
        LM
        BC NFX3
        AI -1
NFX3:   DCI FIXLEN+1
        ST
        PI VFEED
        BR NFX1
NFX8:   CLR
        STB FIXRDY
NFX9:   LDB ST+O_SEAT
        STB MYSEAT
        LDB TESTEV
        STB NEVT
        CLR
        STB TESTEV
        LEAVE
        ENDIF

; ---------------------------------------------------------------------------
; NTXN -- 1. the transaction out: answered?  Its answer taken (a READ's
;   bytes to decode, a STATUS's bytes waiting and its word on the socket).
; ---------------------------------------------------------------------------
NTXN:   LDB NKIND               ; (nothing out: out before ENTER)
        NI 0FFH
        BNZ NT0
        POP
NT0:    ENTER
        INCB NWAIT
        CI NTIMEOUT
        BZ NLOST
        PI FNDONE
        BZ NT1
        LEAVE                   ; still out
NT1:    LDB NKIND
        LR 3,A
        CLR
        STB NKIND
        PI FNACK
        BNZ NT9                 ; a NAK: nothing
        LR A,3
        CI NK_READ
        BNZ NT2
        LDB FNRXLO              ; a READ's bytes: decode them
        STB DLEFT
        CLR
        STB DRPOS
        LEAVE
NT2:    CI NK_STATUS
        BZ NT3
        LEAVE
NT3:    DCI FNREPLY             ; STATUS: the bytes waiting, to be read
        LM
        LR 0,A
        LM
        LR 1,A
        LM
        LR 2,A                  ; connected
        DCI NBW
        LR A,0
        ST
        LR A,1
        ST
        LR A,0                  ; some waiting
        NI 0FFH
        BNZ NTX
        LR A,1
        NI 0FFH
        BNZ NTX
        LR A,2                  ; none waiting, but connected
        NI 0FFH
        BNZ NTX
        BR NLOST
NT9:    CLR                     ; (what is waiting asked again: a STATUS)
        STB NBW
        STB NBW+1
NTX:    LEAVE
NLOST:  CLR
        STB NLINK
        LDB NEVT
        OI EV_LOST
        STB NEVT
        LEAVE

; ---------------------------------------------------------------------------
; NPOST -- 3. the next transaction, once nothing is out and the last READ
;   is decoded: a WRITE, else a READ of what is waiting (RD_MAX at most),
;   else a STATUS.
; ---------------------------------------------------------------------------
NPOST:  ENTER
        LDB NKIND
        NI 0FFH
        BNZ NPQ
        LDB DLEFT
        NI 0FFH
        BZ NP0
NPQ:    LEAVE
NP0:
        LDB TXF
        NI 0FFH
        BZ NP1
        PI POSTW
        LEAVE
NP1:    DCI NBW                 ; r4:r5 waiting
        LM
        LR 4,A
        LM
        LR 5,A
        NI 0FFH
        BNZ NPR
        LR A,4
        NI 0FFH
        BNZ NPR
        LI FD_NET               ; none known waiting: STATUS
        LR 0,A
        LI NC_STAT
        LR 1,A
        LIS 2
        LR 2,A
        PI FNBEG
        LIS 1                   ; two 1-byte parameters, 0
        ST
        CLR
        ST
        LIS 1
        ST
        CLR
        ST
        LIS NK_STATUS
        BR NPGO
NPR:    LR A,5                  ; READ what is waiting, up to RD_MAX
        NI 0FFH
        BNZ NPR1
        LR A,4
        CI RD_MAX
        BNC NPR1
        LR 6,A                  ; all of it
        CLR
        LR 4,A
        BR NPR2
NPR1:   LI RD_MAX               ; RD_MAX of it, the rest kept
        LR 6,A
        LR A,4
        AI 256-RD_MAX
        LR 4,A
        LR A,5
        LNK
        AI 255
        LR 5,A
NPR2:   DCI NBW
        LR A,4
        ST
        LR A,5
        ST
        LI FD_NET
        LR 0,A
        LI NC_READ
        LR 1,A
        LIS 1
        LR 2,A
        PI FNBEG
        LIS 2                   ; a 2-byte parameter: the length
        ST
        LR A,6
        ST
        CLR
        ST
        LIS NK_READ
NPGO:   STB NKIND               ; posted: kind A
        CLR
        STB NWAIT
        PI FNPOST
NPX:    LEAVE

; ---------------------------------------------------------------------------
; POSTW -- every frame TXF wants, in one WRITE: its length first (each
;   frame's raw length + 2: COBS adds one, then the 0), then the frames.
; ---------------------------------------------------------------------------
POSTW:  ENTER
        LDB TXF                 ; the length
        LR 3,A
        CLR
        LR 4,A
        DCI FLEN
        LIS 8
        LR 5,A
PW1:    LR A,3
        NI 1
        LM
        BZ PW2
        AS 4
        LR 4,A
PW2:    LR A,3
        SR 1
        LR 3,A
        DS 5
        BNZ PW1
        LDB TXF                 ; an action's args too
        LR 3,A
        NI TX_ACT
        BZ PW2A
        LDB AQB
        AS 4
        LR 4,A
PW2A:   LR A,3                  ; the courses': from which on
        NI TX_LIST
        BZ PW2B
        LDB NLINK
        NI NL_JOINED
        AS 4                    ; (NL_JOINED is 2: its two bytes)
        LR 4,A
PW2B:   LI FD_NET
        LR 0,A
        LI NC_WRIT
        LR 1,A
        LIS 1
        LR 2,A
        PI FNBEG
        LIS 2
        ST
        LR A,4
        ST
        CLR
        ST
        CLR                     ; each frame, in bit order
        STB BK
PW3:    LDB BK
        DCI SLBIT
        ADC
        LM
        LR 3,A
        LDB TXF
        NS 3
        BZ PW4
        PI BUILD
        PI COBSOUT
PW4:    INCB BK
        CI 8
        BNZ PW3
        PI AQNEXT               ; the action that went, off the queue
        STB TXF                 ; (A: TX_ACT if another waits)
        LIS NK_WRITE
        STB NKIND
        CLR
        STB NWAIT
        PI FNPOST
        LEAVE

; AQNEXT -- if an action went, the ones after it move up; A = TX_ACT if one
;   still waits, else 0.  Leaf.  Clobbers A, r0, DCs.
AQNEXT: LDB TXF
        NI TX_ACT
        BZ AQNX
        DCI AQB+AQ_REC
        XDC
        DCI AQB
        LI (AQ_MAX-1)*AQ_REC
        LR 0,A
AQN1:   XDC
        LM
        XDC
        ST
        DS 0
        BNZ AQN1
        LDB AQN
        AI -1
        STB AQN
        BZ AQNX                 ; (AI's flags: DCI and ST keep them)
        LIS TX_ACT
        POP
AQNX:   CLR
        POP

; ACTQ -- an action queued: r1 its kind, r2 its args' count, the args in
;   AARGS.  Its seq is never 0.  With the queue full it takes the last one's
;   place.  Leaf.  Clobbers A, r0-r3, DCs.
ACTQ:   LDB AQN                 ; its record: AQB + 9 AQN
        CI AQ_MAX-1
        BC ACQ1
        LIS AQ_MAX-1
ACQ1:   LR 0,A
        INC
        STB AQN
        LR A,0
        SL 1
        SL 1
        SL 1
        AS 0
        DCI AQB
        ADC
        LR A,2                  ; args' count
        ST
        XDC
        INCB ASEQ               ; seq
        BNZ ACQ2
        LIS 1
        STB ASEQ
ACQ2:   XDC
        ST
        LR A,1                  ; kind
        ST
        XDC
        DCI AARGS
        LR A,2
        INC
        LR 3,A
ACQ3:   DS 3
        BZ ACQ4
        LM
        XDC
        ST
        XDC
        BR ACQ3
ACQ4:   LDB TXF
        OI TX_ACT
        STB TXF
        POP

; the frames, by TXF bit: raw length + 2 (type, payload, 2 sums; COBS's 1;
; the 0), and the type; an action's args are more, and the courses' first
FLEN:   DB 1+HELLO_LEN_TXT+4, 1+2+4, 1+3+4, 1+2+4, 1+0+4, 1+3+4, 1+0+4, 1+0+4
FTYPES: DB SC_HELLO, SC_ACT, SC_DONE, SC_CREDIT, SC_PING, SC_RESYNC, SC_ROOMS, SC_BYE
SLBIT:  DB 1, 2, 4, 8, 10H, 20H, 40H, 80H

; BUILD -- frame BK (a TXF bit's number) into RAWBUF: its type, its
;   payload, then the two Fletcher sums; RAWN its length.  Leaf.
;   Clobbers A, r0-r3, Q, DCs.
BUILD:  LDB BK
        LR 3,A
        DCI FTYPES
        ADC
        LM
        DCI RAWBUF
        ST
        LR A,3
        NI 0FFH
        BZ BHELLO
        CI 1
        BZ BACT
        CI 2
        BZ BDONE
        CI 3
        BZ BCRED
        CI 5
        BZ BRESYJ
        CI 6
        BZ BLISTJ
        JMP BSUM                ; PING, BYE: no payload
BRESYJ: JMP BRESY
BLISTJ: JMP BLIST
BHELLO: LI PROTO_VERSION        ; version, flags, the room's id, our name,
        ST                      ;  our shape
        XDC
        DCI WATCHF              ; (the flags: 1 watching)
        LM
        XDC
        ST
        XDC
        DCI SRVTBL
        LI ROOM_LEN
        LR 0,A
BH1:    LM
        XDC
        ST
        XDC
        DS 0
        BNZ BH1
        DCI MYNAME
        LI NAME_LEN
        LR 0,A
BH2:    LM
        XDC
        ST
        XDC
        DS 0
        BNZ BH2
        DCI HELLO1
        LI HELLO1N
        LR 0,A
BH3:    LM
        XDC
        ST
        XDC
        DS 0
        BNZ BH3
        XDC
        JMP BSUM
BACT:   XDC                     ; seq, act, its args
        LDB AQB
        INC
        INC
        LR 0,A
        DCI AQB+1
BA1:    LM
        XDC
        ST
        XDC
        DS 0
        BNZ BA1
        XDC
        JMP BSUM
BDONE:  LDB DSID                ; D: sid, seg, taken (credit again from it)
        LR 0,A
        LDB DSEG
        LR 1,A
        LDB TAKEN
        LR 2,A
        STB CREDITED
        DCI RAWBUF+1
        LR A,0
        ST
        LR A,1
        ST
        LR A,2
        ST
        BR BSUMJ
BCRED:  LDB CQUIET              ; what we've taken; 1: nothing comes
        LR 0,A
        CLR
        STB CQUIET
        LDB TAKEN
        STB CREDITED
        DCI RAWBUF+1
        ST
        LR A,0
        ST
BSUMJ:  JMP BSUM
BRESY:  LDB CATN                ; R: taken, the catalog's bytes held
        LR 0,A
        LDB CATN+1
        LR 1,A
        LDB TAKEN
        STB CREDITED
        DCI RAWBUF+1
        ST
        LR A,0
        ST
        LR A,1
        ST
        BR BSUM
BLIST:  LDB NLINK               ; the rooms; in a room, courses from CRSAT on
        NI NL_JOINED
        DCI RAWBUF+1            ; (keeps the flags)
        BZ BSUM
        LDB CRSAT
        LR 0,A
        LDB CRSAT+1
        LR 1,A
        DCI RAWBUF
        LI SC_COURSES
        ST
        LR A,0
        ST
        LR A,1
        ST
BSUM:   LR Q,DC                 ; Fletcher-16 over RAWBUF up to DC0
        LR A,QL
        AI (100H-(RAWBUF&0FFH))&0FFH
        LR 2,A                  ; its length
        INC
        INC
        STB RAWN                ; and the sums
        DCI RAWBUF
        CLR
        LR 0,A                  ; s1
        LR 1,A                  ; s2
BS1:    LR A,0
        AM
        LNK                     ; mod 255: a carry is 1 ...
        CI 0FEH
        BC BS2
        AI 1                    ; ... and 255 is 0
BS2:    LR 0,A
        AS 1
        LNK
        CI 0FEH
        BC BS3
        AI 1
BS3:    LR 1,A
        DS 2
        BNZ BS1
        LR A,0
        ST
        LR A,1
        ST
        POP

; our shape (HELLO bytes 18-32): width (LE), height, aspect, Hz (the cart's
; tick is 60 on a PAL console too), the family and its three numbers, the
; card family's word, the script buffer (LE), capabilities, platform
HELLO1: DB FW, 0, FH, PAR, 60, FAM_FREE, 0, 0, 0, 0, 0
        DB SCRIPT_BUF&0FFH, SCRIPT_BUF>>8, CAP_EXACT, PLAT_CHANNELF
        DB 0, 0, TCOLS          ; (33, 34; the letters in our row of words)
HELLO1N EQU $-HELLO1
        IF H_W+HELLO1N <> HELLO_LEN_TXT
        ERROR "HELLO's length"
        ENDIF

; COBSOUT -- RAWBUF's RAWN bytes as COBS into the TX, then a 0: each run up
;   to a zero (or the end) is its length + 1, then its bytes.  Leaf.
;   Clobbers A, r0-r4, Q, DCs.
COBSOUT: LDB RAWN
        LR 2,A                  ; bytes left
        DCI RAWBUF
        XDC                     ; DC1: the run's start
        DCI FNTX                ; DC0: the TX (it appends)
CO1:    XDC                     ; a run: up to a zero or the end
        LR Q,DC
        XDC
        CLR
        LR 3,A                  ; its length
CO2:    LR A,2
        NI 0FFH
        BZ CO3
        XDC
        LM
        XDC
        NI 0FFH
        BZ CO3
        LR A,3
        INC
        LR 3,A
        DS 2
        BR CO2
CO3:    LR A,3                  ; its code: length + 1
        INC
        ST
        XDC                     ; back to the run's start
        LR DC,Q
        XDC
        LR A,3
        NI 0FFH
        BZ CO5
CO4:    XDC
        LM
        XDC
        ST
        DS 3
        BNZ CO4
CO5:    LR A,2                  ; the end: the frame's 0
        NI 0FFH
        BZ CO6
        XDC                     ; a zero: past it, the next run
        LM
        XDC
        DS 2
        BR CO1
CO6:    CLR
        ST
        POP

; ---------------------------------------------------------------------------
; NTICK -- 4. the clocks, by DT: a RESYNC owed, a credit, a quiet one, the
;   keepalive, HELLO or a D again, a silent link given up.
; ---------------------------------------------------------------------------
NTICK:  ENTER
        LDB DT
        LR 6,A
        LDB RHOLD               ; a RESYNC owed, once the gap is over
        NI 0FFH
        BZ NTK2
        COM                     ; RHOLD -= DT, 0 at the least
        INC
        AS 6                    ; DT - RHOLD: C if DT >= RHOLD
        BNC NTK1
        CLR
NTK1:   COM
        INC
        STB RHOLD
        BR NTK3
NTK2:   LDB ROWED
        NI 0FFH
        BZ NTK3
        CLR
        STB ROWED
        STB SEGLEN              ; (the segment again from its start)
        STB SEGLEN+1
        LI RESYNC_GAP
        STB RHOLD
        INCB NRESY
        LDB TXF
        OI TX_RESYNC
        STB TXF
NTK3:   LDB CREDITED            ; taken - credited >= 48: a credit
        COM
        INC
        LR 0,A
        LDB TAKEN
        AS 0
        CI 47
        BC NTK4
        LDB TXF
        OI TX_CREDIT
        STB TXF
NTK4:   DCI QUIET               ; quiet += DT; > DEAD_AFTER: gone
        LM
        AS 6
        LR 0,A
        LM
        LNK
        LR 1,A
        DCI QUIET
        LR A,0
        ST
        LR A,1
        ST
        LR A,0
        AI 256-((DEAD_AFTER+1)&0FFH)
        LR A,1
        LNK
        AI 255-((DEAD_AFTER+1)>>8)
        BNC NTK5
        JMP NLOSTT
NTK5:   LR A,0                  ; QUIET_SAY jiffies of silence, and every 256
        AI 256-QUIET_SAY        ;  after: say so
        LR A,1
        LNK
        AI 255                  ; (quiet - QUIET_SAY)'s high byte; no carry: less
        BNC NTK5A
        LR 2,A
        LDB QSAID
        XS 2
        BNZ NTK5A
        LR A,2
        INC
        STB QSAID
        LIS CREDIT_QUIET
        STB CQUIET
        LDB TXF
        OI TX_CREDIT
        STB TXF
NTK5A:  DCI QPING               ; every PING_EVERY: a credit and a PING
        LM
        AS 6
        LR 0,A
        LM
        LNK
        LR 1,A
        LR A,0
        AI 256-(PING_EVERY&0FFH)
        LR 2,A
        LR A,1
        LNK
        AI 255-(PING_EVERY>>8)
        BNC NTK6
        CLR                     ; (reached: again from 0)
        LR 0,A
        LR 1,A
        LDB TXF
        OI TX_CREDIT+TX_PING
        STB TXF
NTK6:   DCI QPING
        LR A,0
        ST
        LR A,1
        ST
        LDB QASK                ; every ASK_AGAIN: HELLO or a D, if unanswered
        AS 6
        STB QASK
        CI ASK_AGAIN-1
        BC NTK9
        CLR
        STB QASK
        LDB NLINK
        NI NL_JOINED+NL_HEARD
        CI NL_JOINED
        BNZ NTK8
        LDB TXF
        OI TX_HELLO
        STB TXF
NTK8:   LDB DOWED
        NI 0FFH
        BZ NTK9
        LDB TXF
        OI TX_DONE
        STB TXF
NTK9:   LEAVE
NLOSTT: CLR
        STB NLINK
        LDB NEVT
        OI EV_LOST
        STB NEVT
        LEAVE

; ---------------------------------------------------------------------------
; DECODE -- up to DCHUNK of the READ's bytes COBS-decoded into FBUF; at a
;   frame's 0, FREND applies it.  TAKEN counts the bytes.
;   In the loop: r7 the chunk, r0 DCODE (the block's data bytes left), r1
;   FBN (FBUF's length), r2 DFLAG; DC1 the reply, DC0 FBUF.
; ---------------------------------------------------------------------------
DF_BLK  EQU 1                   ; DFLAG: a COBS block began (a zero before the next)
DF_255  EQU 2                   ;  a 254-byte one (no zero after it)
DECODE: ENTER
        LDB DLEFT               ; this chunk: DCHUNK at most
        CI DCHUNK
        BC DE1
        LI DCHUNK
DE1:    LR 7,A
        COM
        INC
        LR 0,A
        LDB DLEFT
        AS 0
        STB DLEFT
        LDB TAKEN               ; taken += the chunk
        AS 7
        STB TAKEN
        LDB DRPOS               ; DC1 = the reply + DRPOS
        DCI FNREPLY
        ADCU
        XDC
        LDB DRPOS
        AS 7
        STB DRPOS
DE2:    DCI DCODE               ; the decoder's state
        LM
        LR 0,A
        LM
        LR 1,A                  ; FBN
        LM
        LR 2,A                  ; DFLAG
        DCI FBUF
        LR A,1
        ADC
DCL:    XDC
        LM                      ; the next byte
        XDC
        NI 0FFH
        BZ DCZERO               ; 0: a frame's end
        LR 3,A
        LR A,0
        NI 0FFH
        BZ DCCODE
        DS 0                    ; a data byte
        LR A,3
DCEM:   LR 3,A                  ; emit A into FBUF (past FBMAX: dropped,
        LR A,1                  ;  and the frame will fail its sums)
        CI FBMAX-1
        BNC DCN
        LR A,3
        ST
        LR A,1
        INC
        LR 1,A
DCN:    DS 7
        BNZ DCL
DCOUT:  DCI DCODE               ; the state kept for the next chunk
        LR A,0
        ST
        LR A,1
        ST
        LR A,2
        ST
        LEAVE
DCCODE: LR A,3                  ; a block's code: its data bytes
        AI -1
        LR 0,A
        LR A,2                  ; the zero before it, unless it's the frame's
        LR 4,A                  ;  first or after a 254-byte one
        LR A,3
        CI 0FFH
        LIS DF_BLK
        BNZ DCC1
        LIS DF_BLK+DF_255
DCC1:   LR 2,A
        LR A,4
        CI DF_BLK
        BNZ DCN
        CLR
        BR DCEM
DCZERO: LR A,1                  ; a frame's end: applied, the state reset
        STB FBN
        XDC
        LR Q,DC
        LR A,QU                 ; (the reply's place, across FREND)
        STB DRP2
        LR A,QL
        STB DRP2+1
        LR A,7
        STB DRP2+2
        PI FREND
        DCI DRP2
        LM
        LR QU,A
        LM
        LR QL,A
        LM
        LR 7,A
        LR DC,Q
        XDC
        CLR
        LR 0,A
        LR 1,A
        LR 2,A
        DCI FBUF
        LDB NEVT                ; an error: stop
        NI EV_ERROR
        BNZ DCERR
        DCI FBUF
        BR DCN
DCERR:  CLR
        STB DLEFT
        BR DCOUT

; ---------------------------------------------------------------------------
; FREND -- a frame in FBUF (FBN bytes): its sums checked, then what its type
;   does; a bad one asks for everything again.
; ---------------------------------------------------------------------------
FREND:  ENTER
        LDB FBN
        CI 2
        JC FEBAD                ; the sums and nothing else: malformed
        AI -2
        LR 2,A                  ; the bytes summed
        STB FBN
        DCI FBUF
        CLR
        LR 0,A
        LR 1,A
FE1:    LR A,0                  ; s1 += b, s2 += s1 (mod 255)
        AM
        LNK
        CI 0FEH
        BC FE2
        AI 1
FE2:    LR 0,A
        AS 1
        LNK
        CI 0FEH
        BC FE3
        AI 1
FE3:    LR 1,A
        DS 2
        BNZ FE1
        LR A,0                  ; against the two that follow
        CM
        BNZ FEBADJ
        LR A,1
        CM
        BZ FEOK
FEBADJ: JMP FEBAD
FEOK:   CLR                     ; a good frame: the link is alive
        STB QUIET
        STB QUIET+1
        STB QPING
        STB QPING+1
        STB QASK
        STB QSAID
        STB DOWED
        LDB FBUF                ; its type: the routine that takes it
        LR 0,A
        DCI FTAB
FE5:    LM
        NI 0FFH
        BZ FEX                  ; (none of ours)
        LR 1,A
        LM
        LR QU,A
        LM
        LR QL,A
        LR A,1
        XS 0
        BNZ FE5
        LR A,QU                 ; PK: PC1 = here, so its POP comes back; the
        LR KU,A                 ;  K-stack keeps our own return
        LR A,QL
        LR KL,A
        PK
FEX:    LEAVE
FEBAD:  INCB NWHY
        PI NRESYN
        INCB NBAD               ; (counted, for the rigs)
        LEAVE

FTAB:   DB CS_PATCH
        DW FPATCH
        DB CS_COMMIT
        DW FCOMMIT
        DB CS_SCENE
        DW FSCENE
        DB CS_SCRIPT
        DW FSCRIPT
        DB CS_CATALOG
        DW FCAT
        DB CS_ROOM
        DW FROOM
        DB CS_COURSE
        DW FCOURSE
        DB CS_ERROR
        DW FERROR
        DB CS_TEXT
        DW FTEXT
        DB 0

; NRESYN -- something was lost: everything again, whole (NTICK sends the R).
;   Leaf.  Clobbers A, DC0.
NRESYN: LIS 1
        STB ROWED
        POP

; NEVOR -- event r0 noted.  Leaf.  Clobbers A, DC0.
NEVOR:  LDB NEVT
        LR 1,A
        LR A,0
        COM                     ; (a | b = (a & ~b) + b)
        NS 1
        AS 0
        STB NEVT
        POP

; CPY -- r7 bytes (1 to 255) from DC1 to DC0.  Leaf.  Clobbers A, r7, DCs.
CPY:    XDC
        LM
        XDC
        ST
        DS 7
        BNZ CPY
        POP

; DCPLUS -- DC0 += r1:r0.  Leaf.  Clobbers A, Q.
DCPLUS: LR Q,DC
        LR A,QL
        AS 0
        LR QL,A
        LR A,QU
        LNK
        AS 1
        LR QU,A
        LR DC,Q
        POP

; FERROR -- the server says no: its code.  Leaf.
FERROR: LDB FBUF+1
        STB NERR
        LIS EV_ERROR
        LR 0,A
        JMP NEVOR

; FTEXT -- a row of words (row, letters), whole, new; none: cleared.
FTEXT:  ENTER
        LDB NLINK
        NI NL_JOINED
        BZ FTXX
        LDB FBN
        CI 1
        BC FTXX                 ; (no row)
        AI -2
        CI TCOLS
        BC FTX1
        LI TCOLS
FTX1:   LR 7,A
        LDB FBUF+1
        CI 1
        BNC FTXX                ; (not a row of ours)
        LR 6,A
        NI 0FFH
        BNZ FTX2
        LR A,7                  ; the commentary: its time begins
        NI 0FFH
        BZ FTX1A
        LI TALKTM
FTX1A:  STB TALKJ
FTX2:   DCI FBUF+2
        XDC
        LR A,6
        NI 0FFH
        DCI TALK                ; (DCI keeps the flags)
        BZ FTX3
        DCI WATCHT
FTX3:   LR A,7
        NI 0FFH
        BZ FTX4
        PI CPY
FTX4:   CLR
        ST
        LIS 2                   ; EV_TEXT (32)
        SL 4
        LR 0,A
        PI NEVOR
FTXX:   LEAVE

; FCOMMIT -- the state being built is whole: it is the state.
FCOMMIT: ENTER
        LDB NLINK
        NI NL_JOINED
        BZ FCMX
        LDB FBUF+1              ; the last action the server has
        NI 0FFH
        BZ FCM1
        STB NACKED
FCM1:   DCI STAGE
        XDC
        DCI ST
        LI STATE_LEN/2          ; (in two halves: 363 is past a byte's count)
        LR 7,A
        PI CPY
        LI STATE_LEN-STATE_LEN/2
        LR 7,A
        PI CPY
        LDB NLINK
        OI NL_HEARD
        STB NLINK
        LIS EV_STATE
        LR 0,A
        PI NEVOR
FCMX:   LEAVE

; FPATCH -- a patch's runs (offset LE, length, bytes) written into STAGE.  A
;   run past the state or the frame ends it.  Leaf.
;   Clobbers A, r0-r3, r6, r8, H, Q, DCs.
FPATCH: DCI FBUF+1
        XDC                     ; DC1: the frame
        LDB FBN
        AI -1
        LR 8,A                  ; its bytes left after the type
FP1:    LR A,8
        CI 2
        BC FPX                  ; (a run needs three)
        XDC
        LM
        LR 11,A                 ; the offset: H = its 16 bits
        LM
        LR 10,A
        LM
        LR 6,A                  ; the length
        XDC
        LR A,8
        AI -3
        LR 8,A
        LR A,6                  ; within the frame ...
        NI 0FFH
        BZ FP1
        COM
        INC
        AS 8
        BNC FPX                 ; (more than the frame has)
        LR 8,A
        LR A,6                  ; ... and the state: offset + length <= STATE_LEN
        AS 11
        LR 0,A
        LR A,10
        LNK
        LR 1,A                  ; r1:r0 = the end
        LR A,0
        AI 256-((STATE_LEN+1)&0FFH)
        LR A,1
        LNK
        AI 255-((STATE_LEN+1)>>8)
        BC FPX                  ; (end > STATE_LEN)
        DCI STAGE               ; DC0 = STAGE + offset
        LR Q,DC
        LR A,QL
        AS 11
        LR QL,A
        LR A,QU
        LNK
        AS 10
        LR QU,A
        LR DC,Q
FP2:    XDC
        LM
        XDC
        ST
        DS 6
        BNZ FP2
        BR FP1
FPX:    POP

; FSCENE -- a piece of the scene (sv, flags, off16, bytes): at 0 a new one
;   begins; one that does not follow the last means a frame was lost.
FSCENE: ENTER
        LDB FBN
        CI 5
        BC FSCX                 ; (no bytes)
        LDB FBUF+3
        LR 1,A
        LDB FBUF+4
        LR 2,A
        CI 0
        BNZ FSC1
        LR A,1
        CI 0
        BNZ FSC1
        LDB FBUF+1
        LR 0,A
        PI VBEGIN
FSC1:   LDB FBUF+1              ; this scene's, and the next piece of it?
        LR 0,A
        LDB VSV
        XS 0
        BNZ FSCBAD
        DCI FBUF+3
        LM
        LR 1,A
        LM
        LR 2,A
        DCI VOFF
        LM
        XS 1
        BNZ FSCBAD
        LM
        XS 2
        BNZ FSCBAD
        LDB FBN                 ; its bytes: VOFF moves on, then they are drawn
        AI -5
        STB VLEFT
        AS 1
        LR 1,A
        LR A,2
        LNK
        LR 2,A
        DCI VOFF
        LR A,1
        ST
        LR A,2
        ST
        LI (FBUF+5)>>8
        STB VPTR
        LI (FBUF+5)&0FFH
        STB VPTR+1
        PI VFEED
FSCX:   LEAVE
FSCBAD: INCB NWHY+1
        PI NRESYN
        LEAVE

; FSCRIPT -- a piece of a segment (sid, seg, flags, off16, bytes) into
;   SCRIPT; the last one makes it ready to play.
FSCRIPT: ENTER
        LDB FBUF+4              ; at 0: a new segment
        LR 1,A
        LDB FBUF+5
        LR 2,A
        AS 1
        BNZ FSR1
        LR A,1
        NI 0FFH
        BNZ FSR1
        CLR
        STB SEGRDY
        STB SEGLEN
        STB SEGLEN+1
        LDB FBUF+1
        STB SEGSID
        LDB FBUF+2
        STB SEGNO
FSR1:   LDB FBUF+1              ; this one's, and the next piece of it?
        LR 0,A
        LDB SEGSID
        XS 0
        BNZ FSRBAD
        LDB FBUF+2
        LR 0,A
        LDB SEGNO
        XS 0
        BNZ FSRBAD
        DCI SEGLEN
        LM
        XS 1
        BNZ FSRBAD
        LM
        XS 2
        BNZ FSRBAD
        LR A,1                  ; where it goes
        LR 0,A
        LR A,2
        LR 1,A
        DCI SCRIPT
        PI DCPLUS
        LDB FBN                 ; (DC0 moves: again below)
        AI -6
        LR 7,A
        LR 3,A
        AS 0                    ; the length with it: SCRIPT_BUF at the most
        LR 4,A
        LR A,1
        LNK
        LR 5,A
        LR A,4
        AI 256-((SCRIPT_BUF+1)&0FFH)
        LR A,5
        LNK
        AI 255-((SCRIPT_BUF+1)>>8)
        BC FSRBAD
        DCI SEGLEN
        LR A,4
        ST
        LR A,5
        ST
        LR A,3
        NI 0FFH
        BZ FSR2
        DCI FBUF+6
        XDC
        LR DC,Q
        PI CPY
FSR2:   LDB FBUF+3              ; the last piece?
        STB SEGFLG
        NI S_LAST_FRAME
        BZ FSRX
        LIS 1
        STB SEGRDY
        LI EV_SCRIPT
        LR 0,A
        PI NEVOR
FSRX:   LEAVE
FSRBAD: INCB NWHY+2
        PI NRESYN
        LEAVE

; FCAT -- a piece of the catalog (off16, bytes) into CATBUF, if it is the
;   next one.
FCAT:   ENTER
        LDB FBN
        CI 3
        BC FCTX
        AI -3
        LR 7,A
        DCI FBUF+1
        LM
        LR 0,A
        LM
        LR 1,A
        DCI CATN
        LM
        XS 0
        BNZ FCTX
        LM
        XS 1
        BNZ FCTX
        LR A,0                  ; it ends where?
        AS 7
        LR 2,A
        LR A,1
        LNK
        LR 3,A
        LR A,2
        AI 256-((CAT_MAX+1)&0FFH)
        LR A,3
        LNK
        AI 255-((CAT_MAX+1)>>8)
        BC FCTX
        DCI CATN
        LR A,2
        ST
        LR A,3
        ST
        DCI FBUF+3
        XDC
        DCI CATBUF
        PI DCPLUS
        PI CPY
FCTX:   LEAVE

; FROOM -- a room (index, count, record): ROOMN the count, ROOMHV its bit.
FROOM:  ENTER
        LDB FBN
        CI 2
        BC FROX
        LDB FBUF+2              ; the count
        CI MAX_ROOMS
        BC FRO1
        LIS MAX_ROOMS
FRO1:   STB ROOMN
        LDB FBN
        CI 2+ROOM_REC
        BC FROX                 ; (no record: there are none)
        LDB FBUF+1              ; the index
        CI MAX_ROOMS-1
        BNC FROX
        LR 0,A
        DCI SLBIT
        ADC
        LM
        LR 1,A
        LDB ROOMHV
        LR 2,A
        LR A,1
        COM
        NS 2
        AS 1
        STB ROOMHV
        DCI FBUF+3
        XDC
        LR A,0                  ; ROOMS + 24 index
        SL 1
        SL 1
        SL 1
        LR 1,A
        SL 1
        AS 1
        DCI ROOMS
        ADCU
        LI ROOM_REC
        LR 7,A
        PI CPY
FROX:   LEAVE

; FCOURSE -- a course (index16, count16, record) into the page of the list
;   that begins at CRSAT; CRSN how many the page holds, CRSTOT the list.
FCOURSE: ENTER
        LDB FBN
        CI 4
        BC FCRX
        DCI FBUF+3
        LM
        LR 0,A
        LM
        LR 1,A
        DCI CRSTOT
        LR A,0
        ST
        LR A,1
        ST
        LDB CRSN                ; the first answer: none so far
        CI 0FFH
        BNZ FCR1
        CLR
        STB CRSN
FCR1:   LDB FBN
        CI 4+COURSE_REC
        BC FCRX                 ; (no record: the list ends before it)
        LDB CRSAT               ; its place in the page: 0 to 7
        COM
        INC
        LR 0,A
        DCI FBUF+1
        LM
        AS 0
        LR 2,A                  ; low byte of index - CRSAT
        CI COURSE_PAGE-1
        BNC FCRX
        LDB CRSN                ; how many there are now
        LR 3,A
        LR A,2
        INC
        LR 4,A
        COM
        INC
        AS 3                    ; CRSN - (place + 1): no carry if it is less
        BC FCR2
        LR A,4
        STB CRSN
FCR2:   DCI FBUF+5
        XDC
        LR A,2                  ; CRSES + 28 place
        SL 1
        SL 1
        LR 1,A                  ; 4 p
        SL 1
        SL 1
        SL 1                    ; 32 p
        LR 3,A
        LR A,1
        COM
        INC
        AS 3
        DCI CRSES
        ADCU
        LI COURSE_REC
        LR 7,A
        PI CPY
FCRX:   LEAVE

; ---------------------------------------------------------------------------
; NDONE -- the segment is played: its D goes, and again every ASK_AGAIN
;   jiffies until something comes.  Leaf.  Clobbers A, DC0.
; ---------------------------------------------------------------------------
NDONE:  LDB SEGSID
        STB DSID
        LDB SEGNO
        STB DSEG
        CLR
        STB SEGRDY
        STB QASK
        LIS 1
        STB DOWED
        LDB TXF
        OI TX_DONE
        STB TXF
        POP

; NCRSES -- the page of the course list from CRSAT on asked for.  Leaf.
;   Clobbers A, DC0.
NCRSES: LI 0FFH
        STB CRSN
        LDB TXF
        OI TX_LIST
        STB TXF
        POP
