; Tests use LOCAL games or wall tables only, so a failing test never touches gameData.
.data
    passText      BYTE "  [PASS] ",0
    failText      BYTE "  [FAIL] ",0
    resetText     BYTE "Reset",0
    cellText      BYTE "Cells",0
    edgeText      BYTE "Edges",0
    goalText      BYTE "Goal rows",0
    anchorText    BYTE "Wall spans",0
    ownerText     BYTE "Owners",0
    pathText      BYTE "BFS",0
    pathCaseText  BYTE " B",0
    bufferText    BYTE "Buffer",0
    renderText    BYTE "Render",0
    waitText      BYTE "  Press any key to continue...",0
    ; Each row has four entries. Keep results so resize never repeats a test.
    TESTS_PER_ROW EQU 4
    testNames     DWORD (TESTS_PER_ROW * FOOTER_H) DUP(0)
    testPrefixes  DWORD (TESTS_PER_ROW * FOOTER_H) DUP(0)
    testCount     DWORD 0
    failedPath    DWORD 0

.code
; TestGameReset - InitializeGame must not rely on zeroed memory
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestGameReset PROC USES esi edi
    LOCAL fixture:GameState
    ; fill the fixture with garbage first, then check every field

    lea esi, fixture
    mov edi, esi
    mov ecx, SIZEOF GameState
    mov al, 0A5h
    cld
    rep stosb
    invoke InitializeGame, esi, PLAYERS_2P
    cmp [esi].GameState.currentPlayer, FIRST_PLAYER
    jne resetFailed
    lea edi, [esi].GameState.players
    cmp [edi].PlayerState.cellId, P1_START_CELL
    jne resetFailed
    cmp [edi].PlayerState.remainingWalls, WALLS_2P
    jne resetFailed
    add edi, SIZEOF PlayerState
    cmp [edi].PlayerState.cellId, P2_START_CELL
    jne resetFailed
    cmp [edi].PlayerState.remainingWalls, WALLS_2P
    jne resetFailed
    ; unused seats in a 2P game are empty
    add edi, SIZEOF PlayerState
    cmp [edi].PlayerState.cellId, NO_CELL
    jne resetFailed
    cmp [edi].PlayerState.remainingWalls, 0
    jne resetFailed
    add edi, SIZEOF PlayerState
    cmp [edi].PlayerState.cellId, NO_CELL
    jne resetFailed
    cmp [edi].PlayerState.remainingWalls, 0
    jne resetFailed
    cmp [esi].GameState.playerCount, PLAYERS_2P
    jne resetFailed
    cmp [esi].GameState.winner, NO_PLAYER
    jne resetFailed

    xor edi, edi
checkClearedSlot:
    cmp [esi+edi].GameState.wallAt, WALL_NONE
    jne resetFailed
    cmp [esi+edi].GameState.wallOwner, OWNER_NONE
    jne resetFailed
    inc edi
    cmp edi, WALL_COUNT
    jb checkClearedSlot
    mov eax, 1
    ret
resetFailed:
    xor eax, eax
    ret
TestGameReset ENDP

; TestCellIndices - cell index <-> (row, col) round trip and bounds
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestCellIndices PROC USES esi
    LOCAL gridRow:DWORD, gridCol:DWORD
    ; also checks that a failed IndexToCell leaves its outputs untouched

    xor esi, esi
checkCellIndex:
    invoke IndexToCell, esi, ADDR gridRow, ADDR gridCol
    test eax, eax
    jz cellFailed
    invoke CellToIndex, gridRow, gridCol
    cmp eax, esi
    jne cellFailed
    inc esi
    cmp esi, CELL_COUNT
    jb checkCellIndex

    invoke IndexToCell, CELL_COUNT, ADDR gridRow, ADDR gridCol
    test eax, eax
    jnz cellFailed
    invoke IndexToCell, NO_CELL, ADDR gridRow, ADDR gridCol
    test eax, eax
    jnz cellFailed
    cmp gridRow, BOARD_ROWS - 1
    jne cellFailed
    cmp gridCol, BOARD_COLS - 1
    jne cellFailed
    invoke CellToIndex, 0, -1
    cmp eax, NO_CELL
    jne cellFailed
    invoke CellToIndex, -1, 0
    cmp eax, NO_CELL
    jne cellFailed
    invoke CellToIndex, 0, BOARD_COLS
    cmp eax, NO_CELL
    jne cellFailed
    invoke CellToIndex, BOARD_ROWS, 0
    cmp eax, NO_CELL
    jne cellFailed
    mov eax, 1
    ret
cellFailed:
    xor eax, eax
    ret
TestCellIndices ENDP

; TestAllNeighbors - check all four directions of every cell against expected blocked edges
; in:  pWalls, edgeA, edgeB (smaller cell of each blocked edge), stride (cell difference across the edge; 0 for an empty board)
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestAllNeighbors PROC USES ebx esi edi, pWalls:PTR BYTE, edgeA:DWORD, edgeB:DWORD, stride:DWORD
    LOCAL colIndex:DWORD
    ; neighbours are derived independently from the index and row width,
    ; so the wall-lookup formula is not reused to test itself

    xor esi, esi
checkSource:
    mov eax, esi
    xor edx, edx
    mov ecx, BOARD_COLS
    div ecx
    mov colIndex, edx
    mov edi, DIR_UP
checkDirection:
    mov ebx, esi
    cmp edi, DIR_UP
    jne expectRight
    cmp esi, BOARD_COLS
    jb expectClosed
    sub ebx, BOARD_COLS
    jmp checkBlockedEdge
expectRight:
    cmp edi, DIR_RIGHT
    jne expectDown
    cmp colIndex, BOARD_COLS - 1
    je expectClosed
    inc ebx
    jmp checkBlockedEdge
expectDown:
    cmp edi, DIR_DOWN
    jne expectLeft
    cmp esi, CELL_COUNT - BOARD_COLS
    jae expectClosed
    add ebx, BOARD_COLS
    jmp checkBlockedEdge
expectLeft:
    cmp colIndex, 0
    je expectClosed
    dec ebx
