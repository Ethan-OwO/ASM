; 測試只使用 LOCAL 棋局或牆表。測試失敗也不會改到 gameData。
.data
    passText      BYTE "  [PASS] ",0
    failText      BYTE "  [FAIL] ",0
    resetText     BYTE "Reset",0
    cellText      BYTE "Cells",0
    edgeText      BYTE "Edges",0
    goalText      BYTE "Goal rows",0
    anchorText    BYTE "Wall spans",0
    ownerText     BYTE "Owners",0

.code
; ==================================================
; Procedure : TestGameReset
; 功能      : 確認初始化不依賴資料原本是零
; 輸入      : 無
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，ESI、EDI 由 USES 保存
; 副作用    : 只使用局部棋局
; 演算法    : 先污染所有欄位，重設後逐欄檢查玩家、空位子、人數、勝者及兩張表
; ==================================================
TestGameReset PROC USES esi edi
    LOCAL fixture:GameState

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
    ; 雙人局沒上場的位子是空的
    add edi, SIZEOF PlayerState
    cmp [edi].PlayerState.cellId, NO_CELL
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

; ==================================================
; Procedure : TestCellIndices
; 功能      : 驗證每個格號的雙向轉換與邊界
; 輸入      : 無
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，ESI 由 USES 保存
; 副作用    : 只使用局部座標
; 演算法    : 逐格拆解再組合，另測越界時是否保留輸出
; ==================================================
TestCellIndices PROC USES esi
    LOCAL gridRow:DWORD, gridCol:DWORD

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

; ==================================================
; Procedure : TestAllNeighbors
; 功能      : 獨立核對每個格子的四個方向，涵蓋空盤和單牆配置
; 輸入      : pWalls、兩條受阻邊的小格號、跨邊的格號差。空盤差值傳 0。
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，EBX、ESI、EDI 由 USES 保存
; 副作用    : 只讀取測試牆表
; 演算法    : 從格號及列寬獨立推算鄰格，以邊的兩端比對，避免重用查牆公式
; ==================================================
TestAllNeighbors PROC USES ebx esi edi, pWalls:PTR BYTE, edgeA:DWORD, edgeB:DWORD, stride:DWORD
    LOCAL colIndex:DWORD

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

; ==================================================
; Procedure : TestOpenEdges
; 功能      : 檢查空棋盤及不合法的寫入、方向和格號
; 輸入      : 無
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，EDI 由 USES 保存
; 副作用    : 只使用局部牆表
; 演算法    : 嘗試錯誤操作後，遍歷空盤全部方向
; ==================================================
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

; ==================================================
; Procedure : TestGoalRows
; 功能      : 核對兩名玩家整排終點及無效輸入
; 輸入      : 無
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，EBX、ESI 由 USES 保存
; 副作用    : 無
; 演算法    : 以格號範圍獨立驗證第一列和最後一列，包含非中央格
; ==================================================
TestGoalRows PROC USES ebx esi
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

; ==================================================
; Procedure : TestWallSpan
; 功能      : 一道牆只應阻斷兩條無向邊，其餘通路不變
; 輸入      : gridRow、gridCol、wallKind
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，EBX、ESI、EDI 由 USES 保存
; 副作用    : 只寫入局部牆表
; 演算法    : 計算受阻邊的小格號及跨距，交給 TestAllNeighbors 驗證
; ==================================================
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

; ==================================================
; Procedure : TestAnchors
; 功能      : 驗證所有錨點與兩種方向
; 輸入      : 無
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，EBX、ESI、EDI 由 USES 保存
; 副作用    : 無正式棋局寫入
; 演算法    : 逐列逐欄核對連續編號，再測最右與最下的非法位置
; ==================================================
TestAnchors PROC USES ebx esi edi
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

; ==================================================
; Procedure : TestWallOwners
; 功能      : 確認所有權不產生阻擋，改色也不改變牆的方向
; 輸入      : 無
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，ESI、EDI 由 USES 保存
; 副作用    : 只寫入局部棋局
; 演算法    : 同一錨點分別測試只有顏色、只有方向、變更玩家及重開
; ==================================================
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

