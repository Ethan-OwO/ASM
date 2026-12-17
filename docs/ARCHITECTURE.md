# CROSSGRID 架構與規格

本機雙人與四人 Quoridor 類遊戲。Windows Console、32 位元 MASM + Irvine32。連線接口見第 7 節。

## 1. 遊戲規則

- 9 × 9 棋盤，左上 (0,0)，(row, col)。每回合**移動一次或放一道牆**。
- P1 紅方從 (0,4) 出發，目標 row 8 任一格。P2 藍方從 (8,4) 出發，目標 row 0 任一格。**P2 先手。**
- 四人局加入 P3 黃方 (4,0) 往右到 col 8、P4 紫方 (4,8) 往左到 col 0。順序為順時針 P2（下）→ P3（左）→ P1（上）→ P4（右）→ P2，由 `AdvanceTurn` 的 `nextSeat4P` 查表決定。
- 雙人每人 10 道牆，四人每人 5 道，水平與垂直共用庫存。牆長 2 格，放在格子之間的間隙，放下後不可移動。
- 移動後先判勝，再換手。勝利時不換手。

### 移動與跳躍

1. 往上下左右走一格：界內、沒牆、沒有對手。可以後退。
2. **直跳**：對手在相鄰格、兩人之間沒牆，且對手後方能通行，就跳到對手後方。
3. **側跳**：對手後方有牆、棋盤邊界或另一枚棋子時，才可從對手位置往與前進方向垂直的兩側走一格。分別檢查牆、邊界與佔位。
4. 不可隔牆跳；不可停在任何棋子上。
5. 多位對手（四人版）：對手後方還有棋子時視同被擋，不能一次跳兩人，改為側跳；側跳落點有棋子也不行。兩個方向的側跳可能落在同一斜角格，清單會去重。
6. 每個方向最多 2 個落點，`MAX_MOVES = 8`。雙人局實際最多 5 個。

### 放牆

依序檢查，任一失敗就拒絕，不扣牆、不換手：

| 檢查 | 拒絕條件 |
|---|---|
| 範圍、方向、庫存 | 錨點不在 0–7、方向非 H/V、剩餘牆數為 0 |
| 完全重疊 / 交叉 | 同錨點已有任何牆 |
| 部分重疊 | 水平：(r,c−1) 或 (r,c+1) 已有 H。垂直：(r−1,c) 或 (r+1,c) 已有 V |
| 路徑 | 在牆表**副本**上試放後，依序檢查本局每位玩家的目標邊。遇到第一位無路可走的玩家就拒絕 |

端點相接、L 型、T 型都合法。

## 2. 資料表示

- **格號** `cell = r × 9 + c`，0–80。無效值 `NO_CELL = FFFFFFFFh`。
- **錨點**：牆以 2 × 2 區塊左上格 (r,c) 表示，0 ≤ r,c ≤ 7，`anchor = r × 8 + c`，0–63。無效值 `NO_ANCHOR`。注意兩者列寬不同（9 與 8）。
- `H(r,c)` 擋 (r,c)↔(r+1,c) 與 (r,c+1)↔(r+1,c+1)。`V(r,c)` 擋 (r,c)↔(r,c+1) 與 (r+1,c)↔(r+1,c+1)。

