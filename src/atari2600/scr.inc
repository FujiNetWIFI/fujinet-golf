; scr.inc -- the screens' rows as they are first drawn: a row, a column, an
; ink (bit 7: the seat's in its low bits), the letters, 0; $FF ends a
; screen. What changes is written over these (dec.asm, card.asm, keys.asm,
; scr.asm's own).
SCRL:   DB      R_TITLE&$FF,R_NAME&$FF,R_ROOMS&$FF,R_CONN&$FF,R_WAIT&$FF,R_SET&$FF,R_CARD&$FF,R_MSG&$FF,R_ASK&$FF
SCRH:   DB      R_TITLE>>8,R_NAME>>8,R_ROOMS>>8,R_CONN>>8,R_WAIT>>8,R_SET>>8,R_CARD>>8,R_MSG>>8,R_ASK>>8

R_TITLE: DB     0,6,C_TEXT,"F U J I N E T   G O L F",0
        DB      2,5,C_HEAD,"EIGHT PLAYERS, ANY MACHINE",0
        DB      5,4,C_TEXT,"PICK A CLUB, FIND YOUR LINE,",0
        DB      6,8,C_TEXT,"AND MIND THE WATER.",0
        DB      8,0,C_TEXT,"COURSES BY EVERYONE: BUILD YOUR OWN",0
        DB      9,7,C_TEXT,"IN THE COURSE EDITOR.",0
        DB      12,9,C_HILITE,"PRESS THE BUTTON",0
        DB      $FF
R_NAME: DB      0,1,C_TEXT,"FUJINET GOLF: WHAT'S YOUR NAME?",0
        DB      12,1,C_HEAD,"STICK: A KEY    BUTTON: TYPE IT",0
        DB      $FF
R_ROOMS: DB     0,1,C_TEXT,"FUJINET GOLF: THE ROOMS",0
        DB      2,2,C_HEAD,"ROOM          PLAYERS   NOW",0
        DB      12,1,C_HEAD,"STICK: A ROOM     BUTTON: GO IN",0
        DB      $FF
R_CONN: DB      0,1,C_TEXT,"FUJINET GOLF",0
        DB      5,14,C_HEAD,"JOINING",0
        DB      $FF
R_WAIT: DB      0,1,C_TEXT,"FUJINET GOLF: ROOM",0
        DB      1,0,C_HEAD," ",0
        DB      CRSR,0,C_HEAD," ",0
        DB      AUTHR,1,C_TEXT,"BY              HOLES   PAR",0
        DB      SEATR0+0,0,$80," ",0
        DB      SEATR0+1,0,$81," ",0
        DB      SEATR0+2,0,$82," ",0
        DB      SEATR0+3,0,$83," ",0
        DB      SEATR0+4,0,$84," ",0
        DB      SEATR0+5,0,$85," ",0
        DB      SEATR0+6,0,$86," ",0
        DB      SEATR0+7,0,$87," ",0
        DB      $FF
R_SET:  DB      0,1,C_TEXT,"FUJINET GOLF: THE ROUND",0
        DB      SETR0,SETLABC,C_TEXT,"COURSE",0
        DB      $FF
R_CARD: DB      0,0,C_TEXT," ",0
        DB      CARDPR,1,C_HEAD,"PAR",0
        DB      CARDR0+0,0,$80," ",0
        DB      CARDR0+1,0,$81," ",0
        DB      CARDR0+2,0,$82," ",0
        DB      CARDR0+3,0,$83," ",0
        DB      CARDR0+4,0,$84," ",0
        DB      CARDR0+5,0,$85," ",0
        DB      CARDR0+6,0,$86," ",0
        DB      CARDR0+7,0,$87," ",0
        DB      CARDHLP,0,C_HEAD," ",0
        DB      $FF
R_ASK:  DB      0,1,C_TEXT,"FUJINET GOLF",0
        DB      5,10,C_HEAD,"GOING INTO ROOM",0
        DB      ASKR,14,C_TEXT,"PLAY",0
        DB      ASKR+1,14,C_TEXT,"WATCH",0
        DB      12,1,C_HEAD,"STICK: WHICH      BUTTON: GO IN",0
        DB      13,1,C_HEAD,"SELECT: THE ROOMS",0
        DB      $FF
R_MSG:  DB      0,1,C_TEXT,"FUJINET GOLF",0
        DB      $FF

; SN_MSG's rows (MSEL: which): a column, the letters, 0
MSGTL:  DB      M_LOST&$FF,M_AGAIN&$FF,M_NOANS&$FF,M_BTN&$FF,M_NO&$FF,M_NOROOM&$FF
        DB      M_NO&$FF,M_FULL&$FF,M_NO&$FF,M_OLD&$FF,M_NO&$FF,M_CAPS&$FF
MSGTH:  DB      M_LOST>>8,M_AGAIN>>8,M_NOANS>>8,M_BTN>>8,M_NO>>8,M_NOROOM>>8
        DB      M_NO>>8,M_FULL>>8,M_NO>>8,M_OLD>>8,M_NO>>8,M_CAPS>>8
M_LOST: DB      10,"CONNECTION LOST",0
M_AGAIN: DB     12,"TRYING AGAIN",0
M_NOANS: DB     5,"NO ANSWER FROM THE SERVER",0
M_BTN:  DB      10,"PRESS THE BUTTON",0
M_NO:   DB      9,"THE SERVER SAID NO",0
M_NOROOM: DB    12,"NO SUCH ROOM",0
M_FULL: DB      10,"THE ROOM IS FULL",0
M_OLD:  DB      8,"UPDATE FUJINET GOLF",0
M_CAPS: DB      3,"IT DOES NOT KNOW THIS MACHINE",0
