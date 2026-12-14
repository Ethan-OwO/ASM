# CROSSGRID｜雙人策略迷宮

**Phase 1 規格已確認，Phase 2 已同步。** 目前程式建立棋局、顯示靜態棋盤、執行選用的六組自測後結束。移動、跳躍、換手、判勝、放牆驗證、BFS 和鍵盤操作依階段實作。第 9 節列出實際相依關係，[TESTING.md](TESTING.md) 區分模擬執行與 Windows 實機驗收。

## 1. 對局規格

本機雙人輪流行動，每回合選擇移動一次或放一道牆。**藍方 P2 先手，先抵達對面整排任一棋格者獲勝。** 兩人各有 10 道牆，水平及垂直共用個人庫存。棋子站在格內，牆只佔用間隙。範圍限基本玩法，不加入 AI、計時或特殊技能。

| 玩家 | 內部代號 | 起點 (row, col) | 起始格號 | 勝利條件 | 目標格號 |
|---|---:|---|---:|---|---|
| P1 紅方 | 0 | (0, 4) | 4 | 抵達 row = 8 的任一格 | 72–80 |
| P2 藍方 | 1 | (8, 4) | 76 | 抵達 row = 0 的任一格 | 0–8 |

左上角為 (0, 0)，列向下增加，欄向右增加，兩軸皆為 0–8。兩個起點都在中央欄。空盤忽略對手時，各走 8 條邊即可到達目標列。`FIRST_PLAYER` 可改先手，玩家代號、顏色與目標保持固定。

跳躍與終點條件依本文件規格及第 10 節的獨立案例驗收。

## 2. 棋盤預覽與 Console 配置

### 2.1 初始棋局

小視窗預覽如下。為了讓純文字能看見棋格，以下用 `[]` 表示有底色的兩個空白字元。測試行是預期輸出，尚待 Windows 實機核對。`NOT ACTIVE` 提醒使用者目前只有按鍵圖例。

```text
 CROSSGRID                                PHASE 2   /   LOCAL 2P PREVIEW

    0   1   2   3   4   5   6   7   8
 0  []  []  []  []  P1  []  []  []  []    TURN   >  P2  BLUE
      .   .   .   .   .   .   .   .
 1  []  []  []  []  []  []  []  []  []
      .   .   .   .   .   .   .   .       P1   RED    /  GOAL ROW 8
 2  []  []  []  []  []  []  []  []  []         Walls  10
      .   .   .   .   .   .   .   .
 3  []  []  []  []  []  []  []  []  []    P2   BLUE   /  GOAL ROW 0
      .   .   .   .   .   .   .   .            Walls  10
 4  []  []  []  []  []  []  []  []  []
      .   .   .   .   .   .   .   .       .    Anchor    == ||  Fixed
 5  []  []  []  []  []  []  []  []  []    [ ]  Move      --  Valid wall
      .   .   .   .   .   .   .   .       !!   Invalid wall preview
 6  []  []  []  []  []  []  []  []  []
      .   .   .   .   .   .   .   .       CONTROLS   /   NOT ACTIVE
 7  []  []  []  []  []  []  []  []  []    WASD  Select    Enter  Confirm
      .   .   .   .   .   .   .   .       F     Wall      R      Rotate
 8  []  []  []  []  P2  []  []  []  []    Esc   Cancel / Pause

  [PASS] Reset  [PASS] Cells  [PASS] Edges
  [PASS] Goal rows  [PASS] Wall spans  [PASS] Owners
```

| 元素 | 顯示方式及實作階段 |
|---|---|
| 棋格與玩家 | Phase 2 上排深紅、下排深藍、中間灰底、黑色間隙。P1、P2 使用各自底色及白色代號。兩端整排底色固定，側欄另列各方目標 |
| 空錨點與正式牆 | Phase 2 用低亮度的 `.` 標示交點。水平牆為連續的 `=`，垂直牆為連續的 `\|`。`DrawWalls` 讀 `wallOwner`，P1 亮紅、P2 亮藍。新局無牆 |
| 合法移動 | Phase 2 只顯示圖例。後續由 Rules 提供候選，主配置用綠色外框，精簡配置以綠色 `[]` 表示。游標需另有選取符號 |
| 候選牆 | 後續合法用綠色虛線，非法用紅色 `!`。即使與紅方正式牆同色，也能從符號區分。側欄列出方向、錨點及失敗原因 |
| 避免閃爍 | Phase 2 進入預覽只清屏一次，未設重繪迴圈。後續僅重繪受影響的格、牆、交點及側欄，移開預覽時從正式資料還原 |

### 2.2 字元比例和座標換算

`ChooseLayout` 透過課程 `SmallWin.inc` 的 `GetConsoleScreenBufferInfo` 讀取可見矩形 `srWindow`。寬度為 `Right − Left + 1`，高度為 `Bottom − Top + 1`。依序檢查主配置、精簡配置，兩者都放不下或無法查詢時改印提示，跳過定位繪圖。預設 9 × 9 的需求包含標題、側欄及測試行。

| 項目 | 主配置 | 小視窗相容配置 |
|---|---:|---:|
| 最小可見視窗 | 110 欄 × 43 行 | 74 欄 × 25 行，適用 80 × 25 |
| 棋格寬、高 | `TILE_W = 6`、`TILE_H = 3` | `SMALL_TILE_W = 2`、`SMALL_TILE_H = 1` |
| 間隙寬、高 | `GAP_W = 2`、`GAP_H = 1` | 2、1 |
| 格距 dx、dy | 8、4 | 4、2 |
| 棋盤寬、高 | 70、35 | 34、17 |
| 原點、右下格左上角 | (4, 3)、(68, 35) | (4, 3)、(36, 19) |
| 側欄 x、測試區 y | 78、39 | 42、21 |

主配置水平和垂直的格與間隙比例都是 3 比 1。當等寬字元高度約是寬度兩倍，棋盤視覺接近正方形。精簡配置縮小棋格，保留容納牆的空隙。版面由 `config.inc` 的尺寸推導，`render.inc` 僅保存選定的 `tileWidth`、`tileHeight`、`panelX`、`footerY` 四個 DWORD。

- `dx = tileWidth + GAP_W`，`dy = tileHeight + GAP_H`。棋盤寬為 `BOARD_COLS × dx − GAP_W`，高為 `BOARD_ROWS × dy − GAP_H`。
- `GridToScreen(r,c)` 接受界內格子，回傳 `EAX = ORIGIN_X + c × dx`、`EDX = ORIGIN_Y + r × dy`。僅 `PositionAt` 將其縮成 `Gotoxy` 的 DL、DH。
- 錨點從 `(x + tileWidth, y + tileHeight)` 起算。水平牆從 `(x, y + tileHeight)` 起畫，寬 `2 × tileWidth + GAP_W`、高 `GAP_H`。垂直牆從 `(x + tileWidth, y)` 起畫，寬 `GAP_W`、高 `2 × tileHeight + GAP_H`。主配置分別為 14 × 1 和 2 × 7 字元。

