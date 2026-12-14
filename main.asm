INCLUDE Irvine32.inc
main EQU start@0
INCLUDE src\config.inc

.data
    gameData GameState <>

.code
; ==================================================
; Procedure : main
; 功能      : 課程入口：選用的自測，然後進入主選單迴圈
; 輸入      : 無
; 輸出      : 結束行程
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 寫入 Console、讀取按鍵
; 演算法    : 自測開啟時先畫一次預覽並印出結果，等按鍵後進選單；
;             選單回傳 MODE_QUIT 才離開
; ==================================================
main PROC
IF RUN_BOARD_TESTS
    invoke InitializeGame, ADDR gameData, PLAYERS_2P
    invoke DrawBoard, ADDR gameData
    call RunBoardTests
    call WaitMsg
ENDIF
menuLoop:
    call ShowMainMenu
    cmp eax, MODE_QUIT
    je quitGame
    invoke RunMatch, eax
    jmp menuLoop
quitGame:
    exit
main ENDP

; 依相依順序引入：被呼叫的模組放在前面。各模組之間不互相 INCLUDE。
; Board、Player：棋盤資料與純查詢
INCLUDE src\core\board.inc
INCLUDE src\core\player.inc
; Pathfinding、Rules：BFS 與動作驗證（後續階段）
INCLUDE src\rules\path.inc
INCLUDE src\rules\rules.inc
; GameManager：唯一能提交正式棋局變更的模組
INCLUDE src\game\game.inc
; Input、Renderer、Menu：鍵盤與 Console 畫面
INCLUDE src\ui\input.inc
INCLUDE src\ui\render.inc
INCLUDE src\ui\menu.inc
; Match：一局的主迴圈，把動作來源接到 GameManager
INCLUDE src\app\match.inc
IF RUN_BOARD_TESTS
    INCLUDE tests\board_tests.inc
ENDIF

END main
