; equ.inc -- constants: the console, the cartridge, the screen.

; ---- P1 (all active low but COPY and LUM) ----
; Main code runs with external RAM and the cart on the bus; the interrupts
; switch to the VDC and put P1 back. COPY low always, or the cart's write
; strobe is gated off. The bank bits stay high: pages are picked through the
; mailbox (CODEBANK), not by P10/P11.
P1_MAIN equ 0AFh                ; XRAM + cart selected, VDC parked
P1_VDC  equ 0B7h                ; VDC selected
P1_JOY  equ 0BBh                ; keyboard scanner (joystick) selected

; ---- the mailbox (fuji_mailbox.h, protocol 2) ----
FN_W_REGSEL     equ 0E0h
FN_W_REGDATA    equ 0E1h
FN_W_DATA       equ 0E2h
FN_W_SEQ        equ 0E3h
FN_REG_DEVICE   equ 000h
FN_REG_CMD      equ 001h
FN_REG_NPARAM   equ 002h
FN_REG_DATA_RST equ 005h
FN_REG_CODEBANK equ 008h
FN_REG_POKE_LO  equ 00Ah
FN_REG_POKE_HI  equ 00Bh
FN_REG_POKE     equ 00Ch
FN_REG_RXWIN    equ 00Dh
FN_R_ACKSEQ     equ 0F20h
FN_R_STATUS     equ 0F21h
FN_R_ERR        equ 0F22h
FN_R_REPLY_CMD  equ 0F23h
FN_R_RXLEN_LO   equ 0F24h
FN_R_RXLEN_HI   equ 0F25h
FN_R_MAGIC0     equ 0F29h
FN_R_MAGIC1     equ 0F2Ah
FN_R_PROTO_VER  equ 0F2Bh
FN_R_DATA       equ 0F30h       ; the read window: 208 bytes from RXWIN*16
FN_PROTO_VER    equ 2
O2_APP_HDR      equ 0F30h
O2_APP_VERSION  equ 1

; ---- the VDC's registers ----
; The colour register ($A3): bits 5-3 the background (black, blue, green,
; cyan, red, violet, yellow, white), bits 2-0 the grid, bit 6 the grid
; bright. The control register ($A0):
CTL_OFF equ 0
CTL_FG  equ vdc_ctrl_fore                               ; objects only
CTL_PIC equ vdc_ctrl_fill|vdc_ctrl_fore|vdc_ctrl_grid   ; objects, filled cells

SPR_OFF equ 0F8h                ; a sprite's Y below the screen

; ---- the screen (server/internal/o2) ----
Y_PIC   equ 24                  ; the picture's row 0; its columns begin at
X_PIC   equ 8                   ; this X register (an object draws 5 right)
COLS    equ 10                  ; the grid's columns
NBANDS  equ 11                  ; the picture's 9 after row 0's, its end, the
                                ; second words
NLOADS  equ 3                   ; the grid's loads after row 0's
NVIEW   equ 7                   ; singles that are the picture's; the other
NGAUGE  equ 5                   ; five the gauge's
PALPASS equ 565                 ; pal_check: passes a frame from which a
                                ; console is PAL (NTSC ~443, PAL ~686)

BAND_END equ 1                  ; band.inc
BAND_ROW equ 2

; ---- the FujiNet's devices and commands ----
FUJI_DEVICEID   equ 070h
NET_DEVICEID    equ 071h
FC_ACK          equ 006h
FC_AKOPEN       equ 0DCh
FC_AKREAD       equ 0DDh
FC_AKWRITE      equ 0DEh
NC_OPEN         equ 04Fh
NC_CLOSE        equ 043h
NC_READ         equ 052h
NC_WRITE        equ 057h
NC_STATUS       equ 053h
NM_RW           equ 00Ch