checkBlockedEdge:
    mov eax, esi
    mov edx, ebx
    cmp eax, edx
    jb endpointsSorted
    xchg eax, edx
endpointsSorted:
    sub edx, eax
    cmp edx, stride
    jne compareNeighbor
    cmp eax, edgeA
    je expectClosed
    cmp eax, edgeB
    jne compareNeighbor
expectClosed:
    mov ebx, NO_CELL
compareNeighbor:
    invoke GetOpenNeighbor, pWalls, esi, edi
    cmp eax, ebx
    jne neighborsFailed
    inc edi
    cmp edi, DIR_LEFT
    jbe checkDirection
    inc esi
    cmp esi, CELL_COUNT
    jb checkSource
    mov eax, 1
    ret
neighborsFailed:
    xor eax, eax
    ret
TestAllNeighbors ENDP

; TestOpenEdges - empty board plus invalid writes, directions and cells
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestOpenEdges PROC USES edi
    LOCAL testWalls[WALL_COUNT]:BYTE

    lea edi, testWalls
    invoke ClearBoard, edi
    invoke WriteWall, edi, WALL_ROWS, 0, WALL_HORIZONTAL
    test eax, eax
    jnz edgeFailed
    invoke WriteWall, edi, 0, WALL_COLS, WALL_VERTICAL
    test eax, eax
    jnz edgeFailed
    invoke WriteWall, edi, 0, 0, WALL_NONE
    test eax, eax
    jnz edgeFailed
    invoke WriteWall, edi, -1, 0, WALL_HORIZONTAL
    test eax, eax
    jnz edgeFailed
    invoke WriteWall, edi, 0, 0, WALL_VERTICAL + 1
    test eax, eax
    jnz edgeFailed
    invoke GetOpenNeighbor, edi, NO_CELL, DIR_UP
    cmp eax, NO_CELL
    jne edgeFailed
    invoke GetOpenNeighbor, edi, 0, DIR_LEFT + 1
    cmp eax, NO_CELL
    jne edgeFailed
    invoke TestAllNeighbors, edi, NO_CELL, NO_CELL, 0
    ret
edgeFailed:
    xor eax, eax
    ret
TestOpenEdges ENDP

; TestGoalRows - goal rows of P1/P2 and invalid input
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestGoalRows PROC USES ebx esi
    ; checks whole first and last rows by index range, not just the centre cell
    xor esi, esi
testGoalIndex:
    xor ebx, ebx
    cmp esi, CELL_COUNT - BOARD_COLS
    setae bl
    invoke IsGoalCell, PLAYER_ONE, esi
    cmp eax, ebx
    jne goalFailed
    cmp esi, BOARD_COLS
    setb bl
    invoke IsGoalCell, PLAYER_TWO, esi
    cmp eax, ebx
    jne goalFailed
    inc esi
    cmp esi, CELL_COUNT
    jb testGoalIndex
    invoke IsGoalCell, MAX_PLAYERS, 0
    test eax, eax
    jnz goalFailed
    invoke IsGoalCell, -1, CELL_COUNT - 1
    test eax, eax
    jnz goalFailed
    invoke IsGoalCell, PLAYER_ONE, CELL_COUNT
    test eax, eax
    jnz goalFailed
    invoke IsGoalCell, PLAYER_TWO, NO_CELL
    test eax, eax
    jnz goalFailed
    mov eax, 1
    ret
goalFailed:
    xor eax, eax
    ret
TestGoalRows ENDP

; TestWallSpan - one wall blocks exactly two undirected edges and nothing else
; in:  gridRow, gridCol, wallKind
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestWallSpan PROC USES ebx esi edi, gridRow:DWORD, gridCol:DWORD, wallKind:DWORD
    LOCAL testWalls[WALL_COUNT]:BYTE

    lea edi, testWalls
    invoke ClearBoard, edi
    invoke WriteWall, edi, gridRow, gridCol, wallKind
    test eax, eax
    jz spanFailed
    invoke WriteWall, edi, gridRow, gridCol, wallKind
    test eax, eax
    jnz spanFailed
    invoke GetWallAt, edi, gridRow, gridCol
    cmp eax, wallKind
    jne spanFailed
    imul esi, gridRow, BOARD_COLS
    add esi, gridCol
    mov ebx, esi
    cmp wallKind, WALL_HORIZONTAL
    jne testVerticalSpan
    inc ebx
    invoke TestAllNeighbors, edi, esi, ebx, BOARD_COLS
    ret
testVerticalSpan:
    add ebx, BOARD_COLS
    invoke TestAllNeighbors, edi, esi, ebx, 1
    ret
spanFailed:
    xor eax, eax
    ret
TestWallSpan ENDP

; TestAnchors - every anchor index and both wall kinds
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestAnchors PROC USES ebx esi edi
    ; consecutive numbering row by row, then the illegal right and bottom anchors
    xor ebx, ebx
    xor esi, esi
nextAnchorRow:
    xor edi, edi
nextAnchorCol:
    invoke AnchorToIndex, esi, edi
    cmp eax, ebx
    jne anchorFailed
    invoke TestWallSpan, esi, edi, WALL_HORIZONTAL
    test eax, eax
    jz anchorFailed
    invoke TestWallSpan, esi, edi, WALL_VERTICAL
    test eax, eax
    jz anchorFailed
    inc ebx
    inc edi
    cmp edi, WALL_COLS
    jb nextAnchorCol
    inc esi
    cmp esi, WALL_ROWS
    jb nextAnchorRow
    cmp ebx, WALL_COUNT
    jne anchorFailed
    invoke AnchorToIndex, 0, -1
    cmp eax, NO_ANCHOR
    jne anchorFailed
    invoke AnchorToIndex, -1, 0
    cmp eax, NO_ANCHOR
    jne anchorFailed
    invoke AnchorToIndex, 0, WALL_COLS
    cmp eax, NO_ANCHOR
    jne anchorFailed
    invoke AnchorToIndex, WALL_ROWS, 0
    cmp eax, NO_ANCHOR
    jne anchorFailed
    mov eax, 1
    ret
anchorFailed:
    xor eax, eax
    ret
TestAnchors ENDP

