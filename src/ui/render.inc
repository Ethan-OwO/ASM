; Renderer owns the layout state below; rules never read it.
.data
    tileWidth       DWORD TILE_W
    tileHeight      DWORD TILE_H
    panelX          DWORD ?
    footerY         DWORD ?
    boardTitle      BYTE "CROSSGRID",0
    previewTitle    BYTE "LOCAL 2P MATCH",0
    playerOneTag    BYTE "P1",0
    playerTwoTag    BYTE "P2",0
    redTitle        BYTE "P1   RED    /  GOAL ROW ",0
    blueTitle       BYTE "P2   BLUE   /  GOAL ROW ",0
    redTurn         BYTE "TURN   >  P1  RED ",0
    blueTurn        BYTE "TURN   >  P2  BLUE",0
    redWinner       BYTE "WINNER >  P1  RED ",0
    blueWinner      BYTE "WINNER >  P2  BLUE",0
    stockLabel      BYTE "     Walls  ",0
    stockPad        BYTE "  ",0
    moveHintFull    BYTE "[  ]",0
    moveHintSmall   BYTE "[]",0
    cursorLeftTag   BYTE ">",0
    cursorRightTag  BYTE "<",0
    cursorSmallTag  BYTE "><",0
    fixedLabel      BYTE ".    Anchor    == ||  Fixed",0
    validLabel      BYTE "[ ]  Move      -- : Valid wall",0
    invalidLabel    BYTE "!!   Invalid wall preview",0
    keysTitle       BYTE "CONTROLS",0
    moveKeys        BYTE "WASD  Select    Enter  Confirm",0
    wallKeys        BYTE "F     Wall      R      Rotate",0
    cancelKeys      BYTE "Esc   Cancel / Pause",0
    noViewText      BYTE "Console too small or unavailable. Enlarge and restart.",0
    errIllegalMove  BYTE "Illegal move: pick a green [ ] cell.",0
    errNoWalls      BYTE "No walls remaining.",0
    errWallOccupied BYTE "Invalid wall: anchor is already occupied.",0
    errWallOverlap  BYTE "Invalid wall: overlaps an adjacent wall.",0
    errWallBlocks   BYTE "Invalid wall: blocks a player's path to goal.",0
    errBadAction    BYTE "Action rejected.",0

.code
; ChooseLayout - pick the full or the small layout for the visible window
; in:  none
; out: EAX = 1 layout chosen, 0 console unavailable or too small
; clobbers: eax, ecx, edx, flags
ChooseLayout PROC USES ebx esi edi
    LOCAL info:CONSOLE_SCREEN_BUFFER_INFO
    ; srWindow bounds are inclusive (+1). The scroll buffer can be larger than the window.

    invoke GetStdHandle, STD_OUTPUT_HANDLE
    mov ebx, eax
    invoke GetConsoleScreenBufferInfo, ebx, ADDR info
    test eax, eax
    jz layoutFailed
    movzx esi, info.srWindow.Right
    movzx eax, info.srWindow.Left
    sub esi, eax
    inc esi
    movzx edi, info.srWindow.Bottom
    movzx eax, info.srWindow.Top
    sub edi, eax
    inc edi

    ; Gotoxy takes DL/DH. Leave room for the panel and test output so the last character never scrolls.
    cmp esi, 255
    jbe checkViewHeight
    mov esi, 255
checkViewHeight:
    cmp edi, 255
    jbe checkMainView
    mov edi, 255
checkMainView:
    cmp esi, FOOTER_W
    jb layoutFailed
    cmp edi, ORIGIN_Y + PANEL_H + FOOTER_H
    jb layoutFailed
    cmp esi, ORIGIN_X + BOARD_W + PANEL_GAP + PANEL_W
    jb checkSmallView
    cmp edi, ORIGIN_Y + BOARD_H + FOOTER_H
    jb checkSmallView
    mov tileWidth, TILE_W
    mov tileHeight, TILE_H
    mov panelX, ORIGIN_X + BOARD_W + PANEL_GAP
    mov eax, BOARD_H
    jmp selectFooter
