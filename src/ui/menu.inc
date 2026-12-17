; Menu: start screen. Returns the chosen mode only; does not set up the game.
.data
    ; CROSSGRID in a 5 x 5 pixel font. Each '#' becomes a block of coloured blank
    ; cells, so the title never depends on the console font or code page.
    titleArt        BYTE ".####.####...###...####..####..####.####..#####.####."
    titleArt1       BYTE "#.....#...#.#...#.#.....#.....#.....#...#...#...#...#"
    titleArt2       BYTE "#.....####..#...#..###...###..#..##.####....#...#...#"
    titleArt3       BYTE "#.....#..#..#...#.....#.....#.#...#.#..#....#...#...#"
    titleArt4       BYTE ".####.#...#..###..####..####...####.#...#.#####.####."
    IF (SIZEOF titleArt NE TITLE_COLS) OR (SIZEOF titleArt1 NE TITLE_COLS) OR (SIZEOF titleArt2 NE TITLE_COLS) OR (SIZEOF titleArt3 NE TITLE_COLS) OR (SIZEOF titleArt4 NE TITLE_COLS)
        .ERR <Every title row must be TITLE_COLS wide>
    ENDIF
    ; top to bottom: white fading to light cyan (cyan is the board's groove colour)
    titleInk        DWORD white * 16, white * 16, white * 16, lightCyan * 16, lightCyan * 16

    menuTagline     BYTE "Block their path.  Race to the far side.",0
    menuHint        BYTE "W/S or Up/Down  choose    Enter  start    1-3  shortcut    Q  quit",0
    menuMarker      BYTE ">",0
    menuKey1        BYTE " 1 ",0
    menuKey2        BYTE " 2 ",0
    menuKey3        BYTE " 3 ",0
    menuKeyQ        BYTE " Q ",0
    menuLocal2      BYTE "Local 2P",0
    menuLocal4      BYTE "Local 4P",0
    menuOnline      BYTE "Online",0
    menuQuit        BYTE "Quit",0
    menuLocal2Desc  BYTE "two players, one keyboard",0
    menuLocal4Desc  BYTE "four players, one keyboard",0
    menuOnlineDesc  BYTE "2 or 4 players over the network",0
    menuQuitDesc    BYTE "close the game",0
    ; one entry per option, in screen order
    menuKeyText     DWORD OFFSET menuKey1, OFFSET menuKey2, OFFSET menuKey3, OFFSET menuKeyQ
    menuLabelText   DWORD OFFSET menuLocal2, OFFSET menuLocal4, OFFSET menuOnline, OFFSET menuQuit
    menuDescText    DWORD OFFSET menuLocal2Desc, OFFSET menuLocal4Desc, OFFSET menuOnlineDesc, OFFSET menuQuitDesc
    ; Quit sits one row apart from the game modes
    menuItemRow     DWORD MENU_ITEM_ROW, MENU_ITEM_ROW + 2, MENU_ITEM_ROW + 4, MENU_ITEM_ROW + 7
    menuItemMode    DWORD MODE_LOCAL_2P, MODE_LOCAL_4P, MODE_ONLINE, MODE_QUIT
    menuChipInk     DWORD COLOR_P1 * 16, COLOR_P2 * 16, COLOR_P3 * 16, COLOR_P4 * 16
    ; highlighted option; kept between visits so M returns to the last mode
    menuChoice      DWORD 0

    pauseTitle      BYTE "GAME PAUSED",0
    pausePrompt     BYTE "N  New game    M  Main menu    Q  Quit    Esc  Resume",0
    gameOverPrompt  BYTE "N  New game    M  Main menu    Q  Quit",0
    ; online: no new game (it would need every player to agree), M leaves the room
    pauseOnline     BYTE "M  Leave match    Q  Quit    Esc  Resume",0
    gameOverOnline  BYTE "M  Main menu    Q  Quit",0

.code
; CenterOffset - where a span starts when centred in a range
; in:  total, span
; out: EAX = (total - span) / 2, or 0 if the span does not fit
; clobbers: eax, flags
CenterOffset PROC, total:DWORD, span:DWORD
    mov eax, total
    sub eax, span
    jbe spanTooWide             ; unsigned: also catches span > total
    shr eax, 1
    ret
spanTooWide:
    xor eax, eax
    ret
CenterOffset ENDP

; DrawTitleArt - paint the pixel title, one row colour per pixel row
; in:  screenX, screenY (top-left corner), pixelW (columns per pixel)
; out: none
; clobbers: eax, ecx, edx, flags
DrawTitleArt PROC USES ebx esi edi, screenX:DWORD, screenY:DWORD, pixelW:DWORD
    mov esi, OFFSET titleArt    ; the five rows are stored back to back
    xor ebx, ebx
titleRow:
    xor edi, edi
titlePixel:
    cmp BYTE PTR [esi], '#'
    jne nextTitlePixel
    mov eax, edi
    imul eax, pixelW
    add eax, screenX
    mov edx, screenY
    add edx, ebx
    invoke PaintBlock, eax, edx, pixelW, 1, titleInk[ebx*TYPE DWORD], ' '
nextTitlePixel:
    inc esi
    inc edi
    cmp edi, TITLE_COLS
    jb titlePixel
    inc ebx
    cmp ebx, TITLE_ROWS
    jb titleRow
    ret
DrawTitleArt ENDP

; DrawMainMenu - compose the start screen centred in the visible part of the frame
; in:  menuChoice (highlighted option), viewWidth, viewHeight
; out: none (call PresentFrame to show it)
; clobbers: eax, ecx, edx, flags
DrawMainMenu PROC USES ebx esi edi
    LOCAL areaW:DWORD, areaH:DWORD, blockTop:DWORD, blockLeft:DWORD, pixelW:DWORD
    LOCAL keyInk:DWORD, labelInk:DWORD, descInk:DWORD

    call ClearBackBuffer
    ; centre in the window, but never past the frame (a larger window shows margins)
    mov eax, viewWidth
    cmp eax, BUFFER_WIDTH
    jbe areaWidthKnown
    mov eax, BUFFER_WIDTH
areaWidthKnown:
    mov areaW, eax
    mov eax, viewHeight
    cmp eax, BUFFER_HEIGHT
    jbe areaHeightKnown
    mov eax, BUFFER_HEIGHT
areaHeightKnown:
    mov areaH, eax
    invoke CenterOffset, areaH, MENU_BLOCK_H
    mov blockTop, eax

    ; a full-size window gets square pixels; a compact one keeps 1 column per pixel
    mov pixelW, 1
    cmp areaW, TITLE_COLS * TITLE_BIG_PIXEL
    jb pixelSizeKnown
    mov pixelW, TITLE_BIG_PIXEL
pixelSizeKnown:
    mov eax, pixelW
    imul eax, TITLE_COLS
    invoke CenterOffset, areaW, eax
    invoke DrawTitleArt, eax, blockTop, pixelW

    invoke CenterOffset, areaW, SIZEOF menuTagline - 1
    mov edx, blockTop
    add edx, MENU_TAG_ROW
    invoke PrintAt, eax, edx, COLOR_MUTED, ADDR menuTagline

    ; divider with the four player colours in the middle
    invoke CenterOffset, areaW, MENU_ITEM_W
    mov blockLeft, eax
    mov ebx, blockTop
    add ebx, MENU_RULE_ROW
    invoke PaintBlock, blockLeft, ebx, MENU_ITEM_W, 1, COLOR_MUTED, '-'
    mov edi, blockLeft
    add edi, (MENU_ITEM_W - MENU_CHIP_GROUP_W) / 2 - 1
    invoke PaintBlock, edi, ebx, MENU_CHIP_GROUP_W + 2, 1, COLOR_TEXT, ' '
    inc edi
    xor esi, esi
nextChip:
    invoke PaintBlock, edi, ebx, 2, 1, menuChipInk[esi*TYPE DWORD], ' '
    add edi, 4
    inc esi
    cmp esi, MAX_PLAYERS
    jb nextChip

    xor esi, esi
nextItem:
    mov ebx, blockTop
    add ebx, menuItemRow[esi*TYPE DWORD]
    mov keyInk, COLOR_KEYCAP
    mov labelInk, COLOR_LABEL
    mov descInk, COLOR_MUTED
    cmp esi, menuChoice
    jne itemInkReady
    ; the highlighted option is a full-width bar with a marker
    mov keyInk, COLOR_KEYCAP_ON
    mov labelInk, COLOR_MENU_BAR
    mov descInk, COLOR_MENU_BAR
    invoke PaintBlock, blockLeft, ebx, MENU_ITEM_W, 1, COLOR_MENU_BAR, ' '
    mov eax, blockLeft
    inc eax
    invoke PrintAt, eax, ebx, COLOR_MENU_BAR, ADDR menuMarker
itemInkReady:
    mov edi, blockLeft
    add edi, MENU_KEY_X
    invoke PrintAt, edi, ebx, keyInk, menuKeyText[esi*TYPE DWORD]
    mov edi, blockLeft
    add edi, MENU_LABEL_X
    invoke PrintAt, edi, ebx, labelInk, menuLabelText[esi*TYPE DWORD]
    mov edi, blockLeft
    add edi, MENU_DESC_X
    invoke PrintAt, edi, ebx, descInk, menuDescText[esi*TYPE DWORD]
    inc esi
    cmp esi, MENU_ITEM_COUNT
    jb nextItem

    invoke CenterOffset, areaW, SIZEOF menuHint - 1
    mov edx, blockTop
    add edx, MENU_HINT_ROW
    invoke PrintAt, eax, edx, COLOR_MUTED, ADDR menuHint
    ret
DrawMainMenu ENDP

; ShowMainMenu - draw the main menu and wait for a choice
; in:  none
; out: EAX = MODE_LOCAL_2P, MODE_LOCAL_4P, MODE_ONLINE or MODE_QUIT
; clobbers: eax, ecx, edx, flags
ShowMainMenu PROC USES ebx esi
    call RefreshLayout
drawMenu:
    call DrawMainMenu
    call PresentFrame
readMenuKey:
    call ReadKeyEvent
    cmp eax, CMD_INPUT_ERROR
    je pickQuit
    mov ebx, eax
    call RefreshLayout
    mov esi, eax                ; 1 = window changed, redraw even if the key does nothing
    ; digits pick an option directly
    mov eax, ebx
    cmp al, '1'
    jb menuCommand
    cmp al, '3'
    ja menuCommand
    movzx eax, al
    sub eax, '1'
    mov menuChoice, eax
    jmp pickChoice
menuCommand:
    invoke CommandFromKey, ebx
    cmp eax, CMD_UP
    je choiceUp
    cmp eax, CMD_DOWN
    je choiceDown
    cmp eax, CMD_CONFIRM
    je pickChoice
    cmp eax, CMD_QUIT
    je pickQuit
    cmp eax, CMD_CANCEL         ; Esc
    je pickQuit
    test esi, esi
    jnz drawMenu
    jmp readMenuKey
choiceUp:
    ; wrap around at both ends
    mov eax, menuChoice
    test eax, eax
    jnz choiceUpDone
    mov eax, MENU_ITEM_COUNT
choiceUpDone:
    dec eax
    mov menuChoice, eax
    jmp drawMenu
choiceDown:
    mov eax, menuChoice
    inc eax
    cmp eax, MENU_ITEM_COUNT
    jb choiceDownDone
    xor eax, eax
choiceDownDone:
    mov menuChoice, eax
    jmp drawMenu
pickChoice:
    mov eax, menuChoice
    mov eax, menuItemMode[eax*TYPE DWORD]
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
