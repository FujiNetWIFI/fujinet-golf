; net.asm -- the link: the stream protocol (docs/PROTOCOL.md) over the FujiNet
; cartridge's TCP socket. src/net.c and the Adam's nstrans.c in one, for a
; machine with 1K: the transport is FujiBarrage's src/coleco/net.asm (the
; Astrocade client's before it).
;
; One step a frame, which never waits. The socket is driven one transaction
; at a time, each posted in one frame and seen answered in a later one: a
; WRITE of a frame of ours, if one is due; else, with bytes known waiting, a
; READ of them (never more than are waiting: firmware before afe7dddaa drops
; a short read's bytes); else a STATUS. A READ's bytes are in the cartridge's
; reply window until the next transaction, so they are all decoded first:
; COBS into fbuf, a frame at each 0, its Fletcher sum checked, then applied.
;
; What the C keeps in arrays: the STATE is in the VRAM (ST_V), patched in
; place; its first 73 bytes (everything but the seats and the card) are
; copied to st at each commit, and a screen reads the rest when it draws.
; The scene goes straight to the picture's decoder. A script's segment is
; in the VRAM (SCRIPT_V). The CATALOG's frames are dropped: ours is in ROM.
; The rooms' records lie where the STATE will (there is none yet).

        defc    NK_READ = 1             ; nkind: the transaction out
        defc    NK_STATUS = 2
        defc    NK_WRITE = 3
        defc    NL_LINK = 1             ; nlink: the socket is open
        defc    NL_JOINED = 2           ;   HELLO sent: in a room
        defc    NL_HEARD = 4            ;   a commit came since
        defc    EV_STATE = $01          ; nevt: what this frame's step brought
        defc    EV_ERROR = $02
        defc    EV_LOST = $04
        defc    EV_SCRIPT = $10
        defc    EV_TEXT = $20
        defc    TX_HELLO = $01          ; txf: frames of ours that are due, the first first
        defc    TX_RESYNC = $02
        defc    TX_DONE = $04
        defc    TX_ACT = $08
        defc    TX_CREDIT = $10
        defc    TX_QUIET = $20
        defc    TX_PING = $40
        defc    TX_ROOMS = $80
        defc    TX2_COURSES = $01       ; txf2
        defc    TX2_BYE = $02
        defc    NCOPEN = $4F            ; 'O'
        defc    NCCLOSE = $43           ; 'C'
        defc    NCREAD = $52            ; 'R'
        defc    NCWRITE = $57           ; 'W'
        defc    NCSTAT = $53            ; 'S'
        defc    NMRDWR = $0C            ; OPEN's mode: read and write
        defc    FL_ROOM = $01           ; the room's key holds our server and room
        defc    PING_EVERY = 300        ; frames between keepalives
        defc    DEAD_AFTER = 900        ; frames without a frame: the link is gone
        defc    ASK_AGAIN = 60          ; HELLO, or our D, unanswered: again
        defc    RESYNC_GAP = 30         ; frames between RESYNCs
        defc    QUIET_SAY = 60          ; frames of silence before a quiet credit
        defc    NTIMEOUT = 240          ; frames a transaction may be out
        defc    RD_MAX = 192            ; the most a READ asks for
        defc    FMAX = 128              ; a decoded frame, at most
        defc    ACT_MAX = 9             ; an action in the queue: its length, seq, act, 6 args
        defc    ACT_Q = 3
        defc    ST_HOT = O_SEATS        ; the STATE's bytes kept in RAM

; ---- VRAM bytes ----
; vcopy_in: BC bytes from DE (RAM) to the VRAM at HL. Clobbers all.
vcopy_in:
        call    vlock
        call    vwrite
        jp      vfree
; vcopy_out: BC bytes of the VRAM at HL to DE (RAM). Clobbers all.
vcopy_out:
        call    vlock
        call    vread
        jp      vfree

; ---- entries ----
; ninit: a socket just opened: nothing out, taken or half decoded.
ninit:  ld      hl,nkind
        ld      b,net_end-nkind
        xor     a
ni_1:   ld      (hl),a
        inc     hl
        djnz    ni_1
        ld      a,$FF
        ld      (roomn),a
        ld      (cn),a
        ret

; nhello: sit down in srvtbl: the STATE zeroed (it comes whole), nothing of
; a room held or owed, HELLO due. (The socket's own counts go on: taken, and
; whatever frame is half decoded.)
nhello: ld      hl,room0
        ld      b,net_end-room0
        xor     a
nh_0:   ld      (hl),a
        inc     hl
        djnz    nh_0
        ld      a,$FF
        ld      (cn),a
        ld      a,(nlink)
        and     NL_LINK
        or      NL_JOINED
        ld      (nlink),a
        call    vlock
        ld      hl,ST_V
        ld      bc,STATE_LEN
        xor     a
        call    vfill
        call    vfree
        ld      hl,st
        ld      b,ST_HOT
        xor     a
nh_1:   ld      (hl),a
        inc     hl
        djnz    nh_1
        ld      a,NONE
        ld      (myseat),a
        ld      (st+O_SEAT),a
        xor     a
        ld      (_view_sv),a
        ld      (_view_whole),a
        ld      a,TX_HELLO
        ld      (txf),a
        ret

; nopen: the socket, to the room's key's server or the build's. A = 1 open.
nopen:  ld      a,(nlink)
        and     NL_LINK
        ld      a,1
        ret     nz
        call    sopen
        or      a
        ret     z
        call    ninit
        ld      a,1
        ret

; nclose: the socket shut: first what is owed goes (an action: LEAVE), and
; BYE if we are in a room still; a second at most.
nclose: ld      a,(nlink)
        and     NL_LINK
        ret     z
        xor     a
        ld      (dleft),a
        ld      (txf2),a
        ld      a,(txf)
        and     TX_ACT
        ld      (txf),a
        ld      a,(nlink)
        and     NL_JOINED
        jr      z,nc_0
        ld      a,TX2_BYE
        ld      (txf2),a
nc_0:   ld      b,60
nc_1:   ld      a,(txf)
        ld      hl,txf2
        or      (hl)
        ld      hl,nkind
        or      (hl)
        jr      z,nc_2
        ld      a,(nlink)
        and     NL_LINK
        jr      z,nc_2
        push    bc
        call    wait1
        call    ntxn
        call    npost
        pop     bc
        djnz    nc_1
nc_2:   jp      sclose

; nact: an action: A the act, HL its arguments, B how many (0-6). Returns
; its seq in A (the commit that answers it says so: acked). A full queue
; drops it.
nact:   ld      c,a
        ld      a,(aqn)
        cp      ACT_Q
        ret     nc
        push    hl
        ld      e,a                     ; its place: aq + 9 * aqn
        add     a,a
        add     a,a
        add     a,a
        add     a,e
        ld      e,a
        ld      d,0
        ld      hl,aq
        add     hl,de
        ld      a,b
        add     a,2
        ld      (hl),a                  ; its payload's length
        inc     hl
        ld      a,(aseq)
        inc     a
        jr      nz,na_1
        inc     a
na_1:   ld      (aseq),a
        ld      (hl),a
        inc     hl
        ld      (hl),c
        inc     hl
        ex      de,hl
        pop     hl
        ld      a,b
        or      a
        jr      z,na_2
        ld      c,b
        ld      b,0
        ldir
na_2:   ld      hl,aqn
        inc     (hl)
        ld      a,(txf)
        or      TX_ACT
        ld      (txf),a
        ld      a,(aseq)
        ret

; ndone: the segment is played: D(sid, seg, taken), again every ASK_AGAIN
; frames until something comes.
ndone:  ld      a,(segsid)
        ld      (dsid),a
        ld      a,(segno)
        ld      (dseg),a
        xor     a
        ld      (segrdy),a
        ld      (qd),a
        inc     a
        ld      (dowed),a
        ld      a,(txf)
        or      TX_DONE
        ld      (txf),a
        ret

; nresync: something was lost: the state, the scene and the script again,
; whole (no sooner than RESYNC_GAP frames after the last asking).
nresync:
        ld      a,(rhold)
        or      $80
        ld      (rhold),a
        ret

; ncourses: ask for the page of the course list from place HL.
ncourses:
        ld      (cfirst),hl
        ld      a,$FF
        ld      (cn),a
        ld      a,(txf2)
        or      TX2_COURSES
        ld      (txf2),a
        ret

; nstep: one frame of the link.
nstep:  xor     a
        ld      (nevt),a
        ld      a,(nlink)
        and     NL_LINK
        jr      nz,ns_1
        ld      a,EV_LOST
        ld      (nevt),a
        ret
ns_1:   call    ntxn                    ; 1. the transaction out
        ld      a,(nevt)
        or      a
        ret     nz                      ; (lost)
        call    decode                  ; 2. what a READ brought
        ld      a,(nevt)
        and     EV_ERROR
        ret     nz
        call    npost                   ; 3. the next transaction
        jp      ntick                   ; 4. the clocks

; ---- the transactions ----
; ntxn: the transaction out: answered? A READ's bytes are to decode; a
; STATUS says what waits, or that the socket is shut.
ntxn:   ld      a,(nkind)
        or      a
        ret     z
        ld      hl,nwait
        inc     (hl)
        ld      a,(hl)
        cp      NTIMEOUT
        jr      z,nlost
        call    mdone
        ret     nz                      ; still out
        ld      hl,nkind
        ld      c,(hl)
        ld      (hl),0
        call    mack
        jr      nz,nt_9                 ; a NAK: nothing
        ld      a,c
        cp      NK_READ
        jr      nz,nt_2
        ld      a,(FNRXLL)              ; a READ's bytes: decode them
        ld      (dleft),a
        xor     a
        ld      (drpos),a
        ret
nt_2:   cp      NK_STATUS
        ret     nz
        ld      hl,(FNRDATA)            ; STATUS: the bytes waiting
        ld      (nbw),hl
        ld      a,h
        or      l
        ret     nz
        ld      a,(FNRDATA+2)           ; ... or none, but connected
        or      a
        ret     nz
        jr      nlost
nt_9:   ld      hl,0                    ; (what is waiting asked again: a STATUS)
        ld      (nbw),hl
        ret
nlost:  xor     a
        ld      (nlink),a
        ld      (nkind),a
        ld      a,(nevt)
        or      EV_LOST
        ld      (nevt),a
        ret

; npost: the next transaction, once nothing is out and the last READ is
; decoded: a WRITE, else a READ of what is waiting, else a STATUS.
npost:  ld      a,(nkind)
        or      a
        ret     nz
        ld      a,(dleft)
        or      a
        ret     nz
        ld      a,(txf)
        ld      hl,txf2
        or      (hl)
        jp      nz,postw
        ld      hl,(nbw)
        ld      a,h
        or      l
        jr      nz,postr
        ld      e,NCSTAT                ; none known waiting: STATUS
        ld      l,2
        call    mstartn
        xor     a
        call    fnparb
        xor     a
        call    fnparb
        ld      a,NK_STATUS
        jr      np_go
postr:  ld      de,RD_MAX               ; READ what is waiting, up to RD_MAX
        or      a
        sbc     hl,de
        jr      nc,np_1                 ; (RD_MAX of it, the rest kept)
        add     hl,de                   ; (all of it)
        ex      de,hl
        ld      hl,0
np_1:   ld      (nbw),hl
        push    de
        ld      e,NCREAD
        ld      l,1
        call    mstartn
        pop     hl
        call    mparw
        ld      a,NK_READ
np_go:  ld      (nkind),a
        xor     a
        ld      (nwait),a
        jp      mpost

; postw: one frame of ours, the first that is due: built in rawbuf (its
; type, its payload, the Fletcher sums), then its COBS and a 0 as a WRITE.
postw:  ld      de,rawbuf+1
        ld      a,(txf)
        ld      c,a
        bit     0,c
        jp      nz,pw_hello
        bit     1,c
        jp      nz,pw_resync
        bit     2,c
        jp      nz,pw_done
        bit     3,c
        jp      nz,pw_act
        bit     4,c
        jp      nz,pw_credit
        bit     5,c
        jp      nz,pw_quiet
        bit     6,c
        jp      nz,pw_ping
        bit     7,c
        jp      nz,pw_rooms
        ld      a,(txf2)
        bit     0,a
        jp      nz,pw_courses
        ld      a,(txf2)                ; BYE
        and     $FF-TX2_BYE
        ld      (txf2),a
        ld      a,SC_BYE
        jp      pw_send

pw_hello:
        ld      a,c
        and     $FF-TX_HELLO
        ld      (txf),a
        ld      hl,hello0               ; version, flags
        ld      bc,2
        ldir
        ld      a,(watching)            ; (HELLO_WATCH)
        ld      (rawbuf+1+H_FLAGS),a
        ld      hl,srvtbl               ; the room's id, our name (NUL-padded)
        ld      bc,ROOM_LEN
        ldir
        ld      hl,myname
        ld      bc,NAME_LEN
        ldir
        ld      hl,hello1               ; this machine's picture
        ld      bc,HELLO_LEN-2-ROOM_LEN-NAME_LEN
        ldir
        xor     a                       ; bytes 33-34 none; 35: the letters in our row
        ld      (de),a
        inc     de
        ld      (de),a
        inc     de
        ld      a,TEXT_W
        ld      (de),a
        inc     de
        ld      a,(_nmi_pal)            ; (a 50 Hz machine says so)
        or      a
        jr      z,ph_1
        ld      a,50
        ld      (rawbuf+1+H_HZ),a
ph_1:   ld      a,SC_HELLO
        jp      pw_send
hello0: defb    PROTO_VERSION, 0
hello1: defb    VIEW_W & 255, VIEW_W / 256, VIEW_H, VIEW_PAR, 60, FAM_CELL, 8, 1, 0
        defb    0, 0, SCRIPT_BUF & 255, SCRIPT_BUF / 256, CAP_EXACT, PLAT_COLECO

pw_resync:
        ld      a,c
        and     $FF-TX_RESYNC
        ld      (txf),a
        ld      a,(taken)               ; taken, and the catalog's bytes held: all of them
        ld      (credited),a
        ld      (de),a
        inc     de
        ld      hl,(st+O_CAT_LEN)
        ld      a,h
        or      l
        jr      nz,prs_1
        ld      hl,CATLEN
prs_1:  ex      de,hl
        ld      (hl),e
        inc     hl
        ld      (hl),d
        inc     hl
        ex      de,hl
        ld      hl,0
        ld      (seglen),hl
        ld      hl,net_resyncs
        inc     (hl)
        ld      a,SC_RESYNC
        jp      pw_send

pw_done:
        ld      a,c
        and     $FF-TX_DONE
        ld      (txf),a
        ld      a,(dsid)
        ld      (de),a
        inc     de
        ld      a,(dseg)
        ld      (de),a
        inc     de
        ld      a,(taken)
        ld      (credited),a
        ld      (de),a
        inc     de
        ld      a,SC_DONE
        jp      pw_send

pw_act: ld      hl,aq                   ; the oldest action: its length, then seq, act, args
        ld      c,(hl)
        ld      b,0
        inc     hl
        ldir
        push    de
        ld      hl,aq+ACT_MAX           ; the rest move down
        ld      de,aq
        ld      bc,ACT_MAX*(ACT_Q-1)
        ldir
        pop     de
        ld      hl,aqn
        dec     (hl)
        jr      nz,pa_1
        ld      a,(txf)
        and     $FF-TX_ACT
        ld      (txf),a
pa_1:   ld      a,SC_ACT
        jp      pw_send

pw_credit:
        ld      a,c
        and     $FF-TX_CREDIT
        ld      (txf),a
        ld      a,(taken)
        ld      (credited),a
        ld      (de),a
        inc     de
        ld      a,SC_CREDIT
        jp      pw_send

pw_quiet:
        ld      a,c
        and     $FF-TX_QUIET
        ld      (txf),a
        ld      a,(taken)
        ld      (credited),a
        ld      (de),a
        inc     de
        ld      a,CREDIT_QUIET
        ld      (de),a
        inc     de
        ld      a,SC_CREDIT
        jp      pw_send

pw_ping:
        ld      a,c
        and     $FF-TX_PING
        ld      (txf),a
        ld      a,SC_PING
        jp      pw_send

pw_rooms:
        ld      a,c
        and     $FF-TX_ROOMS
        ld      (txf),a
        ld      a,SC_ROOMS
        jp      pw_send

pw_courses:
        and     $FF-TX2_COURSES
        ld      (txf2),a
        ld      hl,(cfirst)
        ex      de,hl
        ld      (hl),e
        inc     hl
        ld      (hl),d
        inc     hl
        ex      de,hl
        ld      a,SC_COURSES
        ; fall into pw_send

; pw_send: the frame's type A; its payload ends at DE. The sums, the WRITE.
pw_send:
        ld      (rawbuf),a
        ex      de,hl                   ; Fletcher-16 over rawbuf up to HL
        ld      de,rawbuf
        or      a
        sbc     hl,de
        ld      b,l                     ; its length
        ld      a,l
        add     a,2
        ld      (rawn),a
        ex      de,hl
        ld      c,0                     ; s1
        ld      d,0                     ; s2
ps_1:   ld      a,c
        add     a,(hl)
        call    mod255
        ld      c,a
        add     a,d
        call    mod255
        ld      d,a
        inc     hl
        djnz    ps_1
        ld      (hl),c
        inc     hl
        ld      (hl),d
        ld      e,NCWRITE               ; the WRITE: its length (COBS adds one, then the 0)
        ld      l,1
        call    mstartn
        ld      a,(rawn)
        add     a,2
        ld      l,a
        ld      h,0
        call    mparw
        call    cobsout
        ld      a,NK_WRITE
        jp      np_go

; mod255: A, just added (CY its carry), mod 255: a carry is 1 (256 is 1 mod
; 255), and 255 is 0.
mod255: jr      nc,md_1
        inc     a
md_1:   cp      255
        ret     nz
        xor     a
        ret

; cobsout: rawbuf's rawn bytes as COBS into the TX stream, then a 0: each
; run up to a zero (or the end) is its length + 1, then its bytes.
cobsout:
        ld      hl,rawbuf
        ld      a,(rawn)
        ld      b,a
co_1:   push    hl
        ld      c,0
co_2:   ld      a,b
        or      a
        jr      z,co_3
        ld      a,(hl)
        or      a
        jr      z,co_3
        inc     hl
        inc     c
        dec     b
        jr      co_2
co_3:   pop     hl
        ld      a,c
        inc     a
        call    fntxbyt
        ld      a,c
        or      a
        jr      z,co_5
co_4:   ld      a,(hl)
        call    fntxbyt
        inc     hl
        dec     c
        jr      nz,co_4
co_5:   ld      a,b
        or      a
        jr      z,co_6
        inc     hl                      ; a zero: past it, the next run
        dec     b
        jr      co_1
co_6:   xor     a
        jp      fntxbyt

; ---- the clocks ----
ntick:  ld      hl,rhold                ; a RESYNC owed, once the gap is over
        ld      a,(hl)
        and     $7F
        jr      z,nk_2
        dec     (hl)
        jr      nk_3
nk_2:   bit     7,(hl)
        jr      z,nk_3
        ld      (hl),RESYNC_GAP
        ld      a,(txf)
        or      TX_RESYNC
        ld      (txf),a
nk_3:   ld      a,(credited)            ; taken - credited >= 48: a credit
        ld      b,a
        ld      a,(taken)
        sub     b
        cp      48
        jr      c,nk_4
        ld      a,(txf)
        or      TX_CREDIT
        ld      (txf),a
nk_4:   ld      hl,(quiet)
        inc     hl
        ld      (quiet),hl
        ld      a,l                     ; nothing for a second: say so (and every 256 frames after)
        cp      QUIET_SAY
        jr      nz,nk_5
        ld      a,(txf)
        or      TX_QUIET
        ld      (txf),a
nk_5:   ld      de,DEAD_AFTER+1         ; quiet too long: gone
        or      a
        sbc     hl,de
        jp      nc,nlost
        ld      hl,(qping)              ; every PING_EVERY: a credit and a PING
        inc     hl
        ld      (qping),hl
        ld      de,PING_EVERY
        or      a
        sbc     hl,de
        jr      nz,nk_6
        ld      (qping),hl
        ld      a,(txf)
        or      TX_CREDIT|TX_PING
        ld      (txf),a
nk_6:   ld      a,(dowed)               ; our D unanswered for ASK_AGAIN: again
        or      a
        jr      z,nk_7
        ld      hl,qd
        inc     (hl)
        ld      a,(hl)
        cp      ASK_AGAIN
        jr      c,nk_7
        ld      (hl),0
        ld      a,(txf)
        or      TX_DONE
        ld      (txf),a
nk_7:   ld      hl,qask                 ; every ASK_AGAIN: HELLO, if unanswered
        inc     (hl)
        ld      a,(hl)
        cp      ASK_AGAIN
        ret     c
        ld      (hl),0
        ld      a,(nlink)
        and     NL_JOINED|NL_HEARD
        cp      NL_JOINED
        ret     nz
        ld      a,(txf)
        or      TX_HELLO
        ld      (txf),a
        ret

; ---- the decoder ----
; decode: all of the READ's bytes: COBS undone into fbuf as they come (a code
; byte n says n-1 bytes follow, then a 0 unless n is FFh or the frame ends);
; at each 0 the frame is checked and applied. taken counts every byte.
decode: ld      a,(dleft)
        or      a
        ret     z
