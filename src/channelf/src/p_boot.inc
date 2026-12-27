; ---------------------------------------------------------------------------
; p_boot.inc -- page BOOT: the rigs' hook, the lobby's appkeys
; (src/appkey.c), the socket (net_open, net_close), the messages; the
; title, the name and the room list (src/menus.c). FujiBarrage's
; src/channelf p_boot.inc, for golf. Each transaction here is waited for
; (FNGO); the link's own, if one is out, is let finish first (MIDLE).
;
; Key 0 is the player's name, key 0x14 FujiNet Golf's server
; ("tcp://host:port/?table=id"). We keep only the room's id (SRVTBL) and
; FL_ROOM (the key holds our server); the OPEN reads the key again and
; stores "N:TCP://HOST:PORT/" from its reply straight into the transaction.
; Without the key, the server is the build's (DEFSPEC), and the room one
; picked from its list (E_JOIN then writes the key).
;
; Entries (golf.asm, main.inc): E_ENTER the rigs' hook, then the keys (r0
; = the scene, 0: none); E_STATE the room list asked for; E_TICK its pass
; (r0: 0 on, 1 picked, 2 no list, 3 back); E_MENU the title, and the name
; if none (r0 = 1: a new one); E_SAVENM; E_CONN and E_JOIN (r0 = 1: the
; socket is open); E_CLOSE; E_CLRRM; E_MSG (message MSGID); E_FAIL (the
; socket closed, message MSGID, b7 the room forgotten).
; ---------------------------------------------------------------------------

AKNAME  EQU 0
AKROOM  EQU GOLF_APPKEY

; the build's server (gen/server, or DEFSRV): DEFSPEC, DEFURL
        INCLUDE "config.inc"

; ---- the rigs' hook, then the keys -------------------------------------------------
; A test image waits 20 frames for a rig, which seeing TESTHK[0], [1] = $3C,
; $C3 pokes [0] = $5A (the scene in [2], its argument in [3]).
BENTER: ENTER
        IF TEST
        DCI TESTHK
        LI 03CH
        ST
        LI 0C3H
        ST
        LI 20
        STB RCOUNT
BEN1:   PI FRWAIT
        LDB TESTHK
        CI 05AH
        BZ BEN2
        DECB RCOUNT
        BNZ BEN1
        CLR
        STB TESTHK
        STB TESTHK+1
        BR BEN3
BEN2:   LI 0A5H
        STB TESTHK
        LDB TESTHK+2
        LR 0,A
        LEAVE
BEN3:
        ENDIF
        PI AKLOAD
        CLR
        LR 0,A
        LEAVE

; ---- the appkeys -----------------------------------------------------------------
; Results come back in A (0: it worked): LEAVE keeps A but not the flags,
; so a caller tests A again (NI 0FFH).
;
; AKOPEN -- key r3 opened, mode r4 (0 read, 1 write): OPEN_APPKEY, no
;   parameters, a 6-byte payload (creator lo, hi, app, key, mode, 0).
;   A = 0 if it opened.
AKOPEN: ENTER
        PI MIDLE
        LI FD_FUJI
        LR 0,A
        LI FC_AKOPN
        LR 1,A
        CLR
        LR 2,A
        PI FNBEG
        LIS 1
        ST                      ; creator 1, LE
        CLR
        ST
        LIS 1
        ST                      ; app 1
        LR A,3
        ST                      ; the key
        LR A,4
        ST                      ; the mode
        CLR
        ST                      ; reserved: it must be sent
        PI FNGO
        LEAVE

; AKCLOSE -- the key closed.
AKCLOSE: ENTER
        LI FD_FUJI
        LR 0,A
        LI FC_AKCLS
        LR 1,A
        CLR
        LR 2,A
        PI FNBEG
        PI FNGO
        LEAVE

; AKREAD -- key r3 opened and read: the reply is its length (LE), then the
;   data (kept in the window until the next transaction: the caller closes
;   the key after).  r5 = the length, at most 64 (0, Z: none or it failed:
;   closed); A = r5.
AKREAD: ENTER
        CLR
        LR 4,A
        PI AKOPEN
        NI 0FFH
        BNZ AKR8
        LI FD_FUJI
        LR 0,A
        LI FC_AKRD
        LR 1,A
        CLR
        LR 2,A
        PI FNBEG
        PI FNGO
        NI 0FFH
        BNZ AKR8
        LDB FNREPLY+1           ; the length's high byte: 0, or it isn't a key
        NI 0FFH
        BNZ AKR8
        LDB FNREPLY
        CI 64
        BC AKR9
        LI 64