; TestWallOwners - owner table never blocks, and recolouring never changes a wall
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestWallOwners PROC USES esi edi
    LOCAL fixture:GameState

    lea esi, fixture
    invoke InitializeGame, esi, PLAYERS_2P
    lea edi, [esi].GameState.wallAt
    mov [esi].GameState.wallOwner, PLAYER_ONE
    invoke IsWallBetween, edi, 0, 1
    test eax, eax
    jnz ownerFailed
    mov [esi].GameState.wallOwner, OWNER_NONE
    invoke WriteWall, edi, 0, 0, WALL_VERTICAL
    test eax, eax
    jz ownerFailed
    cmp [esi].GameState.wallOwner, OWNER_NONE
    jne ownerFailed
    invoke WriteWall, edi, 0, 0, WALL_HORIZONTAL
    test eax, eax
    jnz ownerFailed
    invoke IsWallBetween, edi, 0, 1
    test eax, eax
    jz ownerFailed
    mov [esi].GameState.wallOwner, PLAYER_TWO
    invoke IsWallBetween, edi, 1, 0
    test eax, eax
    jz ownerFailed
    invoke GetOpenNeighbor, edi, 0, DIR_DOWN
    cmp eax, BOARD_COLS
    jne ownerFailed
    invoke InitializeGame, esi, PLAYERS_2P
    cmp [esi].GameState.wallAt, WALL_NONE
    jne ownerFailed
    cmp [esi].GameState.wallOwner, OWNER_NONE
    jne ownerFailed
    mov eax, 1
    ret
ownerFailed:
    xor eax, eax
    ret
TestWallOwners ENDP

; ---------- Rules: moves, jumps, walls (docs/TESTING.md T05-T12, T16, T24) ----------
.data
    moveText      BYTE "Moves",0
    jumpText      BYTE "Jumps",0
    wallText      BYTE "Walls",0
    ; expected landing lists, any order. cell = row * BOARD_COLS + col
    startMoves    DWORD 7 * BOARD_COLS + 4, 8 * BOARD_COLS + 3, 8 * BOARD_COLS + 5
    t06Moves      DWORD 2 * BOARD_COLS + 4, 3 * BOARD_COLS + 3, 3 * BOARD_COLS + 5, 5 * BOARD_COLS + 4
    t07Moves      DWORD 2 * BOARD_COLS + 4, 3 * BOARD_COLS + 3, 3 * BOARD_COLS + 5, 4 * BOARD_COLS + 3, 4 * BOARD_COLS + 5
    t07bMoves     DWORD 2 * BOARD_COLS + 4, 3 * BOARD_COLS + 5, 4 * BOARD_COLS + 5
    t24Moves      DWORD 2 * BOARD_COLS + 4, 3 * BOARD_COLS + 3, 3 * BOARD_COLS + 5
    t08Moves      DWORD 6 * BOARD_COLS + 4, 7 * BOARD_COLS + 3, 7 * BOARD_COLS + 5, 8 * BOARD_COLS + 3, 8 * BOARD_COLS + 5
    t16Moves      DWORD 8 * BOARD_COLS + 0

.code
; PlaceFixture - reset a 2P test game and put P1 and P2 on the given cells
; in:  pGame (local fixture), p1Cell, p2Cell
; out: none
; clobbers: eax, ecx, edx, flags
PlaceFixture PROC USES esi, pGame:PTR GameState, p1Cell:DWORD, p2Cell:DWORD
    invoke InitializeGame, pGame, PLAYERS_2P
    mov esi, pGame
    lea esi, [esi].GameState.players
    mov eax, p1Cell
    mov [esi].PlayerState.cellId, eax
    add esi, SIZEOF PlayerState
    mov eax, p2Cell
    mov [esi].PlayerState.cellId, eax
    ret
PlaceFixture ENDP

; ExpectMoves - BuildLegalMoves must equal the expected set; each cell must pass ValidateMove
; in:  pGame, playerId, pExpected (DWORD array), expectedCount
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
ExpectMoves PROC USES ebx esi edi, pGame:PTR GameState, playerId:DWORD, pExpected:PTR DWORD, expectedCount:DWORD
    LOCAL moves[MAX_MOVES]:DWORD, moveCount:DWORD
    ; same size + every expected cell present + no duplicates on either side => equal sets

    invoke BuildLegalMoves, pGame, playerId, ADDR moves
    cmp eax, expectedCount
    jne expectFailed
    mov moveCount, eax
    mov esi, pExpected
    lea edi, moves
    xor ebx, ebx
nextExpected:
    cmp ebx, expectedCount
    jae expectPassed
    mov edx, [esi+ebx*TYPE DWORD]
    mov ecx, moveCount
searchExpected:
    test ecx, ecx
    jz expectFailed
    dec ecx
    cmp [edi+ecx*TYPE DWORD], edx
    jne searchExpected
    invoke ValidateMove, pGame, playerId, edx
    cmp eax, RESULT_OK
    jne expectFailed
    inc ebx
    jmp nextExpected
expectPassed:
    mov eax, 1
    ret
expectFailed:
    xor eax, eax
    ret
ExpectMoves ENDP

; ExpectWall - ValidateWall must return the expected code
; in:  pGame, playerId, gridRow, gridCol, wallKind, expected
; out: EAX = 1 match, 0 mismatch
; clobbers: eax, ecx, edx, flags
ExpectWall PROC, pGame:PTR GameState, playerId:DWORD, gridRow:DWORD, gridCol:DWORD, wallKind:DWORD, expected:DWORD
    invoke ValidateWall, pGame, playerId, gridRow, gridCol, wallKind
    cmp eax, expected
    sete al
    movzx eax, al
    ret
ExpectWall ENDP

