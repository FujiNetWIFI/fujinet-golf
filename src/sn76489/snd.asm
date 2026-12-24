; snd.asm -- the sound on the SN76489A (the Coleco Adam, the ColecoVision).
; For now only its places: the frame's hook and the three calls sound.h
; asks for.

        SECTION code_user

        PUBLIC  snd_frame, _snd_init, _snd_cue, _snd_stop

snd_frame:
_snd_init:
_snd_cue:
_snd_stop:
        ret
