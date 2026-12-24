; cglue.asm -- src/tms9918's routines for the clients written in C (the
; Coleco Adam's, built with zsdcc). Their arguments are these variables,
; not the stack, whatever the compiler's calling convention; IX, which the
; compiler's code keeps a frame in, is kept.

        SECTION code_user

        PUBLIC  _tg_hl, _tg_de, _tg_bc, _tg_a
        PUBLIC  _tg_tx_put, _tg_tx_colour, _tg_tx_clear, _tg_tx_tint, _tg_tx_wipe
        PUBLIC  _tg_tv_begin, _tg_tv_feed, _tg_tv_blank, _tg_border
        PUBLIC  _tg_sp_wipe, _tg_sp_ball, _tg_sp_aim, _tg_sp_pin, _tg_sp_golfer, _tg_sp_flush
        PUBLIC  _tg_bar_set, _tg_bar_off
        PUBLIC  _tg_snd_init, _tg_snd_cue, _tg_snd_stop
        PUBLIC  _tv_dry, _sp_hidden, _sp_dirty, _tx_rows
        EXTERN  tx_put, tx_colour, tx_clear, tx_tint, tx_wipe, tx_rows
        EXTERN  tv_begin, tv_feed, tv_blank, tv_dry
        EXTERN  sp_wipe, sp_ball, sp_aim, sp_pin, sp_golfer, sp_flush, sp_hidden, sp_dirty
        EXTERN  bar_set, bar_off
        EXTERN  vlock, vfree, tms_reg
        EXTERN  snd_init, snd_cue, snd_stop

        defc    _tv_dry = tv_dry
        defc    _sp_hidden = sp_hidden
        defc    _sp_dirty = sp_dirty
        defc    _tx_rows = tx_rows

regs:   ld      hl,(_tg_hl)
        ld      de,(_tg_de)
        ld      bc,(_tg_bc)
        ld      a,(_tg_a)
        ret

_tg_tx_put:
        call    regs
        jp      tx_put
_tg_tx_colour:
        call    regs
        jp      tx_colour
_tg_tx_clear:
        call    regs
        jp      tx_clear
_tg_tx_tint:
        call    regs
        jp      tx_tint
_tg_tx_wipe:
        call    regs
        jp      tx_wipe
_tg_tv_begin:
        call    regs
        jp      tv_begin
_tg_tv_feed:
        call    regs
        jp      tv_feed
_tg_tv_blank:
        jp      tv_blank
_tg_bar_set:
        call    regs
        jp      bar_set
_tg_bar_off:
        jp      bar_off

; the sound (src/sn76489/snd.asm)
_tg_snd_init:
        jp      snd_init
_tg_snd_cue:
        ld      a,(_tg_a)
        jp      snd_cue
_tg_snd_stop:
        jp      snd_stop

; the border: colour A
_tg_border:
        call    regs
        call    vlock
        ld      c,7
        call    tms_reg
        jp      vfree

_tg_sp_wipe:
        jp      sp_wipe
_tg_sp_flush:
        jp      sp_flush
_tg_sp_ball:
        push    ix
        call    regs
        call    sp_ball
        pop     ix
        ret
_tg_sp_aim:
        push    ix
        call    regs
        call    sp_aim
        pop     ix
        ret
_tg_sp_pin:
        push    ix
        call    regs
        call    sp_pin
        pop     ix
        ret
_tg_sp_golfer:
        push    ix
        call    regs
        call    sp_golfer
        pop     ix
        ret

        SECTION bss_user
_tg_hl: defs    2
_tg_de: defs    2
_tg_bc: defs    2
_tg_a:  defs    1
