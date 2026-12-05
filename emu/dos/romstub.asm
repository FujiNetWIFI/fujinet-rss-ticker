; romstub.asm -- ROMSTUB.COM, for the rig's ESC test (emu/dos/run.sh
; ROMSTUB=1): stands in for the FujiNet ISA card's option ROM. It stays
; resident with INT F5h pointing into a segment that has "FUJIROM" at 000Bh,
; as the ROM's does (the ticker's isa_rom()), and answers every call 'C',
; leaving the last one's device (AL), command (AH) and aux 1 (CL), as
; fujinet-lib's bus passes them, and a count of calls, at 0000:04F0-04F3 (the BIOS's inter-application area: a
; warm start leaves it alone), for emu/dos/ticker.lua to read.
.8086
                NAME    romstub

_TEXT           SEGMENT BYTE PUBLIC 'CODE'
                ASSUME  CS:_TEXT, DS:_TEXT, ES:NOTHING
                ORG     100h
start:          jmp     install
                ORG     10Bh            ; 000Bh in the image's own segment
sig             DB      'FUJIROM'
; INT F5h, entered at (PSP + 10h):(handler - 100h): nothing here is CS-relative
handler:        push    es
                push    bx
                xor     bx, bx
                mov     es, bx
                mov     es:[4F0h], al
                mov     es:[4F1h], ah
                mov     es:[4F2h], cl
                inc     byte ptr es:[4F3h]
                pop     bx
                pop     es
                mov     al, 'C'
                iret
install:        mov     ax, cs
                add     ax, 10h
                push    ds
                mov     ds, ax
                mov     dx, offset handler - 100h
                mov     ax, 25F5h
                int     21h
                pop     ds
                mov     dx, offset install + 15
                mov     cl, 4
                shr     dx, cl          ; paragraphs to keep, the PSP's included
                mov     ax, 3100h
                int     21h
_TEXT           ENDS
                END     start
