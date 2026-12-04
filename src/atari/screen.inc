;
; screen.inc -- the screen's layout and the chips, shared by display.s and
; vbi.s, on the 5200 and the 800 both: the same ANTIC, GTIA and POKEY at
; other addresses, and other OS vectors. scr.c has the C side of the same
; numbers.
;
; The graphics are at fixed addresses in RAM:
;
;                      5200    800
;   the font           $2C00   $AE00   the ROM's first 64 glyphs and a block
;                                      for the cursor (512-aligned, as
;                                      CHBASE wants for ANTIC mode 6)
;   the row ring       $2E00   $BC80   RING_ROWS rows of COLS bytes
;   the display list   $2F90   $BE10   inside its 1K block
;   masthead A         $3000   $B000   ANTIC mode E, 40 x 40 bytes each,
;   masthead B         $3640   $B640   both in a 4K block (ANTIC can't cross)
;
; On the 5200 the Makefile reserves $2C00-$3FFF (__RESERVED_MEMORY__). On
; the 800 start.s puts MEMTOP under $AE00, so cc65's C stack ends there; it
; also makes sure $A000-$BFFF is RAM (BASIC off, no cartridge).
;

.ifdef __ATARI5200__
FONT_RAM  = $2C00
RING      = $2E00
DLRAM     = $2F90
MAST_A    = $3000
MAST_B    = $3640
.else
FONT_RAM  = $AE00
RING      = $BC80
DLRAM     = $BE10
MAST_A    = $B000
MAST_B    = $B640
.endif

COLS      = 20
ROWS      = 19                  ; visible mode-6 rows
RING_ROWS = ROWS + 1            ; plus the one scrolling in

MAST_LINES = 40                 ; mode-E lines, 40 bytes each
MAST_BYTES = MAST_LINES * 40
BANDS_MAX  = 5                  ; colour bands in a masthead

; display list offsets
DL_MAST   = 3                   ; the masthead's first line (LMS)
DL_REGION = 3 + 3 + (MAST_LINES - 1) + 1  ; the first mode-6 line
DL_LEN    = DL_REGION + RING_ROWS * 3 + 3

.ifdef __ATARI5200__
; zero-page shadows the crt0's VBI copies to the chips
ATRACT  = $04
SDLSTL  = $05
SDLSTH  = $06
COLOR0  = $0C                   ; COLOR0-4 = COLPF0-3, COLBK
RTCLOKL = $02

VVBLKD  = $0204
VDSLST  = $0206

GTIA    = $C000
POKEY   = $E800
.else
; the OS's: its stage-2 VBI would copy the shadows, but vbi.s skips stage 2
; (CRITIC) and writes the chips itself
RTCLOKL = $14
CRITIC  = $42
ATRACT  = $4D
VDSLST  = $0200
VVBLKI  = $0222
SDMCTL  = $022F
SDLSTL  = $0230
SDLSTH  = $0231
COLOR0  = $02C4                 ; COLOR0-4 = COLPF0-3, COLBK
KEYDEL  = $02F1
CHBAS   = $02F4
SETVBV  = $E45C
SYSVBV  = $E45F

GTIA    = $D000
POKEY   = $D200

DMACTL  = $D400
DLISTL  = $D402
DLISTH  = $D403
NMIEN   = $D40E
.endif

COLPF0  = GTIA + $16
COLPF1  = GTIA + $17
COLPF2  = GTIA + $18
COLPF3  = GTIA + $19
COLBK   = GTIA + $1A
CONSOL  = GTIA + $1F

VSCROL  = $D405
CHBASE  = $D409
WSYNC   = $D40A
VCOUNT  = $D40B

AUDF1   = POKEY + $00
AUDC1   = POKEY + $01
AUDF2   = POKEY + $02
AUDC2   = POKEY + $03
AUDCTL  = POKEY + $08