checkSmallView:
    cmp esi, ORIGIN_X + SMALL_BOARD_W + PANEL_GAP + PANEL_W
    jb layoutFailed
    cmp edi, ORIGIN_Y + SMALL_BOARD_H + FOOTER_H
    jb layoutFailed
    mov tileWidth, SMALL_TILE_W
    mov tileHeight, SMALL_TILE_H
    mov panelX, ORIGIN_X + SMALL_BOARD_W + PANEL_GAP
    mov eax, SMALL_BOARD_H
selectFooter:
    cmp eax, PANEL_H
    jae gotViewHeight
    mov eax, PANEL_H
gotViewHeight:
    add eax, ORIGIN_Y           ; leave four test lines and one line for WaitMsg
    mov footerY, eax
    mov eax, 1
    ret
layoutFailed:
    xor eax, eax
    ret
ChooseLayout ENDP

; GridToScreen - cell (row, col) -> top-left console position; every drawing uses this
; in:  gridRow, gridCol (inside the board)
; out: EAX = x, EDX = y
; clobbers: eax, edx, flags
GridToScreen PROC, gridRow:DWORD, gridCol:DWORD
    mov eax, tileWidth
    add eax, GAP_W
    imul eax, gridCol
    add eax, ORIGIN_X
    mov edx, tileHeight
    add edx, GAP_H
    imul edx, gridRow
    add edx, ORIGIN_Y
    ret
GridToScreen ENDP

; PositionAt - move the console cursor (narrowed to Irvine32 byte coordinates only here)
; in:  screenX, screenY
; out: none
; clobbers: eax, ecx, edx, flags
PositionAt PROC, screenX:DWORD, screenY:DWORD
    mov dl, BYTE PTR screenX
    mov dh, BYTE PTR screenY
    call Gotoxy
    ret
PositionAt ENDP

; PrintAt - print a string at a position in a colour
; in:  screenX, screenY, ink, pText
; out: none
; clobbers: eax, ecx, edx, flags
PrintAt PROC, screenX:DWORD, screenY:DWORD, ink:DWORD, pText:PTR BYTE
    invoke PositionAt, screenX, screenY
    mov eax, ink
    call SetTextColor
    mov edx, pText
    call WriteString
    ret
PrintAt ENDP

; PaintBlock - fill a rectangle with one character and colour (tile or wall)
; in:  screenX, screenY, spanX, spanY, ink, glyph (ASCII)
; out: none
; clobbers: eax, ecx, edx, flags (DF cleared)
PaintBlock PROC USES esi edi, screenX:DWORD, screenY:DWORD, spanX:DWORD, spanY:DWORD, ink:DWORD, glyph:DWORD
    LOCAL stripe[2 * TILE_W + GAP_W + 1]:BYTE
    ; the longest stripe is a horizontal wall; build it once, print it once per row

    mov ecx, spanX
    cmp ecx, SIZEOF stripe - 1
    ja blockDone
    lea edi, stripe
    mov eax, glyph
    cld
    rep stosb
    mov BYTE PTR [edi], 0
    mov eax, ink
    call SetTextColor
    xor esi, esi
paintStripe:
    cmp esi, spanY
    jae blockDone
    mov eax, screenY
    add eax, esi
    invoke PositionAt, screenX, eax
    lea edx, stripe
    call WriteString
    inc esi
    jmp paintStripe
blockDone:
    ret
PaintBlock ENDP

; DrawColumnLabels - print the 0-based column numbers above the board
; in:  none
; out: none
; clobbers: eax, ecx, edx, flags
DrawColumnLabels PROC USES esi
    mov eax, COLOR_TEXT
    call SetTextColor
    xor esi, esi
nextColumnLabel:
    invoke GridToScreen, 0, esi
    mov ecx, tileWidth
    shr ecx, 1
    add eax, ecx
    dec eax
    invoke PositionAt, eax, ORIGIN_Y - 1
    mov eax, esi
    call WriteDec
    inc esi
    cmp esi, BOARD_COLS
    jb nextColumnLabel
    ret
DrawColumnLabels ENDP

; DrawBoardRow - draw one row: label, tiles, and inner corner dots
; in:  gridRow (valid row)
; out: none
; clobbers: eax, ecx, edx, flags
DrawBoardRow PROC USES ebx esi edi, gridRow:DWORD
    LOCAL tileInk:DWORD
    ; start rows get their side colour; no dots on the right and bottom edges

    mov tileInk, COLOR_TILE
    cmp gridRow, P1_START_ROW
    jne checkBottomRow
    mov tileInk, COLOR_TOP
