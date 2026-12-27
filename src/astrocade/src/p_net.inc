; p_net.inc -- the link (src/net.c over the cart's mailbox): one step a
; frame that never waits. FujiBarrage's (src/astrocade/src/p_net.inc), for
; FujiNet Golf's documents (docs/PROTOCOL.md).
;
; The FujiNet's TCP socket is driven one transaction at a time, each posted
; in one frame and seen answered in a later one. The order: a WRITE of a
; frame of ours, if one is due; else, with bytes known waiting (NBW), a
; READ of them, up to RD_MAX; else a STATUS (the bytes waiting; is the
; socket still up). A READ never asks for more than is waiting: firmware
; before afe7dddaa takes a short read's bytes off the socket and drops
; them. Every answer replaces the reply window, so a READ's bytes are
; decoded (a chunk a step) before anything else is posted.
;
; There is no RAM for a frame: the server's are decoded as they come,
; straight from the reply window -- COBS, a running Fletcher, the last two
; bytes held back (they are the sums) -- and applied as they come: a
; patch's bytes into ST, a scene's into the picture's decoder (p_view.inc,
; in this page: a byte of a scene costs no page call), a script's into
; SCRIPT, a room's record where the state will be, a course's into the
; list's own buffer; the CATALOG's dropped (ours is in ROM: p_cat.inc). A
; frame whose sums are wrong has been applied by then: it asks for all of
; it again (RESYNC: the state, the scene, the script, whole).
;
; A scene is taken only by the play screen (FL_PLAY): a screen of words
; lies over the picture's RAM and its tables. One that came meanwhile is
; asked for again when the play screen comes back (p_play.inc: PICSCR).

        JP      NSTEP           ; E_ENTER: a frame's step (NEVT: what came)
        JP      NHELLO          ; E_HELLO: in a room: the state zeroed, HELLO
        JP      NINIT           ; E_INIT: a fresh link's counters
        JP      NDONE           ; E_DONE: the segment played: D owed
        JP      NRESYNC         ; E_RESYNC: everything again, whole
        JP      NCRS            ; E_CRS: the course list's page from place DE
        JP      VSTART          ; E_VNEW: (the rigs') a scene begins
        JP      VFEED           ; E_VFEED: (the rigs') its next B bytes at DE

PING_EVERY EQU  300             ; frames between keepalives (each is answered)
DEAD_AFTER EQU  900             ; frames without a frame: the link is gone
ASK_AGAIN  EQU  60              ; HELLO, or our D, unanswered: again
RESYNC_GAP EQU  30              ; frames between RESYNCs
QUIET_SAY  EQU  60              ; frames of silence before a quiet credit
NTIMEOUT   EQU  240             ; frames a transaction may be out
RD_MAX     EQU  192             ; the most a READ asks for (slice 0 holds 256)
DCHUNK     EQU  40              ; encoded bytes decoded a step
DSCENE     EQU  64              ;  ...of a scene
DF_BLK     EQU  1               ; DFLAG: a COBS block began (a zero before the next)
DF_255     EQU  2               ;  a 254-byte one (no zero after it)
FNRPAGE    EQU  3BH             ; the reply's page (FNRDATA)
SK_LOUD    EQU  1               ; GSKIP: the frame is not the next of ours: asked again
SK_QUIET   EQU  2               ;  not wanted: let go by

; WORK, while sending (ram.inc): the frame being built
RAWBUF  EQU     WORK            ; 39: type, payload (HELLO's 36), the two sums
RAWN    EQU     WORK+39         ; its length
DRPOS0  EQU     WORK+40         ; (decoding) the chunk's start

; ---- entries ---------------------------------------------------------------------
; NINIT: a fresh link: the counters, the decoder, nothing out or owed.
NINIT:  LD      HL,NET0
        LD      B,NET2-NET0
        XOR     A
NI1:    LD      (HL),A
        INC     HL
        DJNZ    NI1
        DEC     A
        LD      (ROOMN),A
        LD      (CN),A
        RET

; NHELLO: sit in the room: what a room holds or owes forgotten, ST zeroed
; (the state comes whole), HELLO due, no seat yet. (The socket's own
; counts go on: TAKEN, and whatever frame is half decoded.)
NHELLO: LD      HL,NET1
        LD      B,NET2-NET1
        XOR     A
NH1:    LD      (HL),A
        INC     HL
        DJNZ    NH1
        DEC     A
        LD      (CN),A
        LD      HL,ST
        LD      DE,ST+1
        LD      BC,STATE_LEN-1
        LD      (HL),0
        LDIR
        LD      A,(NLINK)
        AND     NL_LINK
        OR      NL_JOINED
        LD      (NLINK),A
        LD      A,TX_HELLO
        LD      (TXF),A
        LD      A,NONE
        LD      (MYSEAT),A
        LD      (ST+O_SEAT),A
        XOR     A               ; the server forgets its words at a HELLO
        LD      (TALKT),A
        LD      HL,WFLG
        RES     2,(HL)          ; WF_TALK
; WCLR: nobody watching.
WCLR:   LD      HL,WATCHW
        LD      B,TEXT_W*6/8
WCL:    LD      (HL),0
        INC     HL
        DJNZ    WCL
        RET

; NDONE: the segment played (or given up): D(sid, seg, taken) owed, again
; every ASK_AGAIN frames until something comes.
NDONE:  LD      A,(SEGSID)
        LD      (DSID),A
        LD      A,(SEGNO)
        LD      (DSEG),A
        XOR     A
        LD      (SEGRDY),A
        LD      (QD),A
        INC     A
        LD      (DOWED),A
        LD      HL,TXF
        SET     2,(HL)          ; TX_DONE
        RET

; NRESYNC: something was lost: the state, the scene and the script again,
; whole (no sooner than RESYNC_GAP frames after the last asking).
NRESYNC: LD     HL,RHOLD
        SET     7,(HL)
        RET

; NCRS: ask for the page of the course list from place DE.
NCRS:   LD      (CFIRST),DE
        LD      A,0FFH
        LD      (CN),A
        LD      HL,TXF2
        SET     0,(HL)          ; TX2_COURSES
        RET

; NSTEP: one frame of the link: the transaction out answered, a chunk
; decoded, the next posted, the clocks.
NSTEP:  XOR     A
        LD      (NEVT),A
        LD      A,(FLAGS)       ; a test scene: nothing comes or goes
        AND     FL_TEST
        JR      Z,NS0
        XOR     A
        LD      (TXF),A
        LD      (TXF2),A
        RET
NS0:    LD      A,(NLINK)
        AND     NL_LINK
        JR      NZ,NS1
        LD      A,EV_LOST
        LD      (NEVT),A
        RET
NS1:    CALL    NTXN            ; 1. the transaction out
        LD      A,(NEVT)
        OR      A
        RET     NZ              ; (lost)
        LD      A,(DLEFT)       ; 2. a chunk decoded
        OR      A
        JR      Z,NS2
        CALL    DECODE
        LD      A,(NEVT)
        AND     EV_ERROR
        RET     NZ              ; (an E frame: the caller's)
NS2:    CALL    NPOST           ; 3. the next transaction
        JP      NTICK           ; 4. the clocks

; ---- the transactions ------------------------------------------------------------
; NTXN: the transaction out: answered? Its answer taken (a READ's bytes to
; decode, a STATUS's bytes waiting and its word on the socket).
NTXN:   LD      A,(NKIND)
        OR      A
        RET     Z
        LD      HL,NWAIT
        INC     (HL)
        LD      A,(HL)
        CP      NTIMEOUT
        JR      Z,NLOST
        CALL    MDONE
        RET     NZ              ; still out
        LD      HL,NKIND
        LD      C,(HL)
        LD      (HL),0
        CALL    MACK
        JR      NZ,NT9          ; a NAK: nothing
        LD      A,C
        CP      NK_READ
        JR      NZ,NT2
        LD      A,(FNRXLL)      ; a READ's bytes: decode them
        LD      (DLEFT),A
        XOR     A
        LD      (DRPOS),A
        RET
NT2:    CP      NK_STATUS
        RET     NZ
        LD      HL,(FNRDATA)    ; STATUS: the bytes waiting, to be read
        LD      (NBW),HL
        LD      A,H
        OR      L
        RET     NZ
        LD      A,(FNRDATA+2)   ; ... or none, but connected
        OR      A
        RET     NZ
        JR      NLOST
NT9:    LD      HL,0            ; (what is waiting asked again: a STATUS)
        LD      (NBW),HL
        RET
NLOST:  XOR     A
        LD      (NLINK),A
        LD      (NKIND),A
        LD      A,(NEVT)
        OR      EV_LOST
        LD      (NEVT),A
        RET

; NPOST: the next transaction, once nothing is out and the last READ is
; decoded: a WRITE, else a READ of what is waiting, else a STATUS.
NPOST:  LD      A,(NKIND)
        OR      A
        RET     NZ
        LD      A,(DLEFT)
        OR      A
        RET     NZ
        LD      A,(TXF)
        LD      HL,TXF2
        OR      (HL)
        JP      NZ,POSTW
        LD      HL,(NBW)
        LD      A,H
        OR      L
        JR      NZ,POSTR
        LD      E,NCSTAT        ; none known waiting: STATUS
        LD      L,2
        CALL    MSTARTN
        XOR     A
        CALL    FNPARB
        XOR     A
        CALL    FNPARB
        LD      A,NK_STATUS
        JR      NPGO
POSTR:  LD      DE,RD_MAX       ; READ what is waiting, up to RD_MAX
        OR      A
        SBC     HL,DE
        JR      NC,NPR1         ; (RD_MAX of it, the rest kept)
        ADD     HL,DE           ; (all of it)
        EX      DE,HL
        LD      HL,0
NPR1:   LD      (NBW),HL        ; NBW: what is left
        PUSH    DE              ; DE: the READ's length
        LD      E,NCREAD
        LD      L,1
        CALL    MSTARTN
        POP     HL
        CALL    MPARW
        LD      A,NK_READ
NPGO:   LD      (NKIND),A       ; posted: kind A
        XOR     A
        LD      (NWAIT),A
        JP      MPOST

; POSTW: one frame of ours, the first that is due: built in RAWBUF (its
; type, its payload, the Fletcher sums), then its COBS and a 0 as a WRITE.
POSTW:  LD      DE,RAWBUF+1
        LD      HL,TXF
        BIT     0,(HL)
        JR      NZ,PWHELLO
        BIT     1,(HL)
        JR      NZ,PWRESY
        BIT     2,(HL)
        JP      NZ,PWDONE
        BIT     3,(HL)
        JP      NZ,PWACT
        BIT     4,(HL)
        JP      NZ,PWCRED
        BIT     5,(HL)
        JP      NZ,PWQUIET
        BIT     6,(HL)
        JP      NZ,PWPING
        BIT     7,(HL)
        JP      NZ,PWROOMS
        LD      HL,TXF2
        BIT     0,(HL)
        JP      NZ,PWCRS
        RES     1,(HL)          ; BYE
        LD      A,SC_BYE
        JP      PWSEND

PWHELLO: RES    0,(HL)
        LD      HL,HELLO0       ; version, flags
        LD      BC,2
        LDIR
        LD      HL,SRVTBL       ; the room's id, our name (NUL-padded)
        LD      BC,ROOM_LEN
        LDIR
        LD      HL,MYNAME
        LD      BC,NAME_LEN
        LDIR
        LD      HL,HELLO1       ; this machine's picture (hello.inc, from
        LD      BC,HELLO_LEN_PAL-H_W ;  the server's own preset)
        LDIR
        LD      A,TEXT_W        ; our row of words,
        LD      (DE),A
        INC     DE
        LD      A,(WFLG)        ; and whether we watch
        AND     WF_WATCH
        LD      (RAWBUF+2),A
        LD      A,SC_HELLO
        JP      PWSEND
HELLO0: DB      PROTO_VERSION,0
        INCLUDE "hello.inc"

PWRESY: RES     1,(HL)
        LD      A,(TAKEN)       ; taken, and the catalog's bytes held: all of them
        LD      (CREDITED),A
        LD      (DE),A
        INC     DE
        LD      HL,(ST+O_CAT_LEN)
        LD      A,H
        OR      L
        JR      NZ,PRS1
        LD      HL,CATLEN
PRS1:   EX      DE,HL
        LD      (HL),E
        INC     HL
        LD      (HL),D
        INC     HL
        EX      DE,HL
        XOR     A
        LD      (SEGLEN),A      ; (the segment again from its start)
        LD      A,SC_RESYNC
        JP      PWSEND

PWDONE: RES     2,(HL)
        LD      A,(DSID)
        LD      (DE),A
        INC     DE
        LD      A,(DSEG)
        LD      (DE),A
        INC     DE
        LD      A,(TAKEN)
        LD      (CREDITED),A
        LD      (DE),A
        INC     DE
        LD      A,SC_DONE
        JP      PWSEND

PWACT:  LD      HL,AQ           ; the oldest action: its length, then seq, act, args
        LD      C,(HL)
        LD      B,0
        INC     HL
        LDIR
        PUSH    DE
        LD      HL,AQ+ACT_MAX   ; the rest move down
        LD      DE,AQ
        LD      BC,ACT_MAX*(ACT_Q-1)
        LDIR
        POP     DE
        LD      HL,AQN
        DEC     (HL)
        JR      NZ,PWA1
        LD      HL,TXF
        RES     3,(HL)
PWA1:   LD      A,SC_ACT
        JR      PWSEND

PWQUIET: RES    5,(HL)
        LD      A,(TAKEN)
        LD      (CREDITED),A
        LD      (DE),A
        INC     DE
        LD      A,CREDIT_QUIET
        LD      (DE),A
        INC     DE
        LD      A,SC_CREDIT
        JR      PWSEND

PWCRED: RES     4,(HL)
        LD      A,(TAKEN)
        LD      (CREDITED),A
        LD      (DE),A
        INC     DE
        LD      A,SC_CREDIT
        JR      PWSEND

PWPING: RES     6,(HL)
        LD      A,SC_PING
        JR      PWSEND

PWROOMS: RES    7,(HL)
        LD      A,SC_ROOMS
        JR      PWSEND

PWCRS:  RES     0,(HL)
        LD      HL,(CFIRST)
        EX      DE,HL
        LD      (HL),E
        INC     HL
        LD      (HL),D
        INC     HL
        EX      DE,HL
        LD      A,SC_COURSES
; PWSEND: the frame's type A; its payload ends at DE. The sums, the WRITE.
PWSEND: LD      (RAWBUF),A
        EX      DE,HL           ; Fletcher-16 over RAWBUF up to HL
        LD      DE,RAWBUF
        OR      A
        SBC     HL,DE
        LD      B,L             ; its length
        LD      A,L
        ADD     A,2
        LD      (RAWN),A        ; and the sums
        EX      DE,HL
        LD      C,0             ; s1
        LD      D,0             ; s2
PS1:    LD      A,C
        ADD     A,(HL)
        CALL    MOD255
        LD      C,A
        ADD     A,D
        CALL    MOD255
        LD      D,A
        INC     HL
        DJNZ    PS1
        LD      (HL),C
        INC     HL
        LD      (HL),D
        LD      E,NCWRITE       ; the WRITE: its length (COBS adds one, then the 0)
        LD      L,1
        CALL    MSTARTN
        LD      A,(RAWN)
        ADD     A,2
        LD      L,A
        LD      H,0
        CALL    MPARW
        CALL    COBSOUT
        LD      A,NK_WRITE
        JP      NPGO

; MOD255: A, just added (CY its carry), mod 255: a carry is 1 (256 is 1
; mod 255), and 255 is 0.
MOD255: JR      NC,MOD1
        INC     A
MOD1:   CP      255
        RET     NZ
        XOR     A
        RET

; COBSOUT: RAWBUF's RAWN bytes as COBS into the TX stream, then a 0: each
; run up to a zero (or the end) is its length + 1, then its bytes.
COBSOUT: LD     HL,RAWBUF       ; HL: the run's start
        LD      A,(RAWN)
        LD      B,A             ; bytes left
CO1:    PUSH    HL              ; a run: up to a zero or the end
        LD      C,0
CO2:    LD      A,B
        OR      A
        JR      Z,CO3
        LD      A,(HL)
        OR      A
        JR      Z,CO3
        INC     HL
        INC     C
        DEC     B
        JR      CO2
CO3:    POP     HL
        LD      A,C             ; its code: length + 1
        INC     A
        CALL    FNTXBYT
        LD      A,C
        OR      A
        JR      Z,CO5
CO4:    LD      A,(HL)
        CALL    FNTXBYT
        INC     HL
        DEC     C
        JR      NZ,CO4
CO5:    LD      A,B             ; the end: the frame's 0
        OR      A
        JR      Z,CO6
        INC     HL              ; a zero: past it, the next run
        DEC     B
        JR      CO1
CO6:    XOR     A
        JP      FNTXBYT

; NTICK: the clocks: a RESYNC owed, a credit, a quiet credit, the
; keepalive, our D again, HELLO again, a silent link given up.
NTICK:  LD      HL,RHOLD        ; a RESYNC owed, once the gap is over
        LD      A,(HL)
        AND     7FH
        JR      Z,NTK2
        DEC     (HL)
        JR      NTK3
NTK2:   BIT     7,(HL)
        JR      Z,NTK3
        LD      (HL),RESYNC_GAP
        LD      HL,TXF
        SET     1,(HL)          ; TX_RESYNC
NTK3:   LD      A,(CREDITED)    ; taken - credited >= 48: a credit
        LD      B,A
        LD      A,(TAKEN)
        SUB     B
        CP      48
        JR      C,NTK4
        LD      HL,TXF
        SET     4,(HL)          ; TX_CREDIT
NTK4:   LD      HL,(QUIET)
        INC     HL
        LD      (QUIET),HL
        LD      A,L             ; nothing for a second: say so (and every
        CP      QUIET_SAY       ;  256 frames after)
        JR      NZ,NTK5
        PUSH    HL
        LD      HL,TXF
        SET     5,(HL)          ; TX_QUIET
        POP     HL
NTK5:   LD      DE,DEAD_AFTER+1 ; quiet too long: gone
        OR      A
        SBC     HL,DE
        JP      NC,NLOST
        LD      HL,(QPING)      ; every PING_EVERY: a credit and a PING
        INC     HL
        LD      (QPING),HL
        LD      DE,PING_EVERY
        OR      A
        SBC     HL,DE
        JR      NZ,NTK6
        LD      (QPING),HL
        LD      A,(TXF)
        OR      TX_CREDIT|TX_PING
        LD      (TXF),A
NTK6:   LD      A,(DOWED)       ; our D unanswered for ASK_AGAIN: again
        OR      A
        JR      Z,NTK7
        LD      HL,QD
        INC     (HL)
        LD      A,(HL)
        CP      ASK_AGAIN
        JR      C,NTK7
        LD      (HL),0
        LD      HL,TXF
        SET     2,(HL)          ; TX_DONE
NTK7:   LD      HL,QASK         ; every ASK_AGAIN: HELLO, if unanswered
        INC     (HL)
        LD      A,(HL)
        CP      ASK_AGAIN
        RET     C
        LD      (HL),0
        LD      A,(NLINK)
        AND     NL_JOINED|NL_HEARD
        CP      NL_JOINED
        RET     NZ
        LD      HL,TXF
        SET     0,(HL)          ; TX_HELLO
        RET

; ---- the decoder -----------------------------------------------------------------------
; DECODE: up to DCHUNK of the READ's bytes; TAKEN counts them. HL walks the
; reply (3B00H + DRPOS), B counts the chunk. A frame that brings something
; the screens act on (a commit, a script whole, an error) ends the chunk:
; what follows may be for another screen than the one that is up.
DECODE: LD      B,DCHUNK
        LD      A,(FIDX)        ; (in the middle of a scene: more, the picture is
        OR      A               ;  black till it is whole and nothing else is doing)
        JR      Z,DE0
        LD      A,(FTYPE)
        CP      CS_SCENE
        JR      NZ,DE0
        LD      B,DSCENE
DE0:    LD      A,(DLEFT)
        CP      B
        JR      C,DE1
        LD      A,B
DE1:    LD      B,A
        LD      A,(DRPOS)
        LD      (DRPOS0),A
        LD      L,A
        LD      H,FNRPAGE
DC1:    LD      A,(HL)
        INC     L
        OR      A
        JP      Z,DCEND         ; 0: a frame's end
        LD      C,A
        LD      A,(DCODE)
        OR      A
        JP      Z,DCCODE
        DEC     A               ; a data byte
        LD      (DCODE),A
        LD      A,C
; emit: into the two held back (D1 the older, D2); the one pushed out is the
; frame's, once two are held
DEM:    LD      C,A
        LD      A,(DN)
        CP      2
        JP      C,DEMN
        LD      A,(D1)
        LD      E,A             ; E: the frame's byte
        LD      A,(D2)
        LD      (D1),A
        LD      A,C
        LD      (D2),A
        LD      A,(S1)          ; s1 += b, s2 += s1 (mod 255)
        ADD     A,E
        JR      NC,DP1
        INC     A
DP1:    CP      255
        JR      NZ,DP2
        XOR     A
DP2:    LD      (S1),A
        LD      C,A
        LD      A,(S2)
        ADD     A,C
        JR      NC,DP3
        INC     A
DP3:    CP      255
        JR      NZ,DP4
        XOR     A
DP4:    LD      (S2),A
        LD      A,(FIDX)
        OR      A
        JR      Z,DPTYPE
        LD      A,(FTYPE)
        CP      CS_PATCH
        JR      Z,DPATCH
        CP      CS_SCENE        ; a scene's byte past its four of header: straight
        JR      NZ,DPG          ;  to the picture (most of what a hole sends)
        LD      A,(FIDX)
        CP      5
        JR      C,DPG
        INC     A
        LD      (FIDX),A
        LD      A,(GSKIP)
        OR      A
        JR      NZ,DCN
        PUSH    BC
        PUSH    HL
        LD      A,E
        CALL    VBYTE
        POP     HL
        POP     BC
        JR      DCN
DPG:    LD      A,(FIDX)        ; the rest: the payload's place + 2 (to 255)
        INC     A
        JR      Z,DPO
        LD      (FIDX),A
DPO:    PUSH    BC
        PUSH    HL
        CALL    PAYLOAD
        POP     HL
        POP     BC
        JR      DCN
DPTYPE: LD      A,1             ; its type
        LD      (FIDX),A
        LD      A,E
        LD      (FTYPE),A
        XOR     A
        LD      (QST),A
        LD      (GSKIP),A
        JR      DCN
DPATCH: LD      A,(QST)         ; a patch
        CP      3
        JR      Z,DPQ
        CALL    QHDR
        JR      DCN
DPQ:    PUSH    HL              ; its run's byte, into ST
        LD      HL,(QOFF)
        PUSH    DE
        LD      DE,ST
        ADD     HL,DE
        POP     DE
        LD      (HL),E
        LD      HL,(QOFF)
        INC     HL
        LD      (QOFF),HL
        POP     HL
        LD      A,(QLEN)
        DEC     A
        LD      (QLEN),A
        JR      NZ,DCN
        LD      (QST),A         ; (the run's last: the next run's header)
DCN:    DEC     B               ; the chunk's next
        JP      NZ,DC1
DCOUT:  LD      A,L             ; taken += the bytes decoded; fewer are left
        LD      (DRPOS),A
        LD      HL,DRPOS0
        SUB     (HL)
        LD      C,A
        LD      HL,TAKEN
        ADD     A,(HL)
        LD      (HL),A
        LD      A,(DLEFT)
        SUB     C
        LD      (DLEFT),A
        RET
DEMN:   INC     A               ; (not two held yet)
        LD      (DN),A
        LD      A,(D2)          ; the delay line still steps
        LD      (D1),A
        LD      A,C
        LD      (D2),A
        JR      DCN
DCCODE: LD      A,C             ; a block's code (C): its data bytes
        DEC     A
        LD      (DCODE),A
        LD      A,(DFLAG)       ; (D: the last block's)
        LD      D,A
        LD      A,C
        CP      255
        LD      A,DF_BLK
        JR      NZ,DCC1
        LD      A,DF_BLK|DF_255
DCC1:   LD      (DFLAG),A
        LD      A,D             ; the zero before it, unless it's the frame's
        CP      DF_BLK          ;  first or after a 254-byte one
        JR      NZ,DCN
        XOR     A
        JP      DEM
DCEND:  PUSH    BC              ; a frame's end
        PUSH    HL
        CALL    FREND
        POP     HL
        POP     BC
        LD      A,(NEVT)        ; something for the screens: the rest next step
        OR      A
        JR      NZ,DCOUT
        JR      DCN

; QHDR: a run's header: its offset (two bytes), its length (past the state:
; a bad run, ignored). A = QST, E the byte. Preserves BC, HL.
QHDR:   OR      A
        JR      NZ,QH1
        LD      A,E             ; its offset's low byte
        LD      (QOFF),A
        LD      A,1
        LD      (QST),A
        RET
QH1:    CP      1
        JR      NZ,QH2
        LD      A,E             ; its high byte
        LD      (QOFF+1),A
        LD      A,2
        LD      (QST),A
        RET
QH2:    CP      2
        RET     NZ              ; 4: a bad run
        LD      A,E             ; its length
        LD      (QLEN),A
        OR      A
        JR      Z,QHZ           ; (no bytes: the next run)
        PUSH    HL              ; offset + length within the state?
        PUSH    DE
        LD      HL,(QOFF)
        LD      D,0
        ADD     HL,DE
        LD      DE,STATE_LEN+1
        OR      A
        SBC     HL,DE
        POP     DE
        POP     HL
        JR      NC,QHBAD
        LD      A,3
        LD      (QST),A
        RET
QHZ:    XOR     A
        LD      (QST),A
        RET
QHBAD:  LD      A,4
        LD      (QST),A
        RET

; PAYLOAD: a byte (E) of a frame's payload but a patch's: its place FIDX - 2.
; Preserves nothing it needn't (the caller keeps BC, HL).
PAYLOAD: LD     A,(FIDX)
        SUB     2
        LD      C,A             ; C: the payload's place (to 253)
        LD      A,(FTYPE)
        CP      CS_SCENE
        JP      Z,PSCN
        CP      CS_SCRIPT
        JP      Z,PSCR
        CP      CS_ROOM
        JP      Z,PROOM
        CP      CS_COURSE
        JP      Z,PCRS
        CP      CS_COMMIT
        JR      Z,PONE
        CP      CS_TEXT
        JR      Z,PTEXT
        CP      CS_ERROR
        RET     NZ              ; (the CATALOG's and anything else: dropped)
PONE:   LD      A,C             ; a commit's seq, an error's code
        OR      A
        RET     NZ
        LD      A,E
        LD      (FA),A
        RET

; W: a row (0 the commentary, 1 who is watching), then its letters. Taken
; as they come: the commentary into the copy of the screen that is up (not
; while the gauge is: GBSAVE is its own then), the watchers into WATCHW.
PTEXT:  LD      A,C
        OR      A
        JR      NZ,PTX1
        LD      A,E             ; the row
        LD      (QLEN),A
        OR      A
        JR      NZ,PTXW
        CALL    TALKAT
        RET     Z
        LD      (HL),0
        LD      A,(FLAGS)
        AND     FL_PLAY
        RET     Z
        LD      HL,WFLG
        SET     2,(HL)          ; WF_TALK
        RET
PTXW:   DEC     A
        JP      Z,WCLR
        RET
PTX1:   CP      TEXT_W+1
        RET     NC
        DEC     C               ; C: the letter's place
        LD      A,(QLEN)
        OR      A
        JR      NZ,PTX2
        CALL    TALKAT
        RET     Z
        LD      B,0
        ADD     HL,BC
        LD      (HL),E
        INC     HL
        LD      (HL),B
        RET
PTX2:   DEC     A
        RET     NZ
        LD      A,C             ; six bits at 6 x its place
        ADD     A,A
        ADD     A,C
        ADD     A,A
        LD      C,A             ; C: the bit
        LD      A,E
        SUB     20H
        ADD     A,A
        ADD     A,A
        LD      D,A             ; D: the letter's bits, from the top
        LD      B,6
PTX3:   SLA     D
        JR      NC,PTX4
        LD      A,C
        RRCA
        RRCA
        RRCA
        AND     1FH
        ADD     A,WATCHW AND 0FFH
        LD      L,A
        LD      A,WATCHW/256
        ADC     A,0
        LD      H,A
        LD      A,C
        AND     7
        INC     A
        LD      E,A
        LD      A,1
PTX3A:  RRCA                    ; 80H for bit 0 of the byte, and down
        DEC     E
        JR      NZ,PTX3A
        OR      (HL)
        LD      (HL),A
PTX4:   INC     C
        DJNZ    PTX3
        RET
; TALKAT: HL = where the commentary goes now, or Z: nowhere (under the
; gauge). Keeps BC, E.
TALKAT: LD      A,(FLAGS)
        LD      HL,TALKT
        BIT     5,A             ; FL_PLAY
        JR      Z,TKA1
        LD      HL,GBSAVE
        BIT     6,A             ; FL_GAUGE
        JR      Z,TKA1
        XOR     A
        RET
TKA1:   OR      1
        RET

; V: sv, flags, off16, then the scene's bytes from off: off 0 begins a new
; one (whatever was arriving is dropped). Only the play screen takes one.
PSCN:   LD      A,C
        CP      4
        JR      C,PSN0
        LD      A,(GSKIP)       ; a byte of it
        OR      A
        RET     NZ
        LD      A,E
        JP      VBYTE
PSN0:   OR      A
        JR      NZ,PSN1
        LD      A,E
        LD      (FA),A          ; its sv
        RET
PSN1:   CP      1
        RET     Z               ; (its flags: the decoder knows when it is whole)
        CP      2
        JR      NZ,PSN3
        LD      A,E
        LD      (QOFF),A
        RET
PSN3:   LD      A,E
        LD      (QOFF+1),A
        LD      HL,(QOFF)
        LD      A,H
        OR      L
        JR      NZ,PSN5
        LD      A,(FA)          ; a new one
        LD      (NVSV),A
        XOR     A
        LD      (VWANT),A
        LD      A,(FLAGS)
        AND     FL_PLAY
        JR      Z,PSNQ          ; (a screen of words is up: let go by)
        LD      HL,0
        LD      (SCOFF),HL
        JP      VSTART
PSN5:   LD      A,(FLAGS)
        AND     FL_PLAY
        JR      Z,PSNQ
        LD      A,(VWANT)       ; (the rest of one we have asked for again)
        OR      A
        JR      NZ,PSNQ
        LD      A,(FA)          ; ours, and the next bytes of it?
        LD      HL,NVSV
        CP      (HL)
        JR      NZ,PSNL
        LD      HL,(QOFF)
        LD      DE,(SCOFF)
        OR      A
        SBC     HL,DE
        RET     Z
PSNL:   LD      A,SK_LOUD
        LD      (GSKIP),A
        RET
PSNQ:   LD      HL,0FFFFH       ; (no piece of it is the next of ours)
        LD      (SCOFF),HL
        LD      A,SK_QUIET
        LD      (GSKIP),A
        RET

; S: sid, seg, flags, off16, then its bytes into SCRIPT at off: off 0
; starts the segment; a frame that isn't the next of ours (a gap) is asked
; again at its end. (The gauge keeps what is under it in the script's
; buffer: it comes down first.)
PSCR:   LD      A,C
        CP      5
        JR      NC,PSC5
        OR      A
        JR      NZ,PSC1
        LD      A,E
        LD      (FA),A          ; its shot
        RET
PSC1:   CP      1
        JR      NZ,PSC2
        LD      A,E
        LD      (FB),A          ; its segment
        RET
PSC2:   CP      2
        JR      NZ,PSC3
        LD      A,E
        LD      (FC),A          ; its flags
        RET
PSC3:   CP      3
        JR      NZ,PSC4
        LD      A,E
        LD      (QOFF),A
        RET
PSC4:   LD      A,(FLAGS)       ; (a screen of words lies over the buffer: the
        AND     FL_PLAY         ;  shot goes by unseen)
        JR      NZ,PSC4B
        LD      A,SK_QUIET
        LD      (GSKIP),A
        RET
PSC4B:  LD      A,E             ; off's high byte: 0, or not ours
        OR      A
        JR      NZ,PSCBAD
        LD      A,(QOFF)        ; off 0: a new segment
        OR      A
        JR      NZ,PSC4A
        LD      (SEGLEN),A
        LD      (SEGRDY),A
        LD      A,(FA)
        LD      (SEGSID),A
        LD      A,(FB)
        LD      (SEGNO),A
        LD      A,(FLAGS)
        AND     FL_GAUGE
        JR      Z,PSC4A
        GOPAGE  PG_VIEW,E_GDN
PSC4A:  LD      A,(FA)          ; ours, and the next bytes of it?
        LD      HL,SEGSID
        CP      (HL)
        JR      NZ,PSCBAD
        LD      A,(FB)
        LD      HL,SEGNO
        CP      (HL)
        JR      NZ,PSCBAD
        LD      A,(QOFF)
        LD      HL,SEGLEN
        CP      (HL)
        RET     Z
PSCBAD: LD      A,SK_LOUD
        LD      (GSKIP),A
        RET
PSC5:   LD      A,(GSKIP)       ; a byte of it
        OR      A
        RET     NZ
        LD      A,(SEGLEN)
        CP      SCRIPT_BUF
        JR      NC,PSCBAD
        LD      C,A
        LD      B,0
        LD      HL,SCRIPT
        ADD     HL,BC
        LD      (HL),E
        INC     A
        LD      (SEGLEN),A
        RET

; T: index, count, then the record into ROOMS at its index's place
PROOM:  LD      A,C
        OR      A
        JR      NZ,PRM2
        LD      A,E             ; the index
        CP      MAX_ROOMS
        JR      C,PRM1
        LD      A,0FFH
PRM1:   LD      (QLEN),A
        RET
PRM2:   CP      1
        JR      NZ,PRM3
        LD      A,E             ; the count, at most MAX_ROOMS
        CP      MAX_ROOMS+1
        JR      C,PRM2A
        LD      A,MAX_ROOMS
PRM2A:  LD      (FA),A
        RET
PRM3:   SUB     2               ; a record's byte: ROOMS + index x 24 + place - 2
        CP      ROOM_REC
        RET     NC
        LD      C,A
        LD      A,(NLINK)       ; (in a room the state is there)
        AND     NL_JOINED
        RET     NZ
        LD      A,(QLEN)
        CP      0FFH
        RET     Z
        LD      L,A             ; 24 index
        LD      H,0
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        LD      D,H
        LD      A,L
        ADD     HL,HL
        ADD     A,L
        LD      L,A
        LD      A,D
        ADC     A,H
        LD      H,A
        LD      B,0
        ADD     HL,BC
        LD      BC,ROOMS
        ADD     HL,BC
        LD      (HL),E
        RET

; L: index16, count16, then the record: its number into the page held
; (CNUM, by its place from CFIRST), while the waiting room is up (FL_LIST:
; the page lies where the hole's tables do).
PCRS:   LD      A,C
        CP      4
        JR      NC,PCR5
        OR      A
        JR      NZ,PCR1
        LD      A,E
        LD      (QOFF),A
        RET
PCR1:   CP      1
        JR      NZ,PCR2
        LD      A,E
        LD      (QOFF+1),A
        LD      HL,(QOFF)       ; its place in the page: 0-7, or not ours
        LD      DE,(CFIRST)
        OR      A
        SBC     HL,DE
        LD      A,0FFH
        JR      C,PCR1A
        INC     H
        DEC     H
        JR      NZ,PCR1A
        LD      A,L
        CP      CRS_PAGE
        JR      C,PCR1A
        LD      A,0FFH
PCR1A:  LD      (QLEN),A
        RET
PCR2:   CP      2
        JR      NZ,PCR3
        LD      A,E
        LD      (FA),A          ; how many there are
        RET
PCR3:   LD      A,E
        LD      (FB),A
        RET
PCR5:   SUB     4               ; its record: its number is kept (its first two
        CP      2               ;  bytes: the STATE has the rest of the one chosen)
        RET     NC
        LD      C,A
        LD      A,(FLAGS)
        AND     FL_LIST
        RET     Z
        LD      A,(QLEN)
        CP      0FFH
        RET     Z
        ADD     A,A
        ADD     A,C
        ADD     A,CNUM AND 0FFH
        LD      L,A
        LD      A,CNUM/256
        ADC     A,0
        LD      H,A
        LD      (HL),E
        RET

; FREND: a frame's end: its sums checked (S1, S2 against the two held
; back), then what its type does; a bad one asks for everything again.
; The frame's state reset.
FREND:  LD      A,(FIDX)
        OR      A
        JP      Z,FEBAD         ; nothing but the sums: malformed
        LD      A,(DN)
        CP      2
        JP      NZ,FEBAD
        LD      A,(D1)
        LD      HL,S1
        CP      (HL)
        JP      NZ,FEBAD
        LD      A,(D2)
        LD      HL,S2
        CP      (HL)
        JP      NZ,FEBAD
        LD      HL,0            ; a good frame: the link is alive, our D heard
        LD      (QUIET),HL
        LD      (QPING),HL
        XOR     A
        LD      (QASK),A
        LD      (DOWED),A
        LD      A,(FTYPE)
        CP      CS_COMMIT
        JR      Z,FECOM
        CP      CS_TEXT
        JP      Z,FETXT
        CP      CS_ERROR
        JR      Z,FEERR
        CP      CS_SCENE
        JR      Z,FESCN
        CP      CS_SCRIPT
        JP      Z,FESCR
        CP      CS_COURSE
        JP      Z,FECRS
        CP      CS_ROOM
        JP      NZ,FERESET
        LD      A,(NLINK)       ; a room: the count, its record in
        AND     NL_JOINED
        JP      NZ,FERESET
        LD      A,(FA)
        LD      (ROOMN),A
        LD      A,(FIDX)        ; (with a record: type, index, count, 24)
        CP      3+ROOM_REC
        JP      C,FERESET
        LD      A,(QLEN)
        CP      MAX_ROOMS
        JP      NC,FERESET
        LD      B,A
        INC     B
        XOR     A
        SCF
FER1:   RLA
        DJNZ    FER1
        LD      HL,ROOMHAVE
        OR      (HL)
        LD      (HL),A
        JP      FERESET
FECOM:  LD      A,(NLINK)       ; a commit: the state is whole
        BIT     1,A             ; NL_JOINED
        JP      Z,FERESET
        OR      NL_HEARD
        LD      (NLINK),A
        LD      A,(FA)
        OR      A
        JR      Z,FEC1
        LD      (ACKED),A
FEC1:   LD      A,(ST+O_SEAT)
        LD      (MYSEAT),A
        LD      HL,NEVT
        SET     0,(HL)          ; EV_STATE
        JP      FERESET
FETXT:  LD      HL,NEVT
        SET     3,(HL)          ; EV_TEXT
        JP      FERESET
FEERR:  LD      A,(FA)
        LD      (NERR),A
        LD      HL,NEVT
        SET     1,(HL)          ; EV_ERROR
        JP      FERESET
FESCN:  LD      A,(GSKIP)       ; a scene's piece: taken (so many bytes more of
        CP      SK_LOUD         ;  it are in), let go by, or a gap (asked again)
        JR      Z,FEBAD
        OR      A
        JP      NZ,FERESET
        LD      A,(FIDX)        ; (type, sv, flags, off16: the rest are its bytes)
        SUB     5
        JP      C,FERESET
        LD      E,A
        LD      D,0
        LD      HL,(SCOFF)
        ADD     HL,DE
        LD      (SCOFF),HL
        JP      FERESET
FESCR:  LD      A,(GSKIP)       ; script: a gap, asked again; one let go by (a
        CP      SK_LOUD         ;  screen of words is up) is not
        JR      Z,FEBAD
        OR      A
        JP      NZ,FERESET
        LD      A,(FC)          ; its last frame: the segment is whole
        AND     S_LAST_FRAME
        JP      Z,FERESET
        LD      A,(FC)
        LD      (SEGFLG),A
        LD      A,1
        LD      (SEGRDY),A
        LD      HL,NEVT
        SET     4,(HL)          ; EV_SCRIPT
        JP      FERESET
FECRS:  LD      A,(FLAGS)       ; (the waiting room gone: the page is another's)
        AND     FL_LIST
        JP      Z,FERESET
        LD      A,(FIDX)        ; a course: how many there are; its record in
        CP      5
        JP      C,FERESET
        LD      HL,(FA)         ; (FA, FB)
        LD      (CTOTAL),HL
        LD      A,(CN)
        INC     A
        JR      NZ,FEC2
        LD      (CN),A          ; (the page asked for is here, if empty)
FEC2:   LD      A,(FIDX)
        CP      5+COURSE_REC
        JP      C,FERESET
        LD      A,(QLEN)
        CP      CRS_PAGE
        JP      NC,FERESET
        INC     A
        LD      HL,CN
        CP      (HL)
        JP      C,FERESET
        LD      (HL),A
        JP      FERESET
FEBAD:  LD      HL,RHOLD        ; a RESYNC owed
        SET     7,(HL)
        LD      HL,NBAD         ; (counted, for the rigs)
        INC     (HL)
        JR      NZ,FERESET
        DEC     (HL)
FERESET: XOR    A
        LD      (DCODE),A
        LD      (DFLAG),A
        LD      (DN),A
        LD      (FIDX),A
        LD      (S1),A
        LD      (S2),A
        LD      (QST),A
        LD      (GSKIP),A
        RET
