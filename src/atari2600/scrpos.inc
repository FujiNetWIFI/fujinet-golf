; scrpos.inc -- where things are on the screens of words (rows 0-13,
; columns 0-35): what the decoder writes as it arrives, what the screens'
; banks write from the bytes kept. EQUATES ONLY.
ROOMR0  EQU     3               ; the room list: its first room's row
ROOMNC  EQU     2               ;   a room's name (12),
ROOMSC  EQU     16              ;   people seated, "OF", seats,
ROOMOC  EQU     18
ROOMTC  EQU     21
ROOMPC  EQU     24              ;   what it is doing
ROOMMAX EQU     8               ; rooms a screen
CONNR   EQU     7               ; joining: the room's id
CONNC   EQU     14
WAITIDC EQU     20              ; the waiting room: the room's id, on row 0
CRSR    EQU     2               ;   the course's name
CRSC    EQU     1
AUTHR   EQU     3               ;   its author, its holes, its par
AUTHC   EQU     4
HOLESC  EQU     14
CPARC   EQU     29
SEATR0  EQU     5               ;   the first seat's row
SEATNC  EQU     3               ;   a seat's name
WAITHR  EQU     13              ;   what the button does
WAITWR  EQU     1               ;   who is watching,
WAITYR  EQU     4               ;   whether we do
SETR0   EQU     2               ; the settings: the course's row, then a row a setting
SETNUMC EQU     9               ;   the course's number,
SETCRSC EQU     15              ;   its name
SETLABC EQU     2               ;   a setting's label,
SETVALC EQU     14              ;   its value
SETHR   EQU     12              ;   two rows of help
CARDCRC EQU     1               ; the scorecard: the course's name, on row 0
CARDATC EQU     19              ;   how far the round is
CARDHR  EQU     2               ;   the holes' numbers,
CARDPR  EQU     3               ;   their pars
CARDR0  EQU     4               ;   the first seat's row
CARDNC  EQU     0               ;   a seat's name,
CARDSC  EQU     10              ;   its first hole's strokes (two columns a hole,
                                ;   the first an even one: a 1 before a digit is
                                ;   the client's thin one, a glyph over the pair),
CARDTC  EQU     29              ;   its score against par
CARDPER EQU     9               ; holes a page
CARDHLP EQU     12              ;   two rows of help
KNAMER  EQU     2               ; the keyboard: the name's row and column,
KNAMEC  EQU     14
KROWR0  EQU     4               ;   the first row of keys (a row every two)
MSGR1   EQU     5               ; a message's two rows
MSGR2   EQU     7
