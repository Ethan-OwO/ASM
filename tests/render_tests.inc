; These tests use the real scratch frame but never present it to the console.
.data
    edgeSample BYTE "XYZ",0

.code
; TestBuffer - check cell packing, row limits, clipped rectangles and the dirty box
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestBuffer PROC USES edi
    call ClearBackBuffer
    invoke BufferAddress, 0, 0
    cmp eax, OFFSET backBuffer
    jne bufferFailed
    invoke BufferAddress, BUFFER_WIDTH - 1, BUFFER_HEIGHT - 1
    mov edi, OFFSET backBuffer
    add edi, (BUFFER_SIZE - 1) * SIZEOF CHAR_INFO
    cmp eax, edi
    jne bufferFailed
    invoke BufferAddress, -1, 1
    test eax, eax
    jnz bufferFailed
    invoke BufferAddress, 0, -1
    test eax, eax
    jnz bufferFailed
    invoke BufferAddress, BUFFER_WIDTH, 0
    test eax, eax
    jnz bufferFailed
    invoke BufferAddress, 0, BUFFER_HEIGHT
    test eax, eax
    jnz bufferFailed

    invoke PrintAt, -1, 1, COLOR_P1, ADDR edgeSample
    invoke PaintBlock, BUFFER_WIDTH, 0, 1, 1, COLOR_P1, '#'
    invoke PaintBlock, 0, 0, -1, 1, COLOR_P1, '#'
    mov edi, OFFSET backBuffer
    mov eax, BLANK_CELL
    mov ecx, BUFFER_SIZE
    cld
    repe scasd
    jne bufferFailed

    invoke PrintAt, BUFFER_WIDTH - 1, 0, COLOR_TOP, ADDR edgeSample
    cmp eax, BUFFER_WIDTH
    jne bufferFailed
    mov edi, OFFSET backBuffer
    add edi, BUFFER_WIDTH * SIZEOF CHAR_INFO
    cmp DWORD PTR [edi - SIZEOF CHAR_INFO], (COLOR_TOP SHL 16) + 'X'
    jne bufferFailed
    cmp DWORD PTR [edi], BLANK_CELL
    jne bufferFailed
    invoke PutNumberAt, 0, 0, COLOR_BOTTOM, 10
    cmp DWORD PTR backBuffer, (COLOR_BOTTOM SHL 16) + '1'
    jne bufferFailed
    cmp DWORD PTR backBuffer[SIZEOF CHAR_INFO], (COLOR_BOTTOM SHL 16) + '0'
    jne bufferFailed

    invoke PaintBlock, BUFFER_WIDTH - 2, BUFFER_HEIGHT - 2, 7FFFFFFFh, 7FFFFFFFh, COLOR_LEFT, '#'
    mov edi, OFFSET backBuffer
    add edi, (BUFFER_SIZE - 2) * SIZEOF CHAR_INFO
    mov eax, (COLOR_LEFT SHL 16) + '#'
    cmp [edi], eax
    jne bufferFailed
    cmp [edi + SIZEOF CHAR_INFO], eax
    jne bufferFailed
    cmp [edi - BUFFER_WIDTH * SIZEOF CHAR_INFO], eax
    jne bufferFailed
    cmp DWORD PTR [edi - SIZEOF CHAR_INFO], BLANK_CELL
    jne bufferFailed
    cmp DWORD PTR [edi - (BUFFER_WIDTH - 2) * SIZEOF CHAR_INFO], BLANK_CELL
    jne bufferFailed

    ; dirty box: nothing after a save, then exactly the cells written since
    call SaveFrontBuffer
    call FindDirtyRect
    test eax, eax
    jnz bufferFailed
    invoke PrintAt, 5, 3, COLOR_P1, ADDR edgeSample
    invoke PaintBlock, 2, 10, 1, 1, COLOR_P1, '#'
    call FindDirtyRect
    test eax, eax
    jz bufferFailed
    cmp dirtyLeft, 2
    jne bufferFailed
    cmp dirtyTop, 3
    jne bufferFailed
    cmp dirtyRight, 7
    jne bufferFailed
    cmp dirtyBottom, 10
    jne bufferFailed
    mov eax, 1
    ret
