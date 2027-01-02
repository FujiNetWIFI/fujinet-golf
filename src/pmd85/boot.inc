; boot.inc -- the lobby's appkeys (src/appkey.c), the socket and the messages:
; FujiBlast's (fujinet-fujiblast src/pmd85/boot.inc). fujinet-lib does the
; keys and the open and close (fnlib.c's fb_* calls: HL the argument, L the
; answer).
;
; Key 0 is the player's name, key 14H FujiNet Golf's server
; ("tcp://host:port/?table=id"). Only the room's id is kept (SRVTBL) and that
; the key holds our server (KROOM); the open reads the key again and makes
; SPEC "N:TCP://HOST:PORT/" of it. Without the key, the server is the build's
; (config.inc: DEFSPEC), and the room one picked from its list, which then
; writes the key. Our own key (fnlib.c) keeps the colours and
; the sound.

AKNAME  EQU     0
AKROOM  EQU     14H
AKPREF  EQU     80H
TABLE_LEN EQU   ROOM_LEN

; ---- the appkeys ------------------------------------------------------------------
; AKREAD: key B into fb_akbuf: A = its length (Z: none, or it failed).
; Clobbers everything.
AKREAD: LD      L,B
        LD      H,0
        CALL    _fb_akread
        LD      A,L
        OR      A
        RET

; AKLOAD: the colours and the sound; MYNAME = key 0, letters and digits up to 8, as
; capitals (NUL padded); SRVTBL and KROOM from key 14H.
AKLOAD: LD      B,AKPREF        ; (1 one colour, 2 RGBM, 3 ColorACE; and a byte
        CALL    AKREAD          ;  for the sound: 1 the beeper, 2 the MIF 85, 3 off)
        JP      Z,AKL0
        CP      2
        JP      C,AKL00
        LD      A,(_fb_akbuf+1)
        DEC     A
        CP      SD_OFF+1
        CALL    C,SNDDO
AKL00:  LD      A,(_fb_akbuf)
        DEC     A
        CP      NMODES
        CALL    C,VMODE
AKL0:   LD      HL,MYNAME       ; (MYNAME, then SRVTBL)
        LD      BC,NAME_LEN+ROOM_LEN+2
        CALL    ZERO
        XOR     A
        LD      (KROOM),A
        LD      B,AKNAME        ; the name
        CALL    AKREAD
        JR      Z,AKL3
        LD      B,A             ; B: the key's bytes left
        LD      HL,_fb_akbuf
        LD      DE,MYNAME
        LD      C,NAME_LEN
AKL1:   LD      A,(HL)
        INC     HL
        CALL    UPALNUM
        JR      Z,AKL2
        LD      (DE),A
        INC     DE
        DEC     C
        JR      Z,AKL3
AKL2:   DJNZ    AKL1
AKL3:   LD      B,AKROOM        ; the server: its table, if it has one
        CALL    AKREAD
        CP      5
        RET     C               ; (4 bytes or fewer: none)
        LD      B,A
        LD      HL,_fb_akbuf
AKL4:   LD      A,(HL)          ; to the "="
        INC     HL
        CP      '='
        JR      Z,AKL5
        DJNZ    AKL4
        RET
AKL5:   LD      DE,SRVTBL
        LD      C,TABLE_LEN
AKL6:   DEC     B
        JR      Z,AKL7
        LD      A,(HL)
        INC     HL
        CALL    UPALNUM
        JR      Z,AKL7
        CP      'A'             ; a letter: lower case
        JR      C,AKL6A
        ADD     A,20H
AKL6A:  LD      (DE),A
        INC     DE
        DEC     C
        JR      NZ,AKL6
AKL7:   LD      A,(SRVTBL)
        OR      A
        RET     Z
        LD      A,1
        LD      (KROOM),A
        RET
; SAVEPF: the colours and the sound kept.
SAVEPF: LD      A,(CMODE)
        INC     A
        LD      (_fb_akbuf),A
        LD      A,(SNDDEV)
        INC     A
        LD      (_fb_akbuf+1),A
        LD      HL,AKPREF*256+2
        JP      _fb_akwrite

