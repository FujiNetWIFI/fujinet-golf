' ===========================================================================
' memory.bas -- the cartridge RAM map, the colours, and the variables and
' helpers every file shares. IntyBASIC is single-pass: a CONST, DIM or
' DEF FN comes before its first use, so this file is included first.
'
' IntyBASIC has about 220 8-bit and 50 16-bit variables and a small stack
' shared with the frame handler. Everything tabular lives in the FujiNet
' cartridge's RAM, $8000-$9BFF, asked for 16 bits wide (fujinet.bas): a
' byte of a document is a word here (its upper bits 0), the catalog two
' bytes a word. PEEK/POKE from BASIC, the assembly directly. A console
' reset leaves it as it was (and CONFIG ran in it first): boot clears it.
' (After FujiBarrage's src/intv/memory.bas.)
' ===========================================================================

    ' ---- cartridge RAM (16-bit words) ------------------------------------------
    CONST ST       = $8000      ' 363: the state (STATE_LEN), patched as it comes
    CONST NBUF     = $8170      ' 136: the frame decoded (type, payload, sums),
    CONST NBUF_END = $81F8      ' and 256 words of slack after, for a garbled one
    CONST TXQ      = $82F8      ' 64: encoded frames waiting to go out
    CONST RAWB     = $8338      ' 40: a frame being encoded: type, payload
    CONST ROOMS    = $8360      ' 192: the room list, ROOM_REC a room
    CONST AKBUF    = $8420      ' 72: an AppKey read or written
    CONST MYNAME   = $8468      ' 9: our name, 0 ended
    CONST SRVTBL   = $8471      ' 9: the room, 0 ended
    CONST SRVHOST  = $847A      ' 64: the server's host, 0 ended
    CONST STXT     = $84BA      ' 48: text built for the screen, 0 ended
    CONST CATALOG  = $84EA      ' 384: the catalog, two bytes a word (CAT_MAX bytes)
    CONST CAT_MAX  = 768
    CONST CATIDX   = $866A      ' 16: where its lists start, and each setting (cat.bas)
    CONST SCRIPT   = $8680      ' 512: a script segment, a byte a word
    CONST SCRIPT_BUF = 512
    CONST COURSES  = $8880      ' 224: a page of the course list, COURSE_REC a course
    CONST COURSE_PAGE = 8
    CONST PICW     = $8960      ' 200: the picture's display words as decoded (view.asm), kept
    CONST VHDR     = $8A28      ' 17: the scene's header (SN_*)
    CONST PATS     = $8A40      ' 160: its patterns, two rows a word (the pool's cards as loaded)
    CONST GRQ      = $8AE0      ' 24: GRAM loads waiting: 8 of (first card, cards, where)
    CONST GRQ_H    = $8AF8      ' ...the next the frame handler takes, and where the next goes
    CONST GRQ_T    = $8AF9
    CONST PINC     = $8B00      ' 16: the pin's cards: the flag, the gauge's mark, the pole's two
    CONST GAUGEC   = $8B10      ' 40: the gauge's ten cards
    CONST VW_ST    = $8B38      ' the decoder: 0 the header, 1 the count, 2 the patterns, 3 the cells, 4 whole,
    CONST VW_GOT   = $8B39      ' its bytes of that so far,
    CONST VW_CNT   = $8B3A      ' the scene's patterns,
    CONST VW_CELL  = $8B3B      ' cells decoded,
    CONST VW_RUN   = $8B3C      ' a run of cells: how many, and their pattern
    CONST VW_CARD  = $8B3D
    CONST PIN_X    = $8B40      ' the pin's MOBs, shown once its cards are in GRAM: X, the pole's Y, the flag's
    CONST PIN_Y    = $8B41
    CONST PIN_F    = $8B42
    CONST HUDB     = $8B48      ' 20: a row of the hole's words being made (play.bas), put on the screen whole
    CONST TALKB    = $8B60      ' 24: the server's words, 0 ended: the commentary,
    CONST WATCHB   = $8B80      ' 24: and who is watching
    CONST TEXT_W   = 20         ' letters in a row of them (HELLO)
    CONST NV_RXP   = $9B00      ' the link's (nstrans.bas, DECODE): the bytes read and not decoded,
    CONST NV_RXE   = $9B01
    CONST NV_DECP  = $9B02      ' the frame being decoded, where this pass stops,
    CONST NV_DECE  = $9B03
    CONST NV_S1    = $9B04      ' its sums
    CONST NV_S2    = $9B05
    CONST SX_P0    = $9B06      ' sfx.asm's: each channel's next step (B, C),
    CONST SX_P1    = $9B07
    CONST SX_N0    = $9B08      ' the jiffies left of its step,
    CONST SX_N1    = $9B09
    CONST SX_NZ    = $9B0A      ' its noise (bit 0 B, bit 1 C), the noise's period
    CONST SX_NP    = $9B0B
    CONST NV_CFIRST = $9B0C     ' the course list: the page held's first, and how many the server has
    CONST NV_CTOTAL = $9B0D
    CONST SC_VX    = $9B0E      ' the script's ball: what a frame adds to its x, its y, its shadow's y (8.8)
    CONST SC_VY    = $9B0F
    CONST KB_SCN   = $9B10      ' 8: the ECS keyboard's lines as last scanned (io.asm: six of them),
    CONST KB_STB   = $9B18      ' 8: and as believed (two scans alike)
    CONST SC_VS    = $9B20
    CONST RAM_END  = $9BF0      ' (boot clears up to here)
    CONST TEST_HOOK = $9BF0     ' 16: the rigs' (input.bas, test.bas)

    ' ---- the picture -------------------------------------------------------------
    CONST VIEW_W   = 160
    CONST VIEW_H   = 80
    CONST VIEW_PAR = 54         ' a pixel's width / height, 64ths: a colour clock by two scanlines
    CONST VIEW_CARDS = 40       ' GRAM's cards a picture may load (gen/intv/tab.bas says where)

    ' ---- Intellivision colours ----------------------------------------------
    CONST STIC_BLACK    = 0
    CONST STIC_BLUE     = 1
    CONST STIC_RED      = 2
    CONST STIC_TAN      = 3
    CONST STIC_DKGREEN  = 4
    CONST STIC_GREEN    = 5
    CONST STIC_YELLOW   = 6
    CONST STIC_WHITE    = 7
    CONST STIC_GREY     = 8
    CONST STIC_CYAN     = 9
    CONST STIC_ORANGE   = 10
    CONST STIC_BROWN    = 11
    CONST STIC_PINK     = 12
    CONST STIC_LTBLUE   = 13
    CONST STIC_YELGREEN = 14
    CONST STIC_PURPLE   = 15

    ' A card's colours in foreground/background mode: foreground 0-7, any
    ' background (bit 13 is background bit 2, bit 12 bit 3: stic.txt).
    DEF FN fgbg(fore, back) = ((fore) + ((back) AND 3) * $200 + ((back) AND 4) * $800 + ((back) AND 8) * $200)
    ' A cartridge RAM byte (and a mailbox one: their upper bits aren't 0).
    DEF FN rb(adr) = (PEEK(adr) AND 255)
    ' The state's 16 bits at an offset
    DEF FN st16(off) = (rb(ST + (off)) + rb(ST + (off) + 1) * 256)

    CONST NONE = 255

    ' shared between files (IntyBASIC is single-pass: declared before any use)
    DIM my_seat, pr_ret
    DIM watching                ' going into the room, or back into it, to watch
    DIM net_said                ' words came: bit 0 the commentary, bit 1 who is watching
    DIM cat_ok                  ' the catalog is whole and its lists found (cat.bas)
    DIM offline                 ' a test scene: no link (no polls, no D)
    DIM test_req                ' ...the one a rig asked for at start-up (0: none)
    DIM #srv_port

    ' Main-loop scratch (never the frame handler's)
    DIM idx, jdx, kdx, cnt, chr, row, tmp, val, sdx
    DIM #adr, #val, #wrd
    UNSIGNED #val, #wrd
