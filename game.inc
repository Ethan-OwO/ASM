; ==================================================
; Procedure : InitializeGame
; 功能      : 建立可重複初始化的雙人棋局
; 輸入      : pGame 指向要初始化的 GameState
; 輸出      : 無
; 修改      : EAX、ECX、EDX、旗標，ESI、EDI 由 USES 保存
; 副作用    : 重設指定棋局的方向表、所有權表、兩位玩家及行動權
; 演算法    : 分開初始化兩張表，重設玩家後從 FIRST_PLAYER 取得先手
; ==================================================
InitializeGame PROC USES esi edi, pGame:PTR GameState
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
    invoke ResetPlayers, edx
    mov [esi].GameState.currentPlayer, FIRST_PLAYER
    ret
InitializeGame ENDP