```text
   H fixed       V fixed       H valid       V invalid
   []  []        []||[]        []  []        []!![]
   ======          ||          --++--          !!
   []  []        []||[]        []  []        []!![]
```

### 2.3 後續互動規格

| 畫面 | 按鍵 | 行為 |
|---|---|---|
| 主選單與說明 | 1、2、Q，說明頁按 Esc | 開始雙人遊戲、查看規則、退出，或回選單 |
| 移動模式 | WASD、Enter、F、Esc | 選擇落點、確認移動、進入放牆模式、暫停 |
| 放牆模式 | WASD | 在 8 × 8 錨點間移動預覽。界外方向停在原位，不跨列 |
| 放牆模式 | R | 在同一錨點切換水平與垂直，立即重算預覽 |
| 放牆模式 | Enter | 重新驗證當下候選牆，成功才提交。失敗保留預覽、方向、庫存及行動權 |
| 放牆模式 | Esc | 取消候選牆，回到移動模式，游標回到行動者的棋格 |
| 暫停或結束 | N、M | 重開新局、回主選單。暫停中 Esc 繼續，結束畫面 Q 可離開 |

按 F 時預設水平。以目前選格為起點，把超出錨點範圍的列、欄各自縮到最後一個合法索引。例如選格 (8, 8) 進入放牆模式時，預覽從 (7, 7) 開始。R 只能旋轉候選牆，已提交的牆直到本局結束都保持固定。

## 3. 技術架構與流程

### 3.1 課程建置與檔案結構

目標為 Windows Console、MASM x86 32 位元及 Irvine32。沿用 [make.bat](make.bat)，由 `ML /c /coff /Zi main.asm` 組譯唯一來源，再由 LINK 以 `/entry:start`、`/subsystem:console` 連結 `main.obj`、`Kernel32.lib`、`irvine32.lib`、`user32.lib`，輸出 `main.exe`。批次檔不變，無須 Visual Studio 專案或額外函式庫。

[main.asm](main.asm) 必須保留 `INCLUDE Irvine32.inc`、`main EQU start@0`、`.data`、`.code`、`main PROC`、`exit`、`main ENDP` 與 `END main`。專案內各檔由主檔用 `INCLUDE` 引入一次，避免模組相互引入。階段測試由 `RUN_BOARD_TESTS` 控制。

```text
ASM/
├── main.asm               Main：課程入口、正式棋局 gameData、依序 INCLUDE 各模組
├── make.bat               課程原版建置批次檔（不修改，須在根目錄執行）
├── src/
│   ├── config.inc         Config：尺寸、牆數、方向、起點、結構、顏色、前向宣告
│   ├── core/
│   │   ├── board.inc      Board：格號／錨點換算、牆表、查邊、單步通路、目標列
│   │   └── player.inc     Player：玩家位置與庫存（後續加 MovePlayer、SpendWall）
│   ├── rules/
│   │   ├── path.inc       Pathfinding：BFS（Phase 4，目前為空）
│   │   └── rules.inc      Rules：移動、跳躍、放牆驗證（Phase 3–4，目前為空）
│   ├── game/
│   │   └── game.inc       GameManager：初始化，後續負責提交、換手、判勝、重開
│   └── ui/
│       ├── input.inc      Input：按鍵轉命令、游標（Phase 5，目前為空）
│       └── render.inc     Renderer：版面選擇、座標換算、棋盤／牆／棋子／側欄
├── tests/
│   └── board_tests.inc    階段自測，RUN_BOARD_TESTS 開啟時編進 main.exe
└── docs/
    ├── ARCHITECTURE.md    本文件：規格與架構
    └── TESTING.md         Windows 實機驗收步驟與結果
```

| 檔案 | 邏輯模組 | 責任及進度 |
|---|---|---|
| [main.asm](../main.asm) | Main | 入口與正式棋局實例。依序初始化、繪製、選用測試、離開。互動迴圈待後續階段 |
| [src/config.inc](../src/config.inc) | Config | 棋盤與錨點尺寸、牆數、方向、起點、目標列、結構、前向宣告及介面常數 |
| [src/core/board.inc](../src/core/board.inc) | Board | 棋格、牆表與相鄰查詢，全部是純查詢或只寫指定牆表 |
| [src/core/player.inc](../src/core/player.inc) | Player | 玩家位置及剩餘牆數 |
| [src/rules/path.inc](../src/rules/path.inc) | Pathfinding | Phase 4 實作 BFS，僅依賴棋盤的純查詢 |
| [src/rules/rules.inc](../src/rules/rules.inc) | Rules | Phase 3 起加入移動與跳躍驗證，Phase 4 加入放牆檢查 |
| [src/game/game.inc](../src/game/game.inc) | GameManager | 初始化已存在。後續負責驗證後提交、換手、判勝及重新開始 |
| [src/ui/input.inc](../src/ui/input.inc) | Input | Phase 5 加入鍵盤、游標與模式切換 |
| [src/ui/render.inc](../src/ui/render.inc) | Renderer | 已有靜態預覽。後續加入局部重畫、預覽與提示 |
| [tests/board_tests.inc](../tests/board_tests.inc) | 階段測試 | 使用局部測試棋局，不能改動正式 `gameData` |
| `docs/ARCHITECTURE.md`、[docs/TESTING.md](TESTING.md) | 設計與驗證紀錄 | 本文件定義規格。測試文件記錄 Windows 實機結果 |

**INCLUDE 規則**：只有 `main.asm` 可以 INCLUDE，模組之間不互相 INCLUDE。順序依相依關係排列：Board、Player → Pathfinding → Rules → GameManager → Input、Renderer → tests。路徑寫成 `INCLUDE src\core\board.inc`，以 `make.bat` 所在的根目錄為基準，所以 `make.bat` 不必修改。新增功能時，把程序放進對應模組的檔案，不要另開平行的檔案；確實需要新檔時，同時更新本節與 `main.asm`。

### 3.2 模組相依圖

下圖包含後續模組。Phase 2 實際呼叫見第 9 節。箭頭由呼叫端指向被使用的模組。Config 提供共用常數與型別，圖中只畫一條代表線。

```mermaid
flowchart TD
    Main["Main"] --> GM["GameManager"]
    Main --> Input["Input"]
    Main --> Render["Renderer"]
    GM --> Rules["Rules"]
    GM --> Player["Player"]
    GM --> Board["Board"]
    Rules --> Path["Pathfinding"]
    Rules --> Board
    Path --> Board
    Input --> Board
    Render --> Board
    Input --> IO["Irvine32"]
    Render --> IO
    Main --> OS["Kernel32"]
    Render --> OS
    Main -.-> Config["Config · 共用常數與型別"]
```

