; ram.inc -- every byte of RAM the client keeps, and where.
;
; The Astrocade's only RAM is the 4K of screen RAM, 4000H-4FFFH, 40 bytes a
; line, and the cart has none (its edge has no /WR). The play screen shows
; PLINES lines; past them, in order:
;   the hole's own (HOLE to HOLEEND): the picture's bands, a shot's script,
;     what is under the things drawn on the picture. A screen of words
;     shows TLINES lines over these, so nothing here lives across one;
;   the state (ST, patched in place by the link) and the variables;
;   SCRATCH and the IM 2 vector (4FBDH-4FBFH);
;   the stack, 64 bytes in the BIOS's cells (4FC0H-4FFFH: the client never
;     calls the BIOS, and a RESET starts it cold).
; VAR hands bytes out upward; tools/astro/checksize.py fails the build when
; RAMEND passes RAMTOP, or the state begins before a screen of words ends
; (TXTEND).

RAMBASE EQU     SCR+PLINES*BYTEPL
STACK   EQU     5000H           ; grows down into 4FC0H-4FFFH
STKLOW  EQU     4FC0H
VECTOR  EQU     4FBEH           ; the IM 2 vector word (I = 4FH, INFBK = 0BEH)
SCRATCH EQU     4FBDH           ; a byte shifted magic writes may land in
RAMTOP  EQU     SCRATCH         ; the variables stop below it
TXTEND  EQU     SCR+TLINES*BYTEPL       ; a screen of words' last line + 1

RAMP    DEFL    RAMBASE
VAR     MACRO   nm, sz
nm      EQU     RAMP
RAMP    DEFL    RAMP+sz
        ENDM

; ---- the hole's own: free on a screen of words -----------------------------------
HOLE    EQU     RAMP
        VAR     TOPBLK,9        ; the first band's registers: eight colours as one
                                ;  block write sends them, then the boundary
        VAR     BANDT,BNDTAB-9  ; the later bands: the first one's scanline, then a
                                ;  band: a count, a port and a value a write, the
                                ;  next one's scanline (astro.Table's)
        VAR     VHDR,SCENE_HDR  ; the scene's header (docs/PROTOCOL.md: SN_*)
        VAR     VST,1           ; the decoder (p_view.inc): its state,
        VAR     VBADF,1         ;  the scene is bad,
        VAR     VCNT,1          ;  the header's bytes left,
        VAR     VNB,1           ;  the bands left,
        VAR     VNW,1           ;  a band's writes left,
        VAR     VTG,1           ;  a write's target,
        VAR     VFIRST,1        ;  the first band (its writes go to TOPBLK),
        VAR     VBP,2           ;  where the next byte of the header or the table goes,
        VAR     VROW,1          ;  the row being drawn,
        VAR     VPX,1           ;  its pixels left,
        VAR     VPH,1           ;  the pixels in the byte being made (0-3),
        VAR     VACC,1          ;  that byte,
        VAR     VINK,1          ;  a run's slot,
        VAR     VFILL,1         ;  a whole byte of it,
        VAR     VPTR,2          ;  the screen's next byte
        VAR     VNEED,1         ;  the band at hand is the one that brings the gauge's
                                ;  blue, and has no write of the left's colours yet,
        VAR     VMID,1          ;  that band has been met,
        VAR     VCUR7,1         ;  the colour the left's slot 3 holds,
        VAR     VCNTP,2         ;  where the band's count is,
        VAR     VLW,1           ;  the later bands' writes the gauge changes
        VAR     VWHOLE,1        ; the picture is whole