checkBottomRow:
    cmp gridRow, P2_START_ROW
    jne drawRowLabel
    mov tileInk, COLOR_BOTTOM
drawRowLabel:
    invoke GridToScreen, gridRow, 0
    mov ecx, tileHeight
    shr ecx, 1
    add edx, ecx
    invoke PositionAt, ORIGIN_X - 3, edx
    mov eax, COLOR_TEXT
    call SetTextColor
    mov eax, gridRow
    call WriteDec

    xor esi, esi
drawNextCell:
    invoke GridToScreen, gridRow, esi
    mov ebx, eax
    mov edi, edx
    invoke PaintBlock, ebx, edi, tileWidth, tileHeight, tileInk, ' '
    cmp gridRow, WALL_ROWS
    jae advanceColumn
    cmp esi, WALL_COLS
    jae advanceColumn
    add ebx, tileWidth
    add edi, tileHeight
    invoke PositionAt, ebx, edi
    mov eax, COLOR_MUTED
    call SetTextColor
    mov al, '.'
    call WriteChar
advanceColumn:
    inc esi
    cmp esi, BOARD_COLS
    jb drawNextCell
    ret
DrawBoardRow ENDP

; DrawPlayers - draw each active pawn tag centred on its cell
; in:  pGame (read only)
; out: none
; clobbers: eax, ecx, edx, flags
DrawPlayers PROC USES esi edi, pGame:PTR GameState
    LOCAL gridRow:DWORD, gridCol:DWORD

    mov edi, pGame
    lea edi, [edi].GameState.players
    xor esi, esi
drawPawn:
    invoke IndexToCell, [edi].PlayerState.cellId, ADDR gridRow, ADDR gridCol
    test eax, eax
    jz nextPawn
    invoke GridToScreen, gridRow, gridCol
    mov ecx, tileWidth
    shr ecx, 1
    add eax, ecx
    dec eax
    mov ecx, tileHeight
    shr ecx, 1
    add edx, ecx
    cmp esi, PLAYER_ONE
    jne drawBluePawn
    invoke PrintAt, eax, edx, COLOR_TOP, ADDR playerOneTag
    jmp nextPawn
drawBluePawn:
    invoke PrintAt, eax, edx, COLOR_BOTTOM, ADDR playerTwoTag
nextPawn:
    add edi, SIZEOF PlayerState
    inc esi
    mov eax, pGame
    cmp esi, [eax].GameState.playerCount
    jb drawPawn
    ret
DrawPlayers ENDP

; DrawWalls - draw every placed wall, coloured by owner
; in:  pGame (read only)
; out: none
; clobbers: eax, ecx, edx, flags
DrawWalls PROC USES ebx esi edi, pGame:PTR GameState
    LOCAL wallInk:DWORD
    ; walls with no owner (test fixtures) use a neutral colour

    mov edi, pGame
    xor esi, esi
drawAnchor:
    movzx ebx, [edi+esi].GameState.wallAt
    cmp ebx, WALL_NONE
    je nextWall
    mov wallInk, COLOR_TEXT
    movzx eax, [edi+esi].GameState.wallOwner
    cmp eax, PLAYER_ONE
    jne checkBlueWall
    mov wallInk, COLOR_P1
checkBlueWall:
    cmp eax, PLAYER_TWO
    jne locateWall
    mov wallInk, COLOR_P2
locateWall:
    mov eax, esi
    xor edx, edx
    mov ecx, WALL_COLS
    div ecx
    invoke GridToScreen, eax, edx
    cmp ebx, WALL_HORIZONTAL
    jne drawVertical
    add edx, tileHeight
    mov ecx, tileWidth
    lea ecx, [ecx*2 + GAP_W]
    invoke PaintBlock, eax, edx, ecx, GAP_H, wallInk, '='
    jmp nextWall
drawVertical:
    cmp ebx, WALL_VERTICAL
    jne nextWall
    add eax, tileWidth
    mov ecx, tileHeight
    lea ecx, [ecx*2 + GAP_H]
    invoke PaintBlock, eax, edx, GAP_W, ecx, wallInk, '|'
nextWall:
    inc esi
    cmp esi, WALL_COUNT
    jb drawAnchor
    ret
DrawWalls ENDP

