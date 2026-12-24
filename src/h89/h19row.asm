; h19row.asm -- the sending of one row of the H19's screen: the hot half of
; src/h89/h19.c, which says what it is for and whose rules these are
; (server/internal/h19/term.go, line for line: the rig holds the bytes sent
; here to its count). In C a cell cost three milliseconds, and the line
; went hungry at 9600 baud; here a cell is a few hundred T-states.
;
;   uint8_t h19_row_begin(void)   the row h19_srow: its first cell that
;       differs (h19_scol) and its last (h19_slast), and from the first on
;       how many cells show something and are to be blank (h19_stale) and
;       how many show what they are to (h19_kept). 0: nothing differs.
;   uint8_t h19_row_send(void)    the row goes on from h19_scol, a cell at
;       a time, into the console's ring. 0: the ring is full, or the jiffy
;       the flush was given till (h19_until) has come: more next time
;       (h19_scol is where); 1: the row is done.
;
; The ring feeds the 8250 as it is filled (con_emit), so the line never
; waits while a row is worked out: left to itself a flush would send a
; whole screen without coming back, and the game would stop for it. It
; comes back when the clock ticks.
;
; A cell is the code as sent in graphics mode, bit 7 for reverse video; 7Fh
; is the text's ^, sent ESC G ^ ESC F.

        SECTION code_user

        PUBLIC  _h19_row_begin, _h19_row_send, _h19_letters
        EXTERN  _ht_src, _ht_dst, _ht_rev, _ht_room, _h19_map   ; h19.c's h19_text
        EXTERN  con_emit, con_room, con_kick            ; h89io.asm
        EXTERN  con_send, tx_ring, tx_head              ; (a run's bytes go into its ring from here)
        EXTERN  _frame_count, _h19_until                ; the clock; the jiffy a flush ends at
        EXTERN  _h19_row, _h19_shown                    ; h19.c: each row's cells wanted, and shown
        EXTERN  _h19_crow, _h19_ccol, _h19_crev         ; the terminal's cursor and video
        EXTERN  _h19_srow, _h19_scol, _h19_stale, _h19_kept, _h19_slast

        defc    COLS = 80
        defc    BLANK = ' '
        defc    REV = $80
        defc    CARET = $7F
        defc    ESC = 27
        defc    NEAR = 3                ; cells to the side the cursor goes without ESC Y
        defc    WIPE = 3                ; cells to go blank, over those right, that make ESC K worth it
        defc    OPMAX = 14              ; one cell's worst: ESC Y r c, ESC K, ESC p, the cell (a caret is five)
        defc    LAST_LF = 23            ; no line feed from this row on: it would scroll
        defc    LOOK = 12               ; cells sent between looks at the clock and the ring
        defc    CON_LSR = $ED           ; the 8250's line status: bit 5, its transmitter free

; HL = the cells shown of row A; keeps BC, DE
shown_row:
        ld      hl,_h19_shown
        jr      row_of
; HL = the cells wanted of row A; keeps BC, DE
want_row:
        ld      hl,_h19_row
row_of:
        add     a,a
        add     a,l
        ld      l,a
        jr      nc,ro_page
        inc     h
ro_page:
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a
        ret

; ---- uint8_t h19_row_begin(void) ----
_h19_row_begin:
        ld      a,(_h19_srow)
        call    want_row
        ex      de,hl                   ; DE: wanted
        ld      a,(_h19_srow)
        call    shown_row               ; HL: shown
        ld      b,COLS
rb_same:                                ; up to the first that differs
        ld      a,(de)
        cp      (hl)
        jr      nz,rb_first
        inc     hl
        inc     de
        djnz    rb_same
        ld      l,0                     ; nothing differs
        ret
rb_first:
        ld      a,COLS
        sub     b
        ld      (_h19_scol),a
        ld      (_h19_slast),a
        ld      c,0                     ; on the stack: stale; C: kept
        push    bc
        ld      c,0
rb_count:
        ld      a,(de)
        cp      (hl)
        jr      z,rb_right
        ld      a,COLS                  ; it differs: the last such so far
        sub     b
        ld      (_h19_slast),a
        ld      a,(de)
        cp      BLANK
        jr      nz,rb_next
        ex      (sp),hl                 ; to be blank and showing something: stale
        inc     l
        ex      (sp),hl
        jr      rb_next
rb_right:
        cp      BLANK                   ; shows what it is to, and that is something: kept
        jr      z,rb_next
        inc     c
rb_next:
        inc     hl
        inc     de
        djnz    rb_count
        call    con_kick                ; (a look at the line once a row read)
        pop     hl                      ; L: stale
        ld      a,l
        ld      (_h19_stale),a
        ld      a,c
        ld      (_h19_kept),a
        ld      l,1
        ret

; ---- uint8_t h19_row_send(void) ----
_h19_row_send:
        xor     a
        ld      (rs_left),a             ; (the ring and the clock looked at before the first cell)
        ld      a,(_h19_srow)
        call    want_row
        ld      a,(_h19_scol)
        ld      c,a
        add     a,l
        ld      e,a
        ld      a,h
        adc     a,0
        ld      d,a                     ; DE: wanted, at the column
        ld      a,(_h19_srow)
        call    shown_row
        ld      a,c
        add     a,l
        ld      l,a
        jr      nc,rs_loop
        inc     h                       ; HL: shown, at the column; C: the column
rs_loop:
        ld      a,(_h19_slast)          ; past the last cell that differed: the row is done
        cp      c
        jr      c,rs_done
        ld      a,(de)
        cp      (hl)
        jr      nz,rs_differs
        cp      BLANK                   ; right already: one fewer kept ahead
        jr      z,rs_next
        ld      a,(_h19_kept)
        or      a
        jr      z,rs_next
        dec     a
        ld      (_h19_kept),a
rs_next:
        inc     hl
        inc     de
        inc     c
        jr      rs_loop
rs_done:
        ld      l,1
        ret
rs_full:
        ld      a,c
        ld      (_h19_scol),a
        ld      l,0
        ret

rs_differs:
        ld      a,(rs_left)             ; cells that may go before the clock and the ring are looked at
        or      a
        jr      nz,rs_may
        ld      a,(_frame_count)        ; the jiffy the flush was given till has come (or
        ld      b,a                     ; gone by): the pass ends
        ld      a,(_h19_until)
        sub     b
        jp      z,rs_full
        jp      m,rs_full
        call    con_room
        cp      OPMAX
        jp      c,rs_full
        rrca                            ; a cell is fourteen bytes at most: a sixteenth of the
        rrca                            ; room is the cells it is good for (twelve at most: the
        rrca                            ; clock is looked at again soon)
        rrca
        and     $0F
        jr      nz,rs_some
        inc     a
rs_some:
        cp      LOOK+1
        jr      c,rs_may
        ld      a,LOOK
rs_may:
        dec     a
        ld      (rs_left),a
        ld      a,(_h19_ccol)           ; the cursor is there already (a run of cells): no move
        cp      c
        jr      nz,rs_move
        ld      a,(_h19_srow)
        ld      b,a
        ld      a,(_h19_crow)
        cp      b
        jr      z,rs_there
rs_move:
        push    hl
        push    de
        push    bc
        ld      a,(_h19_srow)
        ld      (to_row),a
        ld      a,c
        ld      (to_col),a
        call    move
        pop     bc
        pop     de
        pop     hl
rs_there:
        ; the rest of the row wiped, when more of it is stale than is right
        ld      a,(_h19_kept)
        add     a,WIPE-1
        ld      b,a
        ld      a,(_h19_stale)
        cp      b
        jr      c,rs_cell
        jr      z,rs_cell
        ld      a,ESC
        call    con_emit
        ld      a,'K'
        call    con_emit
        push    hl
        ld      a,COLS
        sub     c
        ld      b,a
rs_wipe:
        ld      (hl),BLANK
        inc     hl
        djnz    rs_wipe
        pop     hl
        xor     a
        ld      (_h19_stale),a
        ld      (_h19_kept),a
        ld      a,COLS-1                ; (what was right to the row's end is wiped too, and goes again)
        ld      (_h19_slast),a
        ld      a,(de)
        cp      BLANK
        jp      z,rs_next               ; (it is blank now)
        jr      rs_put
rs_cell:
        ld      a,(de)
        cp      BLANK
        jr      nz,rs_put
        ld      a,(hl)                  ; a cell going blank: one fewer stale ahead
        cp      BLANK
        jr      z,rs_put
        ld      a,(_h19_stale)
        or      a
        jr      z,rs_put
        dec     a
        ld      (_h19_stale),a
rs_put:
        ld      a,(de)
        ld      (hl),a                  ; the terminal shows it now
        ld      b,a
        ld      a,(_h19_crev)           ; in the video that is on, and not the caret: it goes as it is
        xor     b
        jp      m,rs_slow
        ld      a,b
        and     $7F
        cp      CARET
        jr      z,rs_slow
        ; A run's bytes go into the console's ring from here, through the
        ; other registers: HL' the ring's next place, E' its first's low
        ; byte (the ring is 256 bytes, so the place wraps where its low
        ; byte comes round). A call to con_emit for each was a third of
        ; what a cell cost.
        exx
        ld      hl,tx_ring
        ld      e,l
        ld      a,(tx_head)
        add     a,l
        ld      l,a
        jr      nc,rs_ring
        inc     h
rs_ring:
        exx
        ld      a,b
        and     $7F
        exx
        ld      (hl),a
        inc     hl
        ld      a,l
        cp      e
        jr      nz,rs_put1
        dec     h
rs_put1:
        sub     e
        ld      (tx_head),a
        exx
        in      a,(CON_LSR)             ; the 8250 free: the run's first byte starts the line
        and     $20
        call    nz,con_send
        ; A run: the next cell too, while it differs. The cursor is there; and
        ; the row's rest is not to be wiped, for it was not at the run's first
        ; cell, and a run only takes cells from the stale. So neither is asked.
rs_run:
        inc     hl
        inc     de
        inc     c
        ld      a,c
        cp      COLS
        jr      nz,rs_col
        dec     a                       ; (at the last column the cursor stays)
        ld      (_h19_ccol),a
        jp      rs_done
rs_col:
        ld      (_h19_ccol),a
        ld      a,(de)
        cp      (hl)
        jp      z,rs_loop               ; (right already: the run is over)
        ld      b,a
        ld      a,(rs_left)
        or      a
        jp      z,rs_differs            ; (the clock and the ring first)
        dec     a
        ld      (rs_left),a
        ld      a,b
        cp      BLANK                   ; a cell going blank: one fewer stale ahead
        jr      nz,rs_goes
        ld      a,(_h19_stale)
        or      a
        jr      z,rs_goes
        dec     a
        ld      (_h19_stale),a
rs_goes:
        ld      (hl),b
        ld      a,(_h19_crev)
        xor     b
        jp      m,rs_slow
        ld      a,b
        and     $7F
        cp      CARET
        jr      z,rs_slow
        exx                             ; (into the ring: rs_put set the place)
        ld      (hl),a
        inc     hl
        ld      a,l
        cp      e
        jr      nz,rs_put2
        dec     h
rs_put2:
        sub     e
        ld      (tx_head),a
        exx
        in      a,(CON_LSR)             ; (free only where no interrupt takes the ring's bytes:
        and     $20                     ; an 8250 that has none, as the emulator's; or the
        call    nz,con_send             ; sender slower than the line)
        jp      rs_run
rs_slow:                                ; the other video, or the caret: B the cell
        ld      a,b
        push    hl
        push    de
        push    bc
        call    cell
        pop     bc
        pop     de
        pop     hl
        jp      rs_next

; ---- one cell, A, where the cursor is ----
cell:
        ld      c,a
        and     REV
        ld      b,a
        ld      a,(_h19_crev)
        cp      b
        jr      z,ce_video
        ld      a,b
        ld      (_h19_crev),a
        ld      a,ESC
        call    con_emit
        ld      a,b
        or      a
        ld      a,'p'
        jr      nz,ce_switch
        ld      a,'q'
ce_switch:
        call    con_emit
ce_video:
        ld      a,c
        and     $7F
        cp      CARET
        jr      nz,ce_plain
        ld      a,ESC                   ; the text's ^: graphics mode off for it
        call    con_emit
        ld      a,'G'
        call    con_emit
        ld      a,'^'
        call    con_emit
        ld      a,ESC
        call    con_emit
        ld      a,'F'
ce_plain:
        call    con_emit
        ld      a,(_h19_ccol)           ; (at the last column the cursor stays)
        cp      COLS-1
        jr      nc,ce_count
        inc     a
        ld      (_h19_ccol),a
ce_count:
        ret

; ---- the cursor to to_row, to_col, the cheapest way ----
move:
        ld      a,(_h19_crow)
        ld      b,a
        ld      a,(to_row)
        cp      b
        jr      nz,mv_below
        ld      e,NEAR                  ; the same row: across it
        call    side
        ret     nc
        jr      mv_direct
mv_below:
        dec     a                       ; the row below, and not from where a line feed scrolls?
        cp      b
        jr      nz,mv_direct
        ld      a,b
        cp      LAST_LF
        jr      nc,mv_direct
        ld      a,(_h19_ccol)
        ld      b,a
        ld      a,(to_col)
        sub     b                       ; the columns to go, signed
        add     a,NEAR-1
        cp      2*NEAR-1
        jr      nc,mv_return            ; more than two either way
        sub     NEAR-1
        jr      z,mv_feed
        jp      m,mv_feed
        ld      d,a                     ; to the right: the cells between must be in this video
        ld      a,(to_row)
        call    between
        jr      c,mv_direct
mv_feed:
        ld      a,10
        call    con_emit
        ld      a,(to_row)
        ld      (_h19_crow),a
        ld      e,NEAR-1
        jp      side
mv_return:
        ld      a,(to_col)              ; column 0 of the row below: a return and a feed
        or      a
        jr      nz,mv_direct
        ld      a,13
        call    con_emit
        ld      a,10
        call    con_emit
        ld      a,(to_row)
        ld      (_h19_crow),a
        xor     a
        ld      (_h19_ccol),a
        ret
mv_direct:
        ld      a,ESC
        call    con_emit
        ld      a,'Y'
        call    con_emit
        ld      a,(to_row)
        ld      (_h19_crow),a
        add     a,' '
        call    con_emit
        ld      a,(to_col)
        ld      (_h19_ccol),a
        add     a,' '
        jp      con_emit

; Across the cursor's row to to_col, E cells at most: to the right by
; sending the cells between again, to the left by backspaces. Carry: not
; done (too far, or a cell between is in the other video).
side:
        ld      a,(_h19_ccol)
        ld      b,a
        ld      a,(to_col)
        sub     b
        ret     z                       ; there (no carry)
        jr      c,sd_left
        ld      d,a                     ; D cells to the right
        ld      a,e
        cp      d
        ret     c                       ; too far
        ld      a,(_h19_crow)
        call    between
        ret     c
        ld      b,d                     ; HL: the first of them
sd_again:
        ld      a,(hl)
        and     $7F
        call    con_emit
        inc     hl
        djnz    sd_again
        jr      sd_there
sd_left:
        neg
        ld      d,a
        ld      a,e
        cp      d
        ret     c
        ld      b,d
sd_back:
        ld      a,8
        call    con_emit
        djnz    sd_back
sd_there:
        ld      a,(to_col)
        ld      (_h19_ccol),a
        or      a
        ret

; The D cells shown of row A from the cursor's column on: carry when one is
; in the other video, or is the caret (it is not one byte). HL: the first
; of them. Keeps D, E.
between:
        call    shown_row
        ld      a,(_h19_ccol)
        add     a,l
        ld      l,a
        jr      nc,bt_page
        inc     h
bt_page:
        push    hl
        ld      b,d
        ld      a,(_h19_crev)
        ld      c,a
bt_cell:
        ld      a,(hl)
        and     $7F
        cp      CARET
        jr      z,bt_no
        ld      a,(hl)
        and     REV
        cp      c
        jr      nz,bt_no
        inc     hl
        djnz    bt_cell
        pop     hl
        or      a
        ret
bt_no:
        pop     hl
        scf
        ret

; ---- uint8_t h19_letters(void) ----
; ht_src's letters, to its 0 and ht_room of them at most, each as the
; terminal shows it (h19_map) and in the video ht_rev, into the cells at
; ht_dst. 1: a cell changed.
_h19_letters:
        ld      hl,(_ht_src)
        ld      de,(_ht_dst)
        ld      a,(_ht_room)
        or      a
        jr      z,hl_none
        ld      b,a
        ld      c,0                     ; C: a cell changed
hl_loop:
        ld      a,(hl)
        or      a
        jr      z,hl_done
        inc     hl
        and     $7F
        push    hl
        ld      l,a
        ld      h,0
        push    de
        ld      de,_h19_map
        add     hl,de
        pop     de
        ld      a,(_ht_rev)
        or      (hl)
        pop     hl
        ex      de,hl                   ; (HL: the cell)
        cp      (hl)
        jr      z,hl_same
        ld      (hl),a
        ld      c,1
hl_same:
        inc     hl
        ex      de,hl
        djnz    hl_loop
hl_done:
        ld      l,c
        ret
hl_none:
        ld      l,0
        ret

        SECTION bss_user
to_row:         defs    1
to_col:         defs    1
rs_left:        defs    1