- Main 只控制整體流程。GameManager 是唯一能要求 Board 或 Player 修改正式棋局的模組。
- Input 將 `ReadChar` 取得的字元轉成命令，只能改變介面選取狀態。Renderer 僅讀取棋局和提示，透過 Irvine32 的 `Gotoxy`、`SetTextColor`、`WriteChar`、`WriteString` 等程序輸出。
- Rules 不讀畫面顏色、螢幕位置或鍵盤。它只對候選副本寫入。Pathfinding 不依賴玩家輸入、繪圖或移動提示。Board 不反向呼叫 Rules 或 BFS。
- 以此邊界保留擴充空間。將來更換輸入來源或改用圖形介面時，仍可共用棋盤查詢與動作驗證。目前不加入 AI、計時、音效、悔棋或紀錄系統。

### 3.3 後續完整遊戲流程圖

```mermaid
flowchart TD
    Start([啟動]) --> Menu["主選單"]
    Menu -->|2| Help["規則說明"]
    Help -->|Esc| Menu
    Menu -->|1| Init["初始化兩人、牆表與介面"]
    Init --> Move["移動模式 · 顯示合法落點"]
    Move -->|WASD| Move
    Move -->|F| Wall["放牆模式 · 驗證副本並更新預覽"]
    Wall -->|WASD 或 R| Wall
    Wall -->|Esc| Move
    Move -->|Enter| CheckMove{"落點合法嗎？"}
    CheckMove -->|否| Move
    CheckMove -->|是| ApplyMove["更新行動者的位置"]
    ApplyMove --> Win{"HasWon · 已抵達目標列嗎？"}
    Wall -->|Enter| CheckWall{"重新驗證幾何、庫存及雙方路徑"}
    CheckWall -->|否 · 顯示原因| Wall
    CheckWall -->|是| ApplyWall["寫入方向與所有權，扣除一道牆"]
    ApplyWall --> Next["換手並重設游標"]
    Win -->|否| Next
    Next --> Move
    Win -->|是| Over["顯示勝方與最後棋局"]
    Move -->|Esc| Pause["暫停"]
    Pause -->|Esc| Move
    Pause -->|N| Init
    Pause -->|M| Menu
    Over -->|N| Init
    Over -->|M| Menu
    Menu -->|Q| Quit([離開])
    Over -->|Q| Quit
```

每個確認指令最多提交一個動作。游標移動、預覽、旋轉、取消、暫停與驗證失敗都不消耗回合。正式移動後**先判勝、再決定是否換手**。勝利時保留 `currentPlayer`，結束畫面不接受移動或放牆。重開必須重新初始化棋局與提示。

## 4. 常數、索引與記憶體配置

### 4.1 編譯期常數

以下摘自 [src/config.inc](../src/config.inc)。兩軸都由 `BOARD_SIZE` 推導，初始牆數和先手可獨立設定。`EQU` 不占執行期陣列空間。

```asm
BOARD_SIZE          EQU 9
BOARD_ROWS          EQU BOARD_SIZE
BOARD_COLS          EQU BOARD_SIZE
CELL_COUNT          EQU BOARD_ROWS * BOARD_COLS
WALL_ROWS           EQU BOARD_ROWS - 1
WALL_COLS           EQU BOARD_COLS - 1
WALL_COUNT          EQU WALL_ROWS * WALL_COLS
QUEUE_CAPACITY      EQU CELL_COUNT
VISITED_COUNT       EQU CELL_COUNT
MAX_PLAYERS         EQU 2
PLAYER_ONE          EQU 0
PLAYER_TWO          EQU 1
FIRST_PLAYER        EQU PLAYER_TWO
INITIAL_WALL_COUNT  EQU 10
RUN_BOARD_TESTS     EQU 1
CENTER_COL          EQU BOARD_COLS / 2
P1_START_ROW        EQU 0
P2_START_ROW        EQU BOARD_ROWS - 1
P1_START_COL        EQU CENTER_COL
P2_START_COL        EQU CENTER_COL
P1_START_CELL       EQU P1_START_ROW * BOARD_COLS + P1_START_COL
P2_START_CELL       EQU P2_START_ROW * BOARD_COLS + P2_START_COL
P1_GOAL_ROW         EQU P2_START_ROW
P2_GOAL_ROW         EQU P1_START_ROW
NO_CELL             EQU 0FFFFFFFFh
NO_ANCHOR           EQU 0FFFFFFFFh
OWNER_NONE          EQU 0FFh
WALL_NONE           EQU 0
WALL_HORIZONTAL     EQU 1
WALL_VERTICAL       EQU 2
```

- 組譯時檢查邊長為至少 3 的奇數、庫存非負、先手為兩個有效玩家之一。調整後應重新驗證版面。
- `WALL_COUNT` 是錨點容量。正式對局應滿足「非空錨點數 + 雙方剩餘牆數 = `MAX_PLAYERS × INITIAL_WALL_COUNT`」，目前合計 20。
- `wallAt` 僅可記錄空、水平、垂直。`wallOwner` 記錄放置者 0 或 1，空值為 `OWNER_NONE = FFh`。查邊、碰撞、移動及 BFS 不接受所有權表作為判斷依據。

### 4.2 棋格與牆的兩種索引

| 資料 | 有效座標 | 線性編號 | 例子 |
|---|---|---|---|
| 棋格 | `0 ≤ r < BOARD_ROWS` 且 `0 ≤ c < BOARD_COLS` | `r × BOARD_COLS + c`，0–80 | (0, 0) → 0，(4, 4) → 40，(8, 8) → 80 |
| 牆中心錨點 | `0 ≤ r < WALL_ROWS` 且 `0 ≤ c < WALL_COLS` | `r × WALL_COLS + c`，0–63 | (0, 0) → 0，(4, 4) → 36，(7, 7) → 63 |

`IndexToCell` 先確認格號小於 `CELL_COUNT`，再以 `BOARD_COLS` 做無號除法，商為 row、餘數為 col。錯誤時不改動輸出位置。計算相鄰格先改座標並查邊界，避免把 (0, 8) 與 (1, 0) 誤判為相鄰。

`CellToIndex` 與 `AnchorToIndex` 超界時分別回傳 `NO_CELL`、`NO_ANCHOR`。0 是有效編號。**候選錨點**超界必須拒絕。查詢共用邊時，`GetWallAt` 可將超界的**鄰近錨點**視為空，兩種情況都不可存取界外記憶體。

### 4.3 正式棋局

以下偏移依型別配置列出，並已核對相容組譯器的列表檔。每名玩家用兩個 DWORD 保存 `cellId` 和 `remainingWalls`。只保存一份棋子位置，座標按需從格號還原。目標列由 Config 決定。

