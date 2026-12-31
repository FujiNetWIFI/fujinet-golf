; gdefs.inc -- what every bank of the FujiNet Golf 2600 client agrees on.
; EQUATES ONLY: included before the ORG, next to vcs.inc and fujinet.inc.
;
; THE ZERO PAGE IS THE BINDING LIMIT: 128 bytes with the stack. Cells that
; last are allocated in order from $80 by VAR; what is left above them is
; the POOL, which the kernel's cells (set in a frame's vblank, after its
; hops) and every hop's scratch share.
;
; The cartridge's planes ($1800-$1AFF, 768 bytes) are the rest of the memory
; a client can read, and a blit is the only way to write them. They hold the
; picture: a row is eight bytes (COLUBK, COLUPF, PF0 PF1 PF2 left, PF0 PF1
; PF2 right), a page's rows ending at its last byte; and the client's own
; bytes in what two pages have left. The text of the cartridge's 36-column
; kernel, which stays on, is where the words are: fourteen rows on a screen
; of words, its last two under the picture.
RA      EQU     $1800           ; zone A: rows 0-23 at RA+64..
RB      EQU     $1900           ; zone B: rows 24-55
RC      EQU     $1A00           ; zone C: rows 56-79 at RC+64..
ROWLEN  EQU     8
ZONEA0  EQU     64              ; a short zone's first row's offset in its page