; what is drawn on it (p_thing.inc)
        VAR     PAL,8           ; a row's colours, by register (0-3 right, 4-7 left),
        VAR     PSPL,1          ;  its boundary's byte,
        VAR     PALROW,1        ;  the row (0FFH: none),
        VAR     PALP,2          ;  and where the bands' table was left
        VAR     TINK,1          ; a thing's colour, its second choice (0FFH none),
        VAR     TALT,1
        VAR     VALR,1          ;  a byte of the pixel value it has right of the
        VAR     VALL,1          ;  boundary and left of it, on that row,
        VAR     DSPL,1          ;  the boundary there, bytes (0: all is the right's)
        VAR     PALNEW,1        ;  the row's colours are not the ones those are of
        VAR     DBCOL,1         ; a row being drawn: the screen's byte it is at,
        VAR     DBN,1           ;  its bytes of art left
        VAR     BMX,1           ; a thing's picture: its left pixel, its top row,
        VAR     BMY,1
        VAR     BMR,1           ;  its rows, its bytes a row
        VAR     BMW,1
        VAR     TDRAWN,1        ; TH_*: what is on the picture
        VAR     GFON,1          ; the golfer: wanted, his pose, his left, his top
        VAR     GFPOSE,1
        VAR     GFX,1
        VAR     GFY,1
        VAR     AMON,1          ; the aim mark: wanted, its middle, its row
        VAR     AMX,1
        VAR     AMY,1
        VAR     BLON,1          ; the ball: its size (0: none), its left, its foot's row
        VAR     BLX,1
        VAR     BLY,1
        VAR     GLEVEL,1        ; the gauge: its fill, its mark's height + GLOW + 1 (0: none)
        VAR     GMARK,1
        VAR     GDEND,1         ;  drawing it: the row after the last
        VAR     GXDIR,1         ;  changing the bands' table: back (else to the gauge's),
        VAR     GXSCAN,1        ;  the band's scanline,
        VAR     GXMID,1         ;  the write that brings the blue has been met,
        VAR     GMIDPT,1        ;  the port it had
        VAR     GBSAVE,GSAVEN   ;  the values the table's writes had
        VAR     GFBOX,4         ; a thing's box as drawn: its first byte's column,
        VAR     AMBOX,4         ;  its top row, its bytes a row, its rows
        VAR     BLBOX,4
        VAR     MKBOX,4
        VAR     GFSAVE,GOLFH*5  ; ...and what is under it
        VAR     AMSAVE,4
        VAR     BLSAVE,4
        VAR     MKSAVE,2
        VAR     GTSAVE,5        ; the first band's left four and its boundary
        VAR     SCRIPT,SCRIPT_BUF ; a shot's script; before it comes, what is
GGSAVE  EQU     SCRIPT          ;  under the gauge (two bytes a row: 112)
HOLEEND EQU     RAMP
        IF      RAMP < TXTEND
RAMP    DEFL    TXTEND
        ENDIF

; ---- a screen of words' own: over the hole's, past the screen's lines -------------------
; (TXVAR hands them out from TXTEND; the build stops if they pass HOLEEND.)
TXP     DEFL    TXTEND
TXVAR   MACRO   nm, sz
nm      EQU     TXP
TXP     DEFL    TXP+sz
        ENDM
        TXVAR   CNUM,CRS_PAGE*2 ; the course list's page: its courses' numbers
; ...and what else only a screen of words wants, so that the bytes past the
; picture have room for who is watching (WATCHW): the menus' and the card's
        TXVAR   MSEL,1          ; a menu's choice,
        TXVAR   MTOP,1          ;  the list's first row shown,
        TXVAR   MCNT,1          ;  how many it has,
        TXVAR   MPEND,1         ;  a page of the list asked for
        TXVAR   MTYPED,2        ; a number being typed,
        TXVAR   MTYPEDN,1       ;  its digits
        TXVAR   MVIEW,1         ; which of a screen's views is up
        TXVAR   CPAGE,1         ; the scorecard: its page,
        TXVAR   CFROM,1         ;  the page's holes, from and to,
        TXVAR   CTO,1
        TXVAR   CSENT,1         ;  we have said we have seen it
        TXVAR   CFIRST,2        ; the page of the course list held: its first place,
        TXVAR   CTOTAL,2        ;  how many courses there are,
        TXVAR   CN,1            ;  the page's records (0FFH: asked, not here yet)
        TXVAR   TALKT,TEXT_W+1  ; the commentary, NUL-ended (the play screen's copy
TXVEND  EQU     TXP             ;  is in GBSAVE: core.inc moves it over)

