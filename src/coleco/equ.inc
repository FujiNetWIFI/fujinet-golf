; equ.inc -- the stock ColecoVision client's constants (FujiBarrage's
; src/coleco/equ.inc, for FujiNet Golf).

        INCLUDE "tms.inc"               ; (src/tms9918: the VDP, the picture, the sprites, and
                                        ; proto.inc, the server's numbers: O_*, CS_*, ...)

; ---- RAM: 7000h-73FFh only (7800h and up would look like the mailbox) --------
        defc    RAMBASE = $7000
        defc    STACK = $7400           ; top (the stack grows down from here)
        defc    STKLOW = $73A0          ; 96 bytes of stack

; ---- the FujiNet cartridge's mailbox (fuji_mailbox.h, console addresses) -----
        defc    FNRDATA = $F800         ; the whole reply, 1K
        defc    FNACKSQ = $FC00         ; echoes SEQ when the reply is ready
        defc    FNSTATS = $FC01         ; bit0 link up, bit1 busy
        defc    FNERR = $FC02           ; fb_status_t of the last transaction
        defc    FNREPLY = $FC03         ; 06h ACK / 15h NAK
        defc    FNRXLL = $FC04
        defc    FNRXLH = $FC05
        defc    FNMAGF = $FC09          ; 'F'
        defc    FNMAGN = $FC0A          ; 'N'
        defc    FNPVER = $FC0B          ; protocol version
        defc    FNREGSEL = $FD00        ; read +reg: arm a register
        defc    FNREGDAT = $FE00        ; read +val: the armed register = val
        defc    FNDATA = $FF00          ; read +val: append val to the TX stream
        defc    FNRSELP = $FD
        defc    FNRDATP = $FE
        defc    FNDATAP = $FF
        defc    FRDEVIC = $00
        defc    FRCMD = $01
        defc    FRNPARM = $02
        defc    FRDATRS = $05
        defc    FRSEQ = $10
        defc    FNDFUJI = $70           ; the FujiNet device
        defc    NETDEV = $71            ; N1:
        defc    FCACK = $06
        defc    FCNAK = $15
        defc    FCCKEY = $DB            ; CLOSE_APPKEY
        defc    FCOKEY = $DC            ; OPEN_APPKEY
        defc    FCRKEY = $DD            ; READ_APPKEY
        defc    FCWKEY = $DE            ; WRITE_APPKEY
        defc    AKNAME = 0              ; the name's key
        defc    AKROOM = GOLF_APPKEY    ; FujiNet Golf's server key

; ---- this machine's picture (HELLO) -----------------------------------------
        defc    VIEW_W = 256
        defc    VIEW_H = 136
        defc    VIEW_PAR = 73
        defc    SCRIPT_BUF = 512        ; the script buffer, in the VRAM
        defc    COLS = 32
        defc    TEXT_W = COLS-1         ; letters in a row of the server's words (HELLO)

; ---- the VRAM we keep things in (tms.inc: VR_FREE1 1B80h-1FFFh, VR_FREE2 3A80h-3FFFh)
        defc    ST_V = VR_FREE1         ; the STATE, STATE_LEN (363) bytes: to 1CEAh
                                        ; (before a room is joined, the list of rooms lies there)
        defc    SCRIPT_V = $3C00        ; a script segment, SCRIPT_BUF bytes: to 3DFFh
                                        ; (3A80h-3B8Fh is the gauge's: src/tms9918/tbar.asm)

; ---- words ---------------------------------------------------------------------
        defc    NONE = $FF
        defc    INK_TEXT = C_WHITE*16+C_DGREEN
        defc    INK_TITLE = C_WHITE*16+C_DRED
        defc    INK_HEAD = C_WHITE*16+C_DBLUE
        defc    INK_HILITE = C_BLACK*16+C_LYELLOW
        defc    INK_DIM = C_MGREEN*16+C_DGREEN
        defc    INK_HUD = C_WHITE*16+C_DBLUE

; ---- input (input.asm) -----------------------------------------------------------
        defc    D_UP = 1
        defc    D_DOWN = 2
        defc    D_LEFT = 4
        defc    D_RIGHT = 8
        defc    K_NONE = $FF
        defc    K_STAR = 10             ; '*': back
        defc    K_HASH = 11             ; '#': the scorecard; RETURN where a number is typed

; ---- the cues (src/platform-specific/sound.h) -------------------------------------
        defc    UI_TICK = $40
        defc    UI_SELECT = $41
        defc    UI_GO = $42
        defc    UI_ERROR = $43
        defc    UI_TURN = $44