; ---------------- the banks (32K: fifteen 2K banks + the fixed half) ----
BKBOOT  EQU     0               ; cold start, the appkeys, the kernel's glyphs
BKKERN  EQU     1               ; the picture's kernel: the flag, the pole, the dot, the golfer
BKFRAME EQU     2               ; the picture's frame: its vblank and its overscan;
BKSND   EQU     2               ;   and the sound (a hop of every screen's overscan)
BKSWING EQU     3               ; the picture's kernel with the gauge
BKNET   EQU     4               ; the link: transactions, frames out
BKDEC   EQU     5               ; frames in: the state, the rooms, the courses
BKSCN   EQU     6               ; frames in: the scene into the planes, the script
BKSCR   EQU     7               ; the screens of words: their frame, their rows
BKPLAY  EQU     8               ; the input, which screen shows, the menus
BKHOLE  EQU     9               ; the hole: the aim, the club, the gauge, the words under it
BKPLYR  EQU     10              ; a shot's script, played
BKWORDS EQU     11              ; the hole's two rows of words
BKKEYS  EQU     12              ; the name keyboard
BKCARD  EQU     13              ; the waiting room's, the settings' and the scorecard's rows
BKTEST  EQU     14              ; (TEST builds) the rig's hooks
NBANKS  EQU     15

MGOTO   EQU     FNTAIL          ; the trampoline, first thing in the tail
KGO     EQU     MGOTO+3         ; the same switch, the stack left alone

; A bank switch is a jump; where the bank entered carries on is data in MENT.
ENCOLD  EQU     0               ; boot: power-on
ENFRAME EQU     1               ; a display bank: carry on into the next frame
ENWORK  EQU     2               ; a work bank: this frame's overscan hop
ENENTER EQU     3               ; a display bank: a new screen, set it up
ENVB    EQU     4               ; a work bank: the vblank's hop; a display bank: back from it
ENOVER  EQU     5               ; the frame bank: the kernel is done, the overscan
ENWORDS EQU     6               ; a kernel bank: the words alone (the picture was blank)
ENSAVE  EQU     7               ; boot: write the appkeys, then the screen again
ENLINK  EQU     8               ; a display bank: a blank frame, its time the link's
ENBLANK EQU     9               ; a display bank: the rest of a blank frame
ENRESET EQU     10              ; boot: RESET: the title (the room forgotten)
ENREDO  EQU     11              ; the screens bank: the rest of a blank frame, then ENRESUME
ENRESUME EQU    14              ; the screens bank: on with the set-up (HUDD: how far it is)
ENPTRS  EQU     13              ; the frame bank: the kernel's pointers (the things are settled), then the decoder
ENAGAIN EQU     12              ; boot: from the start again (the link dropped): the lobby's keys, the room
; MRET = (bank << 4) | entry code: where the last work bank hands back to

; ---------------- zero page ----------------
ZPC     SET     $80
VAR     MACRO   name,size
name    EQU     ZPC
ZPC     SET     ZPC+size
        ENDM

; TLEFT -- A = the timer's ticks left; to OUT if it has run out. INTIM read
; after the underflow clears the latch the frame's end is waited for by, and
; the timer can run out between the look at the latch and the read: the
; latch is then put back (without it the frame ends a whole turn of the
; timer later).
TLEFT   MACRO   out
        bit     TIMINT
        bmi     out
        lda     INTIM
        cmp     #$F0            ; (no timer a hop looks at is set this high)
        bcc     TLOK
        lda     #1
        sta     TIM1T
        bne     out
TLOK:
        ENDM

; the system
        VAR     FNSEQ,1         ; the sequence a transaction waits for
        VAR     MTMP,1          ; scratch: any routine may clobber it
        VAR     MTMP2,1
        VAR     MENT,1          ; EN*: what the bank entered should do
        VAR     MRET,1          ; where a work bank hands back to
        VAR     MFRAME,1        ; free-running frame counter
        VAR     INCUR,1         ; input levels, active high: IN_*
        VAR     INPREV,1
        VAR     MSCR,1          ; the screen showing (SN_*)
; sound
        VAR     SNDE,1          ; the effect's step (0: none)
        VAR     SNDT,1          ; the tune's step (0: none)
        VAR     SNDC,1          ; the tune's note clock
; the link
        VAR     LREQ,1          ; the transaction in flight (LQ_*), 0 = none, $FF held
        VAR     LTMO,1          ; frames it has been out
        VAR     LPOLL,1         ; frames until the next STATUS
        VAR     LPING,1         ; keepalive clock (2-frame units)
        VAR     LQUIET,1        ; nothing has come for this long (4-frame units)
        VAR     LCRED,1         ; bytes taken from the stream, mod 256
        VAR     LCRSNT,1        ; ...as last told to the server
        VAR     LFLAGS,1        ; LF_*
        VAR     LF2,1           ; LF2_*
        VAR     LACT,1          ; the queued action (ACT_*), 0 = none
        VAR     LASEQ,1         ; the last action's sequence
        VAR     LARG,1          ; its arguments
        VAR     LARG2,1
        VAR     DSID,1          ; the script segment held: its shot,
        VAR     DSEG,1          ;   its number
; the game
        VAR     PHASE,1         ; the phase, as of the last commit
        VAR     MYSEAT,1        ; $FF: watching
        VAR     RFLAGS,1        ; RF_*: what changed
        VAR     MSEL,1          ; a menu's cursor
        VAR     MSHOW,1         ; ...as drawn ($FF: draw again)
        VAR     MTIME,1         ; a screen's clock
; the decoder between frames
        VAR     RPOS,1          ; the next reply byte
        VAR     RLEFT,1         ; reply bytes still to decode
        VAR     DST,1           ; 0: between frames
        VAR     DCNTP,1         ; the COBS block's bytes left
        VAR     DS1P,1          ; the sums so far
        VAR     DS2P,1
        VAR     DTYP,1          ; the frame's type
        VAR     DHN,1           ; the next payload byte's index (0: the type)
        VAR     DH1,1           ; the two newest bytes, held back: a frame's
        VAR     DH2,1           ;   last two are its sums
        VAR     DHB,1           ; how many are held (0-2)
        VAR     DOFFL,1         ; a state run's offset; a scene's bytes so far
        VAR     DOFFH,1
        VAR     DQLEN,1         ; a state run's bytes left
        VAR     DX0,1           ; the frame's own cells
        VAR     DX1,1
        VAR     DX2,1
        VAR     DX3,1
; the scene as it is decoded; the player's cells while a script plays (a
; new scene stops the script, and a script starts in a whole scene)
        VAR     ZSCN,16
