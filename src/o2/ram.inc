; ram.inc -- where everything lives. There are 192 bytes in the console, and
; what of the cartridge's fixed half the display leaves (POKEd, and read
; back with MOVP through a getter in the same page):
;
;   page $4  p4_get  ROOM, MYNAME (band.inc)
;   page $6  vh_get  VHDR, the scene's header; SEATFL, the seats' flags;
;                    MAPXY, where their balls are on the map (vbl.inc)
;   page $7  st_get  ST, the STATE's first ST_HEAD bytes; NAMES, the seats'
;                    names; SCRIPT, the shot's segment (core.inc)
;
; So the client keeps what it shows and no more: a screen that needs the rest
; of the STATE asks for it again (RESYNC_STATE).
;
; Internal RAM (64 bytes):
;   $00-$07  register bank 0: the main program
;   $08-$17  the stack, 8 levels: the interrupts take up to 2
;   $18-$1F  register bank 1: the interrupts' own (band.inc)
;   $20-$3C  below
;   $3D-$3F  the BIOS's (its keyboard and IRQ routines)
;
; The decoder's (dec.inc), kept from one step to the next:
DN      equ 020h                ; decoded bytes held back (0-2: the sums, if
DST     equ 021h                ; the frame ends); what takes the next one
DS1     equ 022h                ; the frame's sums so far
DS2     equ 023h
RUNN    equ 024h                ; a run of bytes on its way to one place:
RUNP    equ 025h                ; bytes left, its page (0: dropped, 1: the
RUNL    equ 026h                ; STATE's), its address there
OFFL    equ 027h                ; the offset of the next byte in what it is
OFFH    equ 028h                ; a part of (the STATE, a scene, a segment)
DTYPE   equ 029h                ; the frame's type
DFL     equ 02Ah                ; ...its flags byte
DFLAG   equ 02Bh                ; DF_*
DSAVE   equ 02Ch                ; r2, across a poke
DCNT    equ 02Dh                ; bytes left of this step
DTAKE   equ 02Eh                ; DPOS when the step began
DBLOCK  equ 02Fh                ; a COBS block's code
DCODE   equ 030h                ; ...its data bytes left
DHLD1   equ 031h                ; the two held back
DHLD2   equ 032h
DLEFT   equ 033h                ; bytes of the cartridge's reply not yet
DPOS    equ 034h                ; decoded, and where the next one is
SCPH    equ 035h                ; what comes next of a scene (dec.inc sc_tab)
DTMP    equ 036h
ODIRTY  equ 037h                ; the singles the vblank writes: OD_*
DNUM    equ 038h                ; the frame's scene's or shot's number
FRAMES  equ 039h                ; vblanks, for the main loop's clock
QUIET   equ 03Ah                ; frames whose last band has run
MODE    equ 03Bh                ; MODE_*
SNDCNT  equ 03Ch                ; the sound: frames left

OD_VIEW  equ 01h                ; the picture's (on a map all but the last 5
OD_GAUGE equ 02h                ; come first); the gauge's, or a map's last 5
OD_ALL   equ 03h

MODE_PAL equ 080h               ; a PAL console (the boot measures it)

; External RAM (128 bytes, $00-$7F, MOVX with P1_MAIN):
LINEBUF equ 000h                ; 16: a row of words in the making; a frame
                                ; to send in the making
TXTM    equ 010h                ; the text screen up: TX_* (0: the picture)
KHAVE   equ 011h                ; what the appkeys had: KH_*
OLDPG   equ 012h                ; farcall's caller's page
CURPG   equ 013h                ; the page mapped at $800
TMP0    equ 014h
TMP1    equ 015h
TMP2    equ 016h
KLAST   equ 017h                ; BIOS readkey's memory (its r7)
KEY     equ 018h                ; the key pressed this frame (K_NONE: none)
K_NONE  equ 0FFh
JOY     equ 019h                ; the stick now: J_* bits
JOYP    equ 01Ah                ; last frame's
JOYEV   equ 01Bh                ; pressed since last frame
REP     equ 01Ch                ; auto-repeat countdown
J_UP    equ 01h
J_DOWN  equ 02h
J_LEFT  equ 04h
J_RIGHT equ 08h
J_FIRE  equ 10h

