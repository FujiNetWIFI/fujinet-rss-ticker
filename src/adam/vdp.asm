; vdp.asm -- the Coleco Adam's VDP writers, frame clock and sound (adam.h).
; The writers and the NMI are fujinet-fujiblast's src/adam/vdp.asm and
; nmi.asm.
;
; The VDP's frame interrupt is the Z80's NMI: the crt jumps here from 0066h
; (CRT_ENABLE_NMI=2 in the Makefile). Each frame counted also blinks the
; cursor (a name-table byte, written in the blank) and steps the sound, so
; both go on while the ticker waits on AdamNet.
;
; Sound is the SN76489 at port FFh: the tick is half a millisecond of white
; noise, the chime two square-wave notes on tone 1 that fade.

        SECTION code_user

        PUBLIC  _z80_nmi
        PUBLIC  _va_write, _va_fill, _vdp_reg, _vdp_catch_up
        PUBLIC  _snd_init, _adam_reboot, _unlz

        PUBLIC  _va_addr, _va_len, _va_src, _va_val
        PUBLIC  _vdp_busy, _vdp_pend, _frame_count
        PUBLIC  _tk_blink_en, _tk_blink_ph, _tk_blink_on, _tk_blink_off, _tk_blink_at
        PUBLIC  _snd_tick_n, _snd_chime_i
        PUBLIC  _lz_src, _lz_dst

VDP_DATA        equ     $BE
VDP_CTRL        equ     $BF
PSG             equ     $FF

TICK_ATT        equ     7               ; the tick's attenuation, 2 dB a step
TICK_LEN        equ     115             ; DJNZ turns: ~0.4 ms

; ---- the NMI -----------------------------------------------------------------

_z80_nmi:
        push    af
        ld      a,(_vdp_busy)
        or      a
        jr      nz,nmi_busy
        in      a,(VDP_CTRL)            ; the status: acknowledges it
        push    bc
        push    de
        push    hl
        call    frame_step
        pop     hl
        pop     de
        pop     bc
        pop     af
        retn
nmi_busy:
        ld      a,1                     ; the VDP holds its line down: no
        ld      (_vdp_pend),a           ; NMI comes until the unlock reads it
        pop     af
        retn

; A frame: count it, blink, sound. AF BC DE HL.
frame_step:
        ld      hl,(_frame_count)
        inc     hl
        ld      (_frame_count),hl
        ld      a,(_tk_blink_en)
        or      a
        jr      z,fs_tick
        ld      a,l
        and     15
        jr      nz,fs_tick
        ld      hl,(_tk_blink_at)
        ld      a,l
        out     (VDP_CTRL),a
        ld      a,h
        or      $40
        out     (VDP_CTRL),a
        ld      a,(_tk_blink_ph)
        xor     1
        ld      (_tk_blink_ph),a
        ld      a,(_tk_blink_off)
        jr      z,fs_show
        ld      a,(_tk_blink_on)
fs_show:
        out     (VDP_DATA),a
fs_tick:
        ld      a,(_snd_tick_n)
        or      a
        jr      z,fs_chime
        xor     a
        ld      (_snd_tick_n),a
        ld      a,$F0 | TICK_ATT        ; noise on
        out     (PSG),a
        ld      b,TICK_LEN
fs_wait:
        djnz    fs_wait
        ld      a,$FF                   ; noise off
        out     (PSG),a
fs_chime:
        ld      a,(_snd_chime_i)
        cp      CHIME_N
        ret     nc                      ; idle
        ld      e,a
        inc     a
        ld      (_snd_chime_i),a
        ld      d,0
        ld      hl,chime_tab
        add     hl,de
        add     hl,de
        add     hl,de
        ld      e,(hl)                  ; the period (0: as it was)
        inc     hl
        ld      d,(hl)
        inc     hl
        ld      a,d
        or      e
        jr      z,fs_att
        ld      a,e
        and     $0F
        or      $80                     ; tone 1, the low 4 bits
        out     (PSG),a
        ld      a,e                     ; the high 6
        srl     d
        rra
        srl     d
        rra
        srl     d
        rra
        srl     d
        rra
        and     $3F
        out     (PSG),a
fs_att:
        ld      a,(hl)
        or      $90                     ; tone 1's attenuation
        out     (PSG),a
        ret

; The chime: a period (3579545 / 32 / Hz) and an attenuation a frame.
; About 880 Hz for 0.12 s, then 1320 Hz for 0.2 s, fading.
P1      equ     127
P2      equ     85
chime_tab:
        defw    P1
        defb    1
        defw    0
        defb    2
        defw    0
        defb    3
        defw    0
        defb    4
        defw    0
        defb    5
        defw    0
        defb    6
        defw    0
        defb    8
        defw    P2
        defb    1
        defw    0
        defb    2
        defw    0
        defb    2
        defw    0
        defb    3
        defw    0
        defb    3
        defw    0
        defb    4
        defw    0
        defb    5
        defw    0
        defb    6
        defw    0
        defb    7
        defw    0
        defb    8
        defw    0
        defb    10
        defw    0
        defb    12
        defw    0
        defb    15                      ; off