; TestMoves - plain moves and ValidateMove rejections (T05, T06)
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestMoves PROC USES esi
    LOCAL fixture:GameState

    lea esi, fixture
    invoke InitializeGame, esi, PLAYERS_2P
    invoke ExpectMoves, esi, PLAYER_TWO, OFFSET startMoves, LENGTHOF startMoves
    test eax, eax
    jz movesFailed

    invoke PlaceFixture, esi, 3 * BOARD_COLS + 4, 4 * BOARD_COLS + 4
    invoke ExpectMoves, esi, PLAYER_ONE, OFFSET t06Moves, LENGTHOF t06Moves
    test eax, eax
    jz movesFailed
    invoke ValidateMove, esi, PLAYER_ONE, 4 * BOARD_COLS + 4
    cmp eax, ERR_ILLEGAL_MOVE
    jne movesFailed
    invoke ValidateMove, esi, PLAYER_ONE, 4 * BOARD_COLS + 3
    cmp eax, ERR_ILLEGAL_MOVE
    jne movesFailed
    invoke ValidateMove, esi, PLAYER_ONE, 4 * BOARD_COLS + 5
    cmp eax, ERR_ILLEGAL_MOVE
    jne movesFailed
    invoke ValidateMove, esi, PLAYER_ONE, 3 * BOARD_COLS + 4
    cmp eax, ERR_ILLEGAL_MOVE
    jne movesFailed
    invoke ValidateMove, esi, PLAYER_ONE, NO_CELL
    cmp eax, ERR_ILLEGAL_MOVE
    jne movesFailed
    invoke ValidateMove, esi, PLAYER_ONE, CELL_COUNT
    cmp eax, ERR_ILLEGAL_MOVE
    jne movesFailed
    invoke ValidateMove, esi, MAX_PLAYERS, 2 * BOARD_COLS + 4
    cmp eax, ERR_BAD_PLAYER
    jne movesFailed
    mov eax, 1
    ret
movesFailed:
    xor eax, eax
    ret
TestMoves ENDP

; TestJumps - straight jump, side jumps, walls and board edge (T07, T24, T08, T16)
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestJumps PROC USES esi edi
    LOCAL fixture:GameState

    lea esi, fixture
    lea edi, [esi].GameState.wallAt

    ; T07: wall behind the opponent -> both side jumps; then V(3,3) blocks the left one
    invoke PlaceFixture, esi, 3 * BOARD_COLS + 4, 4 * BOARD_COLS + 4
    invoke WriteWall, edi, 4, 4, WALL_HORIZONTAL
    invoke ExpectMoves, esi, PLAYER_ONE, OFFSET t07Moves, LENGTHOF t07Moves
    test eax, eax
    jz jumpsFailed
    invoke WriteWall, edi, 3, 3, WALL_VERTICAL
    invoke ExpectMoves, esi, PLAYER_ONE, OFFSET t07bMoves, LENGTHOF t07bMoves
    test eax, eax
    jz jumpsFailed

    ; T24: wall between the two -> blocked on the first step, no jumps at all
    invoke PlaceFixture, esi, 3 * BOARD_COLS + 4, 4 * BOARD_COLS + 4
    invoke WriteWall, edi, 3, 4, WALL_HORIZONTAL
    invoke ExpectMoves, esi, PLAYER_ONE, OFFSET t24Moves, LENGTHOF t24Moves
    test eax, eax
    jz jumpsFailed

    ; T08: opponent on the bottom edge -> edge acts as a wall, both side jumps land on the goal row
    invoke PlaceFixture, esi, 7 * BOARD_COLS + 4, 8 * BOARD_COLS + 4
    invoke ExpectMoves, esi, PLAYER_ONE, OFFSET t08Moves, LENGTHOF t08Moves
    test eax, eax
    jz jumpsFailed

    ; T16: P1 boxed in by H(5,0) and V(6,0); only the straight jump over P2 to (8,0)
    invoke PlaceFixture, esi, 6 * BOARD_COLS + 0, 7 * BOARD_COLS + 0
    invoke WriteWall, edi, 5, 0, WALL_HORIZONTAL
    invoke WriteWall, edi, 6, 0, WALL_VERTICAL
    invoke ExpectMoves, esi, PLAYER_ONE, OFFSET t16Moves, LENGTHOF t16Moves
    ret
jumpsFailed:
    xor eax, eax
    ret
TestJumps ENDP

; TestWalls - wall range, kind, stock, overlap and cross (T10, T11, T12)
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestWalls PROC USES esi edi
    LOCAL fixture:GameState
    ; TestPaths in path_tests.inc covers blocked paths (T14, T15).

    lea esi, fixture
    lea edi, [esi].GameState.wallAt
    invoke InitializeGame, esi, PLAYERS_2P

    ; range, kind and player id; anchors on the border are legal
    invoke ExpectWall, esi, PLAYER_ONE, WALL_ROWS, 0, WALL_HORIZONTAL, ERR_WALL_RANGE
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_ONE, 0, WALL_COLS, WALL_VERTICAL, ERR_WALL_RANGE
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_ONE, -1, 0, WALL_HORIZONTAL, ERR_WALL_RANGE
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_ONE, 0, 0, WALL_NONE, ERR_WALL_KIND
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_ONE, 0, 0, WALL_VERTICAL + 1, ERR_WALL_KIND
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, MAX_PLAYERS, 0, 0, WALL_HORIZONTAL, ERR_BAD_PLAYER
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_ONE, 0, 0, WALL_HORIZONTAL, RESULT_OK
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_TWO, WALL_ROWS - 1, WALL_COLS - 1, WALL_VERTICAL, RESULT_OK
    test eax, eax
    jz wallsFailed

    ; T12: zero stock is rejected and does not underflow
    lea edx, [esi].GameState.players
    mov [edx].PlayerState.remainingWalls, 0
    invoke ExpectWall, esi, PLAYER_ONE, 0, 0, WALL_HORIZONTAL, ERR_NO_WALLS_LEFT
    test eax, eax
    jz wallsFailed
    lea edx, [esi].GameState.players
    cmp [edx].PlayerState.remainingWalls, 0
    jne wallsFailed
    mov [edx].PlayerState.remainingWalls, WALLS_2P

    ; T10, T11: H(3,3) already placed
    invoke WriteWall, edi, 3, 3, WALL_HORIZONTAL
    invoke ExpectWall, esi, PLAYER_ONE, 3, 3, WALL_HORIZONTAL, ERR_WALL_OCCUPIED
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_ONE, 3, 3, WALL_VERTICAL, ERR_WALL_OCCUPIED
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_ONE, 3, 4, WALL_HORIZONTAL, ERR_WALL_OVERLAP
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_ONE, 3, 2, WALL_HORIZONTAL, ERR_WALL_OVERLAP
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_ONE, 3, 5, WALL_HORIZONTAL, RESULT_OK
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_ONE, 3, 4, WALL_VERTICAL, RESULT_OK
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_ONE, 4, 4, WALL_VERTICAL, RESULT_OK
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_ONE, 2, 3, WALL_VERTICAL, RESULT_OK
    test eax, eax
    jz wallsFailed
    ; a passing validation must not write to the game
    invoke GetWallAt, edi, 3, 5
    cmp eax, WALL_NONE
    jne wallsFailed
    lea edx, [esi].GameState.players
    cmp [edx].PlayerState.remainingWalls, WALLS_2P
    jne wallsFailed

    ; T10: V(3,3) already placed
    invoke InitializeGame, esi, PLAYERS_2P
    invoke WriteWall, edi, 3, 3, WALL_VERTICAL
    invoke ExpectWall, esi, PLAYER_TWO, 3, 3, WALL_HORIZONTAL, ERR_WALL_OCCUPIED
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_TWO, 4, 3, WALL_VERTICAL, ERR_WALL_OVERLAP
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_TWO, 2, 3, WALL_VERTICAL, ERR_WALL_OVERLAP
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_TWO, 5, 3, WALL_VERTICAL, RESULT_OK
    test eax, eax
    jz wallsFailed
    invoke ExpectWall, esi, PLAYER_TWO, 3, 4, WALL_HORIZONTAL, RESULT_OK
    ret
