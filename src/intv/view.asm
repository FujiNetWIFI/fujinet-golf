;; ===========================================================================
;; view.asm -- the picture: a SCENE's bytes decoded as they come, its
;; patterns loaded into GRAM, its cells shown as display words.
;;
;; The picture is twenty cards by ten in foreground/background mode
;; (docs/PROTOCOL.md's card family): after the scene's header, a count and
;; that many patterns (eight rows each), then the cells as runs of "n,
;; pattern, front << 4 | back" (pattern 0: all back). A pattern is a card
;; of GRAM's pool (G_POOL on, in the order sent); a cell's word is its
;; card, its front class's colour and its back class's (cell_fg, cell_bg:
;; gen/intv/tab.bas, from the package the server's reference is drawn with).
;;
;; The words are kept (PICW) and shown only when the pool is loaded, so the
;; picture is never seen with another's cards; the same copy puts it back
;; after a screen of words. GRAM can be written only while the screen is
;; blanked, some twenty cards a frame: loads wait in a queue (GRQ) and the
;; frame handler gives the next to IntyBASIC's own loader (its DEFINE and
;; DEFINE ALTERNATE: four words a card, two rows a word).
;; ===========================================================================

;; VIEW_RESET: a new scene: its decoder from the start.
VIEW_RESET: PROC
        CLRR    R0
        MVO     R0, const_VW_ST
        MVO     R0, const_VW_GOT
        MVO     R0, const_VW_CELL
        MVO     R0, const_VW_CNT
        JR      R5
        ENDP

;; VIEW_FEED(n): n bytes of the scene, at NBUF + 5. VW_ST says where the
;; decoder is: 0 the header (to VHDR), 1 the count, 2 the patterns (to
;; PATS), 3 the cells (to PICW), 4 whole (what follows is dropped).
VIEW_FEED: PROC
        PSHR    R5
        MOVR    R0, R3                  ; bytes left
        MVII    #const_NBUF + 5, R4
@@top:  TSTR    R3
        BEQ     @@out
        DECR    R3
        MVI@    R4, R0
        ANDI    #255, R0
        MVI     const_VW_ST, R1
        TSTR    R1
        BEQ     @@hdr
        DECR    R1
        BEQ     @@cnt
        DECR    R1
        BEQ     @@pat
        DECR    R1
        BEQ     @@cel
        B       @@top
@@out:  PULR    PC

@@hdr:  MVI     const_VW_GOT, R1
        MOVR    R1, R5
        ADDI    #const_VHDR, R5
        MVO@    R0, R5
        INCR    R1
        MVO     R1, const_VW_GOT
        CMPI    #const_SCENE_HDR, R1
        BNEQ    @@top
        MVII    #1, R1
        MVO     R1, const_VW_ST
        B       @@top

@@cnt:  CMPI    #const_VIEW_CARDS + 1, R0
        BNC     @@cok
        MVII    #const_VIEW_CARDS, R0   ; (more than the pool holds: never sent)
@@cok:  MVO     R0, const_VW_CNT
        CLRR    R1
        MVO     R1, const_VW_GOT
        MVII    #2, R1
        TSTR    R0
        BNEQ    @@cst
        MVII    #3, R1                  ; no patterns: the cells next
@@cst:  MVO     R1, const_VW_ST
        B       @@top

@@pat:  MVI     const_VW_GOT, R1        ; a row: two to a word, the first in the low byte
        MOVR    R1, R2
        SLR     R2, 1
        ADDI    #const_PATS, R2
        MOVR    R2, R5
        MOVR    R1, R2
        ANDI    #1, R2
        BNEQ    @@phi
        MVO@    R0, R5
        B       @@pnx
@@phi:  SWAP    R0
        MVI@    R5, R2
        ANDI    #255, R2
        ADDR    R2, R0
        DECR    R5
        MVO@    R0, R5
@@pnx:  INCR    R1
        MVO     R1, const_VW_GOT
        MVI     const_VW_CNT, R2
        SLL     R2, 2
        SLL     R2, 1
        CMPR    R2, R1
        BNEQ    @@top
        CLRR    R1
        MVO     R1, const_VW_GOT
        MVII    #3, R1
        MVO     R1, const_VW_ST
        B       @@top

@@cel:  MVI     const_VW_GOT, R1        ; a run's three bytes
        TSTR    R1
        BNEQ    @@ce1
        MVO     R0, const_VW_RUN        ; how many cells
        INCR    R1
        MVO     R1, const_VW_GOT
        B       @@top
@@ce1:  DECR    R1
        BNEQ    @@ce2
        MVO     R0, const_VW_CARD       ; their pattern
        MVII    #2, R1
        MVO     R1, const_VW_GOT
        B       @@top
@@ce2:  CLRR    R1                      ; their classes: the word
        MVO     R1, const_VW_GOT
        MOVR    R0, R1
        ANDI    #15, R1
        ADDI    #label_CELL_BG, R1
        MOVR    R1, R5
        MVI@    R5, R2
        SLR     R0, 2
        SLR     R0, 2
        ADDI    #label_CELL_FG, R0
        MOVR    R0, R5
        MVI@    R5, R1
        ADDR    R1, R2
        MVI     const_VW_CARD, R0
        TSTR    R0
        BEQ     @@cwd
        CMP     const_VW_CNT, R0        ; (a pattern not sent: never; all back then)
        BGT     @@cwd
        ADDI    #const_G_POOL - 1, R0
        SLL     R0, 2
        SLL     R0, 1
        ADDI    #$0800, R0
        ADDR    R0, R2
@@cwd:  MVI     const_VW_CELL, R1       ; R2 the word, for the run's cells
        MVI     const_VW_RUN, R0
        MOVR    R1, R5
        ADDI    #const_PICW, R5
@@crn:  TSTR    R0
        BEQ     @@cdn
        CMPI    #200, R1
        BC      @@cdn
        MVO@    R2, R5
        INCR    R1
        DECR    R0
        B       @@crn
@@cdn:  MVO     R1, const_VW_CELL
        CMPI    #200, R1
        BNEQ    @@top
        MVII    #4, R1
        MVO     R1, const_VW_ST
        B       @@top
        ENDP

;; PIC_FLAT: the picture on the screen with its cards taken off: each cell
;; all its back colour. (A new scene's patterns are about to take the
;; pool's cards.)
PIC_FLAT: PROC
        MVII    #$0200 + 20, R4
        MVII    #200, R1
@@lop:  MVI@    R4, R0
        ANDI    #$F607, R0
        DECR    R4
        MVO@    R0, R4
        DECR    R1
        BNEQ    @@lop
        JR      R5
        ENDP

;; PIC_SHOW(keep): the kept words onto the screen's ten rows. keep not 0:
;; all but the first column, which the gauge has.
PIC_SHOW: PROC
        PSHR    R5
        MVII    #const_PICW, R4
        MVII    #$0200 + 20, R5
        MVII    #10, R2
@@row:  MVII    #20, R1
        TSTR    R0
        BEQ     @@col
        INCR    R4
        INCR    R5
        DECR    R1
@@col:  MVI@    R4, R3
        MVO@    R3, R5
        DECR    R1
        BNEQ    @@col
        DECR    R2
        BNEQ    @@row
        PULR    PC
        ENDP

;; PIC_BLACK: the picture's ten rows black (no picture yet).
PIC_BLACK: PROC
        MVII    #$0200 + 20, R4
        MVII    #200, R1
        CLRR    R0
@@lop:  MVO@    R0, R4
        DECR    R1
        BNEQ    @@lop
        JR      R5
        ENDP

;; GRAM_PUT(first, cards, where): USR: queue a load of GRAM: cards cards
;; from card first, their rows at where (four words a card, two rows a
;; word, the upper in the low byte). 0 if the queue is full.
GRAM_PUT: PROC
        PSHR    R5
        MVI     const_GRQ_T, R3
        MOVR    R3, R4
        INCR    R4
        ANDI    #7, R4
        CMP     const_GRQ_H, R4
        BEQ     @@ful
        PSHR    R4
        MOVR    R3, R4                  ; the entry: GRQ + 3 * tail
        ADDR    R3, R4
        ADDR    R3, R4
        ADDI    #const_GRQ, R4
        MVO@    R0, R4
        MVO@    R1, R4
        MVO@    R2, R4
        PULR    R4
        MVO     R4, const_GRQ_T         ; (last: the frame handler may take it from here on)
        MVII    #1, R0
        PULR    PC
@@ful:  CLRR    R0
        PULR    PC
        ENDP

;; GRAM_POST (the frame handler's): the next load in the queue to
;; IntyBASIC's loader, for the next blank, and one more to its second
;; slot if the two are twenty cards or fewer.
GRAM_POST: PROC
        PSHR    R5
        MVI     const_GRQ_H, R3
        CMP     const_GRQ_T, R3
        BEQ     @@out
        MOVR    R3, R4
        ADDR    R3, R4
        ADDR    R3, R4
        ADDI    #const_GRQ, R4
        MVI@    R4, R0
        MVO     R0, _gram_target
        MVI@    R4, R2
        MVO     R2, _gram_total
        MVI@    R4, R0
        MVO     R0, _gram_bitmap
        INCR    R3
        ANDI    #7, R3
        MVO     R3, const_GRQ_H
        CMP     const_GRQ_T, R3
        BEQ     @@out
        MOVR    R3, R4
        ADDR    R3, R4
        ADDR    R3, R4
        ADDI    #const_GRQ, R4
        MVI@    R4, R0
        MVI@    R4, R1
        ADDR    R1, R2
        CMPI    #21, R2
        BC      @@out
        MVO     R0, _gram2_target
        MVO     R1, _gram2_total
        MVI@    R4, R0
        MVO     R0, _gram2_bitmap
        INCR    R3
        ANDI    #7, R3
        MVO     R3, const_GRQ_H
@@out:  PULR    PC
        ENDP

;; GRAM_BUSY: USR: not 0 while a load waits or is not in GRAM yet.
GRAM_BUSY: PROC
        MVI     const_GRQ_H, R0
        SUB     const_GRQ_T, R0
        BNEQ    @@yes
        MVI     _gram_bitmap, R0
        TSTR    R0
        BNEQ    @@yes
        MVI     _gram2_bitmap, R0
        TSTR    R0
        BNEQ    @@yes
        JR      R5
@@yes:  MVII    #1, R0
        JR      R5
        ENDP

;; GAUGE_CARD(cell, top): the rows of the gauge's card for the picture's
;; row of cards `cell`, with the gauge filled from the picture's row `top`
;; down to the line (top = GAUGE_LINE: nothing in it), into GAUGEC (four
;; words a card). A filled row is solid, and what the empty gauge draws
;; there (gauge_empty) shows in it as a gap.
GAUGE_CARD: PROC
        PSHR    R5
        MOVR    R0, R2                  ; its first row,
        SLL     R2, 2
        SLL     R2, 1
        MOVR    R0, R3                  ; and where its words go
        SLL     R3, 2
        ADDI    #const_GAUGEC, R3
        MOVR    R3, R5
        MOVR    R2, R4
        ADDI    #label_GAUGE_EMPTY, R4
@@row:  MVI@    R4, R0                  ; the row with nothing in the gauge
        CMPR    R1, R2                  ; above the fill: as it is
        BNC     @@put
        CMPI    #const_GAUGE_LINE, R2   ; the line, and under it: as it is
        BC      @@put
        CMPI    #$81, R0
        BEQ     @@sol
        MVII    #$81, R0
        B       @@put
@@sol:  MVII    #$FF, R0
@@put:  INCR    R2
        MOVR    R2, R3
        ANDI    #1, R3
        BEQ     @@odd
        PSHR    R0                      ; an even row: the word's low byte
        B       @@row
@@odd:  PULR    R3
        SWAP    R0
        ADDR    R3, R0
        MVO@    R0, R5
        MOVR    R2, R3
        ANDI    #7, R3
        BNEQ    @@row
        PULR    PC
        ENDP