; ---- the state (src/proto.h's layout): ST + O_* ----------------------------------
        VAR     ST,STATE_LEN

; ---- time, paging, input ----------------------------------------------------------
        VAR     FRAMES,2        ; 60 Hz, counted by the frame interrupt
        VAR     LASTF,2         ; FRAMES when the loop last came round
        VAR     DTICK,1         ; jiffies since the loop last came round (1-8)
        VAR     CURPG,1         ; the page at 2000H
        VAR     FCHL,2          ; FARCALL's scratch
        VAR     FCTGT,2
        VAR     FCACC,1
        VAR     BANDP,2         ; the raster: the next band's entry,
        VAR     BANDTB,2        ;  a screen of words' band table,
        VAR     WORDBLK,9       ;  the registers of the words under the picture (as
                                ;  TOPBLK; the header's never change: HEADROM)
        VAR     INDIR,1         ; directions held (D_*)
        VAR     PRVDIR,1        ; last frame's (a push is an edge)
        VAR     INBTN,1         ; the trigger held
        VAR     EVBTN,1         ; it went down this frame
        VAR     EVKEY,1         ; a key went down this frame (K_*, digits)
        VAR     KRAW,1          ; last frame's key (edges)
        VAR     KNOB,1          ; the knob as read
        VAR     FLAGS,1         ; FL_*
        VAR     SHSEAT,1        ; whose shot it is: the golfer's colour
        VAR     RNDS,2          ; RAND's seed
        VAR     TESTHK,4        ; the rigs' offline scenes (src/test.c's test_hook)

; ---- text ----------------------------------------------------------------------------
        VAR     TXCOL,1         ; the expander's pair: fg*4 + bg
        VAR     TXPOS,2         ; the next glyph's magic address
        VAR     TX5,1           ; a glyph's lower five rows only (the play screen's rows)
        VAR     NUMV,1          ; NUMAT's value
        VAR     NUMD,1          ;  and a place's digit

