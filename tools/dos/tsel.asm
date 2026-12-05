; tsel.asm -- TSEL.COM, the last line of the ticker disk's AUTOEXEC.BAT
; (the Makefile's msdos/disk-post): types the program for this machine into
; the BIOS's keyboard buffer and ends, so COMMAND.COM runs it as if typed,
; with nothing of this left in memory and nothing of the batch file left
; to run after it. FujiBarrage's tools/dos/bsel.asm, with a third choice.
;
;   TICKVGA   a VGA or MCGA: INT 10h AX=1A00h answers AL=1Ah and the active
;             display in BL, 07h/08h a VGA, 0Bh/0Ch an MCGA
;   TICKERJR  a PCjr (F000:FFFE = FDh) or a Tandy 1000 (F000:C000 = 21h and
;             FFFF:000E = FFh)
;   TICKER    anything else: CGA, EGA
.8086
                NAME    tsel

_TEXT           SEGMENT BYTE PUBLIC 'CODE'
                ASSUME  CS:_TEXT, DS:_TEXT, ES:NOTHING
                ORG     100h
start:          cld
                mov     ax, 1A00h
                int     10h
                cmp     al, 1Ah
                jne     notvga
                mov     si, offset vganame
                cmp     bl, 07h
                je      sel
                cmp     bl, 08h
                je      sel
                cmp     bl, 0Bh
                je      sel
                cmp     bl, 0Ch
                je      sel
notvga:         mov     si, offset jrname
                mov     ax, 0F000h
                mov     es, ax
                cmp     byte ptr es:[0FFFEh], 0FDh
                je      sel
                cmp     byte ptr es:[0C000h], 21h
                jne     cga
                mov     ax, 0FFFFh
                mov     es, ax
                cmp     byte ptr es:[000Eh], 0FFh
                je      sel
cga:            mov     si, offset cganame
sel:            mov     ax, 40h
                mov     es, ax
                mov     di, 1Eh                 ; the buffer, 001E..003D
                cli
                mov     es:[1Ah], di            ; its head
key:            lodsb
                or      al, al
                jz      done
                xor     ah, ah
                cmp     al, 0Dh
                jne     put
                mov     ah, 1Ch                 ; ENTER's scan code
put:            stosw
                jmp     key
done:           mov     es:[1Ch], di            ; its tail
                sti
                mov     ax, 4C00h
                int     21h
cganame         DB      'TICKER', 0Dh, 0
jrname          DB      'TICKERJR', 0Dh, 0
vganame         DB      'TICKVGA', 0Dh, 0
_TEXT           ENDS
                END     start
