; Player：玩家位置與剩餘牆數。只寫入已驗證的資料，不判斷規則。
; 後續 Phase 3 的 MovePlayer、Phase 4 的 SpendWall 也放在這裡。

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
