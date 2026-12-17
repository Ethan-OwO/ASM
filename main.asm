INCLUDE Irvine32.inc
main EQU start@0
INCLUDE src\config.inc

.data
    gameData GameState <>

.code
; main - course entry: optional self-tests, then the main menu loop
; in:  none
; out: exits the process
; clobbers: eax, ecx, edx, flags
main PROC
    call InitializeRenderer
    test eax, eax
    jz quitGame
IF RUN_BOARD_TESTS
    invoke InitializeGame, ADDR gameData, PLAYERS_2P
    call RunBoardTests
ENDIF
menuLoop:
    call ShowMainMenu
    cmp eax, MODE_QUIT
    je quitGame
    invoke RunMatch, eax
    cmp eax, MODE_QUIT
    je quitGame
    jmp menuLoop
quitGame:
    call ShutdownRenderer
    exit
main ENDP

; Included in dependency order: callees first. Modules never INCLUDE each other.
; Board, Player: board data and pure queries
INCLUDE src\core\board.inc
INCLUDE src\core\player.inc
; Pathfinding, Rules: BFS and action validation
INCLUDE src\rules\path.inc
INCLUDE src\rules\rules.inc
; GameManager: the only module that commits changes to the real game
INCLUDE src\game\game.inc
; Net: Winsock connection to the relay and the 4-byte message codec
INCLUDE src\net\net.inc
; Console buffer, input, renderer and menus
INCLUDE src\ui\buffer.inc
INCLUDE src\ui\input.inc
INCLUDE src\ui\render.inc
INCLUDE src\ui\menu.inc
; Online: room lobby and the remote action source
INCLUDE src\app\online.inc
; Match: the game loop that connects action sources to GameManager
INCLUDE src\app\match.inc
IF RUN_BOARD_TESTS
    INCLUDE tests\path_tests.inc
    INCLUDE tests\render_tests.inc
    INCLUDE tests\board_tests.inc
ENDIF

END main