```asm
GameState STRUCT                     ; 172 bytes
    players   PlayerState 4 DUP(<>)  ; cellId, remainingWalls（各 DWORD）。沒上場的位子 cellId = NO_CELL
    playerCount   DWORD ?            ; 2 或 4
    currentPlayer DWORD ?            ; 0 到 playerCount - 1
    winner        DWORD ?            ; NO_PLAYER 表示未分勝負
    wallAt    BYTE 64 DUP(?)         ; 0 空、1 水平、2 垂直。規則與 BFS 只讀這張
    wallOwner BYTE 64 DUP(?)         ; 玩家編號、FFh 空。只用於配色
GameState ENDS

GameAction STRUCT                    ; 一步動作，鍵盤和網路都轉成這個格式
    actKind  DWORD ?                 ; ACTION_MOVE / ACTION_WALL / ACTION_QUIT / ACTION_NEW_GAME / ACTION_EXIT_APP
    actCell  DWORD ?                 ; 移動目標
    actRow, actCol, actWall          ; 牆錨點與方向（各 DWORD）
GameAction ENDS

SelectionState STRUCT                ; 介面選取狀態（只在 Input / Renderer 使用，不進 GameState）
    selMode  DWORD ?                 ; SEL_MOVE / SEL_WALL
    selRow   DWORD ?                 ; 移動 0..8；放牆 0..7
    selCol   DWORD ?                 ; 移動 0..8；放牆 0..7
    selWall  DWORD ?                 ; WALL_HORIZONTAL / WALL_VERTICAL
SelectionState ENDS
```

座位固定，編號決定出生格與目標邊：

| 編號 | 出生 | 目標邊（`goalSideTable`） | 雙人 | 四人 |
|---|---|---|---|---|
| 0 P1 | (0,4) | 下（row 8） | ✓ | ✓ |
| 1 P2 | (8,4) | 上（row 0） | ✓ | ✓ |
| 2 P3 | (4,0) | 右（col 8） | | ✓ |
| 3 P4 | (4,8) | 左（col 0） | | ✓ |

牆：雙人每人 `WALLS_2P = 10`，四人每人 `WALLS_4P = 5`。換手 `currentPlayer = (currentPlayer + 1) mod playerCount`。

**唯一的查邊路徑**：`GetOpenNeighbor → IsWallBetween → GetWallAt`。移動、跳躍、BFS 都必須走這條，不可另寫擋牆公式。

| 相鄰方向 | 以哪格為基準 | 查哪兩個錨點 |
|---|---|---|
| 上下 | 較上格 (r,c) | (r,c)、(r,c−1) 是否為 H |
| 左右 | 較左格 (r,c) | (r,c)、(r−1,c) 是否為 V |

## 3. 模組與檔案

| 檔案 | 模組 | 責任 |
|---|---|---|
| `main.asm` | Main | 課程入口、`gameData`、依序 INCLUDE 所有模組 |
| `src/config.inc` | Config | 所有常數、結構、前向 PROTO |
| `src/core/board.inc` | Board | 座標換算、牆表讀寫、查邊、`IsOnEdge`、`IsGoalCell`。純查詢 |
| `src/core/player.inc` | Player | `ResetPlayers`、`GetPlayerAt`、`MovePlayer`、`SpendWall` |
| `src/rules/path.inc` | Pathfinding | `HasPathToGoal`（BFS） |
| `src/rules/rules.inc` | Rules | `BuildLegalMoves`、`ValidateMove`、`CheckWallGeometry`、`ValidateWall` |
| `src/game/game.inc` | GameManager | `InitializeGame`、`ApplyAction`（驗證 → 提交 → 判勝 / 換手）、`AdvanceTurn` |
| `src/ui/buffer.inc` | Console | 主控台設定、視窗範圍、靜態緩衝區、字串與矩形寫入、`PresentFrame` |
| `src/ui/input.inc` | Input | `ResetSelection`、`ReadKeyEvent`（不用 Irvine `ReadChar`：它每次輪詢都清空輸入緩衝，快速連按會掉鍵）、`ReadCommand`、`UpdateSelection`、`ReadLocalAction`（按鍵 → `GameAction`，`Esc` 觸發暫停） |
| `src/ui/render.inc` | Renderer | 版面、座標換算、畫棋盤 / 牆 / 棋子 / 側欄、`DrawMoveHints`、`DrawMoveCursor`、`DrawWallPreview`、`DrawSelection`、`DrawBoardSelection`、`DrawActionMessage`、`IsBoardVisible`、`RefreshLayout`、`PrepareTurn` |
| `src/ui/menu.inc` | Menu | `ShowMainMenu`、`ShowMatchMenu`（暫停與結算） |
| `src/app/match.inc` | Match | `RunMatch` 主迴圈（含新局、結束選單、傳遞動作錯誤碼）、`GetNextAction` 依來源分派 |
| `tests/path_tests.inc` | BFS 自測 | `TestPaths` 驗證四個目標邊與候選牆，先於 `board_tests.inc` 引入 |
| `tests/render_tests.inc` | 畫面自測 | `TestBuffer`、`TestRenderer` 只操作記憶體中的畫面，先於 `board_tests.inc` 引入 |
| `tests/board_tests.inc` | 自測入口 | `RUN_BOARD_TESTS EQU 1` 時，`RunBoardTests` 以 `ReportBoardTest` 統一輸出各組結果 |