bufferFailed:
    xor eax, eax
    ret
TestBuffer ENDP

; TestRenderer - check both layouts, selection layers, turn and last-action marks, read-only access
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestRenderer PROC USES ebx esi edi
    LOCAL fixture:GameState, snapshot:GameState, sel:SelectionState, action:GameAction
    LOCAL savedHalfBlocks:DWORD

    ; the pawn checks below use the half-block shape whichever terminal runs the tests
    mov eax, halfBlocksOk
    mov savedHalfBlocks, eax
    mov halfBlocksOk, 1

    lea ebx, fixture
    invoke InitializeGame, ebx, PLAYERS_4P
    mov fixture.wallAt, WALL_HORIZONTAL
    mov fixture.wallOwner, PLAYER_TWO
    mov esi, ebx
    lea edi, snapshot
    mov ecx, SIZEOF GameState
    cld
    rep movsb

    invoke ChooseLayout, COMPACT_WIDTH - 1, COMPACT_HEIGHT
    cmp layoutReady, 0
    jne renderFailed
    invoke ChooseLayout, BUFFER_WIDTH, BUFFER_HEIGHT
    invoke PrepareTurn, ebx
    invoke ResetSelection, ebx, FIRST_PLAYER, ADDR sel
    invoke DrawBoardSelection, ebx, ADDR sel, RESULT_OK
    ; the cursor starts on P2's own pawn: a white mark on a cell filled with P2's colour
    invoke MarkPosition, P2_START_ROW, P2_START_COL
    invoke BufferAddress, eax, edx
    mov esi, eax
    cmp DWORD PTR [esi], (COLOR_CURSOR SHL 16) + ' '
    jne renderFailed
    ; the pawn is a rounded square: half blocks over the start edge colour on its top
    ; row (the corners keep the cell colour), solid on the middle row
    invoke GridToScreen, P2_START_ROW, P2_START_COL
    invoke BufferAddress, eax, edx
    cmp DWORD PTR [eax + ((TILE_W - PAWN_W) / 2) * SIZEOF CHAR_INFO], (COLOR_BOTTOM SHL 16) + ' '
    jne renderFailed
    cmp DWORD PTR [eax + ((TILE_W - PAWN_W) / 2 + 1) * SIZEOF CHAR_INFO], (((COLOR_BOTTOM AND 0F0h) + COLOR_P2) SHL 16) + GLYPH_LOWER_HALF
    jne renderFailed
    cmp DWORD PTR [eax + (BUFFER_WIDTH + (TILE_W - PAWN_W) / 2) * SIZEOF CHAR_INFO], ((COLOR_P2 SHL 4) SHL 16) + ' '
    jne renderFailed
    ; stock rows: P2 is marked; P1's bar (after marker, name, goal) shows WALLS_4P walls
    invoke BufferAddress, panelX, ORIGIN_Y + 3 + PLAYER_TWO
    cmp DWORD PTR [eax], (COLOR_TITLE SHL 16) + '>'
    jne renderFailed
    mov eax, panelX
    add eax, 2 + 10 + 6
    invoke BufferAddress, eax, ORIGIN_Y + 3 + PLAYER_ONE
    cmp DWORD PTR [eax], (COLOR_P1 SHL 16) + '|'
    jne renderFailed
    cmp DWORD PTR [eax + (WALLS_4P - 1) * SIZEOF CHAR_INFO], (COLOR_P1 SHL 16) + '|'
    jne renderFailed
    cmp DWORD PTR [eax + WALLS_4P * SIZEOF CHAR_INFO], BLANK_CELL
    jne renderFailed

    ; walls are solid coloured spaces and the last one is striped, then the cell a pawn
    ; left gets a black mark; grooves and crossings
    mov action.actKind, ACTION_WALL
    mov action.actRow, 0
    mov action.actCol, 0
    invoke NoteLastAction, ADDR action, NO_CELL
    invoke DrawBoardSelection, ebx, NULL, RESULT_OK
    invoke BufferAddress, ORIGIN_X, ORIGIN_Y + TILE_H
    cmp DWORD PTR [eax], ((COLOR_WALL + COLOR_P2) SHL 16) + '='
    jne renderFailed
    mov action.actKind, ACTION_MOVE
    invoke NoteLastAction, ADDR action, CENTER_ROW * BOARD_COLS + CENTER_COL
    invoke DrawBoardSelection, ebx, NULL, RESULT_OK
    invoke BufferAddress, ORIGIN_X, ORIGIN_Y + TILE_H
    cmp DWORD PTR [eax], (COLOR_WALL SHL 16) + ' '
    jne renderFailed
    ; a groove beside a cell has the groove colour; the crossing below it gets the mark
    invoke GridToScreen, 1, 1
    add eax, TILE_W
    invoke BufferAddress, eax, edx
    mov ecx, grooveInk
    shl ecx, 16
    or ecx, ' '
    cmp [eax], ecx
    jne renderFailed
