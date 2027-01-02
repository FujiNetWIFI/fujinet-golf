; golf.asm -- FujiNet Golf for the Tesla PMD 85, in 8080 assembly (the
; syntax is the Z80's: z88dk-z80asm -m8080). Built by build.sh (`make
; pmd85`) with zcc +pmd85, whose start-up sets the stack and calls _main.
;
; The hardware layer is FujiBlast's PMD 85 client's (fujinet-fujiblast
; src/pmd85: timer.asm the 8253's clock, pmdio.asm the keyboard and the
; Becker port). There is no interrupt: whatever takes long calls pmd_tick
; at least every 32 ms, or the clock loses time. The screen is the server's
; own model of it (server/internal/pmd85), from which pmd85gen writes the
; tables here.

        INCLUDE "testcfg.inc"
        INCLUDE "proto.inc"
        INCLUDE "equ.inc"

        SECTION code_user

        PUBLIC  _main
        IF      TESTB
        PUBLIC  TRES
        PUBLIC  TDONE
        ELSE
        PUBLIC  INBTN
        PUBLIC  EVBTN
        PUBLIC  NWAITA
        PUBLIC  SHOWN           ; (the rig looks at these)
        PUBLIC  PMODE
        PUBLIC  PLAYING
        PUBLIC  NBAD
        PUBLIC  NXFAIL
        PUBLIC  NRES
        PUBLIC  ST
        PUBLIC  SCENE
        PUBLIC  VSV
        PUBLIC  VCUT
        PUBLIC  VWHOLE
        PUBLIC  CMODE
        PUBLIC  NEVT
        EXTERN  _bus_ready
        EXTERN  _fb_akread
        EXTERN  _fb_akwrite
        EXTERN  _fb_open
        EXTERN  _fb_close
        EXTERN  _fb_akbuf
        EXTERN  dw_byte
        EXTERN  _pmd_tone
        EXTERN  _pmd_noise
        PUBLIC  SNDDEV
        PUBLIC  MIFOK
        ENDIF
        PUBLIC  SNDFRM          ; (timer.asm calls it)
        EXTERN  _pmd_timer_init
        EXTERN  pmd_tick
        EXTERN  _pmd_frames
        EXTERN  _pmd_kscan
        EXTERN  _pmd_btn
        EXTERN  _pmd_dir
        IF      TESTB
        EXTERN  pmd_acc
        EXTERN  _pmd_wait_frame
        ENDIF

_main:  DI
        CALL    _pmd_timer_init
        CALL    CLRSCR
        CALL    VINIT
        CALL    THINIT
        IF      TESTB
        JP      TEST
        ELSE
        XOR     A
        CALL    VMODE
        CALL    SNDINIT
        CALL    INPOLL          ; (a key held at the start is no key)
        CALL    INPOLL
        JP      START
        ENDIF

        INCLUDE "tab.inc"
        INCLUDE "view.inc"
        INCLUDE "text.inc"
        INCLUDE "things.inc"
        INCLUDE "shot.inc"
        IF      TESTB
SNDQUE: RET
SNDFRM: RET
        INCLUDE "test.inc"
        ELSE
        INCLUDE "core.inc"
        INCLUDE "sound.inc"
        INCLUDE "words.inc"
        INCLUDE "dw.inc"
        INCLUDE "net.inc"
        INCLUDE "cat.inc"
        INCLUDE "boot.inc"
        INCLUDE "menu.inc"
        INCLUDE "room.inc"
        INCLUDE "card.inc"
        INCLUDE "play.inc"
        INCLUDE "main.inc"
        INCLUDE "config.inc"
        ENDIF
