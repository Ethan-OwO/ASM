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
    ; The last committed action, marked on the board until the next one (NoteLastAction)
    lastFromCell    DWORD NO_CELL
    lastWallIndex   DWORD NO_ANCHOR
    boardTitle      BYTE "CROSSGRID",0
    smallViewHint   BYTE "Small view: maximise the window or press F11",0
    local2Title     BYTE "LOCAL 2P MATCH",0
    local4Title     BYTE "LOCAL 4P MATCH",0
    online2Title    BYTE "ONLINE 2P MATCH",0
    online4Title    BYTE "ONLINE 4P MATCH",0
    youTag          BYTE " YOU",0
    turnMarker      BYTE "> ",0
    noMarker        BYTE "  ",0
    turnLabel       BYTE "TURN   >  ",0
    winnerLabel     BYTE "WINNER >  ",0
    stockHeader     BYTE "  PLAYER    GOAL  WALLS",0
    nameP1          BYTE "P1  RED     ",0
    nameP2          BYTE "P2  BLUE    ",0
    nameP3          BYTE "P3  YELLOW  ",0
    nameP4          BYTE "P4  PURPLE  ",0
    stockP1         BYTE "P1 RED    ",0
    stockP2         BYTE "P2 BLUE   ",0
    stockP3         BYTE "P3 YELLOW ",0
    stockP4         BYTE "P4 PURPLE ",0
    goalUp          BYTE "Up    ",0
    goalRight       BYTE "Right ",0
    goalDown        BYTE "Down  ",0
    goalLeft        BYTE "Left  ",0

    ; Indexed by seat, except goalTextBySide which uses DIR_*.
    playerInk       DWORD COLOR_P1, COLOR_P2, COLOR_P3, COLOR_P4
    playerNames     DWORD OFFSET nameP1, OFFSET nameP2, OFFSET nameP3, OFFSET nameP4
    stockNames      DWORD OFFSET stockP1, OFFSET stockP2, OFFSET stockP3, OFFSET stockP4
    goalTextBySide  DWORD OFFSET goalUp, OFFSET goalRight, OFFSET goalDown, OFFSET goalLeft
    ; local 2P, local 4P, online 2P, online 4P
    matchTitles     DWORD OFFSET local2Title, OFFSET local4Title, OFFSET online2Title, OFFSET online4Title

    legendTitle     BYTE "LEGEND",0
    legendTile      BYTE "    ",0
    moveLabel       BYTE "Move",0
    lastMoveLabel   BYTE "Last move",0
    wallLabel       BYTE "Wall",0
    lastWallLabel   BYTE "Last wall",0
    validLabel      BYTE "Valid",0
    invalidLabel    BYTE "Invalid",0
    keysTitle       BYTE "CONTROLS",0
    keyMove         BYTE " WASD ",0
    keyEnter        BYTE " Enter ",0
    keyWall         BYTE " F ",0
    keyRotate       BYTE " R ",0
    keyEsc          BYTE " Esc ",0
    selectLabel     BYTE "Select",0
    confirmLabel    BYTE "Confirm",0
    rotateLabel     BYTE "Rotate",0
    cancelLabel     BYTE "Cancel / Pause",0
    noViewText      BYTE "Console too small. Enlarge the window and press any key (Esc: menu).",0
    errIllegalMove  BYTE "Illegal move: pick a cell with a green mark.",0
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

; ClearLastAction - forget the last action, so a new game starts with no marks
; in:  none
; out: none
; clobbers: none
ClearLastAction PROC
    mov lastFromCell, NO_CELL
    mov lastWallIndex, NO_ANCHOR
    ret
ClearLastAction ENDP

