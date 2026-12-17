; Renderer owns the layout state below; rules never read it.
.data
    tileWidth       DWORD TILE_W
    tileHeight      DWORD TILE_H
    panelX          DWORD 0
    footerY         DWORD 0
    layoutReady     DWORD 0
    ; Only the local input loop reuses these results, until the next PrepareTurn.
    hintMoves       DWORD MAX_MOVES DUP(0)
    hintCount       DWORD 0
    previewRow      DWORD 0
    previewCol      DWORD 0
    previewWall     DWORD WALL_NONE
    previewResult   DWORD RESULT_OK
    boardTitle      BYTE "CROSSGRID",0
    local2Title     BYTE "LOCAL 2P MATCH",0
    local4Title     BYTE "LOCAL 4P MATCH",0
    online2Title    BYTE "ONLINE 2P MATCH",0
    online4Title    BYTE "ONLINE 4P MATCH",0
    youTag          BYTE "  YOU",0
    turnLabel       BYTE "TURN   >  ",0
    winnerLabel     BYTE "WINNER >  ",0
    stockHeader     BYTE "PLAYER      GOAL       WALLS",0
    tagP1           BYTE "P1",0
    tagP2           BYTE "P2",0
    tagP3           BYTE "P3",0
    tagP4           BYTE "P4",0
    nameP1          BYTE "P1  RED     ",0
    nameP2          BYTE "P2  BLUE    ",0
    nameP3          BYTE "P3  YELLOW  ",0
    nameP4          BYTE "P4  PURPLE  ",0
    goalUp          BYTE "Up         ",0
    goalRight       BYTE "Right      ",0
    goalDown        BYTE "Down       ",0
    goalLeft        BYTE "Left       ",0

    ; Indexed by seat, except goalTextBySide which uses DIR_*.
    playerInk       DWORD COLOR_P1, COLOR_P2, COLOR_P3, COLOR_P4
    pawnInk         DWORD COLOR_TOP, COLOR_BOTTOM, COLOR_LEFT, COLOR_RIGHT
    pawnTags        DWORD OFFSET tagP1, OFFSET tagP2, OFFSET tagP3, OFFSET tagP4
    playerNames     DWORD OFFSET nameP1, OFFSET nameP2, OFFSET nameP3, OFFSET nameP4
    goalTextBySide  DWORD OFFSET goalUp, OFFSET goalRight, OFFSET goalDown, OFFSET goalLeft
    ; local 2P, local 4P, online 2P, online 4P
    matchTitles     DWORD OFFSET local2Title, OFFSET local4Title, OFFSET online2Title, OFFSET online4Title

    moveHintFull    BYTE "[  ]",0
    moveHintSmall   BYTE "[]",0
    cursorLeftTag   BYTE ">",0
    cursorRightTag  BYTE "<",0
    cursorSmallTag  BYTE "><",0
    conflictRow     BYTE "!!",0
    conflictH       BYTE "H!",0
    conflictV       BYTE "V!",0
    fixedLabel      BYTE ".    Anchor    == ||  Fixed",0
    validLabel      BYTE "[ ]  Move      -- : Valid wall",0
    invalidLabel    BYTE "!!   Invalid wall preview",0
    keysTitle       BYTE "CONTROLS",0
    moveKeys        BYTE "WASD  Select    Enter  Confirm",0
    wallKeys        BYTE "F     Wall      R      Rotate",0
    cancelKeys      BYTE "Esc   Cancel / Pause",0
    noViewText      BYTE "Console too small. Enlarge the window and press any key (Esc: menu).",0
    errIllegalMove  BYTE "Illegal move: pick a green [ ] cell.",0
    errNoWalls      BYTE "No walls remaining.",0
    errWallOccupied BYTE "Invalid wall: anchor is already occupied.",0
    errWallOverlap  BYTE "Invalid wall: overlaps an adjacent wall.",0
    errWallBlocks   BYTE "Invalid wall: blocks a player's path to goal.",0
    errBadAction    BYTE "Action rejected.",0

