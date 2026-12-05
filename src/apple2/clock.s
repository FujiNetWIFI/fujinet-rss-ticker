;
; clock.s -- the Apple II's 60ths of a second, and the speaker. From
; fujinet-fujibarrage's src/apple2/lowlevel.s (and FujiBlast's, M.U.L.E.'s).
;
; Nothing interrupts the ticker, so frame_tick is called often (plat.c's
; plat_frames, in every wait) and counts what passed since the last call,
; by the mode (apple2.h's CLK_*):
;   3  a Mockingboard: its first 6522's timer 1 counts down every cycle,
;      unasked, so the cycles since the last call are known exactly (17030
;      a jiffy) if calls come less than 65536 cycles apart;
;   0  a //e: the vertical blank's flag ($C019), polled: a jiffy is lost
;      when no call falls in a blank (a long scroll, a chime, a network
;      call: a wait only grows);
;   1  a IIgs: the same flag, the other way up;
;   2  a //c: the flag latches (read through IOUDIS);
;   4  a II+, with no flag: each call spins a quarter of a frame and counts
;      it.
;
        .export         _clk_init, _frame_tick, _mb_detect, _snd_tone
        .export         _frame_count, _clk_mode
        .import         popa

RDVBLBAR  := $C019
PTRIG     := $C070
SPKR      := $C030
ENVBL     := $C05B
IOUDISON  := $C07E
IOUDISOFF := $C07F
JIFFY     = 17030               ; cycles in a 60th (262 lines of 65)

        .zeropage
mbp:        .res 2

        .data
_frame_count: .word 0
_clk_mode:    .byte 0
last:         .byte 0           ; the VBL flag as last seen
t1last:       .word 0           ; timer 1 as last read
acc:          .word 0           ; cycles counted towards the next jiffy
quarter:      .byte 0           ; (the II+) quarters spun

        .code

; void clk_init(uint8_t mode): the clock's source (3: the Mockingboard
; mb_detect found). The //c's VBL flag is enabled with the CPU's IRQs
; masked (the ticker takes none) and IOUDIS left on (the flag is read
; through it).
.proc   _clk_init
        sta     _clk_mode
        sei
        cmp     #2
        bne     :+
        sta     IOUDISOFF
        bit     ENVBL
        sta     IOUDISON
        bit     PTRIG
:       cmp     #3
        bne     :+
        lda     mbslot          ; timer 1's counter at $Cn04 (low), $Cn05 (high)
        sta     t1h+2
        sta     t1l+2
        sta     t1h2+2
        sta     t1l2+2
        jsr     t1read
        sta     t1last
        stx     t1last+1
:       rts
.endproc

; A, X = timer 1's count (low, high), read so a carry between the bytes
; can't tear it
t1read:
t1h:    ldx     $C405
t1l:    lda     $C404
t1h2:   cpx     $C405
        beq     :+
t1l2:   lda     $C404           ; (the high byte moved: the low again, with it)
        dex
:       rts

; void frame_tick(void)
_frame_tick:
        lda     _clk_mode
        beq     iie
        cmp     #3
        beq     mb
        cmp     #4
        beq     spin
        cmp     #2
        beq     iic
        lda     RDVBLBAR        ; the IIgs
        eor     #$80
        and     #$80            ; $00 in the blank
        cmp     last
        beq     done
        sta     last
        tax
        bne     done
        beq     jiffy
iie:    lda     RDVBLBAR        ; the //e: no edge, out at once
        and     #$80
        cmp     last
        beq     done
        sta     last
        tax
        bne     done            ; drawing began
        beq     jiffy
iic:    bit     RDVBLBAR
        bpl     done
        bit     PTRIG
jiffy:  inc     _frame_count
        bne     done
        inc     _frame_count+1
done:   rts

spin:   ldy     #2              ; 2 x 256 x 8 = 4096 cycles, and the
@o:     ldx     #0              ; caller's own: about a quarter frame
@i:     bit     $00
        dex
        bne     @i
        dey
        bne     @o
        inc     quarter
        lda     quarter
        and     #3
        beq     jiffy
        rts

