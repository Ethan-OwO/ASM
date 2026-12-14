; Board 使用從 0 起算的座標。任何陣列定址都先檢查範圍。
; 這些程序不讀取按鍵，也不需要知道 Console 座標。

; ==================================================
; Procedure : IsInsideBoard
; 功能      : 判斷座標能否站立在棋盤範圍內
; 輸入      : gridRow、gridCol
; 輸出      : EAX = 1 在界內，0 在界外
; 修改      : EAX、旗標
; 副作用    : 無
; 演算法    : 無號比較讓負數的二補數也落在上限之外
; ==================================================
IsInsideBoard PROC, gridRow:DWORD, gridCol:DWORD
    xor eax, eax
    cmp gridRow, BOARD_ROWS
    jae boardChecked
    cmp gridCol, BOARD_COLS
    jae boardChecked
    inc eax
boardChecked:
    ret
IsInsideBoard ENDP

; ==================================================
; Procedure : IsInsideAnchor
; 功能      : 判斷座標能否作為 2 x 2 區塊的左上格
; 輸入      : gridRow、gridCol
; 輸出      : EAX = 1 在界內，0 在界外
; 修改      : EAX、旗標
; 副作用    : 無
; 演算法    : 排除棋盤最後一列與最後一欄
; ==================================================
IsInsideAnchor PROC, gridRow:DWORD, gridCol:DWORD
    xor eax, eax
    cmp gridRow, WALL_ROWS
    jae anchorChecked
    cmp gridCol, WALL_COLS
    jae anchorChecked
    inc eax
anchorChecked:
    ret
IsInsideAnchor ENDP

; ==================================================
; Procedure : CellToIndex
; 功能      : 將棋格座標換成格號
; 輸入      : gridRow、gridCol
; 輸出      : EAX = 格號，越界時為 NO_CELL
; 修改      : EAX、旗標
; 副作用    : 無
; 演算法    : 列號乘上每列格數，再加欄號
; ==================================================
CellToIndex PROC, gridRow:DWORD, gridCol:DWORD
    invoke IsInsideBoard, gridRow, gridCol
    test eax, eax
    jz invalidCell
    imul eax, gridRow, BOARD_COLS
    add eax, gridCol
    ret
invalidCell:
    mov eax, NO_CELL
    ret
CellToIndex ENDP

; ==================================================
; Procedure : IndexToCell
; 功能      : 將格號拆成列、欄座標
; 輸入      : cellIndex、兩個 DWORD 輸出位置 pRow、pCol
; 輸出      : EAX = 1 成功，0 表示格號無效
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 只有成功時才寫入兩個輸出位置
; 演算法    : 格號除以棋盤寬度，商為列號、餘數為欄號
; ==================================================
IndexToCell PROC, cellIndex:DWORD, pRow:PTR DWORD, pCol:PTR DWORD
    mov eax, cellIndex
    cmp eax, CELL_COUNT
    jae invalidIndex
    xor edx, edx
    mov ecx, BOARD_COLS
    div ecx
    mov ecx, pRow
    mov [ecx], eax
    mov ecx, pCol
    mov [ecx], edx
    mov eax, 1
    ret
invalidIndex:
    xor eax, eax
    ret
IndexToCell ENDP

; ==================================================
; Procedure : AnchorToIndex
; 功能      : 將牆壁錨點轉成牆表索引
; 輸入      : gridRow、gridCol
; 輸出      : EAX = 牆表索引，越界時為 NO_ANCHOR
; 修改      : EAX、旗標
; 副作用    : 無
; 演算法    : 錨點每列比棋格少一個，使用 WALL_COLS
; ==================================================
AnchorToIndex PROC, gridRow:DWORD, gridCol:DWORD
    invoke IsInsideAnchor, gridRow, gridCol
    test eax, eax
    jz invalidAnchor
    imul eax, gridRow, WALL_COLS
    add eax, gridCol
    ret
invalidAnchor:
    mov eax, NO_ANCHOR
    ret
AnchorToIndex ENDP

