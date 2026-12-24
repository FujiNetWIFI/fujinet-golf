' ===========================================================================
' isr.bas -- the frame handler (ON FRAME GOSUB frame_isr) and the jiffy
' clock (plat.h's), FujiBarrage's. IntyBASIC allows one handler: the
' clock, the controllers, the sound and GRAM's loads hang off it (GRAM is
' written by IntyBASIC's own handler before this one, in the frame's
' blank: view.asm's GRAM_POST gives it the next cards here, for the next
' frame). It can run before the program's start-up (every variable is 0
' then: ready says when it may do more than count), and it must stay short
' and shallow: the stack is small.
' ===========================================================================

    DIM #jiffy                  ' jiffies since boot: 60 a second (PAL counts every 5th twice)
    UNSIGNED #jiffy
    DIM pal5, ready, isr_t
    DIM vbl                     ' +1 each display frame (the script's clock)

frame_isr: PROCEDURE
    #jiffy = #jiffy + 1
    vbl = vbl + 1
    isr_t = 1
    IF NTSC = 0 THEN
        pal5 = pal5 + 1
        IF pal5 >= 5 THEN pal5 = 0 : #jiffy = #jiffy + 1 : isr_t = 2
    END IF
    IF ready = 0 THEN RETURN
    CALL GRAM_POST                      ' (GRAM's next cards, for the next frame's blank)
    CALL READ_INPUT
    GOSUB snd_isr
    GOSUB mus_isr
    IF isr_t = 2 THEN GOSUB snd_isr : GOSUB mus_isr
isr_end:
END

' The main loop's clock: #frame_count is #jiffy as the pass began.
    DIM #frame_count
    UNSIGNED #frame_count
frame_wait: PROCEDURE
    WAIT
    #frame_count = #jiffy
END