; ---------- Rules：移動、跳躍、放牆（docs/TESTING.md 的 T05–T12、T16、T24） ----------
.data
    moveText      BYTE "Moves",0
    jumpText      BYTE "Jumps",0
    wallText      BYTE "Walls",0
    ; 預期落點清單，順序不拘。格號 = 列 * BOARD_COLS + 欄
    startMoves    DWORD 7 * BOARD_COLS + 4, 8 * BOARD_COLS + 3, 8 * BOARD_COLS + 5
    t06Moves      DWORD 2 * BOARD_COLS + 4, 3 * BOARD_COLS + 3, 3 * BOARD_COLS + 5, 5 * BOARD_COLS + 4
    t07Moves      DWORD 2 * BOARD_COLS + 4, 3 * BOARD_COLS + 3, 3 * BOARD_COLS + 5, 4 * BOARD_COLS + 3, 4 * BOARD_COLS + 5
    t07bMoves     DWORD 2 * BOARD_COLS + 4, 3 * BOARD_COLS + 5, 4 * BOARD_COLS + 5
    t24Moves      DWORD 2 * BOARD_COLS + 4, 3 * BOARD_COLS + 3, 3 * BOARD_COLS + 5
    t08Moves      DWORD 6 * BOARD_COLS + 4, 7 * BOARD_COLS + 3, 7 * BOARD_COLS + 5, 8 * BOARD_COLS + 3, 8 * BOARD_COLS + 5
    t16Moves      DWORD 8 * BOARD_COLS + 0

.code
; ==================================================
; Procedure : PlaceFixture
; 功能      : 初始化測試棋局並把兩位玩家放到指定格
; 輸入      : pGame（局部棋局）、p1Cell、p2Cell
; 輸出      : 無
; 修改      : EAX、ECX、EDX、旗標，ESI 由 USES 保存
; 副作用    : 只寫入 pGame
; 演算法    : InitializeGame 後覆寫兩個 cellId
; ==================================================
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

; ==================================================
; Procedure : ExpectMoves
; 功能      : 比對 BuildLegalMoves 的結果與預期落點集合，並逐一跑 ValidateMove
; 輸入      : pGame、playerId、pExpected 指向 DWORD 陣列、expectedCount
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，EBX、ESI、EDI 由 USES 保存
; 副作用    : 無
; 演算法    : 數量相同且每個預期格都在結果裡，兩邊又都不重複，
;             所以兩個集合相等。每個預期格另外要被 ValidateMove 接受
; ==================================================
ExpectMoves PROC USES ebx esi edi, pGame:PTR GameState, playerId:DWORD, pExpected:PTR DWORD, expectedCount:DWORD
    LOCAL moves[MAX_MOVES]:DWORD, moveCount:DWORD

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

; ==================================================
; Procedure : ExpectWall
; 功能      : 檢查 ValidateWall 回傳指定結果碼
; 輸入      : pGame、playerId、gridRow、gridCol、wallKind、expected
; 輸出      : EAX = 1 相符，0 不符
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 無
; 演算法    : 呼叫後比較 EAX
; ==================================================
ExpectWall PROC, pGame:PTR GameState, playerId:DWORD, gridRow:DWORD, gridCol:DWORD, wallKind:DWORD, expected:DWORD
    invoke ValidateWall, pGame, playerId, gridRow, gridCol, wallKind
    cmp eax, expected
    sete al
    movzx eax, al
    ret
ExpectWall ENDP

; ==================================================
; Procedure : TestMoves
; 功能      : 一般移動與 ValidateMove 的拒絕情況（T05、T06）
; 輸入      : 無
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，ESI 由 USES 保存
; 副作用    : 只使用局部棋局
; 演算法    : 開局 P2 在底邊只有 3 步；P1 (3,4) 面對 P2 (4,4) 只能直跳，
;             不能踩對手、不能斜走，玩家編號與格號越界都拒絕
; ==================================================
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

; ==================================================
; Procedure : TestJumps
; 功能      : 直跳、側跳、隔牆與邊界（T07、T24、T08、T16）
; 輸入      : 無
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，ESI、EDI 由 USES 保存
; 副作用    : 只使用局部棋局
; 演算法    : 每個局面用 WriteWall 擺牆，再比對完整落點集合
; ==================================================
TestJumps PROC USES esi edi
    LOCAL fixture:GameState

    lea esi, fixture
    lea edi, [esi].GameState.wallAt

    ; T07：對手後方有牆 → 兩側跳；再加 V(3,3) 擋住左側跳
    invoke PlaceFixture, esi, 3 * BOARD_COLS + 4, 4 * BOARD_COLS + 4
    invoke WriteWall, edi, 4, 4, WALL_HORIZONTAL
    invoke ExpectMoves, esi, PLAYER_ONE, OFFSET t07Moves, LENGTHOF t07Moves
    test eax, eax
    jz jumpsFailed
    invoke WriteWall, edi, 3, 3, WALL_VERTICAL
    invoke ExpectMoves, esi, PLAYER_ONE, OFFSET t07bMoves, LENGTHOF t07bMoves
    test eax, eax
    jz jumpsFailed

    ; T24：兩人之間有牆 → 第一步就被擋，沒有任何跳躍
    invoke PlaceFixture, esi, 3 * BOARD_COLS + 4, 4 * BOARD_COLS + 4
    invoke WriteWall, edi, 3, 4, WALL_HORIZONTAL
    invoke ExpectMoves, esi, PLAYER_ONE, OFFSET t24Moves, LENGTHOF t24Moves
    test eax, eax
    jz jumpsFailed

    ; T08：對手在底邊 → 邊界視同牆，兩側跳都落在目標列
    invoke PlaceFixture, esi, 7 * BOARD_COLS + 4, 8 * BOARD_COLS + 4
    invoke ExpectMoves, esi, PLAYER_ONE, OFFSET t08Moves, LENGTHOF t08Moves
    test eax, eax
    jz jumpsFailed

    ; T16：P1 被 H(5,0)、V(6,0) 圍住，只能直跳過 P2 到 (8,0)
    invoke PlaceFixture, esi, 6 * BOARD_COLS + 0, 7 * BOARD_COLS + 0
    invoke WriteWall, edi, 5, 0, WALL_HORIZONTAL
    invoke WriteWall, edi, 6, 0, WALL_VERTICAL
    invoke ExpectMoves, esi, PLAYER_ONE, OFFSET t16Moves, LENGTHOF t16Moves
    ret