相依方向（只能由上往下呼叫）：

```text
Main → Menu
     → Match → GameManager → Rules → Pathfinding → Board
             │             → Player
             ├→ Input → Menu / Renderer / Console
             └→ Menu → Renderer → Rules（唯讀） / Board（唯讀）
                       Renderer → Console
```

- 只有 **GameManager** 可以修改正式 `gameData`。
- Rules 只讀正式棋局，試放只寫局部副本。
- Pathfinding 忽略對手佔位（棋子會移動，牆不會）。終點一律用 `IsGoalCell(playerId, cell)` 判斷，不寫死列號。
- Input 只改介面選取狀態 `SelectionState`；Renderer 只讀（可呼叫 Rules 的唯讀查詢繪製提示與預覽）。

## 4. BFS 路徑搜尋（Phase 4A）

`HasPathToGoal(pWalls:PTR BYTE, startCell:DWORD, playerId:DWORD)` 只讀呼叫端提供的 `WALL_COUNT` 個方向位元組，可傳入正式 `wallAt` 或候選副本。`EAX = 1` 表示能走到該玩家的目標邊，`EAX = 0` 表示無路、空指標、格號或玩家代號越界。呼叫端負責提供有效且足夠長的牆表。

`ValidateWall` 在局部副本試放後，從玩家 0 依序檢查至 `GameState.playerCount - 1`。任一人無路就立即回傳 `ERR_WALL_BLOCKS_PATH`，全員可達才回傳 `RESULT_OK`。雙人與四人局共用此流程。搜尋不讀 `gameData`、`wallOwner` 或棋子佔位，不使用跳躍規則，也不扣牆或換手。

```mermaid
flowchart TD
    A["檢查牆表、玩家與起點"] --> B{"輸入有效？"}
    B -->|否| N["回傳 0"]
    B -->|是| C["清空 visited，標記起點並入列，head = 0，tail = 1"]
    C --> D{"head < tail？"}
    D -->|否| N
    D -->|是| E["取出 cellQueue 的隊首，head 加一"]
    E --> F{"IsGoalCell 成立？"}
    F -->|是| Y["回傳 1"]
    F -->|否| G["從上方開始"]
    G --> H["GetOpenNeighbor 查本方向"]
    H --> I{"格號有效且未拜訪？"}
    I -->|否| J{"還有其他方向？"}
    I -->|是| K{"tail 小於容量？"}
    K -->|否| N
    K -->|是| L["標記、寫入隊尾、tail 加一"]
    L --> J
    J -->|是，切換方向| H
    J -->|否| D
```

- 出列時使用 `IsGoalCell`。起點已在目標邊時，第一次出列就成功。P1、P2 分別以 row 8、row 0 為目標，P3、P4 分別以 col 8、col 0 為目標。目標邊上的任一格都算成功。
- `GetOpenNeighbor` 經由 `IndexToCell`、`CellToIndex` 和 `IsWallBetween` 檢查四方向。以無號比較排除 `NO_CELL`，再以格號存取 `visited`。
- 只有 `[head, tail)` 中的項目待處理。每次呼叫重設兩個索引和整張 `visited`，不讀先前的佇列內容。**入列就標記**，即使多條路通往同一格，該格也只會入列一次。
- `0 ≤ head ≤ tail ≤ CELL_COUNT`。入列前檢查容量，當 `tail = 81` 時，最後寫入位置是 `cellQueue[80]`。每格最多入列一次，因此正常搜尋不會在佇列已滿時發現新格子。寫入前的容量檢查只防止越界，觸發時回傳 0，呼叫端會拒絕候選牆。

