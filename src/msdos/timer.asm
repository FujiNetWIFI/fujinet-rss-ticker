;
; timer.asm -- the PIT's interrupt (INT 8, set by plat.c) at 60 Hz: it
; counts frame_count, blinks the cursor, steps the sound program, and every
; 65536 PIT counts chains to the BIOS's (the time of day, the floppy's
; motor). So the cursor blinks and a chime plays on while the ticker waits
; on the FujiNet. FujiBarrage's src/msdos/timer.asm, cut down. The stack
; is whoever's was interrupted (DOS's, FUJINET.SYS's): nothing here uses
; more than a few words of it. 8086 only.
;
; timer_setup: once, before INT 8 is pointed here: the BIOS's vector
; (old_int8) and the tick (pit_tick) copied where the chaining finds them.
;
; blink_xor: the cursor's cell XORed with its pattern (msdos.h), from C as
; from the interrupt.
;
        .8086

DGROUP  GROUP   _DATA, _BSS
_DATA   SEGMENT WORD PUBLIC 'DATA'
_DATA   ENDS
_BSS    SEGMENT WORD PUBLIC 'BSS'
_BSS    ENDS

        EXTRN   _frame_count:WORD, _bios_acc:WORD
        EXTRN   _old_int8:DWORD, _pit_tick:WORD
        EXTRN   _blink_en:BYTE, _blink_ph:BYTE, _blink_cnt:BYTE
        EXTRN   _blink_seg:WORD, _blink_off:WORD, _blink_w:BYTE, _blink_pat:BYTE
        EXTRN   _snd_ptr:WORD, _snd_wait:BYTE

BLINK_FRAMES    EQU     20      ; msdos.h's

_TEXT   SEGMENT BYTE PUBLIC 'CODE'
        ASSUME  CS:_TEXT, DS:DGROUP, SS:NOTHING

old8    DD      0               ; the BIOS's INT 8 (timer_setup)
tick    DW      0               ; PIT counts a tick

        PUBLIC  timer_setup_
timer_setup_ PROC NEAR
        push    ax
        mov     ax, word ptr _old_int8
        mov     word ptr cs:old8, ax
        mov     ax, word ptr _old_int8 + 2
        mov     word ptr cs:old8 + 2, ax
        mov     ax, _pit_tick
        mov     cs:tick, ax
        pop     ax
        ret
timer_setup_ ENDP

; The cursor's cell: 7 lines of blink_w bytes, each XORed with blink_pat.
; Keeps every register.
        PUBLIC  blink_xor_
blink_xor_ PROC NEAR
        push    ax
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    es
        mov     es, _blink_seg
        xor     bx, bx
        mov     dx, 7
bx_line:
        mov     di, _blink_off[bx]
        mov     si, offset DGROUP:_blink_pat
        mov     cl, _blink_w
        xor     ch, ch
bx_byte:
        lodsb
        xor     es:[di], al
        inc     di
        loop    bx_byte
        add     bx, 2
        dec     dx
        jnz     bx_line
        pop     es
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        ret
blink_xor_ ENDP

        PUBLIC  timer_isr_
timer_isr_ PROC FAR
        push    ax
        push    si
        push    ds
        mov     ax, DGROUP
        mov     ds, ax
        cld
        inc     _frame_count

        cmp     _blink_en, 0            ; ---- the cursor
        je      t_snd
        dec     _blink_cnt
        jnz     t_snd
        mov     _blink_cnt, BLINK_FRAMES
        xor     _blink_ph, 1
        call    blink_xor_

t_snd:  mov     si, _snd_ptr            ; ---- the sound program
        or      si, si
        jz      t_bios
        dec     _snd_wait
        jnz     t_bios
t_step: lodsb
        or      al, al
        jz      t_end
        cmp     al, 40h
        jb      t_wait
        je      t_out
        lodsb                           ; 41h: the speaker's two bits
        mov     ah, al
        in      al, 61h
        and     al, 0FCh
        or      al, ah
        out     61h, al
        jmp     short t_step
t_out:  push    dx
        lodsb                           ; the port
        mov     dl, al
        xor     dh, dh
        lodsb
        out     dx, al
        pop     dx
        jmp     short t_step
t_wait: mov     _snd_wait, al
        mov     _snd_ptr, si
        jmp     short t_bios
t_end:  mov     _snd_ptr, 0

t_bios: mov     ax, cs:tick             ; the BIOS's tick due? (every 65536 counts)
        add     _bios_acc, ax
        jc      t_chain
        mov     al, 20h                 ; no: tell the 8259
        out     20h, al
        pop     ds
        pop     si
        pop     ax
        iret
t_chain:
        pop     ds
        pop     si
        pop     ax
        jmp     dword ptr cs:old8       ; (it tells the 8259)
timer_isr_ ENDP

_TEXT   ENDS
        END
