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
; 演算法    : 先污染所有欄位，重設後逐欄檢查玩家及兩張表
; ==================================================
TestGameReset PROC USES esi edi
    LOCAL fixture:GameState

    lea esi, fixture
    mov edi, esi
    mov ecx, SIZEOF GameState
    mov al, 0A5h
    cld
    rep stosb
    invoke InitializeGame, esi
    cmp [esi].GameState.currentPlayer, FIRST_PLAYER
    jne resetFailed
    lea edi, [esi].GameState.players
    cmp [edi].PlayerState.cellId, P1_START_CELL
    jne resetFailed
    cmp [edi].PlayerState.remainingWalls, INITIAL_WALL_COUNT
    jne resetFailed
    add edi, SIZEOF PlayerState
    cmp [edi].PlayerState.cellId, P2_START_CELL
    jne resetFailed
    cmp [edi].PlayerState.remainingWalls, INITIAL_WALL_COUNT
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
    invoke InitializeGame, esi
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
    invoke InitializeGame, esi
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
; 功能      : 執行 Phase 2 的六組自我測試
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
    ret
RunBoardTests ENDP