; ---- sound (p_snd.inc, to come) ------------------------------------------------------
        VAR     SNDSH,8         ; the chip's registers 0-7, written each tick
        VAR     SNDQ,1          ; sounds queued (0FFH none): two
        VAR     SNDQ2,1
        VAR     SNDCH,4*7       ; the channels A, B, C, N
        VAR     MUSBAR,1        ; the tune: its bar (0FDH-0FFH: start, stop, off),
        VAR     MUSJ,1          ;  the jiffy in it,
        VAR     MUSREC,2        ;  its record (snd.inc's ST_*)
        VAR     WHIST,1         ; (the sound engine's spare voice)
        VAR     SNDSIL,1        ; the chip has been silenced: nothing to write

; ---- the link (p_net.inc) -------------------------------------------------------------
        VAR     NSEQ,1          ; the SEQ ACKSEQ echoes when it is done
        VAR     NLINK,1         ; NL_*
        VAR     ASEQ,1          ; our actions' count (never 0, never begun again)
NET0    EQU     RAMP            ; (from here: zeroed when a socket opens)
        VAR     NKIND,1         ; NK_*: the transaction out (0 none)
        VAR     NWAIT,1         ; frames it has been out
        VAR     NBW,2           ; bytes a STATUS said are waiting, not yet read
        VAR     TAKEN,1         ; bytes taken from the link (mod 256)
        VAR     CREDITED,1      ; and told the server
        VAR     QUIET,2         ; frames since a good frame
        VAR     QPING,2         ; the same, mod PING_EVERY
        VAR     QASK,1          ; and mod ASK_AGAIN
        VAR     DLEFT,1         ; the READ's bytes not yet decoded
        VAR     DRPOS,1         ; the reply's offset of the next one
        VAR     DCODE,1         ; the COBS block's data bytes left
        VAR     DFLAG,1         ; DF_*
        VAR     D1,1            ; the two decoded bytes held back (the sums at
        VAR     D2,1            ;  a frame's end)
        VAR     DN,1            ; how many are held (0-2)
        VAR     FIDX,1          ; the frame's byte: 0 its type, then payload + 1
        VAR     FTYPE,1
        VAR     S1,1            ; the running Fletcher sums
        VAR     S2,1
        VAR     QST,1           ; a patch run: 0-1 its offset, 2 its length, 3 its
                                ;  bytes, 4 a bad run
        VAR     QOFF,2          ; the run's offset; a frame's offset or index
        VAR     QLEN,1          ; its bytes left; a record's place
        VAR     GSKIP,1         ; SK_*: the frame's bytes are not taken
        VAR     FA,1            ; a frame's first fields (FA, FB: a 16-bit count)
        VAR     FB,1
        VAR     FC,1
        VAR     ROOMN,1         ; T frames: the count (0FFH: none yet)
        VAR     ROOMHAVE,1      ;  and the records in (a bit each)
NET1    EQU     RAMP            ; (from here: zeroed at HELLO too)
        VAR     NEVT,1          ; EV_*: what this frame's step brought
        VAR     NERR,1          ; an E frame's code
        VAR     TXF,1           ; TX_*: frames of ours that are due
        VAR     TXF2,1
        VAR     RHOLD,1         ; b0-6 frames to the next RESYNC, b7 one owed
        VAR     ACKED,1         ; the last action a commit answered
        VAR     AQN,1           ; actions waiting to go
        VAR     AQ,ACT_MAX*ACT_Q ;  each its length, seq, act, 6 args
        VAR     SEGSID,1        ; the script's segment: its shot, its number,
        VAR     SEGNO,1         ;  its flags; SEGRDY: whole, to be played;
        VAR     SEGFLG,1        ;  SEGLEN: its bytes so far
        VAR     SEGRDY,1
        VAR     SEGLEN,1
        VAR     DOWED,1         ; our D unanswered; QD: its frames (ASK_AGAIN)
        VAR     QD,1
        VAR     DSID,1          ;  and what it said
        VAR     DSEG,1
        VAR     SCOFF,2         ; the scene's bytes so far
        VAR     NVSV,1          ; the scene last begun on the link (taken or not)
        VAR     VWANT,1         ; the picture was asked for again
        VAR     NBAD,1          ; the rigs': bad frames
NET2    EQU     RAMP
        VAR     MYNAME,NAME_LEN+1 ; ASCII, NUL-padded (then SRVTBL: p_boot.inc AKLOAD)
        VAR     SRVTBL,ROOM_LEN+1 ; the room's id
        VAR     MYSEAT,1        ; NONE: watching
        VAR     WFLG,1          ; WF_*
        VAR     WATCHW,TEXT_W*6/8 ; who is watching: six bits a letter (ASCII - 20H)
ROOMS   EQU     ST              ; the rooms' records lie where the state will be

; ---- the screens (main.inc, p_boot.inc) ------------------------------------------------
        VAR     SHOWN,1         ; the room's screen (S_*)
        VAR     SHPHASE,1       ;  and the phase it was made for
        VAR     CATOK,1         ; the CATALOG's sum was looked at
        VAR     JOINT,2         ; frames waited for the first STATE
        VAR     MSGID,1         ; the boot page's message (M_*)
        VAR     RCOUNT,1        ; a countdown (frames)
        VAR     AARG,6          ; an action's arguments (ACTQ)

; ---- the hole (p_play.inc) --------------------------------------------------------------
        VAR     PMODE,1         ; P_*
        VAR     PLACED,1        ; the scene the things are placed on
        VAR     CARDUP,1        ; the scorecard is over the hole
        VAR     WANTMAP,1
        VAR     CLUB,1
        VAR     SHOTKEY,1       ; the turn our aim was begun for
        VAR     PKEY,1
        VAR     WAITSV,1        ; no swing until a scene other than this one is here
        VAR     TURNT,1
        VAR     HELD,1
        VAR     AIM,2           ; quarter pixels
        VAR     AIMSENT,2
        VAR     AIMT,1
        VAR     KNOB0,1         ; the knob when the aim last took it
        VAR     LEVEL,1         ; the power taken, per cent
        VAR     BARDIR,1
        VAR     FALLT,1
        VAR     FALLN,1
        VAR     BARP,2          ; the gauge's height, rows 8.8
        VAR     HUDN,1          ; the message last shown,
        VAR     MSGTM,1         ;  its frames left on the row of words (4 a count)
        VAR     HSUM,4          ; the header and the row of words: each one's sum as drawn
        VAR     POSED,1         ; the golfer's pose as drawn,
        VAR     POSEDS,1        ;  and for whom
        VAR     VWAIT,1
        VAR     SPC,1           ; the script: where we are in it
        VAR     PLAYING,1
        VAR     NFLY,1
        VAR     SCWAIT,1
        VAR     SIZE,1
        VAR     SWINGT,1
        VAR     BXI,2           ; the ball: x (pixels), its fraction,
        VAR     BXF,1
        VAR     BYF,2           ;  y (8.8),
        VAR     VX,2            ;  and their speeds
        VAR     VY,2
        VAR     PLAUTO,1        ; (the rigs: the shots played for us; 2: the cards passed too)

; ---- scratch: never two users at once ------------------------------------------------
        VAR     WORK,42
        VAR     TMP0,1
        VAR     TMP1,1
RAMEND  EQU     RAMP