; the picture's things
        VAR     VSV,1           ; the scene in the planes (or coming into them)
        VAR     VFLAGS,1        ; VF_*
        VAR     PINX,1          ; the pin's colour clock
        VAR     PINTOP,1        ; its top row ($FF: none)
        VAR     PINW,1          ; NUSIZ1 for it: a near pin's player and missile are doubled
        VAR     DOTX,1          ; the dot's colour clock
        VAR     DOTY,1          ; its foot's row ($FF: none)
        VAR     DOTW,1          ; NUSIZ0 for it; bit 0: one row (the ball), not three (the mark)
        VAR     DOTC,1          ; its colour
        VAR     POSE,1          ; the golfer's pose ($FF: the ball at rest alone; $FE: nothing)
        VAR     SEATI,1         ; whose colour he wears
        VAR     GLEVEL,1        ; the gauge's level, rows above the line
        VAR     GMARKH,1        ; the mark's height ($80: none)
        VAR     KMODE,1         ; the kernel: KM_*
; the hole
        VAR     MODE,1          ; PM_*
        VAR     CLUB,1          ; the club in hand
        VAR     AIM,1           ; the aim mark, colour clocks
        VAR     HA,1            ; aiming: frames the stick is held; the gauge: its sixtieths up
        VAR     HB,1            ; aiming: frames at the edge; the gauge: 1 rising
        VAR     HC,1            ; aiming: frames since the aim was told; the gauge: the mark's sixtieths
        VAR     HD,1            ; aiming: the aim as told; the gauge: its rows when the power was taken
        VAR     LEVEL,1         ; the power taken, per cent
        VAR     SNAP,1          ; the swing's timing
        VAR     SHOTKEY,1       ; the turn our aim began in
        VAR     WAITSV,1        ; no swing until this scene is replaced (0: none)
        VAR     PLACED,1        ; the scene whose things are set out
        VAR     HFLAGS,1        ; HF_*
        VAR     HUDD,1          ; the rows of words due (bit 0 the first, bit 1 the second)
        VAR     MSGT,1          ; frames the last message still shows (2-frame units)
        VAR     T60,1           ; PAL: the frames toward an extra sixtieth
PERSIST EQU     ZPC

; ---------------- the pool ----------------
POOL    EQU     ZPC
STKLOW  EQU     $F8             ; the stack is $F8-$FF (8 bytes: four calls deep)
POOLEND EQU     STKLOW
; the kernel's cells (the frame bank sets them after the vblank's hops)
FLAGP   EQU     POOL+0          ; 2: the flag's strip
DOTP    EQU     POOL+2          ; 2: the dot's
GOLFP0  EQU     POOL+4          ; 2: the golfer's left half
GOLFP1  EQU     POOL+6          ; 2:   and right
FILLP   EQU     POOL+8          ; 2: the gauge's fill
LOWC    EQU     POOL+10         ; the players' colour in zone C
; a hop's scratch. A frame out is built in RAW; FNBEG's cells lie over it
; (FNBEG is done with them by then)
RAW     EQU     POOL+0          ; 12
FNDEV   EQU     POOL+0
FNCMD   EQU     POOL+1
FNNPR   EQU     POOL+2
FNTMO   EQU     POOL+3
FNCNT   EQU     POOL+4
KT0     EQU     POOL+12
KT1     EQU     POOL+13
KT2     EQU     POOL+14
KT3     EQU     POOL+15
BPTR    EQU     POOL+16         ; 2: a ROM pointer
BCNT    EQU     POOL+18
CBD     EQU     POOL+19         ; 2: a blit's destination
CBC     EQU     POOL+21         ;   and count
DMIN    EQU     POOL+22         ; the ticks the decoder leaves on the timer
        IF      POOL+23 > POOLEND
        ERROR   "the zero page overruns the stack"
        ENDIF