wallsFailed:
    xor eax, eax
    ret
TestWalls ENDP

; Four-player and GameManager tests (T30-T39).
.data
    fourText      BYTE "4P setup",0
    crowdText     BYTE "Crowd jumps",0
    actionText    BYTE "Actions",0
    roundText     BYTE "4P walls",0
    winsText      BYTE "4P wins",0
    restartText   BYTE "Restart",0
    roundOrder    DWORD PLAYER_TWO, PLAYER_THREE, PLAYER_ONE, PLAYER_FOUR
    ; One step from each goal, away from the starting pawns.
    beforeGoal    DWORD 7 * BOARD_COLS + 1, BOARD_COLS + 1, BOARD_COLS + 7, BOARD_COLS + 1
    winningCell   DWORD P1_GOAL_ROW * BOARD_COLS + 1, P2_GOAL_ROW * BOARD_COLS + 1, BOARD_COLS + 8, BOARD_COLS
    restartCounts DWORD PLAYERS_4P, PLAYERS_2P, PLAYERS_4P
    ; T32: P1 (4,4), P2 (3,4), P3 (2,4), P4 (3,5)
    t32Moves      DWORD 3 * BOARD_COLS + 3, 4 * BOARD_COLS + 3, 4 * BOARD_COLS + 5, 5 * BOARD_COLS + 4
    ; T33: P1 (4,4), P2 (3,4), P3 (2,4), P4 (4,5), plus V(3,5)
    t33Moves      DWORD 3 * BOARD_COLS + 3, 3 * BOARD_COLS + 5, 5 * BOARD_COLS + 5, 5 * BOARD_COLS + 4, 4 * BOARD_COLS + 3

.code
; TestFourPlayerSetup - 4P reset, goal edges and turn order (T30, T31)
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestFourPlayerSetup PROC USES esi edi
    LOCAL fixture:GameState

    lea esi, fixture
    invoke InitializeGame, esi, 3
    cmp eax, ERR_BAD_PLAYER_COUNT
    jne fourFailed
    invoke InitializeGame, esi, PLAYERS_4P
    cmp eax, RESULT_OK
    jne fourFailed
    cmp [esi].GameState.playerCount, PLAYERS_4P
    jne fourFailed
    lea edi, [esi].GameState.players
    cmp [edi].PlayerState.cellId, P1_START_CELL
    jne fourFailed
    cmp [edi + SIZEOF PlayerState].PlayerState.cellId, P2_START_CELL
    jne fourFailed
    cmp [edi + 2 * SIZEOF PlayerState].PlayerState.cellId, P3_START_CELL
    jne fourFailed
    cmp [edi + 3 * SIZEOF PlayerState].PlayerState.cellId, P4_START_CELL
    jne fourFailed
    mov ecx, PLAYERS_4P
checkFourStocks:
    cmp [edi].PlayerState.remainingWalls, WALLS_4P
    jne fourFailed
    add edi, SIZEOF PlayerState
    loop checkFourStocks

    ; T30: goal edges
    invoke IsGoalCell, PLAYER_THREE, 0 * BOARD_COLS + (BOARD_COLS - 1)
    test eax, eax
    jz fourFailed
    invoke IsGoalCell, PLAYER_THREE, 4 * BOARD_COLS + 0
    test eax, eax
    jnz fourFailed
    invoke IsGoalCell, PLAYER_FOUR, (BOARD_ROWS - 1) * BOARD_COLS + 0
    test eax, eax
    jz fourFailed
    invoke IsGoalCell, PLAYER_FOUR, (BOARD_ROWS - 1) * BOARD_COLS + 1
    test eax, eax
    jnz fourFailed

    ; T31: check the full clockwise cycle, including the wrap from P4 back to P2.
    xor edi, edi
checkTurn:
    mov eax, roundOrder[edi*TYPE DWORD]
    cmp [esi].GameState.currentPlayer, eax
    jne fourFailed
    invoke AdvanceTurn, esi
    inc edi
    cmp edi, PLAYERS_4P
    jb checkTurn
    cmp [esi].GameState.currentPlayer, FIRST_PLAYER
    jne fourFailed
    invoke InitializeGame, esi, PLAYERS_2P
    invoke AdvanceTurn, esi
    cmp [esi].GameState.currentPlayer, PLAYER_ONE
    jne fourFailed
    invoke AdvanceTurn, esi
    cmp [esi].GameState.currentPlayer, PLAYER_TWO
    jne fourFailed
    mov eax, 1
    ret