| 十進位偏移 | 欄位 | 型別及初值 | bytes |
|---|---|---|---:|
| 0–3 | `players[0].cellId` | DWORD，4 | 4 |
| 4–7 | `players[0].remainingWalls` | DWORD，10 | 4 |
| 8–11 | `players[1].cellId` | DWORD，76 | 4 |
| 12–15 | `players[1].remainingWalls` | DWORD，10 | 4 |
| 16–19 | `currentPlayer` | DWORD，`FIRST_PLAYER = PLAYER_TWO` | 4 |
| 20–83 | `wallAt` | BYTE × `WALL_COUNT`，全部為 `WALL_NONE` | 64 |
| 84–147 | `wallOwner` | BYTE × `WALL_COUNT`，全部為 `OWNER_NONE` | 64 |
| 合計 | `GameState` | `MAX_PLAYERS × SIZEOF PlayerState + SIZEOF DWORD + 2 × WALL_COUNT` | **148** |

### 4.4 後續介面、候選牆與 BFS 工作區

Phase 2 只宣告搜尋容量。下列是後續工作區預算，尚未配置。

| 使用者 | 欄位 | 估計大小 |
|---|---|---:|
| `UiState` | `screen`、`mode`、`cursorRow`、`cursorCol`、`wallDirection`、`messageCode` 各一個 DWORD | 24 bytes |
| `TurnHints` | `moveCount`、`targets[MAX_MOVES]`、`wallResult`，共 7 個 DWORD | 28 bytes |
| `ValidateWall` | `trialWalls[WALL_COUNT]`，每格一個 BYTE | 64 bytes |
| `HasPathToGoal` | `queue[QUEUE_CAPACITY]`，81 個 DWORD 格號 | 324 bytes |
| `HasPathToGoal` | `visited[VISITED_COUNT]`，81 個 BYTE | 81 bytes |
| `HasPathToGoal` | `head`、`tail` 各一個 DWORD | 8 bytes |

正式棋局及兩個介面結構合計預估 **200 bytes**（不含 Renderer 版面欄位）。單次 BFS 原始資料為 324 + 81 + 8 = **413 bytes**，按 DWORD 邊界預留約 **416 bytes**。兩位玩家依序搜尋，共用同一份候選牆表，主要工作資料峰值約 **480 bytes**。這些數字不含其他區域變數、參數、返回位址、暫存器、字串或函式庫。實作時以 `SIZEOF`、型別與欄位存取，組譯後再核對實際偏移。

## 5. 牆與通路的唯一判準

### 5.1 棋盤圖與兩種牆

棋盤是無向圖。每個棋格是一個 Vertex，正交相鄰且未被牆擋住的兩格共享一條 Edge。空棋盤有 `BOARD_ROWS × (BOARD_COLS − 1) + (BOARD_ROWS − 1) × BOARD_COLS = 144` 條無向邊。每道合法牆使其中兩條邊消失，兩個方向都不能通過。

以 2 × 2 區塊左上格 (r, c) 標示中央錨點。下文以 `H(r,c)` 表示水平牆，`V(r,c)` 表示垂直牆。兩者都放在間隙，沒有任何格子因此失去站立資格。

```text
     H(r,c)            V(r,c)
    A       B         A   #   B
   ===========            #
    C       D         C   #   D

 A = (r, c)          B = (r, c+1)
 C = (r+1, c)        D = (r+1, c+1)
```

| 方向 | 擋住的兩條無向邊 | 空盤只放這道牆時仍開放的邊 |
|---|---|---|
| 水平 `WALL_HORIZONTAL` | A ↔ C、B ↔ D，阻擋上下移動 | A ↔ B、C ↔ D |
| 垂直 `WALL_VERTICAL` | A ↔ B、C ↔ D，阻擋左右移動 | A ↔ C、B ↔ D |

### 5.2 共用 IsWallBetween

`GetOpenNeighbor(pWalls, fromCell, direction)` 先確認方向、棋格和邊界，取得正交相鄰的候選格，再呼叫 `IsWallBetween(pWalls, fromCell, toCell)`。無法通行時回傳 `NO_CELL`。`IsWallBetween` 只回答有無牆，不能單憑它回傳 0 推斷兩格相鄰。

| 查詢情況 | 固定基準 | 需要查看的錨點 |
|---|---|---|
| 上下相鄰 | 取較上格 (r, c) | (r, c) 或 (r, c−1) 是否為水平牆 |
| 左右相鄰 | 取較左格 (r, c) | (r, c) 或 (r−1, c) 是否為垂直牆 |

每次最多查兩個錨點。反向查詢使用相同基準。移動列舉、直跳的兩步、側跳的兩段及 BFS 的每一步都走 **`GetOpenNeighbor → IsWallBetween → GetWallAt`**。Rules、Pathfinding 和 Renderer 都不能另寫一份擋邊公式。

### 5.3 能否在指定位置放牆

| 檢查 | 拒絕條件 | 例子 |
|---|---|---|
| 範圍與方向 | 錨點超過 0–7，或候選方向不是水平或垂直 | (8, 4) 是合法棋格，不能作為錨點 |
| 完全重疊 | 同錨點已存在同向牆 | H(3, 3) 上再放 H(3, 3) |
| 交叉穿越 | 同錨點已有另一方向的牆 | H(3, 3) 與 V(3, 3) |
| 水平部分重疊 | (r, c−1) 或 (r, c+1) 已有水平牆 | H(3, 3) 與 H(3, 4) |
| 垂直部分重疊 | (r−1, c) 或 (r+1, c) 已有垂直牆 | V(3, 3) 與 V(4, 3) |
| 端點或轉角 | 以下情況可進入路徑驗證 | 已有 H(3, 3) 時，H(3, 5) 首尾相接，V(4, 4) 形成 L，V(3, 4) 形成 T。三例各自獨立 |

已正式放下的牆不可移動、旋轉或收回。`WriteWall` 只負責檢查單一空位與方向，再寫入一個 BYTE。完整放置規則由 `ValidateWall` 負責。

## 6. 移動、判勝與雙方 BFS

### 6.1 移動與回合

1. `BuildLegalMoves` 從行動者格號查四個正交方向。界內、無牆且沒有對手的相鄰格可移入，允許後退。
2. 前方有對手時，必須先確認兩人間沒有牆。沿相同方向再查一次，若可以通過就能直跳到對手後方。不能與對手停在同一格。
3. 只有對手後方是牆或界外，才從對手位置檢查與接近方向垂直的兩個方向，收錄可通行的側跳落點。其餘情況不能斜走。最多有三個普通落點與兩個側跳落點，所以 `MAX_MOVES = 5`。
4. 選格只移動游標。按 Enter 時 `ValidateMove` 使用相同列舉方式核對落點。`TryMove` 成功後才呼叫 `MovePlayer` 寫入格號，接著判勝。失敗保留棋局、游標和回合。