AKR9:   LR 5,A                  ; (A = the length: LEAVE keeps A, not the flags)
        LEAVE
AKR8:   PI AKCLOSE
        CLR
        LR 5,A
        LEAVE

; AKWRITE -- key r3 opened to write, the WRITE begun (DC0 on the TX: the
;   caller stores the data, then AKGO).  A = 0 if it opened.
AKWRITE: ENTER
        LIS 1
        LR 4,A
        PI AKOPEN
        NI 0FFH
        BNZ AKW9
        LI FD_FUJI
        LR 0,A
        LI FC_AKWR
        LR 1,A
        CLR
        LR 2,A
        PI FNBEG
        CLR                     ; A = 0: open
AKW9:   LEAVE

; AKGO -- the WRITE sent, the key closed.
AKGO:   ENTER
        PI FNGO
        PI AKCLOSE
        LEAVE

; AKLOAD -- MYNAME = key 0, letters and digits up to 8, upper-cased (NUL
;   padded); SRVTBL and FL_ROOM from key 0x14 (appkey_load).
AKLOAD: ENTER
        DCI MYNAME              ; both cleared
        LI NAME_LEN+1
        LR 0,A
AKL0:   CLR
        ST
        DS 0
        BNZ AKL0
        DCI SRVTBL
        LI ROOM_LEN+1
        LR 0,A
AKL0A:  CLR
        ST
        DS 0
        BNZ AKL0A
        LDB FLAGS
        NI 0FFH-FL_ROOM
        STB FLAGS
        LIS AKNAME              ; the name
        LR 3,A
        PI AKREAD
        NI 0FFH
        BZ AKL3
        DCI FNREPLY+2
        XDC
        DCI MYNAME
        LI NAME_LEN
        LR 6,A                  ; room left
AKL1:   XDC                     ; r5 the key's bytes left
        LM
        XDC
        LR 4,A
        PI UPALNUM
        BZ AKL2
        ST
        DS 6
        BZ AKL2A
AKL2:   DS 5
        BNZ AKL1
AKL2A:  PI AKCLOSE
AKL3:   LI AKROOM           ; the server: its room, if it has one
        LR 3,A
        PI AKREAD
        LR A,5
        CI 4
        BNC AKL3A
        LEAVE                   ; (4 bytes or fewer: none; closed)
AKL3A:  DCI FNREPLY+2
AKL4:   LM                      ; to the "="
        CI '='
        BZ AKL5
        DS 5
        BNZ AKL4
        BR AKL8
AKL5:   XDC
        DCI SRVTBL
        LI ROOM_LEN
        LR 6,A
AKL6:   DS 5
        BZ AKL7
        XDC
        LM
        XDC
        LR 4,A
        PI UPALNUM
        BZ AKL7
        CI 'A'-1                ; a letter: lower case
        BC AKL6A
        AI 20H
AKL6A:  ST
        DS 6
        BNZ AKL6
AKL7:   LDB SRVTBL
        NI 0FFH
        BZ AKL8
        LDB FLAGS
        OI FL_ROOM
        STB FLAGS
AKL8:   PI AKCLOSE
        LEAVE

; UPALNUM -- A = r4 upper-cased if a letter; 0 (Z) if not a letter or a
;   digit.  Leaf.
UPALNUM: LR A,4
        CI 'a'-1
        BC UPA1
        CI 'z'
        BNC UPA9
        AI -20H
        NI 0FFH
        POP
UPA1:   CI 'A'-1
        BC UPA2
        CI 'Z'
        BNC UPA9
        NI 0FFH
        POP
UPA2:   CI '0'-1
        BC UPA9
        CI '9'
        BNC UPA9
        NI 0FFH
        POP
UPA9:   CLR
        NI 0FFH
        POP

; SAVENM -- key 0 = MYNAME (appkey_save_name).
SAVENM: ENTER
        LIS AKNAME
        LR 3,A
        PI AKWRITE
        NI 0FFH
        BNZ SVN9
        XDC
        DCI MYNAME
        XDC
        LI NAME_LEN
        LR 6,A
SVN1:   XDC
        LM
        XDC
        NI 0FFH
        BZ SVN2
        ST
        DS 6
        BNZ SVN1
SVN2:   PI AKGO
SVN9:   LEAVE

