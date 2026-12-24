;; ===========================================================================
;; io.asm -- the controllers, the ECS's keyboard and the mailbox, every
;; frame: input.bas's and nstrans.bas's per-frame work, which costs
;; IntyBASIC a tenth of a frame. FujiBarrage's (src/intv/io.asm), with the
;; keyboard.
;; ===========================================================================

;; READ_INPUT (the frame handler's): input.bas says how the controllers'
;; byte is read. in_dir, in_btn, in_key: what the controllers hold; with
;; the keyboard's (kb_dir, kb_btn) they make inp_dir and inp_btn (inp_btn a
;; button a bit: 1 top, 2 lower left, 4 lower right). l_btn, l_key, l_dir:
;; pressed since input_take (l_btn and l_dir the new bits); #fire_at: the
;; jiffy FIRE went down.
READ_INPUT: PROC
        PSHR    R5
        MVI     const_TEST_HOOK, R0
        ANDI    #255, R0
        CMPI    #$A5, R0
        BNEQ    @@cont
        MVI     const_TEST_HOOK + 1, R0
        B       @@got
@@cont: MVI     $1FE, R0                ; CONT: both controllers
        XOR     $1FF, R0
@@got:  ANDI    #255, R0
        CMP     var_IN_LAST, R0
        BEQ     @@held
        MVO     R0, var_IN_LAST         ; a frame to settle: they hold what they did
        B       @@kbd
@@held: MOVR    R0, R1
        ANDI    #$E0, R1                ; the row lines
        BEQ     @@disc
        CMPI    #$20, R1
        BEQ     @@key
        CMPI    #$40, R1
        BEQ     @@key
        CMPI    #$80, R1
        BEQ     @@key
        SLR     R1, 2                   ; a button (which: its row lines), the disc beside it
        SLR     R1, 2
        SLR     R1, 1
        ADDI    #@@btab, R1
        MOVR    R1, R4
        MVI@    R4, R2
        B       @@dir
@@disc: CLRR    R2
@@dir:  MVO     R2, var_IN_BTN
        ANDI    #31, R0
        ADDI    #label_DISC_TAB, R0
        MOVR    R0, R4
        MVI@    R4, R0
        MVO     R0, var_IN_DIR
        CLRR    R3
        MVO     R3, var_IN_KEY
        B       @@kbd
@@key:  CLRR    R2
        MVO     R2, var_IN_DIR
        MVO     R2, var_IN_BTN
        MOVR    R1, R3                  ; (row / 32) * 16 + column
        SLR     R3, 1
        ANDI    #15, R0
        ADDR    R0, R3
        ADDI    #label_KEY_TAB, R3
        MOVR    R3, R4
        MVI@    R4, R3
        MVO     R3, var_IN_KEY
@@kbd:  MVI     var_KB_ON, R0
        TSTR    R0
        BEQ     @@mix
        CALL    KB_SCAN
@@mix:  MVI     var_IN_DIR, R0          ; held: the controllers' or the keyboard's
        MVI     var_KB_DIR, R1
        COMR    R1                      ; (a OR b: a AND NOT b, plus b)
        ANDR    R1, R0
        COMR    R1
        ADDR    R1, R0
        MVI     var_INP_DIR, R1         ; the ways newly pushed: into l_dir
        MVO     R0, var_INP_DIR
        COMR    R1
        ANDR    R0, R1
        BEQ     @@ndr
        MVI     var_L_DIR, R2
        COMR    R1
        ANDR    R1, R2
        COMR    R1
        ADDR    R1, R2
        MVO     R2, var_L_DIR
@@ndr:
        MVI     var_IN_BTN, R2
        MVI     var_KB_BTN, R1
        COMR    R1
        ANDR    R1, R2
        COMR    R1
        ADDR    R1, R2
        MVO     R2, var_INP_BTN
        MVI     var_IN_KEY, R3
        MVI     var_IN_B0, R0           ; R2: the buttons; R3: a key
        MVO     R2, var_IN_B0
        COMR    R0                      ; the new ones: R2 and not R0
        ANDR    R2, R0
        BEQ     @@nbt
        MVI     var_L_BTN, R1           ; l_btn OR R0
        COMR    R0
        ANDR    R0, R1
        COMR    R0
        ADDR    R0, R1
        MVO     R1, var_L_BTN
        ANDI    #const_BTN_FIRE, R0
        BEQ     @@nbt
        MVI     var_&JIFFY, R1
        MVO     R1, var_&FIRE_AT