### 6.2 勝利條件與搜尋終止

| Procedure | 呼叫時機 | 判斷方式 |
|---|---|---|
| `IsGoalCell(playerId, cellIndex)` | 每次需要辨識目標格 | 先排除無效玩家與無效格號。由 `IndexToCell` 取得 row。P1 比對 `P1_GOAL_ROW`，P2 比對 `P2_GOAL_ROW`。相等回傳 1，其餘回傳 0 |
| `HasWon(pGame, playerId)` | 移動成功後，換手之前 | 對該玩家的正式 `cellId` 呼叫 `IsGoalCell`。勝利立即進入結束畫面 |
| `HasPathToGoal(pWalls, startCell, playerId)` | 在候選牆副本上分別搜尋兩位玩家 | 對每個取出的格號呼叫相同的 `IsGoalCell`，找到該玩家目標列的任一格即可成功。搜尋不觸發遊戲結束 |

例如 P1 到達 (8, 0)、(8, 4) 或 (8, 8) 都獲勝，(7, 4) 仍未獲勝。P2 到達 (0, 0)、(0, 4) 或 (0, 8) 都獲勝。**欄號只參與合法棋格檢查，不能用來限制終點。**

### 6.3 放置、預覽與提交

| 順序 | 動作 | 失敗處理 |
|---:|---|---|
| 1 | `ValidateWall` 先檢查錨點範圍、方向和行動者庫存 | 回報界外、方向無效或 `NO_WALLS`，不寫入牆表 |
| 2 | `CheckWallGeometry` 依第 5 節檢查同點及相鄰錨點 | 區分 `OVERLAP` 和 `CROSSING` |
| 3 | 複製 `WALL_COUNT` 個 BYTE 至局部 `trialWalls`。在副本呼叫 `WriteWall`，檢查寫入回傳值 | 寫入失敗即丟棄副本 |
| 4 | 用同一份副本，從 P1、P2 的當前格號各執行一次獨立 BFS，分別記錄兩個結果 | 僅 P1 失敗回報 `BLOCKS_P1`，僅 P2 失敗回報 `BLOCKS_P2`，都失敗回報 `BLOCKS_BOTH` |
| 5 | 兩次都成功才回傳 `RESULT_OK`。驗證離開時局部副本即失效 | 所有預覽只更新 `TurnHints` 或 `UiState`，正式棋局完全不變 |
| 6 | 按 Enter 時 `TryPlaceWall` 重新跑步驟 1–5。成功才將候選牆寫入正式表，確認 `WriteWall` 成功後才以同一錨點寫入 `wallOwner` 的當前玩家代號，扣 1 道牆並換手一次 | 任何失敗都不扣牆、不換手，保持放牆模式供修正 |

庫存不足、交叉或重疊可在建立副本前排除。所有進入路徑驗證的候選都要完成兩次 BFS。預覽的綠色狀態不能代替 Enter 時的重新驗證。候選副本只複製方向表。寫入方向、登記玩家、扣牆和換手之間不讀鍵、不重畫。

### 6.4 BFS 的 Queue、Visited 與容量

1. 每次搜尋先檢查玩家和起點，將 `head`、`tail` 歸零並清空整個 `visited`。不沿用上一位玩家或上一次預覽的拜訪資料。
2. 將起點標為已拜訪再入列。`head` 指向下一筆要取出的格號，`tail` 指向下一個空位。
3. 在 `head < tail` 時取出 `queue[head]` 並遞增 `head`。`IsGoalCell` 成立就回傳 1，因此起點已在終點列也能正確處理。
4. 對上、下、左、右呼叫 `GetOpenNeighbor`。遇到 `NO_CELL` 或已拜訪的格子就跳過。**忽略另一位玩家的暫時佔位**，不套用跳躍或本回合的合法落點清單。
5. 對新格先確認 `tail < QUEUE_CAPACITY`，立即標記 `visited[nextCell]`，再寫入 `queue[tail]`、增加 `tail`。容量異常時停止寫入，回報內部錯誤並阻止提交。
6. 佇列用盡仍未到達目標列才回傳 0。只需判斷可達性，無需維護最短路徑或前驅表。

入列即標記，故每格最多加入一次。保證 `0 ≤ head ≤ tail ≤ 81`，最後一筆最多寫 `queue[80]`。`tail = 81` 可作為結束狀態，不能再拿來定址。用線性陣列即可，不需環狀佇列或遞迴。

### 6.5 封鎖最後一條路的示範

P1 在 (6, 0)，P2 在 (8, 4)，已有 H(5, 0) 和 V(6, 0)。下圖只截取左下角。驚嘆號為候選水平牆 H(7, 0)。

```text
       0   1   2
  5   []  []  []
      ======
  6   P1||[]  []
        ||
  7   []||[]  []
      !!!!!!
  8   []  []  []    P1 GOAL
```

- **試放前**　P1 上方、右方被擋，左方是邊界。唯一能先抵達目標列的路線為 (6, 0) → (7, 0) → (8, 0)，格號依序為 54、63、72。
- **試放後**　V(6, 0) 的下端接到 H(7, 0) 的中央，形成 T 型，幾何合法。副本上的 P1 搜尋只拜訪 54 和 63，最後 `head = tail = 2`。P2 仍能沿第 4 欄往上到達 row 0。
- **預期結果**　顯示紅色 `BLOCKS_P1`。Enter 被拒絕後，正式牆表仍只有兩道牆，P1 仍能取消預覽並選擇 (7, 0)。

## 7. 設計取捨與成本

令 V 為可站立格數、E 為可通行的無向邊數、A 為錨點數。此處的 V 與牆位置記號 `V(r,c)` 分屬複雜度及棋盤描述。

| 選擇 | 成本、優點與限制 | 替代方案及取捨 |
|---|---|---|
| 一個組譯入口搭配 INCLUDE | 不必調整課程建置，能按職責閱讀。各檔共用符號空間，命名須一致 | 多物件檔可以分開建置，但要改連結流程 |
| 分開記錄方向與所有權 | 每表 64 bytes，每道牆只有一個錨點，查邊及局部碰撞為 O(1)。要分清棋格與錨點列寬 | 每條邊一個 BYTE 需 144 bytes，還要辨認牆中心。鄰接矩陣每元素一個 BYTE 需 6,561 bytes |
| 四方向列舉 | 雙人移動與跳躍候選數上限固定，時間與空間均 O(1) | 儲存所有棋格的鄰接清單會增加每次放牆後的同步工作 |
| 副本試放 | 多複製 64 bytes，驗證與取消容易說明。正式資料不受提前返回影響 | 原地試放只多用 O(1) 空間，但所有出口都要復原 |
| 線性 Queue 的 BFS | 單次時間 O(V + E)，額外空間 O(V)。含副本和兩次依序搜尋共 O(A + V + E) 時間、O(A + V) 空間 | 遞迴 DFS 也能檢查連通性，但須追蹤多層呼叫，且本專案指定 BFS |
| 按鍵驅動的局部重畫 | 減少閃爍，需正確還原舊預覽。重畫全棋盤為 O(V + A) | 每次清屏較簡單，連續操作時容易閃爍 |

