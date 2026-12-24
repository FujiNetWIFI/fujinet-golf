; input.asm -- controller 1, read straight from its port (no OS7).
;
; The stick is the port's resting state (OUT C0h): its directions and the
; left button, active low, in FCh. OUT 80h turns the port to the keypad: a
; key's wire code in the low nibble, the right button. A real console's
; lines take microseconds to follow the strobe (emulators switch at once: a
; read on the next instruction gets a dead stick), so the keypad is read
; about 21 microseconds after its strobe and the port goes back to the
; stick, which has a whole frame to settle. (OS-7 and EOS do the same.)
;
;   indir   directions held (D_*); evdir those pushed this frame
;   evfire  the left button (FIRE) went down this frame; evbtn2 the right
;   evbtn   either did (the menus)
;   evkey   a key that went down this frame: 0-9, K_STAR, K_HASH; K_NONE

inpoll: in      a,($FC)                 ; the stick (selected since last frame)
        cpl                             ; 1 = pressed
        ld      c,a
        xor     a
        bit     0,c
        jr      z,ip_1
        or      D_UP
ip_1:   bit     1,c
        jr      z,ip_2
        or      D_RIGHT
ip_2:   bit     2,c
        jr      z,ip_3
        or      D_DOWN
ip_3:   bit     3,c
        jr      z,ip_4
        or      D_LEFT
ip_4:   ld      b,a
        ld      a,(indir)
        cpl
        and     b
        ld      (evdir),a               ; up last frame, down now
        ld      a,b
        ld      (indir),a
        ld      a,c
        rlca
        rlca
        and     1
        ld      b,a                     ; B: the left button (FIRE)
        out     ($80),a                 ; the keypad
        ex      (sp),hl                 ; let the lines settle: 76 T-states
        ex      (sp),hl
        ex      (sp),hl
        ex      (sp),hl
        in      a,($FC)
        ld      d,a
        out     ($C0),a                 ; back to the stick
        cpl
        rlca
        rlca
        and     1
        ld      c,a                     ; C: the right button (the second)
        ld      hl,infire               ; up last frame, down now: an event
        ld      a,(hl)
        ld      (hl),b
        xor     1
        and     b
        ld      (evfire),a
        ld      e,a
        inc     hl                      ; (inbtn2)
        ld      a,(hl)
        ld      (hl),c
        xor     1
        and     c
        ld      (evbtn2),a
        or      e
        ld      (evbtn),a
        ld      a,d
        and     $0F                     ; the key's wire code -> the key
        ld      e,a
        ld      hl,kp_codes
        ld      c,0
ip_5:   ld      a,(hl)
        cp      e
        jr      z,ip_6
        inc     hl
        inc     c
        ld      a,c
        cp      12
        jr      nz,ip_5
        ld      c,K_NONE
ip_6:   ld      a,(kraw)                ; the same key as last frame: no event
        ld      d,a
        ld      a,c
        ld      (kraw),a
        cp      d
        jr      nz,ip_7
        ld      c,K_NONE
ip_7:   ld      a,c
        ld      (evkey),a
        ret

; the keys' wire codes: 0-9, *, #
kp_codes:
        defb    $0A, $0D, $07, $0C, $02, $03, $0E, $05, $01, $0B, $09, $06
