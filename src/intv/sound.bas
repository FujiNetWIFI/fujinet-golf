' ===========================================================================
' sound.bas -- the PSG (sound.h's). The title's tune (gen/intv/music.bas,
' from music/title.txt) plays ch1 on voice A and ch2 on voice C; the sounds
' (snd_cue: what the script's OP_SOUND says happened, and the screens'
' blips) on B, and on C too while no tune plays (in a round none does). The
' frame handler plays a jiffy at a time (twice on PAL's fifth frame).
'
' FujiBarrage's (src/intv/sound.bas; the tune player FujiBlast's).
' ===========================================================================

    CONST UI_TICK   = 64        ' (sound.h's)
    CONST UI_SELECT = 65
    CONST UI_GO     = 66
    CONST UI_ERROR  = 67
    CONST UI_TURN   = 68

    DIM snd_off                 ' muted: bit 0 all, bit 1 the tunes (0 -> 2 -> 3 -> 0)
    DIM mus_na, mus_np          ' the tune's drum on A, and its noise period (MIXW reads them)

' snd_mixw: the mixer and the noise's period (sfx.asm's MIXW: the tune's
' drum on A, an effect's noise on B or C)
snd_mixw: PROCEDURE
    CALL MIXW
END

' ---------------------------------------------------------------------------
' The sounds: sfx.asm's, on B (and C's low end while no tune has it).
' ---------------------------------------------------------------------------
    DIM sid
snd_isr: PROCEDURE
    CALL SFX_ISR
END

' snd_cue: cue sid (SND_* or UI_*)
snd_cue: PROCEDURE
    IF snd_off AND 1 THEN RETURN
    CALL SFX_CUE(sid)
END

' ---------------------------------------------------------------------------
' The tunes: a word a step in mus_d (tools/mkmus_intv.py: a period's index
' or a noise drum, the volume, the jiffies; or a control: return, call,
' jump, the end), a channel's order a list of calls to the patterns'
' subroutines.
' ---------------------------------------------------------------------------
    CONST MUS_RET  = 0
    CONST MUS_CALL = 1
    CONST MUS_JUMP = 2
    CONST MUS_NOISE0 = 112
    DIM mus_on                  ' a channel a bit: still playing
    DIM #mpt(2), #mrt(2), mlf(2)   ' each channel's next step, where a call returns to, jiffies left
    DIM mch, mqt, mnz, mvl, mwd
    DIM #mix, #mvl, #mper
    UNSIGNED #mvl

' mus_isr: a jiffy of the tune (the frame handler's)
mus_isr: PROCEDURE
    IF mus_on = 0 THEN RETURN
    FOR mch = 0 TO 1
        IF mus_on AND (mch + 1) THEN
            IF mlf(mch) THEN mlf(mch) = mlf(mch) - 1
            IF mlf(mch) = 0 THEN
                DO
                    #mix = #mpt(mch)
                    #mvl = mus_d(#mix)
                    mqt = #mvl / 2048             ' its jiffies (0: a control)
                    IF mqt THEN EXIT DO
                    mqt = #mvl AND 3
                    IF mqt = MUS_RET THEN
                        #mpt(mch) = #mrt(mch)
                    ELSEIF mqt = MUS_CALL THEN
                        #mrt(mch) = #mix + 2
                        #mpt(mch) = mus_d(#mix + 1)
                    ELSEIF mqt = MUS_JUMP THEN
                        #mpt(mch) = mus_d(#mix + 1)
                    ELSE
                        EXIT DO                 ' (the end: mqt 3, jiffies 0)
                    END IF
                LOOP WHILE 1
                IF (#mvl / 2048) = 0 THEN
                    mus_on = mus_on AND (2 - mch)
                    IF mch = 0 THEN
                        mus_na = 0
                        SOUND 0, 1, 0
                        GOSUB snd_mixw
                    ELSE
                        SOUND 2, 1, 0
                    END IF
                ELSE
                    mlf(mch) = mqt
                    #mpt(mch) = #mix + 1
                    mwd = #mvl AND 127
                    mvl = (#mvl / 128) AND 15
                    mnz = 0
                    IF mwd >= MUS_NOISE0 THEN mnz = mwd - MUS_NOISE0 : mwd = 0
                    IF snd_off THEN mvl = 0
                    IF NTSC THEN #mper = mus_nper(mwd) ELSE #mper = mus_pper(mwd)
                    IF mch = 0 THEN
                        IF mnz THEN
                            mus_na = 1 : mus_np = mnz
                            SOUND 0, 1, mvl
                        ELSE
                            mus_na = 0
                            SOUND 0, #mper, mvl
                        END IF
                        GOSUB snd_mixw
                    ELSE
                        SOUND 2, #mper, mvl
                    END IF
                END IF
            END IF
        END IF
    NEXT mch
END

' snd_tune: the tune whose channels start at #v, #w (T_*1, T_*2), both
' on the same jiffy
snd_tune: PROCEDURE
    ASM DIS
    #mpt(0) = #val : #mpt(1) = #wrd
    mlf(0) = 0 : mlf(1) = 0
    mus_on = 3
    ASM EIS
END

snd_tune_off: PROCEDURE
    IF mus_on = 0 THEN RETURN
    ASM DIS
    mus_on = 0 : mus_na = 0
    ASM EIS
    SOUND 0, 1, 0
    SOUND 2, 1, 0
    GOSUB snd_mixw
END

snd_stop: PROCEDURE
    GOSUB snd_tune_off
    CALL SFX_STOP
    SOUND 0, 1, 0
END

' all sound -> the sounds (no tune) -> none -> all
snd_toggle_mute: PROCEDURE
    IF snd_off = 0 THEN
        snd_off = 2
    ELSEIF snd_off = 2 THEN
        snd_off = 3
    ELSE
        snd_off = 0
    END IF
    IF snd_off THEN SOUND 0, 1, 0 : SOUND 2, 1, 0
    IF snd_off AND 1 THEN CALL SFX_STOP
END
