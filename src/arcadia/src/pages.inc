; pages.inc -- which page holds what (golf.asm includes each page's file).
PG_BOOT  EQU    0               ; start-up checks, appkeys, the socket, messages
PG_MENU  EQU    1               ; the title, the name, the rooms
PG_NET   EQU    2               ; the link: a step a frame
PG_SEND  EQU    3               ; its sending side (NPOST's FARPG)
PG_ROOM  EQU    4               ; the waiting room: the course, who is here
PG_HOLE  EQU    5               ; the hole: the turn, the aim, the gauge
PG_CARD  EQU    6               ; the scorecard
PG_PIC   EQU    7               ; the scene decoded and drawn
PG_THG   EQU    8               ; what stands on it: the pin, the golfer, the marks
PG_GAU   EQU    9               ; the gauge's cells; the shot by itself (the rigs')
PG_WRD   EQU    10              ; the words under it
PG_SCR   EQU    11              ; the shot's script: the ball in the air
PG_SETS  EQU    12              ; the waiting room's settings
PG_SND   EQU    13              ; the sound's notes (the vblank reads them)
PG_SNDT  EQU    14              ; the title's notes
NPAGES   EQU    15
PG_TEST  EQU    15              ; the rigs' offline scenes (a TEST build's only)
PHFIRST  EQU    PG_ROOM         ; the pages main.inc's tables name (checkdepth)
PHLAST   EQU    PG_CARD

; the boot page's entries
E_SAVENM EQU    E_EXTRA         ; key 0 = MYNAME
E_CONN   EQU    E_EXTRA+3       ; "CONNECTING", the socket: R0 = 1 open
E_JOIN   EQU    E_EXTRA+6       ; the room kept, "JOINING", the socket: R0 = 1
E_CLOSE  EQU    E_EXTRA+9       ; the socket closed
E_CLRRM  EQU    E_EXTRA+12      ; key 0x14 emptied, no room
E_FAIL   EQU    E_EXTRA+15      ; the socket closed, message R2 (b7: the room forgotten)
; the link's
E_HELLO  EQU    E_STATE         ; in a room: counters, the state zeroed, HELLO
E_INIT   EQU    E_TICK          ; a fresh link's counters (the room list)
E_DONE   EQU    E_EXTRA         ; the segment played: D owed
E_LIST   EQU    E_EXTRA+3       ; the courses from CRSAT on asked for
; the hole's
E_BACK   EQU    E_EXTRA         ; Clear: R0 = 1 if it shut the map, or warned
E_AGAIN  EQU    E_EXTRA+3       ; shown again after the scorecard
; the picture's
E_BYTE   EQU    0               ; the scene's next byte: R2
E_NEW    EQU    3               ; a scene begins: R2 its sv
; the things' (p_thg.inc)
E_PIN    EQU    0               ; the pin, R2 rows high, where the scene has it
E_GOLF   EQU    3               ; the golfer in pose R2 (NOBODY: off)
E_AIM    EQU    6               ; the aim mark at R2 quarter blocks
E_AIMOFF EQU    9               ; the third sprite off
; the gauge's (p_gau.inc)
E_GAUGE  EQU    0               ; the gauge filled to height R2: R2 its power
E_GAUOUT EQU    3               ;  it gone, and its falling mark
E_FALL   EQU    6               ; its mark at height R2 - GGLOW
E_AUTO   EQU    9               ; the rigs': the power our shot wants: R2
; the words' (p_wrd.inc)
E_HUD    EQU    0               ; both rows
E_PWR    EQU    3               ; the power's number
E_SCREEN EQU    6               ; the hole's screen, empty
; the flight's (p_scr.inc)
E_PLAY   EQU    3               ; the segment in SCRIPT begins (E_ENTER: a pass of it)
E_BALL   EQU    6               ; the ball at rest: column BCOL, row BROW; size R2 (0: off)
; the settings' (p_sets.inc)
E_SALL   EQU    0               ; the screen of them
E_SLINE  EQU    3               ; line WI of it
E_SCHG   EQU    6               ; the chosen one's value changed: R2 D_LEFT/D_RIGHT

; the boot page's messages (R2 to E_FAIL; MSGID)
M_JOIN   EQU    0
M_NOANS  EQU    1
M_LOST   EQU    2
M_NOROOM EQU    3
M_VERSION EQU   4
M_CONN   EQU    5
M_QUIET  EQU    6               ; (none)
M_CAPS   EQU    7
M_FULL   EQU    8
