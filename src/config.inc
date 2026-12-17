; Board and players. All coordinates start at 0; the first component is the row.
BOARD_SIZE          EQU 9
BOARD_ROWS          EQU BOARD_SIZE
BOARD_COLS          EQU BOARD_SIZE
CELL_COUNT          EQU BOARD_ROWS * BOARD_COLS
WALL_ROWS           EQU BOARD_ROWS - 1
WALL_COLS           EQU BOARD_COLS - 1
WALL_COUNT          EQU WALL_ROWS * WALL_COLS
QUEUE_CAPACITY      EQU CELL_COUNT
VISITED_COUNT       EQU CELL_COUNT

; The player count is per game (GameState.playerCount, 2 or 4). Arrays always hold MAX_PLAYERS;
; unused seats have cellId = NO_CELL, so "who stands here" scans never match them.
MAX_PLAYERS         EQU 4
PLAYERS_2P          EQU 2
PLAYERS_4P          EQU 4
PLAYER_ONE          EQU 0       ; red, starts at the top
PLAYER_TWO          EQU 1       ; blue, starts at the bottom
PLAYER_THREE        EQU 2       ; yellow, starts on the left
PLAYER_FOUR         EQU 3       ; purple, starts on the right
FIRST_PLAYER        EQU PLAYER_TWO
WALLS_2P            EQU 10      ; 2P: 10 walls each
WALLS_4P            EQU 5       ; 4P: 5 walls each, still 20 in total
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
; 4P: left and right players start on the middle row
CENTER_ROW          EQU BOARD_ROWS / 2
P3_START_CELL       EQU CENTER_ROW * BOARD_COLS + 0
P4_START_CELL       EQU CENTER_ROW * BOARD_COLS + (BOARD_COLS - 1)

; Cell 0 and anchor 0 are valid. Wall owner is a BYTE; its empty value must not be 0 (red).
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
DIR_COUNT           EQU 4       ; directions 0..DIR_COUNT-1, clockwise

IF (DIR_COUNT AND (DIR_COUNT - 1)) NE 0
    .ERR <Direction count must be a power of two for AND wrapping>
ENDIF

; A goal is a board edge, given as a direction.
; This generalises "goal row": the left and right edges are goal columns.
P1_GOAL_SIDE        EQU DIR_DOWN
P2_GOAL_SIDE        EQU DIR_UP
P3_GOAL_SIDE        EQU DIR_RIGHT
P4_GOAL_SIDE        EQU DIR_LEFT
NO_PLAYER           EQU 0FFFFFFFFh

; Rules: each direction adds at most 2 landings (one step or jump, or two side jumps),
; so 8 for 4 directions. 2P never exceeds 5; duplicate diagonals in 4P are removed.
MAX_MOVES           EQU DIR_COUNT * 2

; Validate... results: 0 is legal, anything else names the first failed check.
RESULT_OK              EQU 0
ERR_BAD_PLAYER         EQU 1   ; player id not in 0..playerCount-1
ERR_ILLEGAL_MOVE       EQU 2   ; target is not in the BuildLegalMoves list
ERR_WALL_RANGE         EQU 3   ; anchor outside 0..WALL_ROWS-1, 0..WALL_COLS-1
ERR_WALL_KIND          EQU 4   ; kind is neither horizontal nor vertical
ERR_NO_WALLS_LEFT      EQU 5   ; no walls left
ERR_WALL_OCCUPIED      EQU 6   ; anchor already used: full overlap or cross
ERR_WALL_OVERLAP       EQU 7   ; partial overlap with a neighbouring wall of the same kind
ERR_WALL_BLOCKS_PATH   EQU 8   ; after the trial placement some player cannot reach their goal edge
ERR_BAD_PLAYER_COUNT   EQU 9   ; InitializeGame got a player count other than 2 or 4
ERR_BAD_ACTION         EQU 10  ; GameAction.actKind is neither MOVE nor WALL
ERR_GAME_OVER          EQU 11  ; the game already has a winner

PlayerState STRUCT
    cellId          DWORD ?
    remainingWalls  DWORD ?
PlayerState ENDS

GameState STRUCT
    players         PlayerState MAX_PLAYERS DUP(<>)
    playerCount     DWORD ?                  ; players in this game, 2 or 4
    currentPlayer   DWORD ?                  ; 0..playerCount-1
    winner          DWORD ?                  ; NO_PLAYER while the game is still on
    wallAt          BYTE WALL_COUNT DUP(?)   ; wall kind; used by edge lookups and BFS
    wallOwner       BYTE WALL_COUNT DUP(?)   ; owner player id; colour only
GameState ENDS

; One action. Keyboard and network input are both turned into this before ApplyAction,
; so rules and commit never know the source. Fields use an act prefix to avoid clashing with parameter names.
ACTION_NONE         EQU 0
ACTION_MOVE         EQU 1       ; uses actCell
ACTION_WALL         EQU 2       ; uses actRow, actCol, actWall
ACTION_QUIT         EQU 3       ; leave the match, back to the main menu
ACTION_NEW_GAME     EQU 4       ; restart the current match
ACTION_EXIT_APP     EQU 5       ; quit the application

GameAction STRUCT
    actKind         DWORD ?
    actCell         DWORD ?     ; move target cell
    actRow          DWORD ?     ; wall anchor row
    actCol          DWORD ?     ; wall anchor column
    actWall         DWORD ?     ; WALL_HORIZONTAL or WALL_VERTICAL
