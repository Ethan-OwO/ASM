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

MAX_PLAYERS         EQU 2
PLAYER_ONE          EQU 0
PLAYER_TWO          EQU 1
FIRST_PLAYER        EQU PLAYER_TWO
INITIAL_WALL_COUNT  EQU 10
RUN_BOARD_TESTS     EQU 1

IF BOARD_SIZE LT 3
    .ERR <Board must have at least three rows>
ENDIF
IF (BOARD_SIZE MOD 2) EQ 0
    .ERR <An odd board size is required for a unique center column>
ENDIF
IF INITIAL_WALL_COUNT LT 0
    .ERR <Initial wall count cannot be negative>
ENDIF
IF (FIRST_PLAYER NE PLAYER_ONE) AND (FIRST_PLAYER NE PLAYER_TWO)
    .ERR <Invalid first player>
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

; Rules：一般移動最多 3 個，加上直跳或兩個側跳，合計上限 5。
MAX_MOVES           EQU 5

; Validate… 的回傳值。0 代表合法，其他值表示第一個失敗的檢查。
RESULT_OK              EQU 0
ERR_BAD_PLAYER         EQU 1   ; 玩家編號不在 0 到 MAX_PLAYERS - 1
ERR_ILLEGAL_MOVE       EQU 2   ; 落點不在 BuildLegalMoves 的清單
ERR_WALL_RANGE         EQU 3   ; 錨點不在 0 到 WALL_ROWS - 1、WALL_COLS - 1
ERR_WALL_KIND          EQU 4   ; 方向不是水平或垂直
ERR_NO_WALLS_LEFT      EQU 5   ; 剩餘牆數為 0
ERR_WALL_OCCUPIED      EQU 6   ; 同錨點已有牆：完全重疊或十字交叉
ERR_WALL_OVERLAP       EQU 7   ; 與同向相鄰錨點部分重疊
ERR_WALL_BLOCKS_PATH   EQU 8   ; 試放後至少一方到不了目標列

PlayerState STRUCT
    cellId          DWORD ?
    remainingWalls  DWORD ?
PlayerState ENDS

GameState STRUCT
    players         PlayerState MAX_PLAYERS DUP(<>)
    currentPlayer   DWORD ?
    wallAt          BYTE WALL_COUNT DUP(?)   ; 方向，供查邊與路徑搜尋
    wallOwner       BYTE WALL_COUNT DUP(?)   ; 玩家代號，只供正式牆配色
GameState ENDS
; Input 介面模式與命令碼（Phase 5 / Phase 6 共用）
MODE_MOVE           EQU 0
MODE_WALL           EQU 1

CMD_NONE            EQU 0
CMD_UP              EQU 1
CMD_RIGHT           EQU 2
CMD_DOWN            EQU 3
CMD_LEFT            EQU 4
CMD_CONFIRM         EQU 5       ; Enter
CMD_TOGGLE_WALL     EQU 6       ; F：進入或切回放牆模式
CMD_ROTATE_WALL     EQU 7       ; R：旋轉水平/垂直方向
CMD_CANCEL          EQU 8       ; Esc：放牆模式取消退回移動，移動模式觸發暫停
CMD_NEW_GAME        EQU 9       ; N：新局（暫停/結束畫面）
CMD_MAIN_MENU       EQU 10      ; M：主選單（暫停/結束畫面）
CMD_QUIT            EQU 11      ; Q：離開遊戲（暫停/結束畫面）

SelectionState STRUCT
    mode            DWORD ?     ; MODE_MOVE 或 MODE_WALL
    cursorRow       DWORD ?     ; 移動模式 0..BOARD_ROWS-1；放牆模式 0..WALL_ROWS-1
    cursorCol       DWORD ?     ; 移動模式 0..BOARD_COLS-1；放牆模式 0..WALL_COLS-1
    wallKind        DWORD ?     ; WALL_HORIZONTAL 或 WALL_VERTICAL
SelectionState ENDS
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
InitializeGame PROTO, pGame:PTR GameState
DrawBoard      PROTO, pGame:PTR GameState
IF RUN_BOARD_TESTS
    RunBoardTests PROTO
ENDIF
