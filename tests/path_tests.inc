; BFS tests run under RunBoardTests. All fixtures and wall tables are local.
IF QUEUE_CAPACITY NE CELL_COUNT
    .ERR <BFS queue must hold one entry per cell>
ENDIF
IF VISITED_COUNT NE CELL_COUNT
    .ERR <BFS visited must hold one byte per cell>
ENDIF

; TestPathCandidate - reject a path-blocking wall and leave the entire game unchanged
; in:  pGame, gridRow, gridCol, wallKind
; out: EAX = 1 pass, 0 fail
; clobbers: eax, ecx, edx, flags
TestPathCandidate PROC USES esi edi, pGame:PTR GameState, gridRow:DWORD, gridCol:DWORD, wallKind:DWORD
    LOCAL snapshot:GameState, action:GameAction

    mov esi, pGame
    lea edi, snapshot
    mov ecx, SIZEOF GameState
    cld
    rep movsb

    mov esi, pGame
    mov edx, [esi].GameState.currentPlayer
    invoke ValidateWall, esi, edx, gridRow, gridCol, wallKind
    cmp eax, ERR_WALL_BLOCKS_PATH
    jne candidateFailed

    ; Check the commit path too, including stock, owner and turn.
    mov action.actKind, ACTION_WALL
    mov eax, gridRow
    mov action.actRow, eax
    mov eax, gridCol
    mov action.actCol, eax
    mov eax, wallKind
    mov action.actWall, eax
    invoke ApplyAction, esi, ADDR action
    cmp eax, ERR_WALL_BLOCKS_PATH
    jne candidateFailed
    lea edi, snapshot
    mov ecx, SIZEOF GameState
    cld
    repe cmpsb
    jne candidateFailed
    mov eax, 1
    ret
candidateFailed:
    xor eax, eax
    ret
TestPathCandidate ENDP

; TestPaths - check paths, blocked goals, search isolation and array bounds
; in:  none
; out: EAX = 1 pass, 0 fail. EDX = 0 on success or the first failing case number
; clobbers: eax, ecx, edx, flags
TestPaths PROC USES ebx esi edi
    LOCAL fixture:GameState, openWalls[WALL_COUNT]:BYTE

    ; EBX tracks the case. EDI points to the fixture and ESI to its wall table.
    lea edi, fixture
    lea esi, [edi].GameState.wallAt
    invoke InitializeGame, edi, PLAYERS_2P

    ; B01: both players can reach their goal edges on an empty board.
    mov ebx, 1
    invoke HasPathToGoal, esi, P1_START_CELL, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed
    invoke HasPathToGoal, esi, P2_START_CELL, PLAYER_TWO
    cmp eax, 1
    jne pathsFailed

    ; B02: start at a corner on the goal edge and succeed on the first dequeue.
    mov ebx, 2
    invoke HasPathToGoal, esi, CELL_COUNT - 1, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed
    invoke HasPathToGoal, esi, 0, PLAYER_TWO
    cmp eax, 1
    jne pathsFailed

    ; B03: a horizontal wall blocks the first step down, but a detour exists.
    mov ebx, 3
    invoke WriteWall, esi, 0, CENTER_COL, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, P1_START_CELL, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed

    ; B04: a vertical wall blocks the step right and leaves the way down open.
    mov ebx, 4
    invoke ClearBoard, esi
    invoke WriteWall, esi, 0, CENTER_COL, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, P1_START_CELL, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed

    ; B05: from (1,0) P1 has to return to row 0 before going around the walls.
    mov ebx, 5
    invoke ClearBoard, esi
    invoke WriteWall, esi, 1, 0, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, 1, 1, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, BOARD_COLS, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed

    ; B06 / T16: the only way out is (6,0) -> (7,0) -> (8,0). Ignore P2 at (7,0).
    mov ebx, 6
    invoke ClearBoard, esi
    mov [edi].GameState.players.cellId, (BOARD_ROWS - 3) * BOARD_COLS
    lea edx, [edi].GameState.players
    add edx, SIZEOF PlayerState
    mov [edx].PlayerState.cellId, (BOARD_ROWS - 2) * BOARD_COLS
    invoke WriteWall, esi, BOARD_ROWS - 4, 0, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, BOARD_ROWS - 3, 0, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, [edi].GameState.players.cellId, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed

    ; B07: surround (1,1) on all four sides. Both wall orientations matter.
    mov ebx, 7
    invoke ClearBoard, esi
    invoke WriteWall, esi, 0, 1, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, 1, 1, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, 1, 0, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, 0, 0, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, BOARD_COLS + 1, PLAYER_ONE
    test eax, eax
    jnz pathsFailed

    ; B08: overlapping horizontal walls seal off the last row.
    mov ebx, 8
    invoke ClearBoard, esi
    xor edx, edx
