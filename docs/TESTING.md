# CROSSGRID｜Phase 2 棋盤與測試資料

**目前可執行到棋盤預覽與自我測試。** 所有結果以課程 Windows 環境（ML、LINK、Irvine32）實際建置並執行 `main.exe` 為準。截至 2026-12-14 尚未在 Windows 實機執行。移動及放牆的完整整合驗收依 [ARCHITECTURE.md 第 10 節](ARCHITECTURE.md) 進行。

## 1. 在課程 Windows 環境重跑

1. 從原課程的命令提示字元進入專案**根目錄**（`make.bat` 所在處，`main.asm` 的 `INCLUDE src\...` 路徑以此為基準），使用原有的 32 位元 ML、LINK、Irvine32 和搜尋路徑。保持 [main.asm](../main.asm) 的 `main EQU start@0`。
2. 執行 `make.bat`。確認 ML 與 LINK 成功、`main.exe` 是本次輸出。批次檔遇錯也會停在 `pause`，若組譯或連結失敗，應記錄第一個錯誤訊息，避免執行前次產物。
3. 在同一視窗執行 `main.exe`，核對 [靜態棋盤預覽](ARCHITECTURE.md) 和下列測試結果。預設主配置需 110 × 43 以上，精簡配置需 74 × 25 以上。兩種視窗可分開啟動測試。若視窗太小或資訊查詢失敗，應顯示英文提示，略過棋盤定位，仍會執行啟用的測試。
4. [src/config.inc](../src/config.inc) 的 `RUN_BOARD_TESTS EQU 1` 啟用 [tests/board_tests.inc](../tests/board_tests.inc)。改為 0 後重新建置則只預覽。若做這項驗收，結束後恢復為 1 並重新建置。

```text
  [PASS] Reset  [PASS] Cells  [PASS] Edges
  [PASS] Goal rows  [PASS] Wall spans  [PASS] Owners
```

程式依課程範本以 `exit` 結束，請以六個群組的 `PASS` 或 `FAIL` 為準。測試使用局部資料，任何一組失敗仍會繼續其他組別。預覽標示 `CONTROLS / NOT ACTIVE`，尚無按鍵迴圈。

## 2. 驗證狀態

| 類別 | 方式 | 結果 |
|---|---|---|
| Windows 實機 | 原課程 ML、LINK、Kernel32、Irvine32 及真實 Console，執行 `make.bat` 與 `main.exe` | **未執行** |

測試只認 Windows 實機結果。不在 repo 內、別人無法重跑的工具（例如在其他作業系統上的相容組譯器或 CPU 模擬器）所得的結果不列入。實機跑過後，在下表「Windows」欄填入日期與 PASS / FAIL。

## 3. 驗收案例

`TestAllNeighbors` 以格號、邊的兩端及跨距獨立推算預期值，不呼叫正式查牆函式產生答案。

| 編號與目的 | 初始狀態與操作 | 預期結果 | Windows |
|---|---|---|---|
| P2-01 建置 | 原課程設定，執行 `make.bat` 與本次產生的 `main.exe` | 正確連結課程入口，顯示棋盤 | 未執行 |
| P2-02 新局 | `TestGameReset` 將局部棋局填入 A5h，再初始化 | 紅 P1 在 (0,4) 格號 4，藍 P2 在 (8,4) 格號 76。各 10 道牆，行動者為 P2。64 個方向為 0，64 個所有權為 FFh | 未執行 |
| P2-03 重新初始化與隔離 | `TestWallOwners` 改動局部資料後重設。另在各組及總測試前後比對正式棋局、堆疊 | 所有權不阻擋通路，變更玩家不改牆向，重開清除兩表。正式 148 bytes 與 ESP 保持不變 | 未執行 |
| P2-04 格號 | `TestCellIndices` 將 0–80 逐格往返，傳 81、`NO_CELL`、負列欄及上限值 | 全部往返一致，(8,8) 為 80，失敗不覆寫輸出座標 | 未執行 |
| P2-05 空盤 | `TestOpenEdges` 嘗試非法寫入和無效方向，再由 `TestAllNeighbors` 查 81 × 4 次 | 288 條有向通路、36 次越界，8 向右不可到 9 | 未執行 |
| P2-06 錨點 | `TestAnchors` 逐列掃描 8 × 8，再試負值與上界 | 索引依序 0–63，最後 (7,7) 合法，界外回傳 `NO_ANCHOR` | 未執行 |
| P2-07 單牆 | 每錨點各放 H、V。`TestWallSpan` 確認讀回、拒絕重寫，再遍歷四方向 | 128 × 324 = 41,472 次查詢。含 36,864 次原本在界內的有向通路。每配置僅 4 個方向受阻，其餘 284 個可走，36 個界外方向仍無效 | 未執行 |
| P2-08 整排目標 | `TestGoalRows` 對兩位玩家各查 81 格，再測無效玩家和格號 | P1 僅 72–80、P2 僅 0–8 為真。無效輸入為假 | 未執行 |
| P2-09 兩種版面 | 110 × 43、80 × 25 各啟動一次 | 主棋盤 70 × 35、精簡棋盤 34 × 17。九格紅底與九格藍底，64 交點，牆的方向、長度和紅藍歸屬正確 | 未執行 |
| P2-10 測試開關 | `RUN_BOARD_TESTS` 取 1 和 0 各組譯一次 | 開啟顯示六組測試，關閉僅預覽棋盤，正式棋局相同 | 未執行 |

若需定位失敗，在 `resetFailed`、`cellFailed`、`edgeFailed`、`goalFailed`、`anchorFailed`、`spanFailed`、`neighborsFailed` 或 `ownerFailed` 設中斷點。`TestAllNeighbors` 失敗時 ESI 是來源格號，EDI 是方向，EBX 是預期鄰格，EAX 是實際回傳值。
