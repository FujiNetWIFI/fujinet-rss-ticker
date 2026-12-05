;
; pages.s -- HGR page 1, the screen, in main RAM ($2000-$3FFF): zeros in
; the file, which the loader skips (tools/apple2/loader.s).
;
        .segment "HGRPAGE"
        .res    $2000
