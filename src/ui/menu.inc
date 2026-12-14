; Menu: start screen. Returns the chosen mode only; does not set up the game.
; 4P and online are listed but marked "not yet"; their keys do nothing.
.data
    menuTitle       BYTE "CROSSGRID",0
    menuLocal2      BYTE "1   Local  2P",0
    menuLocal4      BYTE "2   Local  4P      (not yet)",0
    menuOnline      BYTE "3   Online         (not yet)",0
    menuQuit        BYTE "Q   Quit",0

.code
; ShowMainMenu - draw the main menu and wait for a choice
; in:  none
; out: EAX = MODE_LOCAL_2P or MODE_QUIT
; clobbers: eax, ecx, edx, flags
ShowMainMenu PROC
    ; only enabled options are accepted; "2" and "3" are ignored until 4P / online exist
    mov eax, COLOR_TEXT
    call SetTextColor
    call Clrscr
    invoke PrintAt, MENU_X, MENU_Y, COLOR_TITLE, ADDR menuTitle
    invoke PrintAt, MENU_X, MENU_Y + 2, COLOR_TEXT, ADDR menuLocal2
    invoke PrintAt, MENU_X, MENU_Y + 3, COLOR_MUTED, ADDR menuLocal4
    invoke PrintAt, MENU_X, MENU_Y + 4, COLOR_MUTED, ADDR menuOnline
    invoke PrintAt, MENU_X, MENU_Y + 6, COLOR_TEXT, ADDR menuQuit
readMenuKey:
    call ReadChar
    cmp al, '1'
    je pickLocal2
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
pickQuit:
    mov eax, COLOR_TEXT
    call SetTextColor
    call Clrscr
    mov eax, MODE_QUIT
    ret
ShowMainMenu ENDP