; DrawMoveHints - highlight all legal move targets for the active player
; in:  pGame (read only)
; out: none
; clobbers: eax, ecx, edx, flags
DrawMoveHints PROC USES ebx esi edi, pGame:PTR GameState
    LOCAL moves[MAX_MOVES]:DWORD, moveCount:DWORD, gridRow:DWORD, gridCol:DWORD

    mov esi, pGame
    cmp [esi].GameState.winner, NO_PLAYER
    jne hintsDone
    mov ebx, [esi].GameState.currentPlayer
    invoke BuildLegalMoves, esi, ebx, ADDR moves
    mov moveCount, eax
    xor ebx, ebx
drawHintLoop:
    cmp ebx, moveCount
    jae hintsDone
    mov edi, moves[ebx*TYPE DWORD]
    invoke IndexToCell, edi, ADDR gridRow, ADDR gridCol
    test eax, eax
    jz nextHint
    invoke GridToScreen, gridRow, gridCol
    mov ecx, tileHeight
    shr ecx, 1
    add edx, ecx
    cmp tileWidth, 4
    jb drawSmallHint
    inc eax
    invoke PrintAt, eax, edx, COLOR_VALID, ADDR moveHintFull
    jmp nextHint
drawSmallHint:
    invoke PrintAt, eax, edx, COLOR_VALID, ADDR moveHintSmall
nextHint:
    inc ebx
    jmp drawHintLoop
hintsDone:
    ret
DrawMoveHints ENDP

; DrawMoveCursor - draw cursor brackets around the selected cell in move mode
; in:  pGame (read only), pSel (SelectionState)
; out: none
; clobbers: eax, ecx, edx, flags
DrawMoveCursor PROC USES ebx esi edi, pGame:PTR GameState, pSel:PTR SelectionState
    mov esi, pSel
    test esi, esi
    jz cursorDone
    cmp [esi].SelectionState.mode, MODE_MOVE
    jne cursorDone
    mov eax, pGame
    cmp [eax].GameState.winner, NO_PLAYER
    jne cursorDone
    mov ebx, [esi].SelectionState.cursorRow
    mov edi, [esi].SelectionState.cursorCol
    invoke IsInsideBoard, ebx, edi
    test eax, eax
    jz cursorDone
    invoke GridToScreen, ebx, edi
    mov ecx, tileHeight
    shr ecx, 1
    add edx, ecx
    mov ebx, eax
    mov edi, edx
    cmp tileWidth, 4
    jb drawSmallCursor
    invoke PrintAt, ebx, edi, COLOR_TITLE, ADDR cursorLeftTag
    mov eax, ebx
    add eax, tileWidth
    dec eax
    invoke PrintAt, eax, edi, COLOR_TITLE, ADDR cursorRightTag
    ret
drawSmallCursor:
    invoke CellToIndex, [esi].SelectionState.cursorRow, [esi].SelectionState.cursorCol
    invoke GetPlayerAt, pGame, eax
    cmp eax, NO_PLAYER
    jne cursorDone
    invoke PrintAt, ebx, edi, COLOR_TITLE, ADDR cursorSmallTag
cursorDone:
    ret
DrawMoveCursor ENDP

; DrawWallPreview - draw a wall preview coloured by ValidateWall result
; in:  pGame (read only), pSel (SelectionState)
; out: none
; clobbers: eax, ecx, edx, flags
DrawWallPreview PROC USES ebx esi edi, pGame:PTR GameState, pSel:PTR SelectionState
    LOCAL previewInk:DWORD, previewGlyph:DWORD

    mov esi, pSel
    test esi, esi
    jz previewDone
    cmp [esi].SelectionState.mode, MODE_WALL
    jne previewDone
    mov edi, pGame
    cmp [edi].GameState.winner, NO_PLAYER
    jne previewDone
    mov ebx, [esi].SelectionState.cursorRow
    mov ecx, [esi].SelectionState.cursorCol
    invoke IsInsideAnchor, ebx, ecx
    test eax, eax
    jz previewDone

    mov eax, [edi].GameState.currentPlayer
    mov ecx, [esi].SelectionState.cursorCol
    mov edx, [esi].SelectionState.wallKind
    invoke ValidateWall, edi, eax, ebx, ecx, edx
    cmp eax, RESULT_OK
    jne invalidPreview
    mov previewInk, COLOR_VALID
    mov previewGlyph, '-'
    cmp [esi].SelectionState.wallKind, WALL_VERTICAL
    jne drawPreviewSpan
    mov previewGlyph, ':'
    jmp drawPreviewSpan