## 8. Procedure 介面與實作規範

### 8.1 介面責任（含後續階段）

| 模組 | Procedure | 輸入、輸出與可寫資料 |
|---|---|---|
| Main | `main` | 按課程入口啟動，管理讀取、分派、顯示與退出，不執行遊戲判斷 |
| GameManager | `InitializeGame`、`SwitchTurn`、`HandleCommand` | 初始化正式棋局、分派指令、成功動作後換手與重設選取 |
| GameManager | `TryMove`、`HasWon`、`TryPlaceWall` | 驗證候選，僅成功時提交。判勝只讀正式位置與目標列 |
| GameManager | `PrepareHints` | 根據模式將合法落點或候選牆結果寫至提示，不動正式棋局 |
| Board | `IsInsideBoard`、`IsInsideAnchor`、`CellToIndex`、`IndexToCell`、`AnchorToIndex` | 依第 4 節檢查座標、換算格號或錨點編號 |
| Board | `ClearBoard`、`GetWallAt`、`WriteWall` | 只操作指定的牆表。`WriteWall` 成功回傳 1，否則回傳 0，不能扣庫存或換手 |
| Board | `IsWallBetween`、`GetOpenNeighbor`、`IsGoalCell` | 分別查共用邊、單步通路、玩家目標。均為純查詢 |
| Player | `ResetPlayers`、`MovePlayer`、`SpendWall` | 重設玩家、寫入已驗證落點、扣除一件已確認有庫存的牆 |
| Rules | `BuildLegalMoves`、`ValidateMove`、`CheckWallGeometry`、`ValidateWall` | 只讀正式棋局，寫入呼叫端提供的落點清單或局部副本。驗證回傳結果碼 |
| Pathfinding | `HasPathToGoal` | 讀指定牆表、起始格及玩家編號，回傳是否可達。佇列與拜訪標記只供該次搜尋使用 |
| Input | `ReadCommand`、`UpdateSelection` | 按鍵轉命令，依模式操作兩種座標範圍。不得直接修改正式棋局 |
| Renderer | `ChooseLayout`、`GridToScreen`、`DrawColumnLabels`、`DrawBoardRow`、`DrawBoard` | 統一換算螢幕位置，顯示數字列欄、等距方格與錨點 |
| Renderer | `DrawPlayers`、`DrawWalls`、`DrawSelection`、`DrawStatus` | 依正式資料及提示疊畫固定牆、棋子、預覽、雙方庫存和狀態 |
| Renderer | `DrawScreen`、`DrawMenu`、`DrawRules`、`DrawGameOver` | 選擇畫面，顯示玩法、勝方與可用操作 |

### 8.2 呼叫、暫存器與註解

- 專案內一般程序採 32 位元 stdcall，參數用 `PROTO`、`INVOKE` 與具名堆疊參數。小型純量用 DWORD，棋局、牆表和多值輸出傳指標，除試放之外不複製整份資料。外部入口與 Irvine32 依各自的實際約定處理。
- `Is…`、`Has…`、`Can…` 以 EAX 回傳 1 或 0。`Validate…` 和 `Try…` 以 EAX 回傳 `RESULT_OK = 0` 或具名錯誤碼。呼叫端明確比較相應的常數。一般查詢回傳索引時必須先排除 `NO_CELL` 或 `NO_ANCHOR` 才能用來定址。
- EAX、ECX、EDX 視為可被呼叫破壞。修改 EBX、ESI、EDI 時以 `USES` 保存，EBP 交由程序框架維護。回傳 EAX 的程序不能把 EAX 列在 `USES`。不跨呼叫依賴旗標，手動保存必須成對，避免對 stdcall 再清理一次參數。
- 工作變數用 `LOCAL`。讀 BYTE 後用 `MOVZX` 擴充。列、欄以無號 `JAE` 檢查上限。以 −1 為例，32 位元表示為 `FFFFFFFFh`，視為無號值時超出上限，因此也能擋住向左或向上越界。用 `DIV` 還原座標前先清空 EDX。
- 每個重要程序用一致的繁體中文標頭，依序記錄 Procedure、功能、輸入、輸出、修改、副作用與演算法。以 `HasPathToGoal` 為例，標頭需說明只讀牆表、忽略對手、回傳 EAX 布林值、只使用局部 Queue 與 Visited。實際暫存器清單在寫完程序後逐一核對。
- 原始碼使用 UTF-8 無 BOM，非 ASCII 字元只出現在分號後的繁中註解。課堂 Windows 仍需驗證 ML 是否能讀取，並確認編輯器以正確編碼開啟。

## 9. Phase 2 的實際相依關係

`main.asm` 先引入 `Irvine32.inc`、`src\config.inc`，再定義 `gameData` 與入口。後續依序引入 `board.inc`、`player.inc`、`path.inc`、`rules.inc`、`game.inc`、`input.inc`、`render.inc` 及選用的 `tests\board_tests.inc`。其中 `path.inc`、`rules.inc`、`input.inc` 目前只有註解。測試關閉時，宣告、呼叫、檔案引入三處一起排除。

| 呼叫端 | 直接相依或處理內容 |
|---|---|
| `main` | `InitializeGame` → `DrawBoard` → 選用 `RunBoardTests` → `exit`。入口保持 `main EQU start@0` |
| `InitializeGame` | `ClearBoard` 只清 `wallAt`，另以 `OWNER_NONE` 填滿 `wallOwner`。`ResetPlayers` 寫入起始格與庫存，最後套用 `FIRST_PLAYER` |
| `CellToIndex`、`AnchorToIndex` | 分別呼叫 `IsInsideBoard`、`IsInsideAnchor`。`IndexToCell` 驗證後拆解，`IsGoalCell` 共用該反向換算 |
| `GetWallAt`、`WriteWall` | 都由 `AnchorToIndex` 定址，只接受方向表指標。`WriteWall` 是單點寫入工具，不處理重疊鄰牆、路徑、所有權、扣牆或回合 |
| `GetOpenNeighbor` | `IndexToCell` → 座標增減 → `CellToIndex` → `IsWallBetween`。後者使用 `IndexToCell`、`GetWallAt`，僅查正交共用邊 |
| `DrawBoard` | `ChooseLayout`、`DrawColumnLabels`、逐列 `DrawBoardRow`、`DrawWalls`、`DrawPlayers`、`DrawStatus`。`GridToScreen` 負責座標，`PositionAt`、`PrintAt`、`PaintBlock` 封裝輸出。`DrawPlayers` 讀取 `IndexToCell` |
| `RunBoardTests` | 以局部棋局或牆表執行六組檢查，用 `ReportBoardTest` 輸出。`TestAnchors` 逐一呼叫 `TestWallSpan`，與 `TestOpenEdges` 共用 `TestAllNeighbors` |

