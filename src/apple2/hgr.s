;
; hgr.s -- the ticker's screen: HGR page 1 (a2.h has the layout).
;
; A text cell is two bytes by 8 lines. Each of a glyph's rows is 5 bits
; (tools/a2font.py): a2_fpl and a2_fpr turn them into the cell's two bytes
; in white (each font pixel two dots); a hue keeps only its own dots (the
; cell's left byte ANDed with $55 for violet and blue, $2A for green and
; orange; the right byte the other way) and sets bit 7 for blue and orange.
; A byte with nothing lit is left 0.
;
        .export         _hg_init, _hg_text, _hg_cell, _hg_scroll, _hg_blank, _hg_mast
        .export         _hg_row, _hg_col, _hg_ch, _hg_hue
        .import         _a2_font, _a2_fpl, _a2_fpr, _a2_mast
        .importzp       ptr1, ptr2, ptr3, tmp1, tmp2, tmp3, tmp4

TOP     = 40                    ; the first text line
BOTTOM  = 192 - 8               ; the bottom row's first line
MLINES  = 40                    ; the masthead's

        .data
_hg_row: .byte  0
_hg_col: .byte  0
_hg_ch:  .byte  0
_hg_hue: .byte  0

        .rodata
; each line's address on page 1
hg_lo:
.repeat 192, L
        .byte   <($2000 + (L .mod 8) * $400 + ((L / 8) .mod 8) * $80 + (L / 64) * $28)
.endrep
hg_hi:
.repeat 192, L
        .byte   >($2000 + (L .mod 8) * $400 + ((L / 8) .mod 8) * $80 + (L / 64) * $28)
.endrep
; by hue (black, white, violet, green, blue, orange): the cell's masks, bit 7
mask_l: .byte   $00, $7F, $55, $2A, $55, $2A
mask_r: .byte   $00, $7F, $2A, $55, $2A, $55
hi_bit: .byte   $00, $00, $00, $00, $80, $80

        .code

