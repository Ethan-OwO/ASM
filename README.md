# CROSSGRID

用 32 位元 x86 組合語言寫的 Quoridor 類棋盤遊戲，在 Windows 主控台執行。

- 9 × 9 棋盤，每回合**移動一格**或**放一道牆**，先走到對面底線的人獲勝。
- 牆不能把任何一方的路完全封死（放牆時用 BFS 檢查）。
- 目前開放本機雙人；四人模式與連線模式已預留接口，選單上標示 `(not yet)`。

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
- 預設會先跑自測（見下方「測試」），按任意鍵後進入主選單：`1` 本機雙人、`Q` 離開。

## 遊戲規則

| 項目 | 內容 |
|---|---|
| 棋盤 | 9 × 9，座標 (row, col)，左上為 (0,0) |
| 起點 / 目標 | P1 紅方 (0,4) → row 8；P2 藍方 (8,4) → row 0 |
| 先手 | P2 |
| 牆 | 每人 10 道，長 2 格，水平垂直共用庫存，放下後不可移動 |
| 跳躍 | 對手相鄰時可直跳到對手後方；後方被牆或邊界擋住時改為側跳 |

完整規則（跳躍細節、放牆的重疊 / 交叉判定）見 [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) 第 1 節。

## 操作

> 鍵盤輸入（Phase 5）尚未完成，目前進棋盤後按任意鍵就回主選單。以下為規劃中的按鍵。

| 模式 | 按鍵 |
|---|---|
| 移動 | WASD 選格、Enter 確認、F 進入放牆、Esc 暫停 |
| 放牆 | WASD 移動錨點、R 旋轉、Enter 確認、Esc 取消 |
| 暫停 / 結束 | N 新局、M 主選單、Q 離開 |

## 專案結構

```text
main.asm              程式入口、gameData，依相依順序 INCLUDE 所有模組
make.bat              建置腳本（課程原版）
src/config.inc        常數、結構、PROTO
src/core/             棋盤查詢（board.inc）、玩家狀態（player.inc）
src/rules/            BFS 路徑檢查（path.inc）、移動與放牆驗證（rules.inc）
src/game/game.inc     初始化、ApplyAction（驗證 → 提交 → 判勝 / 換手）
src/ui/               鍵盤輸入、畫面繪製、主選單
src/app/match.inc     一局的主迴圈與動作來源分派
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
| 5 | 鍵盤操作、預覽、局部重畫 | 未開始 |
| 6 | 選單、暫停、重開、結束畫面 | 主選單、勝者畫面已寫 |

以上程式碼都還沒在 Windows 實機驗證過，驗證流程見下方「測試」。

## 測試

`src/config.inc` 中 `RUN_BOARD_TESTS EQU 1`（預設）時，`main.exe` 啟動會先印出十三組自測結果。BFS 包含雙人和四人路徑檢查。

```text
  [PASS] Reset  [PASS] Cells  [PASS] Edges
  [PASS] Goal rows  [PASS] Wall spans  [PASS] Owners
  [PASS] Moves  [PASS] Jumps  [PASS] Walls  [PASS] BFS
  [PASS] 4P setup  [PASS] Crowd jumps  [PASS] Actions
```

測試結果只認 Windows 實機。規則驗收案例與紀錄表見 [docs/TESTING.md](docs/TESTING.md)。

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