| 暫存器 | 用途 |
|---|---|
| EAX | 起點、鄰格查詢結果及最終布林值 |
| EBX | 當前方向，從 `DIR_UP` 走到 `DIR_COUNT - 1` |
| ESI | 目前出列的格號，四個方向都以此格為起點 |
| EDI | 先指向 `visited` 供 `rep stosb` 清零，之後固定指向 `cellQueue` |
| ECX | 清零的位元組數，或當下讀寫的佇列索引 |
| EDX | 呼叫子程序時可改寫，不保存跨呼叫資料 |

| 堆疊區域變數 | 型別 | 9 × 9 用量 |
|---|---|---:|
| `cellQueue` | `QUEUE_CAPACITY` 個 DWORD | 324 bytes |
| `visited` | `VISITED_COUNT` 個 BYTE | 81 bytes |
| `head`、`tail` | 兩個 DWORD | 8 bytes |
| 合計 | 兩個陣列的容量均由 `CELL_COUNT` 推導 | **413 bytes** |

資料合計 413 bytes，按 DWORD 對齊時預留 416 bytes。另有 `USES` 保存的 EBX、ESI、EDI 共 12 bytes，參數、返回位址、EBP 和內層呼叫另計。各玩家的搜尋依序執行，可重用同一段堆疊。`ValidateWall` 的候選牆表另外占 64 bytes，正式 `GameState` 的大小仍為 172 bytes。

每格只入列一次，每次出列最多檢查四個方向，時間為 **O(V + E)**，額外空間為 **O(V)**。V 是棋格數，E 是可通行的相鄰邊數。

## 4.1 Rules 介面

| 程序 | 參數 | 回傳 EAX |
|---|---|---|
| `BuildLegalMoves` | `pGame, playerId, pMoves`（`MAX_MOVES` 個 DWORD） | 落點數（不重複） |
| `ValidateMove` | `pGame, playerId, targetCell` | `RESULT_OK` / `ERR_BAD_PLAYER` / `ERR_ILLEGAL_MOVE` |
| `CheckWallGeometry` | `pWalls, gridRow, gridCol, wallKind` | `RESULT_OK` / `ERR_WALL_KIND` / `ERR_WALL_RANGE` / `ERR_WALL_OCCUPIED` / `ERR_WALL_OVERLAP` |
| `ValidateWall` | `pGame, playerId, gridRow, gridCol, wallKind` | 以上加 `ERR_NO_WALLS_LEFT` / `ERR_WALL_BLOCKS_PATH` |

錯誤碼定義在 `config.inc`。Rules 全部唯讀；提交（寫牆、扣牆、移動）由 GameManager 在驗證通過後做。玩家編號超出 `playerCount` 回傳 `ERR_BAD_PLAYER`。

## 4.2 GameManager 與主迴圈

| 程序 | 參數 | 回傳 EAX |
|---|---|---|
| `InitializeGame` | `pGame, playerCount` | `RESULT_OK` / `ERR_BAD_PLAYER_COUNT` |
| `ApplyAction` | `pGame, pAction` | `RESULT_OK` / Rules 錯誤碼 / `ERR_BAD_ACTION` / `ERR_GAME_OVER` |
| `AdvanceTurn` | `pGame` | 無 |
| `GetNextAction`、`ReadLocalAction` | `pGame, pAction, errCode`（被拒的動作與錯誤碼，或 `ACTION_NONE` 與 `RESULT_OK`） | 無，寫入 `pAction` |
| `ShowMatchMenu` | `pGame, pSel`（暫停保留選取，勝利傳 `NULL`） | `EAX = CMD_NEW_GAME / CMD_MAIN_MENU / CMD_QUIT`，暫停時另有 `CMD_CANCEL` |
| `DrawBoardSelection` | `pGame, pSel, errCode` | 無（組合畫面，由呼叫端提交） |
| `DrawActionMessage` | `errCode` | 無（在 footer 印出拒絕原因） |
| `RunMatch` | `mode` | `EAX = MODE_QUIT` 結束程式，或非零回主選單 |