ZPFREE  EQU     POOLEND-POOL-23 ; (the ledger: bytes nothing uses)

; the scene decoder's cells (ZSCN)
VROW    EQU     ZSCN+0          ; the next row to write
VXP     EQU     ZSCN+1          ; the pixels of it decoded
VINK    EQU     ZSCN+2          ; the ink of the last run; bit 7: a long run's length comes next
VBK     EQU     ZSCN+3          ; the band the rows are in
VBN     EQU     ZSCN+4          ; how many bands
VSTG    EQU     ZSCN+5          ; bytes staged in the path buffer
VREP    EQU     ZSCN+6          ; rows still to repeat
VPART   EQU     ZSCN+7          ; the scene's part being read (VP_*)
VLEFT   EQU     ZSCN+8          ; band table bytes left
ROWBUF  EQU     ZSCN+9          ; 6: the row's playfield bytes
        IF      ROWBUF+6 > ZSCN+16
        ERROR   "the scene decoder's cells overrun ZSCN"
        ENDIF
; the player's (ZSCN)
PPC     EQU     ZSCN+0          ; the script's next byte
PNFLY   EQU     ZSCN+1          ; frames the ball still flies as it does
PNWAIT  EQU     ZSCN+2          ; frames still to wait
PSWING  EQU     ZSCN+3          ; the golfer's swing: frames left
PSIZE   EQU     ZSCN+4          ; the ball's size (0 hidden)
BXF     EQU     ZSCN+5          ; the ball: x, 256ths of a pixel,
BXI     EQU     ZSCN+6          ;   pixels,
BYF     EQU     ZSCN+7          ;   y 8.8
BYI     EQU     ZSCN+8
PVX     EQU     ZSCN+9          ; 2: its speeds, 8.8 a frame
PVY     EQU     ZSCN+11         ; 2

VF_WHOLE EQU    $80             ; the scene is all in the planes
VF_OPEN EQU     $40             ; one is coming in
VF_MAP  EQU     $01             ; (whole) it is the map
VF_PUTT EQU     $02             ; (whole) it is a putt's
VF_REST EQU     $04             ; (whole) it has a ball at rest
VP_HDR  EQU     0               ; a scene's parts: its header,
VP_NB   EQU     1               ;   the count of bands,
VP_BAND EQU     2               ;   their table,
VP_ROWS EQU     3               ;   the rows of runs,
VP_DONE EQU     4               ;   nothing more
VP_BAD  EQU     5               ;   (a frame of it was lost)

KM_AIM  EQU     0               ; the flag, the pole, the dot, the golfer
KM_SWING EQU    1               ; the gauge in place of the flag

PM_IDLE EQU     0               ; not our shot
PM_AIM  EQU     1               ; ours: the mark, the club
PM_UP   EQU     2               ; the gauge rises
PM_DOWN EQU     3               ; the mark falls
PM_SENT EQU     4               ; the swing is on its way

HF_PLAY EQU     $01             ; a script segment plays
HF_MAP  EQU     $02             ; the map was asked for
HF_CLUB EQU     $04             ; the club changed: tell the server
HF_LOAD EQU     $08             ; this frame's picture is blank: its time was the hops'
HF_CARD EQU     $10             ; the scorecard is up over the hole
HF_SWUNG EQU    $20             ; the golfer has swung at this ball
HF_TURN EQU     $40             ; the view is to turn: bit 7 says which way
HF_RIGHT EQU    $80

