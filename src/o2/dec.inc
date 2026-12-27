; dec.inc -- page 2: the link's decoder, by farcall (D_STEP): the server's
; COBS frames out of a READ's reply, up to DCHUNK bytes a step.
;
; A frame is type, payload, two sums (Fletcher-16), and the end of it is only
; known when it comes: so the last two bytes are always held back, and what
; the frame carries is put where it belongs as it goes by, before its sums are
; seen. A bad frame asks for everything again, and nothing half done is acted
; on: a STATE only when its commit comes, a scene or a segment only when it is
; whole.
;
; There is no copy of anything: the STATE's bytes that are kept go into the
; cartridge's ST, a segment's into SCRIPT, and a scene's straight into the
; tables the interrupts read. So the picture has to be off first: the decoder
; stops at a scene's first frame (H_BLANK) until the main loop has seen to it.
;
; Registers during a step: r2 bytes left of the reply, r3 where the next one
; is, r4 the COBS block's data bytes left, r5 and r6 the two held back. What
; takes a byte has it in r7 and may use A, r0, r1.

DCHUNK  equ 20
DSOFT   equ 8                   ; ...while a shot plays

    PAGE_HEAD
    db e_dec&0FFh               ; D_STEP
    db e_back&0FFh              ; D_BACK
    db e_tend&0FFh              ; D_TEND
e_dec:
    jmp decode
e_tend:
    jmp fe_c2
e_back:                         ; (far_go left CODEBANK selected: a run needs
    jmp aim                     ; POKE again)

; decode: up to DCHUNK of the reply's bytes. NEVT gets what came of them; an
; event ends the step. Clobbers A, r0-r7.
decode:
    mov r0,#DLEFT
    mov a,@r0
    jz dc_ret
    mov r7,#DCHUNK
    xget DHOLD
    jz dc_go
    xrl a,#H_SOFT
    jnz dc_ret
    mov r1,#OFFL                ; a shot plays: only what its player has read
    mov a,@r1                   ; may go, and a little a step. So far there
    mov r1,a                    ; is the larger of OFFL and SEGLEN
    xget SEGLEN
    cpl a
    add a,r1
    jc dc_so
    movx a,@r0
    mov r1,a
dc_so:
    xget PPC
    mov r0,a
    mov a,r1
    cpl a
    add a,r0                    ; PPC - it - 1: a carry: there is room
    jnc dc_ret
    inc a
    mov r7,a
    add a,#100h-DSOFT
    jnc dc_go
    mov r7,#DSOFT
dc_go:
    mov r0,#RUNN                ; a run goes on: POKE aimed at it again
    mov a,@r0
    jz dc_a
    inc r0
    mov a,@r0
    anl a,#4
    jz dc_a
    call aim
dc_a:
    mov r0,#DCODE
    mov a,@r0
    mov r4,a
    inc r0
    mov a,@r0
    mov r5,a
    inc r0
    mov a,@r0
    mov r6,a
    inc r0
    mov a,@r0
    mov r2,a
    inc r0
    mov a,@r0
    mov r3,a
    mov r0,#DTAKE
    mov @r0,a
    dec r0                      ; (DCNT)
    mov a,r7
    mov @r0,a
dc_l:
    mov a,r2
    jz dc_out
    dec r2
    mov a,r3
    inc r3
    add a,#FN_R_DATA&0FFh
    call mb_get
    jz dc_end                   ; 0: a frame's end
    mov r7,a
    mov a,r4
    jz dc_code
    dec r4                      ; a data byte
    mov a,r7
    call emit
dc_n:
    mov r0,#DCNT
    mov a,@r0
    dec a
    mov @r0,a
    jnz dc_l
dc_out:
    mov r0,#DTAKE               ; taken: the bytes decoded
    mov a,@r0
    cpl a
    inc a
    add a,r3
    mov r7,a
    xget TAKEN
    add a,r7
    movx @r0,a
    mov r0,#DCODE
    mov a,r4
    mov @r0,a
    inc r0
    mov a,r5
    mov @r0,a
    inc r0
    mov a,r6
    mov @r0,a
    inc r0
    mov a,r2
    mov @r0,a
    inc r0
    mov a,r3
    mov @r0,a
dc_ret:
    ret
dc_code:                        ; a block's code: the zero before it, unless
    mov r0,#DBLOCK              ; it's the frame's first or after a 255
    mov a,r7
    mov @r0,a
    mov r0,#DFLAG
    mov a,@r0
    xrl a,#DF_BLK
    jnz dk_s
    call emit                   ; (A = 0)
