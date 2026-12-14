; Pathfinding：BFS 判斷玩家能否抵達自己的目標邊。
; 只依賴 Board 的純查詢（GetOpenNeighbor、IsGoalCell），忽略對手佔位。
; 終點判斷一律呼叫 IsGoalCell(playerId, cell)，不要寫死「row 0 / row 8」：
; 四人版左右兩位的目標是第 0 欄、第 8 欄，IsGoalCell 已經依編號處理。
; Queue 與 Visited 只供單次搜尋使用，每次搜尋前全部重設。
;
; 目前是暫代版本：介面已固定，內容永遠回傳 1。
; 換成 docs/ARCHITECTURE.md 第 4 節的 BFS 時，名稱、參數、回傳值都不要改，
; ValidateWall 直接呼叫這個程序。

; ==================================================
; Procedure : HasPathToGoal
; 功能      : 判斷玩家能否在指定牆表上走到自己的目標邊
; 輸入      : pWalls 指向 WALL_COUNT 個 BYTE（可為副本）、startCell、
;             playerId（0 到 MAX_PLAYERS - 1，用來查目標邊）
; 輸出      : EAX = 1 可達，0 不可達
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 無，不寫入牆表
; 演算法    : 暫代版本直接回傳 1；正式版本見 ARCHITECTURE.md 第 4 節
; ==================================================
HasPathToGoal PROC, pWalls:PTR BYTE, startCell:DWORD, playerId:DWORD
    mov eax, 1
    ret
HasPathToGoal ENDP
