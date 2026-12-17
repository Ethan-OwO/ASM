; The course SmallWin.inc supplies the other console types and prototypes.
IFNDEF CHAR_INFO
CHAR_INFO STRUCT
    glyphWord   WORD ?      ; ANSI byte and a zero byte occupy the WCHAR union
    attributes  WORD ?
CHAR_INFO ENDS
ENDIF
IFNDEF WriteConsoleOutputA
WriteConsoleOutputA PROTO STDCALL, hOutput:HANDLE, pCells:PTR CHAR_INFO,
    sourceSize:COORD, sourceOrigin:COORD, pRegion:PTR SMALL_RECT
ENDIF
IFNDEF GetConsoleTitleA
GetConsoleTitleA PROTO STDCALL, pTitle:PTR BYTE, titleSize:DWORD
ENDIF
IFNDEF SetConsoleTitleA
SetConsoleTitleA PROTO STDCALL, pTitle:PTR BYTE
ENDIF
IFNDEF GetLargestConsoleWindowSize
GetLargestConsoleWindowSize PROTO STDCALL, hOutput:HANDLE
ENDIF
IFNDEF SetConsoleScreenBufferSize
SetConsoleScreenBufferSize PROTO STDCALL, hOutput:HANDLE, newSize:COORD
ENDIF
IFNDEF GetEnvironmentVariableA
GetEnvironmentVariableA PROTO STDCALL, pName:PTR BYTE, pValue:PTR BYTE, valueSize:DWORD
ENDIF
IFNDEF GetClassNameA
GetClassNameA PROTO STDCALL, hWindow:DWORD, pName:PTR BYTE, nameSize:DWORD
ENDIF
IFNDEF SetConsoleWindowInfo
SetConsoleWindowInfo PROTO STDCALL, hOutput:HANDLE, isAbsolute:DWORD, pWindow:PTR SMALL_RECT
ENDIF
; CONSOLE_SCREEN_BUFFER_INFOEX (Vista and later). Its two functions are looked up in
; kernel32.dll at run time because the course Kernel32.lib predates them.
ConsoleInfoEx STRUCT
    exSize          DWORD ?     ; cbSize, must be SIZEOF ConsoleInfoEx
    exBufferSize    COORD <>
    exCursor        COORD <>
    exAttributes    WORD ?
    exWindow        SMALL_RECT <>
    exMaxWindow     COORD <>
    exPopup         WORD ?
    exFullscreen    DWORD ?
    exColors        DWORD 16 DUP(?)     ; COLORREF per attribute colour 0-15
ConsoleInfoEx ENDS
ConsoleInfoExProc TYPEDEF PROTO :HANDLE, :PTR ConsoleInfoEx
PConsoleInfoEx    TYPEDEF PTR ConsoleInfoExProc
IF (SIZEOF CHAR_INFO NE 4) OR (SIZEOF COORD NE 4) OR (SIZEOF SMALL_RECT NE 8) OR (SIZEOF ConsoleInfoEx NE 96)
    .ERR <Unexpected console structure size>
ENDIF

BLANK_CELL EQU (COLOR_TEXT SHL 16) + ' '
.data?
    backBuffer      CHAR_INFO BUFFER_SIZE DUP(<>)
    ; what the console shows now; valid only while frameValid = 1
    frontBuffer     CHAR_INFO BUFFER_SIZE DUP(<>)
    savedCursor     CONSOLE_CURSOR_INFO <>
    savedTitle      BYTE CONSOLE_TITLE_MAX DUP(?)
    viewport        SMALL_RECT <>
    vtText          BYTE VT_TEXT_MAX DUP(?)
    windowClass     BYTE 32 DUP(?)
