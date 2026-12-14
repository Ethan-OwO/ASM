; Match：一局的主迴圈。位在所有模組之上，負責把「動作來源」接到 GameManager。
;
;   畫面 → GetNextAction（依目前玩家的來源）→ ApplyAction → 判勝
;
; 規則與提交不知道動作從哪裡來；要換來源只改 playerSource 表：
;   本機雙人  所有位子 SOURCE_LOCAL
;   本機四人  同上，只是 InitializeGame 傳 PLAYERS_4P
;   連線版    自己的位子 SOURCE_LOCAL，其他位子 SOURCE_REMOTE
.data
    playerSource    DWORD MAX_PLAYERS DUP(SOURCE_LOCAL)
    winnerText      BYTE "  Winner: P",0

.code
; ==================================================
; Procedure : GetNextAction
; 功能      : 依目前玩家的來源取得下一步
; 輸入      : pGame（唯讀）、pAction 輸出位置
; 輸出      : 無，結果寫入 pAction
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 視來源讀鍵盤（之後也可能讀網路）
; 演算法    : 查 playerSource[currentPlayer] 後分派。
;             用比較分派而不是函式指標：INVOKE 間接呼叫要另外宣告 TYPEDEF PROTO，
;             來源只有兩三種，比較就夠清楚
; ==================================================
GetNextAction PROC, pGame:PTR GameState, pAction:PTR GameAction
    mov edx, pGame
    mov eax, [edx].GameState.currentPlayer
    cmp eax, MAX_PLAYERS
    jae sourceUnavailable
    mov eax, playerSource[eax*TYPE DWORD]
    cmp eax, SOURCE_LOCAL
    jne sourceUnavailable
    invoke ReadLocalAction, pGame, pAction
    ret
sourceUnavailable:
    ; SOURCE_REMOTE：連線版在這裡呼叫 ReadRemoteAction(pGame, pAction)
    mov edx, pAction
    mov [edx].GameAction.actKind, ACTION_QUIT
    ret
GetNextAction ENDP

; ==================================================
; Procedure : RunMatch
; 功能      : 依模式開一局，直到有人獲勝或玩家離開
; 輸入      : mode（MODE_LOCAL_2P；其他模式尚未開放，直接返回）
; 輸出      : 無
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 經由 GameManager 修改 gameData、寫入 Console
; 演算法    : 1. 依模式設定每個位子的來源與人數，InitializeGame。
;             2. 迴圈：畫面 → GetNextAction → ACTION_QUIT 就結束 →
;                ApplyAction。非法動作棋局不變，直接重問同一位玩家。
;             3. 出現勝者後畫最後局面、顯示勝者並等待按鍵
; ==================================================
RunMatch PROC, mode:DWORD
    LOCAL action:GameAction

    cmp mode, MODE_LOCAL_2P
    jne matchDone
    mov ecx, MAX_PLAYERS
setSource:
    mov playerSource[ecx*TYPE DWORD - TYPE DWORD], SOURCE_LOCAL
    loop setSource
    invoke InitializeGame, ADDR gameData, PLAYERS_2P

matchLoop:
    invoke DrawBoard, ADDR gameData
    invoke GetNextAction, ADDR gameData, ADDR action
    cmp action.actKind, ACTION_QUIT
    je matchDone
    invoke ApplyAction, ADDR gameData, ADDR action
    ; 連線版：EAX = RESULT_OK 且出手者是 SOURCE_LOCAL 時，在這裡把 action 送給對方
    cmp gameData.winner, NO_PLAYER
    je matchLoop

    invoke DrawBoard, ADDR gameData
    mov edx, OFFSET winnerText
    call WriteString
    mov eax, gameData.winner
    inc eax                     ; 編號從 0 起算，畫面顯示 P1、P2
    call WriteDec
    call Crlf
    call WaitMsg
matchDone:
    ret
RunMatch ENDP
