# CROSSGRID

本機雙人、四人與連線（relay）Quoridor 類遊戲。Windows Console，32 位元 MASM（ML 6.11）+ Irvine32。規格見 `docs/ARCHITECTURE.md`。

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
src/ui/buffer.inc     主控台設定、back buffer、PresentFrame（一次 WriteConsoleOutputA；Windows Terminal 改送 VT 文字）
src/ui/input.inc      按鍵 → GameAction（含暫停觸發）
src/ui/render.inc     畫面、可走提示、放牆預覽、錯誤訊息
src/net/net.inc       Winsock 連線、4 byte 訊息收送、GameAction 編解碼
src/ui/menu.inc       主選單、暫停與結束畫面
src/app/online.inc    連線大廳（房號、等開局）、ReadRemoteAction
src/app/match.inc     一局的主迴圈、動作來源分派、送出本機動作
server/relay.py       Python relay（房號配對、轉發），test_relay.py 為其測試
tests/path_tests.inc  BFS 雙人與四人案例
tests/render_tests.inc 緩衝區與畫面自測
tests/board_tests.inc 自測入口（RUN_BOARD_TESTS）
```

- 只有 `main.asm` 做 `INCLUDE`，順序就是相依順序（被呼叫者在前）。新增檔案時一併更新 `main.asm` 與 ARCHITECTURE.md。
- 常數放 `src/config.inc`，用 `BOARD_COLS`、`WALL_COLS`、`CELL_COUNT`、`WALL_COUNT` 等名稱而不是數字。格號列寬 9、錨點列寬 8，容易混。
- 只有 `game.inc` 修改 `gameData`。Rules 試放牆在局部副本上做；Renderer 只讀。
- 玩家數不寫死：迴圈跑到 `GameState.playerCount`，陣列開 `MAX_PLAYERS`，終點用 `IsGoalCell`，找棋子用 `GetPlayerAt`。
- 動作一律轉成 `GameAction` 交給 `ApplyAction`；動作來源（鍵盤、網路）都接在 `GetNextAction`。連線版是 lockstep：只傳動作，收到的動作同樣過 `ApplyAction`，被拒就當成不同步結束。
- 畫面一律先畫進 `buffer.inc` 的 back buffer（`PrintAt`、`PaintBlock`…），再呼叫 `PresentFrame` 一次送出；不要直接用 Irvine 的 `Gotoxy`、`WriteString`、`Clrscr`、`ReadString`，它們寫的東西會被下一次 `PresentFrame` 蓋掉。
- 查兩格之間有沒有牆統一用 `GetOpenNeighbor` / `IsWallBetween`。規則與 BFS 只看 `wallAt`，`wallOwner` 只用來配色。

## 程式慣例

- `PROC` + 具名參數 + `INVOKE`（stdcall），區域變數用 `LOCAL`。
- 回傳值放 EAX：`Is…/Has…` 回傳 1/0，`Validate…/Try…` 回傳 `RESULT_OK = 0` 或錯誤碼。
- EAX、ECX、EDX 可被破壞；用到 EBX、ESI、EDI 寫進 `USES`。
- `INVOKE` 傳 `ADDR 區域變數` 時 MASM 會用 `lea eax`，同一個 INVOKE 裡不要再傳 EAX。
- 範圍檢查用無號 `jae`（負數會變成很大的無號數）。讀 BYTE 用 `movzx`，`div` 前清 EDX。
- 程式碼註解一律用英文。每個程序上方用四行精簡標頭，不寫的演算法細節改成程序內的行內註解：

```asm
; ResetPlayers - put the active players on their start cells
; in:  pPlayers, playerCount
; out: none
; clobbers: eax, ecx, edx, flags
```

  `clobbers` 只列會被改掉、又沒有寫在 `USES` 裡的暫存器與旗標。
- `.asm` / `.inc` 用 UTF-8 無 BOM、CRLF（`.gitattributes` 設 `-text`，Git 不會自動轉換）。註解與字串都用英文（實際上全檔 ASCII）。

## 測試

- `src/config.inc` 設 `RUN_BOARD_TESTS EQU 1`，`main.exe` 啟動後會顯示 19 組 `[PASS]/[FAIL]`，按任意鍵後進主選單。
- 規則與介面驗收案例在 `docs/TESTING.md`，新增規則時順便補案例。實測結果寫在 PR 說明。
- Relay：`python -m unittest discover server`（Python 3.8+，只用標準函式庫）。

## Git

- 改動透過 PR 合併到 `main`。
- 開 PR 前（以及合併前 `main` 有更新時）先 rebase 到最新的 `main`，保持線性歷史、在自己的分支上解衝突：

  ```bash
  git fetch origin
  git rebase origin/main
  git push --force-with-lease   # 只對自己的分支
  ```
- 編譯產物（`.exe/.obj/.pdb/.lst`）與 PDF、影片等大檔不進 repo。