@@nbt:  MVI     var_IN_K0, R0
        MVO     R3, var_IN_K0
        TSTR    R3
        BEQ     @@nky
        CMPR    R0, R3
        BEQ     @@nky
        MVO     R3, var_L_KEY
@@nky:  PULR    PC
        ; row lines / 32 to the buttons: $60 lower left, $A0 top, $C0 lower right
@@btab: DECLE   0, 0, 0, 2, 0, 1, 4, 7
        ENDP

;; KB_SCAN: the ECS's keyboard. Its matrix hangs on the ECS PSG's two
;; ports: one of six lines at a time is driven low on port A ($FE), and
;; port B ($FF) reads that line's eight keys, low where one is down: as the
;; ECS's own BASIC scans it, and as jzIntv has it (src/pads/pads.c,
;; src/cfg/mapping.c; the table in its doc/tech/ecs.html is this matrix
;; lying on its side). A key is believed when two scans agree (KB_SCN: the
;; scan before; KB_STB: what was believed). kb_dir: its arrows held (IN_*);
;; kb_btn: SPACE held (BTN_FIRE); a key newly down goes to l_key (its
;; ASCII: capitals). SHIFT (a seventh line's) and CTL are not read. With
;; the rigs' TEST_HOOK on, the lines are the six words at TEST_HOOK + 6 (a
;; bit a key, 1 down).
KB_SCAN: PROC
        PSHR    R5
        MVII    #$78, R0                ; port A drives, port B reads (the tones as IntyBASIC left them)
        MVO     R0, $F8
        CLRR    R3                      ; the line,
        MVII    #$FE, R2                ; and its bit low
