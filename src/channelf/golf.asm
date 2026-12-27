; ---------------------------------------------------------------------------
; golf.asm -- FujiNet Golf for the Fairchild Channel F, over FujiNet.
;
; A hand-written F8 client. The link, the pages and the console's idioms
; are FujiBarrage's src/channelf (FujiBlast's and M.U.L.E.'s before it);
; the game is src/*.c, routine for routine, for this screen: a picture of
; 102 x 46 pixels with two rows of 24 letters under it (server
; internal/chf is the model every pixel is held to).
;
; THE CART. fujinet-firmware pico/channelf at protocol 2: the fixed 16K at
; $0800-$47FF, and one 8K page at a time at $4800-$67FF, chosen by a store
; to $FD80+n (APPBANK); a 60 Hz tick at $FC0E; 30K of RAM at $8000. The
; image is the 16K and four pages: the fixed block is assembled at 0
; PHASEd to $0800, page n at $4000 + n * $2000 PHASEd to where it runs:
; $4800, or RAM for the sounds, which START copies there. Only SELPG and
; PGPUSH store to $FD80 (tools/chf/checkcalls.py). Code in a page never
; calls another page, nor reads its data; fixed code may call any (FAR).
; ---------------------------------------------------------------------------
        CPU F3850

        INCLUDE "srcdir/src/equ.inc"
        INCLUDE "srcdir/src/macros.inc"
        INCLUDE "flags.inc"
        INCLUDE "proto.inc"
SCRIPT_BUF EQU 512              ; a segment of the flight at most (HELLO's buf)
MAX_ROOMS  EQU 8                ; the room list's
COURSE_PAGE EQU 8               ; the course list's page
CAT_MAX    EQU 768              ; the CATALOG's bytes at most (src/game.h)
AQ_MAX     EQU 4                ; actions waiting to be sent
AQ_REC     EQU 9                ;  each: args' count, seq, kind, six args
GOLF_W     EQU 16               ; the golfer's box (internal/chf)
GOLF_H     EQU 15
        INCLUDE "srcdir/src/ram.inc"

; ---- pages --------------------------------------------------------------
PG_BOOT  EQU 0                  ; the start, the appkeys, the socket, messages,
                                ;  the title, the name, the rooms
PG_HOLE  EQU 1                  ; a hole: the things on the picture, the words
                                ;  under it, the aim, the gauge, the flight
PG_ROOM  EQU 2                  ; the waiting room, the scorecard
PG_DATA  EQU 3                  ; the sounds: copied to DATA
NPAGES   EQU 4

; PAGEHDR -- a page's first bytes: its id twice (the second complemented),
; then its entries (E_*).
PAGEHDR MACRO id, e1, e2, e3, e4
        DB id, (~(id))&0FFH
        JMP e1
        JMP e2
        JMP e3
        JMP e4
        ENDM
E_ENTER EQU 2
E_STATE EQU 5
E_TICK  EQU 8
E_EXTRA EQU 11

; =======================================================================
; the fixed 16K: $0800-$47FB
; =======================================================================
        ORG 0
        PHASE 0800H
MB_FIX:
        DB 055H                 ; the BIOS's cart signature
        DB 000H                 ; ($0801 is skipped)
        JMP START               ; $0802

MB_START:
        INCLUDE "srcdir/src/start.inc"
MB_MAIN:
        INCLUDE "srcdir/src/main.inc"
MB_MAIL:
        INCLUDE "srcdir/src/mail.inc"
MB_NET:
        INCLUDE "srcdir/src/net.inc"
MB_VIEW:
        INCLUDE "srcdir/src/view.inc"
MB_DISP:
        INCLUDE "srcdir/src/disp.inc"
MB_CAT:
        INCLUDE "srcdir/src/cat.inc"
MB_NUM:
        INCLUDE "srcdir/src/num.inc"
MB_INPUT:
        INCLUDE "srcdir/src/input.inc"
MB_SOUND:
        INCLUDE "srcdir/src/sound.inc"
MB_LOOK:
        INCLUDE "look.inc"
MB_FIXEND:
        IF $ > 047FCH
        ERROR "the fixed block runs into the claim"
        ENDIF
        DEPHASE

; the claim: the cart keeps the mailbox alive for an image that has it
        ORG 03FFCH
        DB "FUJI"

; =======================================================================
; the pages: $4800-$67FF
; =======================================================================
PAGE    MACRO n
        ORG 04000H+(n)*02000H
        PHASE PGWIN
        ENDM

        PAGE PG_BOOT
MB_P0:  PAGEHDR PG_BOOT, BENTER, TLSTART, TLTICK, MENTER
        JMP SAVENM              ; E_SAVENM
        JMP CONN                ; E_CONN
        JMP JOIN                ; E_JOIN
        JMP SCLOSE              ; E_CLOSE
        JMP CLRROOM             ; E_CLRRM
        JMP MSG                 ; E_MSG
        JMP FAIL                ; E_FAIL
        JMP ASKPLY              ; E_ASK
        INCLUDE "srcdir/src/p_boot.inc"
MB_P0END:
        DEPHASE

        PAGE PG_HOLE
MB_P1:  PAGEHDR PG_HOLE, HENTER, HSTATE, HTICK, HBACK
        JMP HAGAIN              ; E_AGAIN
        IF TEST
        JMP HTEST               ; E_TEST
        ENDIF
        INCLUDE "srcdir/src/p_hole.inc"
        INCLUDE "srcdir/src/things.inc"
        INCLUDE "art.inc"
MB_P1END:
        DEPHASE

        PAGE PG_ROOM
MB_P2:  PAGEHDR PG_ROOM, RENTER, RSTATE, RTICK, STUB
        INCLUDE "srcdir/src/p_room.inc"
MB_P2END:
        DEPHASE

; The sounds are assembled where START copies them: DATA.
        ORG 04000H+PG_DATA*02000H
        PHASE DATA
MB_P3:  DB PG_DATA, (~PG_DATA)&0FFH
        INCLUDE "snd.inc"
MB_P3END:
DATASZ  EQU ((MB_P3END-DATA+255)/256)*256
        IF DATASZ > 0800H
        ERROR "the sounds are over 2K"
        ENDIF
        DEPHASE

        ORG 04000H+NPAGES*02000H-1
        DB 0FFH                 ; (p2bin: the image is whole pages)
        END