CHIME_N equ     ($ - chime_tab) / 3

; Silence, white noise ready on the noise channel. Call with the NMI off.
_snd_init:
        ld      a,$9F
        out     (PSG),a
        ld      a,$BF
        out     (PSG),a
        ld      a,$DF
        out     (PSG),a
        ld      a,$FF
        out     (PSG),a
        ld      a,$E4                   ; white noise, the fastest rate
        out     (PSG),a
        ld      a,$FF
        ld      (_snd_chime_i),a        ; idle
        xor     a
        ld      (_snd_tick_n),a
        ret

; Silence, then the cold start: the SmartWriter ROM and the lower 32K of
; RAM, from 0 (fujinet-fujiblast's plat_quit).
_adam_reboot:
        di
        ld      a,$9F
        out     (PSG),a
        ld      a,$BF
        out     (PSG),a
        ld      a,$DF
        out     (PSG),a
        ld      a,$FF
        out     (PSG),a
        xor     a
        out     ($7F),a
        jp      0

; ---- the writers ---------------------------------------------------------

; set the write address va_addr, lock; DE the count, HL the source
setup:
        ld      a,1
        ld      (_vdp_busy),a
        ld      hl,(_va_addr)
        ld      a,l
        out     (VDP_CTRL),a
        ld      a,h
        or      $40
        out     (VDP_CTRL),a
        ld      de,(_va_len)
        ld      hl,(_va_src)
        ret

; Unlock: from here the NMI is served again. One that came meanwhile left
; vdp_pend (and its line down, so no other came): take it now.
unlock:
        xor     a
        ld      (_vdp_busy),a
        ld      a,(_vdp_pend)
        or      a
        ret     z
        ; fall into vdp_catch_up

_vdp_catch_up:
        ld      a,1
        ld      (_vdp_busy),a
cu_loop:
        xor     a
        ld      (_vdp_pend),a
        in      a,(VDP_CTRL)
        rlca
        jr      nc,cu_none              ; no frame (the NMI was first)
        call    frame_step
cu_none:
        xor     a
        ld      (_vdp_busy),a
        ld      a,(_vdp_pend)           ; one more came while busy
        or      a
        ret     z
        ld      a,1
        ld      (_vdp_busy),a
        jr      cu_loop

; 50 T-states a byte. A zero count does nothing.
_va_write:
        ld      de,(_va_len)
        ld      a,d
        or      e
        ret     z
        call    setup
wl:     ld      a,(hl)
        out     (VDP_DATA),a
        inc     hl
        dec     de
        ld      a,d
        or      e
        jr      nz,wl
        jr      unlock

; 41 T-states a byte
_va_fill:
        ld      de,(_va_len)
        ld      a,d
        or      e
        ret     z
        call    setup
        ld      a,(_va_val)
        ld      h,a
fi:     ld      a,h
        out     (VDP_DATA),a
        dec     de
        ld      a,d
        or      e
        jr      nz,fi
        jr      unlock

; register va_addr (0-7) = va_val
_vdp_reg:
        ld      a,1
        ld      (_vdp_busy),a
        ld      a,(_va_val)
        out     (VDP_CTRL),a
        ld      a,(_va_addr)
        or      $80
        out     (VDP_CTRL),a
        jr      unlock

; ---- tools/mkmast.py's LZ77: a byte n < 128 is n literals; n >= 128 is
; n - 125 bytes from off (two bytes, low first) back; 0 ends it.
_unlz:
        ld      hl,(_lz_src)
        ld      de,(_lz_dst)
lz_next:
        ld      a,(hl)
        inc     hl
        or      a
        ret     z
        cp      128
        jr      nc,lz_match
        ld      c,a
        ld      b,0
        ldir
        jr      lz_next
lz_match:
        sub     125
        ld      c,a
        ld      b,0
        ld      a,(hl)                  ; off, low
        inc     hl
        push    hl
        ld      h,(hl)                  ; high
        ld      l,a
        push    de
        ex      de,hl                   ; HL the output, DE off
        or      a
        sbc     hl,de
        pop     de
        ldir                            ; forwards, a byte at a time: overlaps repeat
        pop     hl
        inc     hl
        jr      lz_next

        SECTION bss_user
_va_addr:       defs    2
_va_len:        defs    2
_va_src:        defs    2
_va_val:        defs    1
_vdp_busy:      defs    1
_vdp_pend:      defs    1
_frame_count:   defs    2
_tk_blink_en:   defs    1
_tk_blink_ph:   defs    1
_tk_blink_on:   defs    1
_tk_blink_off:  defs    1
_tk_blink_at:   defs    2
_snd_tick_n:    defs    1
_lz_src:        defs    2
_lz_dst:        defs    2

        SECTION data_user
_snd_chime_i:   defb    $FF             ; idle until snd_chime (the NMI runs
                                        ; before scr_init's snd_init)
