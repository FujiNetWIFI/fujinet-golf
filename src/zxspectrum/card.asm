; card.asm -- the FujiNet card's mailbox (fujinet-firmware pico/zxspectrum/
; firmware/include/fuji_mailbox.h): what the client asks of the card itself.
;
; The card pages its window over the Spectrum's ROM (0000h-3FFFh). The game
; has the window in from its start, the mailbox's page in slot 2 (2000h), and
; never calls the ROM; fujinet-lib finds it so and leaves it so.
;
;   void zx_card(void)          the window in, the mailbox in slot 2
;   uint8_t zx_model(void)      what the card found: ZX_MODEL_*
;   void zx_reset_config(void)  the card resets the Spectrum into CONFIG (back
;                               only if it does not answer)

        SECTION code_user

        PUBLIC  _zx_card, _zx_model, _zx_reset_config

        defc    PORT_PAGE_B = $293B
        defc    PORT_CONTROL = $2A3B
        defc    PAGE_MAILBOX = $48
        defc    MB_MODEL = $2420
        defc    MB_CMD_SEQ = $2423      ; a card command's sequence, when done
        defc    MB_REGS = $2500
        defc    REG_CARD_ARG = $14
        defc    REG_CARD_CMD = $1C
        defc    REG_CARD_SEQ = $1D
        defc    CMD_RESET = 1
        defc    RESET_CONFIG = 1

_zx_card:
        ld      a,PAGE_MAILBOX
        ld      bc,PORT_PAGE_B
        out     (c),a
        ld      a,1
        ld      bc,PORT_CONTROL
        out     (c),a
        ret

_zx_model:
        ld      a,(MB_MODEL)
        ld      l,a
        ret

_zx_reset_config:
        call    _zx_card
        ld      a,(MB_CMD_SEQ)
        inc     a
        ld      d,a
        ld      a,RESET_CONFIG
        ld      (MB_REGS + REG_CARD_ARG),a
        ld      a,CMD_RESET
        ld      (MB_REGS + REG_CARD_CMD),a
        ld      a,d
        ld      (MB_REGS + REG_CARD_SEQ),a
        ld      hl,0
rc_wait:
        ld      a,(MB_CMD_SEQ)
        cp      d
        ret     z
        dec     hl
        ld      a,h
        or      l
        jr      nz,rc_wait
        ret
