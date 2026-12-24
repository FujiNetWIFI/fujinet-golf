; cat.asm -- the CATALOG (src/cat.c's part): the clubs, the lies, the bots'
; tiers, the settings and the messages, in this ROM (gen/coleco/cat.inc: a
; name is its length, then its letters). A name asked for goes onto the row
; being made (util.asm lb_*).

; cn_skip: HL past B names. Clobbers A, DE.
cn_skip:
        ld      a,b
        or      a
        ret     z
cs_1:   ld      e,(hl)
        ld      d,0
        inc     hl
        add     hl,de
        djnz    cs_1
        ret

; cn_emit: the name at HL onto the row.
cn_emit:
        ld      b,(hl)
        inc     hl
        ld      a,b
        or      a
        ret     z
        ex      de,hl
        jp      lb_strn

; cn_nth: name A of the list at HL (its count first) onto the row; nothing
; if there is no such name.
cn_nth: cp      (hl)
        ret     nc
        inc     hl
        ld      b,a
        call    cn_skip
        jr      cn_emit

cat_lie:
        ld      hl,catalog+AT_LIES
        jr      cn_nth
cat_tier:
        ld      hl,catalog+AT_TIERS
        jr      cn_nth
cat_msg:
        ld      hl,catalog+AT_MSGS
        jr      cn_nth

; cat_nclubs: how many clubs, in A.
cat_nclubs:
        ld      a,(catalog+AT_CLUBS)
        ret

; club_at: HL = club A's entry (its carry16, then its name). Clobbers A, B, DE.
club_at:
        ld      hl,catalog+AT_CLUBS+1
        or      a
        ret     z
        ld      b,a
ca_1:   inc     hl
        inc     hl
        ld      e,(hl)
        ld      d,0
        inc     hl
        add     hl,de
        djnz    ca_1
        ret

; cat_carry: club A's carry (yards at full power) in HL; 0 if there is none.
cat_carry:
        ld      hl,catalog+AT_CLUBS
        cp      (hl)
        ld      hl,0
        ret     nc
        call    club_at
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a
        ret

; cat_club: club A's name onto the row.
cat_club:
        ld      hl,catalog+AT_CLUBS
        cp      (hl)
        ret     nc
        call    club_at
        inc     hl
        inc     hl
        jr      cn_emit

; set_at: HL = setting A's entry (its label, its count, its choices).
set_at: ld      hl,catalog+AT_SETS+1
        or      a
        ret     z
        ld      c,a
sa_1:   ld      e,(hl)                  ; past the label
        ld      d,0
        inc     hl
        add     hl,de
        ld      b,(hl)                  ; ...and its choices
        inc     hl
        call    cn_skip
        dec     c
        jr      nz,sa_1
        ret

; cat_label: setting A's label onto the row.
cat_label:
        cp      N_SETTINGS
        ret     nc
        call    set_at
        jp      cn_emit

; cat_count: how many choices setting A has, in A.
cat_count:
        call    set_at
        ld      e,(hl)
        ld      d,0
        inc     hl
        add     hl,de
        ld      a,(hl)
        ret

; cat_value: setting A's choice C onto the row.
cat_value:
        cp      N_SETTINGS
        ret     nc
        push    bc
        call    set_at
        pop     bc
        ld      e,(hl)
        ld      d,0
        inc     hl
        add     hl,de                   ; its choices: the count, then the names
        ld      a,c
        jp      cn_nth
