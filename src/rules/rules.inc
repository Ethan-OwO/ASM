; Rules：移動、跳躍與放牆驗證（Phase 3、4 實作，目前為空）。
; 只讀正式棋局，結果寫到呼叫端提供的落點清單或局部牆表副本。
; 不讀鍵盤、不畫畫面、不直接改 gameData。查邊一律走 GetOpenNeighbor。
;
; 預計程序（見 docs/ARCHITECTURE.md 第 5、6、8 節）：
;   BuildLegalMoves   列舉一般移動、直跳、側跳，最多 MAX_MOVES = 5 個
;   ValidateMove      Enter 時以相同列舉核對落點
;   CheckWallGeometry 拒絕完全重疊、十字交叉、同向部分重疊
;   ValidateWall      範圍、庫存、幾何，再於副本上對雙方各跑一次 HasPathToGoal
