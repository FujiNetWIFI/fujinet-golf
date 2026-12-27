; vars.inc -- the client's RAM, after which come src/tms9918's (about 200
; bytes) and, at the top, the stack (equ.inc: STKLOW). tools/coleco/build.sh
; checks the sum.

kraw:   defs    1                       ; input: last frame's key (edges)
words:  defs    1                       ; the screen is words (not the picture)
linebuf: defs   COLS+1                  ; a row of words being made
lbp:    defs    2                       ; ...and where its next character goes
t0:     defs    1                       ; scratch
t1:     defs    1
t2:     defs    1
indir:  defs    1                       ; input (input.asm)
evdir:  defs    1
infire: defs    1                       ; the left button held,
inbtn2: defs    1                       ;  the right (after it: input.asm)
evfire: defs    1
evbtn2: defs    1
evbtn:  defs    1
evkey:  defs    1
sel:    defs    1                       ; a menu's choice
flags:  defs    1                       ; FL_*
myname: defs    NAME_LEN+1              ; ASCII, NUL-padded
srvtbl: defs    ROOM_LEN+1              ; the room's id
myseat: defs    1                       ; NONE: watching
hz_n:   defs    2                       ; (for the rig: the frame-rate loop's count)
t3:     defs    1
; ---- the link (net.asm) ----
nseq:   defs    1                       ; the SEQ the last transaction was posted with
nlink:  defs    1                       ; NL_*
aseq:   defs    1                       ; our actions' count (never 0, never begun again)
nkind:  defs    1                       ; (from here: zeroed when the socket opens) NK_*: the transaction out
nwait:  defs    1                       ; frames it has been out
nbw:    defs    2                       ; bytes a STATUS said are waiting, not yet read
taken:  defs    1                       ; bytes taken from the link (mod 256)
credited: defs  1                       ;  and told the server
quiet:  defs    2                       ; frames since a frame came
qping:  defs    2
qask:   defs    1
dleft:  defs    1                       ; the READ's bytes not yet decoded
drpos:  defs    1                       ;  and where the next is in the reply
flen:   defs    1                       ; the frame being decoded: its bytes so far,
drem:   defs    1                       ;  the COBS block's bytes left,
dzero:  defs    1                       ;  a zero before the next block,
dbad:   defs    1                       ;  too long
roomn:  defs    1                       ; T frames: the count (FFh: none yet)
roomhave: defs  1                       ;  and the records in (a bit each)
room0:                                  ; (from here: zeroed at HELLO)
nevt:   defs    1                       ; EV_*: what this frame's step brought
nerr:   defs    1                       ; an E frame's code
txf:    defs    1                       ; TX_*: frames of ours that are due
txf2:   defs    1
rhold:  defs    1                       ; b0-6 frames to the next RESYNC, b7 one owed
acked:  defs    1                       ; the last action a commit answered
aqn:    defs    1                       ; actions waiting to go
aq:     defs    9*3                     ;  each its length, seq, act, 6 args (net.asm ACT_MAX, ACT_Q)
segsid: defs    1                       ; the script's segment: its shot, its number, its flags
segno:  defs    1
segflg: defs    1
segrdy: defs    1                       ;  whole, to be played
seglen: defs    2                       ;  its bytes so far
dowed:  defs    1                       ; our D unanswered
qd:     defs    1
dsid:   defs    1
dseg:   defs    1
scoff:  defs    2                       ; the scene's bytes so far
cfirst: defs    2                       ; the page of the course list held: its first place,
ctotal: defs    2                       ;  how many courses there are,
cn:     defs    1                       ;  the page's records (FFh: asked, not here yet),
cnum:   defs    16                      ;  their numbers
ntext:  defs    N_TEXTS*(TEXT_W+1)      ; the server's words (W), each NUL-ended
net_end:
fn:     defs    1                       ; the frame being applied: its length; a place in it
fi:     defs    1
rawn:   defs    1                       ; a frame of ours: its length, and it
rawbuf: defs    1+HELLO_LEN_TXT+2
fbuf:   defs    128                     ; a frame of the server's, decoded
net_resyncs: defs 1                     ; (for the rigs: how often a frame was lost, and why)
net_why: defs   4
st:     defs    O_SEATS                 ; the STATE's first bytes (the rest is read from the VRAM)
; ---- the screens ----
joint:  defs    2                       ; frames waited (the rooms, the first STATE)
rbuf:   defs    ROOM_REC                ; a room's record, out of the VRAM
sbuf:   defs    SEAT_REC                ; a seat's
shown:  defs    1                       ; main.asm: the room's screen (S_*)
shphase: defs   1                       ;  and the phase it was made for
catok:  defs    1                       ; the CATALOG's sum was looked at
watching: defs  1                       ; 1: we go in (again) to watch
roomask: defs   1                       ; this room's PLAY or WATCH is answered
cur:    defs    1                       ; the waiting room: the host's line,
typed:  defs    2                       ;  a course's number being typed,
typedn: defs    1                       ;  its digits,
pend:   defs    1                       ;  a page of the list asked for (1 the next, 2 the one before),
asked:  defs    1                       ;  the list asked for
aarg:   defs    6                       ; an action's arguments
page:   defs    1                       ; the scorecard: its page,
cfrom:  defs    1                       ;  the page's holes, from and to,
cto:    defs    1
cfull:  defs    1                       ;  the most holes anyone has played,
cbest:  defs    1                       ;  and the best score among those
sentd:  defs    1                       ;  we have said we have seen it
cbuf:   defs    6                       ;  a row's numbers (card.asm CARD_PER)
; ---- the hole (play.asm) ----
pmode:  defs    1                       ; P_*
placed: defs    1                       ; the scene the sprites are placed on
card_up: defs   1                       ; the scorecard is over the hole
want_map: defs  1
club:   defs    1
shot_key: defs  1                       ; the turn our aim was begun for
pkey:   defs    1
wait_sv: defs   1                       ; no swing until a scene other than this one is here
turn_t: defs    1
held:   defs    1
aim:    defs    2                       ; quarter pixels
aim_sent: defs  2
aim_t:  defs    1
level:  defs    1                       ; the power taken, per cent
was:    defs    1
bar_dir: defs   1
fall_t: defs    1
fall_n: defs    1
bar_p:  defs    2                       ; the gauge's height, rows 8.8
bar_rows: defs  1
bar_seen: defs  1
hud_n:  defs    1                       ; the message last shown
hr_n:   defs    1
hsum:   defs    14                      ; each row of words: its sum as drawn (0: none)
posed:  defs    1                       ; the golfer's pose as drawn,
posed_s: defs   1                       ;  and for whom
vwant:  defs    1                       ; the picture was asked for again
vwait:  defs    1
spc:    defs    2                       ; the script: where we are in it
playing: defs   1
n_fly:  defs    1
n_wait: defs    1
size:   defs    1
swing_t: defs   1
vbi_seen: defs  1
bxi:    defs    2                       ; the ball: x (pixels), its fraction,
bxf:    defs    1
byf:    defs    2                       ;  y and the shadow's y (8.8),
syf:    defs    2
vx:     defs    2                       ;  and their speeds
vy:     defs    2
vs:     defs    2
sop:    defs    8                       ; an op's bytes, out of the VRAM
play_auto: defs 1                       ; (the rigs: the shots played for us; 2: the cards passed too)
play_passes: defs 1
        IFDEF   TEST
_test_scene: defs 1                     ; the rig's pokes (src/test.c's names)
_test_done: defs 1
_test_bar: defs 1
_test_cur: defs 1
tst_p:  defs    2
tst_n:  defs    2
        ENDIF
