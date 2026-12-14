# CROSSGRID

本機 Quoridor 類遊戲（目前開放雙人，已預留四人與連線接口），Windows Console，32 位元 MASM（ML 6.11）+ Irvine32。規格見 `docs/ARCHITECTURE.md`。

## 建置與執行

```bat
make.bat      :: 在 repo 根目錄執行，產生 main.exe
main.exe      :: 視窗至少 74 × 25，主版面 110 × 43
```

`make.bat` 是課程原版（`ML /c /coff /Zi main.asm` + `LINK /entry:start`），沿用不改。`main.asm` 保留課程範本的 `INCLUDE Irvine32.inc`、`main EQU start@0`、`exit`、`END main`。

## 專案結構

```text
main.asm              入口、gameData、INCLUDE 所有模組
src/config.inc        常數、結構、PROTO
src/core/board.inc    座標換算、牆表、查邊、目標邊
src/core/player.inc   玩家位置、庫存、佔位查詢
src/rules/path.inc    BFS
src/rules/rules.inc   移動、跳躍、放牆驗證
src/game/game.inc     初始化、ApplyAction（提交、換手、判勝）
src/ui/input.inc      按鍵 → GameAction
src/ui/render.inc     畫面
src/ui/menu.inc       主選單
src/app/match.inc     一局的主迴圈、動作來源分派
tests/board_tests.inc 自測（RUN_BOARD_TESTS）
```

- 只有 `main.asm` 做 `INCLUDE`，順序就是相依順序（被呼叫者在前）。新增檔案時一併更新 `main.asm` 與 ARCHITECTURE.md。
- 常數放 `src/config.inc`，用 `BOARD_COLS`、`WALL_COLS`、`CELL_COUNT`、`WALL_COUNT` 等名稱而不是數字。格號列寬 9、錨點列寬 8，容易混。
- 只有 `game.inc` 修改 `gameData`。Rules 試放牆在局部副本上做；Renderer 只讀。
- 玩家數不寫死：迴圈跑到 `GameState.playerCount`，陣列開 `MAX_PLAYERS`，終點用 `IsGoalCell`，找棋子用 `GetPlayerAt`。
- 動作一律轉成 `GameAction` 交給 `ApplyAction`；新的動作來源（網路）接在 `GetNextAction`。
- 查兩格之間有沒有牆統一用 `GetOpenNeighbor` / `IsWallBetween`。規則與 BFS 只看 `wallAt`，`wallOwner` 只用來配色。

## 程式慣例

- `PROC` + 具名參數 + `INVOKE`（stdcall），區域變數用 `LOCAL`。
- 回傳值放 EAX：`Is…/Has…` 回傳 1/0，`Validate…/Try…` 回傳 `RESULT_OK = 0` 或錯誤碼。
- EAX、ECX、EDX 可被破壞；用到 EBX、ESI、EDI 寫進 `USES`。
- `INVOKE` 傳 `ADDR 區域變數` 時 MASM 會用 `lea eax`，同一個 INVOKE 裡不要再傳 EAX。
- 範圍檢查用無號 `jae`（負數會變成很大的無號數）。讀 BYTE 用 `movzx`，`div` 前清 EDX。
- 程序上方用統一的註解標頭：Procedure、功能、輸入、輸出、修改、副作用、演算法。
- `.asm` / `.inc` 用 UTF-8 無 BOM、CRLF（`.gitattributes` 設 `-text`，Git 不會自動轉換）。中文只寫在註解，字串用 ASCII。

## 測試

- `src/config.inc` 設 `RUN_BOARD_TESTS EQU 1`，`main.exe` 啟動後會印出十二組 `[PASS]/[FAIL]`，按任意鍵後進主選單。
- 規則案例與結果紀錄在 `docs/TESTING.md`，新增規則時順便補案例。

## Git

- 改動透過 PR 合併到 `main`。
- 編譯產物（`.exe/.obj/.pdb/.lst`）與 PDF、影片等大檔不進 repo。
