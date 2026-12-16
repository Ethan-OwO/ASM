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
    clearFooterLine BYTE "                                                        ",0

.code
; ShowMainMenu - draw the main menu and wait for a choice
; in:  none
; out: EAX = MODE_LOCAL_2P, MODE_LOCAL_4P or MODE_QUIT
; clobbers: eax, ecx, edx, flags
ShowMainMenu PROC
    mov eax, COLOR_TEXT
    call SetTextColor
    call Clrscr
    invoke PrintAt, MENU_X, MENU_Y, COLOR_TITLE, ADDR menuTitle
    invoke PrintAt, MENU_X, MENU_Y + 2, COLOR_TEXT, ADDR menuLocal2
    invoke PrintAt, MENU_X, MENU_Y + 3, COLOR_TEXT, ADDR menuLocal4
    invoke PrintAt, MENU_X, MENU_Y + 4, COLOR_MUTED, ADDR menuOnline
    invoke PrintAt, MENU_X, MENU_Y + 6, COLOR_TEXT, ADDR menuQuit
readMenuKey:
    call ReadKeyEvent
    cmp al, '1'
    je pickLocal2
    cmp al, '2'
    je pickLocal4
    cmp al, 'q'
    je pickQuit
    cmp al, 'Q'
    je pickQuit
    cmp al, 27                  ; Esc
    je pickQuit
    jmp readMenuKey
pickLocal2:
    mov eax, MODE_LOCAL_2P
    ret
pickLocal4:
    mov eax, MODE_LOCAL_4P
    ret
pickQuit:
    mov eax, COLOR_TEXT
    call SetTextColor
    call Clrscr
    mov eax, MODE_QUIT
    ret
ShowMainMenu ENDP

; ShowPauseMenu - show pause prompt at the footer and wait for N, M, Q or Esc
; in:  none
; out: EAX = CMD_NEW_GAME, CMD_MAIN_MENU, CMD_QUIT or CMD_CANCEL
; clobbers: eax, ecx, edx, flags
ShowPauseMenu PROC USES ebx edi
    call GetTextColor
    movzx edi, al
    invoke PrintAt, ORIGIN_X, footerY, COLOR_TEXT, ADDR clearFooterLine
    invoke PrintAt, ORIGIN_X, footerY, COLOR_TITLE, ADDR pauseTitle
    mov ebx, footerY
    inc ebx
    invoke PrintAt, ORIGIN_X, ebx, COLOR_TEXT, ADDR pausePrompt
    mov eax, edi
    call SetTextColor
readPauseKey:
    call ReadCommand
    cmp eax, CMD_NEW_GAME
    je pauseDone
    cmp eax, CMD_MAIN_MENU
    je pauseDone
    cmp eax, CMD_QUIT
    je pauseDone
    cmp eax, CMD_CANCEL
    je pauseDone
    jmp readPauseKey
pauseDone:
    ret
ShowPauseMenu ENDP

; ShowGameOverMenu - show winner and post-game options at the footer
; in:  winnerId (active player)
; out: EAX = CMD_NEW_GAME, CMD_MAIN_MENU or CMD_QUIT
; clobbers: eax, ecx, edx, flags
ShowGameOverMenu PROC USES ebx edi, winnerId:DWORD
    call GetTextColor
    movzx edi, al
    invoke PrintAt, ORIGIN_X, footerY, COLOR_TEXT, ADDR clearFooterLine
    invoke DrawPlayerBanner, ORIGIN_X, footerY, winnerId, ADDR winnerLabel
    mov ebx, footerY
    inc ebx
    invoke PrintAt, ORIGIN_X, ebx, COLOR_TEXT, ADDR gameOverPrompt
    mov eax, edi
    call SetTextColor
readGameOverKey:
    call ReadCommand
    cmp eax, CMD_NEW_GAME
    je gameOverDone
    cmp eax, CMD_MAIN_MENU
    je gameOverDone
    cmp eax, CMD_QUIT
    je gameOverDone
    jmp readGameOverKey
gameOverDone:
    ret
ShowGameOverMenu ENDP