.data
    inputHandle     HANDLE 0
    outputHandle    HANDLE 0
    savedInputMode  DWORD 0
    modeChanged     DWORD 0
    cursorHidden    DWORD 0
    titleSaved      DWORD 0
    appTitle        BYTE "CROSSGRID",0
    frameValid      DWORD 0
    viewWidth       DWORD 0
    viewHeight      DWORD 0
    ; bounding box of the cells that differ between backBuffer and frontBuffer (inclusive)
    dirtyLeft       DWORD 0
    dirtyTop        DWORD 0
    dirtyRight      DWORD 0
    dirtyBottom     DWORD 0
    bufferSize      COORD <BUFFER_WIDTH, BUFFER_HEIGHT>
    ; COLOR_TILE once the palette holds the tile grey, else plain grey tiles
    tileInk         DWORD COLOR_TILE_PLAIN
    ; entries changed by SetBoardPalette and their new colours
    ; grooves are black until the palette holds the groove grey
    grooveInk       DWORD COLOR_GROOVE_PLAIN
    paletteSlots    DWORD TILE_SLOT, GROOVE_SLOT
    paletteColors   DWORD RGB_TILE, RGB_GROOVE
    savedPalette    DWORD 16 DUP(0)
    getInfoEx       PConsoleInfoEx 0
    setInfoEx       PConsoleInfoEx 0
    paletteChanged  DWORD 0
    kernelName      BYTE "kernel32.dll",0
    getInfoExName   BYTE "GetConsoleScreenBufferInfoEx",0
    setInfoExName   BYTE "SetConsoleScreenBufferInfoEx",0
    ; Windows Terminal (and any terminal behind a pseudo console) draws the 16 console
    ; colours from its own scheme and ignores the palette API. There the frame is sent
    ; as VT text instead, with the board colours as 24-bit RGB (see WriteFrameBlockVT).
    vtFrames        DWORD 0
    vtLength        DWORD 0
    ; COLORREF sent for a console colour in VT frames; -1 = the terminal's own colour
    vtRgb           DWORD 16 DUP(-1)
    ; console colour numbers are BGR (1 blue, 4 red), VT numbers RGB (1 red, 4 blue)
    vtIndex         BYTE 0, 4, 2, 6, 1, 5, 3, 7
    wtSessionName   BYTE "WT_SESSION",0
    getWindowName   BYTE "GetConsoleWindow",0
    ptyClassName    BYTE "PseudoConsoleWindow",0

.code
; InitializeRenderer - save console settings, set the title and size, request resize events, hide the cursor
; in:  none
; out: EAX = 1 handles available, 0 otherwise
; clobbers: eax, ecx, edx, flags
InitializeRenderer PROC
    LOCAL hiddenCursor:CONSOLE_CURSOR_INFO

    invoke GetStdHandle, STD_INPUT_HANDLE
    test eax, eax
    jz noConsole
    cmp eax, -1
    je noConsole
    mov inputHandle, eax
    invoke GetStdHandle, STD_OUTPUT_HANDLE
    test eax, eax
    jz noConsole
    cmp eax, -1
    je noConsole
    mov outputHandle, eax
    ; 0 is also returned for a title too long for the buffer; then the title is not restored
    invoke GetConsoleTitleA, ADDR savedTitle, SIZEOF savedTitle
    mov titleSaved, eax
    invoke SetWindowTitle, ADDR appTitle
    call IsPseudoConsole
    mov vtFrames, eax
    test eax, eax
    jz consolePalette
    ; VT frames: send the board colours as RGB; the terminal's palette is left alone
    xor ecx, ecx
nextRgb:
    mov edx, paletteSlots[ecx*TYPE DWORD]
    mov eax, paletteColors[ecx*TYPE DWORD]
    mov vtRgb[edx*TYPE DWORD], eax
    inc ecx
    cmp ecx, PALETTE_SLOTS
    jb nextRgb
    mov tileInk, COLOR_TILE
    mov grooveInk, COLOR_GROOVE
    jmp paletteReady
consolePalette:
    ; before FitConsoleWindow: setting the palette also rewrites the window rectangle
    invoke SetBoardPalette, 0
    test eax, eax
    jz paletteReady
    mov tileInk, COLOR_TILE
    mov grooveInk, COLOR_GROOVE
    mov paletteChanged, 1
paletteReady:
    call FitConsoleWindow
    ; If resize events are unavailable, the next key still checks the viewport.
    invoke GetConsoleMode, inputHandle, ADDR savedInputMode
    test eax, eax
    jz hideCursor
    mov eax, savedInputMode
    test eax, ENABLE_WINDOW_INPUT
    jnz hideCursor
    or eax, ENABLE_WINDOW_INPUT
    invoke SetConsoleMode, inputHandle, eax
    mov modeChanged, eax
hideCursor:
    invoke GetConsoleCursorInfo, outputHandle, ADDR savedCursor
    test eax, eax
    jz rendererReady
    cmp savedCursor.bVisible, 0
    je rendererReady
    mov eax, savedCursor.dwSize
    mov hiddenCursor.dwSize, eax
    mov hiddenCursor.bVisible, 0
    invoke SetConsoleCursorInfo, outputHandle, ADDR hiddenCursor
    mov cursorHidden, eax
rendererReady:
    mov eax, 1
    ret
noConsole:
    xor eax, eax
    ret
InitializeRenderer ENDP