; ==================================================
; Procedure : ClearBoard
; 功能      : 清除指定牆表，不影響玩家資料
; 輸入      : pWalls 指向 WALL_COUNT 個 BYTE
; 輸出      : 無
; 修改      : EAX、ECX、旗標，EDI 由 USES 保存
; 副作用    : 清空整份牆表，方向旗標 DF 歸零
; 演算法    : 由低位址開始逐位元組填入 WALL_NONE
; ==================================================
ClearBoard PROC USES edi, pWalls:PTR BYTE
    mov edi, pWalls
    mov ecx, WALL_COUNT
    mov al, WALL_NONE
    cld
    rep stosb
    ret
ClearBoard ENDP

; ==================================================
; Procedure : GetWallAt
; 功能      : 安全查詢錨點，方便查邊時忽略界外的相鄰錨點
; 輸入      : pWalls、gridRow、gridCol
; 輸出      : EAX = WALL_HORIZONTAL、WALL_VERTICAL，空白或界外為 WALL_NONE
; 修改      : EAX、EDX、旗標
; 副作用    : 無
; 演算法    : 驗證索引後讀一個 BYTE 並零擴充
; ==================================================
GetWallAt PROC, pWalls:PTR BYTE, gridRow:DWORD, gridCol:DWORD
    invoke AnchorToIndex, gridRow, gridCol
    cmp eax, NO_ANCHOR
    je outsideWallTable
    mov edx, pWalls
    movzx eax, BYTE PTR [edx+eax]
    ret
outsideWallTable:
    mov eax, WALL_NONE
    ret
GetWallAt ENDP

; ==================================================
; Procedure : WriteWall
; 功能      : 在空錨點寫入一道牆，供已驗證的動作或測試使用
; 輸入      : pWalls、gridRow、gridCol、wallKind
; 輸出      : EAX = 1 已寫入，0 表示拒絕
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 成功時只修改指定牆表的一個 BYTE
; 演算法    : 檢查方向、範圍及空位，鄰牆衝突與路徑由 Rules 處理
; ==================================================
WriteWall PROC, pWalls:PTR BYTE, gridRow:DWORD, gridCol:DWORD, wallKind:DWORD
    cmp wallKind, WALL_HORIZONTAL
    je checkWallSlot
    cmp wallKind, WALL_VERTICAL
    jne rejectWrite
checkWallSlot:
    invoke AnchorToIndex, gridRow, gridCol
    cmp eax, NO_ANCHOR
    je rejectWrite
    mov edx, pWalls
    cmp BYTE PTR [edx+eax], WALL_NONE
    jne rejectWrite
    mov ecx, wallKind
    mov [edx+eax], cl
    mov eax, 1
    ret
rejectWrite:
    xor eax, eax
    ret
WriteWall ENDP

; ==================================================
; Procedure : IsWallBetween
; 功能      : 判斷兩個相鄰棋格的共用邊上是否有牆
; 輸入      : pWalls、fromCell、toCell
; 輸出      : EAX = 1 有牆，0 無牆或兩格沒有共用邊
; 修改      : EAX、ECX、EDX、旗標，ESI、EDI 由 USES 保存
; 副作用    : 無
; 演算法    : 以較上或較左格為基準，檢查可能覆蓋該邊的兩個錨點
; ==================================================
IsWallBetween PROC USES esi edi, pWalls:PTR BYTE, fromCell:DWORD, toCell:DWORD
    LOCAL gridRow:DWORD, gridCol:DWORD

    mov esi, fromCell
    mov edi, toCell
    cmp esi, edi
    jbe cellsOrdered
    xchg esi, edi
cellsOrdered:
    cmp edi, CELL_COUNT
    jae noSharedWall
    invoke IndexToCell, esi, ADDR gridRow, ADDR gridCol
    sub edi, esi
    cmp edi, BOARD_COLS
    je checkHorizontal
    cmp edi, 1
    jne noSharedWall

    ; 編號差一也可能是上一列尾端和下一列開頭。
    cmp gridCol, BOARD_COLS - 1
    je noSharedWall
    invoke GetWallAt, pWalls, gridRow, gridCol
    cmp eax, WALL_VERTICAL
    je foundWall
    dec gridRow
    invoke GetWallAt, pWalls, gridRow, gridCol
    cmp eax, WALL_VERTICAL
    je foundWall
    jmp noSharedWall