; void hg_init(void): page 1 cleared, then shown full screen (80STORE off,
; 40 columns, not double high-res: the //e's switches; a II+ ignores them)
.proc   _hg_init
        lda     #$20
        sta     ptr1+1
        lda     #0
        sta     ptr1
        tay
@pg:    sta     (ptr1),y
        iny
        bne     @pg
        inc     ptr1+1
        ldx     ptr1+1
        cpx     #$40
        bne     @pg
        sta     $C000           ; 80STORE off
        sta     $C00C           ; 40 columns
        sta     $C05F           ; AN3 on: not double high-res
        sta     $C057           ; high-res
        sta     $C054           ; page 1
        sta     $C052           ; full screen
        sta     $C050           ; graphics
        rts
.endproc

; void hg_text(void): text page 1
.proc   _hg_text
        sta     $C054
        sta     $C051
        rts
.endproc

; void hg_cell(void): glyph hg_ch (0-95) at text row hg_row (0-18), column
; hg_col (0-19), in hue hg_hue
.proc   _hg_cell
        lda     _hg_row         ; tmp1: the cell's first line
        asl
        asl
        asl
        adc     #TOP            ; (row < 32: no carry)
        sta     tmp1
        lda     _hg_col         ; tmp2: its left byte
        asl
        sta     tmp2
        lda     #0              ; ptr1: the glyph
        sta     ptr1+1
        lda     _hg_ch
        asl
        rol     ptr1+1
        asl
        rol     ptr1+1
        asl
        rol     ptr1+1
        adc     #<_a2_font      ; (the shifts left carry clear)
        sta     ptr1
        lda     ptr1+1
        adc     #>_a2_font
        sta     ptr1+1
        ldx     _hg_hue
        lda     mask_l,x
        sta     ml+1
        lda     mask_r,x
        sta     mr+1
        lda     hi_bit,x
        sta     hl+1
        sta     hr+1
        ldy     #0
crow:   sty     tmp3
        lda     (ptr1),y
        tax
        lda     _a2_fpl,x
ml:     and     #$FF
        beq     :+
hl:     ora     #$00
:       sta     tmp4
        lda     _a2_fpr,x
mr:     and     #$FF
        beq     :+
hr:     ora     #$00
:       pha
        tya
        clc
        adc     tmp1
        tax
        lda     hg_lo,x
        sta     ptr2
        lda     hg_hi,x
        sta     ptr2+1
        ldy     tmp2
        lda     tmp4
        sta     (ptr2),y
        iny
        pla
        sta     (ptr2),y
        ldy     tmp3
        iny
        cpy     #8
        bne     crow
        rts
.endproc

; void hg_scroll(void): lines TOP+8..191 up 8 lines (rows 1-18 to 0-17);
; the bottom row is left as it was. About 70K cycles (4 frames), 4 bytes a
; pass through self-modified absolute,Y loads and stores.
.proc   _hg_scroll
        ldx     #TOP
sline:  lda     hg_lo+8,x
        sta     s0+1
        sta     s1+1
        sta     s2+1
        sta     s3+1
        lda     hg_hi+8,x
        sta     s0+2
        sta     s1+2
        sta     s2+2
        sta     s3+2
        lda     hg_lo,x
        sta     d0+1
        sta     d1+1
        sta     d2+1
        sta     d3+1
        lda     hg_hi,x
        sta     d0+2
        sta     d1+2
        sta     d2+2
        sta     d3+2
        inc     s1+1            ; (a line never crosses a page)
        inc     d1+1
        inc     s2+1
        inc     s2+1
        inc     d2+1
        inc     d2+1
        lda     s2+1
        clc
        adc     #1
        sta     s3+1
        lda     d2+1
        adc     #1
        sta     d3+1
        ldy     #36
sblk:
s3:     lda     $FFFF,y
d3:     sta     $FFFF,y
s2:     lda     $FFFF,y
d2:     sta     $FFFF,y
s1:     lda     $FFFF,y
d1:     sta     $FFFF,y
s0:     lda     $FFFF,y
d0:     sta     $FFFF,y
        dey
        dey
        dey
        dey
        bpl     sblk
        inx
        cpx     #BOTTOM
        beq     :+
        jmp     sline
:       rts
.endproc

; void hg_blank(uint8_t row): text row `row' to black
.proc   _hg_blank
        asl
        asl
        asl
        adc     #TOP
        tax
        lda     #8
        sta     tmp1
@line:  lda     hg_lo,x
        sta     ptr1
        lda     hg_hi,x
        sta     ptr1+1
        ldy     #39
        lda     #0
:       sta     (ptr1),y
        dey
        bpl     :-
        inx
        dec     tmp1
        bne     @line
        rts
.endproc

; void hg_mast(uint8_t f): feed f's masthead (a2_mast[f], LZ-packed: 0 ends
; it; 1-127 is that many bytes as they are; 128-255 is c - 125 bytes copied
; from the output the next two bytes back, overlapping as a run) unpacked
; into mbuf, its 40 lines then copied to the screen's first 40
.proc   _hg_mast
        asl
        tax
        lda     _a2_mast,x
        sta     ptr1
        lda     _a2_mast+1,x
        sta     ptr1+1
        lda     #<mbuf
        sta     ptr2
        lda     #>mbuf
        sta     ptr2+1
@code:  ldy     #0
        lda     (ptr1),y
        beq     @copied
        jsr     src_inc
        cmp     #128
        bcs     @copy
        tax                     ; x bytes as they are
@lit:   lda     (ptr1),y
        sta     (ptr2),y
        jsr     src_inc
        jsr     dst_inc
        dex
        bne     @lit
        beq     @code
@copy:  sbc     #125            ; (carry set)
        tax                     ; x bytes from ptr2 - offset
        lda     ptr2
        sec
        sbc     (ptr1),y
        sta     ptr3
        jsr     src_inc
        lda     ptr2+1
        sbc     (ptr1),y
        sta     ptr3+1
        jsr     src_inc
@rep:   lda     (ptr3),y
        sta     (ptr2),y
        inc     ptr3
        bne     :+
        inc     ptr3+1
:       jsr     dst_inc
        dex
        bne     @rep
        beq     @code

@copied:
        lda     #<mbuf          ; ptr1: the line in mbuf; X the screen line
        sta     ptr1
        lda     #>mbuf
        sta     ptr1+1
        ldx     #0
@line:  lda     hg_lo,x
        sta     ptr2
        lda     hg_hi,x
        sta     ptr2+1
        ldy     #39
:       lda     (ptr1),y
        sta     (ptr2),y
        dey
        bpl     :-
        lda     ptr1
        clc
        adc     #40
        sta     ptr1
        bcc     :+
        inc     ptr1+1
:       inx
        cpx     #MLINES
        bne     @line
        rts
.endproc

src_inc:
        inc     ptr1
        bne     :+
        inc     ptr1+1
:       rts
dst_inc:
        inc     ptr2
        bne     :+
        inc     ptr2+1
:       rts

        .bss
mbuf:   .res    MLINES * 40
