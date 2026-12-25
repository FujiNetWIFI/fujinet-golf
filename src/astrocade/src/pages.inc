; pages.inc -- which page holds what (golf.asm lays them out). Page 1 is
; the resident half (3000H-3AFFH), never selected.
PG_BOOT  EQU    0               ; the main loop; the appkeys, the socket, messages
PG_NET   EQU    2               ; the link: a step a frame; the picture's decoder
PG_VIEW  EQU    3               ; what is drawn on the picture: the things, the gauge
PG_PLAY  EQU    4               ; a hole: the words, the aim, the swing, the script
PG_MENU  EQU    5               ; the title, the name, the rooms
PG_ROOM  EQU    6               ; the waiting room, the settings, the courses
PG_CARD  EQU    7               ; the scorecard
PG_CAT   EQU    8               ; the catalog (the server's, in ROM)
PG_SND   EQU    9               ; the sound: its tables and its tick
PG_TEST  EQU    10              ; the rigs' offline scenes, the fixture (a TEST build's)
NPAGES   EQU    10+TEST

; the boot page's entries
E_KEYS   EQU    E_ENTER         ; the lobby's appkeys read: MYNAME, SRVTBL, FL_ROOM
E_SAVENM EQU    E_EXTRA         ; key 0 = MYNAME
E_CONN   EQU    E_EXTRA+3       ; "CONNECTING", the socket: A = 1 open
E_JOIN   EQU    E_EXTRA+6       ; the room kept, "JOINING", the socket: A = 1
E_CLOSE  EQU    E_EXTRA+9       ; the socket closed
E_CLRRM  EQU    E_EXTRA+12      ; the room's key emptied, no room
E_MSG    EQU    E_EXTRA+15      ; message MSGID
E_FAIL   EQU    E_EXTRA+18      ; the socket closed, message MSGID (b7: the room forgotten)
; the link's
E_HELLO  EQU    E_STATE         ; in a room: the state zeroed, HELLO
E_INIT   EQU    E_TICK          ; a fresh link's counters
E_DONE   EQU    E_EXTRA         ; the segment played: D owed
E_RESYNC EQU    E_EXTRA+3       ; everything again, whole
E_CRS    EQU    E_EXTRA+6       ; the course list's page from place DE
E_VNEW   EQU    E_EXTRA+9       ; (the rigs') a scene begins
E_VFEED  EQU    E_EXTRA+12      ; (the rigs') its next B bytes at DE
; the view's
E_TOFF   EQU    PGENT           ; the things off the picture
E_TON    EQU    PGENT+3         ; on again, where the game says
E_GUP    EQU    PGENT+6         ; the gauge up: B its fill, C its mark's height + GLOW + 1 (0: none)
E_GDN    EQU    PGENT+9         ; the gauge down
E_AOFF   EQU    PGENT+12        ; the ball and the aim mark off (the golfer stays)
E_AON    EQU    PGENT+15        ; on again
E_BOFF   EQU    PGENT+18        ; the ball off
E_BON    EQU    PGENT+21        ; on again
E_SEAT   EQU    PGENT+24        ; the bands' colour B becomes C (the golfer's: whose shot it is)
; the hole's
E_PESC   EQU    E_EXTRA         ; C: A = 1 if it closed something (the card, the map)
; the catalog's
E_CSTR   EQU    PGENT           ; a name into WORK: B the list (CL_*), C its number (D: a setting)
E_CNUM   EQU    PGENT+3         ; a number: B 0 the clubs' count (A), 1 club C's carry (HL),
                                ;  2 setting C's choices (A)
CL_CLUB  EQU    0
CL_LIE   EQU    1
CL_TIER  EQU    2
CL_MSG   EQU    3
CL_SETL  EQU    4               ; setting C's label
CL_SETV  EQU    5               ; setting D's choice C

; the boot page's messages (MSGID)
M_JOIN   EQU    0
M_NOANS  EQU    1
M_LOST   EQU    2
M_NOROOM EQU    3
M_VERSION EQU   4
M_CONN   EQU    5
M_QUIET  EQU    6               ; (none)
M_CAPS   EQU    7
M_STALE  EQU    8               ; the server's words are newer than ours
