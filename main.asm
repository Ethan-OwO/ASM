INCLUDE Irvine32.inc
main EQU start@0
INCLUDE src\config.inc

.data
    gameData GameState <>

.code
; ==================================================
; Procedure : main
; 功能      : 使用課程入口啟動棋盤展示與階段測試
; 輸入      : 無
; 輸出      : 結束行程
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 初始化棋局並寫入 Console
; 演算法    : 依序呼叫初始化、顯示及選用的測試程序
; ==================================================
main PROC
    invoke InitializeGame, ADDR gameData
    invoke DrawBoard, ADDR gameData
IF RUN_BOARD_TESTS
    call RunBoardTests
ENDIF
    call WaitMsg        ; 先等使用者按鍵，雙擊 exe 時視窗才不會關掉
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
; Input、Renderer：鍵盤與 Console 畫面
INCLUDE src\ui\input.inc
INCLUDE src\ui\render.inc
IF RUN_BOARD_TESTS
    INCLUDE tests\board_tests.inc
ENDIF

END main