`ShowMainMenu` 接受 `1`、`2`、`Q` 或 `Esc`，忽略未開放的 `3`。`RunMatch` 將 `MODE_LOCAL_2P`、`MODE_LOCAL_4P` 對應到 `PLAYERS_2P`、`PLAYERS_4P`。暫停和結算的 `N` 都沿用這次選擇，呼叫 `InitializeGame` 重設所有座位、庫存、兩張牆表、回合及勝者。`M` 返回主選單重選。

兩種模式都由 `GetNextAction` 呼叫 `ReadLocalAction`，每回合以當前棋子重設游標。`ApplyAction` 拒絕時保留原局並提示同一位玩家；`RunMatch` 把被拒的動作留在 `pAction` 傳回，若是放牆就直接回到放牆模式、停在同一個錨點與方向。成功或新局時 `pAction` 先設為 `ACTION_NONE`。成功後由 `AdvanceTurn` 換手，若移動抵達目標邊則保留當前玩家，以空的選取指標進入 `ShowMatchMenu`。勝後再送動作會得到 `ERR_GAME_OVER`。

### 本機畫面

- `DrawBoardRow` 的上、下邊為紅、藍，四人局才加上左黃、右紫。四角優先採用上、下邊色。
- `DrawPlayers` 和 `DrawStatus` 依 `playerCount` 繪製。側欄每人一行，方向取自 `goalSideTable`。`DrawWalls` 依 `wallOwner` 取色。側欄與結算共用 `DrawPlayerBanner`。
- 可走提示只在移動模式由 `DrawSelection` 畫出，放牆模式不顯示。
- 小版面以變色保留游標下的棋子或 `[]`。非法預覽以紅色標示，已放的牆優先顯示，左側與上方另標出錨點和方向。

## 4.3 主控台繪製

### 一次操作如何更新畫面

舊流程在 `FitsWindow` 和 `DrawBoard` 各查一次視窗。`Clrscr` 先清掉玩家看得到的畫面，接著逐列定位、改色、寫字。若主控台在這段期間更新，玩家會看到空白或只有部分棋盤。新流程把清除和繪製移到記憶體，最後才送出完整畫面。

```text
舊  ReadLocalAction → FitsWindow → DrawBoardSelection → DrawBoard → Clrscr
    → 標籤、棋格、牆、玩家、側欄逐項輸出 → DrawSelection 再輸出提示

新  ReadLocalAction → RefreshLayout → UpdateSelection → 有變化才組合畫面
    → DrawBoardSelection → DrawBoard（ClearBackBuffer、標籤、棋格、玩家、側欄）
    → DrawSelection → DrawWalls → DrawActionMessage → PresentFrame
    → WriteFrameBlock → WriteConsoleOutputA
```

- `RunMatch` 將上一次的錯誤碼交給輸入端。新回合、被拒的動作和恢復遊戲都先組好選取與訊息，固定牆最後蓋過衝突的預覽，只走訪一次牆表。選取改變或繼續遊戲時清除訊息。
- `PrepareTurn` 在新局或成功換手後建立一次合法落點清單，並將 `previewWall` 設為 `WALL_NONE`。同一回合的小版面直接在畫提示時標出選中格。放牆預覽只保存上一組列、欄、方向及驗證結果。換候選時重算，暫停、縮放或被拒後棋局未變就沿用。換局、換手必須經過 `PrepareTurn`，勝利畫面不讀取選取快取。
- `ApplyAction` 仍呼叫 `ValidateMove` 或 `ValidateWall` 獨立檢查，必要時重跑 BFS。繪圖只讀 `GameState`，所有畫面暫存都在棋局之外。
- 選單、暫停、勝利、錯誤及自測報告也用同一緩衝區。暫停和勝利先補上頁尾再呼叫 `PresentFrame`。自測先記錄各組名稱和結果，縮放時重新排版。等待提示與最後兩組結果共用第 5 行，按鍵由 `ReadKeyEvent` 讀取，避免在視窗底部換行捲動。