.code
; ChooseLayout - derive board geometry from the current viewport
; in:  windowWidth, windowHeight
; out: layoutReady = 1 for a playable layout, 0 otherwise
; clobbers: flags
ChooseLayout PROC, windowWidth:DWORD, windowHeight:DWORD
    mov layoutReady, 0
    cmp windowWidth, COMPACT_WIDTH
    jb layoutDone
    cmp windowHeight, COMPACT_HEIGHT
    jb layoutDone
    mov layoutReady, 1
    cmp windowWidth, BUFFER_WIDTH
    jb compactView
    cmp windowHeight, BUFFER_HEIGHT
    jb compactView
    mov tileWidth, TILE_W
    mov tileHeight, TILE_H
    mov panelX, BUFFER_WIDTH - PANEL_W
    mov footerY, BUFFER_HEIGHT - FOOTER_H
    ret
compactView:
    mov tileWidth, SMALL_TILE_W
    mov tileHeight, SMALL_TILE_H
    mov panelX, COMPACT_WIDTH - PANEL_W
    mov footerY, COMPACT_HEIGHT - FOOTER_H
layoutDone:
    ret
ChooseLayout ENDP

; RefreshLayout - update the layout only when the viewport changes or a write failed
; in:  none
; out: EAX = 1 redraw needed, 0 unchanged
; clobbers: eax, ecx, edx, flags
RefreshLayout PROC
    call RefreshViewport
    test eax, eax
    jz layoutUnchanged
    invoke ChooseLayout, viewWidth, viewHeight
    mov eax, 1
layoutUnchanged:
    ret
RefreshLayout ENDP

; PrepareTurn - rebuild hints and invalidate the previous player's wall preview
; in:  pGame (read only, active turn)
; out: none
; clobbers: eax, ecx, edx, flags
PrepareTurn PROC, pGame:PTR GameState
    mov previewWall, WALL_NONE
    mov edx, pGame
    invoke BuildLegalMoves, edx, [edx].GameState.currentPlayer, ADDR hintMoves
    mov hintCount, eax
    ret
PrepareTurn ENDP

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

; DrawColumnLabels - print the 0-based column numbers above the board
; in:  none
; out: none
; clobbers: eax, ecx, edx, flags
DrawColumnLabels PROC USES esi
    xor esi, esi
nextColumnLabel:
    invoke GridToScreen, 0, esi
    mov ecx, tileWidth
    shr ecx, 1
    add eax, ecx
    dec eax
    invoke PutNumberAt, eax, ORIGIN_Y - 1, COLOR_TEXT, esi
    inc esi
    cmp esi, BOARD_COLS
    jb nextColumnLabel
    ret
DrawColumnLabels ENDP

; DrawBoardRow - draw one row: label, tiles, and inner corner dots
; in:  gridRow (valid row), playerCount
; out: none
; clobbers: eax, ecx, edx, flags
DrawBoardRow PROC USES ebx esi edi, gridRow:DWORD, playerCount:DWORD
    invoke GridToScreen, gridRow, 0
    mov ecx, tileHeight
    shr ecx, 1
    add edx, ecx
    invoke PutNumberAt, ORIGIN_X - 3, edx, COLOR_TEXT, gridRow

    xor esi, esi
drawNextCell:
    invoke GridToScreen, gridRow, esi
    mov ebx, eax
    mov edi, edx
    ; Top and bottom take priority at the four corners.
    mov ecx, COLOR_TOP
    cmp gridRow, P1_START_ROW
    je paintTile
    mov ecx, COLOR_BOTTOM
    cmp gridRow, P2_START_ROW
    je paintTile
    mov ecx, COLOR_TILE
    cmp playerCount, PLAYERS_4P
    jne paintTile
    test esi, esi
    jnz checkRightEdge
    mov ecx, COLOR_LEFT
    jmp paintTile
checkRightEdge:
    cmp esi, BOARD_COLS - 1
    jne paintTile
    mov ecx, COLOR_RIGHT
paintTile:
    invoke PaintBlock, ebx, edi, tileWidth, tileHeight, ecx, ' '
    cmp gridRow, WALL_ROWS
    jae advanceColumn
    cmp esi, WALL_COLS
    jae advanceColumn
    add ebx, tileWidth
    add edi, tileHeight
    invoke PaintBlock, ebx, edi, 1, 1, COLOR_MUTED, '.'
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
    invoke PrintAt, eax, edx, pawnInk[esi*TYPE DWORD], pawnTags[esi*TYPE DWORD]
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
    cmp eax, [edi].GameState.playerCount
    jae locateWall
    mov eax, playerInk[eax*TYPE DWORD]
    mov wallInk, eax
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

