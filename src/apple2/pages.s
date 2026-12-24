;
; pages.s -- hi-res page 1, the picture, in main RAM ($2000-$3FFF): zeros
; in the file, which the loader skips (tools/a2loader). Double hi-res has
; the auxiliary memory's $2000-$3FFF as well.
;
        .segment "HGRPAGE"
        .res    $2000