jumpsFailed:
    xor eax, eax
    ret
TestJumps ENDP

; ==================================================
; Procedure : TestWalls
; 功能      : 放牆的範圍、方向、庫存、重疊與交叉（T10、T11、T12）
; 輸入      : 無
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，ESI、EDI 由 USES 保存
; 副作用    : 只使用局部棋局
; 演算法    : 逐一比對 ValidateWall 的結果碼，最後確認驗證沒有寫入棋局。
;             路徑檢查（T14、T15）等 HasPathToGoal 實作後再補
; ==================================================
TestWalls PROC USES esi edi
    LOCAL fixture:GameState

    lea esi, fixture
    lea edi, [esi].GameState.wallAt
    invoke InitializeGame, esi, PLAYERS_2P

    ; 範圍、方向、玩家編號；邊上的錨點合法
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

    ; T12：庫存 0 拒絕，且不下溢
    lea edx, [esi].GameState.players
    mov [edx].PlayerState.remainingWalls, 0
    invoke ExpectWall, esi, PLAYER_ONE, 0, 0, WALL_HORIZONTAL, ERR_NO_WALLS_LEFT
    test eax, eax
    jz wallsFailed
    lea edx, [esi].GameState.players
    cmp [edx].PlayerState.remainingWalls, 0
    jne wallsFailed
    mov [edx].PlayerState.remainingWalls, WALLS_2P

    ; T10、T11：已有 H(3,3)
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
    ; 驗證通過也不能寫進棋局
    invoke GetWallAt, edi, 3, 5
    cmp eax, WALL_NONE
    jne wallsFailed
    lea edx, [esi].GameState.players
    cmp [edx].PlayerState.remainingWalls, WALLS_2P
    jne wallsFailed

    ; T10：已有 V(3,3)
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

; ---------- 四人版預留與 GameManager（docs/TESTING.md 的 T30–T36） ----------
.data
    fourText      BYTE "4P setup",0
    crowdText     BYTE "Crowd jumps",0
    actionText    BYTE "Actions",0
    ; T32：P1 (4,4)、P2 (3,4)、P3 (2,4)、P4 (3,5)
    t32Moves      DWORD 3 * BOARD_COLS + 3, 4 * BOARD_COLS + 3, 4 * BOARD_COLS + 5, 5 * BOARD_COLS + 4
    ; T33：P1 (4,4)、P2 (3,4)、P3 (2,4)、P4 (4,5)，加 V(3,5)
    t33Moves      DWORD 3 * BOARD_COLS + 3, 3 * BOARD_COLS + 5, 5 * BOARD_COLS + 5, 5 * BOARD_COLS + 4, 4 * BOARD_COLS + 3

.code
; ==================================================
; Procedure : TestFourPlayerSetup
; 功能      : 四人局初始化、目標邊與換手（T30、T31）
; 輸入      : 無
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，ESI、EDI 由 USES 保存
; 副作用    : 只使用局部棋局
; 演算法    : 人數 3 要被拒絕；4 人時檢查出生格與每人 5 道牆；
;             左右兩位的目標是第 8 欄與第 0 欄；換手 3 → 0，雙人局 1 → 0 → 1
; ==================================================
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
    cmp [edi].PlayerState.remainingWalls, WALLS_4P
    jne fourFailed
    cmp [edi + 3 * SIZEOF PlayerState].PlayerState.remainingWalls, WALLS_4P
    jne fourFailed

    ; T30：目標邊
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

    ; T31：換手
    mov [esi].GameState.currentPlayer, PLAYER_FOUR
    invoke AdvanceTurn, esi
    cmp [esi].GameState.currentPlayer, PLAYER_ONE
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

; ==================================================
; Procedure : PlaceFour
; 功能      : 初始化四人測試棋局並把四位玩家放到指定格
; 輸入      : pGame（局部棋局）、四個格號
; 輸出      : 無
; 修改      : EAX、ECX、EDX、旗標，ESI 由 USES 保存
; 副作用    : 只寫入 pGame
; 演算法    : InitializeGame 後覆寫四個 cellId
; ==================================================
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

