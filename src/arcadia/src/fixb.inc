; fixb.inc -- fixed B, $2000-$28FF (2650 page 1, with the mailbox and RAM-H):
; the same in every page's assembly and always mapped.
;
; What needs the mailbox close at hand: its transactions, cart RAM's
; writes, the tick; and the tables fixed A reads through pointer words
; (sound, keys, the build's server). Page-1 code reaches console RAM
; and RAM-L through the pointer words at the end.

; ---- start-up ---------------------------------------------------------------------
; STBAD: no FujiNet cart, or one too old for APPBANK images: say so, stop.
STBAD:  LODI,R0 CBLACK           ; (white on black)
        STRA,R0 *PBGCOL
        DAT     5,0
        TXTAT   SNEEDFW
        DAT     7,0
        TXTAT   SNEEDF2
STHALT: BCTR,UN STHALT
SNEEDFW: DB     "NEEDS A FUJINET",$FF
SNEEDF2: DB     "CART, PROTO 2",$FF

; CARTCLR: all 1K of cart RAM zeroed (a stream: the pointer wraps at 1K).
; Leaf. Clobbers R0-R3.
CARTCLR: LODI,R1 FRRAMP0
        LODI,R3 0
        BSTR,UN RAMSET
        LODI,R1 4
CC1:    LODI,R3 0
CC2:    LODA,R0 FNRDAT          ; a zero, stored, the pointer on
        BDRR,R3 CC2
        BDRR,R1 CC1
        BCTR,UN RAMPEND

; ---- cart RAM ---------------------------------------------------------------------
; RAMPUT: cart RAM = R0 at pointer register R1 (FRRAMP0-3) + R3 (see CPUT).
; Leaf. Clobbers R0, R2; closes a stream.
RAMPZV: LODI,R0 0               ; (CPUT0, CPUT: the variables: $0700 + R3)
RAMPUV: LODI,R1 FRRAMP1
RAMPUT: STRZ    R2
        LODA,R0 FNRSEL,R1       ; the pointer
        LODA,R0 FNRDAT,R3
        LODA,R0 FNRSEL+FRRAMPK  ; one byte
        LODA,R0 FNRDAT,R2
        LODA,R0 FNRSEL+FRRAMP0  ; closed: a stray REGDATA can't store
        RETC,UN
; RAMSET: the pointer at R1 + R3, a burst open (CPTR). RAMPUT1: R0 there,
; the pointer on. RAMPEND: the burst closed. Leaves. Clobber R0 (RAMPUT1 R2).
RAMSET: LODA,R0 FNRSEL,R1
        LODA,R0 FNRDAT,R3
        LODA,R0 FNRSEL+FRRAMPK
        RETC,UN
RAMPUT1: STRZ   R2
        LODA,R0 FNRDAT,R2
        RETC,UN
RAMPEND: LODA,R0 FNRSEL+FRRAMP0
        RETC,UN

; ---- the mailbox ------------------------------------------------------------------------
; MSTARTN: an N: transaction: TX rewound, command R3, R2 parameters.
; Leaf. Clobbers R0.
MSTARTN: LODA,R0 FNRSEL+FRDATRS
        LODA,R0 FNRDAT
        LODA,R0 FNRSEL+FRDEVIC
        LODA,R0 FNRDAT+NETDEV
MST1:   LODA,R0 FNRSEL+FRCMD
        LODA,R0 FNRDAT,R3
        LODA,R0 FNRSEL+FRNPARM
        LODA,R0 FNRDAT,R2
        RETC,UN
; MSTARTF: the same on the Fuji device.
MSTARTF: LODA,R0 FNRSEL+FRDATRS
        LODA,R0 FNRDAT
        LODA,R0 FNRSEL+FRDEVIC
        LODA,R0 FNRDAT+FNDFUJI
        BCTR,UN MST1
; MPARB: a 1-byte parameter, value R1. MPARW: a 2-byte one, R1 low, R2
; high. Leaves. Clobber R0.
MPARB:  LODA,R0 FNDATA+1
        LODA,R0 FNDATA,R1
        RETC,UN
MPARW:  LODA,R0 FNDATA+2
        LODA,R0 FNDATA,R1
        LODA,R0 FNDATA,R2
        RETC,UN
; MPOST: SEQ = ACKSEQ + 1 (255 wraps to 1): the transaction goes. The
; SEQ, which ACKSEQ echoes when it is done, is kept. Leaf. Clobbers R0, R2.
MPOST:  LODA,R0 FNACKSQ
        ADDI,R0 1
        BCFR,EQ MPO1
        LODI,R0 1
MPO1:   STRZ    R2
        LODA,R0 FNRSEL+FRSEQ
        LODA,R0 FNRDAT,R2
        LODZ    R2
        STRA,R0 *PNSEQ
        RETC,UN
; MDONE: CC EQ when the posted transaction has answered. Leaf. Clobbers R0.
MDONE:  LODA,R0 FNACKSQ
        COMA,R0 *PNSEQ
        RETC,UN
; MACK: CC EQ when it worked and was ACKed. Leaf. Clobbers R0.
MACK:   LODA,R0 FNERR
        RETC,GT                 ; (not EQ)
        RETC,LT
        LODA,R0 FNREPLY
        COMI,R0 FCACK
        RETC,UN
; MIDLE: the link's transaction, if one is out, answered first (a new one
; is never posted over it): up to 4 s of frames. Calls two down. Clobbers
; R0-R3.
MIDLE:  LODA,R0 *PNKIND
        RETC,EQ
        LODI,R0 240
        STRA,R0 *PMGOL