mb:     jsr     t1read          ; the cycles since: last - now (it counts down)
        sta     mbp
        stx     mbp+1
        sec
        lda     t1last
        sbc     mbp
        tay
        lda     t1last+1
        sbc     mbp+1
        tax
        lda     mbp
        sta     t1last
        lda     mbp+1
        sta     t1last+1
        tya                     ; acc += them (17 bits: a carry is a jiffy's worth)
        clc
        adc     acc
        sta     acc
        txa
        adc     acc+1
        sta     acc+1
        bcc     @j
        lda     acc             ; (past 65535: 65536 - 17030 = 48506 left over, and
        clc                     ;  the jiffy it held)
        adc     #<(65536-JIFFY)
        sta     acc
        lda     acc+1
        adc     #>(65536-JIFFY)
        sta     acc+1
        jsr     jiffy
@j:     lda     acc+1           ; each 17030 a jiffy
        cmp     #>JIFFY
        bcc     done
        bne     @s
        lda     acc
        cmp     #<JIFFY
        bcc     done
@s:     lda     acc
        sec
        sbc     #<JIFFY
        sta     acc
        lda     acc+1
        sbc     #>JIFFY
        sta     acc+1
        jsr     jiffy
        jmp     @j

; uint8_t mb_detect(void): the Mockingboard's slot page ($C1-$C7) or 0.
; A 6522's port A direction register ($Cn03) reads back what was written
; ($55, then $AA); and its timer 1 counts down every cycle: two reads 109
; cycles apart differ by about that (emulators' timers move in steps). The
; timer alone isn't enough: an empty slot reads the floating bus (the byte
; the video is fetching), which passed it in MAME's II+. The timer is left
; running: the clock's. (FujiBlast's src/apple2/mock.s.)
.proc   _mb_detect
        lda     #$C7
@slot:  sta     mbp+1
        lda     #0
        sta     mbp
        ldy     #3              ; DDRA: written, read back
        lda     #$55
        sta     (mbp),y
        lda     (mbp),y
        cmp     #$55
        bne     @no
        lda     #$AA
        sta     (mbp),y
        lda     (mbp),y
        cmp     #$AA
        bne     @no
        lda     #0              ; (port A back to inputs)
        sta     (mbp),y
        ldy     #4              ; start timer 1 (emulators' 6522s don't count
        lda     #$FF            ; until it is; a real one always does; other
        sta     (mbp),y         ; cards' $Cnxx is ROM, which takes no writes)
        iny
        sta     (mbp),y
        dey
        lda     (mbp),y         ; (5 cycles: read on the last)
        sta     tmp             ; 4
        ldx     #20             ; 2
:       dex                     ; 20 x 5 - 1 = 99
        bne     :-
        lda     (mbp),y         ; 5: about 109 cycles after
        eor     #$FF            ; tmp - A, the cycles it counted
        sec
        adc     tmp
        sec
        sbc     #100            ; 100..120: a 6522 counting
        cmp     #21
        bcs     @no
        lda     mbp+1
        sta     mbslot
        ldx     #0
        rts
@no:    lda     mbp+1
        sec
        sbc     #1
        cmp     #$C0
        bne     @slot
        lda     #0
        sta     mbslot
        tax
        rts
.endproc

; void snd_tone(uint8_t delay, uint8_t n): n clicks of the speaker, delay x
; 14 cycles apart (a square wave of about 1020000 / (28 * (delay + 1)) Hz)
.proc   _snd_tone
        sta     count
        jsr     popa
        sta     delay
        lda     count
        beq     done
loop:   bit     SPKR
        ldx     delay
:       pha
        pla
        nop
        dex
        bne     :-
        dec     count
        bne     loop
done:   rts
.endproc

        .data                   ; (data, as the clock's: ready before main)
mbslot: .byte   0
tmp:    .byte   0
count:  .byte   0
delay:  .byte   0