dk_s:
    mov r0,#DBLOCK
    mov a,@r0
    dec a
    mov r4,a                    ; its data bytes
    mov r0,#DFLAG
    mov @r0,#DF_BLK
    add a,#2
    jnc dc_n
    mov @r0,#DF_BLK|DF_255
    jmp dc_n
dc_end:
    call fr_end
    jmp dc_n

; emit: decoded byte A into the two held back (r5, r6); the one pushed out is
; the frame's (process), once two are held.
emit:
    xch a,r6
    xch a,r5
    mov r7,a
    mov r0,#DN
    mov a,@r0
    xrl a,#2
    jnz em_one
    jmp process
em_one:
    inc @r0
    ret

; aim: POKE at the run's place. Clobbers A, r0, r1.
aim:
    mov r0,#DSAVE
    mov a,r2
    mov @r0,a
    mov r0,#RUNP
    mov a,@r0
    mov r2,a
    inc r0                      ; (RUNL)
    mov a,@r0
    FCALL poke_at
    mov r0,#DSAVE
    mov a,@r0
    mov r2,a
    ret

; poke_one: r7 at byte r1 of page A of the fixed half. Clobbers A, r0, r1.
poke_one:
    mov r0,#DSAVE
    xch a,r2
    mov @r0,a
    mov a,r1
    FCALL poke_at
    mov a,r7
    mov r0,#FN_W_REGDATA
    movx @r0,a
    mov r0,#DSAVE
    mov a,@r0
    mov r2,a
    ret

; q_whole: a run of r7 bytes begins. A STATE sent whole starts with a long one
; at 0, which what changed in one never does: what was lost is made good.
; (Is this frame bad too, its end says so.)
q_whole:
    mov a,r7
    add a,#100h-100
    jnc qw_x
    mov r0,#OFFL
    mov a,@r0
    inc r0                      ; (OFFH)
    orl a,@r0
    jnz qw_x
    xget NLINK
    anl a,#(~NL_LOST)&0FFh
    movx @r0,a
qw_x:
    ret

    if $ > 900h
    error "dec.inc: page $8 has run out"
    endif
    if (RUNP<>RUNN+1)||(RUNL<>RUNP+1)||(OFFL<>RUNL+1)||(OFFH<>OFFL+1)||(DCNT<>DTAKE-1)||(DHLD1<>DCODE+1)||(DLEFT<>DHLD2+1)||(DPOS<>DLEFT+1)
    error "dec.inc: ram.inc's order has changed"
    endif

; ===========================================================================
    org 0900h
