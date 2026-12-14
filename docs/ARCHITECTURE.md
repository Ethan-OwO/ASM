# CROSSGRID 架構與規格

本機雙人 Quoridor 類遊戲。Windows Console、32 位元 MASM + Irvine32。

## 1. 遊戲規則

- 9 × 9 棋盤，左上 (0,0)，(row, col)。每回合**移動一次或放一道牆**。
- P1 紅方從 (0,4) 出發，目標 row 8 任一格。P2 藍方從 (8,4) 出發，目標 row 0 任一格。**P2 先手。**
- 每人 10 道牆，水平與垂直共用庫存。牆長 2 格，放在格子之間的間隙，放下後不可移動。
- 移動後先判勝，再換手。勝利時不換手。

### 移動與跳躍

1. 往上下左右走一格：界內、沒牆、沒有對手。可以後退。
2. **直跳**：對手在相鄰格、兩人之間沒牆，且對手後方能通行，就跳到對手後方。
3. **側跳**：只有當對手後方是牆或棋盤邊界時，才可從對手位置往與前進方向垂直的兩側走一格（各自檢查牆與邊界）。其他情況不能斜走。
4. 不可隔牆跳；不可停在對手格上。合法落點最多 5 個（`MAX_MOVES`）。

### 放牆

依序檢查，任一失敗就拒絕，不扣牆、不換手：

| 檢查 | 拒絕條件 |
|---|---|
| 範圍、方向、庫存 | 錨點不在 0–7、方向非 H/V、剩餘牆數為 0 |
| 完全重疊 / 交叉 | 同錨點已有任何牆 |
| 部分重疊 | 水平：(r,c−1) 或 (r,c+1) 已有 H。垂直：(r−1,c) 或 (r+1,c) 已有 V |
| 路徑 | 在牆表**副本**上試放後，P1、P2 各跑一次 BFS，任一方到不了目標列就拒絕 |

端點相接、L 型、T 型都合法。

## 2. 資料表示

- **格號** `cell = r × 9 + c`，0–80。無效值 `NO_CELL = FFFFFFFFh`。
- **錨點**：牆以 2 × 2 區塊左上格 (r,c) 表示，0 ≤ r,c ≤ 7，`anchor = r × 8 + c`，0–63。無效值 `NO_ANCHOR`。注意兩者列寬不同（9 與 8）。
- `H(r,c)` 擋 (r,c)↔(r+1,c) 與 (r,c+1)↔(r+1,c+1)。`V(r,c)` 擋 (r,c)↔(r,c+1) 與 (r+1,c)↔(r+1,c+1)。

```asm
GameState STRUCT                     ; 148 bytes
    players   PlayerState 2 DUP(<>)  ; cellId, remainingWalls（各 DWORD）
    currentPlayer DWORD ?
    wallAt    BYTE 64 DUP(?)         ; 0 空、1 水平、2 垂直。規則與 BFS 只讀這張
    wallOwner BYTE 64 DUP(?)         ; 0 P1、1 P2、FFh 空。只用於配色
GameState ENDS
```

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
| `src/core/board.inc` | Board | 座標換算、牆表讀寫、查邊、`IsGoalCell`。純查詢 |
| `src/core/player.inc` | Player | 玩家位置、庫存（`ResetPlayers`，後續 `MovePlayer`、`SpendWall`） |
| `src/rules/path.inc` | Pathfinding | `HasPathToGoal`（BFS） |
| `src/rules/rules.inc` | Rules | `BuildLegalMoves`、`ValidateMove`、`CheckWallGeometry`、`ValidateWall` |
| `src/game/game.inc` | GameManager | 初始化、提交動作、換手、判勝、重開 |
| `src/ui/input.inc` | Input | 按鍵 → 命令、游標 |
| `src/ui/render.inc` | Renderer | 版面、座標換算、畫棋盤 / 牆 / 棋子 / 側欄 |
| `tests/board_tests.inc` | 自測 | `RUN_BOARD_TESTS EQU 1` 時編進 `main.exe` |

相依方向（只能由上往下呼叫）：

```text
Main → GameManager → Rules → Pathfinding → Board
                   → Player
Main → Input / Renderer → Board（唯讀）
```

- 只有 **GameManager** 可以修改正式 `gameData`。
- Rules 只讀正式棋局，試放只寫局部副本。
- Pathfinding 忽略對手佔位（棋子會移動，牆不會）。
- Input 只改介面狀態；Renderer 只讀。

## 4. BFS（`HasPathToGoal`）

1. 清空 `visited[81]`，`head = tail = 0`。
2. 起點標記後入列。
3. `head < tail` 時取出；`IsGoalCell` 成立就回傳 1。
4. 四方向呼叫 `GetOpenNeighbor`，跳過 `NO_CELL` 與已拜訪；**入列時就標記**，所以每格最多入列一次，`queue[81]` 夠用。
5. 佇列用完回傳 0。

時間 O(V + E)，空間 O(V)。放牆驗證時兩位玩家各跑一次，共用同一份副本。

介面固定：`HasPathToGoal(pWalls:PTR BYTE, startCell, playerId)`，EAX = 1/0，不寫牆表。

## 4.1 Rules 介面

| 程序 | 參數 | 回傳 EAX |
|---|---|---|
| `BuildLegalMoves` | `pGame, playerId, pMoves`（`MAX_MOVES` 個 DWORD） | 落點數 |
| `ValidateMove` | `pGame, playerId, targetCell` | `RESULT_OK` / `ERR_BAD_PLAYER` / `ERR_ILLEGAL_MOVE` |
| `CheckWallGeometry` | `pWalls, gridRow, gridCol, wallKind` | `RESULT_OK` / `ERR_WALL_KIND` / `ERR_WALL_RANGE` / `ERR_WALL_OCCUPIED` / `ERR_WALL_OVERLAP` |
| `ValidateWall` | `pGame, playerId, gridRow, gridCol, wallKind` | 以上加 `ERR_NO_WALLS_LEFT` / `ERR_WALL_BLOCKS_PATH` |

錯誤碼定義在 `config.inc`。Rules 全部唯讀；提交（寫牆、扣牆、移動）由 GameManager 在驗證通過後做。

## 5. 操作（Phase 5）

| 模式 | 按鍵 |
|---|---|
| 移動 | WASD 選格、Enter 確認、F 進入放牆、Esc 暫停 |
| 放牆 | WASD 移動錨點、R 旋轉、Enter 確認、Esc 取消 |
| 暫停 / 結束 | N 新局、M 主選單、Q 離開 |

## 6. 開發階段

| 階段 | 內容 | 狀態 |
|---|---|---|
| 2 | 資料結構、棋盤查詢、靜態預覽、自測 | 已寫，未在 Windows 驗證 |
| 3 | 移動、跳躍、換手、判勝 | Rules 已寫，未在 Windows 驗證；換手、判勝未開始 |
| 4 | 放牆幾何、BFS、提交 | 幾何已寫，未在 Windows 驗證；BFS 為暫代（永遠回傳 1）；提交未開始 |
| 5 | 鍵盤、預覽、局部重畫 | 未開始 |
| 6 | 選單、暫停、重開、結束畫面 | 未開始 |