invalidPreview:
    mov previewInk, COLOR_INVALID
    mov previewGlyph, '!'

drawPreviewSpan:
    invoke GridToScreen, ebx, [esi].SelectionState.cursorCol
    cmp [esi].SelectionState.wallKind, WALL_HORIZONTAL
    jne previewVertical
    add edx, tileHeight
    mov ecx, tileWidth
    lea ecx, [ecx*2 + GAP_W]
    invoke PaintBlock, eax, edx, ecx, GAP_H, previewInk, previewGlyph
    ret
previewVertical:
    cmp [esi].SelectionState.wallKind, WALL_VERTICAL
    jne previewDone
    add eax, tileWidth
    mov ecx, tileHeight
    lea ecx, [ecx*2 + GAP_H]
    invoke PaintBlock, eax, edx, GAP_W, ecx, previewInk, previewGlyph
previewDone:
    ret
DrawWallPreview ENDP

; DrawSelection - draw hints, move cursor or wall preview for the current selection
; in:  pGame (read only), pSel (SelectionState; may be NULL)
; out: none
; clobbers: eax, ecx, edx, flags
DrawSelection PROC USES edi, pGame:PTR GameState, pSel:PTR SelectionState
    mov eax, pSel
    test eax, eax
    jz selectionDone
    mov edx, pGame
    cmp [edx].GameState.winner, NO_PLAYER
    jne selectionDone
    call GetTextColor
    movzx edi, al
    mov eax, pSel
    cmp [eax].SelectionState.mode, MODE_WALL
    je showWallPreview
    invoke DrawMoveHints, pGame
    invoke DrawMoveCursor, pGame, pSel
    jmp finishSelection
showWallPreview:
    invoke DrawWallPreview, pGame, pSel
finishSelection:
    invoke PositionAt, 0, footerY
    mov eax, edi
    call SetTextColor
selectionDone:
    ret
DrawSelection ENDP

; DrawStatus - side panel: turn/winner, goals, wall stock, legend, controls
; in:  pGame (read only)
; out: none
; clobbers: eax, ecx, edx, flags
DrawStatus PROC USES esi edi, pGame:PTR GameState
    mov esi, pGame
    lea edi, [esi].GameState.players
    invoke PrintAt, panelX, 0, COLOR_TITLE, ADDR previewTitle
    mov eax, [esi].GameState.winner
    cmp eax, NO_PLAYER
    je showActiveTurn
    cmp eax, PLAYER_ONE
    jne showBlueWinner
    invoke PrintAt, panelX, ORIGIN_Y, COLOR_P1, ADDR redWinner
    jmp showStocks
showBlueWinner:
    invoke PrintAt, panelX, ORIGIN_Y, COLOR_P2, ADDR blueWinner
    jmp showStocks
showActiveTurn:
    cmp [esi].GameState.currentPlayer, PLAYER_ONE
    jne showBlueTurn
    invoke PrintAt, panelX, ORIGIN_Y, COLOR_P1, ADDR redTurn
    jmp showStocks
showBlueTurn:
    invoke PrintAt, panelX, ORIGIN_Y, COLOR_P2, ADDR blueTurn
showStocks:
    invoke PrintAt, panelX, ORIGIN_Y + 3, COLOR_P1, ADDR redTitle
    mov eax, P1_GOAL_ROW
    call WriteDec
    invoke PrintAt, panelX, ORIGIN_Y + 4, COLOR_TEXT, ADDR stockLabel
    mov eax, [edi].PlayerState.remainingWalls
    call WriteDec
    mov edx, OFFSET stockPad
    call WriteString
    add edi, SIZEOF PlayerState
    invoke PrintAt, panelX, ORIGIN_Y + 6, COLOR_P2, ADDR blueTitle
    mov eax, P2_GOAL_ROW
    call WriteDec
    invoke PrintAt, panelX, ORIGIN_Y + 7, COLOR_TEXT, ADDR stockLabel
    mov eax, [edi].PlayerState.remainingWalls
    call WriteDec
    mov edx, OFFSET stockPad
    call WriteString
    invoke PrintAt, panelX, ORIGIN_Y + 9, COLOR_TEXT, ADDR fixedLabel
    invoke PrintAt, panelX, ORIGIN_Y + 10, COLOR_VALID, ADDR validLabel
    invoke PrintAt, panelX, ORIGIN_Y + 11, COLOR_INVALID, ADDR invalidLabel
    invoke PrintAt, panelX, ORIGIN_Y + 13, COLOR_TITLE, ADDR keysTitle
    invoke PrintAt, panelX, ORIGIN_Y + 14, COLOR_TEXT, ADDR moveKeys
    invoke PrintAt, panelX, ORIGIN_Y + 15, COLOR_TEXT, ADDR wallKeys
    invoke PrintAt, panelX, ORIGIN_Y + 16, COLOR_TEXT, ADDR cancelKeys
    ret
