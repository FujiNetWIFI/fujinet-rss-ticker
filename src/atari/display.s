;
; display.s -- the display list, the row ring and the masthead buffers.
;
; The display list, built in RAM by dl_init():
;
;   3 x $70           24 blank lines
;   masthead          MAST_LINES lines of ANTIC mode E from masthead buffer A
;                     or B; a DLI on the line above each colour band, and on
;                     the last line (mast_dl() writes these per masthead)
;   $00               one blank line, where the last DLI loads row 0's
;                     colours
;   ROWS x $E6        mode 6, LMS, VSCROL, DLI: the visible rows; each DLI
;                     loads the next row's colours
;   $46               mode 6, LMS: the row scrolling in; it ends the
;                     vertical scroll region, so the region is always
;                     ROWS * 8 + 1 lines tall
;   $41               wait for VBL, start over
;
; Every mode-6 line has its own LMS, so a coarse scroll rewrites the
; pointers (set_lms) instead of moving the text. Row k shows ring row
; (scr_top + k) mod RING_ROWS. Only the VBI moves scr_top and rewrites the
; display list (vbi.s).
;
; A masthead swap: main unpacks the next feed's masthead into the buffer not
; on screen (mast_unpack) and asks the VBI to flip to it. ANTIC never shows
; half a masthead, and never fetches from the cart's mailbox ($B000-$B7FF):
; everything it reads is in RAM.
;

        .include        "screen.inc"

        .export         _dl_init, _dl_show, set_lms, wait_frame, mast_dl
        .export         _mast_unpack
        .export         _row_lo, _row_hi
        .export         _mast_shown, mast_lo, mast_hi, band_line, band_dlis
        .import         _scr_top, mast_rle_lo, mast_rle_hi
        .importzp       ptr1, ptr2, ptr3

        .assert (DLRAM & $FC00) = ((DLRAM + DL_LEN - 1) & $FC00), error, "display list crosses 1K"
        .assert (MAST_A & $F000) = ((MAST_A + MAST_BYTES - 1) & $F000), error, "masthead A crosses 4K"
        .assert (MAST_B & $F000) = ((MAST_B + MAST_BYTES - 1) & $F000), error, "masthead B crosses 4K"
        .assert MAST_A + MAST_BYTES <= MAST_B, error, "mastheads overlap"
        .assert (FONT_RAM & $01FF) = 0, error, "font not 512-aligned"
        .assert RING + RING_ROWS * COLS <= DLRAM, error, "ring runs into the display list"

        .bss
_mast_shown:    .res    1       ; 0: buffer A is on screen; 1: B
mast_lo:        .res    1       ; the buffer on screen
mast_hi:        .res    1
band_dlis:      .res    1       ; band starts (colour bands - 1)
band_line:      .res    BANDS_MAX - 1   ; the line each starts on
dl_tmp:         .res    1

        .rodata

_row_lo:
        .repeat RING_ROWS, r
        .byte   <(RING + r * COLS)
        .endrepeat
_row_hi:
        .repeat RING_ROWS, r
        .byte   >(RING + r * COLS)
        .endrepeat

        .code

; ----------------------------------------------------------------------
; void dl_init (void);
;
; Build the display list in RAM, scr_top = 0, buffer A on screen with no
; bands. It goes live with dl_show().
; ----------------------------------------------------------------------

_dl_init:
        lda     #$70
        sta     DLRAM
        sta     DLRAM + 1
        sta     DLRAM + 2
        lda     #0
        sta     DLRAM + DL_REGION - 1   ; the blank line under the masthead
        sta     _mast_shown
        sta     band_dlis
        lda     #<MAST_A
        sta     mast_lo
        lda     #>MAST_A
        sta     mast_hi
        jsr     mast_dl
        ldy     #0
@row:   lda     #$E6                    ; mode 6, LMS, VSCROL, DLI
        cpy     #ROWS * 3
        bne     :+
        lda     #$46                    ; the last: no VSCROL, no DLI
:       sta     DLRAM + DL_REGION,y
        iny
        iny
        iny
        cpy     #RING_ROWS * 3
        bcc     @row
        lda     #$41
        sta     DLRAM + DL_REGION + RING_ROWS * 3
        lda     #<DLRAM
        sta     DLRAM + DL_REGION + RING_ROWS * 3 + 1
        lda     #>DLRAM
        sta     DLRAM + DL_REGION + RING_ROWS * 3 + 2
        lda     #0
        sta     _scr_top
        ; fall through

; ----------------------------------------------------------------------
; set_lms: point the mode-6 lines at the ring from row scr_top on.
; Called by dl_init() and by the VBI. Uses A, X, Y.
; ----------------------------------------------------------------------

set_lms:
        ldx     _scr_top
        ldy     #0
