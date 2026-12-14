; GameManager：唯一能提交正式棋局變更的模組。
; 不讀鍵盤、不碰網路：動作一律以 GameAction 傳進 ApplyAction，
; 所以本機、四人、連線版共用同一套提交流程。

; ==================================================
; Procedure : InitializeGame
; 功能      : 建立可重複初始化的棋局，人數可為 2 或 4
; 輸入      : pGame 指向要初始化的 GameState、playerCount（PLAYERS_2P 或 PLAYERS_4P）
; 輸出      : EAX = RESULT_OK，或 ERR_BAD_PLAYER_COUNT（此時不改 pGame）
; 修改      : EAX、ECX、EDX、旗標，ESI、EDI 由 USES 保存
; 副作用    : 重設指定棋局的方向表、所有權表、所有玩家位子、行動權與勝者
; 演算法    : 先驗證人數，再分開初始化兩張表，重設玩家後從 FIRST_PLAYER 取得先手
; ==================================================
InitializeGame PROC USES esi edi, pGame:PTR GameState, playerCount:DWORD
    cmp playerCount, PLAYERS_2P
    je countValid
    cmp playerCount, PLAYERS_4P
    je countValid
    mov eax, ERR_BAD_PLAYER_COUNT
    ret
countValid:
    mov esi, pGame
    lea edx, [esi].GameState.wallAt
    invoke ClearBoard, edx
    ; 規則只需要方向表。空錨點沒有所有者，不能把 P1 的代號當空值。
    lea edi, [esi].GameState.wallOwner
    mov ecx, WALL_COUNT
    mov al, OWNER_NONE
    cld
    rep stosb
    lea edx, [esi].GameState.players
    invoke ResetPlayers, edx, playerCount
    mov eax, playerCount
    mov [esi].GameState.playerCount, eax
    mov [esi].GameState.currentPlayer, FIRST_PLAYER
    mov [esi].GameState.winner, NO_PLAYER
    mov eax, RESULT_OK
    ret
InitializeGame ENDP

; ==================================================
; Procedure : AdvanceTurn
; 功能      : 把行動權交給下一位玩家
; 輸入      : pGame
; 輸出      : 無
; 修改      : EAX、EDX、旗標
; 副作用    : 寫入 currentPlayer
; 演算法    : currentPlayer = (currentPlayer + 1) mod playerCount。
;             用「加一後比較、超過就歸零」代替 div：結果相同，
;             不用清 EDX，也不怕 playerCount 為 0 時除以零
; ==================================================
AdvanceTurn PROC, pGame:PTR GameState
    mov edx, pGame
    mov eax, [edx].GameState.currentPlayer
    inc eax
    cmp eax, [edx].GameState.playerCount
    jb turnChosen
    xor eax, eax
turnChosen:
    mov [edx].GameState.currentPlayer, eax
    ret
AdvanceTurn ENDP

; ==================================================
; Procedure : ApplyAction
; 功能      : 驗證並提交目前玩家的一步（移動或放牆），之後判勝或換手
; 輸入      : pGame、pAction 指向 GameAction（唯讀）
; 輸出      : EAX = RESULT_OK，或 Rules 的錯誤碼、ERR_BAD_ACTION、ERR_GAME_OVER
; 修改      : EAX、ECX、EDX、旗標，EBX、ESI、EDI 由 USES 保存
; 副作用    : 成功時修改棋局；失敗時棋局完全不變、不換手
; 演算法    : 1. 已有勝者就拒絕。
;             2. 移動：ValidateMove → MovePlayer → 落在目標邊就記錄勝者（不換手），
;                否則換手。
;             3. 放牆：ValidateWall → WriteWall、記錄牆主、SpendWall → 換手。
;             動作一律套在 currentPlayer 身上，來源（鍵盤或網路）不用傳玩家編號
; ==================================================
ApplyAction PROC USES ebx esi edi, pGame:PTR GameState, pAction:PTR GameAction
    mov esi, pGame
    mov edi, pAction
    cmp [esi].GameState.winner, NO_PLAYER
    jne actionGameOver
    mov ebx, [esi].GameState.currentPlayer
    mov eax, [edi].GameAction.actKind
    cmp eax, ACTION_MOVE
    je applyMove
    cmp eax, ACTION_WALL
    je applyWall
    mov eax, ERR_BAD_ACTION
    ret

applyMove:
    mov ecx, [edi].GameAction.actCell
    invoke ValidateMove, esi, ebx, ecx
    cmp eax, RESULT_OK
    jne actionDone
    lea edx, [esi].GameState.players
    mov ecx, [edi].GameAction.actCell
    invoke MovePlayer, edx, ebx, ecx
    mov ecx, [edi].GameAction.actCell
    invoke IsGoalCell, ebx, ecx
    test eax, eax
    jz passTurn
    ; 移動後先判勝，勝利時不換手
    mov [esi].GameState.winner, ebx
    mov eax, RESULT_OK
    ret

applyWall:
    mov eax, [edi].GameAction.actRow
    mov ecx, [edi].GameAction.actCol
    mov edx, [edi].GameAction.actWall
    invoke ValidateWall, esi, ebx, eax, ecx, edx
    cmp eax, RESULT_OK
    jne actionDone
    lea edx, [esi].GameState.wallAt
    mov eax, [edi].GameAction.actRow
    mov ecx, [edi].GameAction.actCol
    invoke WriteWall, edx, eax, ecx, [edi].GameAction.actWall
    invoke AnchorToIndex, [edi].GameAction.actRow, [edi].GameAction.actCol
    mov [esi+eax].GameState.wallOwner, bl
    lea edx, [esi].GameState.players
    invoke SpendWall, edx, ebx

passTurn:
    invoke AdvanceTurn, esi
    mov eax, RESULT_OK
actionDone:
    ret
actionGameOver:
    mov eax, ERR_GAME_OVER
    ret
ApplyAction ENDP