fourFailed:
    xor eax, eax
    ret
TestFourPlayerSetup ENDP

; PlaceFour - reset a 4P test game and put all four players on the given cells
; in:  pGame (local fixture), c1, c2, c3, c4
; out: none
; clobbers: eax, ecx, edx, flags
PlaceFour PROC USES esi, pGame:PTR GameState, c1:DWORD, c2:DWORD, c3:DWORD, c4:DWORD
    invoke InitializeGame, pGame, PLAYERS_4P
    mov esi, pGame
    lea esi, [esi].GameState.players
    mov eax, c1
    mov [esi].PlayerState.cellId, eax
    mov eax, c2
    mov [esi + SIZEOF PlayerState].PlayerState.cellId, eax
    mov eax, c3
    mov [esi + 2 * SIZEOF PlayerState].PlayerState.cellId, eax
    mov eax, c4
    mov [esi + 3 * SIZEOF PlayerState].PlayerState.cellId, eax
    ret
PlaceFour ENDP

; TestCrowdJumps - jumps with several opponents (T32, T33)
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestCrowdJumps PROC USES esi edi
    LOCAL fixture:GameState

    lea esi, fixture
    lea edi, [esi].GameState.wallAt
    invoke PlaceFour, esi, 4 * BOARD_COLS + 4, 3 * BOARD_COLS + 4, 2 * BOARD_COLS + 4, 3 * BOARD_COLS + 5
    invoke ExpectMoves, esi, PLAYER_ONE, OFFSET t32Moves, LENGTHOF t32Moves
    test eax, eax
    jz crowdFailed
    invoke PlaceFour, esi, 4 * BOARD_COLS + 4, 3 * BOARD_COLS + 4, 2 * BOARD_COLS + 4, 4 * BOARD_COLS + 5
    invoke WriteWall, edi, 3, 5, WALL_VERTICAL
    invoke ExpectMoves, esi, PLAYER_ONE, OFFSET t33Moves, LENGTHOF t33Moves
    ret
crowdFailed:
    xor eax, eax
    ret
TestCrowdJumps ENDP

; TestActions - ApplyAction commit, reject, turn change and win (T34-T36)
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestActions PROC USES esi edi
    LOCAL fixture:GameState, action:GameAction

    lea esi, fixture
    lea edi, [esi].GameState.players
    invoke InitializeGame, esi, PLAYERS_2P

    ; T34: P2 moves first, one step up; turn goes to P1
    mov action.actKind, ACTION_MOVE
    mov action.actCell, 7 * BOARD_COLS + 4
    invoke ApplyAction, esi, ADDR action
    cmp eax, RESULT_OK
    jne actionsFailed
    cmp [edi + SIZEOF PlayerState].PlayerState.cellId, 7 * BOARD_COLS + 4
    jne actionsFailed
    cmp [esi].GameState.currentPlayer, PLAYER_ONE
    jne actionsFailed

    ; illegal: P1 cannot move two cells; game unchanged
    mov action.actCell, 2 * BOARD_COLS + 4
    invoke ApplyAction, esi, ADDR action
    cmp eax, ERR_ILLEGAL_MOVE
    jne actionsFailed
    cmp [edi].PlayerState.cellId, P1_START_CELL
    jne actionsFailed
    cmp [esi].GameState.currentPlayer, PLAYER_ONE
    jne actionsFailed

    ; unknown action kind
    mov action.actKind, ACTION_NONE
    invoke ApplyAction, esi, ADDR action
    cmp eax, ERR_BAD_ACTION
    jne actionsFailed

    ; T35: P1 places H(3,3): wall, owner, stock, turn
    mov action.actKind, ACTION_WALL
    mov action.actRow, 3
    mov action.actCol, 3
    mov action.actWall, WALL_HORIZONTAL
    invoke ApplyAction, esi, ADDR action
    cmp eax, RESULT_OK
    jne actionsFailed
    cmp [esi + 3 * WALL_COLS + 3].GameState.wallAt, WALL_HORIZONTAL
    jne actionsFailed
    cmp [esi + 3 * WALL_COLS + 3].GameState.wallOwner, PLAYER_ONE
    jne actionsFailed
    cmp [edi].PlayerState.remainingWalls, WALLS_2P - 1
    jne actionsFailed
    cmp [esi].GameState.currentPlayer, PLAYER_TWO
    jne actionsFailed

    ; T36: P1 (7,4) -> (8,4) wins, turn stays; later actions are rejected
    invoke PlaceFixture, esi, 7 * BOARD_COLS + 4, 0
    mov [esi].GameState.currentPlayer, PLAYER_ONE
    mov action.actKind, ACTION_MOVE
    mov action.actCell, 8 * BOARD_COLS + 4
    invoke ApplyAction, esi, ADDR action
    cmp eax, RESULT_OK
    jne actionsFailed
    cmp [esi].GameState.winner, PLAYER_ONE
    jne actionsFailed
    cmp [esi].GameState.currentPlayer, PLAYER_ONE
    jne actionsFailed
    mov action.actCell, 7 * BOARD_COLS + 4
    invoke ApplyAction, esi, ADDR action
    cmp eax, ERR_GAME_OVER
    jne actionsFailed
    mov eax, 1
    ret
actionsFailed:
    xor eax, eax
    ret
TestActions ENDP

; TestFourWalls - commit one wall per seat in a full round (T37)
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestFourWalls PROC USES ebx esi edi
    LOCAL fixture:GameState, action:GameAction

    lea esi, fixture
    invoke InitializeGame, esi, PLAYERS_4P
    mov action.actKind, ACTION_WALL
    mov action.actWall, WALL_HORIZONTAL
    mov action.actCol, 0
    xor ebx, ebx