; SetBoardPalette - write the board colours into this console's palette, or put it back
; in:  restoring (0 = save the palette and set the board colours, else restore the saved one)
; out: EAX = 1 changed, 0 not available
; clobbers: eax, ecx, edx, flags
SetBoardPalette PROC USES ebx esi edi, restoring:DWORD
    LOCAL info:ConsoleInfoEx

    invoke LoadLibraryA, ADDR kernelName
    test eax, eax
    jz noPalette
    mov ebx, eax
    invoke GetProcAddress, ebx, ADDR getInfoExName
    test eax, eax
    jz noPalette
    mov getInfoEx, eax
    invoke GetProcAddress, ebx, ADDR setInfoExName
    test eax, eax
    jz noPalette
    mov setInfoEx, eax
    mov info.exSize, SIZEOF ConsoleInfoEx
    invoke getInfoEx, outputHandle, ADDR info
    test eax, eax
    jz noPalette
    cld
    lea esi, info.exColors
    mov edi, OFFSET savedPalette
    cmp restoring, 0
    je savePalette
    xchg esi, edi
    mov ecx, LENGTHOF savedPalette
    rep movsd
    jmp writePalette
savePalette:
    mov ecx, LENGTHOF savedPalette
    rep movsd
    xor ecx, ecx
nextSlot:
    mov edx, paletteSlots[ecx*TYPE DWORD]
    mov eax, paletteColors[ecx*TYPE DWORD]
    mov info.exColors[edx*TYPE DWORD], eax
    inc ecx
    cmp ecx, PALETTE_SLOTS
    jb nextSlot
writePalette:
    ; Get reports an inclusive window rectangle but Set reads it as exclusive, so the
    ; window would lose a row and a column without this
    inc info.exWindow.Right
    inc info.exWindow.Bottom
    invoke setInfoEx, outputHandle, ADDR info
    test eax, eax
    jz noPalette
    mov eax, 1
    ret
noPalette:
    xor eax, eax
    ret
SetBoardPalette ENDP

; SendTerminalSequence - write VT text, with VT processing on just for it
; in:  pSeq, seqLength
; out: EAX = 1 written, 0 not (the console has no VT support or the write failed)
; clobbers: eax, ecx, edx, flags
SendTerminalSequence PROC, pSeq:PTR BYTE, seqLength:DWORD
    LOCAL outMode:DWORD, written:DWORD, sent:DWORD

    mov sent, 0
    invoke GetConsoleMode, outputHandle, ADDR outMode
    test eax, eax
    jz sequenceDone
    mov eax, outMode
    or eax, ENABLE_VT_OUTPUT
    invoke SetConsoleMode, outputHandle, eax
    test eax, eax
    jz sequenceDone
    invoke WriteConsole, outputHandle, pSeq, seqLength, ADDR written, 0
    mov sent, eax
    invoke SetConsoleMode, outputHandle, outMode
sequenceDone:
    mov eax, sent
    test eax, eax
    jz sequenceFailed
    mov eax, 1
sequenceFailed:
    ret
SendTerminalSequence ENDP

; IsPseudoConsole - tell whether a terminal such as Windows Terminal draws this console
; in:  none
; out: EAX = 1 pseudo console (palette API has no effect there), 0 classic console window
; clobbers: eax, ecx, edx, flags
IsPseudoConsole PROC USES esi edi
    ; Windows Terminal sets WT_SESSION for the programs it starts
    invoke GetEnvironmentVariableA, ADDR wtSessionName, 0, 0
    test eax, eax
    jnz pseudoConsole
    ; Other terminals: a pseudo console's window is a hidden one of this class.
    ; GetConsoleWindow is looked up at run time like the palette functions.
    invoke LoadLibraryA, ADDR kernelName
    test eax, eax
    jz classicConsole
    invoke GetProcAddress, eax, ADDR getWindowName
    test eax, eax
    jz classicConsole
    call eax                    ; HWND GetConsoleWindow(void), stdcall
    test eax, eax
    jz classicConsole
    invoke GetClassNameA, eax, ADDR windowClass, SIZEOF windowClass
    test eax, eax
    jz classicConsole
    ; compare including the terminating zero
    mov esi, OFFSET windowClass
    mov edi, OFFSET ptyClassName
    mov ecx, SIZEOF ptyClassName
    cld
    repe cmpsb
    jne classicConsole
pseudoConsole:
    mov eax, 1
    ret
classicConsole:
    xor eax, eax
    ret
IsPseudoConsole ENDP

; SetWindowTitle - change the text in the console window's title bar
; in:  pText (zero-terminated ASCII)
; out: none
; clobbers: eax, ecx, edx, flags
SetWindowTitle PROC, pText:PTR BYTE
    invoke SetConsoleTitleA, pText
    ret
SetWindowTitle ENDP