; UPALNUM: A upper-cased if a letter; 0 (Z) if not a letter or a digit.
UPALNUM: CP     'a'
        JR      C,UPA1
        CP      'z'+1
        JR      NC,UPA9
        SUB     20H             ; (NZ)
        RET
UPA1:   CP      'A'
        JR      C,UPA2
        CP      'Z'+1
        JR      NC,UPA9
        OR      A
        RET
UPA2:   CP      '0'
        JR      C,UPA9
        CP      '9'+1
        JR      NC,UPA9
        OR      A
        RET
UPA9:   XOR     A
        RET

; SPSTR: the string at HL (not its NUL) to DE. SPUT: A to DE.
SPSTR:  LD      A,(HL)
        OR      A
        RET     Z
        CALL    SPUT
        INC     HL
        JR      SPSTR
SPUT:   LD      (DE),A
        INC     DE
        RET

; AKSAVE: key H = fb_akbuf up to DE.
AKSAVE: PUSH    HL
        EX      DE,HL
        LD      DE,_fb_akbuf
        LD      A,L
        SUB     E
        POP     HL
        LD      L,A
        JP      _fb_akwrite

; SAVENM: key 0 = MYNAME (appkey_save_name).
SAVENM: LD      HL,MYNAME
        LD      DE,_fb_akbuf
        LD      B,NAME_LEN
SVN1:   LD      A,(HL)
        OR      A
        JR      Z,SVN2
        CALL    SPUT
        INC     HL
        DJNZ    SVN1
SVN2:   LD      H,AKNAME
        JR      AKSAVE

; SAVEROOM: key 14H = the build's server and SRVTBL, if it is not ours
; already.
SAVEROOM: LD    A,(KROOM)
        OR      A
        RET     NZ
        LD      DE,_fb_akbuf
        LD      HL,DEFURL       ; "tcp://host:port/?table="
        CALL    SPSTR
        LD      HL,SRVTBL
        CALL    SPSTR
        LD      H,AKROOM
        CALL    AKSAVE
        LD      A,1
        LD      (KROOM),A
        RET

; CLRROOM: key 14H emptied; no room.
CLRROOM: LD     HL,AKROOM*256
        CALL    _fb_akwrite
        XOR     A
        LD      (SRVTBL),A
        LD      (KROOM),A
        RET

; ---- the socket ---------------------------------------------------------------------
; SCLOSE: the socket closed, if it is open; the link down.
SCLOSE: LD      A,(NOPEN)
        OR      A
        JR      Z,SC1
        XOR     A
        LD      (NOPEN),A
        LD      HL,SPEC
        CALL    _fb_close
SC1:    XOR     A
        LD      (NLINK),A
        RET

; SOPEN: the socket "N:TCP://host:port/" (read and write) -- from key
; 14H (KROOM), else DEFSPEC; a STATUS says it is connected (a failed
; open answers fine), and a lone 0 ends whatever came before, so our
; first frame is clean. A = 1 open (NLINK), 0 not.
SOPEN:  CALL    SCLOSE
        LD      A,(KROOM)
        OR      A
        JR      NZ,SO1
        LD      DE,SPEC         ; the build's
        LD      HL,DEFSPEC
        CALL    SPSTR
        JR      SO2
SO1:    LD      B,AKROOM        ; the key again
        CALL    AKREAD
        JR      Z,SOFAIL
        LD      (AKN),A         ; AKN: its length
        LD      DE,SPEC
        CALL    SPECKEY
SO2:    XOR     A
        LD      (DE),A
        LD      HL,SPEC
        CALL    _fb_open        ; L: its unit (0: it failed)
        LD      A,L
        OR      A
        JR      Z,SOFAIL
        LD      (NUNIT),A
        LD      A,1
        LD      (NOPEN),A
        CALL    DWSTAT
        JR      C,SOFAIL1
        LD      A,(DWR+2)
        OR      A
        JR      Z,SOFAIL1
        XOR     A
        LD      (OBUF),A
        LD      HL,OBUF
        LD      E,1
        CALL    DWWRITE
        LD      A,NL_LINK
        LD      (NLINK),A
        LD      A,1
        RET
