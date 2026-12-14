; Input：讀取按鍵並轉成 GameAction（Phase 5 實作，目前為暫代版本）。
; 只能改變介面選取狀態（游標、模式、牆方向），不得直接修改正式棋局。
;
; 對外只有 ReadLocalAction 一個入口，介面固定：
;   match.inc 的 GetNextAction 對 SOURCE_LOCAL 的玩家呼叫它，
;   連線版會在同一個位置改呼叫 ReadRemoteAction，兩者輸出同一種 GameAction。
;
; Phase 5 預計在這裡加入（見 docs/ARCHITECTURE.md 第 5 節）：
;   ReadCommand       ReadChar 取得字元，對應 WASD、Enter、F、R、Esc 等命令
;   UpdateSelection   依模式在棋格或錨點範圍內移動游標，不跨列
;   ReadLocalAction   重複讀命令直到玩家按 Enter 確認一步，或按 Esc 離開

; ==================================================
; Procedure : ReadLocalAction
; 功能      : 讓目前玩家用鍵盤選出一步
; 輸入      : pGame（唯讀，currentPlayer 是要出手的人）、pAction 輸出位置
; 輸出      : 無，結果寫入 pAction
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 讀取一個按鍵
; 演算法    : 暫代版本：等任意鍵後回傳 ACTION_QUIT，讓主選單流程可以先跑通。
;             Phase 5 換成真正的游標操作時，名稱與參數不要改
; ==================================================
ReadLocalAction PROC, pGame:PTR GameState, pAction:PTR GameAction
    call ReadChar
    mov edx, pAction
    mov [edx].GameAction.actKind, ACTION_QUIT
    ret
ReadLocalAction ENDP
