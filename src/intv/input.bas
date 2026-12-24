' ===========================================================================
' input.bas -- the hand controllers and, with an ECS, its keyboard
' (input.h's), read in the frame handler (io.asm's READ_INPUT).
'
' A controller reports one byte, which carries the disc, the keypad and the
' side buttons at once: a key grounds one row line (bits 5-7) and one column
' line (bits 0-3); a button two row lines; the disc only bits 0-4. So the
' row bits say which it is: none, the disc; one, a key (its disc bits are
' the key's, not the disc's); two or three, a button, with the disc beside
' it. A byte is believed once it has held for two frames (a press closes
' its lines one at a time). Both controllers play.
'
'   the disc            aim (left, right), the club (up, down); lists
'   the top buttons     FIRE: the swing gauge; yes
'   lower left          the map, and back
'   lower right         the scorecard, and back
'   4, 6                turn the view
'   ENTER               RETURN
'   CLEAR               ESC: back, leave
'   the digits          a course's number
'
' The ECS's keyboard, when there is one (kb_on), is the keyboard machines':
' the arrows are the disc, SPACE is FIRE, RTN and ESC themselves, and its
' letters and digits come as ev_key (M the map, S the scorecard, the comma
' and the full stop turn the view; a name is typed). Its left arrow is also
' KEY_BACK, which takes a typed letter back.
'
' TEST_HOOK ($A5 at TEST_HOOK, the byte at TEST_HOOK + 1; the keyboard's
' six lines from TEST_HOOK + 6) replaces the controllers, for the rigs
' (tools/intvsim/intvsim.py). (FujiBarrage's
' input.bas, with the keyboard.)
' ===========================================================================

    CONST IN_UP    = 1
    CONST IN_DOWN  = 2
    CONST IN_LEFT  = 4
    CONST IN_RIGHT = 8
    CONST KEY_NONE   = 0
    CONST KEY_BACK   = 8        ' the keyboard's left arrow
    CONST KEY_RETURN = 13       ' ENTER
    CONST KEY_ESC    = 27       ' CLEAR
    CONST BTN_FIRE   = 1        ' the top buttons; the keyboard's SPACE
    CONST BTN_MAP    = 2        ' lower left
    CONST BTN_CARD   = 4        ' lower right

    DIM inp_dir, inp_btn        ' held (the frame handler's)
    DIM ev_btn, ev_key, ev_dir  ' pressed since the last input_take (ev_btn: BTN_* bits; ev_dir: IN_*)
    DIM prev_dir                ' the disc, as the screens last saw it
    DIM in_last, in_dir, in_btn, in_key     ' the controllers: the byte, and what it holds
    DIM in_b0, in_k0, l_btn, l_key, l_dir   ' what was held a frame ago; the presses latched
    DIM kb_on, kb_dir, kb_btn   ' the keyboard: there; its arrows and SPACE held
    DIM #fire_at                ' the jiffy FIRE last went down (the gauge goes by it)
    UNSIGNED #fire_at

' read_input: READ_INPUT (io.asm), in the frame handler.

' input_take: the presses since the last time into ev_btn, ev_key and
' ev_dir (a push of the disc counts even if a slow pass never saw it held).
input_take: PROCEDURE
    ASM DIS
    ev_btn = l_btn : l_btn = 0
    ev_key = l_key : l_key = 0
    ev_dir = l_dir : l_dir = 0
    ASM EIS
END

' The disc's 16 directions (bits 0-4) as 8: a diagonal only at its own
' notch, the notches either side of a straight one the straight way.
disc_tab:
    DATA 0, 2, 8, 2, 1, 0, 8, 0, 4, 4, 0, 0, 1, 0, 0, 0
    DATA 0, 2, 8, 10, 1, 0, 9, 0, 4, 6, 0, 0, 5, 0, 0, 0

' The keypad: (byte / 32) * 16 + (byte AND 15) to the key (ASCII; CLEAR
' is ESC, ENTER RETURN). Column: bit 7 left, 6 middle, 5 right; row: bit 0-3.
key_tab:
    DATA 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0     ' (no column)
    DATA 0, 51, 54, 0, 57, 0, 0, 0, 13, 0, 0, 0, 0, 0, 0, 0 ' right: 3 6 9 ENTER
    DATA 0, 50, 53, 0, 56, 0, 0, 0, 48, 0, 0, 0, 0, 0, 0, 0 ' middle: 2 5 8 0
    DATA 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    DATA 0, 49, 52, 0, 55, 0, 0, 0, 27, 0, 0, 0, 0, 0, 0, 0 ' left: 1 4 7 CLEAR