sealLastRow:
    mov BYTE PTR [esi+edx+(WALL_ROWS-1)*WALL_COLS], WALL_HORIZONTAL
    inc edx
    cmp edx, WALL_COLS
    jb sealLastRow
    invoke HasPathToGoal, esi, P1_START_CELL, PLAYER_ONE
    test eax, eax
    jnz pathsFailed

    ; B09 / T15: H(0,7) blocks only P2. ValidateWall must check the second player.
    mov ebx, 9
    invoke InitializeGame, edi, PLAYERS_2P
    lea edx, [edi].GameState.players
    add edx, SIZEOF PlayerState
    mov [edx].PlayerState.cellId, 3 * BOARD_COLS - 1
    invoke WriteWall, esi, 2, WALL_COLS - 1, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, 1, WALL_COLS - 1, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, 3 * BOARD_COLS - 1, PLAYER_TWO
    cmp eax, 1
    jne pathsFailed
    invoke TestPathCandidate, edi, 0, WALL_COLS - 1, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, 0, WALL_COLS - 1, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, P1_START_CELL, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed
    invoke HasPathToGoal, esi, 3 * BOARD_COLS - 1, PLAYER_TWO
    test eax, eax
    jnz pathsFailed

    ; B10 / T14: H(7,0) blocks only P1.
    mov ebx, 10
    invoke InitializeGame, edi, PLAYERS_2P
    mov [edi].GameState.players.cellId, (BOARD_ROWS - 3) * BOARD_COLS
    invoke WriteWall, esi, BOARD_ROWS - 4, 0, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, BOARD_ROWS - 3, 0, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    invoke TestPathCandidate, edi, WALL_ROWS - 1, 0, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, WALL_ROWS - 1, 0, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, [edi].GameState.players.cellId, PLAYER_ONE
    test eax, eax
    jnz pathsFailed
    invoke HasPathToGoal, esi, P2_START_CELL, PLAYER_TWO
    cmp eax, 1
    jne pathsFailed

    ; B11: alternate open and blocked wall tables at the same start. Expect 1, 0, 1.
    mov ebx, 11
    invoke ClearBoard, ADDR openWalls
    invoke HasPathToGoal, ADDR openWalls, [edi].GameState.players.cellId, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed
    invoke HasPathToGoal, esi, [edi].GameState.players.cellId, PLAYER_ONE
    test eax, eax
    jnz pathsFailed
    invoke HasPathToGoal, ADDR openWalls, [edi].GameState.players.cellId, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed

    ; B12: search from the last cell to the only entrance at cell 0, then seal it.
    ; Reject invalid cell and player ids and a null wall table before indexing.
    mov ebx, 12
    invoke ClearBoard, esi
    mov edx, 1
sealFirstRow:
    mov BYTE PTR [esi+edx], WALL_HORIZONTAL
    inc edx
    cmp edx, WALL_COLS
    jb sealFirstRow
    invoke HasPathToGoal, esi, CELL_COUNT - 1, PLAYER_TWO
    cmp eax, 1
    jne pathsFailed
    mov BYTE PTR [esi], WALL_HORIZONTAL
    invoke HasPathToGoal, esi, CELL_COUNT - 1, PLAYER_TWO
    test eax, eax
    jnz pathsFailed
    invoke HasPathToGoal, esi, CELL_COUNT, PLAYER_ONE
    test eax, eax
    jnz pathsFailed
    invoke HasPathToGoal, esi, NO_CELL, PLAYER_TWO
    test eax, eax
    jnz pathsFailed
    invoke HasPathToGoal, esi, 0, MAX_PLAYERS
    test eax, eax
    jnz pathsFailed
    invoke HasPathToGoal, 0, 0, PLAYER_TWO
    test eax, eax
    jnz pathsFailed

    ; B13: P3 can reach the right edge until vertical walls seal the last column.
    mov ebx, 13
    invoke InitializeGame, edi, PLAYERS_4P
    invoke HasPathToGoal, esi, P3_START_CELL, PLAYER_THREE
    cmp eax, 1
    jne pathsFailed
    mov edx, WALL_COLS - 1
sealRightEdge:
    mov BYTE PTR [esi+edx], WALL_VERTICAL
    add edx, WALL_COLS
    cmp edx, WALL_COUNT
    jb sealRightEdge
    invoke HasPathToGoal, esi, P3_START_CELL, PLAYER_THREE
    test eax, eax
    jnz pathsFailed

    ; B14: mirror the test for P4 and the left edge.
    mov ebx, 14
    invoke ClearBoard, esi
    invoke HasPathToGoal, esi, P4_START_CELL, PLAYER_FOUR
    cmp eax, 1
    jne pathsFailed
    xor edx, edx
sealLeftEdge:
    mov BYTE PTR [esi+edx], WALL_VERTICAL
    add edx, WALL_COLS
    cmp edx, WALL_COUNT
    jb sealLeftEdge
    invoke HasPathToGoal, esi, P4_START_CELL, PLAYER_FOUR
    test eax, eax
    jnz pathsFailed

    ; B15: two open corridors on row 0. Only P3 loses a path if V(0,7) is added.
    mov ebx, 15
    invoke ClearBoard, esi
    lea edx, [edi].GameState.players
    mov [edx + PLAYER_THREE * SIZEOF PlayerState].PlayerState.cellId, BOARD_COLS - 3
    mov [edx + PLAYER_FOUR * SIZEOF PlayerState].PlayerState.cellId, 2
    invoke WriteWall, esi, 0, WALL_COLS - 2, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, 0, WALL_COLS - 3, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, 0, 1, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, 0, 2, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    ; A harmless wall must pass for all four players before either blocking trial.
    invoke ValidateWall, edi, PLAYER_TWO, CENTER_ROW, CENTER_COL, WALL_HORIZONTAL
    cmp eax, RESULT_OK
    jne pathsFailed
    invoke TestPathCandidate, edi, 0, WALL_COLS - 1, WALL_VERTICAL
    test eax, eax
    jz pathsFailed

    ; B16: on the unchanged fixture V(0,0) blocks only P4, the last player checked.
    mov ebx, 16
    invoke TestPathCandidate, edi, 0, 0, WALL_VERTICAL
    test eax, eax
    jz pathsFailed

    xor edx, edx
    mov eax, 1
    ret
pathsFailed:
    mov edx, ebx
    xor eax, eax
    ret
TestPaths ENDP
