; ui.inc -- text on the cart's graphics layer (PTEXT: 4 dots a character;
; 12 lines a row on the screens of words, 5 with TM_SHORT under the picture),
; numbers, and a row built a piece at a time. FujiBlast's src/studio2 ui.inc.
;
; A text screen is 16 columns by 10 rows: row r at line 12 r. PTEXT in SET
; mode clears each character's box first, so text overwrites text.

TXROW   FUNCTION r,(r)*12

; txt_at: the NUL-ended string at R8 (any page: ROM, the cart's RAM) at x
; R9.0, y R9.1, in mode TXM; at most RC.0 characters (txt_at16: 16). R8 is
; left past the last character drawn.
        RFIT    38
txt_at16:
        LDI     16
        PLO     RC
txt_at: PARS
        GLO     R9
        PD
        GHI     R9
        PD
        GETV    TXM
        PD
ta1:    LDA     R8
        BZ      ta9
        PD
        DEC     RC
        GLO     RC
        BNZ     ta1
ta9:    GOP     TOP_PTEXT
        FRET

; txt_n: exactly RC.0 characters from R8 (past a NUL: spaces) at x R9.0,
; y R9.1, in mode TXM: a field padded to its width.
        RFIT    38
txt_n:  PARS
        GLO     R9
        PD
        GHI     R9
        PD
        GETV    TXM
        PD
tn1:    LDA     R8
        BNZ     tn2
        DEC     R8                      ; (stay on the NUL)
        LDI     ' '
tn2:    PD
        DEC     RC
        GLO     RC
        BNZ     tn1
        GOP     TOP_PTEXT
        FRET

; txt_ctr: the string at R8 centred on line R9.1 (mode TXM).
        RFIT    24
txt_ctr:
        GLO     R8
        PLO     RC
        GHI     R8
        PHI     RC
        LDI     0
        PLO     R9
tc1:    LDA     RC
        BZ      tc2
        INC     R9
        GLO     R9
        XRI     16
        BNZ     tc1
tc2:    GLO     R9                      ; x = 32 - 2 n
        SHL
        SDI     32
        PLO     R9
        FJMP    txt_at16

; num_s: R8 (0-65535) as decimal text in NUMB, NUL-ended, at least D
;   digits (zeros in front; 1: none). R8 left on NUMB. Clobbers R9, RC,
;   T5-T7.
        RFIT    113
num_s:  PUTV    T7                      ; at least this many digits
        LDR     RC, P10
        LDR     R9, NUMB
        SETV    T6, 5                   ; digits left (this one too)
nms1:    SETV    T5, 0                   ; this digit
nms2:    SEX     RC                      ; R8 >= 10^k: take it off
        GLO     R8
        SM
        PHI     RD
        INC     RC
        GHI     R8
        SMB
        DEC     RC
        SEX     R2
        BNF     nms3
        PHI     R8
        GHI     RD
        PLO     R8
        INCV    T5
        BR      nms2
nms3:    GETV    T5                      ; a digit: unless a zero in front
        BNZ     nms4
        GLO     R9
        XRI     LO(NUMB)
        BNZ     nms4
        GETV    T6                      ; (in front: only within the minimum)
        STR     R2
        GETV    T7
        SM
        BNF     nms5
nms4:    GETV    T5
        ADI     '0'
        STR     R9
        INC     R9
nms5:    INC     RC
        INC     RC
        GETV    T6
        SMI     1
        STR     RA
        BNZ     nms1
        LDI     0
        STR     R9
        LDR     R8, NUMB
        FRET
P10:    DB      LO(10000), HI(10000), LO(1000), HI(1000), 100, 0, 10, 0, 1, 0

; txt_num: the number R8 (at least D digits) at x R9.0, y R9.1 (mode TXM).
        RFIT    32
txt_num:
        PHI     RD
        GLO     R9
        PUTV    T3
        GHI     R9
        PUTV    T4
        GHI     RD
        FCALL   num_s
        GETV    T3
        PLO     R9
        GETV    T4
        PHI     R9
        FJMP    txt_at16

; txt_clr: lines R9.1 for D lines cleared across the screen (a RECT).
        RFIT    33
txt_clr:
        PHI     RD
        PARS
        P       0
        GHI     R9
        PD
        P       64
        GHI     RD
        PD
        P       TM_CLEAR
        GOP     TOP_RECT
        FRET


; ---- a row of words, built in HLINE from column HX on -----------------------------
; hl_new: sixteen spaces, from the first.
        RFIT    25
hl_new: LDR     R9, HLINE
        LDI     16
        PLO     R8
hln1:   LDI     ' '
        STR     R9
        INC     R9
        DEC     R8
        GLO     R8
        BNZ     hln1
        STR     R9
        SETV    HX, 0
        FRET

; hl_ch: the letter D (past the sixteenth: dropped). Clobbers R9, T7.
        RFIT    33
hl_ch:  PUTV    T7
        GETV    HX
        SMI     16
        BDF     hlc9
        ADI     16+LO(HLINE)
        PLO     R9
        LDI     HI(HLINE)
        PHI     R9
        GETV    T7
        STR     R9
        INCV    HX
hlc9:   FRET

; hl_str: the NUL-ended string at R8.
        RFIT    9
hl_str: LDA     R8
        BZ      hls9
        FCALL   hl_ch
        BR      hl_str
hls9:   FRET

; hl_lp: the name at R8: its length, then its letters.
        RFIT    13
hl_lp:  LDA     R8
        PLO     RC
hll1:   GLO     RC
        BZ      hll9
        DEC     RC
        LDA     R8
        FCALL   hl_ch
        BR      hll1
hll9:   FRET

; hl_fld: a field of D letters at most, NUL-padded, at R8.
        RFIT    26
hl_fld: PLO     RC
hlf1:   GLO     RC
        BZ      hlf9
        DEC     RC
        LDA     R8
        BZ      hlf9
        FCALL   hl_ch
        BR      hlf1
hlf9:   FRET

; hl_num: the number R8. hl_byte: the byte D.
hl_byte:
        PLO     R8
        LDI     0
        PHI     R8
hl_num: LDI     1
        FCALL   num_s
        FJMP    hl_str

; hl_right: what was built from column D on, moved to the row's right end.
        RFIT    256
hl_right:
        STR     R2                      ; RC.0 = its letters
        GETV    HX
        SM
        PLO     RC
        GETV    HX                      ; (none, or the row is full)
        XRI     16
        BZ      hlr9
        GETV    HX
        ADI     LO(HLINE)-1
        PLO     R8
        LDI     HI(HLINE)
        PHI     R8
        LDR     R9, HLINE+15
hlr1:   GLO     RC
        BZ      hlr9
        DEC     RC
        LDN     R8
        STR     R9
        LDI     ' '
        STR     R8
        DEC     R8
        DEC     R9
        BR      hlr1
hlr9:   FRET

; hl_words: the row out as row D of the words under the picture.
hl_words:
        STR     R2                      ; line WORDY + 6 D
        SHL
        ADD
        SHL
        ADI     WORDY
        PHI     R9
        LDI     0
        PLO     R9
hl_at:  SETV    TXM, TM_SET+TM_SHORT    ; (small, at line R9.1)
        LDR     R8, HLINE
        FJMP    txt_at16

; hl_row: the row out as row D of a screen of words.
hl_row: STR     R2                      ; line 12 D
        SHL
        ADD
        SHL
        SHL
hl_line:                                ; (at line D)
        PHI     R9
        LDI     0
        PLO     R9
        SETV    TXM, TM_SET
        LDR     R8, HLINE
        FJMP    txt_at16

; hl_row11: the row out as row D of the people's page, 11 lines apart.
hl_row11:
        STR     R2
        SHL
        SHL
        ADD
        SHL
        ADD
        FJMP    hl_line

; hl_inv11: that row inverted.
hl_inv11:
        STR     R2
        SHL
        SHL
        ADD
        SHL
        ADD
        PHI     R9
        PARS
        P       0
        GHI     R9
        PD
        P       64
        P       11
        P       TM_XOR
        GOP     TOP_RECT
        FRET

; hl_small: the row out in small letters at line D.
hl_small:
        PHI     R9
        LDI     0
        PLO     R9
        FJMP    hl_at

; ---- the server's words: TXT, two rows of sixteen ---------------------------------
; tx_ptr: R8 = row D's (0 the commentary, 1 who is watching).
tx_ptr: SHL
        SHL
        SHL
        SHL
        ADI     LO(TXT)
        PLO     R8
        LDI     HI(TXT)
        ADCI    0
        PHI     R8
        FRET

; tx_row: HLINE = row D's words.
tx_row: PUTV    T7
        FCALL   hl_new
        GETV    T7
        FCALL   tx_ptr
        LDI     TXTW
        FJMP    hl_fld

; hl_inv: row D of a screen of words inverted.
hl_inv: STR     R2
        SHL
        ADD
        SHL
        SHL
        PHI     R9
        PARS
        P       0
        GHI     R9
        PD
        P       64
        P       12
        P       TM_XOR
        GOP     TOP_RECT
        FRET

; seat_rec: RB = seat D's record in ST; R8 the same.
seat_rec:
        SHL
        SHL
        SHL
        SHL
        ADI     LO(ST+O_SEATS)
        PLO     RB
        PLO     R8
        LDI     HI(ST+O_SEATS)
        ADCI    0
        PHI     RB
        PHI     R8
        FRET

; act1: action D with the one argument R9.0.
act1:   PLO     R8
        GLO     R9
        PUTV    AARGS
        SETV    ANARG, 1
        GLO     R8
        FJMP    act_q