`rules.inc`、`path.inc`、`HasWon`、`TryMove`、`TryPlaceWall` 與輸入處理依第 11.3 節逐步加入。目前沒有執行遊戲回合或 BFS。`wallOwner` 僅在初始化、繪圖與測試讀寫，`board.inc` 的通路查詢完全不接收它。

## 10. 測試案例

### 10.1 Phase 2 棋盤與資料

可重跑的六組測試與 Windows 驗收案例見 [TESTING.md](TESTING.md)。

以下 T01–T28 是**後續整合驗收**，不代表當前已啟用互動。各列獨立，「新局」由 P2 行動。指定局面可在測試中直接設置，未指定時由 P1 行動，預置牆依序由 P2、P1 交替放置並扣除庫存。預覽、取消或失敗後，`SIZEOF GameState` 的 148 bytes 必須全部不變，另核對提示和模式。

### 10.2 基本移動、牆、BFS 與流程

| 編號與目的 | 初始狀態 | 操作方式 | 預期結果 | 實際結果 |
|---|---|---|---|---|
| T01 正常移動 | 新局 | 列舉並確認 (7, 4) | 合法落點為 (8, 3)、(8, 5)、(7, 4)。P2 移動，庫存不變，只換手一次 | 未執行 |
| T02 四角 | 空牆表 | 各從 (0, 0)、(0, 8)、(8, 0)、(8, 8) 查鄰格 | 依序只開放「右、下」「左、下」「右、上」「左、上」各兩個正交方向 | 未執行 |
| T03 界外座標 | 新局 | 試 (−1, 4)、(9, 4)、(4, −1)、(4, 9) | 全部拒絕，無跨列或越界記憶體讀寫 | 未執行 |
| T04 水平與垂直反向 | 分別只放 H(0, 4)、V(0, 4) | 由 (0, 4) 向下、向右查詢，再反向查詢 | H 擋上下，V 擋左右，逆向一致。嘗試穿牆不換手 | 未執行 |
| T05 位置衝突 | P1 在 (3, 4)，P2 在 (4, 4) | 選 (4, 4) 確認 | 拒絕同格，兩人位置不變 | 未執行 |
| T06 直跳 | 同 T05，無牆 | 分別試 (4, 3)、(4, 5)、(5, 4) | 不能任意斜走，只有 (5, 4) 可直跳 | 未執行 |
| T07 側跳 | 同 T05，放 H(4, 4) | 列舉後再加 V(3, 3) 重查 | 先可到 (4, 3)、(4, 5)，無法直跳。加牆後只剩右側跳 (4, 5) | 未執行 |
| T08 邊界側跳 | P1 在 (7, 4)，P2 在 (8, 4) | 查向下遇對手的落點，確認其中之一 | 可選 (8, 3)、(8, 5)，不讀 row 9，成功側跳即 P1 勝 | 未執行 |
| T09 合法放牆 | 新局 | F 選 H(3, 3)，先預覽再確認 | 綠色預覽不寫入。雙方 BFS 成功，索引 27 的方向為水平、所屬玩家為 P2，P1、P2 庫存為 10、9，換 P1 | 未執行 |
| T10 重疊 | 分別預置 H(3, 3)、V(3, 3) | 各試同點同向，再試 H(3, 4) 或 V(4, 3) | 完全和部分重疊均顯示紅色，不能提交 | 未執行 |
| T11 交叉與接觸 | 已放 H(3, 3) | 獨立試 V(3, 3)、H(3, 5)、V(4, 4)、V(3, 4) | 第一例交叉失敗。後三例為同線端點、L、T 接觸，均留有雙方路徑 | 未執行 |
| T12 庫存耗盡 | P1 已在列 1、3 各放起始欄 0、2、4、6 的四道水平牆，另放 H(5, 0)、H(5, 2)，剩 0 | P1 試 V(3, 3) | 回報 `NO_WALLS`，無下溢，可取消後移動 | 未執行 |
| T13 唯一路徑 | 第 6.5 節局面 | 查 P1 路徑及第一步 | 唯一第一步為 (7, 0)，可達 (8, 0)，不能因中央欄無路而誤判 | 未執行 |
| T14 封住 P1 | 同 T13 | 試放 H(7, 0) 並按 Enter | P1 無路、P2 有路，紅色 `BLOCKS_P1`，正式資料與行動權不變 | 未執行 |
| T15 封住 P2 | P1 在 (0, 4)，P2 在 (2, 8)，已有 H(2, 7)、V(1, 7) | 試 H(0, 7) | P1 有路。P2 只剩 (2, 8)、(1, 8)，第二次 BFS 失敗，拒絕提交 | 未執行 |
| T16 忽略暫時佔位 | 同 T13，P2 改在 (7, 0) | 比較 P1 的 BFS 和實際落點 | BFS 能經過 (7, 0)，實際行動只可直跳到 (8, 0) 獲勝，不可停在對手位置 | 未執行 |
| T17 佇列容量 | 空盤從 (0, 4) 出發 | 只在測試中以除錯器將每次終點判斷回傳值暫設 0，迫使走完可達圖 | 81 格各入列一次，最後 head = tail = 81，最大寫入索引 80。此例僅驗容量 | 未執行 |
| T18 旋轉與取消 | 新局 | F、R、WASD 移動、Esc | 候選從水平轉垂直，移動即更新顏色，取消後清除預覽，回到 P2 原格 | 未執行 |
| T19 失敗不換手 | 新局 | 兩次嘗試直接走到 (6, 4)，再改走 (7, 4) | 前兩次都失敗且仍是 P2，第三次成功才換 P1，清掉舊訊息 | 未執行 |
| T20 重新開始 | 已有移動、牆和介面訊息 | 從暫停與結束畫面分別按 N | 恢復兩個起點、P2 先手、各 10 道牆，兩張表完整重設並重算提示 | 未執行 |
| T21 整排勝利 | P1 在 (7, c) 或 P2 在 (1, c)，輪到該玩家，對手移開 | 對 c = 0–8 各自重新設局，分別走到 (8, c)、(0, c) | 18 次都立即判勝，兩個角落與中央格同樣有效，勝方不換手 | 未執行 |
| T22 非目標列 | P1 在 (6, 4)、P2 在 (2, 4) | 分別指定 P1、P2 行動，移到 (7, 4) 和 (1, 4) | 即使與對手起始欄相同，仍未到目標列，正常換手 | 未執行 |
| T23 選單與暫停 | 主選單 | 2、Esc、1、Esc、Esc、Esc、M、Q | 說明可返回，暫停可繼續，回主選單後可退出 | 未執行 |
| T24 不可隔牆跳 | 同 T05，加 H(3, 4) | 列舉 P1 的跳躍落點 | 到對手的第一段被擋，沒有直跳或側跳 | 未執行 |
| T25 雙方同時無路 | 同 T16 | 試放 H(7, 0) | 兩次 BFS 都執行且皆失敗，顯示 `BLOCKS_BOTH`，局面完全保留 | 未執行 |
| T26 已放牆不可旋轉 | 已有 V(3, 3)，輪到另一人 | F 選同一位置，連按 R 再取消 | 只改變預覽方向，交叉和重疊都不可提交，原牆始終為垂直 | 未執行 |
| T27 錨點游標邊界 | 游標選在 (8, 8) | F、D、S、R、Esc | 起始錨點為 (7, 7)，移動不越界，兩種方向都只畫在最後一組間隙內 | 未執行 |
| T28 搜尋隔離 | 同 T15 | 先試 H(0, 7)，再移到空曠處 H(4, 3)，再移回 | 預覽依序紅、綠、紅，每次重設拜訪資料，兩位玩家都查本次副本，正式資料不變 | 未執行 |

