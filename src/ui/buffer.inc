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
IFNDEF SetConsoleWindowInfo
SetConsoleWindowInfo PROTO STDCALL, hOutput:HANDLE, isAbsolute:DWORD, pWindow:PTR SMALL_RECT
ENDIF
IF (SIZEOF CHAR_INFO NE 4) OR (SIZEOF COORD NE 4) OR (SIZEOF SMALL_RECT NE 8)
    .ERR <Unexpected console structure size>
ENDIF

BLANK_CELL EQU (COLOR_TEXT SHL 16) + ' '
.data?
    backBuffer      CHAR_INFO BUFFER_SIZE DUP(<>)
    savedCursor     CONSOLE_CURSOR_INFO <>
    savedTitle      BYTE CONSOLE_TITLE_MAX DUP(?)
    viewport        SMALL_RECT <>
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
    bufferSize      COORD <BUFFER_WIDTH, BUFFER_HEIGHT>
    bufferOrigin    COORD <0, 0>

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

; WriteFrameBlock - submit the buffer at a window-relative position, clipped to the view
; in:  screenX, screenY (inside the visible window)
; out: EAX = 1 complete, 0 failed or clipped during resize
; clobbers: eax, ecx, edx, flags
WriteFrameBlock PROC USES ebx esi, screenX:DWORD, screenY:DWORD
    LOCAL region:SMALL_RECT

    ; Right and Bottom are inclusive. Keep the expected bounds across the API call.
    movzx eax, viewport.Left
    add eax, screenX
    mov region.Left, ax
    add eax, BUFFER_WIDTH - 1
    movzx edx, viewport.Right
    cmp eax, edx
    jbe rightReady
    mov eax, edx
rightReady:
    mov region.Right, ax
    movzx eax, viewport.Top
    add eax, screenY
    mov region.Top, ax
    add eax, BUFFER_HEIGHT - 1
    movzx edx, viewport.Bottom
    cmp eax, edx
    jbe bottomReady
    mov eax, edx
bottomReady:
    mov region.Bottom, ax
    mov ebx, DWORD PTR region.Left
    mov esi, DWORD PTR region.Right
    invoke WriteConsoleOutputA, outputHandle, ADDR backBuffer, bufferSize, bufferOrigin, ADDR region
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

; PresentFrame - write the complete game area once, including the compact margins
; in:  none
; out: EAX = 1 complete, 0 unavailable or incomplete
; clobbers: eax, ecx, edx, flags
PresentFrame PROC USES esi edi
    cmp viewWidth, 0
    je frameFailed
    cmp viewHeight, 0
    je frameFailed
    invoke WriteFrameBlock, 0, 0
    test eax, eax
    jz frameFailed
    cmp frameValid, 0
    jne frameComplete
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
    invoke WriteFrameBlock, esi, edi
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
    cmp modeChanged, 0
    je shutdownDone
    invoke SetConsoleMode, inputHandle, savedInputMode
shutdownDone:
    ret
ShutdownRenderer ENDP
