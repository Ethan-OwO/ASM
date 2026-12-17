# CROSSGRID

用 32 位元 x86 組合語言寫的 Quoridor 類棋盤遊戲，在 Windows 主控台執行。

- 本機雙人或四人共用 9 × 9 棋盤，每回合**移動一次**或**放一道牆**，先抵達自己目標邊任一格的人獲勝。
- 放牆時用 BFS 確認每位玩家仍有路可走。

技術：MASM 6.11（ML + LINK）、[Irvine32](http://asmirvine.com/) 函式庫。

## 快速開始

需要課程環境：Windows、MASM 6.11、Irvine32（`Irvine32.inc`、`irvine32.lib` 在 ML / LINK 搜尋路徑上）。

```bat
git clone https://github.com/Ethan-OwO/ASM.git
cd ASM
make.bat
main.exe
```

- `make.bat` 必須在 repo **根目錄**執行，因為 `main.asm` 以根目錄為基準 `INCLUDE src\...`。
- 主控台視窗至少 74 × 25，完整版面需要 110 × 43。
- 預設先跑自測，按任意鍵進主選單。`1` 本機雙人、`2` 本機四人、`3` 連線、`Q` 離開。

## 連線對戰

兩台（或四台）電腦都連到同一個 relay 伺服器，輸入相同房號就會配對。

1. 伺服器：預設連到 GCP 上的 relay（`34.187.172.23:7777`）。本機測試可自己跑 `python3 server/relay.py`（聽 `0.0.0.0:7777`），連線時輸入 `127.0.0.1`。
2. 每位玩家在主選單按 `3`，選人數 `2` 或 `4`，輸入伺服器位址（`IP` 或 `IP:port`，直接 Enter 用 `config.inc` 的 `NET_DEFAULT_HOST`），再輸入房號（1–8 個英數字）。
3. 人數到齊自動開局。先加入的是 P1，第二位是 P2（先手），依此類推。側欄標 `YOU` 的是自己。
4. 對手回合時畫面顯示等待訊息，`Esc` 可開暫停選單（`M` 離開對局、`Q` 結束程式）。任何一人離開或斷線，其他人會看到提示並回主選單。

連線版沒有「再來一局」與斷線重連；要再玩就重新加入房間。

## 遊戲規則

| 項目 | 內容 |
|---|---|
| 棋盤 | 9 × 9，座標 (row, col)，左上為 (0,0) |
| 兩種模式 | P1 紅 (0,4) 往下到 row 8，P2 藍 (8,4) 往上到 row 0 |
| 四人局另有 | P3 黃 (4,0) 往右到 col 8，P4 紫 (4,8) 往左到 col 0 |
| 順序 | P2 先手。雙人交替，四人依順時針 P2 → P3 → P1 → P4 循環 |
| 牆 | 雙人每人 10 道，四人每人 5 道。每道長 2 格，水平垂直共用庫存，放下後不可移動 |
| 跳躍 | 相鄰且中間無牆時可直跳過一人。若對手後方是牆、邊界或另一人，改查兩側可通行的空格 |

完整規則（跳躍細節、放牆的重疊 / 交叉判定）見 [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) 第 1 節。

## 操作

| 模式 | 按鍵 |
|---|---|
| 移動 | WASD / 方向鍵選格、Enter 確認、F 進入放牆、Esc 暫停 |
| 放牆 | WASD / 方向鍵移動錨點、R 旋轉、Enter 確認、Esc 取消 |
| 暫停 / 結束 | N 同模式新局、M 回主選單重選模式、Q 離開（暫停時另支援 Esc 繼續） |

## 專案結構

```text
main.asm              程式入口、gameData，依相依順序 INCLUDE 所有模組
make.bat              建置腳本（課程原版）
src/config.inc        常數、結構、PROTO
src/core/             棋盤查詢（board.inc）、玩家狀態（player.inc）
src/rules/            BFS 路徑檢查（path.inc）、移動與放牆驗證（rules.inc）
src/game/game.inc     初始化、ApplyAction（驗證 → 提交 → 判勝 / 換手）
src/net/net.inc       Winsock 連線與 4 byte 訊息編解碼
src/ui/               鍵盤輸入、畫面繪製、選單（主選單／暫停／結束）
src/app/online.inc    連線大廳與遠端動作來源
src/app/match.inc     一局的主迴圈與動作來源分派
server/               relay.py（連線伺服器）、測試、systemd 設定
tests/board_tests.inc 自測
docs/                 架構規格與測試案例
```

模組只能由上往下呼叫，且只有 `game.inc` 會修改正式棋局。相依圖與各程序介面見 [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)。

## 開發進度

| 階段 | 內容 | 狀態 |
|---|---|---|
| 2 | 資料結構、棋盤查詢、自測 | 已寫 |
| 3 | 移動、跳躍、換手、判勝 | 已寫 |
| 4 | 放牆幾何、BFS、提交 | 幾何、BFS 與提交已寫 |
| 5 | 鍵盤操作、預覽、提示與錯誤回饋 | 已寫 |
| 6 | 選單、暫停、重開、結束畫面 | 已寫 |
| 4P | 本機四人對戰與模式切換 | 已寫 |
| Online | relay 配對、lockstep 連線對戰（2P / 4P） | 已寫 |

最新改動與完整驗收流程請見下方「測試」。

## 測試

`src/config.inc` 中 `RUN_BOARD_TESTS EQU 1`（預設）時，`main.exe` 啟動會先印出 17 組自測結果。全部通過時的預期輸出如下。

```text
  [PASS] Reset  [PASS] Cells  [PASS] Edges  [PASS] Restart  [PASS] Codec
  [PASS] Goal rows  [PASS] Wall spans  [PASS] Owners  [PASS] 4P wins
  [PASS] Moves  [PASS] Jumps  [PASS] Walls  [PASS] BFS
  [PASS] 4P setup  [PASS] Crowd jumps  [PASS] Actions  [PASS] 4P walls
```

測試結果只認 Windows 實機。規則驗收案例見 [docs/TESTING.md](docs/TESTING.md)，實測結果寫在 PR 說明。

## 參與開發

- 先讀 [CLAUDE.md](CLAUDE.md)：程式慣例（`PROC` + `INVOKE`、暫存器使用、程序標頭格式、檔案編碼 CRLF）。
- 新增模組時同時更新 `main.asm` 的 INCLUDE 順序與 `docs/ARCHITECTURE.md`。
- 新增規則時在 `docs/TESTING.md` 補驗收案例。
- 改動以 PR 合併到 `main`；編譯產物（`.exe`、`.obj`、`.pdb`、`.lst`）不進 repo。
- 開 PR 前先 rebase 到最新的 `main`（合併前 `main` 又有更新時再做一次）：

  ```bash
  git fetch origin
  git rebase origin/main
  git push --force-with-lease   # 只推自己的分支，不要對 main 用
  ```