; NoteLastAction - remember a committed action so the following frames can mark it
; in:  pAction (a move or wall that ApplyAction accepted), fromCell (the mover's cell before it)
; out: none
; clobbers: eax, ecx, edx, flags
NoteLastAction PROC, pAction:PTR GameAction, fromCell:DWORD
    ; display state only: it lives here, not in GameState, and is never sent online
    call ClearLastAction
    mov edx, pAction
    mov eax, [edx].GameAction.actKind
    cmp eax, ACTION_MOVE
    jne noteWall
    mov eax, fromCell
    mov lastFromCell, eax
    ret
noteWall:
    cmp eax, ACTION_WALL
    jne noteDone
    invoke AnchorToIndex, [edx].GameAction.actRow, [edx].GameAction.actCol
    mov lastWallIndex, eax
noteDone:
    ret
NoteLastAction ENDP

; FocusSeat - the seat the screen points at: the winner, or the player on turn
; in:  pGame (read only)
; out: EAX = seat
; clobbers: eax, edx, flags
FocusSeat PROC, pGame:PTR GameState
    mov edx, pGame
    mov eax, [edx].GameState.winner
    cmp eax, NO_PLAYER
    jne focusFound
    mov eax, [edx].GameState.currentPlayer
focusFound:
    ret
FocusSeat ENDP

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

; MarkPosition - where the MARK_W x 1 mark in the middle of a cell starts
; in:  gridRow, gridCol (inside the board)
; out: EAX = x, EDX = y (in the small layout the mark covers the whole cell)
; clobbers: eax, ecx, edx, flags
MarkPosition PROC, gridRow:DWORD, gridCol:DWORD
    invoke GridToScreen, gridRow, gridCol
    mov ecx, tileWidth
    sub ecx, MARK_W
    shr ecx, 1
    add eax, ecx
    mov ecx, tileHeight
    shr ecx, 1
    add edx, ecx
    ret
MarkPosition ENDP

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
    invoke PutNumberAt, eax, ORIGIN_Y - 1, COLOR_MUTED, esi
    inc esi
    cmp esi, BOARD_COLS
    jb nextColumnLabel
    ret
DrawColumnLabels ENDP

; DrawBoardRow - draw one row: its label and tiles; start edges fill whole cells
; in:  gridRow (valid row), playerCount
; out: none
; clobbers: eax, ecx, edx, flags
DrawBoardRow PROC USES ebx esi edi, gridRow:DWORD, playerCount:DWORD
    invoke GridToScreen, gridRow, 0
    mov ecx, tileHeight
    shr ecx, 1
    add edx, ecx
    invoke PutNumberAt, ORIGIN_X - 3, edx, COLOR_MUTED, gridRow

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
    mov ecx, tileInk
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
    inc esi
    cmp esi, BOARD_COLS
    jb drawNextCell
    ret
DrawBoardRow ENDP

; DrawPlayers - fill each pawn's whole cell with its player's bright colour
; in:  pGame (read only)
; out: none
; clobbers: eax, ecx, edx, flags
DrawPlayers PROC USES esi edi, pGame:PTR GameState
    LOCAL gridRow:DWORD, gridCol:DWORD, pawnInk:DWORD

    mov edi, pGame
    lea edi, [edi].GameState.players
    xor esi, esi
drawPawn:
    invoke IndexToCell, [edi].PlayerState.cellId, ADDR gridRow, ADDR gridCol
    test eax, eax
    jz nextPawn
    ; the bright colour as background (bits 4-7); start edges use the dark shade
    mov eax, playerInk[esi*TYPE DWORD]
    shl eax, 4
    mov pawnInk, eax
    invoke GridToScreen, gridRow, gridCol
    invoke PaintBlock, eax, edx, tileWidth, tileHeight, pawnInk, ' '
nextPawn:
    add edi, SIZEOF PlayerState
    inc esi
    mov eax, pGame
    cmp esi, [eax].GameState.playerCount
    jb drawPawn
    ret
DrawPlayers ENDP

; DrawLastMove - put a black mark in the cell the last mover left
; in:  none
; out: none
; clobbers: eax, ecx, edx, flags
DrawLastMove PROC
    LOCAL gridRow:DWORD, gridCol:DWORD

    invoke IndexToCell, lastFromCell, ADDR gridRow, ADDR gridCol
    test eax, eax
    jz trailDone
    invoke MarkPosition, gridRow, gridCol
    invoke PaintBlock, eax, edx, MARK_W, 1, COLOR_TRAIL, ' '
trailDone:
    ret
DrawLastMove ENDP

; DrawWalls - draw every placed wall as a solid bar in its owner's colour
; in:  pGame (read only)
; out: none
; clobbers: eax, ecx, edx, flags
DrawWalls PROC USES ebx esi edi, pGame:PTR GameState
    LOCAL wallInk:DWORD, wallX:DWORD, wallY:DWORD, stripe:DWORD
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
    ; coloured spaces (the colour is the background, bits 4-7), not block characters:
    ; those change width under code page 950
    shl wallInk, 4
    mov eax, esi
    xor edx, edx
    mov ecx, WALL_COLS
    div ecx
    invoke GridToScreen, eax, edx
    cmp ebx, WALL_HORIZONTAL
    jne drawVertical
    add edx, tileHeight
    mov wallX, eax
    mov wallY, edx
    mov ecx, tileWidth
    lea ecx, [ecx*2 + GAP_W]
    invoke PaintBlock, eax, edx, ecx, GAP_H, wallInk, ' '
    cmp esi, lastWallIndex
    jne nextWall
    ; the newest wall: a white block in every other column
    mov stripe, 1
horizontalStripe:
    mov eax, wallX
    add eax, stripe
    invoke PaintBlock, eax, wallY, 1, GAP_H, COLOR_STRIPE, ' '
    add stripe, 2
    mov eax, tileWidth
    lea eax, [eax*2 + GAP_W]
    cmp stripe, eax
    jb horizontalStripe
    jmp nextWall
drawVertical:
    cmp ebx, WALL_VERTICAL
    jne nextWall
    add eax, tileWidth
    mov wallX, eax
    mov wallY, edx
    mov ecx, tileHeight
    lea ecx, [ecx*2 + GAP_H]
    invoke PaintBlock, eax, edx, GAP_W, ecx, wallInk, ' '
    cmp esi, lastWallIndex
    jne nextWall
    ; the newest wall: a white block in every other row
    mov stripe, 1
verticalStripe:
    mov eax, wallY
    add eax, stripe
    invoke PaintBlock, wallX, eax, GAP_W, 1, COLOR_STRIPE, ' '
    add stripe, 2
    mov eax, tileHeight
    lea eax, [eax*2 + GAP_H]
    cmp stripe, eax
    jb verticalStripe
nextWall:
    inc esi
    cmp esi, WALL_COUNT
    jb drawAnchor
    ret
DrawWalls ENDP

; DrawMoveHints - a green mark in each landing cell; the selected one turns white
; in:  pSel (move mode)
; out: EAX = 1 if the selected cell is a landing (the cursor is drawn), 0 otherwise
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
    invoke MarkPosition, gridRow, gridCol
    mov edi, gridRow
    cmp edi, [esi].SelectionState.selRow
    jne plainHint
    mov edi, gridCol
    cmp edi, [esi].SelectionState.selCol
    jne plainHint
    ; selected: a white mark, framed by one green cell on each side in the full layout
    mov highlighted, 1
    mov edi, eax
    cmp tileWidth, SMALL_TILE_W
    je selectedCentre
    push edx
    lea eax, [edi - 1]
    invoke PaintBlock, eax, edx, MARK_W + 2, 1, COLOR_HINT, ' '
    pop edx
selectedCentre:
    invoke PaintBlock, edi, edx, MARK_W, 1, COLOR_CURSOR, ' '
    jmp nextHint
plainHint:
    invoke PaintBlock, eax, edx, MARK_W, 1, COLOR_HINT, ' '
nextHint:
    inc ebx
    jmp drawHintLoop
hintsDone:
    mov eax, highlighted
    ret
DrawMoveHints ENDP

; DrawMoveCursor - mark a selected cell that is not a landing
; in:  pGame (read only), pSel (SelectionState)
; out: none
; clobbers: eax, ecx, edx, flags
DrawMoveCursor PROC USES ebx esi edi, pGame:PTR GameState, pSel:PTR SelectionState
    mov esi, pSel
    invoke IsInsideBoard, [esi].SelectionState.selRow, [esi].SelectionState.selCol
    test eax, eax
    jz cursorDone
    invoke MarkPosition, [esi].SelectionState.selRow, [esi].SelectionState.selCol
    mov ebx, eax
    mov edi, edx
    cmp tileWidth, SMALL_TILE_W
    je drawSmallCursor
    invoke PaintBlock, ebx, edi, MARK_W, 1, COLOR_CURSOR, ' '
    ret
drawSmallCursor:
    ; the mark would cover a whole small cell, so on a pawn it takes only the left half
    invoke CellToIndex, [esi].SelectionState.selRow, [esi].SelectionState.selCol
    invoke GetPlayerAt, pGame, eax
    cmp eax, NO_PLAYER
    je emptyCursor
    invoke PaintBlock, ebx, edi, 1, 1, COLOR_CURSOR, ' '
    ret
emptyCursor:
    invoke PaintBlock, ebx, edi, MARK_W, 1, COLOR_CURSOR, ' '
cursorDone:
    ret
DrawMoveCursor ENDP

; DrawWallPreview - draw a wall preview coloured by ValidateWall result
; in:  pGame (read only), pSel (SelectionState)
; out: none
; clobbers: eax, ecx, edx, flags
DrawWallPreview PROC USES ebx esi edi, pGame:PTR GameState, pSel:PTR SelectionState
    LOCAL previewInk:DWORD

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
    ; a solid bar like a placed wall, in the hint green (red when rejected)
    mov previewInk, COLOR_HINT
    jmp drawPreviewSpan

invalidPreview:
    mov previewInk, COLOR_INVALID SHL 4

drawPreviewSpan:
    invoke GridToScreen, ebx, [esi].SelectionState.selCol
    cmp [esi].SelectionState.selWall, WALL_HORIZONTAL
    jne previewVertical
    add edx, tileHeight
    mov ecx, tileWidth
    lea ecx, [ecx*2 + GAP_W]
    invoke PaintBlock, eax, edx, ecx, GAP_H, previewInk, ' '
    jmp checkConflict
previewVertical:
    cmp [esi].SelectionState.selWall, WALL_VERTICAL
    jne previewDone
    add eax, tileWidth
    mov ecx, tileHeight
    lea ecx, [ecx*2 + GAP_H]
    invoke PaintBlock, eax, edx, GAP_W, ecx, previewInk, ' '
checkConflict:
    cmp previewResult, RESULT_OK
    je previewDone
    ; Mark the anchor's row and column in the margins with red blocks, even when a
    ; fixed wall hides the preview.
    invoke GridToScreen, ebx, [esi].SelectionState.selCol
    mov ebx, eax
    add ebx, tileWidth
    add edx, tileHeight
    invoke PaintBlock, ORIGIN_X - 3, edx, 2, 1, COLOR_INVALID SHL 4, ' '
    invoke PaintBlock, ebx, ORIGIN_Y - 1, GAP_W, 1, COLOR_INVALID SHL 4, ' '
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
    LOCAL stockY:DWORD, focus:DWORD, nameInk:DWORD, barX:DWORD, wallsTotal:DWORD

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
    invoke FocusSeat, esi
    mov focus, eax
    mov wallsTotal, WALLS_2P
    cmp [esi].GameState.playerCount, PLAYERS_4P
    jne stockReady
    mov wallsTotal, WALLS_4P
stockReady:
    lea edi, [esi].GameState.players
    xor ebx, ebx
showStock:
    ; "> " + name + goal + wall bar (+ " YOU" online); the focus row is marked and reversed
    lea eax, [ebx + ORIGIN_Y + 3]
    mov stockY, eax
    mov eax, playerInk[ebx*TYPE DWORD]
    mov nameInk, eax
    mov edx, OFFSET noMarker
    cmp ebx, focus
    jne markerReady
    shl nameInk, 4
    mov edx, OFFSET turnMarker
markerReady:
    invoke PrintAt, panelX, stockY, COLOR_TITLE, edx
    invoke PrintAt, eax, stockY, nameInk, stockNames[ebx*TYPE DWORD]
    mov ecx, goalSideTable[ebx*TYPE DWORD]
    invoke PrintAt, eax, stockY, playerInk[ebx*TYPE DWORD], goalTextBySide[ecx*TYPE DWORD]
    ; one block per wall left, bright and dark shades in turn so they can be counted,
    ; then one dark grey block per wall used
    mov barX, eax
    mov ecx, wallsTotal
    invoke PaintBlock, barX, stockY, ecx, 1, COLOR_MUTED SHL 4, ' '
    mov eax, playerInk[ebx*TYPE DWORD]
    shl eax, 4
    invoke PaintBlock, barX, stockY, [edi].PlayerState.remainingWalls, 1, eax, ' '
    mov ecx, 1
darkWall:
    cmp ecx, [edi].PlayerState.remainingWalls
    jae wallBarDone
    ; the dark shade is the bright one without the intensity bit
    mov eax, playerInk[ebx*TYPE DWORD]
    and eax, 7
    shl eax, 4
    mov edx, barX
    add edx, ecx
    push ecx
    invoke PaintBlock, edx, stockY, 1, 1, eax, ' '
    pop ecx
    add ecx, 2
    jmp darkWall
wallBarDone:
    ; online: mark your own seat (netSeat is NO_PLAYER in local games, so never matches)
    cmp ebx, netSeat
    jne stockLineDone
    mov eax, barX
    add eax, wallsTotal
    invoke PrintAt, eax, stockY, playerInk[ebx*TYPE DWORD], ADDR youTag
stockLineDone:
    add edi, SIZEOF PlayerState
    inc ebx
    cmp ebx, [esi].GameState.playerCount
    jb showStock

    call DrawLegend
    call DrawControls
    ret
DrawStatus ENDP

; PanelPair - one sample in its own colours, then its label in plain text further right
; in:  pairSide (0 = left pair, else right pair), screenY, ink, pSample, pLabel
; out: none
; clobbers: eax, ecx, edx, flags
PanelPair PROC USES ebx esi, pairSide:DWORD, screenY:DWORD, ink:DWORD, pSample:PTR BYTE, pLabel:PTR BYTE
    ; samples and labels start at fixed columns so they line up under each other
    mov ebx, panelX
    mov esi, ebx
    add esi, PANEL_LABEL1_X
    cmp pairSide, 0
    je pairX
    add ebx, PANEL_SAMPLE2_X
    add esi, PANEL_LABEL2_X - PANEL_LABEL1_X
pairX:
    invoke PrintAt, ebx, screenY, ink, pSample
    invoke PrintAt, esi, screenY, COLOR_TEXT, pLabel
    ret
PanelPair ENDP

; LegendMark - a short tile with a cell mark in its middle, then the mark's label
; in:  pairSide (0 = left pair, else right pair), screenY, markInk, pLabel
; out: none
; clobbers: eax, ecx, edx, flags
LegendMark PROC USES ebx, pairSide:DWORD, screenY:DWORD, markInk:DWORD, pLabel:PTR BYTE
    ; PanelPair prints the tile (blank text in tileInk) and the label at the usual columns
    invoke PanelPair, pairSide, screenY, tileInk, ADDR legendTile, pLabel
    mov ebx, panelX
    cmp pairSide, 0
    je markX
    add ebx, PANEL_SAMPLE2_X
markX:
    inc ebx
    invoke PaintBlock, ebx, screenY, MARK_W, 1, markInk, ' '
    ret
LegendMark ENDP

; DrawLegend - samples of every board mark, drawn exactly as the board draws them
; in:  none
; out: none
; clobbers: eax, ecx, edx, flags
DrawLegend PROC
    invoke PrintAt, panelX, ORIGIN_Y + 8, COLOR_TITLE, ADDR legendTitle
    invoke LegendMark, 0, ORIGIN_Y + 9, COLOR_HINT, ADDR moveLabel
    invoke LegendMark, 1, ORIGIN_Y + 9, COLOR_TRAIL, ADDR lastMoveLabel
    ; walls take their owner's colour: one cell of P1's and one of P2's as the sample
    invoke PanelPair, 0, ORIGIN_Y + 10, COLOR_P1 SHL 4, ADDR noMarker, ADDR wallLabel
    mov eax, panelX
    inc eax
    invoke PaintBlock, eax, ORIGIN_Y + 10, 1, 1, COLOR_P2 SHL 4, ' '
    ; the newest wall: owner's colour with a white stripe
    invoke PanelPair, 1, ORIGIN_Y + 10, COLOR_P2 SHL 4, ADDR noMarker, ADDR lastWallLabel
    mov eax, panelX
    add eax, PANEL_SAMPLE2_X + 1
    invoke PaintBlock, eax, ORIGIN_Y + 10, 1, 1, COLOR_STRIPE, ' '
    invoke PanelPair, 0, ORIGIN_Y + 11, COLOR_HINT, ADDR noMarker, ADDR validLabel
    invoke PanelPair, 1, ORIGIN_Y + 11, COLOR_INVALID SHL 4, ADDR noMarker, ADDR invalidLabel
    ret
DrawLegend ENDP

; DrawControls - key caps (as on the main menu) with what each key does
; in:  none
; out: none
; clobbers: eax, ecx, edx, flags
DrawControls PROC
    invoke PrintAt, panelX, ORIGIN_Y + 13, COLOR_TITLE, ADDR keysTitle
    invoke PanelPair, 0, ORIGIN_Y + 14, COLOR_KEYCAP, ADDR keyMove, ADDR selectLabel
    invoke PanelPair, 1, ORIGIN_Y + 14, COLOR_KEYCAP, ADDR keyEnter, ADDR confirmLabel
    invoke PanelPair, 0, ORIGIN_Y + 15, COLOR_KEYCAP, ADDR keyWall, ADDR wallLabel
    invoke PanelPair, 1, ORIGIN_Y + 15, COLOR_KEYCAP, ADDR keyRotate, ADDR rotateLabel
    invoke PanelPair, 0, ORIGIN_Y + 16, COLOR_KEYCAP, ADDR keyEsc, ADDR cancelLabel
    ret
DrawControls ENDP

; DrawCrossings - a tile-coloured block in every groove crossing inside the board
; in:  none
; out: none (nothing in the small layout, where the mark would be as big as a cell)
; clobbers: eax, ecx, edx, flags
DrawCrossings PROC USES esi edi
    cmp tileWidth, SMALL_TILE_W
    je crossingsDone
    xor esi, esi
crossingRow:
    xor edi, edi
crossingCol:
    invoke GridToScreen, esi, edi
    add eax, tileWidth
    add edx, tileHeight
    invoke PaintBlock, eax, edx, GAP_W, GAP_H, tileInk, ' '
    inc edi
    cmp edi, WALL_COLS
    jb crossingCol
    inc esi
    cmp esi, WALL_ROWS
    jb crossingRow
crossingsDone:
    ret
DrawCrossings ENDP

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
    ; Windows Terminal opens smaller than the full layout and ignores FitConsoleWindow
    cmp tileWidth, SMALL_TILE_W
    jne fullView
    invoke PrintAt, SMALL_HINT_X, 0, COLOR_MUTED, ADDR smallViewHint
fullView:
    call DrawColumnLabels
    ; the grooves: one plate under the whole board, then the tiles on top
    invoke GridToScreen, BOARD_ROWS - 1, BOARD_COLS - 1
    add eax, tileWidth
    sub eax, ORIGIN_X
    add edx, tileHeight
    sub edx, ORIGIN_Y
    invoke PaintBlock, ORIGIN_X, ORIGIN_Y, eax, edx, grooveInk, ' '
    call DrawCrossings
    xor esi, esi
drawNextRow:
    mov edx, pGame
    invoke DrawBoardRow, esi, [edx].GameState.playerCount
    inc esi
    cmp esi, BOARD_ROWS
    jb drawNextRow
    ; before the pawns, so a mark can never hide one
    call DrawLastMove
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