checkHorizontal:
    invoke GetWallAt, pWalls, gridRow, gridCol
    cmp eax, WALL_HORIZONTAL
    je foundWall
    dec gridCol
    invoke GetWallAt, pWalls, gridRow, gridCol
    cmp eax, WALL_HORIZONTAL
    jne noSharedWall
foundWall:
    mov eax, 1
    ret
noSharedWall:
    xor eax, eax
    ret
IsWallBetween ENDP

; ==================================================
; Procedure : GetOpenNeighbor
; 功能      : 查詢指定方向的單步通路，忽略玩家佔位
; 輸入      : pWalls、fromCell、direction
; 輸出      : EAX = 鄰格編號，方向無效、越界或被擋時為 NO_CELL
; 修改      : EAX、ECX、EDX、旗標，ESI 由 USES 保存
; 副作用    : 無
; 演算法    : 先移動座標再換回格號，確認相鄰後才查牆
; ==================================================
GetOpenNeighbor PROC USES esi, pWalls:PTR BYTE, fromCell:DWORD, direction:DWORD
    LOCAL gridRow:DWORD, gridCol:DWORD

    invoke IndexToCell, fromCell, ADDR gridRow, ADDR gridCol
    test eax, eax
    jz noNeighbor
    cmp direction, DIR_UP
    je stepUp
    cmp direction, DIR_RIGHT
    je stepRight
    cmp direction, DIR_DOWN
    je stepDown
    cmp direction, DIR_LEFT
    jne noNeighbor
    dec gridCol
    jmp checkNeighbor
stepUp:
    dec gridRow
    jmp checkNeighbor
stepRight:
    inc gridCol
    jmp checkNeighbor
stepDown:
    inc gridRow
checkNeighbor:
    invoke CellToIndex, gridRow, gridCol
    cmp eax, NO_CELL
    je noNeighbor
    mov esi, eax
    invoke IsWallBetween, pWalls, fromCell, esi
    test eax, eax
    jnz noNeighbor
    mov eax, esi
    ret
noNeighbor:
    mov eax, NO_CELL
    ret
GetOpenNeighbor ENDP

; ==================================================
; Procedure : IsGoalCell
; 功能      : 判斷合法格號是否位於指定玩家的目標列
; 輸入      : playerId、cellIndex
; 輸出      : EAX = 1 抵達目標列，0 尚未抵達或輸入無效
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 無
; 演算法    : 先檢查玩家和格號，只比較列號，涵蓋最左及最右的終點
; ==================================================
IsGoalCell PROC, playerId:DWORD, cellIndex:DWORD
    LOCAL gridRow:DWORD, gridCol:DWORD

    cmp playerId, MAX_PLAYERS
    jae outsideGoal
    invoke IndexToCell, cellIndex, ADDR gridRow, ADDR gridCol
    test eax, eax
    jz outsideGoal
    mov ecx, P1_GOAL_ROW
    cmp playerId, PLAYER_ONE
    je compareGoal
    mov ecx, P2_GOAL_ROW
compareGoal:
    xor eax, eax
    cmp gridRow, ecx
    sete al
    ret
outsideGoal:
    xor eax, eax
    ret
IsGoalCell ENDP

; Player
; ==================================================
; Procedure : ResetPlayers
; 功能      : 設定兩名玩家的出生位置與初始庫存
; 輸入      : pPlayers 指向兩個連續的 PlayerState
; 輸出      : 無
; 修改      : 旗標，ESI 由 USES 保存
; 副作用    : 覆寫兩名玩家資料
; 演算法    : 依結構大小走到下一名玩家，避免寫死位移
; ==================================================
ResetPlayers PROC USES esi, pPlayers:PTR PlayerState
    mov esi, pPlayers
    mov [esi].PlayerState.cellId, P1_START_CELL
    mov [esi].PlayerState.remainingWalls, INITIAL_WALL_COUNT
    add esi, SIZEOF PlayerState
    mov [esi].PlayerState.cellId, P2_START_CELL
    mov [esi].PlayerState.remainingWalls, INITIAL_WALL_COUNT
    ret
ResetPlayers ENDP
