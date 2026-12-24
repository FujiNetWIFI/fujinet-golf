; h89io.asm -- the H89's console without waiting, and its frame clock.
; (FujiBarrage's, from M.U.L.E.'s client's; with the line's speed, and the
; jiffy the swing's key came in.)
;
; The terminal (the H19 inside the H89) is on the CPU board's 8250 at
; E8h, at 9600 baud: a byte every millisecond. The BIOS's CONOUT waits for
; each, which would take most of a frame. Here the screen's bytes go into a
; ring (tx_ring) and leave from four places, never waited on:
;   - the 8250's own interrupt when its transmitter empties (with the
;     keyboard's, RST 3): on a real machine one byte follows the last with
;     nobody watching the line, whatever the program is doing;
;   - con_emit, as a byte is put in the ring, and con_pump and con_wait,
;     which the main loop calls whenever it waits (frame_wait);
;   - the BIOS's 2 ms clock interrupt (RST 1, the jump at 0008h), which
;     we go through first: two bytes a tick at most, so the screen keeps
;     moving while a FujiBus call or the game's logic holds the CPU.
; FujiNet Go H89 Desktop's 8250 raises no interrupt for an empty
; transmitter: there the last three carry the line, at about three
; quarters of its speed.
;
; The keyboard: the 8250's receive interrupt (RST 3, the jump at 0018h) is
; ours while the game runs. Each byte goes into rx_ring, except XOFF and
; XON (13h, 11h): the terminal sends those when its own input queue fills
; (ESC E and the like take it a while), and they stop and start the ring
; at once. The BIOS's handler is out of the way, and with it its habit of
; ringing the bell into the screen's bytes when its buffer fills.
;
; The frame clock: the clock interrupt counts 60ths of a second (3/25 of
; a frame a tick) in frame_count, like the other platforms' interrupts.
;
; Both vectors are read when we start (the BIOS puts them there at cold
; boot; where it is depends on the system's size) and put back on the way
; out. A BIOS without JPs there isn't one we know: con_install says no.
;
; HDOS (H89_HDOS) has the monitor ROM at 0000h, whose RST 1 counts TICKS and
; jumps through HDOS's table at 201Fh (a JP a vector, 3 bytes each: RST 1's
; is 201Fh, RST 3's 2025h). Those two jumps are what we take over, as the
; BIOS's at 0008h and 0018h. HDOS gets us out with .EXIT: only those and
; os_print differ.

        SECTION code_user

        PUBLIC  _con_install, _con_remove, _con_put, _con_free, _con_pump
        PUBLIC  _con_flushed, _kbd_get, _ticks_now, _os_print, _os_exit
        PUBLIC  _frame_count, _tx_count, _tx_held, _tx_waits
        PUBLIC  _con_idle, _con_rate, _con_set_rate, _kbd_fire_at, _con_wait
        PUBLIC  con_emit, TICKS         ; (nsfast.asm times the card's bytes by it)
        PUBLIC  con_room, con_feed, con_kick    ; (h19row.asm)
        PUBLIC  con_send, tx_ring, tx_head      ; (h19row.asm puts a run's bytes in the ring itself)

        defc    CON_DATA = $E8          ; RBR / THR
        defc    CON_IER  = $E9
        defc    CON_IIR  = $EA
        defc    CON_LCR  = $EB          ; bit 7: E8h and E9h are the divisor
        defc    CON_LSR  = $ED          ; bit 0 a byte in, bit 5 THR empty, bit 6 the last bit gone
IFDEF H89_HDOS
        defc    VEC_CLK  = $201F        ; the monitor's RST 1 counts TICKS, then jumps here
        defc    VEC_CON  = $2025        ; its RST 3 (0018h) jumps here
        defc    TICKS    = $201B        ; the 2 ms count
ELSE
        defc    VEC_CLK  = $0008
        defc    VEC_CON  = $0018
        defc    TICKS    = $000B        ; the BIOS's 2 ms count
ENDIF
        defc    TXN      = 256          ; ring sizes (powers of two; 256 at most: the heads are bytes;
                                        ; and no less: h19row.asm's puts wrap at a byte).
                                        ; The transmitter's is a quarter of a second of a 9600 baud
                                        ; line: the line is fed through a pass that takes a window
                                        ; of a scene off the card and decodes it (40 ms and more)
        defc    RXN      = 32
        defc    HOLD_MAX = 125          ; ticks an XOFF holds without an XON

; uint8_t con_install(void): 1 when the vectors are ours
_con_install:
        ld      a,(VEC_CLK)
        cp      $C3
        jr      nz,ci_no
        ld      a,(VEC_CON)
        cp      $C3
        jr      nz,ci_no
        di
        ld      hl,(VEC_CLK+1)
        ld      (clk_old+1),hl
        ld      hl,(VEC_CON+1)
        ld      (con_old),hl
        ld      hl,clk_isr
        ld      (VEC_CLK+1),hl
        ld      hl,rx_isr
        ld      (VEC_CON+1),hl
        in      a,(CON_IER)
        ld      (ier_old),a
        ld      a,3                     ; a byte in, and the transmitter free
        out     (CON_IER),a
        ld      (installed),a
        ei
        ld      l,1
        ret
ci_no:
        ld      l,0
        ret

; void con_remove(void): the ring emptied, the BIOS's vectors back
_con_remove:
        ld      a,(installed)
        or      a
        ret     z
cr_drain:
        call    _con_pump
        ld      a,(tx_tail)
        ld      hl,tx_head
        cp      (hl)
        jr      nz,cr_drain
        di
        ld      hl,(clk_old+1)
        ld      (VEC_CLK+1),hl
        ld      hl,(con_old)
        ld      (VEC_CON+1),hl
        ld      a,(ier_old)
        out     (CON_IER),a
        xor     a
        ld      (installed),a
        ei
        ret

; The clock's interrupt, before the BIOS's (which acknowledges it, counts
; TICKS and ends in EI; RET): no EI here.
clk_isr:
        push    af
        push    hl
IF H89_PROF
        ; (a profiling build: the interrupted PC into a ring, for the harness)
        push    de
        ld      hl,6
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        ld      a,(_h89_prof_at)
        ld      l,a
        ld      h,0
        add     hl,hl
        push    bc
        ld      bc,_h89_prof
        add     hl,bc
        pop     bc
        ld      (hl),e
        inc     hl
        ld      (hl),d
        ld      hl,_h89_prof_at
        inc     (hl)
        pop     de
ENDIF
        ld      a,(fr_acc)
        add     a,3
        cp      25
        jr      c,ck_nf
        sub     25
        ld      hl,(_frame_count)
        inc     hl
        ld      (_frame_count),hl
ck_nf:
        ld      (fr_acc),a
        call    tx_send
        call    tx_send
        pop     hl
        pop     af
clk_old:
        jp      0                       ; (the BIOS's handler, set above)

; One byte from the ring to the 8250, if it has room and we aren't held.
; Interrupts off. Keeps everything but AF and HL.
tx_send:
        ld      a,(tx_hold)
        or      a
        ret     nz
        ld      a,(tx_tail)
        ld      hl,tx_head
        cp      (hl)
        ret     z                       ; empty
        in      a,(CON_LSR)
        and     $20
        ret     z                       ; the 8250 is busy
        push    de
        ld      a,(tx_tail)
        ld      e,a
        ld      d,0
        ld      hl,tx_ring
        add     hl,de
        ld      a,(hl)
        out     (CON_DATA),a
        ld      a,e
        inc     a
        and     TXN-1
        ld      (tx_tail),a
        ld      hl,(_tx_count)
        inc     hl
        ld      (_tx_count),hl
        pop     de
        ret

; The 8250's interrupt: its transmitter free, or a byte typed. Replaces the
; BIOS's while we run. The transmitter first, and by the shortest way: the
; 8250 holds one byte, so every cycle between its going empty and the next
; byte's arrival is the line idle (this path is 170 cycles; a character at
; 19200 baud is 1067).
rx_isr:
        push    af
        push    hl
        in      a,(CON_LSR)
        and     $20
        jr      z,rx_keys               ; (not free: a key, then)
        ld      a,(tx_hold)
        or      a
        jr      nz,rx_keys
        ld      a,(tx_tail)
        ld      hl,tx_head
        cp      (hl)
        jr      z,rx_keys               ; nothing waits
        ld      hl,tx_ring
        add     a,l
        ld      l,a
        jr      nc,rx_out
        inc     h
rx_out:
        ld      a,(hl)
        out     (CON_DATA),a
        ld      a,(tx_tail)
        inc     a
        and     TXN-1
        ld      (tx_tail),a
        ld      hl,(_tx_count)
        inc     hl
        ld      (_tx_count),hl
rx_keys:
        push    de
rx_more:
        in      a,(CON_LSR)
        rrca
        jr      nc,rx_done
        in      a,(CON_DATA)
        and     $7F
        cp      $13
        jr      z,rx_xoff
        cp      $11
        jr      z,rx_xon
        cp      ' '                     ; the swing's key: the jiffy it came in
        jr      nz,rx_key
        ld      a,(_frame_count)
        ld      (_kbd_fire_at),a
        ld      a,' '
rx_key:
        ld      d,a
        ld      a,(rx_head)
        ld      e,a
        inc     a
        and     RXN-1
        ld      hl,rx_tail
        cp      (hl)
        jr      z,rx_more               ; full: dropped
        ld      (rx_head),a
        ld      a,d
        ld      d,0
        ld      hl,rx_ring
        add     hl,de
        ld      (hl),a
        jr      rx_more
rx_xoff:
        ld      a,1
        ld      (tx_hold),a
        ld      (_tx_held),a
        ld      hl,(TICKS)
        ld      (xoff_at),hl
        jr      rx_more
rx_xon:
        xor     a
        ld      (tx_hold),a
        jr      rx_more
rx_done:
        in      a,(CON_IIR)             ; (read as its source, the transmitter's interrupt is taken back)
        pop     de
        pop     hl
        pop     af
        ei
        ret

; void con_pump(void): what the 8250 can take now (two bytes at most)
_con_pump:
        ld      a,(tx_hold)
        or      a
        jr      z,cp_go
        ld      hl,(TICKS)              ; held: an XON may have been lost
        ld      de,(xoff_at)
        or      a
        sbc     hl,de
        ld      de,HOLD_MAX
        sbc     hl,de
        ret     c
        xor     a
        ld      (tx_hold),a
cp_go:
        di
        call    tx_send
        call    tx_send
        ei
        ret

; void con_wait(uint8_t jiffy) __z88dk_fastcall: wait while frame_count's
; low byte is `jiffy`, looking at the 8250 all the while: a byte goes the
; moment the last has left (looked at once a pass of a C loop, the line lost
; a tenth of its speed to the looking)
_con_wait:
        ld      a,(_frame_count)
        cp      l
        ret     nz
        in      a,(CON_LSR)
        and     $20
        jr      z,_con_wait
        push    hl
        call    _con_pump
        pop     hl
        jr      _con_wait

; void con_put(uint8_t c) __z88dk_fastcall: into the ring (pumping while
; it is full)
_con_put:
        ld      a,(tx_head)
        ld      e,a
        inc     a
        and     TXN-1
        ld      d,a
cput_wait:
        ld      a,(tx_tail)
        cp      d
        jr      nz,cput_room
        push    hl
        ld      hl,(_tx_waits)
        inc     hl
        ld      (_tx_waits),hl
        pop     hl
        push    de
        push    hl
        call    _con_pump
        pop     hl
        pop     de
        jr      cput_wait
cput_room:
        ld      a,l
        ld      l,e
        ld      h,0
        ld      bc,tx_ring
        add     hl,bc
        ld      (hl),a
        ld      a,d
        ld      (tx_head),a
        ret

; con_emit: A into the ring, unchecked (src/h89/h19row.asm: its caller
; knows there is room). The byte first, then the head the interrupt reads.
; Keeps BC, DE, HL. The 8250 is not looked at: the transmitter's interrupt
; takes the ring's bytes one after another, and where that chain has
; stopped (the ring ran empty) the next run's first byte or the clock
; starts it again within 2 ms. (It was looked at here, and a byte sent
; when it was free: 200 cycles a byte more, and with the line faster than
; the sender, every byte.)
con_emit:
        push    hl
        push    af
        ld      a,(tx_head)
        ld      hl,tx_ring
        add     a,l
        ld      l,a
        jr      nc,ce_ring
        inc     h
ce_ring:
        pop     af
        ld      (hl),a
        ld      hl,tx_head
        inc     (hl)                    ; (TXN is 256: it wraps by itself)
        pop     hl
        ret

; con_room: A = room in the ring. Keeps BC, DE, HL. (h19row.asm)
con_room:
        push    hl
        ld      a,(tx_head)
        ld      l,a
        ld      a,(tx_tail)
        sub     l
        dec     a
        and     TXN-1
        pop     hl
        ret

; con_kick: the ring's next byte into the 8250, if it is free. Keeps BC, DE,
; HL. (h19row.asm, as it reads along a row: where the transmitter does not
; interrupt, a row read without a look is a line left idle)
con_kick:
        in      a,(CON_LSR)
        and     $20
        ret     z
; con_send: the same, for a caller that has just seen the 8250 free.
con_send:
        push    hl
        di
        call    tx_send
        ei
        pop     hl
        ret

; con_feed: con_pump, keeping BC, DE, HL. (h19row.asm)
con_feed:
        push    hl
        push    de
        push    bc
        call    _con_pump
        pop     bc
        pop     de
        pop     hl
        ret

; uint8_t con_free(void): room in the ring
_con_free:
        ld      a,(tx_head)
        ld      b,a
        ld      a,(tx_tail)
        sub     b
        dec     a
        and     TXN-1
        ld      l,a
        ret

; uint8_t con_flushed(void): 1 when the ring is empty
_con_flushed:
        ld      a,(tx_tail)
        ld      hl,tx_head
        sub     (hl)
        ld      l,1
        ret     z
        ld      l,0
        ret

; uint8_t con_idle(void): 1 when the ring is empty and the 8250 has sent
; its last bit
_con_idle:
        ld      a,(tx_tail)
        ld      hl,tx_head
        sub     (hl)
        ld      l,0
        ret     nz
        in      a,(CON_LSR)
        and     $40
        ret     z
        inc     l
        ret

; uint8_t con_rate(void): the 8250's divisor (12: 9600 baud, 6: 19200), or
; 0 when it is more than a byte
_con_rate:
        di
        in      a,(CON_LCR)
        ld      b,a
        or      $80
        out     (CON_LCR),a
        in      a,(CON_DATA)
        ld      l,a
        in      a,(CON_IER)
        ld      h,a
        ld      a,b
        out     (CON_LCR),a
        ei
        ld      a,h
        or      a
        ret     z
        ld      l,0
        ret

; void con_set_rate(uint8_t divisor) __z88dk_fastcall
_con_set_rate:
        di
        in      a,(CON_LCR)
        ld      b,a
        or      $80
        out     (CON_LCR),a
        ld      a,l
        out     (CON_DATA),a
        xor     a
        out     (CON_IER),a
        ld      a,b
        out     (CON_LCR),a
        ei
        ret

; int kbd_get(void): the next byte typed, or -1
_kbd_get:
        ld      a,(rx_tail)
        ld      hl,rx_head
        cp      (hl)
        jr      z,kg_none
        ld      e,a
        ld      d,0
        ld      hl,rx_ring
        add     hl,de
        ld      l,(hl)
        ld      h,0
        inc     a
        and     RXN-1
        ld      (rx_tail),a
        ret
kg_none:
        ld      hl,-1
        ret

; uint16_t ticks_now(void): the 2 ms count, read whole (one instruction:
; the interrupt comes before it or after)
_ticks_now:
        ld      hl,(TICKS)
        ret

; void os_print(const char *s) __z88dk_fastcall: a '$'-ended string,
; through the OS (before the console is ours, or after)
IFDEF H89_HDOS
        defc    SCALL_EXIT = 0
        defc    SCALL_SCOUT = 2

_os_print:
        ld      a,(hl)
        cp      '$'
        ret     z
        push    hl
        rst     $38
        defb    SCALL_SCOUT
        pop     hl
        inc     hl
        jr      _os_print

; void os_exit(void): .EXIT
_os_exit:
        xor     a
        rst     $38
        defb    SCALL_EXIT
        jr      _os_exit
ELSE
_os_print:
        push    ix
        push    iy
        ex      de,hl
        ld      c,9
        call    5
        pop     iy
        pop     ix
        ret

; void os_exit(void): a warm boot (the CCP's memory may be the screen's)
_os_exit:
        jp      0
ENDIF

        SECTION bss_user

IF H89_PROF
        PUBLIC  _h89_prof, _h89_prof_at
_h89_prof:      defs    512
_h89_prof_at:   defs    1
ENDIF
_frame_count:   defs    2
_tx_count:      defs    2               ; bytes sent (the harness reads it)
_tx_held:       defs    1               ; an XOFF has come (ditto)
_tx_waits:      defs    2               ; con_put found the ring full (ditto)
_kbd_fire_at:   defs    1               ; frame_count's low byte when the last SPACE came
fr_acc:         defs    1
installed:      defs    1
ier_old:        defs    1
con_old:        defs    2
tx_hold:        defs    1
xoff_at:        defs    2
tx_head:        defs    1
tx_tail:        defs    1
rx_head:        defs    1
rx_tail:        defs    1
tx_ring:        defs    TXN
rx_ring:        defs    RXN