; DrawMoveHints - draw the current turn's landings, highlighting a compact selection
; in:  pSel (move mode)
; out: EAX = 1 if the compact cursor was drawn as a hint, 0 otherwise
; clobbers: eax, ecx, edx, flags
DrawMoveHints PROC USES ebx esi edi, pSel:PTR SelectionState
    LOCAL gridRow:DWORD, gridCol:DWORD, highlighted:DWORD

    mov highlighted, 0
    mov esi, pSel
    xor ebx, ebx
drawHintLoop:
    cmp ebx, hintCount
    jae hintsDone
    mov edi, hintMoves[ebx*TYPE DWORD]
    invoke IndexToCell, edi, ADDR gridRow, ADDR gridCol
    test eax, eax
    jz nextHint
    invoke GridToScreen, gridRow, gridCol
    mov ecx, tileHeight
    shr ecx, 1
    add edx, ecx
    cmp tileWidth, SMALL_TILE_W
    je drawSmallHint
    inc eax
    invoke PrintAt, eax, edx, COLOR_VALID, ADDR moveHintFull
    jmp nextHint
drawSmallHint:
    mov ecx, COLOR_VALID
    mov edi, gridRow
    cmp edi, [esi].SelectionState.selRow
    jne paintHint
    mov edi, gridCol
    cmp edi, [esi].SelectionState.selCol
    jne paintHint
    mov ecx, COLOR_VALID_CURSOR
    mov highlighted, 1
paintHint:
    invoke PrintAt, eax, edx, ecx, ADDR moveHintSmall
nextHint:
    inc ebx
    jmp drawHintLoop
hintsDone:
    mov eax, highlighted
    ret
DrawMoveHints ENDP

; DrawMoveCursor - draw cursor brackets around the selected cell in move mode
; in:  pGame (read only), pSel (SelectionState)
; out: none
; clobbers: eax, ecx, edx, flags
DrawMoveCursor PROC USES ebx esi edi, pGame:PTR GameState, pSel:PTR SelectionState
    mov esi, pSel
    mov ebx, [esi].SelectionState.selRow
    mov edi, [esi].SelectionState.selCol
    invoke IsInsideBoard, ebx, edi
    test eax, eax
    jz cursorDone
    invoke GridToScreen, ebx, edi
    mov ecx, tileHeight
    shr ecx, 1
    add edx, ecx
    mov ebx, eax
    mov edi, edx
    cmp tileWidth, SMALL_TILE_W
    je drawSmallCursor
    invoke PrintAt, ebx, edi, COLOR_TITLE, ADDR cursorLeftTag
    mov eax, ebx
    add eax, tileWidth
    dec eax
    invoke PrintAt, eax, edi, COLOR_TITLE, ADDR cursorRightTag
    ret
drawSmallCursor:
    ; A selected legal move was already handled by DrawMoveHints.
    invoke CellToIndex, [esi].SelectionState.selRow, [esi].SelectionState.selCol
    mov esi, eax
    invoke GetPlayerAt, pGame, esi
    cmp eax, NO_PLAYER
    je emptyCursor
    invoke PrintAt, ebx, edi, playerInk[eax*TYPE DWORD], pawnTags[eax*TYPE DWORD]
    ret
emptyCursor:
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
    mov edi, pGame
    mov ebx, [esi].SelectionState.selRow
    mov ecx, [esi].SelectionState.selCol
    invoke IsInsideAnchor, ebx, ecx
    test eax, eax
    jz previewDone

    ; PrepareTurn invalidates the key on a new game or turn. A rejected action
    ; leaves the board unchanged, so even a failed path search can be reused.
    mov ecx, [esi].SelectionState.selCol
    mov edx, [esi].SelectionState.selWall
    cmp ebx, previewRow
    jne checkPreview
    cmp ecx, previewCol
    jne checkPreview
    cmp edx, previewWall
    je colourPreview
checkPreview:
    mov previewRow, ebx
    mov previewCol, ecx
    mov previewWall, edx
    invoke ValidateWall, edi, [edi].GameState.currentPlayer, ebx, ecx, edx
    mov previewResult, eax
colourPreview:
    cmp previewResult, RESULT_OK
    jne invalidPreview
    mov previewInk, COLOR_VALID
    mov previewGlyph, '-'
    cmp [esi].SelectionState.selWall, WALL_VERTICAL
    jne drawPreviewSpan
    mov previewGlyph, ':'
    jmp drawPreviewSpan

invalidPreview:
    mov previewInk, COLOR_INVALID
    mov previewGlyph, '!'

