; Menu: start screen. Returns the chosen mode only; does not set up the game.
.data
    menuTitle       BYTE "CROSSGRID",0
    menuLocal2      BYTE "1   Local 2P",0
    menuLocal4      BYTE "2   Local 4P",0
    menuOnline      BYTE "3   Online (not yet)",0
    menuQuit        BYTE "Q   Quit",0
    pauseTitle      BYTE "GAME PAUSED",0
    pausePrompt     BYTE "N  New game    M  Main menu    Q  Quit    Esc  Resume",0
    gameOverPrompt  BYTE "N  New game    M  Main menu    Q  Quit",0

.code
; ShowMainMenu - draw the main menu and wait for a choice
; in:  none
; out: EAX = MODE_LOCAL_2P, MODE_LOCAL_4P or MODE_QUIT
; clobbers: eax, ecx, edx, flags
ShowMainMenu PROC USES ebx
    call RefreshLayout
drawMenu:
    call ClearBackBuffer
    invoke PrintAt, MENU_X, MENU_Y, COLOR_TITLE, ADDR menuTitle
    invoke PrintAt, MENU_X, MENU_Y + 2, COLOR_TEXT, ADDR menuLocal2
    invoke PrintAt, MENU_X, MENU_Y + 3, COLOR_TEXT, ADDR menuLocal4
    invoke PrintAt, MENU_X, MENU_Y + 4, COLOR_MUTED, ADDR menuOnline
    invoke PrintAt, MENU_X, MENU_Y + 6, COLOR_TEXT, ADDR menuQuit
    call PresentFrame
readMenuKey:
    call ReadKeyEvent
    cmp eax, CMD_INPUT_ERROR
    je pickQuit
    mov ebx, eax
    call RefreshLayout
    cmp bl, '1'
    je pickLocal2
    cmp bl, '2'
    je pickLocal4
    cmp bl, 'q'
    je pickQuit
    cmp bl, 'Q'
    je pickQuit
    cmp bl, 27                  ; Esc
    je pickQuit
    test eax, eax
    jnz drawMenu
    jmp readMenuKey
pickLocal2:
    mov eax, MODE_LOCAL_2P
    ret
pickLocal4:
    mov eax, MODE_LOCAL_4P
    ret
pickQuit:
    mov eax, MODE_QUIT
    ret
ShowMainMenu ENDP

; ShowMatchMenu - keep the pause or winner prompt in the same frame as the board
; in:  pGame (read only), pSel (paused selection or NULL after a win)
; out: EAX = CMD_NEW_GAME, CMD_MAIN_MENU, CMD_QUIT or CMD_CANCEL (resume)
; clobbers: eax, ecx, edx, flags
ShowMatchMenu PROC USES ebx, pGame:PTR GameState, pSel:PTR SelectionState
drawMatchMenu:
    invoke DrawBoardSelection, pGame, pSel, RESULT_OK
    cmp layoutReady, 0
    je presentMenu
    mov ebx, footerY
    inc ebx
    cmp pSel, NULL
    je showWinner
    invoke PrintAt, ORIGIN_X, footerY, COLOR_TITLE, ADDR pauseTitle
    invoke PrintAt, ORIGIN_X, ebx, COLOR_TEXT, ADDR pausePrompt
    jmp presentMenu
showWinner:
    mov edx, pGame
    invoke DrawPlayerBanner, ORIGIN_X, footerY, [edx].GameState.winner, ADDR winnerLabel
    invoke PrintAt, ORIGIN_X, ebx, COLOR_TEXT, ADDR gameOverPrompt
presentMenu:
    call PresentFrame
readMatchKey:
    call ReadCommand
    cmp eax, CMD_INPUT_ERROR
    je menuInputFailed
    mov ebx, eax
    call IsBoardVisible
    test eax, eax
    jz menuHidden
    call RefreshLayout
    cmp layoutReady, 0
    je drawMatchMenu
    mov eax, ebx
    cmp eax, CMD_NEW_GAME
    je matchMenuDone
    cmp eax, CMD_MAIN_MENU
    je matchMenuDone
    cmp eax, CMD_QUIT
    je matchMenuDone
    cmp eax, CMD_CANCEL
    jne checkMenuResize
    cmp pSel, NULL
    je checkMenuResize
matchMenuDone:
    ret
menuHidden:
    cmp ebx, CMD_CANCEL
    jne retryMenu
    mov eax, CMD_MAIN_MENU
    ret
retryMenu:
    call RefreshLayout
checkMenuResize:
    cmp frameValid, 0
    je drawMatchMenu
    jmp readMatchKey
menuInputFailed:
    mov eax, CMD_QUIT
    ret
ShowMatchMenu ENDP
