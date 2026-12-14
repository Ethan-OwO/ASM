INCLUDE Irvine32.inc
main EQU start@0
INCLUDE config.inc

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
    exit
    call WaitMsg
main ENDP

INCLUDE model.inc
INCLUDE game.inc
INCLUDE console.inc
IF RUN_BOARD_TESTS
    INCLUDE board_tests.inc
ENDIF

END main
