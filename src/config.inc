; 棋盤與玩家。所有座標從 0 起算，第一個分量是列。
BOARD_SIZE          EQU 9
BOARD_ROWS          EQU BOARD_SIZE
BOARD_COLS          EQU BOARD_SIZE
CELL_COUNT          EQU BOARD_ROWS * BOARD_COLS
WALL_ROWS           EQU BOARD_ROWS - 1
WALL_COLS           EQU BOARD_COLS - 1
WALL_COUNT          EQU WALL_ROWS * WALL_COLS
QUEUE_CAPACITY      EQU CELL_COUNT
VISITED_COUNT       EQU CELL_COUNT

; 玩家數由每局的 GameState.playerCount 決定（2 或 4）。陣列一律開 MAX_PLAYERS 格，
; 沒上場的位子 cellId = NO_CELL，所以「誰站在這格」的掃描不會撞到空位。
MAX_PLAYERS         EQU 4
PLAYERS_2P          EQU 2
PLAYERS_4P          EQU 4
PLAYER_ONE          EQU 0       ; 紅，上方出發
PLAYER_TWO          EQU 1       ; 藍，下方出發
PLAYER_THREE        EQU 2       ; 四人版：左方出發
PLAYER_FOUR         EQU 3       ; 四人版：右方出發
FIRST_PLAYER        EQU PLAYER_TWO
WALLS_2P            EQU 10      ; 雙人每人 10 道
WALLS_4P            EQU 5       ; 四人每人 5 道，總數一樣是 20
RUN_BOARD_TESTS     EQU 1

IF BOARD_SIZE LT 3
    .ERR <Board must have at least three rows>
ENDIF
IF (BOARD_SIZE MOD 2) EQ 0
    .ERR <An odd board size is required for a unique center column>
ENDIF
IF (WALLS_2P LT 0) OR (WALLS_4P LT 0)
    .ERR <Initial wall count cannot be negative>
ENDIF
IF (PLAYERS_2P GT MAX_PLAYERS) OR (PLAYERS_4P GT MAX_PLAYERS)
    .ERR <Player count exceeds MAX_PLAYERS>
ENDIF
IF FIRST_PLAYER GE PLAYERS_2P
    .ERR <First player must exist in a 2-player game>
ENDIF

CENTER_COL          EQU BOARD_COLS / 2
P1_START_ROW        EQU 0
P2_START_ROW        EQU BOARD_ROWS - 1
P1_START_COL        EQU CENTER_COL
P2_START_COL        EQU CENTER_COL
P1_START_CELL       EQU P1_START_ROW * BOARD_COLS + P1_START_COL
P2_START_CELL       EQU P2_START_ROW * BOARD_COLS + P2_START_COL
P1_GOAL_ROW         EQU P2_START_ROW
P2_GOAL_ROW         EQU P1_START_ROW
; 四人版：左右兩位從中間列出發
CENTER_ROW          EQU BOARD_ROWS / 2
P3_START_CELL       EQU CENTER_ROW * BOARD_COLS + 0
P4_START_CELL       EQU CENTER_ROW * BOARD_COLS + (BOARD_COLS - 1)

; 格號和錨點 0 都有效。牆主使用 BYTE，空值不可與紅方的 0 混用。
NO_CELL             EQU 0FFFFFFFFh
NO_ANCHOR           EQU 0FFFFFFFFh
OWNER_NONE          EQU 0FFh
WALL_NONE           EQU 0
WALL_HORIZONTAL     EQU 1
WALL_VERTICAL       EQU 2
DIR_UP              EQU 0
DIR_RIGHT           EQU 1
DIR_DOWN            EQU 2
DIR_LEFT            EQU 3
DIR_COUNT           EQU 4       ; 方向值 0 到 DIR_COUNT - 1，順時針排列

IF (DIR_COUNT AND (DIR_COUNT - 1)) NE 0
    .ERR <Direction count must be a power of two for AND wrapping>
ENDIF

; 目標邊用方向表示：玩家要走到棋盤的哪一側邊緣。
; 「目標列」因此推廣成「目標邊」，左右兩邊就是目標欄。
P1_GOAL_SIDE        EQU DIR_DOWN
P2_GOAL_SIDE        EQU DIR_UP
P3_GOAL_SIDE        EQU DIR_RIGHT
P4_GOAL_SIDE        EQU DIR_LEFT
NO_PLAYER           EQU 0FFFFFFFFh

; Rules：每個方向最多貢獻 2 個落點（一般移動、直跳各 1 個，或兩個側跳），
; 所以 4 個方向的上限是 8。雙人局實際最多 5 個；四人局重複的斜角落點會去重。
MAX_MOVES           EQU DIR_COUNT * 2