; FitConsoleWindow - grow the console window toward the full layout; never shrink it
; in:  none
; out: none (Windows Terminal ignores this; the "console too small" screen still covers it)
; clobbers: eax, ecx, edx, flags
FitConsoleWindow PROC USES ebx esi
    LOCAL info:CONSOLE_SCREEN_BUFFER_INFO, window:SMALL_RECT, newSize:COORD, grewBuffer:DWORD

    ; the largest window this font and screen allow: X in the low word, Y in the high word
    invoke GetLargestConsoleWindowSize, outputHandle
    movzx ebx, ax
    shr eax, 16
    mov esi, eax
    test ebx, ebx
    jz fitDone
    test esi, esi
    jz fitDone
    cmp ebx, BUFFER_WIDTH
    jbe widthCapped
    mov ebx, BUFFER_WIDTH
widthCapped:
    cmp esi, BUFFER_HEIGHT
    jbe heightCapped
    mov esi, BUFFER_HEIGHT
heightCapped:
    invoke GetConsoleScreenBufferInfo, outputHandle, ADDR info
    test eax, eax
    jz fitDone

    ; new size = max(current, wanted) per side; stop if neither side grows
    xor ecx, ecx                ; 1 once a side grows
    movzx eax, info.srWindow.Right
    movzx edx, info.srWindow.Left
    sub eax, edx
    inc eax
    cmp ebx, eax
    jbe keepWidth
    inc ecx
    jmp widthChosen
keepWidth:
    mov ebx, eax
widthChosen:
    movzx eax, info.srWindow.Bottom
    movzx edx, info.srWindow.Top
    sub eax, edx
    inc eax
    cmp esi, eax
    jbe keepHeight
    inc ecx
    jmp heightChosen
keepHeight:
    mov esi, eax
heightChosen:
    test ecx, ecx
    jz fitDone

    ; Right and Bottom are inclusive
    mov eax, DWORD PTR info.srWindow.Left       ; Left and Top
    mov DWORD PTR window.Left, eax
    movzx eax, info.srWindow.Left
    lea eax, [eax + ebx - 1]
    mov window.Right, ax
    movzx eax, info.srWindow.Top
    lea eax, [eax + esi - 1]
    mov window.Bottom, ax

    ; The window must always lie inside the screen buffer, so the buffer grows first.
    ; (Shrinking would need the opposite order: window first, then buffer.)
    mov grewBuffer, 0
    mov eax, DWORD PTR info.dwSize
    mov DWORD PTR newSize, eax
    movzx eax, window.Right
    inc eax
    movzx edx, info.dwSize.X
    cmp eax, edx
    jbe bufferWide
    mov newSize.X, ax
    mov grewBuffer, 1
bufferWide:
    movzx eax, window.Bottom
    inc eax
    movzx edx, info.dwSize.Y
    cmp eax, edx
    jbe bufferTall
    mov newSize.Y, ax
    mov grewBuffer, 1
bufferTall:
    cmp grewBuffer, 0
    je setWindow
    invoke SetConsoleScreenBufferSize, outputHandle, newSize
    test eax, eax
    jz fitDone
setWindow:
    invoke SetConsoleWindowInfo, outputHandle, 1, ADDR window
    test eax, eax
    jnz fitDone
    ; the window could not follow, so put the buffer back as it was
    cmp grewBuffer, 0
    je fitDone
    invoke SetConsoleScreenBufferSize, outputHandle, info.dwSize
fitDone:
    ret
FitConsoleWindow ENDP

; RefreshViewport - sample the visible window once per input, including scroll offsets
; in:  none
; out: EAX = 1 new window or retry needed, 0 unchanged
; clobbers: eax, ecx, edx, flags
RefreshViewport PROC
    LOCAL info:CONSOLE_SCREEN_BUFFER_INFO

    invoke GetConsoleScreenBufferInfo, outputHandle, ADDR info
    test eax, eax
    jz viewUnavailable
    mov eax, DWORD PTR info.srWindow.Left
    mov edx, DWORD PTR info.srWindow.Right
    cmp frameValid, 0
    je viewChanged
    cmp eax, DWORD PTR viewport.Left
    jne viewChanged
    cmp edx, DWORD PTR viewport.Right
    jne viewChanged
    xor eax, eax
    ret
viewChanged:
    mov DWORD PTR viewport.Left, eax
    mov DWORD PTR viewport.Right, edx
    movzx eax, viewport.Right
    movzx edx, viewport.Left
    sub eax, edx
    inc eax
    mov viewWidth, eax
    movzx eax, viewport.Bottom
    movzx edx, viewport.Top
    sub eax, edx
    inc eax
    mov viewHeight, eax
    jmp invalidateFrame
viewUnavailable:
    mov viewWidth, 0
    mov viewHeight, 0
invalidateFrame:
    mov frameValid, 0
    mov eax, 1
    ret
RefreshViewport ENDP

