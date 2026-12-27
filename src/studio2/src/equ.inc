; equ.inc -- FujiNet Golf's own numbers on the Studio II. The protocol's are
; in proto.inc (from src/proto.h); the cart's in rt/fujinet.inc; the RAM's in
; ram.inc.

; ---- our shape (server/internal/project/caps_studio2.go) ------------------------
PICW    EQU     64              ; the picture: 64 dots by 96 lines, at the top
PICH    EQU     96
PAR     EQU     210             ; a dot is ~3.3 lines wide
TXTW    EQU     16              ; the server's words we ask for: a row of 16
HZ      EQU     60
SCRIPT_BUF EQU  512
CAT_MAX EQU     768             ; the catalog (src/game.h)
SCN_MAX EQU     0C00H           ; a scene (about 600 bytes, 930 the most seen)
CARD_YOU EQU    115             ; the scorecard's line about us
CPAGE_N EQU     8               ; courses a page of the list
WORDY   EQU     97              ; the words under it: four rows, six lines each

; ---- the cart's images (gfx.inc: server/cmd/s2gen) --------------------------------
IM_PIC  EQU     0               ; 0-31: the picture, eight across, four down
IM_GAUGE EQU    32              ; 32-35: the empty gauge; 36: a row of it
IM_GROW EQU     36
IM_PIN  EQU     38              ; the pin, its mask (each thing: lit, mask)
IM_GOLF EQU     40              ; 40-79: five poses of four
IM_BALL EQU     80              ; 80-85: three sizes
IM_AIM  EQU     86
IM_MARK EQU     88
IM_SHAD EQU     90
IM_N    EQU     52              ; (those loaded once, from IM_GOLF)
; ---- the sprites, the last on top -----------------------------------------------------
SP_PIN  EQU     0
SP_SHAD EQU     1
SP_BALL EQU     2
SP_AIM  EQU     3
SP_GOLF EQU     4               ; 4-7
SP_MARK EQU     8

; ---- the swing (src/play.c) ----------------------------------------------------------
P_IDLE  EQU     0               ; MODE
P_AIM   EQU     1
P_UP    EQU     2
P_DOWN  EQU     3
P_SENT  EQU     4
BAR_N   EQU     66              ; the gauge's steps, a row and a half and a jiffy each
SNAP_LATE EQU   8               ; this late (or early) is the whole mistake
LATE_END EQU    20              ; the mark is off the gauge's foot
AIM_STEP EQU    4               ; quarter dots
AIM_FIRST EQU   12              ; jiffies a key is held before the mark runs
EDGE_HOLD EQU   24              ; ...at the picture's edge before the view turns
SWING_J EQU     10              ; the golfer's downswing
MSG_J   EQU     150             ; a message stays
LEAVE_J EQU     180             ; a second 0 leaves the round
PICK_J  EQU     30              ; a course chosen this long is asked for

; ---- the network ----------------------------------------------------------------------
NETDEV  EQU     71H             ; N1:
NCOPEN  EQU     4FH
NCCLOSE EQU     43H
NCREAD  EQU     52H
NCSTAT  EQU     53H
NCWRITE EQU     57H
NMRW    EQU     0CH             ; OPEN mode: read and write
FCACK   EQU     06H
FCCKEY  EQU     0DBH            ; CLOSE_APPKEY
FCOKEY  EQU     0DCH            ; OPEN_APPKEY
FCRKEY  EQU     0DDH            ; READ_APPKEY
FCWKEY  EQU     0DEH            ; WRITE_APPKEY
AK_CREATOR EQU  1               ; the lobby's keys: creator 1, app 1
AK_APP  EQU     1
AK_NAME EQU     0               ; our name
AK_ROOM EQU     GOLF_APPKEY     ; ours: tcp://host:port/?table=id
MAX_ROOMS EQU   8
NONE    EQU     0FFH

; the messages (boot.inc MSGTAB)
M_JOIN  EQU     0
M_NOANS EQU     1
M_LOST  EQU     2
M_NOROOM EQU    3
M_VERSION EQU   4
M_CONN  EQU     5
M_QUIET EQU     6
M_FULL  EQU     7
M_CAPS  EQU     8