; ---- the keyboard (the BIOS's numbers) ----
K_SPACE equ 00Ch
K_S     equ 019h
K_M     equ 026h
K_W     equ 011h
K_P     equ 00Fh
REP_FIRST equ 18              ; inpoll.inc: passes before a stick repeats
K_YES   equ 02Ch
K_NO    equ 02Dh
K_CLR   equ 02Eh
K_ENT   equ 02Fh

; ---- the link (net.inc) ----
NL_LINK   equ 1                 ; the socket is open
NL_JOINED equ 2                 ; HELLO sent
NL_HEARD  equ 4                 ; ...and answered
NL_LOST   equ 8                 ; a frame was bad: no commit counts until a whole
                                ; STATE begins
EV_STATE  equ 1                 ; a STATE is whole
EV_ERROR  equ 2                 ; NERR
EV_LOST   equ 4                 ; the link is gone
EV_SCENE  equ 8                 ; a scene is whole
EV_LIST   equ 8                 ; (a text screen) a room, a course has come
NK_WRITE  equ 1
NK_READ   equ 2
NK_STATUS equ 3
TX_HELLO  equ 1                 ; TXF
TX_ACT    equ 2                 ; AACT, AARG1, AARG2
TX_SWING  equ 4
TX_CLUB   equ 8
TX_AIM    equ 10h
TX_DONE   equ 20h
TX_RESYNC equ 40h
TX_CREDIT equ 80h
TG_PING   equ 1                 ; TXG
TG_ROOMS  equ 2
TG_COURSES equ 4
TG_BYE    equ 8
H_BLANK   equ 1                 ; DHOLD: a new scene: the picture must go first
H_SEG     equ 2                 ; ...a segment waits, or the last one plays
H_SOFT    equ 4                 ; a segment plays, another comes: the decoder
                                ; may write behind the player (PPC), no more
DF_BLK    equ 1                 ; DFLAG: past the frame's first block
DF_255    equ 2                 ; ...the block was a full one: no zero after it

; ---- the hole (hole.inc) ----
VF_WHOLE equ 1                  ; VFLAGS: the scene is here,
VF_NEW   equ 2                  ; ...not yet set out
VF_MAP   equ 4                  ; ...it is a map,
VF_PUTT  equ 8                  ; ...a green
VF_GUT   equ 10h                ; the gauge is up, the grid's first column off
HD_ROW0  equ 1                  ; STCH, HUDD: the first row of words,
HD_ROW1  equ 2                  ; ...the second
HD_MSG   equ 4                  ; STCH: a message
HD_TEXT  equ 80h                ; ...what a text screen shows
PM_IDLE  equ 0                  ; PMODE: not our shot,
PM_AIM   equ 1                  ; ...we aim,
PM_UP    equ 2                  ; ...the gauge rises,
PM_DOWN  equ 3                  ; ...the mark falls,
PM_SENT  equ 4                  ; ...the swing is told
HF_PLAY  equ 1                  ; HFLAGS: a script plays,
HF_SWUNG equ 2                  ; ...or has, in this scene: things stay

AIM_STEP  equ 4                 ; quarter pixels
AIM_FIRST equ 12                ; passes the stick is held before the mark runs
AIM_TELL  equ 30                ; ...between two tellings
EDGE_HOLD equ 24                ; ...at the mark's end before the view turns
POSE1     equ 20                ; the gauge's rows over which he is half way
POSE2     equ 60                ; back, at the top
SNAP_LATE equ 8                 ; sixtieths that are the whole mistake
SWING_T   equ 10                ; ...of the downswing
MSGSHOW   equ 240               ; passes a message shows
SENT_WAIT equ 240               ; ...a swing may go without a flight

; ---- a text screen (txt.inc) ----
TXROWS   equ 7                  ; rows of 16 letters,
TXROW    equ 32                 ; ...two bytes each, in page $5 from here on,
TXPITCH  equ 32                 ; ...lines apart, the first at Y_PIC
L_TX     equ Y_PIC+14           ; the line the second row's writes begin at
X_MARKED equ X_PIC+6             ; the ball's X beside a row
TX_NONE  equ 0                  ; TXTM: none (the picture and its two rows)
TX_ROOM  equ 1                  ; ...the rooms
TX_WAIT  equ 2                  ; ...the waiting room
TX_SET   equ 3                  ; ...its settings
TX_CARD  equ 4                  ; ...the scorecard
TX_ASK   equ 5                  ; ...play or watch?
VYOU     equ 3                  ; the scorecard's view of who we are
MAX_ROOMS equ 7                 ; kept of the list (from ST to SCRIPT's end)
CRS_PAGE equ 8                  ; the courses a frame L asks for
CARD_LEN equ (1+SEATS)*MAX_HOLES/2 ; the pars, then each seat's strokes: 4 bits a
                                ; hole; SCRIPT, then VHDR
KH_NAME  equ 1                  ; KHAVE: the appkeys had the name,
KH_ROOM  equ 2                  ; ...and the room
KH_WATCH equ 4                  ; we said WATCH, or stood up since

; ---- the pages ----
PG_BOOT equ 0
E_ASK   equ 1
PG_NET  equ 1                   ; net.inc: the link
N_STEP  equ 0
N_INIT  equ 1
N_HELLO equ 2
N_TEXT  equ 3                   ; a byte of a row of words (DTMP)
N_TEND  equ 4                   ; ...the row is whole
PG_DEC  equ 2                   ; dec.inc: its decoder
D_STEP  equ 0
D_BACK  equ 1                   ; ...from N_TEXT, N_TEND, which it jumped to
D_TEND  equ 2
DEC_DROP equ 04Ch           ; dec.inc's P_DROP, for net.inc
WATCH_LEN equ 6                 ; what is kept of who is watching
PG_CTL  equ 3                   ; ctl.inc: the appkeys, the socket
K_LOAD  equ 0
C_OPEN  equ 1
C_CLOSE equ 2
K_NAME  equ 3
K_ROOM  equ 4
K_CLEAR equ 5
K_LEAVE equ 6
PG_HOLE equ 4                   ; hole.inc: a hole
E_HOLE  equ 0
PG_THNG equ 5                   ; thing.inc: what stands on the picture
T_BLANK equ 0
T_PLACE equ 1
T_SHOW  equ 2
T_REST  equ 3
T_AIM   equ 4
T_GON   equ 5
T_GOFF  equ 6
T_GAUGE equ 7
T_POSE  equ 8
T_NOAIM equ 9
PG_WORD equ 6                   ; words.inc: the two rows
W_ROW0  equ 0
W_ROW1  equ 1
W_LINE  equ 2
PG_PLYR equ 7                   ; plyr.inc: a shot
P_START equ 0
P_STEP  equ 1
P_DRAW  equ 2
P_AUTO  equ 3
PG_TEXT equ 8                   ; txt.inc: the text screens' display
X_ON    equ 0
X_OFF   equ 1
X_ROW   equ 2
X_IN    equ 3
X_SYNC  equ 4
X_MARK  equ 5
PG_TITL equ 9                   ; titl.inc: the title, the name, sitting down
E_START equ 0
E_LOST  equ 1
E_NONE  equ 2
E_JOIN  equ 3
E_LEAVE equ 4
E_TITLE equ 5
E_PIC   equ 6                   ; the title's picture again, then r5 (PD_*)
PD_JOIN equ 3
PD_NOGO equ 6
PG_ROOM equ 10                  ; room.inc: the list of rooms
E_ROOM  equ 0
PG_WAIT equ 11                  ; wait.inc: the waiting room
E_WAIT  equ 0
E_BACK  equ 1
PG_CARD equ 12                  ; card.inc: the scorecard
E_CARD  equ 0
E_PEEK  equ 1
PG_SETS equ 13                  ; sets.inc: the round's settings
E_SETS  equ 0
PG_SND  equ 14                  ; snd.inc: the sounds, the title's tune
S_STEP  equ 0
S_HOOK  equ 1
S_ON    equ 2
S_PLAY  equ 3
S_OFF   equ 4
