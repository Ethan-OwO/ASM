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
ACTION_NET_CLOSED   EQU 6       ; online game ended by the network; reason in netCloseReason

GameAction STRUCT
    actKind         DWORD ?
    actCell         DWORD ?     ; move target cell
    actRow          DWORD ?     ; wall anchor row
    actCol          DWORD ?     ; wall anchor column
    actWall         DWORD ?     ; WALL_HORIZONTAL or WALL_VERTICAL
GameAction ENDS

; Action source per seat. Online games set every seat except your own to SOURCE_REMOTE.
SOURCE_LOCAL        EQU 0       ; local keyboard
SOURCE_REMOTE       EQU 1       ; network, through the relay

; Main menu choices; also the mode parameter of RunMatch
MODE_QUIT           EQU 0
MODE_LOCAL_2P       EQU 1
MODE_LOCAL_4P       EQU 2
MODE_ONLINE         EQU 3       ; 2P or 4P through the relay server

; Online play (see docs/ARCHITECTURE.md section 7). Every message is 4 ASCII bytes ending in LF:
;   M40  move to cell 40        H34 / V34  wall at anchor row 3, col 4
;   Q__  player left            S12 / E?_  relay only: start as seat 1 of 2 / join refused
NET_MSG_LEN         EQU 4
NET_DEFAULT_PORT    EQU 7777
NET_DEFAULT_HOST    TEXTEQU <"34.187.172.23">   ; relay VM on GCP (static IP); type 127.0.0.1 for a local relay
NET_HOST_MAX        EQU 63      ; server name or address typed in the online menu
NET_ROOM_MAX        EQU 8       ; room code: 1..8 letters or digits
NET_POLL_MS         EQU 50      ; how long one wait for network data may block the key check

; Online lobby steps (JoinOnlineGame); DrawLobby shows every line up to the current one
LOBBY_PLAYERS       EQU 0       ; asking for the player count
LOBBY_SERVER        EQU 1       ; typing the server
LOBBY_ROOM          EQU 2       ; typing the room code
LOBBY_JOIN          EQU 3       ; connecting or waiting for the room to fill

IF CELL_COUNT GT 100
    .ERR <Move messages carry the cell number as two decimal digits>
ENDIF
IF (WALL_ROWS GT 10) OR (WALL_COLS GT 10)
    .ERR <Wall messages carry the anchor row and column as one decimal digit each>
ENDIF

; NetPollMessage results
NET_POLL_IDLE       EQU 0       ; no complete message yet
NET_POLL_MESSAGE    EQU 1       ; one 4-byte message copied out
NET_POLL_CLOSED     EQU 2       ; connection closed or failed

; NetConnect results (RESULT_OK = connected)
NETERR_WINSOCK      EQU 1       ; ws2_32.dll could not be loaded or WSAStartup failed
NETERR_HOST         EQU 2       ; server name could not be resolved
NETERR_CONNECT      EQU 3       ; socket or connect failed

; netCloseReason values, set when an online game ends with ACTION_NET_CLOSED
NETR_NONE           EQU 0
NETR_PEER_LEFT      EQU 1       ; the relay sent Q__: another player left
NETR_LOST           EQU 2       ; connection closed or a send failed
NETR_DESYNC         EQU 3       ; a received message was malformed or broke the rules

; Winsock 2 (ws2_32.dll) constants and structures
WINSOCK_VERSION     EQU 0202h   ; 2.2, low byte = major
AF_INET             EQU 2
SOCK_STREAM         EQU 1
IPPROTO_TCP         EQU 6
INVALID_SOCKET      EQU 0FFFFFFFFh
SOCKET_ERROR        EQU 0FFFFFFFFh
WSADATA_SIZE        EQU 400     ; WSADATA is 398 bytes on 32-bit Windows; never read here
HOSTENT_ADDR_LIST   EQU 12      ; offset of h_addr_list in struct hostent

; struct sockaddr_in: port and address are big-endian (network byte order)
NetAddress STRUCT
    addrFamily      WORD ?
    addrPort        WORD ?
    addrIp          DWORD ?
    addrZero        BYTE 8 DUP(?)
NetAddress ENDS

; fd_set with room for one socket; select reads only setCount entries
NetSocketSet STRUCT
    setCount        DWORD ?
    setSocket       DWORD ?
NetSocketSet ENDS

; struct timeval
NetTimeout STRUCT
    toSeconds       DWORD ?
    toMicros        DWORD ?
NetTimeout ENDS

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
CMD_NET_CLOSED      EQU 12      ; online: the connection ended during your turn (netCloseReason)

; ReadKeyEvent / PeekKeyEvent result for a window size change: ASCII and scan code 0, so
; CommandFromKey maps it to CMD_NONE; bit 17 keeps it apart from every key (bit 16) and from 0
KEY_RESIZE          EQU 20000h

; ShowMatchMenu kinds
MENU_PAUSE          EQU 0       ; Esc during a match: resume is allowed
MENU_GAME_OVER      EQU 1       ; after a win: show the winner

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
; legend and controls rows: sample, label, second sample, second label (from panelX)
PANEL_LABEL1_X      EQU 7       ; after " WASD "; left labels are at most 6 characters
PANEL_SAMPLE2_X     EQU 14
PANEL_LABEL2_X      EQU 22      ; after " Enter "; ends at most at column 30 of 32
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

MARK_W              EQU 2       ; full layout: hint, cursor and trail blocks are this wide
PAWN_W              EQU 4       ; full layout: a pawn is a PAWN_W x 2-row square, centred
GLYPH_LOWER_HALF    EQU 2584h   ; U+2584 lower half block: foreground fills the lower half
GLYPH_UPPER_HALF    EQU 2580h   ; U+2580 upper half block
IF TILE_H NE 3
    .ERR <DrawPlayers draws a pawn as half row, full row, half row>