; ClearBackBuffer - erase the in-memory frame including unused margins
; in:  none
; out: none
; clobbers: eax, ecx, flags
ClearBackBuffer PROC USES edi
    mov edi, OFFSET backBuffer
    mov ecx, BUFFER_SIZE
    mov eax, BLANK_CELL
    cld
    rep stosd
    ret
ClearBackBuffer ENDP

; BufferAddress - locate a cell, rejecting negative coordinates as unsigned
; in:  screenX, screenY
; out: EAX = cell address or 0 if outside
; clobbers: eax, flags
BufferAddress PROC, screenX:DWORD, screenY:DWORD
    xor eax, eax
    cmp screenX, BUFFER_WIDTH
    jae addressDone
    cmp screenY, BUFFER_HEIGHT
    jae addressDone
    imul eax, screenY, BUFFER_WIDTH
    add eax, screenX
    lea eax, backBuffer[eax*SIZEOF CHAR_INFO]
addressDone:
    ret
BufferAddress ENDP

; PrintAt - append a coloured string up to the right edge of one row
; in:  screenX, screenY, ink, pText (zero-terminated ASCII)
; out: EAX = next column, unchanged on invalid input
; clobbers: eax, ecx, flags
PrintAt PROC USES esi edi, screenX:DWORD, screenY:DWORD, ink:DWORD, pText:PTR BYTE
    invoke BufferAddress, screenX, screenY
    mov edi, eax
    mov ecx, screenX
    test edi, edi
    jz stringDone
    mov esi, pText
    test esi, esi
    jz stringDone
    mov eax, ink
    shl eax, 16
    cld
nextGlyph:
    lodsb
    test al, al
    jz stringDone
    stosd
    inc ecx
    cmp ecx, BUFFER_WIDTH
    jb nextGlyph
stringDone:
    mov eax, ecx
    ret
PrintAt ENDP

; PrintGlyphsAt - replace the characters of one row but keep each cell's colours
; in:  screenX, screenY, pText (zero-terminated ASCII)
; out: EAX = next column, unchanged on invalid input
; clobbers: eax, ecx, flags
PrintGlyphsAt PROC USES esi edi, screenX:DWORD, screenY:DWORD, pText:PTR BYTE
    invoke BufferAddress, screenX, screenY
    mov edi, eax
    mov ecx, screenX
    test edi, edi
    jz glyphsDone
    mov esi, pText
    test esi, esi
    jz glyphsDone
    xor eax, eax
nextOverlay:
    mov al, [esi]
    test al, al
    jz glyphsDone
    inc esi
    mov [edi].CHAR_INFO.glyphWord, ax
    add edi, SIZEOF CHAR_INFO
    inc ecx
    cmp ecx, BUFFER_WIDTH
    jb nextOverlay
glyphsDone:
    mov eax, ecx
    ret
PrintGlyphsAt ENDP

; PutNumberAt - convert an unsigned DWORD to decimal and append it to a row
; in:  screenX, screenY, ink, number
; out: EAX = next column
; clobbers: eax, ecx, edx, flags
PutNumberAt PROC USES edi, screenX:DWORD, screenY:DWORD, ink:DWORD, number:DWORD
    LOCAL digits[11]:BYTE       ; ten decimal digits and the terminator

    lea edi, digits
    add edi, SIZEOF digits - 1
    mov BYTE PTR [edi], 0
    mov eax, number
    mov ecx, 10
convertDigit:
    xor edx, edx
    div ecx
    add dl, '0'
    dec edi
    mov [edi], dl
    test eax, eax
    jnz convertDigit
    invoke PrintAt, screenX, screenY, ink, edi
    ret
PutNumberAt ENDP

; PaintBlock - fill a rectangle clipped to the right and bottom of the frame
; in:  screenX, screenY, spanX, spanY, ink, glyph (ASCII)
; out: none
; clobbers: eax, ecx, edx, flags
PaintBlock PROC USES ebx esi edi, screenX:DWORD, screenY:DWORD, spanX:DWORD, spanY:DWORD, ink:DWORD, glyph:DWORD
    invoke BufferAddress, screenX, screenY
    test eax, eax
    jz blockDone
    mov edi, eax
    cmp spanX, 0
    jle blockDone
    cmp spanY, 0
    jle blockDone
    ; Compare against remaining space so even very large spans cannot wrap.
    mov ebx, BUFFER_WIDTH
    sub ebx, screenX
    cmp ebx, spanX
    jbe widthClipped
    mov ebx, spanX
widthClipped:
    mov esi, BUFFER_HEIGHT
    sub esi, screenY
    cmp esi, spanY
    jbe heightClipped
    mov esi, spanY
