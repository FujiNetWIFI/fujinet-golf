; net.inc -- page 1: the link (src/net.c over the cartridge's mailbox), by
; farcall (N_*): one step a frame that never waits. Page 2 decodes.
;
; The FujiNet's TCP socket is driven one transaction at a time, each posted
; in one frame and seen answered in a later one. The order: a WRITE of
; whatever is to be sent; else a STATUS every NSTAT_EVERY frames (is the
; socket still up); else a READ of up to RD_MAX bytes (with none waiting the
; answer is a NAK: nothing). Every answer replaces the cart's reply buffer --
; an empty one too -- so a READ's bytes are decoded, some a frame, before
; anything else is posted. While the decoder waits (DHOLD: a shot plays)
; nothing is read.
;
; What is to be sent is kept as bits (TXF, TXG) and built only when a WRITE
; goes out: each frame in LINEBUF (type, payload, Fletcher-16) out of the
; variables it is made of, its COBS streamed into the transaction, then a 0.
; HELLO is longer than that and is never in one place: fb_get finds its
; bytes.

PING_EVERY equ 300              ; frames between keepalives (each is answered)
DEAD_AFTER equ 900              ; frames without a frame: the link is gone
QUIET_SAY  equ 60               ; ...say so (docs/PROTOCOL.md, flow control)
ASK_AGAIN  equ 60               ; HELLO or D unanswered: again
RESYNC_GAP equ 30               ; frames between RESYNCs
CREDIT_AT  equ 48               ; bytes taken that are told
NSTAT_EVERY equ 30              ; frames between STATUS checks
NTIMEOUT   equ 240              ; frames a transaction may be out
RD_MAX     equ 192              ; the most a READ asks for (the window: 208)
HELLO_RAW  equ 1+HELLO_LEN_TXT      ; HELLO's bytes before the sums

    PAGE_HEAD
    db e_step&0FFh              ; N_STEP: a frame's step (NEVT: EV_LOST or 0)
    db e_init&0FFh              ; N_INIT: the socket has just opened
    db e_hello&0FFh             ; N_HELLO: sit down at ROOM as MYNAME
    db e_text&0FFh              ; N_TEXT: (dec.inc's)
    db e_tend&0FFh              ; N_TEND: (dec.inc's)
e_step:
    jmp n_step
e_init:
    jmp n_init
e_hello:
    jmp n_hello
e_text:
    jmp n_text
e_tend:
    jmp n_tend

; n_init: a fresh link: the counters, the decoder, nothing out or owed.
; Clobbers A, r0, r2.
n_init:
    mov r0,#NEVT
    mov r2,#SCG-NEVT
    clr a
ni_l:
    movx @r0,a
    inc r0
    djnz r2,ni_l
    mov r0,#DN
    mov r2,#SCPH+1-DN
ni_d:
    mov @r0,a
    inc r0
    djnz r2,ni_d
    mov r0,#DST
    mov @r0,#0FFh               ; (dec.inc: a frame's first byte)
    mov a,#NL_LINK
    xset NLINK
    ret

; n_hello: the seats' names and the STATE's head zeroed (it comes whole),
; HELLO due. Clobbers A, r0-r2, r6.
n_hello:
    mov r2,#ST>>8
    mov a,#ST&0FFh
    FCALL poke_at
    mov r0,#FN_W_REGDATA
    mov r6,#ST_HEAD+SEATS*NAME_LEN
    clr a
nh_l:
    movx @r0,a
    djnz r6,nh_l
    mov r2,#TALK>>8             ; the words are forgotten
    mov a,#TALK&0FFh
    FCALL poke_at
    clr a
    FCALL poke_b
    mov r2,#WATCH>>8
    mov a,#WATCH&0FFh
    FCALL poke_at
    clr a
    FCALL poke_b
    mov a,#NL_LINK|NL_JOINED
    xset NLINK
    clr a
    xset NERR
    xset NACK
    xset VFLAGS
    xset SCSV
    xset QASK
    xset RHOLD
    xset DHOLD
    xorb TXF,TX_HELLO
    ret

; n_step: one frame of the link, and of a sound. Clobbers A, r0-r7.
n_step:
    clr a
    xset NEVT
    xget NLINK
    jb0 ns_up
    jmp ns_lost
ns_up:
    call ns_txn                 ; 1. the transaction out
    xget NEVT
    jnz ns_r                    ; (lost)
    jmp ns_post                 ; 2. the next one; 3. the clocks (ns_tick)
ns_r:
    ret

ns_lost:
    clr a
    xset NLINK
    mov a,#EV_LOST
    xset NEVT
    ret

    if $ > 900h
    error "net.inc: page $8 has run out"
    endif

; ===========================================================================
    org 0900h
; ns_txn: the transaction out: answered? Its answer taken (a READ's bytes to
; decode, a STATUS's word on the socket). Clobbers A, r0-r7.
ns_txn:
    xget NKIND
    jz nt_x
    xinc NWAIT
    xrl a,#NTIMEOUT
    jnz ns_chk
    jmp ns_lost
ns_chk:
    call fn_done
    jnz nt_x                    ; still out
    xget NKIND
    mov r7,a
    clr a
    movx @r0,a
    call fn_ack
    jnz nt_x                    ; a NAK: nothing (a READ with none waiting)
    mov a,r7
    xrl a,#NK_READ
    jnz ns_nrd
    mov a,#FN_R_RXLEN_LO&0FFh   ; a READ's bytes: page 2 decodes them
    call mb_get
    mov r1,#DLEFT
    mov @r1,a
    inc r1                      ; (DPOS)
    mov @r1,#0
    ret
ns_nrd:
    mov a,r7
    xrl a,#NK_STATUS
    jnz nt_x
    mov a,#(FN_R_DATA+2)&0FFh   ; STATUS: connected?
    call mb_get
    jnz nt_x
    mov a,#FN_R_DATA&0FFh       ; ... or bytes still waiting
    call mb_get
    jnz nt_x
    mov a,#(FN_R_DATA+1)&0FFh
    call mb_get
    jnz nt_x
    jmp ns_lost
nt_x:
    ret

; ns_post: the next transaction, once nothing is out and the last READ is
; decoded; on to ns_tick. (Not a call: HELLO's bytes are deep enough.)
; Clobbers A, r0-r7.
ns_post:
    xget NKIND
    jnz np_x
    mov r1,#DLEFT
    mov a,@r1
    jnz np_x
    xget TXF
    mov r1,a
    xget TXG
    orl a,r1
    jz np_nw
    jmp post_write
np_nw:
    xget NSTAT
    jnz np_rd
    mov a,#NSTAT_EVERY
    movx @r0,a
    mov r3,#NC_STATUS           ; STATUS: two parameters, 0
    mov r4,#2
    call net_begin
    clr a
    call fn_par1
    clr a
    call fn_par1
    mov r7,#NK_STATUS
    jmp np_go
np_rd:
    xget DHOLD
    anl a,#H_BLANK|H_SEG
    jnz np_x                    ; (nobody would take them)
    mov r3,#NC_READ
    mov r4,#2
    call net_begin
    mov r6,#RD_MAX
    mov r5,#0
    call fn_par2                ; the length, then a 0
    clr a
    call fn_par1
    mov r7,#NK_READ
np_go:
    call post_go
np_x:
    jmp ns_tick
post_go:                        ; post it: r7 its kind
    call fn_post
    mov a,r7
    xset NKIND
    clr a
    xset NWAIT
    ret

; ---- the mailbox (mail.inc's, what the link uses) ----
; fn_reg: register r7 = A. Clobbers r0, r6.
fn_reg:
    mov r6,a
    mov r0,#FN_W_REGSEL
    mov a,r7
    movx @r0,a
    inc r0
    mov a,r6
    movx @r0,a
    ret
; net_begin: the network device's command r3, r4 parameters; the TX stream
; rewound. Clobbers A, r0, r6, r7.
net_begin:
    mov a,#NET_DEVICEID
    mov r7,#FN_REG_DEVICE
    call fn_reg
    mov a,r3
    mov r7,#FN_REG_CMD
    call fn_reg
    mov a,r4
    mov r7,#FN_REG_NPARAM
    call fn_reg
    mov r7,#FN_REG_DATA_RST
    jmp fn_reg
    if $ > 0A00h
    error "net.inc: page $9 has run out"
    endif

; ===========================================================================
    org 0A00h
; post_write: every frame that is due, in one WRITE: its length first (each
; frame's raw length + 2: COBS adds one, then the 0), then the frames.
; Clobbers A, r0-r7.
post_write:
    mov r5,#0                   ; the length
    mov r4,#0                   ; the frame's number
pw_l:
    call due
    jz pw_n
    mov a,r4
    add a,#flen&0FFh
    movp a,@a
    add a,r5
    mov r5,a
pw_n:
    inc r4
    mov a,r4
    xrl a,#NFRAMES
    jnz pw_l
    mov a,r5
    mov r1,a                    ; (net_begin keeps r1)
    mov r3,#NC_WRITE
    mov r4,#1
    call net_begin
    mov a,r1
    mov r6,a
    mov r5,#0
    call fn_par2
    mov r4,#0
pw_f:
    call due
    jz pw_s
    mov a,r4
    xset TMP0
    call build
    call cobs_out
    xget TMP0
    mov r4,a
pw_s:
    inc r4
    mov a,r4
    xrl a,#NFRAMES
    jnz pw_f
    mov r7,#NK_WRITE
    call post_go
    call sent
    jmp ns_tick

; due: A = not 0 if frame r4 is to be sent. Clobbers r0, r6.
due:
    mov r0,#TXF
    mov a,r4
    jb3 du_g
    jmp du_b
du_g:
    inc r0                      ; (TXG)
du_b:
    anl a,#7
    add a,#bitm&0FFh
    movp a,@a
    mov r6,a
    movx a,@r0
    anl a,r6
    ret
bitm:   db 1, 2, 4, 8, 10h, 20h, 40h, 80h

; The frames, in the order they are sent: the raw length + 2 (type, payload,
; 2 sums; COBS's 1; the 0); the type; what the payload is made of.
NFRAMES equ 12
flen:   db HELLO_LEN_TXT+5, 4+5, 8+5, 3+5, 4+5, 3+5, 4+5, 2+5, 5, 1+5, 2+5, 5
ftype:  db SC_HELLO, SC_ACT, SC_ACT, SC_ACT, SC_ACT, SC_DONE, SC_RESYNC, SC_CREDIT, SC_PING, SC_ROOMS, SC_COURSES, SC_BYE
fdsc:   db 0, d_act&0FFh, d_swing&0FFh, d_club&0FFh, d_aim&0FFh, d_done&0FFh, d_resync&0FFh, d_credit&0FFh, d_none&0FFh, d_rooms&0FFh, d_crs&0FFh, d_none&0FFh
; A byte of the payload: a variable's address; D_K + a number; D_SEQ, the
; next action's sequence number; 0, the end.
D_K     equ 80h
D_SEQ   equ 0FFh
D_CATL  equ 0FEh
D_CATH  equ 0FDh
d_act:    db D_SEQ, AACT, AARG1, AARG2, 0
d_swing:  db D_SEQ, D_K+ACT_SWING, CLUB, AIML, AIMH, LEVEL, SNAP, SCSV, 0
d_club:   db D_SEQ, D_K+ACT_CLUB, CLUB, 0
d_aim:    db D_SEQ, D_K+ACT_AIM, AIML, AIMH, 0
d_done:   db SEGSID, SEGNO, TAKEN, 0
d_resync: db TAKEN, D_CATL, D_CATH, RFLAG, 0
d_credit: db TAKEN, QUIETF
d_none:   db 0
    ifdef RIG
d_rooms:  db D_K+1, 0           ; (the dev rooms too)
    else
d_rooms:  db D_K+0, 0
    endif
d_crs:    db CFSTL, CFSTH, 0

; build: frame r4 into LINEBUF, its sums after it (HELLO's in TMP1, TMP2);
; r2 = its length. Clobbers A, r0, r1, r3, r5-r7.
build:
    mov r2,#HELLO_RAW
    mov a,r4
    jz bd_sum
    add a,#ftype&0FFh
    movp a,@a
    mov r1,#LINEBUF
    movx @r1,a
    inc r1
    mov a,r4
    add a,#fdsc&0FFh
    movp a,@a
    mov r3,a
bd_l:
    mov a,r3
    movp a,@a
    jz bd_end
    inc r3
    jb7 bd_k
    mov r0,a
    movx a,@r0
bd_p:
    movx @r1,a
    inc r1
    jmp bd_l
bd_k:
    inc a                       ; D_SEQ
    jz bd_seq
    inc a
    jz bd_cl
    inc a
    jz bd_ch
    add a,#100h-3-D_K
    jmp bd_p
bd_seq:
    xinc ASEQ
    jnz bd_p
    inc a
    movx @r0,a
    jmp bd_p
bd_cl:
    mov a,#CATLEN&0FFh
    jmp bd_p
bd_ch:
    mov a,#CATLEN>>8
    jmp bd_p
bd_end:
    mov a,r1
    mov r2,a                    ; (LINEBUF is at 0)
bd_sum:
    jmp sums

    if $ > 0B00h
    error "net.inc: page $A has run out"
    endif
    if LINEBUF<>0
    error "net.inc: LINEBUF is not at 0"
    endif

; ===========================================================================
    org 0B00h
; sums: Fletcher-16 over the r2 bytes built, put after them; r2 + 2.
; Clobbers A, r0, r1, r5-r7.
sums:
    mov r1,#0
    mov r5,#0                   ; s1
    mov r6,#0                   ; s2
sm_l:
    call fb_get
    mov r7,a
    mov a,r5
    call add255
    mov r5,a
    mov r7,a
    mov a,r6
    call add255
    mov r6,a
    inc r1
    mov a,r1
    xrl a,r2
    jnz sm_l
    mov a,r4
    jnz sm_b
    mov r1,#TMP1                ; (HELLO's)
sm_b:
    mov a,r5
    movx @r1,a
    inc r1
    mov a,r6
    movx @r1,a
    inc r2
    inc r2
    ret

; add255: A + r7, mod 255 (Fletcher's: 256 is 1, and 255 is 0).
add255:
    add a,r7
    jnc ad_n
    inc a
ad_n:
    inc a
    jz ad_x
    dec a
ad_x:
    ret

; fb_get: A = byte r1 of frame r4. Clobbers r0.
fb_get:
    mov a,r4
    jz fg_h
    mov a,r1
    mov r0,a
    movx a,@r0
    ret
fg_h:                           ; HELLO: its type, version and flags,
    mov a,r1
    xrl a,#2
    jnz fg_h1
    xget KHAVE                  ; (WATCH)
    anl a,#KH_WATCH
    jz fg_hx
    mov a,#HELLO_WATCH
fg_hx:
    ret
fg_h1:
    mov a,r1
    add a,#100h-3
    jc fg_1
    mov a,r1
    add a,#hhead&0FFh
    movp a,@a
    ret
fg_1:                           ; ...the room and the name,
    add a,#100h-(ROOM_LEN+NAME_LEN)
    jc fg_2
    add a,#(ROOM+ROOM_LEN+NAME_LEN)&0FFh
    FCALL p4_get
    ret
fg_2:                           ; ...the picture's shape (50 frames on a PAL
    mov r0,a                    ; console), the sums
    add a,#100h-(HELLO_RAW-3-ROOM_LEN-NAME_LEN)
    jc fg_3
    mov a,r0
    xrl a,#H_HZ-H_W
    jnz fg_c
    mov r0,#MODE
    mov a,@r0
    mov r0,#H_HZ-H_W
    jb7 fg_50
fg_c:
    mov a,r0
    add a,#hconst&0FFh
    movp a,@a
    ret
fg_50:
    mov a,#50
    ret
fg_3:
    add a,#TMP1
    mov r0,a
    movx a,@r0
    ret
hhead:  db SC_HELLO, PROTO_VERSION
    include "ghello.inc"
    db 0, 0, TEXT_MIN           ; no second colour; a row of 16 letters

; cobs_out: the frame's r2 bytes as COBS into the TX stream, then a 0: each
; run up to a zero (or the end) is its length + 1, then its bytes.
; Clobbers A, r0-r3, r5.
cobs_out:
    mov r1,#0                   ; where we are
    mov a,r2
    mov r5,a                    ; bytes left
co_run:
    mov a,r1
    mov r3,a                    ; the run's start
    mov r2,#0                   ; ...its length
co_scan:
    mov a,r5
    jz co_end
    call fb_get
    jz co_zero
    inc r1
    inc r2
    dec r5
    jmp co_scan
co_zero:                        ; a zero: the run, then on past it
    call co_emit
    inc r1
    dec r5
    jmp co_run
co_end:                         ; the end: the last run, then the 0
    call co_emit
    clr a
    jmp fn_tx
co_emit:                        ; length + 1, then r2 bytes from r3 (r1 is
    mov a,r2                    ; past them, and so again after)
    inc a
    call fn_tx
    mov a,r3
    mov r1,a
    mov a,r2
    jz ce_x
ce_l:
    call fb_get
    call fn_tx
    inc r1
    djnz r2,ce_l
ce_x:
    ret

    if $ > 0C00h
    error "net.inc: page $B has run out"
    endif

; ===========================================================================
    org 0C00h
; ns_tick: the clocks: a RESYNC owed, a credit, D again, the keepalive,
; HELLO again, a silent link given up. Clobbers A, r0, r2.
ns_tick:
    xget NSTAT
    jz nk_rh
    dec a
    movx @r0,a
nk_rh:
    xget RHOLD                  ; a RESYNC owed, once the gap is over
    anl a,#7Fh
    jz nk_ro
    xget RHOLD
    dec a
    movx @r0,a
    jmp nk_cr
nk_ro:
    xget RHOLD
    jb7 nk_rs
    jmp nk_cr
nk_rs:
    mov a,#RESYNC_GAP
    movx @r0,a
    xorb TXF,TX_RESYNC
nk_cr:
    xget CREDITED               ; enough taken: a credit
    cpl a
    inc a
    mov r2,a
    xget TAKEN
    add a,r2
    add a,#100h-CREDIT_AT
    jnc nk_h
    xorb TXF,TX_CREDIT
nk_h:
    xget DHOLD                  ; (a shot plays: nobody listens, the rest
    anl a,#H_SEG                ; can wait)
    jnz nk_p
    xget QDONE                  ; D unanswered: again
    jz nk_q
    inc a
    movx @r0,a
    xrl a,#ASK_AGAIN
    jnz nk_q
    inc a
    movx @r0,a
    xorb TXF,TX_DONE
nk_q:
    xinc QUIETL                 ; quiet > DEAD_AFTER: gone
    jnz nk_q2
    xinc QUIETH
nk_q2:
    xget QUIETL
    add a,#(10000h-DEAD_AFTER-1)&0FFh
    xget QUIETH
    addc a,#(10000h-DEAD_AFTER-1)>>8
    jc nk_lost
    xget QUIETL                 ; a second of it: said
    xrl a,#QUIET_SAY
    jnz nk_p
    xget QUIETH
    jnz nk_p
    inc a
    xset QUIETF
    xorb TXF,TX_CREDIT
nk_p:
    xinc QPINGL                 ; every PING_EVERY: a credit and a PING
    jnz nk_p2
    xinc QPINGH
nk_p2:
    xget QPINGL
    xrl a,#PING_EVERY&0FFh
    jnz nk_a
    xget QPINGH
    xrl a,#PING_EVERY>>8
    jnz nk_a
    xset QPINGL
    xset QPINGH
    xorb TXF,TX_CREDIT
    xorb TXG,TG_PING
nk_a:
    xinc QASK                   ; every ASK_AGAIN: HELLO, if unanswered
    xrl a,#ASK_AGAIN
    jnz nk_x
    movx @r0,a
    xget NLINK
    anl a,#NL_JOINED|NL_HEARD
    xrl a,#NL_JOINED
    jnz nk_x
    xorb TXF,TX_HELLO
nk_x:                           ; last the sound's step (snd.inc), on the way
    xget SNDQ                   ; home: farcall brings our caller's page back
    jz nk_r
    GOTO PG_SND,S_STEP
nk_r:
    ret
nk_lost:
    jmp ns_lost

    if $ > 0D00h
    error "net.inc: page $C has run out"
    endif

    org 0D00h
; fn_tx: A into the TX stream. Clobbers r0.
fn_tx:
    mov r0,#FN_W_DATA
    movx @r0,a
    ret
; fn_par1: a one-byte parameter, A. Clobbers r0, r6.
fn_par1:
    mov r6,a
    mov a,#1
    call fn_tx
    mov a,r6
    jmp fn_tx
; fn_par2: a two-byte parameter, r6 (low) r5 (high). Clobbers A, r0.
fn_par2:
    mov a,#2
    call fn_tx
    mov a,r6
    call fn_tx
    mov a,r5
    jmp fn_tx
; fn_post: launch it: SEQ = the cart's ACKSEQ + 1 (never 0), kept in NSEQ.
; Clobbers A, r0.
fn_post:
    mov a,#FN_R_ACKSEQ&0FFh
    call mb_get
    inc a
    jnz fp_ok
    inc a
fp_ok:
    mov r0,#NSEQ
    movx @r0,a
    mov r0,#FN_W_SEQ
    movx @r0,a
    ret
; fn_done: A = 0 once the cart has echoed NSEQ. Clobbers A, r0, r6.
fn_done:
    mov a,#FN_R_ACKSEQ&0FFh
    call mb_get
    mov r6,a
    mov r0,#NSEQ
    movx a,@r0
    xrl a,r6
    ret
; fn_ack: A = 0 if it worked and was ACKed. Clobbers A.
fn_ack:
    mov a,#FN_R_ERR&0FFh
    call mb_get
    jnz fa_bad
    mov a,#FN_R_REPLY_CMD&0FFh
    call mb_get
    xrl a,#FC_ACK
fa_bad:
    ret

; sent: what a WRITE has told. Clobbers A, r0, r1.
sent:
    xget TXF
    mov r1,a
    clr a
    movx @r0,a
    xset TXG
    xset QUIETF
    mov a,r1
    anl a,#TX_CREDIT|TX_DONE|TX_RESYNC
    jz se_x
    xget TAKEN                  ; (each says how much was taken)
    xset CREDITED
    mov a,r1
    anl a,#TX_RESYNC
    jz se_d
    clr a
    xset RFLAG
se_d:
    mov a,r1
    anl a,#TX_DONE
    jz se_x
    mov a,#1                    ; D: said again unless a frame comes
    xset QDONE
se_x:
    ret

    if $ > 0E00h
    error "net.inc: page $D has run out"
    endif

; ===========================================================================
    org 0E00h
; The decoder's, for a CS_TEXT frame: it jumps here from as deep as it is and
; is jumped back to (far_go keeps the stack): r2-r6 are its own.
;
; n_text: the byte in DTMP. A row's number (0, 1): that row is emptied; of
; who is watching the "WATCHING: " goes by. A letter: the first that is kept;
; the rest run in after it.
n_text:
    mov r0,#DTMP
    mov a,@r0
    mov r7,a
    mov r0,#DSAVE
    mov a,r2
    mov @r0,a
    mov a,r7
    add a,#100h-2
    jc nx_letter
    mov r0,#DNUM
    mov a,r7
    mov @r0,a
    jz nx_talk
    mov r0,#RUNN
    mov @r0,#10                 ; (not kept)
    inc r0
    mov @r0,#0
    mov r2,#WATCH>>8
    mov a,#WATCH&0FFh
    jmp nx_empty
nx_talk:
    mov r2,#TALK>>8
    mov a,#TALK&0FFh
nx_empty:
    FCALL poke_at
    clr a
    FCALL poke_b
    jmp nx_back
nx_letter:
    mov r0,#DST
    mov @r0,#DEC_DROP
    mov r0,#DNUM
    mov a,@r0
    mov r0,#RUNN
    jnz nx_watch
    mov @r0,#TEXT_MIN-1
    mov r2,#TALK>>8
    mov a,#TALK&0FFh
    jmp nx_run
nx_watch:
    mov @r0,#WATCH_LEN-1
    mov r2,#WATCH>>8
    mov a,#WATCH&0FFh
nx_run:
    inc r0                      ; (RUNP)
    mov r1,a
    mov a,r2
    mov @r0,a
    inc r0                      ; (RUNL)
    mov a,r1
    inc a
    mov @r0,a
    mov a,r1
    FCALL poke_at
    mov a,r7
    FCALL poke_b
nx_back:
    mov r0,#DSAVE
    mov a,@r0
    mov r2,a
    GOTO PG_DEC,D_BACK

; n_tend: the row is whole: a NUL where its letters ended, if that is short of
; its room, and it has changed something to show, as a message does.
n_tend:
    xorb STCH,HD_MSG
    mov r0,#RUNN
    mov a,@r0
    jz nd_x
    inc r0                      ; (RUNP)
    mov a,@r0
    jz nd_x                     ; (nothing of it was kept)
    mov r1,a
    mov r0,#DSAVE
    mov a,r2
    mov @r0,a
    mov a,r1
    mov r2,a
    mov r0,#RUNL
    mov a,@r0
    FCALL poke_at
    clr a
    FCALL poke_b
    mov r0,#DSAVE
    mov a,@r0
    mov r2,a
nd_x:
    GOTO PG_DEC,D_TEND

    if $ > 0F00h
    error "net.inc: page $E has run out"
    endif

    PAGE_TAIL
