;
; vbi.s -- the VBI and the DLI, on the 5200 and the 800.
;
; On the 5200 the crt0's VBI copies the colour shadows to GTIA (the
; masthead's first band at the top of the frame), then jumps through VVBLKD
; to vbi here.
;
; On the 800 vbi is the immediate VBI (VVBLKI): the deferred one is skipped
; while SIO has CRITIC set, and the ticker scrolls, blinks and chimes
; through network calls too. It runs first in the vertical blank and leaves
; through SYSVBV with CRITIC set, so the OS's stage 2 never runs: run late,
; that copies SDLSTL to ANTIC wherever the beam is and the display list
; starts over mid-screen (fujinet-fujiblast hit it). vbi does what of stage
; 2 the ticker needs: band 0's colours into GTIA every frame, and the key
; debounce (KEYDEL).
;
; vbi:
;
;   - swaps the masthead when main asks (mast_req): the display list's
;     masthead lines point at the other buffer, with the DLI bits for its
;     bands, and the band colours come from its feed's table (mast.s);
;   - fine scrolls: while scroll_req is set, VSCROL goes up a line a frame;
;     at 8 it goes back to 0 and the rows move up one (scr_top + 1, the
;     LMS pointers rewritten, the row now scrolling in cleared);
;   - rebuilds the DLI colour list when the rows or the masthead changed;
;   - blinks the cursor at cur_col on the bottom row while blink_en is set;
;   - plays the new-post chime on channel 2;
;   - keeps ATRACT at 0, so attract mode never shifts the colours.
;
; VSCROL and the display list are only written here, in vertical blank.
;
; The DLI walks the colour list, one entry per interrupt in display-list
; order: the masthead's bands after the first, then a row's colours on each
; mode-6 line for the row under it. A row's colours are its feed's
; (ring_pal, set by scr.c as the row comes in), so a post keeps its feed's
; colours as it scrolls up under another feed's masthead.
;
; The 5200 BIOS's NMI handler pushes nothing; both handlers save what they
; use (the crt0's VBI has already pushed A, X and Y before VVBLKD, and vbi
; pulls them, as the crt0's own vbi_exit would). The 800 OS's pushes A, X
; and Y before VVBLKI, and SYSVBV's exit pulls them.
;

        .include        "screen.inc"

        .export         _vbi_install, _snd_chime
        .export         _scr_top, _scroll_req, _blink_en, _blink_ph, _cur_col
        .export         _frames, _mast_req, _pend_f, _ring_pal, _vis_dirty
        .import         set_lms, wait_frame, mast_dl, _row_lo, _row_hi
        .import         _mast_shown, mast_lo, mast_hi, band_line, band_dlis
        .import         mast_band_lo, mast_band_hi
        .import         pal_bk, pal_t, pal_w, pal_b, pal_c

CURSOR   = $3C | $C0            ; '\' (a solid block in the RAM font), COLPF3
DLI_MAX  = BANDS_MAX - 1 + RING_ROWS

        .zeropage
vptr:   .res    2               ; the VBI's own pointer

        .bss
_scr_top:       .res    1       ; the ring row shown first
_scroll_req:    .res    1       ; set by main, cleared when a row is in
_blink_en:      .res    1
_blink_ph:      .res    1       ; 1: the block is showing
_cur_col:       .res    1       ; the cursor's column on the bottom row
_frames:        .res    2
_mast_req:      .res    1       ; set by main: flip to the other masthead
_pend_f:        .res    1       ; and its feed
_ring_pal:      .res    RING_ROWS       ; each ring row's feed
_vis_dirty:     .res    1       ; the DLI colour list needs rebuilding
vscroll:        .res    1
dli_idx:        .res    1
dli_end:        .res    1
chime_pos:      .res    1       ; offset into chime, $FF when quiet
ytmp:           .res    1
; the masthead's band colours, band 0 first
mb_bk:          .res    BANDS_MAX
mb_p0:          .res    BANDS_MAX
mb_p1:          .res    BANDS_MAX
mb_p2:          .res    BANDS_MAX
; the DLI colour list
dli_bk:         .res    DLI_MAX
dli_p0:         .res    DLI_MAX
dli_p1:         .res    DLI_MAX
dli_p2:         .res    DLI_MAX
dli_p3:         .res    DLI_MAX

        .rodata

; The chime: AUDF2, AUDC2 a frame, 0 ends it. Pure tones (AUDC $A0 + the
; volume); AUDF for the 64 kHz clock, f = 63921 / (2 * (AUDF + 1)).
N_A5    = 35                    ; 888 Hz
N_E6    = 23                    ; 1332 Hz
chime:
        .byte   N_A5, $A5, N_A5, $A5, N_A5, $A4, N_A5, $A3, N_A5, $A2
        .byte   N_E6, $A5, N_E6, $A5, N_E6, $A4, N_E6, $A4, N_E6, $A3
        .byte   N_E6, $A3, N_E6, $A2, N_E6, $A2, N_E6, $A1, N_E6, $A1
        .byte   0

        .code

; ----------------------------------------------------------------------
; void vbi_install (void);
;
; The DLI and VBI vectors. Both change just after a VBI, so neither is
; followed half-written. The first masthead comes with scr_feed().
; ----------------------------------------------------------------------

_vbi_install:
        lda     #0
        sta     vscroll
        sta     _scroll_req
        sta     _blink_en
        sta     _cur_col
        sta     dli_idx
        sta     _mast_req
        ldx     #RING_ROWS - 1
:       sta     _ring_pal,x
        dex
        bpl     :-
        ldx     #4
:       sta     COLOR0,x                ; black until the first masthead
        dex
        bpl     :-
        lda     #1
        sta     _vis_dirty
        lda     #$FF
        sta     chime_pos
        jsr     wait_frame
.ifdef __ATARI5200__
        lda     #<dli
        sta     VDSLST
        lda     #>dli
        sta     VDSLST+1
        lda     #<vbi
        sta     VVBLKD
        lda     #>vbi
        sta     VVBLKD+1
.else
        lda     #$40                    ; VBI only while the vectors move
        sta     NMIEN
        lda     #<dli
        sta     VDSLST
        lda     #>dli
        sta     VDSLST+1
        ldy     #<vbi
        ldx     #>vbi
        lda     #6                      ; the immediate VBI's vector
        jsr     SETVBV
        lda     #$C0                    ; DLI + VBI
        sta     NMIEN
.endif
        rts

; ----------------------------------------------------------------------
; void snd_chime (void);
; ----------------------------------------------------------------------

_snd_chime:
        lda     #0
        sta     chime_pos
        rts

; ----------------------------------------------------------------------

dli:
        pha
        txa
        pha
        tya
        pha
        ldx     dli_idx
        inc     dli_idx
        ldy     dli_p0,x
        lda     dli_bk,x
        sta     WSYNC
        sta     COLBK
        sty     COLPF0
        lda     dli_p1,x
        sta     COLPF1
        lda     dli_p2,x
        sta     COLPF2
        lda     dli_p3,x
        sta     COLPF3
        pla
        tay
        pla
        tax
        pla
        rti

vbi:
.ifndef __ATARI5200__
        ; band 0 at the top of the frame, first thing (no stage 2 copies
        ; the shadows), and stage 2's key debounce
        lda     mb_bk
        sta     COLBK
        lda     mb_p0
        sta     COLPF0
        lda     mb_p1
        sta     COLPF1
        lda     mb_p2
        sta     COLPF2
        lda     KEYDEL
        beq     :+
        dec     KEYDEL
:
.endif
        lda     #0
        sta     ATRACT
        sta     dli_idx
        inc     _frames
        bne     :+
        inc     _frames+1
:
        ; ---- masthead swap
        lda     _mast_req
        bne     :+
        jmp     @scroll
:       ldx     _pend_f
        lda     mast_band_lo,x
        sta     vptr
        lda     mast_band_hi,x
        sta     vptr+1
        ldy     #0
        lda     (vptr),y                ; bands
        sec
        sbc     #1
        sta     band_dlis
        tax                             ; their start lines
        beq     @cols
:       iny
        lda     (vptr),y
        sta     band_line-1,y
        dex
        bne     :-
@cols:  ldx     #0                      ; then BK, PF0, PF1, PF2 a band
:       iny
        lda     (vptr),y
        sta     mb_bk,x
        iny
        lda     (vptr),y
        sta     mb_p0,x
        iny
        lda     (vptr),y
        sta     mb_p1,x
        iny
        lda     (vptr),y
        sta     mb_p2,x
        inx
        cpx     band_dlis
        bcc     :-
        beq     :-
        ; the other buffer
        lda     _mast_shown
        eor     #1
        sta     _mast_shown
        beq     :+
        lda     #<MAST_B
        sta     mast_lo
        lda     #>MAST_B
        sta     mast_hi
        jmp     @dl
:       lda     #<MAST_A
        sta     mast_lo
        lda     #>MAST_A
        sta     mast_hi
@dl:    jsr     mast_dl
        ; band 0 at the top of the frame: the shadows for the frames to
        ; come, the chips for this one
        lda     mb_bk
        sta     COLOR0+4
        sta     COLBK
        lda     mb_p0
        sta     COLOR0
        sta     COLPF0
        lda     mb_p1
        sta     COLOR0+1
        sta     COLPF1
        lda     mb_p2
        sta     COLOR0+2
        sta     COLPF2
        lda     #0
        sta     _mast_req
        lda     #1
        sta     _vis_dirty

        ; ---- scroll
@scroll:
        lda     _scroll_req
        beq     @vs
        inc     vscroll
        lda     vscroll
        cmp     #8
        bcc     @vs
        lda     #0
        sta     vscroll
        ldx     _scr_top
        inx
        cpx     #RING_ROWS
        bcc     :+
        ldx     #0
:       stx     _scr_top
        jsr     set_lms
        ; the row now scrolling in, (scr_top - 1) mod RING_ROWS: blank it
        lda     _scr_top
        sec
        sbc     #1
        bcs     :+
        adc     #RING_ROWS              ; carry clear: -1 + RING_ROWS
:       tax
        lda     _row_lo,x
        sta     vptr
        lda     _row_hi,x
        sta     vptr+1
        lda     #0
        ldy     #COLS - 1
:       sta     (vptr),y
        dey
        bpl     :-
        sta     _scroll_req
        ; and give it the colours of the row above, the bottom one: they
        ; also fill the screen under the rows
        txa
        tay
        dey
        bpl     :+
        ldy     #RING_ROWS - 1
:       lda     _ring_pal,y
        sta     _ring_pal,x
        lda     #1
        sta     _vis_dirty
@vs:    lda     vscroll
        sta     VSCROL

        ; ---- the DLI colour list: bands 1.., then rows 0..RING_ROWS-1
        lda     _vis_dirty
        beq     @cursor
        ldx     #0
@band:  cpx     band_dlis
        bcs     @rows
        lda     mb_bk+1,x
        sta     dli_bk,x
        lda     mb_p0+1,x
        sta     dli_p0,x
        lda     mb_p1+1,x
        sta     dli_p1,x
        lda     mb_p2+1,x
        sta     dli_p2,x
        lda     #0
        sta     dli_p3,x
        inx
        bne     @band
@rows:  txa
        clc
        adc     #RING_ROWS
        sta     dli_end
        ldy     _scr_top
@row:   lda     _ring_pal,y
        sty     ytmp
        tay
        lda     pal_bk,y
        sta     dli_bk,x
        lda     pal_t,y
        sta     dli_p0,x
        lda     pal_w,y
        sta     dli_p1,x
        lda     pal_b,y
        sta     dli_p2,x
        lda     pal_c,y
        sta     dli_p3,x
        ldy     ytmp
        iny
        cpy     #RING_ROWS
        bcc     :+
        ldy     #0
:       inx
        cpx     dli_end
        bcc     @row
        lda     #0
        sta     _vis_dirty

        ; ---- cursor: the bottom row is (scr_top - 2) mod RING_ROWS
@cursor:
        lda     _blink_en
        beq     @snd
        lda     _frames
        and     #15
        bne     @snd
        ldy     _cur_col
        cpy     #COLS
        bcs     @snd
        lda     _scr_top
        sec
        sbc     #2
        bcs     :+
        adc     #RING_ROWS
:       tax
        lda     _row_lo,x
        sta     vptr
        lda     _row_hi,x
        sta     vptr+1
        lda     _blink_ph
        eor     #1
        sta     _blink_ph
        beq     :+
        lda     #CURSOR
:       sta     (vptr),y                ; the block, or 0: a space

        ; ---- chime
@snd:   ldx     chime_pos
        bmi     @exit
        lda     chime,x
        beq     @stop
        sta     AUDF2
        lda     chime+1,x
        sta     AUDC2
        inx
        inx
        stx     chime_pos
        jmp     @exit
@stop:  sta     AUDC2
        lda     #$FF
        sta     chime_pos
@exit:
.ifdef __ATARI5200__
        pla                             ; what the crt0's VBI pushed
        tay
        pla
        tax
        pla
        rti
.else
        lda     #1                      ; no stage 2 (above)
        sta     CRITIC
        jmp     SYSVBV                  ; stage 1: RTCLOK, SIO's timer; out
.endif