heightClipped:
    mov eax, ink
    shl eax, 16
    mov al, BYTE PTR glyph
    cld
paintStripe:
    mov edx, edi
    mov ecx, ebx
    rep stosd
    lea edi, [edx + BUFFER_WIDTH * SIZEOF CHAR_INFO]
    dec esi
    jnz paintStripe
blockDone:
    ret
PaintBlock ENDP

; VtPutByte - append one byte to the VT text being composed
; in:  value (low byte)
; out: none
; clobbers: eax, edx
VtPutByte PROC, value:DWORD
    mov edx, vtLength
    mov eax, value
    mov vtText[edx], al
    inc vtLength
    ret
VtPutByte ENDP

; VtPutNumber - append an unsigned number in decimal
; in:  value
; out: none
; clobbers: eax, ecx, edx, flags
VtPutNumber PROC USES ebx, value:DWORD
    mov eax, value
    mov ebx, 10
    xor ecx, ecx
nextDigit:
    ; digits come out last first, so stack them
    xor edx, edx
    div ebx
    add edx, '0'
    push edx
    inc ecx
    test eax, eax
    jnz nextDigit
storeDigit:
    pop eax
    mov edx, vtLength
    mov vtText[edx], al
    inc vtLength
    loop storeDigit
    ret
VtPutNumber ENDP

; VtPutColor - append the SGR parameters for one console colour
; in:  colour (0-15), base (30 foreground, 40 background)
; out: none
; clobbers: eax, ecx, edx, flags
VtPutColor PROC USES ebx, colour:DWORD, base:DWORD
    mov eax, colour
    mov ebx, vtRgb[eax*TYPE DWORD]
    cmp ebx, -1
    je terminalColor
    ; 38;2;r;g;b or 48;2;r;g;b from a COLORREF (00BBGGRRh)
    mov eax, base
    add eax, 8
    invoke VtPutNumber, eax
    invoke VtPutByte, ';'
    invoke VtPutByte, '2'
    invoke VtPutByte, ';'
    movzx eax, bl
    invoke VtPutNumber, eax
    invoke VtPutByte, ';'
    movzx eax, bh
    invoke VtPutNumber, eax
    invoke VtPutByte, ';'
    shr ebx, 16
    movzx eax, bl
    invoke VtPutNumber, eax
    ret
terminalColor:
    ; 30-37 / 40-47 for the dark colours, 90-97 / 100-107 for the bright ones
    mov ecx, colour
    and ecx, 7
    movzx eax, vtIndex[ecx]
    add eax, base
    test colour, 8
    jz darkColor
    add eax, 60
darkColor:
    invoke VtPutNumber, eax
    ret
VtPutColor ENDP

; WriteFrameBlockVT - WriteFrameBlock for a pseudo console: the cells as VT text
; in:  screenX, screenY (top-left of the window), sourceX, sourceY (in backBuffer), spanX, spanY
; out: EAX = 1 written (clipped to the window), 0 failed
; clobbers: eax, ecx, edx, flags
WriteFrameBlockVT PROC USES ebx esi edi, screenX:DWORD, screenY:DWORD, sourceX:DWORD, sourceY:DWORD, spanX:DWORD, spanY:DWORD
    LOCAL columns:DWORD, rows:DWORD, row:DWORD

    ; Clip to the window: a cell past the right edge would wrap onto the next row.
    mov eax, viewWidth
    sub eax, screenX
    jbe blockClipped
    cmp eax, spanX
    jbe widthReady
    mov eax, spanX
widthReady:
    mov columns, eax
    mov eax, viewHeight
    sub eax, screenY
    jbe blockClipped
    cmp eax, spanY
    jbe heightReady
    mov eax, spanY
heightReady:
    mov rows, eax
    mov vtLength, 0
    mov row, 0