; ==================================================
; Procedure : TestCrowdJumps
; 功能      : 多位對手時的跳躍（T32、T33）
; 輸入      : 無
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，ESI、EDI 由 USES 保存
; 副作用    : 只使用局部棋局
; 演算法    : T32 對手後方還有對手 → 不能連跳兩人，改側跳，有人的側邊不能落；
;             T33 兩個方向的側跳落在同一斜角，清單只能出現一次
; ==================================================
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

; ==================================================
; Procedure : TestActions
; 功能      : ApplyAction 的提交、拒絕、換手與判勝（T34–T36）
; 輸入      : 無
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，ESI、EDI 由 USES 保存
; 副作用    : 只使用局部棋局
; 演算法    : 合法移動與放牆會寫入並換手；非法動作棋局不變；
;             走到目標邊記錄勝者且不換手，之後的動作都拒絕
; ==================================================
TestActions PROC USES esi edi
    LOCAL fixture:GameState, action:GameAction

    lea esi, fixture
    lea edi, [esi].GameState.players
    invoke InitializeGame, esi, PLAYERS_2P

    ; T34：P2 先手往上一步，換給 P1
    mov action.actKind, ACTION_MOVE
    mov action.actCell, 7 * BOARD_COLS + 4
    invoke ApplyAction, esi, ADDR action
    cmp eax, RESULT_OK
    jne actionsFailed
    cmp [edi + SIZEOF PlayerState].PlayerState.cellId, 7 * BOARD_COLS + 4
    jne actionsFailed
    cmp [esi].GameState.currentPlayer, PLAYER_ONE
    jne actionsFailed

    ; 非法移動：P1 不能一次走兩格，棋局不變
    mov action.actCell, 2 * BOARD_COLS + 4
    invoke ApplyAction, esi, ADDR action
    cmp eax, ERR_ILLEGAL_MOVE
    jne actionsFailed
    cmp [edi].PlayerState.cellId, P1_START_CELL
    jne actionsFailed
    cmp [esi].GameState.currentPlayer, PLAYER_ONE
    jne actionsFailed

    ; 不認得的動作種類
    mov action.actKind, ACTION_NONE
    invoke ApplyAction, esi, ADDR action
    cmp eax, ERR_BAD_ACTION
    jne actionsFailed

    ; T35：P1 放 H(3,3)，寫牆、記錄牆主、扣牆、換手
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

    ; T36：P1 (7,4) 走到 (8,4) 獲勝，不換手；之後的動作都拒絕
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

; ==================================================
; Procedure : ReportBoardTest
; 功能      : 列印單一測試群組的結果
; 輸入      : pName 指向測試名稱，passed 為布林值
; 輸出      : 無
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 輸出一個測試結果
; 演算法    : 根據回傳值選取 PASS 或 FAIL
; ==================================================
ReportBoardTest PROC, pName:PTR BYTE, passed:DWORD
    mov edx, OFFSET failText
    cmp passed, 1
    jne printResult
    mov edx, OFFSET passText
printResult:
    call WriteString
    mov edx, pName
    call WriteString
    ret
ReportBoardTest ENDP

; ==================================================
; Procedure : RunBoardTests
; 功能      : 執行 Board、Rules 與 GameManager 的十二組自我測試
; 輸入      : 無
; 輸出      : 無
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 將各組結果寫入 Console
; 演算法    : 各組獨立執行，前一組失敗也繼續測試
; ==================================================
RunBoardTests PROC
    call TestGameReset
    invoke ReportBoardTest, OFFSET resetText, eax
    call TestCellIndices
    invoke ReportBoardTest, OFFSET cellText, eax
    call TestOpenEdges
    invoke ReportBoardTest, OFFSET edgeText, eax
    call Crlf
    call TestGoalRows
    invoke ReportBoardTest, OFFSET goalText, eax
    call TestAnchors
    invoke ReportBoardTest, OFFSET anchorText, eax
    call TestWallOwners
    invoke ReportBoardTest, OFFSET ownerText, eax
    call Crlf
    call TestMoves
    invoke ReportBoardTest, OFFSET moveText, eax
    call TestJumps
    invoke ReportBoardTest, OFFSET jumpText, eax
    call TestWalls
    invoke ReportBoardTest, OFFSET wallText, eax
    call Crlf
    call TestFourPlayerSetup
    invoke ReportBoardTest, OFFSET fourText, eax
    call TestCrowdJumps
    invoke ReportBoardTest, OFFSET crowdText, eax
    call TestActions
    invoke ReportBoardTest, OFFSET actionText, eax
    call Crlf
    ret
RunBoardTests ENDP