placeRoundWall:
    mov edi, roundOrder[ebx*TYPE DWORD]
    cmp [esi].GameState.currentPlayer, edi
    jne roundFailed
    mov action.actRow, ebx
    invoke ApplyAction, esi, ADDR action
    cmp eax, RESULT_OK
    jne roundFailed
    imul ecx, ebx, WALL_COLS
    cmp [esi+ecx].GameState.wallAt, WALL_HORIZONTAL
    jne roundFailed
    movzx eax, [esi+ecx].GameState.wallOwner
    cmp eax, edi
    jne roundFailed
    imul edi, edi, SIZEOF PlayerState
    cmp [esi+edi].GameState.players.remainingWalls, WALLS_4P - 1
    jne roundFailed
    inc ebx
    cmp ebx, PLAYERS_4P
    jb placeRoundWall
    cmp [esi].GameState.currentPlayer, FIRST_PLAYER
    jne roundFailed
    mov eax, 1
    ret
roundFailed:
    xor eax, eax
    ret
TestFourWalls ENDP

; TestFourWins - reach each goal edge and reject a move back after victory (T38)
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestFourWins PROC USES ebx esi edi
    LOCAL fixture:GameState, action:GameAction

    lea esi, fixture
    lea edi, [esi].GameState.players
    mov action.actKind, ACTION_MOVE
    xor ebx, ebx
tryWinner:
    invoke InitializeGame, esi, PLAYERS_4P
    mov [esi].GameState.currentPlayer, ebx
    invoke MovePlayer, edi, ebx, beforeGoal[ebx*TYPE DWORD]
    mov eax, winningCell[ebx*TYPE DWORD]
    mov action.actCell, eax
    invoke ApplyAction, esi, ADDR action
    cmp eax, RESULT_OK
    jne winsFailed
    cmp [esi].GameState.winner, ebx
    jne winsFailed
    cmp [esi].GameState.currentPlayer, ebx
    jne winsFailed

    mov eax, beforeGoal[ebx*TYPE DWORD]
    mov action.actCell, eax
    invoke ApplyAction, esi, ADDR action
    cmp eax, ERR_GAME_OVER
    jne winsFailed
    invoke GetPlayerAt, esi, winningCell[ebx*TYPE DWORD]
    cmp eax, ebx
    jne winsFailed
    inc ebx
    cmp ebx, PLAYERS_4P
    jb tryWinner
    mov eax, 1
    ret
winsFailed:
    xor eax, eax
    ret
TestFourWins ENDP

; TestRestarts - compare 4P restart and both mode changes with fresh games (T39)
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestRestarts PROC USES ebx esi edi
    LOCAL fixture:GameState, fresh:GameState

    invoke InitializeGame, ADDR fixture, PLAYERS_4P
    xor ebx, ebx
checkRestart:
    ; Leave a winner, a moved pawn and a spent wall in the previous game.
    mov fixture.currentPlayer, PLAYER_ONE
    mov fixture.winner, PLAYER_ONE
    mov fixture.players.cellId, CELL_COUNT - 1
    dec fixture.players.remainingWalls
    mov fixture.wallAt, WALL_VERTICAL
    mov fixture.wallOwner, PLAYER_ONE
    invoke InitializeGame, ADDR fixture, restartCounts[ebx*TYPE DWORD]
    cmp eax, RESULT_OK
    jne restartFailed
    ; A stale seat in both fixtures must not compare equal by accident.
    lea edi, fresh
    mov ecx, SIZEOF GameState
    mov al, 0A5h
    cld
    rep stosb
    invoke InitializeGame, ADDR fresh, restartCounts[ebx*TYPE DWORD]
    lea esi, fixture
    lea edi, fresh
    mov ecx, SIZEOF GameState
    cld
    repe cmpsb
    jne restartFailed
    inc ebx
    cmp ebx, LENGTHOF restartCounts
    jb checkRestart
    mov eax, 1
    ret
restartFailed:
    xor eax, eax
    ret
TestRestarts ENDP

; Online message codec cases: each action and its exact 4-byte message
.data
    codecText       BYTE "Codec",0
    codecActions    GameAction <ACTION_MOVE, 0, 0, 0, 0>
                    GameAction <ACTION_MOVE, CELL_COUNT - 1, 0, 0, 0>
                    GameAction <ACTION_WALL, 0, 3, 4, WALL_HORIZONTAL>
                    GameAction <ACTION_WALL, 0, WALL_ROWS - 1, 0, WALL_VERTICAL>
    codecMessages   BYTE "M00", 0Ah, "M80", 0Ah, "H34", 0Ah, "V70", 0Ah
    CODEC_CASES     EQU 4
    ; out of range or not sendable: EncodeAction must refuse
    codecRefused    GameAction <ACTION_MOVE, CELL_COUNT, 0, 0, 0>
                    GameAction <ACTION_WALL, 0, WALL_ROWS, 0, WALL_HORIZONTAL>
                    GameAction <ACTION_WALL, 0, 0, WALL_COLS, WALL_VERTICAL>
                    GameAction <ACTION_WALL, 0, 0, 0, WALL_NONE>
                    GameAction <ACTION_QUIT, 0, 0, 0, 0>
    REFUSED_CASES   EQU 5
    ; malformed: bad digit, ':' just above '9', '/' just below '0', unknown letter, missing LF
    codecMalformed  BYTE "M4x", 0Ah, "H3:", 0Ah, "M/0", 0Ah, "X12", 0Ah, "M12", 0Dh
    MALFORMED_CASES EQU 5
    codecQuit       BYTE "Q__", 0Ah

.code
; TestNetCodec - EncodeAction / DecodeMessage round trips, refusals and malformed messages
; in:  none
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestNetCodec PROC USES ebx esi edi
    LOCAL message[NET_MSG_LEN]:BYTE, decoded:GameAction

    xor ebx, ebx
checkCodecCase:
    ; encode: exact bytes
    mov eax, ebx
    imul eax, eax, SIZEOF GameAction
    lea esi, codecActions[eax]
    invoke EncodeAction, esi, ADDR message
    test eax, eax
    jz codecFailed
    lea esi, message
    lea edi, codecMessages[ebx*NET_MSG_LEN]
    mov ecx, NET_MSG_LEN
    cld
    repe cmpsb
    jne codecFailed
    ; decode into a zeroed action: unused fields stay 0, so the whole struct must match
    lea edi, decoded
    mov ecx, SIZEOF GameAction
    xor al, al
    rep stosb
    lea esi, codecMessages[ebx*NET_MSG_LEN]
    invoke DecodeMessage, esi, ADDR decoded
    mov edx, ebx
    imul edx, edx, SIZEOF GameAction
    lea esi, codecActions[edx]
    cmp eax, [esi].GameAction.actKind
    jne codecFailed
    lea edi, decoded
    mov ecx, SIZEOF GameAction
    repe cmpsb
    jne codecFailed
    inc ebx
    cmp ebx, CODEC_CASES
    jb checkCodecCase

    xor ebx, ebx