dc_1:   ld      a,(drpos)
        ld      l,a
        ld      h,FNRDATA/256
        ld      a,(hl)
        ld      c,a
        ld      hl,drpos
        inc     (hl)
        ld      hl,taken
        inc     (hl)
        ld      a,c
        or      a
        jr      nz,dc_3
        ; a 0: the frame's end
        ld      a,(flen)
        ld      hl,drem
        or      (hl)
        ld      hl,dbad
        or      (hl)
        jr      z,dc_2
        call    fend                    ; A: its length, or FFh
        push    af
        xor     a
        ld      (flen),a
        ld      (drem),a
        ld      (dzero),a
        ld      (dbad),a
        ld      hl,0                    ; something came: the link is alive
        ld      (quiet),hl
        ld      (qping),hl
        ld      (qask),a
        ld      (dowed),a
        pop     af
        cp      $FF
        jr      nz,dc_ok
        ld      hl,net_why              ; a bad one: ask again
        inc     (hl)
        call    nresync
        jr      dc_next
dc_ok:  call    frame
        ld      a,(nevt)
        and     EV_ERROR
        jr      nz,dc_stop
        ld      a,(nevt)                ; a commit, or a script to play: the screen first (a
        and     EV_STATE|EV_SCRIPT      ; scene that follows is drawn only on the picture's
        jr      z,dc_next               ; screen); the rest of the READ next frame
        ld      hl,dleft
        dec     (hl)
        ret
