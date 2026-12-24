; vars.inc -- the client's RAM, after which come src/tms9918's (about 200
; bytes) and, at the top, the stack (equ.inc: STKLOW). tools/coleco/build.sh
; checks the sum.

kraw:   defs    1                       ; input: last frame's key (edges)
words:  defs    1                       ; the screen is words (not the picture)
linebuf: defs   COLS+1                  ; a row of words being made
t0:     defs    1                       ; scratch
t1:     defs    1
t2:     defs    1
        IFDEF   TEST
_test_scene: defs 1                     ; the rig's pokes (src/test.c's names)
_test_done: defs 1
_test_bar: defs 1
_test_cur: defs 1
tst_p:  defs    2
tst_n:  defs    2
        ENDIF
