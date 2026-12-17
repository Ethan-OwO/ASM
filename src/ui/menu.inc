; Menu: start screen. Returns the chosen mode only; does not set up the game.
.data
    menuTitle       BYTE "CROSSGRID",0
    menuLocal2      BYTE "1   Local 2P",0
    menuLocal4      BYTE "2   Local 4P",0
    menuOnline      BYTE "3   Online",0
    menuQuit        BYTE "Q   Quit",0
    pauseTitle      BYTE "GAME PAUSED",0
    pausePrompt     BYTE "N  New game    M  Main menu    Q  Quit    Esc  Resume",0
    gameOverPrompt  BYTE "N  New game    M  Main menu    Q  Quit",0
    ; online: no new game (it would need every player to agree), M leaves the room
    pauseOnline     BYTE "M  Leave match    Q  Quit    Esc  Resume",0
    gameOverOnline  BYTE "M  Main menu    Q  Quit",0

.code
; ShowMainMenu - draw the main menu and wait for a choice
; in:  none
; out: EAX = MODE_LOCAL_2P, MODE_LOCAL_4P, MODE_ONLINE or MODE_QUIT
; clobbers: eax, ecx, edx, flags
ShowMainMenu PROC USES ebx
    call RefreshLayout
drawMenu:
    call ClearBackBuffer
    invoke PrintAt, MENU_X, MENU_Y, COLOR_TITLE, ADDR menuTitle
    invoke PrintAt, MENU_X, MENU_Y + 2, COLOR_TEXT, ADDR menuLocal2
    invoke PrintAt, MENU_X, MENU_Y + 3, COLOR_TEXT, ADDR menuLocal4
    invoke PrintAt, MENU_X, MENU_Y + 4, COLOR_TEXT, ADDR menuOnline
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
    cmp bl, '3'
    je pickOnline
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
pickOnline:
    mov eax, MODE_ONLINE
    ret
pickQuit:
    mov eax, MODE_QUIT
    ret
ShowMainMenu ENDP

; ShowMatchMenu - keep the pause or winner prompt in the same frame as the board
; in:  pGame (read only), pSel (selection to keep on screen, or NULL), menuKind (MENU_PAUSE / MENU_GAME_OVER)
; out: EAX = CMD_NEW_GAME (local games only), CMD_MAIN_MENU, CMD_QUIT or CMD_CANCEL (pause only: resume)
; clobbers: eax, ecx, edx, flags
ShowMatchMenu PROC USES ebx esi, pGame:PTR GameState, pSel:PTR SelectionState, menuKind:DWORD
drawMatchMenu:
    invoke DrawBoardSelection, pGame, pSel, RESULT_OK
    cmp layoutReady, 0
    je presentMenu
    mov ebx, footerY
    inc ebx
    cmp menuKind, MENU_GAME_OVER
    je showWinner
    mov esi, OFFSET pausePrompt
    cmp netSeat, NO_PLAYER
    je pausePromptReady
    mov esi, OFFSET pauseOnline
pausePromptReady:
    invoke PrintAt, ORIGIN_X, footerY, COLOR_TITLE, ADDR pauseTitle
    invoke PrintAt, ORIGIN_X, ebx, COLOR_TEXT, esi
    jmp presentMenu
showWinner:
    mov esi, OFFSET gameOverPrompt
    cmp netSeat, NO_PLAYER
    je winnerPromptReady
    mov esi, OFFSET gameOverOnline
winnerPromptReady:
    mov edx, pGame
    invoke DrawPlayerBanner, ORIGIN_X, footerY, [edx].GameState.winner, ADDR winnerLabel
    invoke PrintAt, ORIGIN_X, ebx, COLOR_TEXT, esi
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
    je checkNewGame
    cmp eax, CMD_MAIN_MENU
    je matchMenuDone
    cmp eax, CMD_QUIT
    je matchMenuDone
    cmp eax, CMD_CANCEL
    jne checkMenuResize
    cmp menuKind, MENU_PAUSE
    jne checkMenuResize
matchMenuDone:
    ret
checkNewGame:
    ; online: a new game would need every player to agree, so N does nothing
    cmp netSeat, NO_PLAYER
    je matchMenuDone
    jmp checkMenuResize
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
