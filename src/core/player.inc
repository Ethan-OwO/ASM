; Player：玩家位置與剩餘牆數。只寫入已驗證的資料，不判斷規則。
; 座位固定：編號決定出生格與目標邊（目標邊的表在 board.inc）。

.data
    startCellTable  DWORD P1_START_CELL, P2_START_CELL, P3_START_CELL, P4_START_CELL

.code
; ==================================================
; Procedure : ResetPlayers
; 功能      : 依本局人數設定每位玩家的出生位置與初始庫存
; 輸入      : pPlayers 指向 MAX_PLAYERS 個連續的 PlayerState、playerCount（2 或 4，
;             由 InitializeGame 先驗證）
; 輸出      : 無
; 修改      : EAX、ECX、EDX、旗標，ESI 由 USES 保存
; 副作用    : 覆寫全部 MAX_PLAYERS 格玩家資料
; 演算法    : 上場的位子從 startCellTable 取出生格，庫存依人數取 WALLS_2P 或
;             WALLS_4P；沒上場的位子填 NO_CELL 與 0，掃描佔位時永遠不會命中
; ==================================================
ResetPlayers PROC USES esi, pPlayers:PTR PlayerState, playerCount:DWORD
    mov edx, WALLS_2P
    cmp playerCount, PLAYERS_4P
    jne stockChosen
    mov edx, WALLS_4P
stockChosen:
    mov esi, pPlayers
    xor ecx, ecx
resetSlot:
    cmp ecx, playerCount
    jae emptySlot
    mov eax, startCellTable[ecx*TYPE DWORD]
    mov [esi].PlayerState.cellId, eax
    mov [esi].PlayerState.remainingWalls, edx
    jmp slotDone
emptySlot:
    mov [esi].PlayerState.cellId, NO_CELL
    mov [esi].PlayerState.remainingWalls, 0
slotDone:
    add esi, SIZEOF PlayerState
    inc ecx
    cmp ecx, MAX_PLAYERS
    jb resetSlot
    ret
ResetPlayers ENDP

; ==================================================
; Procedure : GetPlayerAt
; 功能      : 找出站在指定格上的玩家
; 輸入      : pGame（唯讀）、cellIndex
; 輸出      : EAX = 玩家編號，沒有人時為 NO_PLAYER
; 修改      : EAX、ECX、EDX、旗標，ESI 由 USES 保存
; 副作用    : 無
; 演算法    : 只掃描 0 到 playerCount - 1。上限再夾到 MAX_PLAYERS，
;             避免未初始化的 playerCount 讓迴圈讀出陣列
; ==================================================
GetPlayerAt PROC USES esi, pGame:PTR GameState, cellIndex:DWORD
    mov esi, pGame
    mov ecx, [esi].GameState.playerCount
    cmp ecx, MAX_PLAYERS
    jbe countClamped
    mov ecx, MAX_PLAYERS
countClamped:
    lea esi, [esi].GameState.players
    mov edx, cellIndex
    xor eax, eax
scanPlayer:
    cmp eax, ecx
    jae nobodyThere
    cmp [esi].PlayerState.cellId, edx
    je playerFound
    add esi, SIZEOF PlayerState
    inc eax
    jmp scanPlayer
nobodyThere:
    mov eax, NO_PLAYER
playerFound:
    ret
GetPlayerAt ENDP

; ==================================================
; Procedure : MovePlayer
; 功能      : 把玩家移到已驗證的格子
; 輸入      : pPlayers、playerId、cellIndex
; 輸出      : 無
; 修改      : EAX、EDX、旗標
; 副作用    : 寫入 players[playerId].cellId
; 演算法    : 依結構大小計算位移後寫入；合法性由 Rules 先檢查
; ==================================================
MovePlayer PROC, pPlayers:PTR PlayerState, playerId:DWORD, cellIndex:DWORD
    mov edx, pPlayers
    mov eax, playerId
    imul eax, eax, SIZEOF PlayerState
    add edx, eax
    mov eax, cellIndex
    mov [edx].PlayerState.cellId, eax
    ret
MovePlayer ENDP

; ==================================================
; Procedure : SpendWall
; 功能      : 扣掉玩家一道牆
; 輸入      : pPlayers、playerId
; 輸出      : 無
; 修改      : EAX、EDX、旗標
; 副作用    : players[playerId].remainingWalls 減一
; 演算法    : ValidateWall 已確認庫存大於 0，這裡不會下溢
; ==================================================
SpendWall PROC, pPlayers:PTR PlayerState, playerId:DWORD
    mov edx, pPlayers
    mov eax, playerId
    imul eax, eax, SIZEOF PlayerState
    dec [edx+eax].PlayerState.remainingWalls
    ret
SpendWall ENDP
