; Input：讀取按鍵並轉成命令（Phase 5 實作，目前為空）。
; 只能改變介面選取狀態（游標、模式、牆方向），不得直接修改正式棋局。
;
; 預計程序（見 docs/ARCHITECTURE.md 第 2.3、8 節）：
;   ReadCommand       ReadChar 取得字元，對應 WASD、Enter、F、R、Esc 等命令
;   UpdateSelection   依模式在棋格或錨點範圍內移動游標，不跨列