IF CROSSING_MARKS
    mov ecx, tileInk
    shl ecx, 16
    or ecx, ' '
ENDIF
    cmp [eax + TILE_H * BUFFER_WIDTH * SIZEOF CHAR_INFO], ecx
    jne renderFailed
    invoke MarkPosition, CENTER_ROW, CENTER_COL
    invoke BufferAddress, eax, edx
    cmp DWORD PTR [eax], (COLOR_TRAIL SHL 16) + ' '
    jne renderFailed
    ; a start edge fills its whole cell; the row below is a plain tile
    invoke BufferAddress, ORIGIN_X + TILE_W + GAP_W, ORIGIN_Y + TILE_H - 1
    cmp DWORD PTR [eax], (COLOR_TOP SHL 16) + ' '
    jne renderFailed
    mov ecx, tileInk
    shl ecx, 16
    or ecx, ' '
    cmp [eax + (GAP_H + 1) * BUFFER_WIDTH * SIZEOF CHAR_INFO], ecx
    jne renderFailed
    call ClearLastAction

    invoke ChooseLayout, COMPACT_WIDTH, COMPACT_HEIGHT
    invoke UpdateSelection, ADDR sel, CMD_UP
    invoke DrawBoardSelection, ebx, ADDR sel, RESULT_OK
    cmp DWORD PTR [esi], BLANK_CELL
    jne renderFailed
    invoke GridToScreen, P2_START_ROW - 1, P2_START_COL
    invoke BufferAddress, eax, edx
    cmp DWORD PTR [eax], (COLOR_CURSOR SHL 16) + ' '
    jne renderFailed

    invoke UpdateSelection, ADDR sel, CMD_TOGGLE_WALL
    mov sel.selRow, 0
    mov sel.selCol, 0
    invoke DrawBoardSelection, ebx, ADDR sel, ERR_WALL_OCCUPIED
    invoke BufferAddress, ORIGIN_X, ORIGIN_Y + SMALL_TILE_H
    cmp DWORD PTR [eax], (COLOR_WALL SHL 16) + ' '
    jne renderFailed
    invoke BufferAddress, ORIGIN_X - 3, ORIGIN_Y + SMALL_TILE_H
    cmp DWORD PTR [eax], (COLOR_INVALID SHL 16) + '!'
    jne renderFailed
    invoke BufferAddress, ORIGIN_X, footerY
    mov esi, eax
    cmp DWORD PTR [esi], (COLOR_INVALID SHL 16) + 'I'
    jne renderFailed
    invoke UpdateSelection, ADDR sel, CMD_RIGHT
    invoke UpdateSelection, ADDR sel, CMD_ROTATE_WALL
    invoke DrawBoardSelection, ebx, ADDR sel, RESULT_OK
    cmp DWORD PTR [esi], BLANK_CELL
    jne renderFailed
    invoke BufferAddress, ORIGIN_X + 2 * SMALL_TILE_W + GAP_W, ORIGIN_Y
    cmp DWORD PTR [eax], (COLOR_HINT SHL 16) + ' '
    jne renderFailed

    mov esi, ebx
    lea edi, snapshot
    mov ecx, SIZEOF GameState
    cld
    repe cmpsb
    jne renderFailed
    mov eax, savedHalfBlocks
    mov halfBlocksOk, eax
    mov eax, 1
    ret
renderFailed:
    mov eax, savedHalfBlocks
    mov halfBlocksOk, eax
    xor eax, eax
    ret
TestRenderer ENDP