GameAction ENDS

; Action source per seat. The online version sets the remote seats to SOURCE_REMOTE.
SOURCE_LOCAL        EQU 0       ; local keyboard
SOURCE_REMOTE       EQU 1       ; network (not implemented yet)

; Main menu choices; also the mode parameter of RunMatch
MODE_QUIT           EQU 0
MODE_LOCAL_2P       EQU 1
MODE_LOCAL_4P       EQU 2
MODE_ONLINE         EQU 3       ; not available yet

; UI selection mode, commands, and cursor selection (shared by Input, Renderer, Menu)
SEL_MOVE            EQU 0
SEL_WALL            EQU 1

CMD_INPUT_ERROR     EQU -1      ; ReadConsoleInput failed
CMD_NONE            EQU 0
CMD_UP              EQU 1
CMD_RIGHT           EQU 2
CMD_DOWN            EQU 3
CMD_LEFT            EQU 4
CMD_CONFIRM         EQU 5       ; Enter
CMD_TOGGLE_WALL     EQU 6       ; F: enter or exit wall mode
CMD_ROTATE_WALL     EQU 7       ; R: toggle horizontal / vertical wall
CMD_CANCEL          EQU 8       ; Esc: cancel wall mode or pause/quit in move mode
CMD_NEW_GAME        EQU 9       ; N: new game (pause / game-over screen)
CMD_MAIN_MENU       EQU 10      ; M: main menu (pause / game-over screen)
CMD_QUIT            EQU 11      ; Q: quit (pause / game-over screen)

; Fields use a sel prefix to avoid clashing with parameter names.
SelectionState STRUCT
    selMode         DWORD ?     ; SEL_MOVE or SEL_WALL
    selRow          DWORD ?     ; 0..BOARD_ROWS-1 in move mode; 0..WALL_ROWS-1 in wall mode
    selCol          DWORD ?     ; 0..BOARD_COLS-1 in move mode; 0..WALL_COLS-1 in wall mode
    selWall         DWORD ?     ; WALL_HORIZONTAL or WALL_VERTICAL
SelectionState ENDS

; Console layout (full and small share the gaps). Positions derive from origin, tile size and gap.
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
FOOTER_W            EQU 56      ; width of a footer message
FOOTER_H            EQU 5
BOARD_W             EQU BOARD_COLS * (TILE_W + GAP_W) - GAP_W
BOARD_H             EQU BOARD_ROWS * (TILE_H + GAP_H) - GAP_H
SMALL_BOARD_W       EQU BOARD_COLS * (SMALL_TILE_W + GAP_W) - GAP_W
SMALL_BOARD_H       EQU BOARD_ROWS * (SMALL_TILE_H + GAP_H) - GAP_H

; The full layout also bounds the static frame. Both layouts include the footer.
BUFFER_WIDTH        EQU ORIGIN_X + BOARD_W + PANEL_GAP + PANEL_W
BUFFER_HEIGHT       EQU ORIGIN_Y + BOARD_H + FOOTER_H
BUFFER_SIZE         EQU BUFFER_WIDTH * BUFFER_HEIGHT
COMPACT_WIDTH       EQU ORIGIN_X + SMALL_BOARD_W + PANEL_GAP + PANEL_W
COMPACT_HEIGHT      EQU ORIGIN_Y + SMALL_BOARD_H + FOOTER_H
IF (SMALL_BOARD_H LT PANEL_H) OR (COMPACT_WIDTH LT ORIGIN_X + FOOTER_W)
    .ERR <Compact layout must fit the panel and footer>
ENDIF

MENU_X              EQU 4       ; main menu top-left corner
MENU_Y              EQU 2

COLOR_TEXT          EQU lightGray
COLOR_MUTED         EQU gray
COLOR_TITLE         EQU lightCyan
COLOR_P1            EQU lightRed
COLOR_P2            EQU lightBlue
COLOR_P3            EQU yellow
COLOR_P4            EQU lightMagenta
COLOR_TILE          EQU black + (gray * 16)
COLOR_TOP           EQU white + (red * 16)
COLOR_BOTTOM        EQU white + (blue * 16)
COLOR_LEFT          EQU black + (yellow * 16)
COLOR_RIGHT         EQU white + (magenta * 16)
COLOR_VALID         EQU lightGreen
COLOR_VALID_CURSOR  EQU black + (COLOR_VALID * 16)
COLOR_INVALID       EQU lightRed

; Forward declarations for cross-module calls in dependency order.
InitializeGame     PROTO, pGame:PTR GameState, playerCount:DWORD
InitializeRenderer PROTO
ShutdownRenderer   PROTO
RefreshLayout      PROTO
PrepareTurn        PROTO, pGame:PTR GameState
DrawBoardSelection PROTO, pGame:PTR GameState, pSel:PTR SelectionState, errCode:DWORD
IsBoardVisible     PROTO
ReadKeyEvent       PROTO
ShowMainMenu       PROTO
ShowMatchMenu      PROTO, pGame:PTR GameState, pSel:PTR SelectionState
RunMatch           PROTO, mode:DWORD
IF RUN_BOARD_TESTS
    RunBoardTests PROTO
ENDIF