; process: the frame's next byte, r7: the sums run over it; then into the run
; it is of, or to what waits for it (DST).
process:
    mov a,r7                    ; s1 += b, s2 += s1 (mod 255: 256 is 1, 255
    mov r0,#DS1                 ; is 0)
    add a,@r0
    jnc pc_1
    inc a
pc_1:
    inc a
    jz pc_2
    dec a
pc_2:
    mov @r0,a
    inc r0
    add a,@r0
    jnc pc_3
    inc a
pc_3:
    inc a
    jz pc_4
    dec a
pc_4:
    mov @r0,a
    inc r0                      ; RUNN
    mov a,@r0
    jz pc_new
    dec a
    mov @r0,a
    inc r0                      ; RUNP
    mov a,@r0
    jz pc_drop
    dec a
    jz pc_state
    inc r0                      ; RUNL
    inc @r0
    inc r0                      ; OFFL
    inc @r0
    mov a,r7
    mov r1,#FN_W_REGDATA
    movx @r1,a
    ret
pc_drop:
    inc r0
    inc r0
    inc @r0
    ret
pc_state:
    jmp st_byte
pc_new:
    mov r0,#DST
    mov a,@r0
    jmpp @a

; What a byte can be: DST is one of these; one kind of frame's stand in the
; order they come.
jtab:                           ; (tools/o2/checkstack.py looks for it)
P_QOL:  db q_ol&0FFh, q_oh&0FFh, q_ln&0FFh
P_VSV:  db f_num&0FFh, v_fl&0FFh, f_ol&0FFh, v_oh&0FFh, v_data&0FFh
P_SID:  db f_num&0FFh, s_seg&0FFh, v_fl&0FFh, f_ol&0FFh, s_oh&0FFh
P_ROM:  db f_num&0FFh, v_fl&0FFh, t_rec&0FFh
P_CRS:  db f_num&0FFh, f_next&0FFh, l_lo&0FFh, l_hi&0FFh, l_rec&0FFh
P_ONE:  db f_one&0FFh
P_DROP: db f_drop&0FFh

f_type:                         ; the frame's first byte
    jmp g_type
t_rec:
    jmp g_room
l_rec:
    jmp g_course
l_lo:                           ; the courses there are
    mov r0,#CTOTL
    jmp l_put
l_hi:
    mov r0,#CTOTH
l_put:
    mov a,r7
    movx @r0,a
    jmp f_next
ft_x:
    mov r0,#DST
    mov a,r1
    mov @r0,a
f_drop:
    ret
f_one:                          ; one byte that matters
    mov r1,#P_DROP&0FFh
f_ol:                           ; an offset's low byte
    mov r0,#OFFL
    mov a,r7
    mov @r0,a
    mov r0,#DTYPE
    mov a,@r0
    xrl a,#CS_COMMIT
    jz ft_x
    xrl a,#CS_COMMIT!CS_ERROR
    jz ft_x
f_next:
    mov r0,#DST
    inc @r0
    ret
f_num:                          ; the scene's number, or the shot's
    mov r0,#DNUM
    mov a,r7
    mov @r0,a
    jmp f_next
v_fl:
    mov r0,#DFL
    mov a,r7
    mov @r0,a
    jmp f_next
s_seg:
    mov a,r7
    xset TMP2
    jmp f_next
q_ol:                           ; a run of the STATE: its offset, its length
    mov r0,#OFFL
    mov a,r7
    mov @r0,a
    jmp f_next
q_oh:
    mov r0,#OFFH
    mov a,r7
    mov @r0,a
    jmp f_next
q_ln:
    mov r0,#RUNN
    mov a,r7
    mov @r0,a
    inc r0
    mov @r0,#1
    call q_whole
    mov r1,#P_QOL&0FFh          ; (then the next run, or the end)
    jmp ft_x
v_oh:
    jmp v_begin
s_oh:
    jmp s_begin
v_data:
    jmp sc_byte

; sb_card: a byte of the scorecard, r7, A its place from the pars on, 18 a
; row of it: kept in four bits. (st_byte's)
sb_card:
    mov r1,a
    xget TXTM
    xrl a,#TX_CARD
    jnz sb_cx
    mov a,r1
    rr a
    anl a,#7Fh
    add a,#100h-SCRLEN
    jc sb_c6                    ; its end is in VHDR
    add a,#(SCRIPT+SCRLEN)&0FFh
    xch a,r1                    ; r1: where; A: the place
    jb0 sb_odd
    mov a,r1
    FCALL st_get
    call sb_even
    jmp sb_p7
sb_odd:
    mov a,r1
    FCALL st_get
    call sb_high4
    jmp sb_p7
sb_c6:
    add a,#VHDR&0FFh
    xch a,r1
    jb0 sb_o6
    mov a,r1
    FCALL vh_get
    call sb_even
    jmp sb_p6
sb_o6:
    mov a,r1
    FCALL vh_get
    call sb_high4
    jmp sb_p6
sb_even:                        ; r7 into the low half of A; sb_high4: the high
    anl a,#0F0h
    jmp sb_or
sb_high4:
    anl a,#0Fh
    xch a,r7
    swap a
sb_or:
    orl a,r7
    mov r7,a
sb_cx:
    ret

    if $ > 9FFh
    error "dec.inc: page $9 has run out"
    endif
    org 09FFh
    db f_type&0FFh              ; DST 0FFh: a new frame

; ===========================================================================
    org 0A00h
; st_byte: a byte of the STATE at OFFH:OFFL, one it did not have. The head is
; kept, and what a change of it means for the words noted (STCH); the seats'
; names and flags; for a text screen the course's name or the scorecard; the
; rest goes by.
st_byte:
    mov r0,#OFFL
    mov a,@r0
    mov r1,a
    inc @r0
    inc r0
    mov a,@r0                   ; (its high byte before this one)
    jnz sb_high
    mov a,r1
    inc a
    jnz sb_lo
    inc @r0
    mov a,#255-O_CARD_PAR
sb_cj:
    jmp sb_card
sb_high:
    mov a,r1
    add a,#100h-O_CARD_PAR
    jmp sb_card
sb_lo:
    add a,#100h-1-ST_HEAD
    jnc sb_head
    add a,#100h-(O_SEATS-ST_HEAD)
    jnc sb_crs
    mov r1,a                    ; the seats: 16 bytes each
    add a,#100h-SEATS*SEAT_REC
    jc sb_cj
    mov a,r1
    anl a,#0Fh
    jb3 sb_flag
    xch a,r1                    ; a name's letter
    swap a
    anl a,#7
    rl a
    rl a
    rl a
    orl a,r1
    add a,#NAMES&0FFh
    mov r1,a
sb_p7:
    xorb STCH,HD_ROW1
    mov a,#NAMES>>8
    jmp poke_one
sb_flag:
    xrl a,#S_FLAGS
    jz sb_fl
    xrl a,#S_FLAGS!S_TO_PAR
    jz sb_par
    xrl a,#S_TO_PAR!S_MAPX
    jz sb_map
    xrl a,#S_MAPX!S_MAPY
    jnz sb_x
    inc a
sb_map:                         ; (the map is under 256 pixels wide)
    xch a,r1
    swap a
    anl a,#7
    rl a
    add a,r1
    add a,#MAPXY&0FFh
    mov r1,a
    xget TXTM
    jnz sb_x
    jmp sb_p6
sb_par:
    mov a,r1
    swap a
    anl a,#7
    add a,#MAPXY&0FFh
    mov r1,a
    xget TXTM
    xrl a,#TX_CARD
    jnz sb_x
    jmp sb_p6
sb_fl:
    mov a,r1
    swap a
    anl a,#7
    add a,#SEATFL&0FFh
    mov r1,a
sb_p6:
    xorb STCH,HD_TEXT
    mov a,#SEATFL>>8
    jmp poke_one
sb_crs:                         ; A: its place, back from O_SEATS
    add a,#O_SEATS-ST_HEAD
    mov r1,a
    xget TXTM
    add a,#100h-TX_WAIT         ; (0: the waiting room, 1: its settings)
    anl a,#0FEh
    jnz sb_x
    mov a,r1
    add a,#SCRIPT&0FFh
    mov r1,a
    jmp sb_p7
sb_x:
    ret
sb_head:
    mov a,r1
    add a,#ST&0FFh
    FCALL st_get
    xrl a,r7
    jz sb_x
    mov a,r1
    add a,#means&0FFh
    movp a,@a
    jz sb_put
    mov r0,#DTMP
    mov @r0,a
    mov r0,#STCH
    movx a,@r0
    mov r0,#DTMP
    orl a,@r0
    mov r0,#STCH
    movx @r0,a
sb_put:
    mov a,r1
    add a,#ST&0FFh
    mov r1,a
    mov a,#ST>>8
    jmp poke_one

; means: what a change of each byte of the head has to be written for.
HDB     equ HD_ROW0|HD_ROW1
means:
    db HDB, HD_ROW1, HD_TEXT, HD_ROW0               ; phase seat host hole
    db HD_TEXT, HD_TEXT, HD_ROW0                    ; at of par
    db HD_ROW1, HD_ROW1, HDB, HDB, 0, 0, 0          ; yards16 subject sub turn sv sid
    db HD_ROW1, HD_ROW1, HD_ROW1, HDB, HD_ROW1, 0   ; lie dist16 unit club stroke
    db HD_ROW0, HD_ROW0, 0, 0, HD_ROW1              ; wind16 aim16 putt
    db HD_ROW0, HD_ROW0, HD_ROW0                    ; fall16 clock
    db HD_MSG, HD_MSG, HD_MSG, HD_MSG, HD_MSG       ; message seat value16 count
    db 10 dup (HD_TEXT)                             ; settings course16
    if $-means<>ST_HEAD
    error "dec.inc: means is not the head's"
    endif

; fe_unseen: (fr_end's) a segment of a shot behind a text screen: it counts
; as played.
fe_unseen:
    mov r1,#DFL
    mov a,@r1
    jb0 fu_whole
    jmp fe_reset
fu_whole:
    xorb TXF,TX_DONE
    jmp fe_reset

; g_text: a byte of a row of words, r7: net.inc has the room for it.
g_text:
    mov r0,#DTMP
    mov a,r7
    mov @r0,a
    GOTO PG_NET,N_TEXT

    if $ > 0B00h
    error "dec.inc: page $A has run out"
    endif

; ===========================================================================
    org 0B00h
; v_begin: a scene's frame, its offset whole: the next one of the scene we
; have, or a new scene's first.
v_begin:
    mov a,r7
    jnz vb_bad                  ; (a scene is under 256 bytes)
    mov r0,#OFFL
    mov a,@r0
    jz vb_new
    xget SCOFF
    mov r1,#OFFL
    xrl a,@r1
    jnz vb_bad
    xget SCSV
    mov r1,#DNUM
    xrl a,@r1
    jnz vb_bad
    mov r0,#SCRN                ; the run its last frame ended in
    mov r1,#RUNN
    movx a,@r0
    mov @r1,a
    inc r0
    inc r1
    movx a,@r0
    mov @r1,a
    inc r0
    inc r1
    movx a,@r0
    mov @r1,a
    mov r0,#DST
    inc @r0
    mov r0,#RUNN
    mov a,@r0
    jz vb_x
    jmp aim
vb_new:
    mov r0,#DNUM
    mov a,@r0
    xset SCSV
    mov r0,#SCPH
    mov @r0,#0
    clr a
    xset VFLAGS
    xset SCOFF                  ; (if this frame is bad, no next one fits: the
                                ; last scene may have ended just where it begins)
    xorb DHOLD,H_BLANK          ; the picture goes before any of it comes
    mov r0,#DST
    inc @r0
stop:                           ; the step ends here
    mov r0,#DCNT
    mov @r0,#1
vb_x:
    ret
vb_bad:                         ; what came before it is missing: nor may its
    call owe                    ; end, its sums good, make the thing whole
    mov r0,#DTYPE
    mov @r0,#0
sg_drop:
    mov r0,#DST
    mov @r0,#P_DROP&0FFh
    ret

; owe: something was lost: a RESYNC, of everything. Clobbers A, r0.
owe:
    xorb RHOLD,80h
    xorb NLINK,NL_LOST
    clr a
    xset RFLAG
    ret

; s_begin: a segment's frame, its offset whole.
s_begin:
    mov r0,#OFFL
    mov a,@r0
    jnz sg_on
    mov r1,#DNUM                ; its first
    mov a,@r1
    xset SEGSID
    xget TMP2
    xset SEGNO
    xget TXTM                   ; (nobody plays it behind a text screen)
    jnz sg_drop
    xget TXF                    ; (the one before was heard as done)
    anl a,#(~TX_DONE)&0FFh
    movx @r0,a
    clr a
    xset QDONE
    xset SEGLEN
sg_on:
    mov a,r7
    jnz vb_bad
    xget SEGLEN
    mov r1,#OFFL
    xrl a,@r1
    jnz vb_bad
    xget SEGSID
    mov r1,#DNUM
    xrl a,@r1
    jnz vb_bad
    xget TMP2
    mov r1,a
    xget SEGNO
    xrl a,r1
    jnz vb_bad
    call sg_drop                ; (what is longer than the buffer)
    mov r1,#OFFL
    mov a,@r1
    cpl a
    add a,#SCRLEN+1
    mov r0,#RUNN
    mov @r0,a
    jz vb_bad
    inc r0
    mov @r0,#SCRIPT>>8
    inc r0
    mov a,@r1
    add a,#SCRIPT&0FFh
    mov @r0,a
    jmp aim

; g_room: a room's record begins, r7 its first byte: kept from ST on.
g_room:
    mov r0,#DTYPE
    mov a,@r0
    xrl a,#CS_TEXT
    jz g_words
    call sg_drop
    mov r0,#DNUM
    mov a,@r0
    add a,#100h-MAX_ROOMS
    jc sg_x
    mov a,@r0
    swap a
    mov r1,a
    rr a
    add a,r1
    add a,#ST&0FFh
    mov r1,#ST>>8
    mov r0,#RUNN
    mov @r0,#ROOM_REC
    jmp run_go
g_words:
    jmp g_text
; g_course: a course's: its number is.
g_course:
    call sg_drop
    xget CFSTL
    cpl a
    inc a
    mov r0,#DNUM
    add a,@r0
    mov @r0,a                   ; (its place in what was asked for)
    add a,#100h-CRS_PAGE
    jc sg_x
    mov a,@r0
    rl a
    add a,#MAPXY&0FFh
    mov r1,#MAPXY>>8
    mov r0,#RUNN
    mov @r0,#2
    jmp run_go
sg_x:
    ret

    if $ > 0C00h
    error "dec.inc: page $B has run out"
    endif
    if (SCRP<>SCRN+1)||(SCRL<>SCRP+1)
    error "dec.inc: ram.inc's order has changed"
    endif

; ===========================================================================
    org 0C00h
; fr_end: a frame's end (its 0): the sums against the two held back, then
; what its kind does. Clobbers A, r0, r1, r7.
fr_end:
    mov r0,#DN
    mov a,@r0
    jz fe_reset                 ; (nothing between two zeros)
    xrl a,#2
    jnz fe_bad
    mov r0,#DST
    mov a,@r0
    inc a
    jz fe_bad                   ; no type
    mov r0,#DS1
    mov a,@r0
    xrl a,r5
    jnz fe_bad
    inc r0
    mov a,@r0
    xrl a,r6
    jnz fe_bad
    mov r0,#QUIETL              ; a good one: the link is alive
    clr a
    rept 5
    movx @r0,a
    inc r0
    endm
    movx @r0,a                  ; (QDONE)
    mov r0,#DTYPE
    mov a,@r0
    xrl a,#CS_COMMIT
    jz fe_commit
    xrl a,#CS_COMMIT!CS_SCENE
    jz fe_scene
    xrl a,#CS_SCENE!CS_SCRIPT
    jz fe_script
    xrl a,#CS_SCRIPT!CS_ERROR
    jz fe_error
    xrl a,#CS_ERROR!CS_ROOM
    jz fe_room
    xrl a,#CS_ROOM!CS_COURSE
    jz fe_to_crs
    jmp fe_words
fe_to_crs:
    jmp fe_crs
fe_room:                        ; how many rooms there are
    mov r0,#DFL
    mov a,@r0
fe_list:
    xset RCNT
    xorb NEVT,EV_LIST
    jmp fe_stop
fe_reset:
    clr a
    mov r4,a                    ; DCODE
    mov r0,#DFLAG
    mov @r0,a
    mov r0,#DN
    mov @r0,a
    inc r0
    mov @r0,#0FFh               ; DST: f_type
    inc r0
    mov @r0,a                   ; DS1, DS2, RUNN
    inc r0
    mov @r0,a
    inc r0
    mov @r0,a
    mov r0,#OFFL
    mov @r0,a
    ret
fe_bad:
    call owe
    jmp fe_reset
fe_commit:
    xget NLINK
    jb1 fe_c1
fe_cx:
    jmp fe_reset
fe_c1:
    jb3 fe_cx                   ; NL_LOST
    orl a,#NL_HEARD
    movx @r0,a
    mov r0,#OFFL
    mov a,@r0
    jz fe_c2
    xset NACK
fe_c2:
    xorb NEVT,EV_STATE
fe_stop:
    call stop
    jmp fe_reset
fe_error:
    mov r0,#OFFL
    mov a,@r0
    xset NERR
    xorb NEVT,EV_ERROR
    jmp fe_stop
fe_scene:
    mov r0,#SCRN                ; the run it ended in
    mov r1,#RUNN
    mov a,@r1
    movx @r0,a
    inc r0
    inc r1
    mov a,@r1
    movx @r0,a
    inc r0
    inc r1
    mov a,@r1
    movx @r0,a
    inc r1                      ; (OFFL)
    mov a,@r1
    xset SCOFF
    mov r1,#DFL
    mov a,@r1
    jb0 fe_whole
    jmp fe_reset
fe_whole:
    mov r1,#SCPH                ; all of it?
    mov a,@r1
    xrl a,#PH_DONE
    jnz fe_bad
    mov r1,#RUNN
    mov a,@r1
    jnz fe_bad
    mov a,#VF_WHOLE|VF_NEW
    xset VFLAGS
    xorb NEVT,EV_SCENE
    jmp fe_stop
fe_script:
    xget TXTM
    jz fe_seen
    jmp fe_unseen
fe_seen:
    mov r1,#OFFL
    mov a,@r1
    xset SEGLEN
    mov r1,#DFL
    mov a,@r1
    jb0 fe_seg
    jmp fe_reset
fe_seg:                         ; (it is played in the scene we have; with
    xset SEGFL                  ; everything asked for again, it is not)
    xget VFLAGS
    anl a,#VF_WHOLE
    jz fe_bad
    xget RHOLD
    jb7 fe_owed
fe_play:
    xorb DHOLD,H_SEG
    jmp fe_stop
fe_owed:                        ; (the STATE alone: played all the same)
    xget RFLAG
    jnz fe_play
    jmp fe_reset

    if $ > 0D00h
    error "dec.inc: page $C has run out"
    endif
    if P_DROP&0FFh<>DEC_DROP
    error "dec.inc: DEC_DROP"
    endif
    if (QDONE<>QUIETL+5)
    error "dec.inc: ram.inc's order has changed"
    endif

; ===========================================================================
    org 0D00h
; sc_byte: a scene's byte r7 that is not in a run: by SCPH.
sc_byte:
    mov r0,#OFFL
    inc @r0
    mov r0,#SCPH
    mov a,@r0
    add a,#sc_tab&0FFh
    jmpp @a
sc_tab: db c_head&0FFh          ; the header's first
        db c_count&0FFh         ; how many bands and quads
PH_ONES equ 2
        db c_ones&0FFh          ; ...and singles
PH_ROW  equ 3
        db c_row&0FFh           ; a band's row
PH_COL  equ 4
        db j_col&0FFh           ; ...its colours,
PH_LCOL equ 5
        db j_lcol&0FFh          ; ...a load's
PH_LOAD equ 6
        db j_load&0FFh          ; ...and its first column
PH_QUAD equ 7
        db j_quad&0FFh          ; the quads
PH_SING equ 8
        db j_sing&0FFh          ; the singles
PH_DONE equ 9
        db c_x&0FFh
j_col:  jmp c_col               ; (JMPP stays in its page)
j_lcol: jmp c_lcol
j_load: jmp c_load
j_quad: jmp c_quad
j_sing: jmp c_sing

; g_type: the frame's first byte: its type, and so what comes next.
g_type:
    mov r0,#DTYPE
    mov a,r7
    mov @r0,a
    mov r1,#P_QOL&0FFh
    xrl a,#CS_PATCH
    jz gt_x
    mov r1,#P_ONE&0FFh
    xrl a,#CS_PATCH!CS_COMMIT
    jz gt_x
    xrl a,#CS_COMMIT!CS_ERROR
    jz gt_x
    mov r1,#P_SID&0FFh
    xrl a,#CS_ERROR!CS_SCRIPT
    jz gt_x
    mov r1,#P_VSV&0FFh
    xrl a,#CS_SCRIPT!CS_SCENE
    jz gt_scene
    mov r1,#P_ROM&0FFh
    xrl a,#CS_SCENE!CS_ROOM
    jz gt_room
    mov r1,#P_CRS&0FFh
    xrl a,#CS_ROOM!CS_COURSE
    jz gt_crs
    mov r1,#(P_ROM+2)&0FFh      ; (words: every byte g_room's, until it says)
    xrl a,#CS_COURSE!CS_TEXT
    jz gt_x
    jmp gt_drop
gt_crs:
    xget TXTM                   ; ...a course: for the settings alone
    xrl a,#TX_SET
    jz gt_x
gt_drop:                        ; nobody wants it, nor its end
    mov r0,#DTYPE
    mov @r0,#0
    mov r1,#P_DROP&0FFh
gt_x:
    mov r0,#DST
    mov a,r1
    mov @r0,a
    ret
gt_scene:                       ; ...the picture's
    xget TXTM
    jz gt_x
    jmp gt_drop
gt_room:
    xget TXTM
    dec a                       ; (TX_ROOM)
    jz gt_x
    jmp gt_drop
    if TX_ROOM<>1
    error "dec.inc: gt_room"
    endif

; run_go: RUNN bytes to page r1, address A: this one is the first.
run_go:
    mov r0,#RUNL
    mov @r0,a
    dec r0
    mov a,r1
    mov @r0,a
    call aim
    mov a,r7
    mov r1,#FN_W_REGDATA
    movx @r1,a
    mov r0,#RUNL
    inc @r0
    mov r0,#RUNN
    mov a,@r0
    dec a
    mov @r0,a
c_x:
    ret

c_head:
    inc @r0
    mov r0,#RUNN
    mov @r0,#SCENE_HDR
    mov r1,#VHDR>>8
    mov a,#VHDR&0FFh
    jmp run_go

c_count:                        ; the counts; every character parked under the
    inc @r0                     ; screen until its own comes
    mov a,r7
    anl a,#0Fh
    xset SCB
    rl a                        ; the first band's place: the last of them
    rl a                        ; stands just before BANDEND
    cpl a
    add a,#(BANDEND+4+1)&0FFh
    xset SCI
    xset SCSTART
    mov a,r7
    swap a
    anl a,#0Fh
    xset SCQ
    clr a
    xset SCLINE
    mov a,#LOADS&0FFh
    xset SCLD
    mov a,#GUT
    xset SCG
    mov r0,#DSAVE
    mov a,r2
    mov @r0,a
    mov r2,#SINGLES>>8
    mov a,#SINGLES&0FFh
    FCALL poke_at
    mov r2,#(NVIEW+NGAUGE)*4+40
    mov r0,#FN_W_REGDATA
    mov a,#SPR_OFF
cc_l:
    movx @r0,a
    djnz r2,cc_l
    mov r0,#DSAVE
    mov a,@r0
    mov r2,a
    ret

c_ones:
    inc @r0
    mov a,r7
    xset SCS
    ret

c_row:                          ; a band's row: the one before it ends there
    inc @r0
    mov a,r7
    anl a,#VDC_LOAD
    jz cr_c
    inc @r0                     ; (PH_LCOL)
cr_c:
    mov a,r7
    anl a,#(~VDC_LOAD)&0FFh
    add a,#Y_PIC
    mov r1,a
    jmp band_end

; fe_crs: (fr_end's) a course: how many are held, now (they come in order).
; The list's end has no record: none.
fe_crs:
    mov r1,#DST
    mov a,@r1
    xrl a,#P_DROP&0FFh
    jnz fc_none
    mov r1,#DNUM
    mov a,@r1
    add a,#100h-CRS_PAGE
    jc fc_not                   ; (not of those asked for)
    mov a,@r1
    inc a
    jmp fe_list
fc_not:
    jmp fe_reset
fc_none:
    clr a
    jmp fe_list

    if $ > 0E00h
    error "dec.inc: page $D has run out"
    endif

; ===========================================================================
    org 0E00h
; band_end: the last band ends at line r1, where the next begins: its count
; down, now known. The first begins at the top of the picture, in BAND0.
band_end:
    xget SCLINE
    xch a,r1
    movx @r0,a
    xch a,r1
    jz be_x                     ; there was none
    xrl a,#Y_PIC
    jz be_first
    xrl a,#Y_PIC
    cpl a                       ; 256 - its lines
    add a,r1
    cpl a
    mov r0,#DTMP
    mov @r0,a
    mov r0,#DSAVE
    mov a,r2
    mov @r0,a
    mov r2,#BANDS>>8
    xget SCI
    add a,#100h-4
    FCALL poke_at
    mov r0,#DTMP
    mov a,@r0
    mov r0,#FN_W_REGDATA
    movx @r0,a
    mov r0,#DSAVE
    mov a,@r0
    mov r2,a
    ret
be_first:
    mov a,r1
    cpl a
    add a,#2                    ; (1 - line)
    xset SCARM
be_x:
    ret

c_col:                          ; a band's colours: BANDS gets them, 0, 0
    mov @r0,#PH_ROW
    call band_at
    mov r0,#FN_W_REGDATA
    mov a,r7
    movx @r0,a
    clr a
    movx @r0,a
    movx @r0,a
    jmp band_next

c_lcol:                         ; a load's: the background's alone, then these
    inc @r0
    xget SCLINE
    xrl a,#Y_PIC
    jz cl_first
    call band_at
    mov a,r7
    rr a
    rr a
    rr a
    anl a,#7
    mov r1,a
    mov a,r7
    anl a,#38h
    orl a,r1
    mov r0,#FN_W_REGDATA
    movx @r0,a
    mov a,r7
    movx @r0,a
    xget SCLD
    mov r0,#FN_W_REGDATA
    movx @r0,a
    ret
cl_first:
    mov a,r7
    xset SCCOL
    ret

c_load:                         ; its first column: kept too, for the gauge
    mov @r0,#PH_ROW
    xget SCG
    mov r1,a
    inc a
    movx @r0,a
    mov a,r7
    movx @r1,a
    xget SCLINE
    xrl a,#Y_PIC
    jz cd_first
    call band_next
    xget SCLD
    add a,#COLS
    movx @r0,a
    add a,#100h-COLS
    mov r1,#LOADS>>8
cd_go:
    mov r0,#RUNN
    mov @r0,#COLS
    jmp cd_run
cd_first:
    call band_count
    mov r1,#GRID0>>8
    mov a,#GRID0&0FFh
    jmp cd_go
cd_run:
    jmp run_go

; band_at: POKE at band SCI's second byte. Clobbers A, r0, r1.
band_at:
    mov r0,#DSAVE
    mov a,r2
    mov @r0,a
    mov r2,#BANDS>>8
    xget SCI
    inc a
    FCALL poke_at
    mov r0,#DSAVE
    mov a,@r0
    mov r2,a
    ret

; band_next: that band is in; band_count: ...or row 0's, which is not in
; BANDS. The last one ends with the picture; then the characters. Clobbers A,
; r0, r1.
band_next:
    xget SCI
    add a,#4
    movx @r0,a
band_count:
    xget SCB
    dec a
    movx @r0,a
    jnz bc_x
    mov r1,#L_END
    call band_end
    mov r1,#SCPH
    mov @r1,#PH_QUAD
    xget SCQ
    jnz bc_x
bc_sing:                        ; no quads, or they are on their way
    mov r1,#SCPH
    mov @r1,#PH_SING
    xget SCS
    jnz bc_x
    mov @r1,#PH_DONE
bc_x:
    ret

c_quad:
    xget SCQ                    ; ten bytes each
    mov r1,a
    rl a
    rl a
    add a,r1
    rl a
    mov r1,#RUNN
    mov @r1,a
    call bc_sing
    mov r1,#QUADS>>8
    mov a,#QUADS&0FFh
    jmp cd_run
c_sing:
    mov @r0,#PH_DONE
    xget SCS                    ; four each
    rl a
    rl a
    mov r1,#RUNN
    mov @r1,a
    mov r1,#SINGLES>>8
    mov a,#SINGLES&0FFh
    jmp cd_run

; fe_words: (fr_end's) a row of words is whole: net.inc's, and then on as a
; STATE (D_TEND).
fe_words:
    xrl a,#CS_COURSE!CS_TEXT
    jz fw_on
    jmp fe_reset
fw_on:
    GOTO PG_NET,N_TEND

    if $ > 0F00h
    error "dec.inc: page $E has run out"
    endif

    PAGE_TAIL
