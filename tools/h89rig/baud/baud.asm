; baud.asm -- the terminal's speed, changed as src/h89/h19.c changes it, on a
; real H19's firmware (MAME's h89: tools/h89rig/baud/run.sh loads this at
; 4000h under the monitor). The H89's console 8250 is at E8h; the terminal is
; the other end of its line.
;
;   at 9600 baud: a line of text; ESC r M (the terminal: 19200); wait for the
;   last bit to go, and a little; our divisor 6; ESC n (where is the cursor?)
;   and its answer, ESC Y row column, awaited a fifth of a second;
;   answered: a line of text at 19200, then ESC r L, the wait, our divisor
;   12 and a line at 9600 again;
;   not answered: our divisor 12 (the fall-back), CAN, and a line saying so.
;
; NOSWITCH=1: the ESC r M is left out and the divisor changed all the same:
; a terminal that does not know ESC r, to prove the fall-back.
;
; result: 1 answered, 0 not; reply: the four bytes; flag: A5h when done.

        org     $4000

        defc    CON = $E8
        defc    LCR = $EB
        defc    LSR = $ED
        defc    result = $7000          ; (out of the program: the runner reads them)
        defc    flag = $7001
        defc    reply = $7002

start:
        di
        ld      sp,$7F00
        ld      a,$FF
        ld      (result),a
        xor     a
        ld      (flag),a
        ld      hl,m_slow
        call    puts
IFNDEF NOSWITCH
        ld      hl,m_to_fast
        call    puts
ENDIF
        call    drain
        ld      bc,20
        call    delay
        ld      a,6
        call    setdiv
flush:
        in      a,(LSR)
        rra
        jr      nc,ask
        in      a,(CON)
        jr      flush
ask:
        ld      hl,m_ask
        call    puts
        ld      hl,reply
        ld      b,4
rd_byte:
        ld      de,8600                 ; 48 T-states a turn: a fifth of a second
rd_wait:
        in      a,(LSR)
        rra
        jr      c,rd_got
        dec     de
        ld      a,d
        or      e
        jr      nz,rd_wait
        jr      no_answer
rd_got:
        in      a,(CON)
        ld      (hl),a
        inc     hl
        djnz    rd_byte
        ld      a,(reply)
        cp      $1B
        jr      nz,no_answer
        ld      a,(reply+1)
        cp      'Y'
        jr      nz,no_answer
        ld      a,1
        ld      (result),a
        ld      hl,m_fast
        call    puts
        ld      hl,m_to_slow
        call    puts
        call    drain
        ld      bc,20
        call    delay
        ld      a,12
        call    setdiv
        ld      hl,m_back
        call    puts
        jr      done
no_answer:
        xor     a
        ld      (result),a
        ld      a,12
        call    setdiv
        ld      a,$18                   ; CAN: an escape sequence begun by noise ends
        call    putc
        ld      hl,m_none
        call    puts
done:
        call    drain
        ld      a,$A5
        ld      (flag),a
hang:
        jr      hang

; a 0-ended string
puts:
        ld      a,(hl)
        or      a
        ret     z
        call    putc
        inc     hl
        jr      puts

putc:
        push    af
pc_wait:
        in      a,(LSR)
        and     $20
        jr      z,pc_wait
        pop     af
        out     (CON),a
        ret

; the last bit gone
drain:
        in      a,(LSR)
        and     $40
        jr      z,drain
        ret

; BC milliseconds, about (2.048 MHz)
delay:
        ld      a,128
dl_ms:
        dec     a
        jr      nz,dl_ms
        dec     bc
        ld      a,b
        or      c
        jr      nz,delay
        ret

; the 8250's divisor: A
setdiv:
        ld      c,a
        in      a,(LCR)
        ld      b,a
        or      $80
        out     (LCR),a
        ld      a,c
        out     (CON),a
        xor     a
        out     (CON+1),a
        ld      a,b
        out     (LCR),a
        ret

m_slow:         defm    13, 10, "AT 9600 BAUD: THE QUICK BROWN FOX 0123456789", 13, 10, 0
m_to_fast:      defm    27, "rM", 0
m_ask:          defm    27, "n", 0
m_fast:         defm    "AT 19200 BAUD: THE QUICK BROWN FOX 0123456789", 13, 10, 0
m_to_slow:      defm    27, "rL", 0
m_back:         defm    "BACK AT 9600 BAUD: THE QUICK BROWN FOX 0123456789", 13, 10, 0
m_none:         defm    13, 10, "NO ANSWER AT 19200: STILL AT 9600 BAUD 0123456789", 13, 10, 0

