; ---------------------------------------------------------------------------
; num.inc -- numbers as text (resident: every page uses them).
; ---------------------------------------------------------------------------

; DIG2S -- r1 (0-99) as one or two digits stored at DC0.  Leaf.
;   Clobbers A, r0, r1.
DIG2S:  CLR
        LR 0,A
NDG1:   LR A,1
        CI 9
        BC NDG2
        AI -10
        LR 1,A
        LR A,0
        INC
        LR 0,A
        BR NDG1
NDG2:   LR A,0
        NI 0FFH
        BZ NDG3
        AI '0'
        ST
NDG3:   LR A,1
        AI '0'
        ST
        POP

; DECB3 -- r0 (0-255) as 3 digits, right-aligned in spaces, at DC0.  Leaf.
;   Clobbers A, r0-r2.
DECB3:  CLR
        LR 1,A                  ; hundreds
        LR 2,A                  ; tens
DB31:   LR A,0
        CI 99
        BC DB32
        AI -100
        LR 0,A
        LR A,1
        INC
        LR 1,A
        BR DB31
DB32:   LR A,0
        CI 9
        BC DB33
        AI -10
        LR 0,A
        LR A,2
        INC
        LR 2,A
        BR DB32
DB33:   LR A,1
        NI 0FFH
        LI ' '
        BZ DB34
        LR A,1
        AI '0'
DB34:   ST
        LR A,1
        AS 2
        LI ' '
        BZ DB35
        LR A,2
        AI '0'
DB35:   ST
        LR A,0
        AI '0'
        ST
        POP

; NUM16 -- r1:r0 (0-65279) in decimal at DC0, no spaces.  Leaf.
;   Clobbers A, r0-r2, r6, r7.
DWDIG   MACRO d                 ; the digit of d: subtract while r1:r0 >= d
        CLR
        LR 7,A
m_l:    LR A,0
        AI 256-((d)&0FFH)
        LR 2,A
        LR A,1
        LNK
        AI 255-((d)>>8)
        BNC m_out
        LR 1,A
        LR A,2
        LR 0,A
        LR A,7
        INC
        LR 7,A
        BR m_l
m_out:  LR A,7                  ; nothing for a leading 0
        AS 6
        BZ m_no
        LIS 1
        LR 6,A
        LR A,7
        AI '0'
        ST
m_no:
        ENDM
NUM16:  CLR
        LR 6,A                  ; a digit written yet
        DWDIG 10000
        DWDIG 1000
        DWDIG 100
        DWDIG 10
        LR A,0
        AI '0'
        ST
        POP

; ---------------------------------------------------------------------------
; A row of words put together in LINEB: LNEW, then the pieces through DC0,
; then LEND, which fills it out with spaces.
; ---------------------------------------------------------------------------

; LNEW -- LINEB 24 spaces and a NUL; DC0 = LINEB + r1.  Leaf.
;   Clobbers A, r0.
LNEW:   DCI LINEB
        LI TCOLS
        LR 0,A
LNW1:   LI ' '
        ST
        DS 0
        BNZ LNW1
        CLR
        ST
; LCOL -- DC0 = LINEB + r1.  Leaf.  Clobbers A.
LCOL:   DCI LINEB
        LR A,1
        ADC
        POP

; PUTS -- the string at DC1 (a NUL ends it) stored at DC0.  Leaf.  Clobbers A.
PUTS:   XDC
        LM
        XDC
        NI 0FFH
        BZ PUTSX
        ST
        BR PUTS
PUTSX:  POP

; PUTF -- a field of r2 letters at DC1 (a NUL ends it sooner) stored at DC0,
;   lower case raised (the font has none).  Leaf.  Clobbers A, r2.
PUTF:   XDC
        LM
        XDC
        NI 0FFH
        BZ PUTFX
        CI 'a'-1
        BC PUTF1
        CI 'z'
        BNC PUTF1
        AI -20H
PUTF1:  ST
        DS 2
        BNZ PUTF
PUTFX:  POP

; LINE -- LINEB drawn as text row r1 in ink r2.
LINE:   ENTER
        CLR
        LR 0,A
        PI TXAT
        DCI LINEB
        PI TXSTR
        LEAVE

; CENTRE -- Q = DC0, r1 = the column that centres the string there (a row's
;   letters at most).  Leaf.  Clobbers A, DC0.
CENTRE: LR Q,DC
        CLR
        LR 1,A
CNT1:   LM
        NI 0FFH
        BZ CNT2
        LR A,1
        INC
        LR 1,A
        BR CNT1
CNT2:   LR A,1
        COM
        INC
        AI TCOLS
        SR 1
        LR 1,A
        POP

; PUTQ -- the string at Q stored at DC0.  Leaf (goes on in PUTS).
PUTQ:   XDC
        LR DC,Q
        XDC
        JMP PUTS

; ATCOL -- the DC0 of LINEB column c, with its address known at build time.
ATCOL   MACRO c
        DCI LINEB+(c)
        ENDM

; the string s (a label) at DC0
PSTR    MACRO s
        XDC
        DCI s
        XDC
        PI PUTS
        ENDM
