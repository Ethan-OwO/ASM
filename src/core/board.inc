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
; Procedure : IsOnEdge
; 功能      : 判斷格子是否貼著棋盤的某一側邊緣
; 輸入      : cellIndex、direction（DIR_UP / DIR_RIGHT / DIR_DOWN / DIR_LEFT）
; 輸出      : EAX = 1 在該側邊緣，0 不在或輸入無效
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 無
; 演算法    : 上下兩側比列號、左右兩側比欄號，分別和 0 或最大值比較
; ==================================================
IsOnEdge PROC, cellIndex:DWORD, direction:DWORD
    LOCAL gridRow:DWORD, gridCol:DWORD

    invoke IndexToCell, cellIndex, ADDR gridRow, ADDR gridCol
    test eax, eax
    jz notOnEdge
    mov eax, gridRow
    xor edx, edx                ; EDX = 要比較的邊界值
    cmp direction, DIR_UP
    je compareEdge
    mov edx, BOARD_ROWS - 1
    cmp direction, DIR_DOWN
    je compareEdge
    mov eax, gridCol
    xor edx, edx
    cmp direction, DIR_LEFT
    je compareEdge
    mov edx, BOARD_COLS - 1
    cmp direction, DIR_RIGHT
    jne notOnEdge
compareEdge:
    cmp eax, edx
    sete al
    movzx eax, al
    ret
notOnEdge:
    xor eax, eax
    ret
IsOnEdge ENDP

; 玩家編號 → 目標邊。座位固定，所以目標只由編號決定，不必傳整個棋局。
.data
    goalSideTable   DWORD P1_GOAL_SIDE, P2_GOAL_SIDE, P3_GOAL_SIDE, P4_GOAL_SIDE
.code

; ==================================================
; Procedure : IsGoalCell
; 功能      : 判斷合法格號是否位於指定玩家的目標邊
; 輸入      : playerId（0 到 MAX_PLAYERS - 1）、cellIndex
; 輸出      : EAX = 1 抵達目標邊，0 尚未抵達或輸入無效
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 無
; 演算法    : 查表取得目標邊，再交給 IsOnEdge。雙人局等同舊版的比較目標列；
;             四人局的左右兩位就是比較目標欄，BFS 不用改
; ==================================================
IsGoalCell PROC, playerId:DWORD, cellIndex:DWORD
    mov eax, playerId
    cmp eax, MAX_PLAYERS
    jae outsideGoal
    mov eax, goalSideTable[eax*TYPE DWORD]
    invoke IsOnEdge, cellIndex, eax
    ret
outsideGoal:
    xor eax, eax
    ret
IsGoalCell ENDP