; Validate… 的回傳值。0 代表合法，其他值表示第一個失敗的檢查。
RESULT_OK              EQU 0
ERR_BAD_PLAYER         EQU 1   ; 玩家編號不在 0 到 MAX_PLAYERS - 1
ERR_ILLEGAL_MOVE       EQU 2   ; 落點不在 BuildLegalMoves 的清單
ERR_WALL_RANGE         EQU 3   ; 錨點不在 0 到 WALL_ROWS - 1、WALL_COLS - 1
ERR_WALL_KIND          EQU 4   ; 方向不是水平或垂直
ERR_NO_WALLS_LEFT      EQU 5   ; 剩餘牆數為 0
ERR_WALL_OCCUPIED      EQU 6   ; 同錨點已有牆：完全重疊或十字交叉
ERR_WALL_OVERLAP       EQU 7   ; 與同向相鄰錨點部分重疊
ERR_WALL_BLOCKS_PATH   EQU 8   ; 試放後至少一方到不了目標邊
ERR_BAD_PLAYER_COUNT   EQU 9   ; InitializeGame 的玩家數不是 2 或 4
ERR_BAD_ACTION         EQU 10  ; GameAction.actKind 不是 MOVE 或 WALL
ERR_GAME_OVER          EQU 11  ; 已有勝者，不再接受動作

PlayerState STRUCT
    cellId          DWORD ?
    remainingWalls  DWORD ?
PlayerState ENDS

GameState STRUCT
    players         PlayerState MAX_PLAYERS DUP(<>)
    playerCount     DWORD ?                  ; 本局人數，2 或 4
    currentPlayer   DWORD ?                  ; 0 到 playerCount - 1
    winner          DWORD ?                  ; NO_PLAYER 表示還沒分勝負
    wallAt          BYTE WALL_COUNT DUP(?)   ; 方向，供查邊與路徑搜尋
    wallOwner       BYTE WALL_COUNT DUP(?)   ; 玩家代號，只供正式牆配色
GameState ENDS

; 一步動作。不管來自鍵盤還是網路，都先轉成這個格式再交給 ApplyAction，
; 所以規則與提交完全不知道動作從哪裡來。欄位加 act 前綴，避免和參數名稱混淆。
ACTION_NONE         EQU 0
ACTION_MOVE         EQU 1       ; 用 actCell
ACTION_WALL         EQU 2       ; 用 actRow、actCol、actWall
ACTION_QUIT         EQU 3       ; 離開這局，回主選單

GameAction STRUCT
    actKind         DWORD ?
    actCell         DWORD ?     ; 移動目標格號
    actRow          DWORD ?     ; 牆錨點列
    actCol          DWORD ?     ; 牆錨點欄
    actWall         DWORD ?     ; WALL_HORIZONTAL 或 WALL_VERTICAL
GameAction ENDS

; 每位玩家的動作來源。連線版把對方座位設成 SOURCE_REMOTE。
SOURCE_LOCAL        EQU 0       ; 本機鍵盤
SOURCE_REMOTE       EQU 1       ; 網路（尚未實作）

; 主選單的選項，也是 RunMatch 的 mode 參數
MODE_QUIT           EQU 0
MODE_LOCAL_2P       EQU 1
MODE_LOCAL_4P       EQU 2       ; 尚未開放
MODE_ONLINE         EQU 3       ; 尚未開放

; Console 主配置及小視窗共用間隙。座標由左上角、棋格大小與間距推導。
TILE_W              EQU 6
TILE_H              EQU 3
GAP_W               EQU 2
GAP_H               EQU 1
SMALL_TILE_W        EQU 2
SMALL_TILE_H        EQU 1
ORIGIN_X            EQU 4
ORIGIN_Y            EQU 3
PANEL_GAP           EQU 4
PANEL_W             EQU 32
PANEL_H             EQU 17
FOOTER_W            EQU 56      ; 容納三個並排測試結果
FOOTER_H            EQU 5
BOARD_W             EQU BOARD_COLS * (TILE_W + GAP_W) - GAP_W
BOARD_H             EQU BOARD_ROWS * (TILE_H + GAP_H) - GAP_H
SMALL_BOARD_W       EQU BOARD_COLS * (SMALL_TILE_W + GAP_W) - GAP_W
SMALL_BOARD_H       EQU BOARD_ROWS * (SMALL_TILE_H + GAP_H) - GAP_H

MENU_X              EQU 4       ; 主選單左上角
MENU_Y              EQU 2

COLOR_TEXT          EQU lightGray
COLOR_MUTED         EQU gray
COLOR_TITLE         EQU lightCyan
COLOR_P1            EQU lightRed
COLOR_P2            EQU lightBlue
COLOR_TILE          EQU black + (gray * 16)
COLOR_TOP           EQU white + (red * 16)
COLOR_BOTTOM        EQU white + (blue * 16)
COLOR_VALID         EQU lightGreen
COLOR_INVALID       EQU lightRed

; 僅為 main 的前向呼叫提供宣告，其他程序按相依順序引入。
InitializeGame PROTO, pGame:PTR GameState, playerCount:DWORD
DrawBoard      PROTO, pGame:PTR GameState
ShowMainMenu   PROTO
RunMatch       PROTO, mode:DWORD
IF RUN_BOARD_TESTS
    RunBoardTests PROTO
ENDIF