MID1:   BSTR,UN MDONE
        BCTR,EQ MID2
        BSTA,UN VBSYNC
        BSTA,UN TICKRD          ; (DT: the sound's jiffies)
        LODA,R0 *PMGOL
        SUBI,R0 1
        STRA,R0 *PMGOL
        BCFR,EQ MID1
MID2:   EORZ    R0
        STRA,R0 *PNKIND
        RETC,UN
; MGO: post, then wait for the answer a frame at a time (the sound
; running), about 21 s at most (an OPEN may dial for seconds; the same SEQ
; is polled all along). CC EQ when it was ACKed. Calls two down.
; Clobbers R0-R3.
MGO:    BSTA,UN MPOST
        LODI,R0 5
        STRA,R0 *PMGOH
MGO1:   EORZ    R0
        STRA,R0 *PMGOL
MGO2:   BSTA,UN MDONE
        BCTR,EQ MGO4
        BSTA,UN VBSYNC
        BSTA,UN TICKRD          ; (DT: the sound's jiffies)
        LODA,R0 *PMGOL
        SUBI,R0 1
        STRA,R0 *PMGOL
        BCFR,EQ MGO2
        LODA,R0 *PMGOH
        SUBI,R0 1
        STRA,R0 *PMGOH
        BCFR,EQ MGO1
        LODI,R0 1               ; never came: (not EQ)
        RETC,UN
MGO4:   BCTA,UN MACK            ; tail call

; ---- the clock ----------------------------------------------------------------
; TICKRD: DT = the cart's ticks since the last loop (1-8), added to our
; frame clock. The tick and the vblank are not locked together, so a frame
; can see 0 or 2: 0 counts as 1. Leaf. Clobbers R0-R2.
TICKRD: LODA,R0 FNTICKH         ; HI, LO, HI: the bytes change together
        STRZ    R1
        LODA,R2 FNTICKL
        LODA,R0 FNTICKH
        COMZ    R1
        BCFR,EQ TICKRD
        LODZ    R2
        SUBA,R0 *PTICKL
        STRA,R1 *PTICKH
        STRA,R2 *PTICKL
        BCFR,EQ TKR1
        LODI,R0 1
TKR1:   COMI,R0 8
        BCTR,LT TKR2
        LODI,R0 8
TKR2:   STRA,R0 *PDT
        ADDA,R0 *PFRML          ; (C: the carry)
        STRA,R0 *PFRML
        PPSL    PSLWC
        LODA,R0 *PFRMH
        ADDI,R0 0
        STRA,R0 *PFRMH
        CPSL    PSLWC
        RETC,UN

; ---- the display ---------------------------------------------------------------
; PADTO: spaces until R2 is the cell before column R1. Calls one down.
; Clobbers R0.
PADTO:  SUBI,R1 1
PAD1:   LODZ    R2
        COMZ    R1
        RETC,EQ
        RETC,GT
        EORZ    R0
        BSTA,UN DPUTC
        BCTR,UN PAD1

; ---- the actions ----------------------------------------------------------------------
; ACTQ: an action to send: R1 its kind (ACT_*), R2 its args' count (0-6),
; the args already in AARGS (CPTR AARGS, RAMPUT1 each, RAMPEND). The next
; seq (never 0). Up to four wait (AQB: length, seq, act, args each); one
; more takes the last one's place. Calls one down. Clobbers R0-R3, T0-T2.
ACTQ:   STRA,R1 *PWT0
        STRA,R2 *PWT1
        LODA,R0 *PASEQ
        ADDI,R0 1
        BCFR,EQ ACQ1
        LODI,R0 1
ACQ1:   CPUT    ASEQ
        LODA,R0 *PAQN           ; its place: after the last, or the last's
        COMI,R0 4
        BCTR,LT ACQ2
        LODI,R0 3
ACQ2:   STRA,R0 *PMGOH
        ADDI,R0 1
        CPUT    AQN
        LODA,R0 *PAQHD
        ADDA,R0 *PMGOH
        ANDI,R0 3
        STRZ    R3
        LODA,R0 AQOFF,R3
        ADDI,R0 (AQB-$2900)&$FF
        STRZ    R3
        LODI,R1 FRRAMP2+((AQB-$2900)>>8)
        BSTA,UN RAMSET
        LODA,R0 *PWT1
        BSTA,UN RAMPUT1
        LODA,R0 *PASEQ
        BSTA,UN RAMPUT1
        LODA,R0 *PWT0
        BSTA,UN RAMPUT1
        LODI,R3 0
ACQ3:   LODA,R0 *PAARGS,R3
        BSTA,UN RAMPUT1
        ADDI,R3 1
        COMI,R3 6
        BCFR,EQ ACQ3
        LODA,R0 *PTXF
        IORI,R0 TX_ACT
        STRA,R0 *PTXF
        BCTA,UN RAMPEND         ; tail call
AQOFF:  DB      0,9,18,27

; ---- the text screens' user glyphs (fixed A's TEXTSCR: UDC 0-7) ---------------------
TXTGLY: DB      $00,$32,$32,$04,$08,$10,$26,$26 ; %
        DB      $00,$04,$0C,$1C,$3C,$1C,$0C,$04 ; < (the cursor's mirror)
        DB      $00,$08,$1C,$3E,$00,$3E,$1C,$08 ; up and down (GUD)
        DB      $00,$1C,$22,$02,$04,$08,$00,$08 ; ?
        DB      $00,$20,$30,$38,$3C,$38,$30,$20 ; > the cursor
        DB      $00,$00,$00,$00,$3E,$00,$00,$00 ; -
        DB      $00,$00,$18,$18,$00,$18,$18,$00 ; :
        DB      $00,$02,$04,$08,$10,$20,$40,$00 ; /

; ---- the server's words ---------------------------------------------------------------
; PTXT: a W frame's byte (DOUT) at payload place R2: the row, then letters
; into TNEW. Leaf (fixed B's). Clobbers R0-R3.
PTXT:   COMI,R2 0
        BCFR,EQ PTX1
        LODA,R0 *PDOUT
        CPUT    TROW
        RETC,UN
PTX1:   COMI,R2 TEXT_W
        RETC,GT
        LODZ    R2
        ADDI,R0 ((TNEW-$0600)&$FF)-1
        STRZ    R3
        LODI,R1 FRRAMP0+((TNEW-$0600)>>8)
        LODA,R0 *PDOUT
        BCTA,UN RAMPUT          ; tail call

; TXTDONE: the W frame is good: the row whole, new, and said so (SAID).
; Calls one down. Clobbers R0-R3, T0.
TXTDONE: LODA,R0 *PFIDX         ; (the type, the row, the letters)
        COMI,R0 2
        RETC,LT
        SUBI,R0 2
        COMI,R0 TEXT_W
        BCFR,GT TXD1
        LODI,R0 TEXT_W
TXD1:   STRA,R0 *PWT0
        LODA,R0 *PTROW
        COMI,R0 2
        RETC,EQ
        RETC,GT
        LODI,R3 (TALK-$0600)&$FF
        COMI,R0 0
        BCTR,EQ TXD2
        LODI,R3 (WATCHW-$0600)&$FF
TXD2:   LODI,R1 FRRAMP0+((TALK-$0600)>>8)
        BSTA,UN RAMSET
        LODI,R3 0
TXD3:   COMA,R3 *PWT0
        BCTR,EQ TXD4
        LODA,R0 *PTNEW,R3
        BSTA,UN RAMPUT1
        ADDI,R3 1
        BCTR,UN TXD3
TXD4:   EORZ    R0              ; NULs to the row's end (p_wrd.inc tests
        BSTA,UN RAMPUT1         ;  its 16th letter)
        ADDI,R3 1
        COMI,R3 TEXT_W+1
        BCTR,LT TXD4
        BSTA,UN RAMPEND
        LODA,R0 *PTROW
        ADDI,R0 1
        IORA,R0 *PSAID
        CPUT    SAID
        RETC,UN

; TXTCLR: the words forgotten (a HELLO). Calls one down. Clobbers R0-R3.
TXTCLR: CPTR    TALK
        LODI,R3 2*TEXT_W+3
TXC1:   EORZ    R0
        BSTA,UN RAMPUT1
        BDRR,R3 TXC1
        BCTA,UN RAMPEND         ; tail call

; SAYPUT: R1 cells of the words from TALK + R3 at the next cells, in
; DCOLOR; blanks past their end. Calls two down. Clobbers R0, R1, R3.
SAYPUT: LODA,R0 *PTALK,R3
        BCTR,EQ SAY3
        BSTR,UN SAYG
        BSTA,UN DPUTC
        ADDI,R3 1
        BDRR,R1 SAYPUT
        RETC,UN
SAY3:   EORZ    R0
        BSTA,UN DPUTC
        BDRR,R1 SAY3
        RETC,UN
; SAYG: ASCII R0 to its glyph. The hole's screen (FLAGS b7) has its own
; dash, and the colon where the green's fall goes. Leaf. Clobbers R0.
SAYG:   COMI,R0 $3A             ; :
        BCFR,EQ SYG1
        LODA,R0 *PFLAGS
        BCTR,LT SYG0
        LODI,R0 GCOLON
        RETC,UN
SYG0:   LODI,R0 GFALL
        RETC,UN
SYG1:   COMI,R0 $2D             ; -
        BCFR,EQ SYG3
        LODA,R0 *PFLAGS
        BCTR,LT SYG2
        LODI,R0 GDASH
        RETC,UN
SYG2:   LODI,R0 GWPCT+1
        RETC,UN
SYG3:   COMI,R0 $2C             ; ,
        BCFR,EQ SYG4
        LODI,R0 GDOT+1
        RETC,UN
SYG4:   COMI,R0 $2E             ; .
        BCFR,EQ SYG5
        LODI,R0 GDOT
        RETC,UN
SYG5:   COMI,R0 $2B             ; +
        BCFA,EQ A2G
        LODI,R0 GDOT+2
        RETC,UN

; YOUPUT: "YOU: PLAYING" or "YOU: WATCHING" at the next cells. Calls two
; down. Clobbers R0, R1, R3.
YOUPUT: LODA,R0 *PMYSEAT
        COMI,R0 SEATS
        BCTR,LT YOU1
        LODI,R0 SYOUW>>8
        LODI,R1 SYOUW&$FF
        BCTA,UN DTXT            ; tail call
YOU1:   LODI,R0 SYOUP>>8
        LODI,R1 SYOUP&$FF
        BCTA,UN DTXT
SYOUW:  DB      "YOU: WATCHING",$FF
SYOUP:  DB      "YOU: PLAYING",$FF

; CHANGE: sit down, or stand up and watch. The next STATE says if there
; was a seat. Calls two down. Clobbers R0-R3, T0-T2.
CHANGE: LODA,R0 *PMYSEAT
        COMI,R0 SEATS
        BCTR,LT CHG1
        LODI,R0 1
        CPUT    JOINAS
        LODI,R1 ACT_SIT
        BCTR,UN CHG2
CHG1:   LODI,R0 2
        CPUT    JOINAS
        LODI,R1 ACT_LEAVE
CHG2:   LODI,R2 0
        BSTA,UN ACTQ
        SND     UI_TICK
        RETC,UN

; ---- tables fixed A reads ---------------------------------------------------------
        INCLUDE "sndtab.inc"    ; SNDTH, SNDTL, SNDPRT (tools/arc/mksnd.py)

; the lowest set bit wins, so two keys at once never read as a third
KT0:    DB      K_NONE,K_CLR,7,K_CLR,4,K_CLR,7,K_CLR
        DB      1,K_CLR,7,K_CLR,4,K_CLR,7,K_CLR
KT1:    DB      K_NONE,0,8,0,5,0,8,0
KT2:    DB      K_NONE,K_ENT,9,K_ENT,6,K_ENT,9,K_ENT
        DB      3,K_ENT,9,K_ENT,6,K_ENT,9,K_ENT
KTP:    DB      K_NONE,K_START,K_OPT,K_START,K_SEL,K_START,K_OPT,K_START

        ASCII
        INCLUDE "config.inc"    ; DEFSPEC, DEFURL: the build's server (build.sh)
        GLYPHS

; ---- pointer words: page-1 code's way into page 0 ----------------------------------------
PNSEQ:  DWBE    NSEQ
PNKIND: DWBE    NKIND
PMGOH:  DWBE    T2
PMGOL:  DWBE    T3
PTICKH: DWBE    TICKH
PTICKL: DWBE    TICKL
PFRMH:  DWBE    FRMH
PFRML:  DWBE    FRML
PDT:    DWBE    DT
PBGCOL: DWBE    BGCOL
PWT0:   DWBE    T0
PWT1:   DWBE    T1
PASEQ:  DWBE    ASEQ
PAQN:   DWBE    AQN
PAQHD:  DWBE    AQHD
PAARGS: DWBE    AARGS
PTXF:   DWBE    TXF
PDOUT:  DWBE    DOUT
PFIDX:  DWBE    FIDX
PTROW:  DWBE    TROW
PTNEW:  DWBE    TNEW
PSAID:  DWBE    SAID
PTALK:  DWBE    TALK
PFLAGS: DWBE    FLAGS
PMYSEAT: DWBE   MYSEAT