SOFAIL1: CALL   SCLOSE
SOFAIL: XOR     A
        LD      (NLINK),A
        RET

; SPECKEY: to DE, "N:" + the key's URL (fb_akbuf, AKN bytes) up to its "?"
; (a "/" before it dropped), upper-cased; ":9914" if it has no port; then
; "/".
SPECKEY: LD     HL,_fb_akbuf    ; its end: AKN bytes, or the "?"
        LD      A,(AKN)
        LD      B,A
        LD      C,0
SK1:    LD      A,B
        OR      A
        JR      Z,SK2
        LD      A,(HL)
        OR      A
        JR      Z,SK2
        CP      '?'
        JR      Z,SK2
        INC     HL
        INC     C
        DEC     B
        JR      SK1
SK2:    LD      A,C             ; C: the URL's characters
        OR      A
        JR      Z,SK3
        DEC     HL              ; a "/" last: dropped
        LD      A,(HL)
        CP      '/'
        JR      NZ,SK3
        DEC     C
SK3:    LD      A,'N'
        CALL    SPUT
        LD      A,':'
        CALL    SPUT
        LD      B,0             ; B: its colons
        LD      HL,_fb_akbuf
        LD      A,C
        OR      A
        JR      Z,SK6
SK4:    LD      A,(HL)
        INC     HL
        CP      ':'
        JR      NZ,SK5
        INC     B
SK5:    CP      'a'             ; a..z up
        JR      C,SK5A
        CP      'z'+1
        JR      NC,SK5A
        SUB     20H
SK5A:   CALL    SPUT
        DEC     C
        JR      NZ,SK4
SK6:    LD      A,B             ; "tcp://host": one colon, no port
        CP      2
        JR      NC,SK8
        LD      HL,SPORT
        CALL    SPSTR
SK8:    LD      A,'/'
        JP      SPUT
SPORT:  DB      ":9914",0

; CONN: "CONNECTING", the socket (the build's server: the room list). JOIN:
; the room kept, "JOINING", the socket. A = 1: it is open.
CONN:   LD      HL,SCONN
        LD      DE,SNONE
        CALL    MSGUP
        JP      SOPEN
JOIN:   CALL    SAVEROOM
        LD      HL,SJOIN
        LD      DE,SRVTBL
        CALL    MSGUP
        JP      SOPEN

; ---- messages -----------------------------------------------------------------------
; MSGUP: the two strings at HL and DE alone on the screen.
MSGUP:  PUSH    DE
        PUSH    HL
        CALL    WSCR
        POP     HL
        LD      D,10
        LD      C,ST_HEAD
        CALL    CENTRE
        POP     HL
        LD      D,12
        LD      C,ST_HI
        JP      CENTRE
; MSGKEY: ...and until a key is pressed. MSGFOR: for two seconds.
MSGKEY: CALL    MSGUP
        LD      HL,SFIRE
        LD      D,16
        LD      C,ST_TEXT
        CALL    CENTRE
MSK1:   CALL    FRAME
        CALL    GOKEY
        JP      Z,MSK1
        RET
MSGFOR: CALL    MSGUP
        LD      B,100
MSF1:   PUSH    BC
        CALL    FRAME
        POP     BC
        DEC     B
        JP      NZ,MSF1
        RET

SJOIN:  DB      "JOINING",0
SNOANS: DB      "NO ANSWER",0
SFROM:  DB      "FROM THE SERVER",0
SLOST:  DB      "CONNECTION LOST",0
SAGAIN: DB      "TRYING AGAIN",0
SSAIDNO: DB     "THE SERVER SAID NO",0
SNOROOM: DB     "NO SUCH ROOM",0
SFULL:  DB      "THE ROOM IS FULL",0
SUPDATE: DB     "UPDATE FUJINET GOLF",0
SNOTSRV: DB     "THIS MACHINE IS NOT SERVED",0
SCONN:  DB      "CONNECTING",0
SNONE:  DB      0
SFIRE:  DB      "PRESS SPACE",0

        SECTION bss_user
KROOM:  DEFS    1               ; the lobby's key holds our server and room
AKN:    DEFS    1
NOPEN:  DEFS    1
SPEC:   DEFS    80
        SECTION code_user