; the link (net.inc; N_INIT zeroes NEVT to SCG)
NLINK   equ 01Dh                ; NL_*
NEVT    equ 01Eh                ; what came in this step: EV_*
NKIND   equ 01Fh                ; the transaction out: NK_* (0: none)
NWAIT   equ 020h                ; ...frames it has been out
NSEQ    equ 021h                ; ...its sequence number
NSTAT   equ 022h                ; frames to the next STATUS
TAKEN   equ 023h                ; bytes of the stream taken, mod 256
CREDITED equ 024h               ; ...as last told
QUIETF  equ 025h                ; the credit is a quiet one
RHOLD   equ 026h                ; a RESYNC owed (80h), frames until it may go
RFLAG   equ 027h                ; ...RESYNC_STATE: the STATE alone
QUIETL  equ 028h                ; frames since one came
QUIETH  equ 029h
QPINGL  equ 02Ah                ; frames to the next PING
QPINGH  equ 02Bh
QASK    equ 02Ch                ; ...to asking again
QDONE   equ 02Dh                ; ...to saying D again (0: not owed)
TXF     equ 02Eh                ; what is to be sent: TX_*
TXG     equ 02Fh                ; ...and TG_*
ASEQ    equ 030h                ; the last action's sequence
AACT    equ 031h                ; an action to send: ACT_*, two arguments
AARG1   equ 032h
AARG2   equ 033h
NACK    equ 034h                ; the last action a commit acknowledged
NERR    equ 035h                ; ERR_*
SEGSID  equ 036h                ; the segment held: its shot, its number,
SEGNO   equ 037h
SEGFL   equ 038h                ; its flags,
SEGLEN  equ 039h                ; bytes of it so far
DHOLD   equ 03Ah                ; why the decoder waits: H_*
SCSV    equ 03Bh                ; the scene arriving, or here: its number,
SCOFF   equ 03Ch                ; bytes of it so far,
SCRN    equ 03Dh                ; the run a frame of it ended in,
SCRP    equ 03Eh
SCRL    equ 03Fh
SCB     equ 040h                ; bands to come,
SCQ     equ 041h                ; quads,
SCS     equ 042h                ; singles,
SCI     equ 043h                ; the next band's place in BANDS,
SCLD    equ 044h                ; the next load's in LOADS,
SCLINE  equ 045h                ; the last band's line,
SCARM   equ 046h                ; BAND0: the counter's first load,
SCCOL   equ 047h                ; row 0's colours
SCSTART equ 048h                ; the first band's place in BANDS
SCG     equ 049h                ; the next of GUT to fill
GUT     equ 04Ah                ; 4: the grid's first column in each load

; the hole (hole.inc)
VFLAGS  equ 04Eh                ; the scene: VF_*
SHOWT   equ 04Fh                ; frames until it is shown
STCH    equ 050h                ; what the STATE changed: HD_*
HUDD    equ 051h                ; words to write: HD_ROW0, HD_ROW1
PMODE   equ 052h                ; PM_*
HFLAGS  equ 053h                ; HF_*
CLUB    equ 054h                ; the club in hand
AIML    equ 055h                ; the aim mark, quarter pixels
AIMH    equ 056h
AIMT    equ 057h                ; passes since it moved and was not told
HELD    equ 058h                ; ...the stick has been held to a side; SENT:
                                ; since the swing went
EDGET   equ 059h                ; ...with the mark at its end
BARK    equ 05Ah                ; the gauge's height, steps of 1.5 rows
BDIR    equ 05Bh                ; ...0 rising
LEVEL   equ 05Ch                ; the power, per cent
FALLT   equ 05Dh                ; sixtieths the mark has fallen
SNAP    equ 05Eh                ; the timing's mistake
TURNKEY equ 05Fh                ; the turn on the picture
SHOTKEY equ 060h                ; the last of our turns begun
WAITSV  equ 061h                ; no aiming until another scene than this
PLACED  equ 062h                ; the scene set out
MSGT    equ 063h                ; passes the last message still shows
SEENF   equ 064h                ; FRAMES at the last pass
PALT    equ 065h
DSIX    equ 066h                ; sixtieths since
POSE    equ 067h                ; the golfer's pose
INKS    equ 068h                ; 4: a row of words' inks

; a shot's script (plyr.inc)
PXF     equ 06Ch                ; the ball: x 8.8
PXL     equ 06Dh
PYF     equ 06Eh                ; ...y
PYL     equ 06Fh
PSF     equ 070h                ; ...its shadow's y
PSL     equ 071h
PVX     equ 072h                ; 6: the speeds of the three
PNFLY   equ 078h                ; frames left of a flight,
PNWAIT  equ 079h                ; of a wait,
PSWING  equ 07Ah                ; of the swing
PSIZE   equ 07Bh                ; the ball's size
PPC     equ 07Ch                ; the next op's place in SCRIPT
PDRAW   equ 07Dh                ; what is to be drawn again: PD_*
PD_BALL equ 1
PD_POSE equ 2
DFRM    equ 07Eh                ; frames since the last pass
SNDQ    equ 07Fh                ; a cue to sound (0: none)

; a text screen's, in the hole's place (HUDD on)
ROWD    equ 051h                ; rows to write, a bit each
RROW    equ 052h                ; the one in the making
CUR     equ 053h                ; the line picked
TOP     equ 054h                ; ...the first in the window
RCNT    equ 055h                ; rooms, or courses, held (0FFh: none came yet)
ASKT    equ 056h                ; passes to asking again
CFSTL   equ 057h                ; the courses asked for: from this place on
CFSTH   equ 058h
CTOTL   equ 059h                ; ...of so many
CTOTH   equ 05Ah
PEND    equ 05Bh                ; a step onto their next page: 1, back: 2
TYPN    equ 05Ch                ; figures typed of a course's number, and it
TYPL    equ 05Dh
TYPH    equ 05Eh
SAID    equ 05Fh                ; ACT_DONE is told
HELPT   equ 060h                ; FRAMES' top bit when the help was written
VIEW    equ 061h                ; the scorecard's: 0 the totals, 1, 2 a nine
PEEK    equ 062h                ; ...it was asked for, in the middle of a hole
PHSV    equ 05Bh                ; ...the phase it is for
NPLAY   equ 063h                ; ...the players,
ORD     equ 06Ch                ; 8: ...their seats, the best first
WPH     equ 064h                ; the waiting room's: what its help says

; what is where in the fixed half
ST_HEAD equ O_COURSE+2          ; the STATE's bytes kept
SCRLEN  equ 64
