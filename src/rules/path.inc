; Pathfinding：BFS 判斷玩家能否抵達目標列（Phase 4 實作，目前為空）。
; 只依賴 Board 的純查詢（GetOpenNeighbor、IsGoalCell），忽略對手佔位。
; Queue 與 Visited 只供單次搜尋使用，每次搜尋前全部重設。
;
; 預計程序（見 docs/ARCHITECTURE.md 第 6.4 節）：
;   HasPathToGoal     輸入牆表指標、起始格、玩家編號，EAX = 1 可達、0 不可達