ENDIF
ENABLE_VT_OUTPUT    EQU 0004h   ; ENABLE_VIRTUAL_TERMINAL_PROCESSING (output mode)
CONSOLE_TITLE_MAX   EQU 1024    ; saved window title, restored on exit
SPIN_STEP_MS        EQU 250     ; online wait: the spinner advances this often
INTRO_MS            EQU 3000    ; online: how long the seat screen stays before the match
INTRO_POLL_MS       EQU 50      ; seat screen: sleep between key checks

MENU_X              EQU 4       ; online lobby and seat screens: top-left corner
MENU_Y              EQU 2

; Main menu: a pixel title made of coloured blank cells, then the option list.
; Rows are offsets from the top of the block, which is centred in the window.
TITLE_ROWS          EQU 5
TITLE_COLS          EQU 53      ; 9 letters of 5 pixels and 8 one-pixel gaps
TITLE_BIG_PIXEL     EQU 2       ; two columns per pixel make it square on an 8 x 16 font
MENU_ITEM_COUNT     EQU 4
MENU_ITEM_W         EQU 52      ; width of the highlight bar and the divider
MENU_TAG_ROW        EQU 7
MENU_RULE_ROW       EQU 9
MENU_ITEM_ROW       EQU 11      ; first option; the rows below are in menuItemRow
MENU_HINT_ROW       EQU 20
MENU_BLOCK_H        EQU 21
MENU_KEY_X          EQU 3       ; columns inside the bar
MENU_LABEL_X        EQU 8
MENU_DESC_X         EQU 20
MENU_CHIP_GROUP_W   EQU 14      ; four 2-column player chips, 2 columns apart

COLOR_TEXT          EQU lightGray
COLOR_MUTED         EQU gray
COLOR_TITLE         EQU lightCyan
COLOR_P1            EQU lightRed
COLOR_P2            EQU lightBlue
COLOR_P3            EQU yellow
COLOR_P4            EQU lightMagenta
; The board colours come from palette entries this game redefines at startup (and puts
; back on exit): a dark grey for the tiles and muted shades for the start edges. Bright
; grey tiles on black grooves made the eye see flickering dots at the crossings (Hermann
; grid illusion); the dimmer tile lowers the contrast that causes it. The tile entry
; (green) is unused elsewhere, so tiles fall back to plain grey when the palette is fixed.
; The grooves get a grey only a little darker than the tiles (cyan entry, freed from the
; menu); with the palette fixed they stay black.
TILE_SLOT           EQU green
GROOVE_SLOT         EQU cyan
COLOR_TILE          EQU black + (TILE_SLOT * 16)
COLOR_TILE_PLAIN    EQU black + (gray * 16)
COLOR_GROOVE        EQU black + (GROOVE_SLOT * 16)
COLOR_GROOVE_PLAIN  EQU black
PALETTE_SLOTS       EQU 6
RGB_TILE            EQU 00444444h  ; COLORREF 00BBGGRRh
RGB_GROOVE          EQU 002E2E2Eh
RGB_EDGE_P1         EQU 00282864h  ; muted red    64 28 28
RGB_EDGE_P2         EQU 006E3426h  ; muted blue   26 34 6E
RGB_EDGE_P3         EQU 0020505Eh  ; muted yellow 5E 50 20
RGB_EDGE_P4         EQU 00602A54h  ; muted purple 54 2A 60
; Start edges fill whole cells in the muted shade; a pawn is a bright block inside its cell.
COLOR_TOP           EQU white + (red * 16)
COLOR_BOTTOM        EQU white + (blue * 16)
COLOR_LEFT          EQU white + (brown * 16)
COLOR_RIGHT         EQU white + (magenta * 16)
; Walls are light grey, never a pawn colour, so a pawn next to a wall stays a separate
; shape; the newest wall is striped in its owner's colour.
COLOR_WALL          EQU black + (lightGray * 16)
; 1: a tile-coloured block in every groove crossing. A real mark there stops the eye from
; filling the crossing with a phantom dot (the old anchor dots did this by accident).
CROSSING_MARKS      EQU 1
COLOR_VALID         EQU lightGreen
COLOR_HINT          EQU black + (COLOR_VALID * 16)  ; green block in a cell you can move to
COLOR_CURSOR        EQU black + (white * 16)        ; white block in the selected cell
COLOR_TRAIL         EQU black                       ; black block where the last mover stood
COLOR_INVALID       EQU lightRed
COLOR_LABEL         EQU white
COLOR_KEYCAP        EQU black + (gray * 16)
COLOR_KEYCAP_ON     EQU black + (white * 16)
COLOR_MENU_BAR      EQU black + (lightCyan * 16)

; Forward declarations for cross-module calls in dependency order.
InitializeGame     PROTO, pGame:PTR GameState, playerCount:DWORD
InitializeRenderer PROTO
SetWindowTitle     PROTO, pText:PTR BYTE
SetBoardPalette    PROTO, restoring:DWORD
SendTerminalSequence PROTO, pSeq:PTR BYTE, seqLength:DWORD
ShutdownRenderer   PROTO
RefreshLayout      PROTO
PrepareTurn        PROTO, pGame:PTR GameState
DrawBoardSelection PROTO, pGame:PTR GameState, pSel:PTR SelectionState, errCode:DWORD
IsBoardVisible     PROTO
ReadKeyEvent       PROTO
ShowMainMenu       PROTO
ShowMatchMenu      PROTO, pGame:PTR GameState, pSel:PTR SelectionState, menuKind:DWORD
RunMatch           PROTO, mode:DWORD
IF RUN_BOARD_TESTS
    RunBoardTests PROTO
ENDIF