### 記憶體與 Win32 介面

`src/config.inc` 以棋盤原點、棋盤寬高、側欄間距與寬度、頁尾高度算出版面。完整版為 110 × 43（棋格 6 × 3），精簡版為 74 × 25（棋格 2 × 1）。兩者共用 `.data?` 的 `backBuffer`，列距固定為 110 格，沒有每幀配置或大型堆疊陣列。

```text
BUFFER_SIZE = BUFFER_WIDTH × BUFFER_HEIGHT = 4,730 格
位元組偏移 = (y × BUFFER_WIDTH + x) × SIZEOF CHAR_INFO
每格 4 bytes = ASCII 1 byte + 零 1 byte + 顏色屬性 WORD
總計 18,920 bytes，末格起點為 18,916
```

`BufferAddress` 用無號比較拒絕負座標及越界起點。`PrintAt` 到列尾即停止，回傳下一欄，讓玩家名、目標和庫存能接續排列。`PutNumberAt` 最多轉換 10 位無號十進位數。`PaintBlock` 先排除非正長寬，再以剩餘欄列裁切，避免座標與長度相加溢位。`ClearBackBuffer` 以 `rep stosd` 寫入空白字元和預設色，包含精簡版沒用到的區域。

課程 `Irvine32.inc` 引入的 `SmallWin.inc` 已提供控制代碼、座標、矩形、主控台資訊和游標 API。`buffer.inc` 僅在缺少宣告時補上 [CHAR_INFO](https://learn.microsoft.com/en-us/windows/console/char-info-str) 和 [WriteConsoleOutputA](https://learn.microsoft.com/en-us/windows/console/writeconsoleoutput)。字元聯集占 2 bytes，屬性值的位元 0–3 是前景、4–7 是背景。x86 stdcall 的 5 個參數共 20 bytes。

| 參數 | 傳遞方式與用途 |
|---|---|
| `hConsoleOutput` | `GetStdHandle(STD_OUTPUT_HANDLE)` 取得的控制代碼，啟動時保存 |
| `lpBuffer` | 傳入 `backBuffer` 第一格的位址 |
| `dwBufferSize` | `COORD` 傳值 (110,43)，即使輸出小版面也維持原列距 |
| `dwBufferCoord` | `COORD` 傳值 (0,0)，從來源左上角讀取 |
| `lpWriteRegion` | `SMALL_RECT` 傳址。以 `srWindow.Left/Top` 為原點，右、下界含端點，裁切至視窗。每次呼叫重建並核對 API 回填的實際矩形 |

### 視窗、輸入與失敗處理

- `InitializeRenderer` 保存輸入、輸出控制代碼。若能讀取原輸入模式，嘗試開啟 [ENABLE_WINDOW_INPUT](https://learn.microsoft.com/en-us/windows/console/setconsolemode)。只在成功讀到原生游標設定且原本可見時嘗試隱藏，遊戲游標照常繪製。所有正常退出路徑共用 `ShutdownRenderer`，只還原成功改動的設定。
- 收到尺寸事件或按鍵時以 `GetConsoleScreenBufferInfo` 取得實際可視範圍。若主控台沒有送尺寸事件，下一鍵仍會檢查。`RefreshLayout` 只在範圍改變或需重試時呼叫 `ChooseLayout`。視窗縮到不足 74 × 25 時只顯示提示，觸發縮小的第一鍵不生效。提示期間 `Esc` 回主選單，放大後由事件或下一鍵恢復。
- 若查詢、提交失敗或矩形在輸出時遭裁切，`frameValid` 為 0。下一次事件先重畫，避免看不到棋盤時提交動作。輸入讀取失敗則正常收尾。視窗與輸出 API 之間仍可能發生縮放，實際顯示時機由主控台決定。

### 成本比較

以下是雙人空盤開局，P2 游標上移一格的**呼叫數**。以組譯後的 x86 程式和模擬主控台統計，排除鍵盤輸入與一次性初始化。舊版計入直接呼叫的 Irvine32 程序及 Win32 API，沒有展開 Irvine32 內部的 API。這些數字不能推算 Windows 耗時、FPS 或改善百分比。

| 呼叫 | 原完整版 | 原精簡版 | 新版（兩者） |
|---|---:|---:|---:|
| `Clrscr` | 1 | 1 | 0 |
| `Gotoxy` | 347 | 184 | 0 |
| `GetTextColor`、`SetTextColor` | 180 | 179 | 0 |
| `WriteString`、`WriteDec`、`WriteChar` | 350 | 187 | 0 |
| `GetStdHandle`、`GetConsoleScreenBufferInfo` | 4 | 4 | 1 |
| `WriteConsoleOutputA` | 0 | 0 | 1 |
| 合計 | 882 | 555 | 2 |

穩定視窗中，無效按鍵或撞邊只查詢視窗，畫面輸出為 0 次。大於緩衝區的視窗在初次顯示、範圍改變或輸出重試時，先提交遊戲區，再重用空白緩衝區分塊清掉右側及下方外圍，避免偏移後露出舊內容。一般游標移動只提交遊戲區一次。

每幀仍會在記憶體重建棋盤。以 W、H 表示緩衝區寬高，清除與組合畫面需 O(W × H) 時間及 O(W × H) 靜態空間，候選牆的規則檢查另計。以固定記憶體換取較少的主控台呼叫，省去前一幀、副本比較與局部更新邏輯。

## 5. 操作（Phase 5–6）

| 模式 | 按鍵 |
|---|---|
| 移動 | WASD / 方向鍵選格、Enter 確認、F 進入放牆、Esc 暫停 |
| 放牆 | WASD / 方向鍵移動錨點、R 旋轉、Enter 確認、Esc 取消 |
| 暫停 / 結束 | N 新局、M 主選單、Q 離開（暫停時另支援 Esc 繼續） |

## 6. 開發階段

| 階段 | 內容 | 狀態 |
|---|---|---|
| 2 | 資料結構、棋盤查詢、靜態預覽、自測 | Windows 自測通過 |
| 3 | 移動、跳躍、換手、判勝 | Windows 自測通過 |
| 4A | BFS 與候選牆路徑檢查 | Windows 自測通過（B01–B16） |
| 4B | 放牆幾何與正式提交 | Windows 自測通過 |
| 5 | 鍵盤、預覽、提示與錯誤回饋 | Windows 已實玩移動、放牆、錯誤訊息；介面驗收表其餘項目待驗 |
| 6 | 選單、暫停、重開、結束畫面 | Windows 已實玩選單、暫停、離開；重開與結束畫面待驗 |
| 4P | 本機四人與模式切換 | Windows 自測通過、可開局；四人實玩待驗 |
| 畫面 | 記憶體組合與矩形提交 | 本次變更待 Windows 課程環境驗收 |

## 7. 連線版預留接口

**連線版**要補的：
- `ReadRemoteAction(pGame, pAction)`：從 socket 收一行文字轉成 `GameAction`，接在 `GetNextAction` 的 `SOURCE_REMOTE` 分支。
- `RunMatch` 依模式把對方座位設成 `SOURCE_REMOTE`；本機玩家的動作 `ApplyAction` 成功後送出（迴圈裡已標好位置）。
- `GameAction` 的欄位就是協定內容：移動送格號，放牆送錨點列、欄與方向。