nextVtRow:
    ; ESC [ row ; column H (1-based) moves to the start of the row
    invoke VtPutByte, 1Bh
    invoke VtPutByte, '['
    mov eax, screenY
    add eax, row
    inc eax
    invoke VtPutNumber, eax
    invoke VtPutByte, ';'
    mov eax, screenX
    inc eax
    invoke VtPutNumber, eax
    invoke VtPutByte, 'H'
    mov eax, sourceY
    add eax, row
    mov edx, BUFFER_WIDTH
    mul edx
    add eax, sourceX
    lea esi, backBuffer[eax*SIZEOF CHAR_INFO]
    mov ebx, columns
    mov edi, -1                 ; attribute last sent; none yet in this row
nextVtCell:
    ; send what is composed before one more cell could overflow vtText
    cmp vtLength, VT_TEXT_MAX - VT_CELL_MAX
    jb roomForCell
    invoke SendTerminalSequence, ADDR vtText, vtLength
    mov vtLength, 0
    test eax, eax
    jz blockFailed
roomForCell:
    movzx eax, [esi].CHAR_INFO.attributes
    cmp eax, edi
    je sameAttributes
    mov edi, eax
    ; ESC [ fg ; bg m
    invoke VtPutByte, 1Bh
    invoke VtPutByte, '['
    mov eax, edi
    and eax, 0Fh
    invoke VtPutColor, eax, 30
    invoke VtPutByte, ';'
    mov eax, edi
    shr eax, 4
    and eax, 0Fh
    invoke VtPutColor, eax, 40
    invoke VtPutByte, 'm'
sameAttributes:
    ; the glyph is the ANSI byte of WriteConsoleOutputA; never send control codes
    movzx eax, BYTE PTR [esi].CHAR_INFO.glyphWord
    cmp eax, ' '
    jae glyphReady
    mov eax, ' '
glyphReady:
    invoke VtPutByte, eax
    add esi, SIZEOF CHAR_INFO
    dec ebx
    jnz nextVtCell
    inc row
    mov eax, row
    cmp eax, rows
    jb nextVtRow
    ; ESC [ 0 m: later text uses the default colours again
    invoke VtPutByte, 1Bh
    invoke VtPutByte, '['
    invoke VtPutByte, '0'
    invoke VtPutByte, 'm'
    invoke SendTerminalSequence, ADDR vtText, vtLength
    mov vtLength, 0
    test eax, eax
    jz blockFailed
blockClipped:
    mov eax, 1
    ret
blockFailed:
    xor eax, eax
    ret
WriteFrameBlockVT ENDP

; WriteFrameBlock - submit a part of the buffer at a window-relative position, clipped to the view
; in:  screenX, screenY (inside the visible window), sourceX, sourceY, spanX, spanY (part of backBuffer)
; out: EAX = 1 complete, 0 failed or clipped during resize
; clobbers: eax, ecx, edx, flags
WriteFrameBlock PROC USES ebx esi, screenX:DWORD, screenY:DWORD, sourceX:DWORD, sourceY:DWORD, spanX:DWORD, spanY:DWORD
    LOCAL region:SMALL_RECT, sourceOrigin:COORD

    cmp vtFrames, 0
    je consoleCells
    invoke WriteFrameBlockVT, screenX, screenY, sourceX, sourceY, spanX, spanY
    ret
consoleCells:
    mov eax, sourceX
    mov sourceOrigin.X, ax
    mov eax, sourceY
    mov sourceOrigin.Y, ax
    ; Right and Bottom are inclusive. Keep the expected bounds across the API call.
    movzx eax, viewport.Left
    add eax, screenX
    mov region.Left, ax
    add eax, spanX
    dec eax
    movzx edx, viewport.Right
    cmp eax, edx
    jbe rightReady
    mov eax, edx
rightReady:
    mov region.Right, ax
    movzx eax, viewport.Top
    add eax, screenY
    mov region.Top, ax
    add eax, spanY
    dec eax
    movzx edx, viewport.Bottom
    cmp eax, edx
    jbe bottomReady
    mov eax, edx
bottomReady:
    mov region.Bottom, ax
    mov ebx, DWORD PTR region.Left
    mov esi, DWORD PTR region.Right
    invoke WriteConsoleOutputA, outputHandle, ADDR backBuffer, bufferSize, sourceOrigin, ADDR region
    test eax, eax
    jz incompleteBlock
    cmp ebx, DWORD PTR region.Left
    jne incompleteBlock
    cmp esi, DWORD PTR region.Right
    jne incompleteBlock
    mov eax, 1
    ret
incompleteBlock:
    xor eax, eax
    ret
WriteFrameBlock ENDP

; FindDirtyRect - compare backBuffer with frontBuffer and box the cells that changed
; in:  none
; out: EAX = 1 and dirtyLeft..dirtyBottom set if anything changed, 0 if the frames match
; clobbers: eax, ecx, edx, flags
FindDirtyRect PROC USES ebx esi edi
    mov dirtyLeft, BUFFER_WIDTH
    mov dirtyTop, BUFFER_HEIGHT
    mov dirtyRight, 0
    mov dirtyBottom, 0
    xor ebx, ebx                ; cell index
    xor ecx, ecx                ; column
    xor edx, edx                ; row
compareCell:
    mov eax, DWORD PTR backBuffer[ebx*SIZEOF CHAR_INFO]
    cmp eax, DWORD PTR frontBuffer[ebx*SIZEOF CHAR_INFO]
    je nextCell
    ; widen the box to include (column, row); rows only grow, so Bottom is always this row
    cmp ecx, dirtyLeft
    jae leftReady
    mov dirtyLeft, ecx
leftReady:
    cmp ecx, dirtyRight
    jbe rightKept
    mov dirtyRight, ecx
rightKept:
    cmp edx, dirtyTop
    jae topReady
    mov dirtyTop, edx
topReady:
    mov dirtyBottom, edx
nextCell:
    inc ebx
    inc ecx
    cmp ecx, BUFFER_WIDTH
    jb sameRow
    xor ecx, ecx
    inc edx
sameRow:
    cmp ebx, BUFFER_SIZE
    jb compareCell
    xor eax, eax
    cmp dirtyTop, BUFFER_HEIGHT
    je dirtyDone
    mov eax, 1
dirtyDone:
    ret
FindDirtyRect ENDP

; SaveFrontBuffer - remember the frame that is now on the console
; in:  none
; out: none
; clobbers: ecx, flags
SaveFrontBuffer PROC USES esi edi
    mov esi, OFFSET backBuffer
    mov edi, OFFSET frontBuffer
    mov ecx, BUFFER_SIZE
    cld
    rep movsd
    ret
SaveFrontBuffer ENDP

; PresentFrame - show the composed frame; only the changed cells once the console is in sync
; in:  none
; out: EAX = 1 complete, 0 unavailable or incomplete
; clobbers: eax, ecx, edx, flags
PresentFrame PROC USES esi edi
    cmp viewWidth, 0
    je frameFailed
    cmp viewHeight, 0
    je frameFailed
    cmp frameValid, 0
    je fullFrame
    ; Rewriting all 4,730 cells for a one-cell cursor move makes the console repaint
    ; the whole window, which shows as flicker. Send only the box around the changes.
    call FindDirtyRect
    test eax, eax
    jz frameComplete
    ; changes outside a compact window are not visible; WriteFrameBlock clips the far edges
    mov eax, dirtyLeft
    cmp eax, viewWidth
    jae changesHidden
    mov eax, dirtyTop
    cmp eax, viewHeight
    jae changesHidden
    mov esi, dirtyRight
    sub esi, dirtyLeft
    inc esi
    mov edi, dirtyBottom
    sub edi, dirtyTop
    inc edi
    invoke WriteFrameBlock, dirtyLeft, dirtyTop, dirtyLeft, dirtyTop, esi, edi
    test eax, eax
    jz frameFailed
changesHidden:
    call SaveFrontBuffer
    jmp frameComplete

fullFrame:
    invoke WriteFrameBlock, 0, 0, 0, 0, BUFFER_WIDTH, BUFFER_HEIGHT
    test eax, eax
    jz frameFailed
    ; the margin pass below reuses backBuffer, so save the frame first
    call SaveFrontBuffer
    ; A shifted, oversized viewport can expose old rows or columns outside the
    ; game area. Only on a viewport change, reuse the scratch frame for margins.
    cmp viewWidth, BUFFER_WIDTH
    ja clearMargins
    cmp viewHeight, BUFFER_HEIGHT
    jbe frameComplete
clearMargins:
    call ClearBackBuffer
    xor edi, edi
    mov esi, BUFFER_WIDTH
nextMargin:
    cmp esi, viewWidth
    jae nextMarginRow
    invoke WriteFrameBlock, esi, edi, 0, 0, BUFFER_WIDTH, BUFFER_HEIGHT
    test eax, eax
    jz frameFailed
    add esi, BUFFER_WIDTH
    jmp nextMargin
nextMarginRow:
    xor esi, esi
    add edi, BUFFER_HEIGHT
    cmp edi, viewHeight
    jb nextMargin
frameComplete:
    mov frameValid, 1
    mov eax, 1
    ret
frameFailed:
    mov frameValid, 0
    xor eax, eax
    ret
PresentFrame ENDP

; ShutdownRenderer - clear the game area and restore settings changed at startup (not the window size)
; in:  none
; out: none
; clobbers: eax, ecx, edx, flags
ShutdownRenderer PROC
    cmp outputHandle, 0
    je shutdownDone
    call RefreshViewport
    call ClearBackBuffer
    call PresentFrame
    cmp titleSaved, 0
    je restoreCursor
    invoke SetConsoleTitleA, ADDR savedTitle
restoreCursor:
    cmp cursorHidden, 0
    je restoreInput
    invoke SetConsoleCursorInfo, outputHandle, ADDR savedCursor
restoreInput:
    cmp paletteChanged, 0
    je restoreMode
    invoke SetBoardPalette, 1
restoreMode:
    cmp modeChanged, 0
    je shutdownDone
    invoke SetConsoleMode, inputHandle, savedInputMode
shutdownDone:
    ret
ShutdownRenderer ENDP