DrawStatus ENDP

; DrawBoard - clear the screen and draw the board, walls, move hints, pawns and panel
; in:  pGame (read only)
; out: none
; clobbers: eax, ecx, edx, flags
DrawBoard PROC USES esi edi, pGame:PTR GameState
    ; restores the text colour and leaves the cursor at the footer (test output area)
    call ChooseLayout
    test eax, eax
    jnz viewReady
    mov edx, OFFSET noViewText
    call WriteString
    call Crlf
    ret
viewReady:
    call GetTextColor
    movzx edi, al
    mov eax, COLOR_TEXT
    call SetTextColor
    call Clrscr
    invoke PrintAt, 1, 0, COLOR_TITLE, ADDR boardTitle
    call DrawColumnLabels
    xor esi, esi
drawNextRow:
    invoke DrawBoardRow, esi
    inc esi
    cmp esi, BOARD_ROWS
    jb drawNextRow
    invoke DrawWalls, pGame
    invoke DrawMoveHints, pGame
    invoke DrawPlayers, pGame
    invoke DrawStatus, pGame
    invoke PositionAt, 0, footerY
    mov eax, edi
    call SetTextColor
    ret
DrawBoard ENDP

; DrawBoardSelection - redraw the full board and overlay the active selection state
; in:  pGame (read only), pSel (SelectionState; may be NULL)
; out: none
; clobbers: eax, ecx, edx, flags
DrawBoardSelection PROC USES edi, pGame:PTR GameState, pSel:PTR SelectionState
    invoke DrawBoard, pGame
    mov eax, pSel
    test eax, eax
    jz boardSelectionDone
    call ChooseLayout
    test eax, eax
    jz boardSelectionDone
    call GetTextColor
    movzx edi, al
    invoke DrawSelection, pGame, pSel
    invoke PositionAt, 0, footerY
    mov eax, edi
    call SetTextColor
boardSelectionDone:
    ret
DrawBoardSelection ENDP

; DrawActionMessage - print a brief error message at the footer after a rejected action
; in:  errCode (ERR_* from config.inc)
; out: none
; clobbers: eax, ecx, edx, flags
DrawActionMessage PROC USES edi, errCode:DWORD
    mov eax, errCode
    cmp eax, RESULT_OK
    je messageDone
    lea edx, errBadAction
    cmp eax, ERR_ILLEGAL_MOVE
    jne checkErrNoWalls
    lea edx, errIllegalMove
    jmp printErrMsg
checkErrNoWalls:
    cmp eax, ERR_NO_WALLS_LEFT
    jne checkErrOccupied
    lea edx, errNoWalls
    jmp printErrMsg
checkErrOccupied:
    cmp eax, ERR_WALL_OCCUPIED
    jne checkErrOverlap
    lea edx, errWallOccupied
    jmp printErrMsg
checkErrOverlap:
    cmp eax, ERR_WALL_OVERLAP
    jne checkErrBlocks
    lea edx, errWallOverlap
    jmp printErrMsg
checkErrBlocks:
    cmp eax, ERR_WALL_BLOCKS_PATH
    jne printErrMsg
    lea edx, errWallBlocks
printErrMsg:
    push edx
    call GetTextColor
    movzx edi, al
    pop edx
    invoke PrintAt, ORIGIN_X, footerY, COLOR_INVALID, edx
    mov eax, footerY
    inc eax
    invoke PositionAt, 0, eax
    mov eax, edi
    call SetTextColor
messageDone:
    ret
DrawActionMessage ENDP