## 11. 實機驗證、Demo 與開發階段

### 11.1 從新局重現最後一條路

這是後續可用的課堂展示腳本。每輪先 P2 後 P1，移動和放牆都需要 Enter 確認。目前僅推演，待互動階段完成後再實機排練。

| 輪次 | P2 藍方先操作 | P1 紅方再操作 | 預期畫面 |
|---|---|---|---|
| 1–4 | 在 (8, 5) 和 (8, 4) 間往返 | 每輪向左一步，抵達 (0, 0) | P1 沿頂排移動，P2 回到起點 |
| 5–10 | 繼續往返六次，最後在 (8, 4) | 每輪向下一步，抵達 (6, 0) | P1 沿左緣向下，仍未獲勝 |
| 11 | 放 H(5, 0) | 放 V(6, 0) | 建立第 6.5 節局面，雙方各剩 9 道牆 |
| 12 | 試放 H(7, 0)，拒絕後 Esc，改移至 (8, 5) | 移至 (7, 0) | P2 看到 `BLOCKS_P1`，失敗不扣牆、不換手，成功移動後才輪到 P1 |
| 13 | 回到 (8, 4) | 移至 (8, 0) | P1 在左下角獲勝，停留結束畫面 |

### 11.2 技術風險與排查方式

| 風險 | 驗證方式 |
|---|---|
| 課程入口、工具版本與編碼 | 在原 Windows 命令提示字元核對 `where ml`、`where link`、`INCLUDE`、`LIB` 及課程 Irvine32。批次檔註解的 ML 6.11、LINK 5.10.7303 需以實際工具確認。檢查首個錯誤與輸出檔時間，批次檔停在 `pause` 不能證明建置成功 |
| 兩種列寬混用 | 比較 (4, 4) 的格號 40 和錨點編號 36。對最後一列、最後一欄和 −1 做界外測試 |
| 判勝和搜尋結果矛盾 | 先查兩方共 162 個格子判定，再測 18 次進入目標列。確認兩處都呼叫 `IsGoalCell` |
| 牆方向看似正確卻只擋住一邊 | 對每個錨點驗證兩條邊的正反方向，特別查下方或右方格子回看前一錨點的情況 |
| 暫存器或堆疊錯誤 | 用 WinDbg 檢查重複預覽前後的 ESP、非揮發暫存器和 `GameState`。若第二次搜尋異常，確認傳入同一副本並清空 Visited |
| 顏色及字寬差異 | 在課堂 Console 核對 70 × 35 與 34 × 17 兩種棋盤比例、兩排底色、可讀性、重畫殘影和間隙。保留棋子代號及文字錯誤訊息 |

工具介面可對照 Microsoft 的 [ML 選項](https://learn.microsoft.com/en-us/cpp/assembler/masm/ml-and-ml64-command-line-reference?view=msvc-170)、[INCLUDE](https://learn.microsoft.com/en-us/cpp/assembler/masm/include-masm?view=msvc-170)、[PROC](https://learn.microsoft.com/en-us/cpp/assembler/masm/proc?view=msvc-170) 與 [Irvine 32 位元檔案清單](https://asmirvine.com/gettingStartedVS2022/index.htm)。課程範本及原批次檔是本專案的建置依據。

### 11.3 後續順序

| 階段 | 工作 | 驗收重點 |
|---|---|---|
| 1 需求修訂 | 已確認棋盤、10 道牆、藍方先手及雙表 | 規格集中在本文件 |
| 2 同步既有棋盤 | 既有設定、棋盤查詢、初始化、靜態預覽與測試 | Windows 實機驗收見 TESTING.md |
| 3 移動與回合 | 合法落點、跳躍、換手、判勝 | T01–T08、T19、T21–T22、T24，可先用局部測試資料 |
| 4 放牆與雙方搜尋 | 幾何驗證、副本、BFS、正式提交 | T09–T17、T25、T28 的資料結果 |
| 5 操作介面 | 鍵盤、顏色、預覽、旋轉與取消 | T18、T26–T28 和放牆成功失敗回饋 |
| 6 選單與遊戲狀態 | 規則、暫停、重開、結束、離開 | T20、T23，完整排練第 11.1 節 |
| 7 測試與重構 | 回歸全部案例 | 把實測版本、結果與例外記入 TESTING.md，未跑項目維持未執行 |
| 8 報告與文件 | 核對 README、架構、測試及 REPORT | 用實際程式核對流程、複雜度、畫面、Demo 及問答 |

每階段交付應記錄檔案變更、Procedure 與用途、設計理由、編譯測試方法、已知問題及上台講解重點。**本次完成 Phase 2 後暫停，待確認再進入 Phase 3。**

## 12. 上台講解重點

**為什麼棋格有 81 個，牆的錨點卻只有 64 個？** 每個錨點對應一個相鄰的 2 × 2 區塊，最下列和最右欄無法再當左上角，所以每軸少一個位置。

**為什麼兩人各有九個終點卻只需一個判斷程序？** 合法格號已確定欄號在 0–8 之間。取得列號後比對玩家的目標列，就涵蓋整排。BFS 與正式判勝共用這個定義。

**為什麼要做兩次 BFS？** 兩人的位置和目標列不同。T15 的第一位玩家有路，第二位玩家卻被封住。只檢查行動者會接受違規的牆。

**為什麼 BFS 忽略對手而移動要考慮對手？** 牆決定持久通路，對手佔位只影響當回合的落點。T16 的同一條路，在搜尋中可通行，在實際操作時要直跳。

**為什麼在入列時就標記？** 同一格可能由多個方向發現。第一次發現就標記能保證每格最多入列一次，因此 81 個位置足夠。