@@lin:  MVO     R2, $FE
        MVI     $FF, R0
        COMR    R0
        MVI     const_TEST_HOOK, R1     ; (the rigs': the lines as TEST_HOOK + 6 on says)
        ANDI    #255, R1
        CMPI    #$A5, R1
        BNEQ    @@port
        MOVR    R3, R4
        ADDI    #const_TEST_HOOK + 6, R4
        MVI@    R4, R0
@@port: ANDI    #$FF, R0                ; down now
        MOVR    R3, R4
        ADDI    #const_KB_SCN, R4
        MVI@    R4, R1                  ; ...and the scan before
        DECR    R4
        MVO@    R0, R4
        ANDR    R1, R0                  ; both: believed
        ADDI    #7, R4                  ; (KB_STB is 8 on)
        MVI@    R4, R1                  ; believed a frame ago
        DECR    R4
        MVO@    R0, R4
        COMR    R1
        ANDR    R0, R1                  ; newly down
        BEQ     @@nxt
        MOVR    R3, R0                  ; their keys: @@ktab's line
        SLL     R0, 2
        SLL     R0, 1
        ADDI    #@@ktab, R0
        MOVR    R0, R4
@@bit:  MVI@    R4, R5
        SARC    R1, 1
        BNC     @@nob
        TSTR    R5
        BEQ     @@nob
        MVO     R5, var_L_KEY
@@nob:  TSTR    R1
        BNEQ    @@bit
@@nxt:  SLL     R2, 1                   ; the next line's bit
        INCR    R2
        ANDI    #$FF, R2
        INCR    R3
        CMPI    #6, R3
        BNEQ    @@lin
        MVII    #$FF, R0                ; (no line left low)
        MVO     R0, $FE
        CLRR    R1                      ; the arrows,
        CLRR    R2                      ; and SPACE
        MVI     const_KB_STB, R0        ; the first line: the left arrow
        ANDI    #$01, R0
        BEQ     @@nlf
        ADDI    #const_IN_LEFT, R1
@@nlf:  MVI     const_KB_STB + 5, R0    ; the sixth: SPACE, down, up, right
        MOVR    R0, R3
        ANDI    #$01, R3
        BEQ     @@nsp
        MVII    #const_BTN_FIRE, R2
@@nsp:  MOVR    R0, R3
        ANDI    #$02, R3
        BEQ     @@ndn
        ADDI    #const_IN_DOWN, R1
@@ndn:  MOVR    R0, R3
        ANDI    #$04, R3
        BEQ     @@nup
        ADDI    #const_IN_UP, R1
@@nup:  ANDI    #$20, R0
        BEQ     @@nrt
        ADDI    #const_IN_RIGHT, R1
@@nrt:  MVO     R1, var_KB_DIR
        MVO     R2, var_KB_BTN
        PULR    PC
        ; a line's keys by port B's bit: the left arrow is also KEY_BACK;
        ; the other arrows, SPACE and CTL: none
@@ktab: DECLE   8, 46, 59, 80, 27, 48, 13, 0    ; left  .  ;  P  ESC  0  RTN
        DECLE   44, 77, 75, 73, 57, 56, 79, 76  ; ,  M  K  I  9  8  O  L
        DECLE   78, 66, 72, 89, 55, 54, 85, 74  ; N  B  H  Y  7  6  U  J
        DECLE   86, 67, 70, 82, 53, 52, 84, 71  ; V  C  F  R  5  4  T  G
        DECLE   88, 90, 83, 87, 51, 50, 69, 68  ; X  Z  S  W  3  2  E  D
        DECLE   0, 0, 0, 81, 49, 0, 0, 65       ; space  down  up  Q  1  right  CTL  A
        ENDP

;; MB_CHECK: R0 = the transaction out's answer, as fujinet.bas's fn_check:
;; 255 not yet (900 looks at most, then 0), 1 ACKed, 0 refused.
MB_CHECK: PROC
        MVI     const_FN_ACKSEQ, R0
        ANDI    #255, R0
        CMP     var_MB_SEQ, R0
        BEQ     @@ans
        MVI     var_&FN_T, R0
        INCR    R0
        MVO     R0, var_&FN_T
        CMPI    #900, R0
        BC      @@no
        MVII    #255, R0
        JR      R5
@@ans:  MVI     const_FN_REPLY_CMD, R0
        ANDI    #255, R0
        CMPI    #const_FUJICMD_ACK, R0
        BNEQ    @@no
        MVII    #1, R0
        JR      R5
@@no:   CLRR    R0
        JR      R5
        ENDP

;; MB_POST: a transaction for N1: R0 its command, R1 its parameters' count,
;; R2 the TX buffer's bytes (the parameters and the buffer staged). Its
;; SEQ follows the cartridge's ACKSEQ, as fn_post's.
MB_POST: PROC
        MVII    #const_NET_DEVICEID, R3
        MVO     R3, const_FN_DEVICE
        MVO     R0, const_FN_CMD
        MVO     R1, const_FN_NPARAM
        MVO     R2, const_FN_TXLEN_LO
        SWAP    R2
        MVO     R2, const_FN_TXLEN_HI
        MVI     const_FN_ACKSEQ, R0
        INCR    R0
        ANDI    #255, R0
        BNEQ    @@seq
        INCR    R0
@@seq:  MVO     R0, var_MB_SEQ
        MVO     R0, const_FN_SEQ
        CLRR    R0
        MVO     R0, var_&FN_T
        JR      R5
        ENDP

;; POST_STATUS: N1's STATUS (its answer: bytes waiting, 2; connected; error).
POST_STATUS: PROC
        MVII    #1, R0
        MVO     R0, const_FN_PARAM_SIZE
        MVO     R0, const_FN_PARAM_SIZE + 1
        CLRR    R0
        MVO     R0, const_FN_PARAM_VAL
        MVO     R0, const_FN_PARAM_VAL + 4
        MVII    #const_NETCMD_STATUS, R0
        MVII    #2, R1
        CLRR    R2
        B       MB_POST
        ENDP

;; POST_READ(n): N1's READ of n bytes.
POST_READ: PROC
        MVII    #2, R1
        MVO     R1, const_FN_PARAM_SIZE
        MVO     R0, const_FN_PARAM_VAL
        SWAP    R0
        MVO     R0, const_FN_PARAM_VAL + 1
        MVII    #const_NETCMD_READ, R0
        MVII    #1, R1
        CLRR    R2
        B       MB_POST
        ENDP

;; POST_WRITE(n): N1's WRITE of TXQ's first n bytes.
POST_WRITE: PROC
        PSHR    R5
        PSHR    R0
        MOVR    R0, R2
        MVII    #const_TXQ, R0
        MVII    #const_FN_TX, R1
        CALL    COPYB
        PULR    R2
        MVII    #2, R1
        MVO     R1, const_FN_PARAM_SIZE
        MVO     R2, const_FN_PARAM_VAL
        MOVR    R2, R0
        SWAP    R0
        MVO     R0, const_FN_PARAM_VAL + 1
        MVII    #const_NETCMD_WRITE, R0
        MVII    #1, R1
        CALL    MB_POST
        PULR    PC
        ENDP