drawPreviewSpan:
    invoke GridToScreen, ebx, [esi].SelectionState.selCol
    cmp [esi].SelectionState.selWall, WALL_HORIZONTAL
    jne previewVertical
    add edx, tileHeight
    mov ecx, tileWidth
    lea ecx, [ecx*2 + GAP_W]
    invoke PaintBlock, eax, edx, ecx, GAP_H, previewInk, previewGlyph
    jmp checkConflict
previewVertical:
    cmp [esi].SelectionState.selWall, WALL_VERTICAL
    jne previewDone
    add eax, tileWidth
    mov ecx, tileHeight
    lea ecx, [ecx*2 + GAP_H]
    invoke PaintBlock, eax, edx, GAP_W, ecx, previewInk, previewGlyph
checkConflict:
    cmp previewResult, RESULT_OK
    je previewDone
    ; Mark the anchor in the margins even when a fixed wall hides the preview.
    invoke GridToScreen, ebx, [esi].SelectionState.selCol
    mov ebx, eax
    add ebx, tileWidth
    add edx, tileHeight
    invoke PrintAt, ORIGIN_X - 3, edx, COLOR_INVALID, ADDR conflictRow
    mov ecx, OFFSET conflictH
    cmp [esi].SelectionState.selWall, WALL_HORIZONTAL
    je markColumn
    mov ecx, OFFSET conflictV
markColumn:
    invoke PrintAt, ebx, ORIGIN_Y - 1, COLOR_INVALID, ecx
previewDone:
    ret
DrawWallPreview ENDP

; DrawSelection - draw move hints and cursor, or the wall preview (no hints in wall mode)
; in:  pGame (read only), pSel (SelectionState; may be NULL)
; out: none
; clobbers: eax, ecx, edx, flags
DrawSelection PROC, pGame:PTR GameState, pSel:PTR SelectionState
    mov eax, pSel
    test eax, eax
    jz selectionDone
    mov edx, pGame
    cmp [edx].GameState.winner, NO_PLAYER
    jne selectionDone
    cmp [eax].SelectionState.selMode, SEL_WALL
    je showWallPreview
    invoke DrawMoveHints, eax
    test eax, eax
    jnz selectionDone
    invoke DrawMoveCursor, pGame, pSel
    ret
showWallPreview:
    invoke DrawWallPreview, pGame, pSel
selectionDone:
    ret
DrawSelection ENDP

; DrawPlayerBanner - print the active player or winner in their colour
; in:  screenX, screenY, playerId (active seat), pLabel
; out: none
; clobbers: eax, ecx, edx, flags
DrawPlayerBanner PROC USES esi, screenX:DWORD, screenY:DWORD, playerId:DWORD, pLabel:PTR BYTE
    mov esi, playerId
    invoke PrintAt, screenX, screenY, playerInk[esi*TYPE DWORD], pLabel
    invoke PrintAt, eax, screenY, playerInk[esi*TYPE DWORD], playerNames[esi*TYPE DWORD]
    ret
DrawPlayerBanner ENDP

; DrawStatus - side panel: turn/winner, goals, wall stock, legend, controls
; in:  pGame (read only)
; out: none
; clobbers: eax, ecx, edx, flags
DrawStatus PROC USES ebx esi edi, pGame:PTR GameState
    LOCAL stockY:DWORD

    mov esi, pGame
    ; title index: +1 for four players, +2 when online
    xor eax, eax
    cmp [esi].GameState.playerCount, PLAYERS_4P
    jne titleCountReady
    inc eax
titleCountReady:
    cmp netSeat, NO_PLAYER
    je showTitle
    add eax, 2
showTitle:
    invoke PrintAt, panelX, 0, COLOR_TITLE, matchTitles[eax*TYPE DWORD]
    mov eax, [esi].GameState.winner
    mov edx, OFFSET winnerLabel
    cmp eax, NO_PLAYER
    jne showBanner
    mov eax, [esi].GameState.currentPlayer
    mov edx, OFFSET turnLabel
showBanner:
    invoke DrawPlayerBanner, panelX, ORIGIN_Y, eax, edx
    invoke PrintAt, panelX, ORIGIN_Y + 2, COLOR_TEXT, ADDR stockHeader
    lea edi, [esi].GameState.players
    xor ebx, ebx