dc_2:   xor     a
        ld      (dzero),a
        jr      dc_next
dc_3:   ld      a,(flen)
        cp      FMAX
        jr      c,dc_4
        ld      a,1
        ld      (dbad),a                ; too long: wait for the next 0
        jr      dc_next
dc_4:   ld      a,(drem)
        or      a
        jr      nz,dc_6
        ld      a,(dzero)               ; a code byte: the zero it stood for first
        or      a
        jr      z,dc_5
        call    fput0
dc_5:   ld      a,c
        dec     a
        ld      (drem),a
        ld      a,c
        cp      $FF
        ld      a,1
        jr      nz,dc_5a
        xor     a
dc_5a:  ld      (dzero),a
        jr      dc_next
dc_6:   dec     a
        ld      (drem),a
        ld      a,c
        call    fputa
dc_next:
        ld      hl,dleft
        dec     (hl)
        jp      nz,dc_1
        ret
dc_stop:
        xor     a                       ; (an E frame: what follows is nothing to us)
        ld      (dleft),a
        ret

; fput0, fputa: a byte (0, or A) onto the frame
fput0:  xor     a
fputa:  push    af
        ld      a,(flen)
        ld      e,a
        ld      d,0
        ld      hl,fbuf
        add     hl,de
        pop     af
        ld      (hl),a
        ld      hl,flen
        inc     (hl)
        ret