; SAVEROOM -- key 0x14 = the build's server + SRVTBL, if the key isn't ours
;   already (appkey_save_room).
SAVEROOM: ENTER
        LDB FLAGS
        NI FL_ROOM
        BNZ SVR9
        LI AKROOM
        LR 3,A
        PI AKWRITE
        NI 0FFH
        BNZ SVR9
        DCI DEFURL              ; "tcp://host:port/?table="
        XDC
        PI FNTXS
        DCI SRVTBL
        XDC
        PI FNTXS
        PI AKGO
        LDB FLAGS
        OI FL_ROOM
        STB FLAGS
SVR9:   LEAVE

; CLRROOM -- key 0x14 emptied; no table (appkey_clear_room).
CLRROOM: ENTER
        CLR                     ; (the next room is asked for)
        STB ASKPL
        LI AKROOM
        LR 3,A
        PI AKWRITE
        NI 0FFH
        BNZ CLR1
        PI AKGO
CLR1:   CLR
        STB SRVTBL
        LDB FLAGS
        NI 0FFH-FL_ROOM
        STB FLAGS
        LEAVE

; ---- the socket -------------------------------------------------------------------
; SCLOSE -- CLOSE (a NAK is fine: nothing was open), the link down.
SCLOSE: ENTER
        PI MIDLE
        LI FD_NET
        LR 0,A
        LI NC_CLOS
        LR 1,A
        CLR
        LR 2,A
        PI FNBEG
        PI FNGO
        CLR
        STB NLINK
        STB NKIND
        LEAVE