checkRefused:
    mov eax, ebx
    imul eax, eax, SIZEOF GameAction
    lea esi, codecRefused[eax]
    invoke EncodeAction, esi, ADDR message
    test eax, eax
    jnz codecFailed
    inc ebx
    cmp ebx, REFUSED_CASES
    jb checkRefused

    xor ebx, ebx
checkMalformed:
    lea esi, codecMalformed[ebx*NET_MSG_LEN]
    invoke DecodeMessage, esi, ADDR decoded
    cmp eax, ACTION_NONE
    jne codecFailed
    inc ebx
    cmp ebx, MALFORMED_CASES
    jb checkMalformed

    invoke DecodeMessage, ADDR codecQuit, ADDR decoded
    cmp eax, ACTION_QUIT
    jne codecFailed
    mov eax, 1
    ret
codecFailed:
    xor eax, eax
    ret
TestNetCodec ENDP

; ReportBoardTest - record a [PASS]/[FAIL] entry for the test screen
; in:  pName, passed (1/0)
; out: none
; clobbers: eax, edx, flags
ReportBoardTest PROC, pName:PTR BYTE, passed:DWORD
    mov eax, testCount
    cmp eax, LENGTHOF testNames
    jae reportDone
    mov edx, pName
    mov testNames[eax*TYPE DWORD], edx
    mov edx, OFFSET failText
    cmp passed, 1
    jne recordResult
    mov edx, OFFSET passText
recordResult:
    mov testPrefixes[eax*TYPE DWORD], edx
    inc testCount
reportDone:
    ret
ReportBoardTest ENDP

; DrawTestReport - fit the recorded results and wait prompt in the current footer
; in:  none
; out: none
; clobbers: eax, ecx, edx, flags
DrawTestReport PROC USES ebx esi edi
    invoke DrawBoardSelection, ADDR gameData, NULL, RESULT_OK
    cmp layoutReady, 0
    je reportReady
    mov edi, footerY
    xor esi, esi
    xor ebx, ebx
nextResult:
    cmp ebx, testCount
    jae waitPrompt
    invoke PrintAt, esi, edi, COLOR_TEXT, testPrefixes[ebx*TYPE DWORD]
    invoke PrintAt, eax, edi, COLOR_TEXT, testNames[ebx*TYPE DWORD]
    cmp testNames[ebx*TYPE DWORD], OFFSET pathText
    jne advanceResult
    cmp failedPath, 0
    je advanceResult
    invoke PrintAt, eax, edi, COLOR_TEXT, ADDR pathCaseText
    cmp failedPath, 10
    jae printPathNumber
    invoke PutNumberAt, eax, edi, COLOR_TEXT, 0
printPathNumber:
    invoke PutNumberAt, eax, edi, COLOR_TEXT, failedPath
advanceResult:
    mov esi, eax
    inc ebx
    test ebx, TESTS_PER_ROW - 1
    jnz nextResult
    xor esi, esi
    inc edi
    jmp nextResult
waitPrompt:
    invoke PrintAt, esi, edi, COLOR_TEXT, ADDR waitText
reportReady:
    call PresentFrame
    ret
DrawTestReport ENDP

; RunBoardTests - run all self-test groups, then wait for a key
; in:  none
; out: none
; clobbers: eax, ecx, edx, flags
RunBoardTests PROC
    mov testCount, 0
    ; groups are independent: a failure does not stop the rest
    call TestGameReset
    invoke ReportBoardTest, OFFSET resetText, eax
    call TestCellIndices
    invoke ReportBoardTest, OFFSET cellText, eax
    call TestOpenEdges
    invoke ReportBoardTest, OFFSET edgeText, eax
    call TestRestarts
    invoke ReportBoardTest, OFFSET restartText, eax
    call TestNetCodec
    invoke ReportBoardTest, OFFSET codecText, eax
    call TestGoalRows
    invoke ReportBoardTest, OFFSET goalText, eax
    call TestAnchors
    invoke ReportBoardTest, OFFSET anchorText, eax
    call TestWallOwners
    invoke ReportBoardTest, OFFSET ownerText, eax
    call TestFourWins
    invoke ReportBoardTest, OFFSET winsText, eax
    call TestMoves
    invoke ReportBoardTest, OFFSET moveText, eax
    call TestJumps
    invoke ReportBoardTest, OFFSET jumpText, eax
    call TestWalls
    invoke ReportBoardTest, OFFSET wallText, eax
    call TestPaths
    mov failedPath, edx
    invoke ReportBoardTest, OFFSET pathText, eax
    call TestFourPlayerSetup
    invoke ReportBoardTest, OFFSET fourText, eax
    call TestCrowdJumps
    invoke ReportBoardTest, OFFSET crowdText, eax
    call TestActions
    invoke ReportBoardTest, OFFSET actionText, eax
    call TestFourWalls
    invoke ReportBoardTest, OFFSET roundText, eax
    call TestBuffer
    invoke ReportBoardTest, OFFSET bufferText, eax
    call TestRenderer
    invoke ReportBoardTest, OFFSET renderText, eax

    ; TestRenderer changed the layout. Refresh it from the real console.
    mov frameValid, 0
    call RefreshLayout
presentTests:
    call DrawTestReport
waitForTestKey:
    call ReadKeyEvent
    cmp eax, CMD_INPUT_ERROR
    je testsDone
    cmp al, 27
    je testsDone
    cmp eax, KEY_RESIZE
    je checkReportSize
    call IsBoardVisible
    test eax, eax
    jnz testsDone
checkReportSize:
    call RefreshLayout
    test eax, eax
    jnz presentTests
    jmp waitForTestKey
testsDone:
    ret
RunBoardTests ENDP