; fend: the frame's end: A its length (type and payload), or FFh if it is
; no frame (cut short, too long, a wrong sum).
fend:   ld      a,(dbad)
        ld      hl,drem
        or      (hl)
        jr      nz,fe_bad
        ld      a,(flen)
        cp      3
        jr      c,fe_bad
        sub     2
        ld      b,a
        ld      e,a                     ; its length
        ld      hl,fbuf
        ld      c,0
        ld      d,0
fe_1:   ld      a,c
        add     a,(hl)
        call    mod255
        ld      c,a
        add     a,d
        call    mod255
        ld      d,a
        inc     hl
        djnz    fe_1
        ld      a,(hl)
        cp      c
        jr      nz,fe_bad
        inc     hl
        ld      a,(hl)
        cp      d
        jr      nz,fe_bad
        ld      a,e
        ret
fe_bad: ld      a,$FF
        ret

; ---- a frame: A its length, in fbuf (its type, then its payload) ----
frame:  ld      (fn),a
        ld      a,(fbuf)
        cp      CS_PATCH
        jr      z,f_patch
        cp      CS_COMMIT
        jp      z,f_commit
        cp      CS_SCENE
        jp      z,f_scene
        cp      CS_SCRIPT
        jp      z,f_script
        cp      CS_TEXT
        jp      z,f_text
        cp      CS_ROOM
        jp      z,f_room
        cp      CS_COURSE
        jp      z,f_course
        cp      CS_ERROR
        ret     nz                      ; (the CATALOG's and anything else: dropped)
        ld      a,(fbuf+1)
        ld      (nerr),a
        ld      a,(nevt)
        or      EV_ERROR
        ld      (nevt),a
        ret

; W: row, letters: a row of the server's words, whole (none: cleared)
f_text: ld      a,(fn)
        sub     2
        ret     c
        cp      TEXT_W+1
        jr      c,ft_1
        ld      a,TEXT_W
ft_1:   ld      c,a                     ; C: the letters
        ld      a,(fbuf+1)
        cp      N_TEXTS
        ret     nc
        call    text_at
        ex      de,hl
        ld      hl,fbuf+2
        ld      b,0
        ld      a,c
        or      a
        jr      z,ft_2
        ldir
ft_2:   xor     a
        ld      (de),a
        ld      a,(nevt)
        or      EV_TEXT
        ld      (nevt),a
        ret

; text_at: HL = the words of row A (TEXT_TALK, TEXT_WATCH). Keeps BC.
text_at:
        ld      hl,ntext
        or      a
        ret     z
        ld      de,TEXT_W+1
tt_1:   add     hl,de
        dec     a
        jr      nz,tt_1
        ret

; Q: runs of off16, len, bytes into the STATE
f_patch:
        ld      a,1
        ld      (fi),a
fp_1:   ld      a,(fi)                  ; a run's three bytes must be there
        add     a,3
        ld      b,a
        ld      a,(fn)
        cp      b
        ret     c
        ld      a,(fi)
        ld      e,a
        ld      d,0
        ld      hl,fbuf
        add     hl,de
        ld      e,(hl)
        inc     hl
        ld      d,(hl)                  ; DE: the offset
        inc     hl
        ld      c,(hl)                  ; C: the length
        inc     hl                      ; HL: its bytes
        ld      a,c
        cp      MAX_PAYLOAD+1
        ret     nc
        ld      a,(fi)
        add     a,3
        add     a,c
        ld      (fi),a
        ld      b,a
        ld      a,(fn)
        cp      b
        ret     c                       ; (it runs past the frame)
        ld      a,c
        or      a
        jr      z,fp_1
        push    hl
        ld      h,d                     ; off + len <= STATE_LEN
        ld      l,e
        ld      b,0
        add     hl,bc
        push    de
        ld      de,STATE_LEN+1
        or      a
        sbc     hl,de
        pop     de
        pop     hl
        ret     nc
        push    hl
        ld      hl,ST_V
        add     hl,de
        pop     de                      ; DE: the bytes, HL: the VRAM, BC: how many
        call    vcopy_in
        jr      fp_1

; C: the STATE is whole
f_commit:
        ld      a,(nlink)
        and     NL_JOINED
        ret     z
        ld      hl,ST_V
        ld      de,st
        ld      bc,ST_HOT
        call    vcopy_out
        ld      a,(nlink)
        or      NL_HEARD
        ld      (nlink),a
        ld      a,(fbuf+1)
        or      a
        jr      z,fc_1
        ld      (acked),a
fc_1:   ld      a,(st+O_SEAT)
        ld      (myseat),a
        ld      a,(nevt)
        or      EV_STATE
        ld      (nevt),a
        ret

; V: sv, flags, off16, bytes: the scene
f_scene:
        ld      a,(fn)
        cp      6
        ret     c
        ld      hl,(fbuf+3)
        ld      a,h
        or      l
        jr      nz,fs_0
        ld      (scoff),hl              ; a new one
        xor     a
        ld      (vwant),a
        ld      a,(fbuf+1)
        call    tv_begin
        call    sp_wipe
        jr      fs_1
fs_0:   ld      a,(vwant)               ; (the rest of one we have asked for again: play.asm pic_screen)
        or      a
        ret     nz
fs_1:   ld      a,(_view_sv)
        ld      b,a
        ld      a,(fbuf+1)
        cp      b
        jr      nz,fs_bad
        ld      hl,(fbuf+3)
        ld      de,(scoff)
        or      a
        sbc     hl,de
        jr      nz,fs_bad
        ld      a,(fn)
        sub     5
        ld      b,a
        ld      l,a
        ld      h,0
        add     hl,de
        ld      (scoff),hl
        ld      hl,fbuf+5
        jp      tv_feed
fs_bad: ld      hl,net_why+1            ; a piece of it missing
        inc     (hl)
        jp      nresync

; S: sid, seg, flags, off16, bytes: a script's segment
f_script:
        ld      a,(fn)
        cp      6
        ret     c
        ld      hl,(fbuf+4)
        ld      a,h
        or      l
        jr      nz,fx_1
        ld      (seglen),hl             ; a new one
        ld      a,(fbuf+1)
        ld      (segsid),a
        ld      a,(fbuf+2)
        ld      (segno),a
        xor     a
        ld      (segrdy),a
fx_1:   ld      a,(segsid)
        ld      b,a
        ld      a,(fbuf+1)
        cp      b
        jr      nz,fx_bad
        ld      a,(segno)
        ld      b,a
        ld      a,(fbuf+2)
        cp      b
        jr      nz,fx_bad
        ld      hl,(fbuf+4)
        ld      de,(seglen)
        or      a
        sbc     hl,de
        jr      nz,fx_bad
        ld      a,(fn)
        sub     6
        ld      c,a
        ld      b,0
        ld      h,d
        ld      l,e
        add     hl,bc
        push    hl                      ; the segment's new length
        push    de
        ld      de,SCRIPT_BUF+1
        or      a
        sbc     hl,de
        pop     de
        jr      nc,fx_over
        ld      a,c
        or      a
        jr      z,fx_2
        ld      hl,SCRIPT_V
        add     hl,de
        ld      de,fbuf+6
        call    vcopy_in
fx_2:   pop     hl
        ld      (seglen),hl
        ld      a,(fbuf+3)
        and     S_LAST_FRAME
        ret     z
        ld      a,(fbuf+3)
        ld      (segflg),a
        ld      a,1
        ld      (segrdy),a
        ld      a,(nevt)
        or      EV_SCRIPT
        ld      (nevt),a
        ret
fx_over:
        pop     hl
fx_bad: ld      hl,net_why+2
        inc     (hl)
        jp      nresync

; T: index, count, a record: a room (kept where the STATE will be)
f_room: ld      a,(fn)
        cp      3
        ret     c
        ld      a,(fbuf+2)
        cp      9
        jr      c,fr_1
        ld      a,8
fr_1:   ld      (roomn),a
        ld      a,(fn)
        cp      3+ROOM_REC
        ret     c
        ld      a,(fbuf+1)
        cp      8
        ret     nc
        ld      b,a                     ; its bit in roomhave
        inc     b
        xor     a
        scf
fr_2:   rla
        djnz    fr_2
        ld      hl,roomhave
        or      (hl)
        ld      (hl),a
        ld      a,(fbuf+1)              ; its place: ST_V + 24 * index
        call    room_at
        ld      de,fbuf+3
        ld      bc,ROOM_REC
        jp      vcopy_in

; room_at: HL = the VRAM address of room A's record.
room_at:
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl                   ; x8
        ld      d,h
        ld      e,l
        add     hl,hl                   ; x16
        add     hl,de                   ; x24
        ld      de,ST_V
        add     hl,de
        ret

; L: index16, count16, a record: a course of the list (its number is kept)
f_course:
        ld      a,(fn)
        cp      5
        ret     c
        ld      hl,(fbuf+3)
        ld      (ctotal),hl
        ld      a,(cn)
        cp      $FF
        jr      nz,fo_1
        xor     a
        ld      (cn),a
fo_1:   ld      a,(fn)
        cp      5+COURSE_REC
        ret     c
        ld      hl,(fbuf+1)             ; its place in the page
        ld      de,(cfirst)
        or      a
        sbc     hl,de
        ret     c
        ld      a,h
        or      a
        ret     nz
        ld      a,l
        cp      8
        ret     nc
        ld      c,a
        add     a,a
        ld      e,a
        ld      d,0
        ld      hl,cnum
        add     hl,de
        ld      a,(fbuf+5)
        ld      (hl),a
        inc     hl
        ld      a,(fbuf+6)
        ld      (hl),a
        ld      a,(cn)
        ld      b,a
        ld      a,c
        cp      b
        ret     c
        inc     a
        ld      (cn),a
        ret