; ---------------- the link ----------------
LQ_NONE EQU     0
LQ_WRITE EQU    1
LQ_STAT EQU     2
LQ_READ EQU     3
LQ_OPEN EQU     4
LF_CONN EQU     $01             ; the socket is open
LF_HELLO EQU    $02             ; a HELLO must go out
LF_RESYNC EQU   $04             ; an R must go out: everything again
LF_GOT  EQU     $08             ; a state has been committed
LF_HOLD EQU     $10             ; nothing is posted: a script plays, or the gauge is up
LF_LOST EQU     $20             ; the link is dead
LF_LIST EQU     $40             ; a T (list rooms) must go out
LF_BYE  EQU     $80             ; a B must go out
LF2_DONE EQU    $01             ; a D must go out
LF2_STATE EQU   $02             ; an R for the STATE alone must go out
LF2_SEG EQU     $04             ; a script segment is whole: play it
LF2_LAST EQU    $08             ; it is the shot's last
LF2_SBAD EQU    $10             ; the segment lost a frame
LF2_CRS EQU     $20             ; an L (list courses) must go out
LF2_CAT EQU     $40             ; the server's words are not ours: an old cartridge image
LF2_QUIET EQU   $80             ; a quiet credit must go out

; ---------------- the screens ----------------
SN_TITLE EQU    1
SN_NAME EQU     2
SN_ROOMS EQU    3
SN_CONN EQU     4               ; joining a room
SN_WAIT EQU     5               ; the waiting room
SN_SET  EQU     6               ; its settings
SN_CARD EQU     7               ; the scorecard
SN_MSG  EQU     8               ; a message (MSEL: which)
SN_ASK  EQU     9               ; going into a room: PLAY or WATCH (MSEL)
ASKR    EQU     9               ;   its first choice's row
SN_HOLE EQU     $10             ; the picture
SN_BYE  EQU     $11             ; (no screen: RESET was pressed, the room is being left)
SNROWS  EQU     14              ; a screen of words: the 36-column kernel's rows
KDONE   EQU     $FE             ; MSEL on SN_NAME: the keyboard's name is done

MS_LOST EQU     0               ; SN_MSG's: the link dropped (and we try again),
MS_NOANS EQU    1               ;   no answer,
MS_NOROOM EQU   2               ;   the server said no: no such room,
MS_FULL EQU     3               ;   it is full,
MS_OLD  EQU     4               ;   this cartridge image is an old one,
MS_CAPS EQU     5               ;   it does not know this machine

; RFLAGS: what changed
RF_STATE EQU    $01             ; a state was committed
RF_PHASE EQU    $02             ; the phase changed
RF_SEATS EQU    $04             ; who sits where
RF_HUD0 EQU     $08             ; the first row of words
RF_HUD1 EQU     $10             ;   the second
RF_ERROR EQU    $20             ; an E frame: its code is in DX3
RF_SET  EQU     $40             ; a setting, or the course
RF_MSG  EQU     $80             ; a new message

IN_UP   EQU     $01
IN_DOWN EQU     $02
IN_LEFT EQU     $04
IN_RIGHT EQU    $08
IN_FIRE EQU     $10
IN_RESET EQU    $20
IN_SELECT EQU   $40
IN_HELD EQU     $80             ; (in INCUR) what is pressed stays so: nothing has looked yet
IN_STICK EQU    $0F
REPC    EQU     HD              ; a list's stick held: its frames (the hole's cell
                                ;   is the aim as told, set again on the way back;
                                ;   HA to HC are the scorecard's and the settings')

