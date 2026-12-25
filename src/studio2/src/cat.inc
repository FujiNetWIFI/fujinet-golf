; cat.inc -- the CATALOG (docs/PROTOCOL.md, src/cat.c), as K frames brought it
; into CATBUF: its five lists found once it is whole.
;
;   version; clubs: n, carry16 and a name each; lies: n names; tiers: n names;
;   settings: n, a label, a count and that many names each; messages: n names.
;   A name is its length, then its letters.

CL_CLUBS EQU    0               ; CATIDX: a list's address, big-endian
CL_LIES EQU     2
CL_SETS EQU     6
CL_MSGS EQU     8

; cat_check: the catalog indexed once it is whole (CATOK).
        RFIT    58
cat_check:
        GETV    CATOK
        BNZ     cck9
        GETS    O_CAT_LEN               ; its length said, and all of it here
        STR     R2
        GETV    CATN
        XOR
        BNZ     cck9
        GETS    O_CAT_LEN+1
        STR     R2
        GETV    CATN+1
        XOR
        BNZ     cck9
        GETV    CATN
        BNZ     cck1
        GETV    CATN+1
        BZ      cck9
cck1:   FCALL   cat_index
        SETV    CATOK, 1
cck9:   FRET

; cat_index: the walk, each list's address poked as it is met.
        RFIT    117
cat_index:
        POKEAT  CATIDX
        LDR     R8, CATBUF+1
        FCALL   cat_mark                ; the clubs
        LDA     R8
        PLO     R9
cix1:   GLO     R9
        BZ      cix2
        DEC     R9
        INC     R8
        INC     R8
        LDA     R8
        FCALL   cat_skip
        BR      cix1
cix2:   FCALL   cat_mark                ; the lies
        LDA     R8
        FCALL   cat_names
        FCALL   cat_mark                ; the tiers
        LDA     R8
        FCALL   cat_names
        FCALL   cat_mark                ; the settings
        LDA     R8
        PLO     R9
cix3:   GLO     R9
        BZ      cix4
        DEC     R9
        LDA     R8
        FCALL   cat_skip
        LDA     R8
        FCALL   cat_names
        BR      cix3
cix4:   FCALL   cat_mark                ; the messages
        PKEND
        FRET

cat_mark:
        GHI     R8
        PKD
        GLO     R8
        PKD
        FRET

; cat_skip: R8 += D. Keeps R9, RC, the poke stream.
cat_skip:
        STR     R2
        GLO     R8
        ADD
        PLO     R8
        GHI     R8
        ADCI    0
        PHI     R8
        FRET

; cat_names: past D names at R8. Clobbers RC.
        RFIT    25
cat_names:
        PLO     RC
cna1:   GLO     RC
        BZ      cna9
        DEC     RC
        LDA     R8
        FCALL   cat_skip
        BR      cna1
cna9:   FRET

; cat_list: R8 = list D's address (on its count).
cat_list:
        ADI     LO(CATIDX)
        PLO     RB
        LDI     HI(CATIDX)
        ADCI    0
        PHI     RB
        LDA     RB
        PHI     R8
        LDN     RB
        PLO     R8
        FRET

; cat_nth: R8 on a list's count: on its name R9.0; one past the last is the
;   first.
        RFIT    13
cat_nth:
        LDA     R8
        STR     R2
        GLO     R9
        SM
        BNF     cnt1
        LDI     0
        PLO     R9
cnt1:   GLO     R9
        FJMP    cat_names

; cat_club: R8 = club D's record: carry16, its name.
        RFIT    27
cat_club:
        PLO     R9
        LDI     CL_CLUBS
        FCALL   cat_list
        INC     R8
ccb1:   GLO     R9
        BZ      ccb9
        DEC     R9
        INC     R8
        INC     R8
        LDA     R8
        FCALL   cat_skip
        BR      ccb1
ccb9:   FRET

; cat_clubs: D = how many clubs.
cat_clubs:
        LDI     CL_CLUBS
        FCALL   cat_list
        LDN     R8
        FRET

; cat_set: R8 = setting D's label. cat_vals: past it, on its count.
        RFIT    29
cat_set:
        PLO     R9
        LDI     CL_SETS
        FCALL   cat_list
        INC     R8
cst1:   GLO     R9
        BZ      cst9
        DEC     R9
        LDA     R8
        FCALL   cat_skip
        LDA     R8
        FCALL   cat_names
        BR      cst1
cst9:   FRET
cat_vals:
        FCALL   cat_set
        LDA     R8
        FJMP    cat_skip