; SOPEN -- the socket: CLOSE first (a RESET leaves the cart's open), then
;   OPEN "N:TCP://host:port/" (read and write) -- from key 0x14 (FL_ROOM),
;   else DEFSPEC.  r0 = 1 open (NLINK), 0 not.
SOPEN:  ENTER
        PI SCLOSE
        LDB FLAGS
        NI FL_ROOM
        BNZ SOK
        PI SOBEGIN              ; the build's
        DCI DEFSPEC
        XDC
        PI FNTXS
        BR SOGO
SOK:    LI AKROOM           ; the key again: its reply holds the URL
        LR 3,A
        PI AKREAD
        NI 0FFH
        BZ SOFAIL
        LR A,5
        STB T2                  ; its length
        PI SOBEGIN
        PI SPECKEY
SOGO:   PI FNGO
        NI 0FFH
        BNZ SOFAIL1
        LDB FLAGS               ; (the key, if read, closed after)
        NI FL_ROOM
        BZ SOG1
        PI AKCLOSE
SOG1:   LIS NL_LINK
        STB NLINK
        LIS 1
        LR 0,A
        LEAVE
SOFAIL1: LDB FLAGS
        NI FL_ROOM
        BZ SOFAIL
        PI AKCLOSE
SOFAIL: CLR
        STB NLINK
        LR 0,A
        LEAVE

; SOBEGIN -- OPEN: read and write, no translation.  Leaf.  DC0 on the TX.
SOBEGIN: LI FD_NET
        LR 0,A
        LI NC_OPEN
        LR 1,A
        LIS 2
        LR 2,A
        DCI FNREG+FR_DEV        ; (FNBEG, inline: a leaf)
        LR A,0
        ST
        LR A,1
        ST
        LR A,2
        ST
        DCI FNREG+FR_DRST
        CLR
        ST
        DCI FNTX
        LIS 1
        ST
        LI NM_RW
        ST
        LIS 1
        ST
        CLR
        ST
        POP

; SPECKEY -- "N:" + the key's URL (in the reply from 2, T2 bytes) up to its
;   "?" (a "/" before it dropped), upper-cased; ":9914" if it has no port;
;   then "/".  Leaf.  Clobbers A, r0-r3, DCs; DC0 on the TX.
SPECKEY: DCI FNREPLY+2          ; r1: its characters, to T2 or the "?"
        LDB T2
        LR 0,A
        CLR
        LR 1,A
        DCI FNREPLY+2
SK1:    LR A,0
        NI 0FFH
        BZ SK2
        LM
        NI 0FFH
        BZ SK2
        CI '?'
        BZ SK2
        LR A,1
        INC
        LR 1,A
        DS 0
        BR SK1
SK2:    LR A,1                  ; a "/" last: dropped
        NI 0FFH
        BZ SK3
        DCI FNREPLY+1
        ADC
        LM
        CI '/'
        BNZ SK3
        DS 1
SK3:    DCI FNREPLY+2
        XDC
        DCI FNTX
        LI 'N'
        ST
        LI ':'
        ST
        CLR
        LR 2,A                  ; its colons
        LR A,1
        NI 0FFH
        BZ SK6
SK4:    XDC
        LM
        XDC
        CI ':'
        BNZ SK5
        LR 3,A
        LR A,2
        INC
        LR 2,A
        LR A,3
SK5:    CI 'a'-1                ; a..z up
        BC SK5A
        CI 'z'
        BNC SK5A
        AI -20H
SK5A:   ST
        DS 1
        BNZ SK4
SK6:    LR A,2                  ; "tcp://host": one colon, no port
        CI 1
        BNC SK8
        XDC
        DCI SPORT
        XDC
SK7:    XDC
        LM
        XDC
        NI 0FFH
        BZ SK8
        ST
        BR SK7
SK8:    LI '/'
        ST
        POP
SPORT:  DB ":9914",0

; CONN -- "CONNECTING", the socket (the build's server: the room list).
;   r0 = 1 open.
CONN:   ENTER
        LIS M_CONN
        STB MSGID
        PI MSG
        PI SOPEN
        LEAVE

; JOIN -- the room kept, "JOINING <room>", the socket.  r0 = 1 open.
JOIN:   ENTER
        PI SAVEROOM
        LIS M_JOIN
        STB MSGID
        PI MSG
        PI SOPEN
        LEAVE

; FAIL -- the socket closed, message MSGID (M_QUIET: none); its b7: the room
;   forgotten too.
FAIL:   ENTER
        PI SCLOSE
        LDB MSGID
        NI 080H
        STB FAILRM
        LDB MSGID
        NI 07FH
        STB MSGID
        CI M_QUIET
        BZ FAI1
        PI MSG
FAI1:   LDB FAILRM
        NI 0FFH
        BZ FAI9
        PI CLRROOM
FAI9:   LEAVE

; ---- play or watch (menus.c ask_play) --------------------------------------------
; ASKPLY -- going into room SRVTBL: PLAY (first) or WATCH.  A push or START
;   takes it, MODE goes back.  r0 = 1 go in, 0 back.
ASKPLY: ENTER
        CLR
        STB WATCHF
        LR 0,A
        PI DCLS
        LIS 1
        STB ASKUP
        DCI S_GOING
        LIS 1
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
        DCI SRVTBL              ; the room, in capitals
        XDC
        DCI LINEB
        LIS ROOM_LEN
        LR 2,A
        PI PUTF
        CLR
        ST
        DCI LINEB
        LIS 2
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
        DCI S_STPU
        LIS 7
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
        DCI S_MBACK
        LIS 8
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
ASK1:   PI ASKROW
ASK2:   PI FRAME
        LDB EVKEY
        CI KEY_LEAVE
        BZ ASKBK
        CI KEY_CARD
        BZ ASKGO
        LDB EVBTN
        NI 0FFH
        BNZ ASKGO
        LDB INPRS
        NI IN_UP+IN_LEFT
        BZ ASK3
        CLR
        BR ASK4
ASK3:   LDB INPRS
        NI IN_DOWN+IN_RIGHT
        BZ ASK2
        LIS 1
ASK4:   LR 1,A
        LDB WATCHF
        XS 1
        BZ ASK2
        LR A,1
        STB WATCHF
        SND UI_TICK
        BR ASK1
ASKGO:  CLR
        STB ASKUP
        LIS 1
        STB ASKPL
        SND UI_GO
        LIS 1
        LR 0,A
        LEAVE
ASKBK:  CLR
        STB ASKUP
        LR 0,A
        LEAVE

; ASKROW -- the two choices: the one picked marked, on a light bar.
ASKROW: ENTER
        LDB WATCHF
        NI 0FFH
        LIS PALGREY
        BZ ASR1
        LIS PALW
ASR1:   LR 2,A
        LIS 4
        LR 1,A
        PI BAND
        LDB WATCHF
        NI 0FFH
        DCI S_APLAY+1           ; (DCI keeps the flags)
        BNZ ASR2
        DCI S_APLAY0
ASR2:   LIS 4
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
        LDB WATCHF
        NI 0FFH
        LIS PALW
        BZ ASR3
        LIS PALGREY
ASR3:   LR 2,A
        LIS 5
        LR 1,A
        PI BAND
        LDB WATCHF
        NI 0FFH
        DCI S_AWTCH+1
        BZ ASR4
        DCI S_AWTCH0
ASR4:   LIS 5
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
        LEAVE

S_GOING: DB "GOING INTO",0
S_STPU:  DB "STICK, THEN PUSH",0
S_MBACK: DB "MODE: BACK",0
S_APLAY0: DB ">PLAY ",0
S_APLAY: DB " PLAY ",0         ; (from its second letter: centred as the other)
S_AWTCH0: DB ">WATCH",0
S_AWTCH: DB " WATCH",0

; ---- the messages ------------------------------------------------------------------
; MSG -- message MSGID on a clear screen, white on black: its two lines (the
;   second the room's id for M_JOIN); then its time (1: none) or FIRE.
MSG:    ENTER
        CLR
        LR 0,A
        PI DCLS
        LDB MSGID               ; its first line
        SL 1
        DCI MSGA
        ADC
        LM
        LR QU,A
        LM
        LR QL,A
        LR DC,Q
        LIS 3
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
        LDB MSGID
        CI M_JOIN
        BZ MSG2
        SL 1                    ; its second
        DCI MSGB
        ADC
        LM
        LR QU,A
        LM
        LR QL,A
        LR DC,Q
        BR MSG2A
MSG2:   DCI SRVTBL              ; the room: its id, in capitals
        XDC
        DCI LINEB
        LIS ROOM_LEN
        LR 2,A
        PI PUTF
        CLR
        ST
        DCI LINEB
MSG2A:  LIS 5
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
        LDB MSGID               ; its time
        DCI MSGT
        ADC
        LM
        STB RCOUNT
        CI 1
        BZ MSG9
        NI 0FFH
        BNZ MSG5
        DCI S_PFIRE             ; ... or FIRE
        LIS 7
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
MSG4:   PI FRAME
        LDB EVBTN
        NI 0FFH
        BNZ MSG9
        LDB EVKEY
        NI 0FFH
        BZ MSG4
        BR MSG9
MSG5:   PI FRAME
        DECB RCOUNT
        BNZ MSG5
MSG9:   LEAVE

; the messages (M_*): each one's lines and time (0: a push, 1: none)
MSGA:   DW SJOIN, SNOANS, SLOST, SSAIDNO, SSAIDNO, SCONN, SNONE, SSAIDNO, SSAIDNO
MSGB:   DW SNONE, SFROM, SAGAIN, SNOROOM, SUPDATE, SNONE, SNONE, SFULL, SCAPS
MSGT:   DB 1, 0, 120, 0, 0, 1, 1, 0, 0
SJOIN:  DB "JOINING ROOM",0
SNOANS: DB "NO ANSWER",0
SFROM:  DB "FROM THE SERVER",0
SLOST:  DB "CONNECTION LOST",0
SAGAIN: DB "TRYING AGAIN",0
SSAIDNO: DB "THE SERVER SAID NO",0
SNOROOM: DB "NO SUCH ROOM",0
SUPDATE: DB "UPDATE FUJINET GOLF",0
SFULL:  DB "THE ROOM IS FULL",0
SCAPS:  DB "NOT FOR THIS MACHINE",0
SCONN:  DB "CONNECTING",0
SNONE:  DB 0
S_PFIRE: DB "PUSH TO GO ON",0

; ---- the title (menus.c title) -----------------------------------------------------
; A hole as the server draws one (title.inc, from chfgen: a scene, then the
; pixels over it: the game's name, a golfer, his ball and the pin), and two
; rows of words. A push or START goes on, to the name if there is none.
MT0     EQU GT+16               ; the menus' scratch (GT: never across a call
MT1     EQU GT+17               ;  of theirs that uses GT: TXCLR spends GT+0,1)
MT3     EQU GT+18
MSEL    EQU GT+19
MNSEL   EQU GT+20
MWAIT   EQU GT+22               ; 2
MBLINK  EQU GT+24
MRPTR   EQU GT+26               ; 2

MENTER: ENTER
        CLR
        LR 0,A
        PI DCLS
        PI TTPIC
        PI FSHOW
        DCI S_EIGHT
        LIS HROW0
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
        DCI S_PPLAY
        LIS HROW0+1
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
        SND MUS_TITLE
MT1L:   PI FRAME
        LDB EVBTN
        NI 0FFH
        BNZ MT2
        LDB EVKEY
        CI KEY_CARD
        BNZ MT1L
MT2:    PI SNDINIT
        SND UI_GO
        LDB MYNAME              ; a name already: on
        NI 0FFH
        BZ MT3A
        CLR
        LR 0,A
        LEAVE
MT3A:   PI NAMEIN
        LEAVE

; TTPIC -- the title's picture into PIC (nothing on the screen yet).
TTPIC:  ENTER
        LDB TTSCN
        LR 0,A
        PI VBEGIN
        LI TTSCN>>8
        STB MRPTR
        LI TTSCN&0FFH
        STB MRPTR+1
        LIS TTLEN>>7            ; 128 bytes at a time, then the rest
        STB MT0
TTP1:   DCI MRPTR
        LM
        LR 1,A
        LM
        LR 2,A
        DCI VPTR
        LR A,1
        ST
        LR A,2
        ST
        LI 80H                  ; (VLEFT follows VPTR)
        LR 3,A
        LDB MT0
        NI 0FFH
        BNZ TTP2
        LI TTLEN&07FH
        LR 3,A
TTP2:   LR A,3
        STB VLEFT
        DCI MRPTR+1             ; the next 128
        LR A,2
        AI 80H
        ST
        LR A,1
        LNK
        DCI MRPTR
        ST
        PI VFEED
        DECB MT0
        CI 0FFH
        BNZ TTP1
        DCI TTPIX               ; the pixels over it: column, row, value and how
TTP3:   LM                      ;  many to the right
        CI 0FFH
        BZ TTP9
        LR 5,A
        LM
        LR 6,A
        LM
        LR 7,A
        NI 0C0H
        LR 8,A
        LR A,7
        NI 03FH
        LR 7,A
        LR Q,DC
TTP4:   LR A,8
        LR 1,A
        PI PXSET
        LR A,5
        INC
        LR 5,A
        DS 7
        BNZ TTP4
        LR DC,Q
        BR TTP3
TTP9:   LEAVE

        INCLUDE "title.inc"
S_EIGHT: DB "UP TO EIGHT PLAYERS",0
S_PPLAY: DB "PUSH TO PLAY",0

; ---- the name (menus.c name_entry: the stick's wheel) ---------------------------------
; Forward and back turn the letter at the cursor through A-Z and 0-9 (held,
; it runs on); a push or right takes it, left or pull rubs out, START ends
; (two letters at least).  r0 = 1 (the caller saves it: key 0).
NAMEIN: ENTER
        CLR
        LR 0,A
        PI DCLS
        DCI S_YNAME
        LIS 0
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
        LIS 2                   ; the name's row on light grey
        LR 1,A
        LIS PALGREY
        LR 2,A
        PI BAND
        DCI S_NH1
        LIS 4
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
        DCI S_NH2
        LIS 5
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
        DCI S_NH3
        LIS 6
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
        DCI S_NH4
        LIS 7
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
        CLR
        STB MT0                 ; letters so far
        STB MT1                 ; the letter at the cursor (0-35)
        STB MT3                 ; jiffies to the next repeat
        DCI MYNAME
        LIS NAME_LEN+1
        LR 0,A
NM0:    CLR
        ST
        DS 0
        BNZ NM0
NM1:    PI FRAME
        LDB DT
        COM
        INC
        LR 0,A
        LDB MT3
        AS 0
        BC NM1A
        CLR                     ; (it ran out)
NM1A:   STB MT3
        LDB EVKEY               ; ends
        CI KEY_CARD
        BNZ NM2A
        JMP NMEND
NM2A:   CI KEY_MAP              ; rubs out
        BZ NMRUB
        LDB INPRS
        NI IN_LEFT
        BNZ NMRUB
        LDB EVBTN               ; takes it
        NI 0FFH
        BNZ NMTAKE
        LDB INPRS
        NI IN_RIGHT
        BNZ NMTAKE
        LDB INPRS               ; turns: newly held, or held long enough
        LR 5,A
        NI IN_UP+IN_DOWN
        LI 18
        BNZ NM3
        LDB MT3
        NI 0FFH
        BNZ NMSHOW0
        LDB INPDIR
        LR 5,A
        LIS 6
NM3:    LR 6,A
        LR A,5
        NI IN_UP
        BNZ NMUP
        LR A,5
        NI IN_DOWN
        BNZ NMDN
NMSHOW0: JMP NMSHOW
NMRUB:  LDB MT0
        NI 0FFH
        BZ NMSHOW0
        AI -1
        STB MT0
        DCI MYNAME
        ADC
        CLR
        ST
        SND UI_TICK
        JMP NMSHOW
NMTAKE: LDB MT0
        CI NAME_LEN
        BZ NMSHOW0
        LDB MT1
        DCI PICKSET
        ADC
        LM
        LR 1,A
        LDB MT0
        DCI MYNAME
        ADC
        LR A,1
        ST
        INCB MT0
        SND UI_SELECT
        JMP NMSHOW
NMUP:   LDB MT1
        AI -1
        BC NMUD
        LI 35
        BR NMUD
NMDN:   LDB MT1
        INC
        CI 36
        BNZ NMUD
        CLR
NMUD:   STB MT1
        LR A,6
        STB MT3
        SND UI_TICK
NMSHOW: CLR                     ; the name, the letter at the cursor blinking
        LR 1,A
        PI LNEW
        XDC
        DCI MYNAME
        XDC
        PI PUTS
        LDB MT0
        CI NAME_LEN
        BZ NMS4
        LDB JIFFY               ; the letter, or a dash
        NI 10H
        LI '-'
        BNZ NMS3
        LDB MT1
        DCI PICKSET
        ADC
        LM
NMS3:   LR 2,A
        LDB MT0
        DCI LINEB
        ADC
        LR A,2
        ST
NMS4:   CLR                     ; (its first letters only)
        STB LINEB+NAME_LEN+1
        LIS 8
        LR 0,A
        LIS 2
        LR 1,A
        LI CV1
        LR 2,A
        PI TXAT
        DCI LINEB
        PI TXSTR
        JMP NM1
NMEND:  LDB MT0                 ; a letter at least
        NI 0FFH
        BNZ NME1
        JMP NM1
NME1:   SND UI_GO
        LIS 1
        LR 0,A
        LEAVE

PICKSET: DB "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
S_YNAME: DB "WHAT'S YOUR NAME?",0
S_NH1:  DB "UP, DOWN: A LETTER",0
S_NH2:  DB "PUSH: TAKE IT ",0
S_NH3:  DB "PULL: RUB OUT ",0
S_NH4:  DB "START: DONE   ",0

; ---- the rooms (menus.c room_list, net.c net_rooms) -----------------------------------
; TLSTART: the list asked for (again every 60 jiffies until the count
; comes); it is drawn once every record is in (600 jiffies at most); then
; forward and back choose, a push or START joins: SRVTBL = its id.
TLSTART: ENTER
        LI 0FFH
        STB ROOMN
        CLR
        STB ROOMHV
        STB MSEL
        STB MNSEL
        STB MWAIT
        STB MWAIT+1
        LI 60
        STB MBLINK
        LDB TXF
        OI TX_LIST
        STB TXF
        LEAVE

TLTICK: ENTER
        LDB EVKEY               ; MODE: back
        CI KEY_LEAVE
        BNZ TLT1
        LIS 3
        LR 0,A
        LEAVE
TLT1:   LDB MNSEL
        NI 0FFH
        BZ TL0
        JMP TLUI
TL0:    LDB DT                  ; waiting: 600 jiffies, asked every 60
        LR 0,A
        DCI MWAIT
        LM
        AS 0
        LR 1,A
        LM
        LNK
        LR 2,A
        DCI MWAIT
        LR A,1
        ST
        LR A,2
        ST
        LR A,1                  ; >= 600: no answer
        AI 256-(600&0FFH)
        LR A,2
        LNK
        AI 255-(600>>8)
        BNC TL1
TLFAIL: LIS 2
        LR 0,A
        LEAVE
TL1:    LDB ROOMN
        CI 0FFH
        BNZ TL3
        LDB DT                  ; again every 60 jiffies until the count comes
        COM
        INC
        LR 0,A
        LDB MBLINK
        AS 0
        BZ TL2
        BC TL2X                 ; (no borrow: still counting)
TL2:    LDB TXF
        OI TX_LIST
        STB TXF
        LI 60
TL2X:   STB MBLINK
        BR TLON
TL3:    NI 0FFH                 ; the count: none is no answer
        BZ TLFAIL
        LR 3,A                  ; every record in?
        DCI TMASK-1
        ADC
        LM
        LR 4,A
        LDB ROOMHV
        NS 4
        XS 4
        BNZ TLON
        LR A,3
        STB MNSEL               ; the list
        PI TLDRAW
TLON:   CLR
        LR 0,A
        LEAVE

; TLREC -- DC0 = room r3's record.  Leaf.  Clobbers A, r1.
TLREC:  LR A,3
        SL 1
        SL 1
        SL 1
        LR 1,A
        SL 1
        AS 1
        DCI ROOMS
        ADCU
        POP

; TLDRAW -- the list: PICK A ROOM white on black, each room a row on light
;   grey, blue waiting and red playing; the one picked white on black.
TLDRAW: ENTER
        CLR
        LR 0,A
        PI DCLS
        DCI S_PICK
        CLR
        LR 1,A
        LI CV1
        LR 2,A
        PI TXCENT
        CLR
        STB MT0
TLD1:   PI TLROW
        INCB MT0
        LR 1,A
        LDB MNSEL
        XS 1
        BNZ TLD1
        LEAVE

; TLROW -- room MT0's row: "MAIN         3/8 WAITING", or "... HOLE 12".
TLROW:  ENTER
        LIS 1
        LR 1,A
        PI LNEW
        XDC
        LDB MT0
        LR 3,A
        PI TLREC
        LIS 8
        ADC
        XDC
        LIS 12
        LR 2,A
        PI PUTF
        LDB MT0                 ; its people and its seats
        LR 3,A
        PI TLREC
        LI 20
        ADC
        LM
        LR 3,A
        LM
        LR 4,A
        LM
        LR 5,A                  ; its phase
        LM
        LR 6,A                  ; ... and its hole
        LR A,5
        STB MT1
        ATCOL 14
        LR A,3
        LR 1,A
        PI DIG2S
        LI '/'
        ST
        LR A,4
        LR 1,A
        PI DIG2S
        ATCOL 18
        LR A,5
        CI PH_PLAY
        BZ TLR1
        CI PH_CARD
        BZ TLR1
        CI PH_OVER
        BZ TLR2
        XDC
        DCI S_OPEN
        BR TLR3
TLR1:   XDC
        DCI S_ATH
        XDC
        PI PUTS
        LR A,6
        LR 1,A
        PI DIG2S
        BR TLR4
TLR2:   XDC
        DCI S_ENDS
TLR3:   XDC
        PI PUTS
TLR4:   LDB MT0                 ; its palette, then its words
        LR 3,A
        LDB MSEL
        XS 3
        LIS PALGREY
        BNZ TLR5
        LIS PALW
TLR5:   LR 2,A
        LR A,3
        INC
        LR 1,A
        PI BAND
        LDB MT0
        INC
        LR 1,A
        LI CV1
        LR 2,A
        LDB MT1
        CI PH_WAIT
        BZ TLR6
        LI CV2
        LR 2,A
TLR6:   PI LINE
        LEAVE

S_PICK: DB "PICK A ROOM",0
S_OPEN: DB "OPEN",0
S_ATH:  DB "HOLE",0
S_ENDS: DB "ENDING",0

; TLUI: forward, back; a push or START: that one.
TLUI:   LDB MSEL
        LR 3,A
        LDB INPRS
        NI IN_UP
        BZ TLU1
        LR A,3
        NI 0FFH
        BZ TLU5
        AI -1
        BR TLU3
TLU1:   LDB INPRS
        NI IN_DOWN
        BZ TLU5
        LR A,3
        INC
        LR 4,A
        LDB MNSEL
        XS 4
        BZ TLU5
        LR A,4
TLU3:   STB MSEL                ; it moved: the old row, the new one
        LR A,3
        STB MT0
        PI TLROW
        LDB MSEL
        STB MT0
        PI TLROW
        SND UI_TICK
TLU5:   LDB EVBTN
        NI 0FFH
        BNZ TLU6
        LDB EVKEY
        CI KEY_CARD
        BZ TLU6
        JMP TLON
TLU6:   LDB MSEL                ; SRVTBL = its id, in small letters
        LR 3,A
        PI TLREC
        XDC
        DCI SRVTBL
        LIS ROOM_LEN
        LR 2,A
TLU7:   XDC
        LM
        XDC
        CI 'A'-1
        BC TLU8
        CI 'Z'
        BNC TLU8
        AI 20H
TLU8:   ST
        DS 2
        BNZ TLU7
        CLR
        ST
        SND UI_GO
        LIS 1
        LR 0,A
        LEAVE

TMASK:  DB 1, 3, 7, 0FH, 1FH, 3FH, 7FH, 0FFH