; ---------------- the client's own bytes in the planes ----------------
; (as addresses; as a blit's destination, less FNTEXT)
B0BACK  EQU     $1800           ; row 24's COLUBK again: the kernel reads it as zone A's last "next row"
VHDR    EQU     $1801           ; 17: the scene's header, as sent
WIN     EQU     $1812           ; 8: a script's op read back from its path buffer
BWIN    EQU     $181A           ; 3: the band's two classes, the next band's first row
SFLAGS  EQU     $181D           ; 8: the seats' flags
MYMAPX  EQU     $1825           ; our ball on the map
MYMAPY  EQU     $1826
ROOMN   EQU     $1827           ; the room list: how many rooms the server has
NAMEP   EQU     $1828           ; 8: our name
ROOMP   EQU     $1830           ; 8: the room's id
LIDXL   EQU     $1838           ; the course list: the index of the room's course
LIDXH   EQU     $1839
LWANT   EQU     $183A           ; what is asked of the list (LW_*)
CPAGE   EQU     $183B           ; the scorecard's page
EERR    EQU     $183C           ; the last error the server sent
TURNKEY EQU     $183F           ; the turn the picture's things were last set out for
LTOTL   EQU     $183D           ; the course list: how many it has
LTOTH   EQU     $183E
HEAD    EQU     $1A00           ; 43: the STATE's first bytes (to O_COURSE's second)
HEADLEN EQU     43
NWIN    EQU     $1A2B           ; 8: a seat's name read back (the words' own: the
                                ;   script's ops go through WIN meanwhile)
TALKF   EQU     $1A33           ; the commentary: bit 0 it has words, bit 7 new
WATF    EQU     $1A34           ; 1: who is watching has changed
WCH     EQU     $1A35           ; 1: we are to watch (the HELLO's flag): the one
                                ;   byte a start over after a lost link keeps
OWNHI   EQU     2               ; their page, as a blit's destination
OWNOFF  EQU     FNTEXT          ; (a plane address less this is a blit's destination)

LW_NONE EQU     0               ; the course list: nothing asked
LW_FIND EQU     1               ;   looking for the room's course's index
LW_STEP EQU     2               ;   the course at LIDX is to be the room's

; path buffers
PB_TALK EQU     FP_SEL0         ; the commentary (row 0 of the server's words)
PB_SCRIPT EQU   FP_SEL1         ; the segment being played
PB_STAGE EQU    FP_SEL2         ; who is watching (TEXTW letters), the seats' names
                                ;   after it (NAMEBASE), then a row on its way
                                ;   into the planes
TEXTW   EQU     36              ; a row of the server's words, as we keep it
TEXTN   EQU     TEXTW-1         ;   and its letters (who is watching keeps a
                                ;   blank column before it)
NAMEBASE EQU    TEXTW+1         ; (a '/' between: FP_POP takes the names off
                                ;   in one op, back to it)
PB_BANDS EQU    FP_SEL3         ; the scene's band table
PB_HOST EQU     FP_SEL3         ; (the server's host, until the socket opens)

; ---------------- the television standard ----------------
        IFNDEF  PAL
PAL     EQU     0
        ENDIF
        IF      PAL             ; a list's stick held: frames to its first step by
REPT1   EQU     20              ;   itself, and from one to the next
REPT2   EQU     7
        ELSE
REPT1   EQU     24
REPT2   EQU     8
        ENDIF
        IFNDEF  TEST
TEST    EQU     0
        ENDIF
        IFNDEF  DEVROOMS
DEVROOMS EQU    0
        ENDIF
        IF      PAL
VBTIM   EQU     72              ; the picture: timer ticks (64 cycles) for the
OSTIM   EQU     60              ;   vblank, the overscan
K36VB   EQU     58              ; a screen of words: its vblank,
K36OS   EQU     63              ;   its overscan,
BLVB    EQU     74              ;   a blank frame's vblank
HZ      EQU     50
        ELSE
VBTIM   EQU     43
OSTIM   EQU     30
K36VB   EQU     27
K36OS   EQU     35
BLVB    EQU     43
HZ      EQU     60
        ENDIF
        IF      PAL
PICTIM  EQU     190             ; a blank picture's time (with the vblank's after it: the same lines)
        ELSE
PICTIM  EQU     189
        ENDIF
VITIM   EQU     227             ; a blank frame's picture time
K36KP   EQU     9               ; a screen of words: its set-up's lines