@loop:  lda     _row_lo,x
        sta     DLRAM + DL_REGION + 1,y
        lda     _row_hi,x
        sta     DLRAM + DL_REGION + 2,y
        inx
        cpx     #RING_ROWS
        bcc     :+
        ldx     #0
:       iny
        iny
        iny
        cpy     #RING_ROWS * 3
        bcc     @loop
        rts

; ----------------------------------------------------------------------
; mast_dl: the masthead's lines in the display list, from mast_lo/hi and
; band_line[band_dlis]. A DLI goes on the line above each band, and on the
; last line (for row 0's colours). Called by dl_init() and by the VBI.
; Uses A, X, Y.
; ----------------------------------------------------------------------

mast_dl:
        ldy     #0                      ; the next band start to meet
        ldx     #0                      ; the line
@line:  lda     #$0E
        sta     dl_tmp
        cpx     #MAST_LINES - 1
        beq     @dli
        cpy     band_dlis
        bcs     @put
        inx                             ; does a band start on line x + 1?
        txa
        dex
        cmp     band_line,y
        bne     @put
        iny
@dli:   lda     #$8E
        sta     dl_tmp
@put:   cpx     #0
        bne     @plain
        lda     dl_tmp
        ora     #$40                    ; the first line has the LMS
        sta     DLRAM + DL_MAST
        lda     mast_lo
        sta     DLRAM + DL_MAST + 1
        lda     mast_hi
        sta     DLRAM + DL_MAST + 2
        jmp     @next
@plain: lda     dl_tmp
        sta     DLRAM + DL_MAST + 2,x
@next:  inx
        cpx     #MAST_LINES
        bcc     @line
        rts

; ----------------------------------------------------------------------
; void dl_show (void);
;
; Hand the display list to ANTIC. On the 5200 the crt0's VBI copies
; SDLSTL/H to ANTIC every frame; both bytes go in just after a VBI, so it
; never copies half. On the 800 no stage 2 copies anything (vbi.s), so the
; display list, the font and DMA (start.s turned the screen off) go to the
; chips here, still in the vertical blank, and to the shadows too.
; ----------------------------------------------------------------------

_dl_show:
        jsr     wait_frame
        lda     #<DLRAM
        sta     SDLSTL
.ifndef __ATARI5200__
        sta     DLISTL
.endif
        lda     #>DLRAM
        sta     SDLSTH
.ifndef __ATARI5200__
        sta     DLISTH
        lda     #>FONT_RAM
        sta     CHBAS
        sta     CHBASE
        lda     #$22                    ; normal playfield, display list DMA
        sta     SDMCTL
        sta     DMACTL
.endif
        rts

; wait_frame: return just after the next VBI. Uses A.
wait_frame:
        lda     RTCLOKL
@w:     cmp     RTCLOKL
        beq     @w
        rts

; ----------------------------------------------------------------------
; void __fastcall__ mast_unpack (uint8_t f);
;
; Feed f's masthead into the buffer not on screen. The packing
; (tools/mkmast.py): 0 ends it; 1-127 is that many bytes as they are;
; 128-255 is (c - 125) bytes, 3 to 130, copied from the output the next two
; bytes (low first) back. A copy may overlap itself: a run.
; ----------------------------------------------------------------------

_mast_unpack:
        tax
        lda     mast_rle_lo,x
        sta     ptr1
        lda     mast_rle_hi,x
        sta     ptr1+1
        lda     _mast_shown
        bne     :+
        lda     #<MAST_B
        sta     ptr2
        lda     #>MAST_B
        sta     ptr2+1
        jmp     @code
:       lda     #<MAST_A
        sta     ptr2
        lda     #>MAST_A
        sta     ptr2+1
@code:  ldy     #0
        lda     (ptr1),y
        beq     @done
        jsr     @src_inc
        cmp     #128
        bcs     @copy
        tax                             ; x bytes as they are
@lit:   lda     (ptr1),y
        sta     (ptr2),y
        jsr     @src_inc
        jsr     @dst_inc
        dex
        bne     @lit
        jmp     @code
@copy:  sec
        sbc     #125
        tax                             ; x bytes from ptr2 - offset
        lda     ptr2
        sec
        sbc     (ptr1),y
        sta     ptr3
        jsr     @src_inc
        lda     ptr2+1
        sbc     (ptr1),y
        sta     ptr3+1
        jsr     @src_inc
@rep:   lda     (ptr3),y
        sta     (ptr2),y
        inc     ptr3
        bne     :+
        inc     ptr3+1
:       jsr     @dst_inc
        dex
        bne     @rep
        jmp     @code
@done:  rts

@src_inc:
        inc     ptr1
        bne     :+
        inc     ptr1+1
:       rts
@dst_inc:
        inc     ptr2
        bne     :+
        inc     ptr2+1
:       rts