showStock:
    lea eax, [ebx + ORIGIN_Y + 3]
    mov stockY, eax
    invoke PrintAt, panelX, stockY, playerInk[ebx*TYPE DWORD], playerNames[ebx*TYPE DWORD]
    mov ecx, goalSideTable[ebx*TYPE DWORD]
    invoke PrintAt, eax, stockY, playerInk[ebx*TYPE DWORD], goalTextBySide[ecx*TYPE DWORD]
    invoke PutNumberAt, eax, stockY, playerInk[ebx*TYPE DWORD], [edi].PlayerState.remainingWalls
    ; online: mark your own seat (netSeat is NO_PLAYER in local games, so never matches)
    cmp ebx, netSeat
    jne stockLineDone
    invoke PrintAt, eax, stockY, playerInk[ebx*TYPE DWORD], ADDR youTag
stockLineDone:
    add edi, SIZEOF PlayerState
    inc ebx
    cmp ebx, [esi].GameState.playerCount
    jb showStock

    invoke PrintAt, panelX, ORIGIN_Y + 9, COLOR_TEXT, ADDR fixedLabel
    invoke PrintAt, panelX, ORIGIN_Y + 10, COLOR_VALID, ADDR validLabel
    invoke PrintAt, panelX, ORIGIN_Y + 11, COLOR_INVALID, ADDR invalidLabel
    invoke PrintAt, panelX, ORIGIN_Y + 13, COLOR_TITLE, ADDR keysTitle
    invoke PrintAt, panelX, ORIGIN_Y + 14, COLOR_TEXT, ADDR moveKeys
    invoke PrintAt, panelX, ORIGIN_Y + 15, COLOR_TEXT, ADDR wallKeys
    invoke PrintAt, panelX, ORIGIN_Y + 16, COLOR_TEXT, ADDR cancelKeys
    ret
DrawStatus ENDP

; DrawBoard - start a fresh frame with the base board or the size warning
; in:  pGame (read only)
; out: none
; clobbers: eax, ecx, edx, flags
DrawBoard PROC USES esi, pGame:PTR GameState
    call ClearBackBuffer
    cmp layoutReady, 0
    jne viewReady
    invoke PrintAt, 0, 0, COLOR_TEXT, ADDR noViewText
    ret
viewReady:
    invoke PrintAt, 1, 0, COLOR_TITLE, ADDR boardTitle
    call DrawColumnLabels
    xor esi, esi
drawNextRow:
    mov edx, pGame
    invoke DrawBoardRow, esi, [edx].GameState.playerCount
    inc esi
    cmp esi, BOARD_ROWS
    jb drawNextRow
    invoke DrawPlayers, pGame
    invoke DrawStatus, pGame
    ret
DrawBoard ENDP

; IsBoardVisible - accept gameplay input only after a complete presentation
; in:  none
; out: EAX = 1 board visible, 0 hidden or output failed
; clobbers: eax, flags
IsBoardVisible PROC
    mov eax, layoutReady
    and eax, frameValid
    ret
IsBoardVisible ENDP

; DrawActionMessage - print a brief error message at the footer after a rejected action
; in:  errCode (ERR_* from config.inc)
; out: none
; clobbers: eax, ecx, edx, flags
DrawActionMessage PROC, errCode:DWORD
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
    invoke PrintAt, ORIGIN_X, footerY, COLOR_INVALID, edx
messageDone:
    ret
DrawActionMessage ENDP

; DrawBoardSelection - compose the board and feedback before the caller presents it
; in:  pGame (read only), pSel (NULL for no selection), errCode
; out: none
; clobbers: eax, ecx, edx, flags
DrawBoardSelection PROC, pGame:PTR GameState, pSel:PTR SelectionState, errCode:DWORD
    invoke DrawBoard, pGame
    cmp layoutReady, 0
    je boardDone
    invoke DrawSelection, pGame, pSel
    ; Fixed walls always cover conflicting previews, with just one wall pass.
    invoke DrawWalls, pGame
    invoke DrawActionMessage, errCode
boardDone:
    ret
DrawBoardSelection ENDP

; DrawFooterMessage - put one message on the footer line of the frame being composed
; in:  ink, pText (at most FOOTER_W characters)
; out: none
; clobbers: eax, ecx, edx, flags
DrawFooterMessage PROC, ink:DWORD, pText:PTR BYTE
    cmp layoutReady, 0
    je footerHidden
    invoke PrintAt, ORIGIN_X, footerY, ink, pText
    ret
footerHidden:
    ; the window is too small for the board: print under the "enlarge the window" notice
    invoke PrintAt, 0, 2, ink, pText
    ret
DrawFooterMessage ENDP
