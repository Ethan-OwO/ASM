; Input: keys -> GameAction (Phase 5).
; May change UI selection state only (cursor, mode, wall kind), never the real game.
;
; ReadLocalAction is the local action source:
;   GetNextAction in match.inc calls it for SOURCE_LOCAL seats;
;   the online version calls ReadRemoteAction there instead, producing the same GameAction.

; ResetSelection - reset cursor to the player's cell in move mode
; in:  pGame (read only), playerId, pSel (SelectionState)
; out: none
; clobbers: eax, ecx, edx, flags
ResetSelection PROC USES esi, pGame:PTR GameState, playerId:DWORD, pSel:PTR SelectionState
    LOCAL gridRow:DWORD, gridCol:DWORD

    mov esi, pSel
    mov [esi].SelectionState.selMode, SEL_MOVE
    mov [esi].SelectionState.selWall, WALL_HORIZONTAL
    mov [esi].SelectionState.selRow, 0
    mov [esi].SelectionState.selCol, 0

    cmp playerId, MAX_PLAYERS
    jae resetSelDone
    mov edx, pGame
    lea ecx, [edx].GameState.players
    mov eax, playerId
    imul eax, eax, SIZEOF PlayerState
    mov edx, [ecx+eax].PlayerState.cellId
    invoke IndexToCell, edx, ADDR gridRow, ADDR gridCol
    test eax, eax
    jz resetSelDone
    mov eax, gridRow
    mov [esi].SelectionState.selRow, eax
    mov eax, gridCol
    mov [esi].SelectionState.selCol, eax
resetSelDone:
    ret
ResetSelection ENDP

; ReadKeyEvent - wait for the next key press; keys typed meanwhile stay queued
; in:  none
; out: AL = ASCII, AH = scan code, EAX = 0 on resize or -1 on error
; clobbers: eax, ecx, edx, flags
ReadKeyEvent PROC
    LOCAL rec:INPUT_RECORD, count:DWORD
    ; Irvine ReadChar flushes the input buffer on every poll, so a key that arrives
    ; during a poll is lost. ReadConsoleInput takes one event at a time instead.
nextEvent:
    invoke ReadConsoleInput, inputHandle, ADDR rec, 1, ADDR count
    test eax, eax
    jz noKeyEvent
    cmp count, 0
    je nextEvent
    cmp rec.EventType, WINDOW_BUFFER_SIZE_EVENT
    je resizeEvent
    cmp rec.EventType, KEY_EVENT
    jne nextEvent
    cmp rec.Event.bKeyDown, 0
    je nextEvent
    ; Shift, Ctrl, Alt (VK 10h-12h) and Caps Lock (VK 14h) alone are not keys
    movzx eax, rec.Event.wVirtualKeyCode
    cmp eax, 10h
    jb keyEventReady
    cmp eax, 12h
    jbe nextEvent
    cmp eax, 14h
    je nextEvent
keyEventReady:
    mov al, rec.Event.uChar.AsciiChar
    mov ah, BYTE PTR rec.Event.wVirtualScanCode
    ret
resizeEvent:
    xor eax, eax
    ret
noKeyEvent:
    mov eax, CMD_INPUT_ERROR
    ret
ReadKeyEvent ENDP

; ReadCommand - read one key via ReadKeyEvent and map it to a CMD_* code
; in:  none
; out: EAX = CMD_NONE, CMD_UP..CMD_QUIT or CMD_INPUT_ERROR
; clobbers: eax, ecx, edx, flags
ReadCommand PROC
    call ReadKeyEvent
    cmp eax, CMD_INPUT_ERROR
    je commandDone
    test al, al
    jz checkScanCode
    cmp al, 0E0h
    je checkScanCode

    ; fold uppercase ASCII letters to lowercase
    cmp al, 'A'
    jb checkAsciiKey
    cmp al, 'Z'
    ja checkAsciiKey
    add al, 'a' - 'A'

checkAsciiKey:
    cmp al, 'w'
    je cmdUp
    cmp al, 's'
    je cmdDown
    cmp al, 'a'
    je cmdLeft
    cmp al, 'd'
    je cmdRight
    cmp al, 0Dh                 ; Enter
    je cmdConfirm
    cmp al, 'f'
    je cmdToggleWall
    cmp al, 'r'
    je cmdRotateWall
    cmp al, 1Bh                 ; Esc
    je cmdCancel
    cmp al, 'n'
    je cmdNewGame
    cmp al, 'm'
    je cmdMainMenu
    cmp al, 'q'
    je cmdQuit
    jmp cmdNone

checkScanCode:
    cmp ah, 48h                 ; Up arrow
    je cmdUp
    cmp ah, 50h                 ; Down arrow
    je cmdDown
    cmp ah, 4Bh                 ; Left arrow
    je cmdLeft
    cmp ah, 4Dh                 ; Right arrow
    je cmdRight

cmdNone:
    mov eax, CMD_NONE
    ret
cmdUp:
    mov eax, CMD_UP
    ret
cmdDown:
    mov eax, CMD_DOWN
    ret
cmdLeft:
    mov eax, CMD_LEFT
    ret
cmdRight:
    mov eax, CMD_RIGHT
    ret
cmdConfirm:
    mov eax, CMD_CONFIRM
    ret
cmdToggleWall:
    mov eax, CMD_TOGGLE_WALL
    ret
cmdRotateWall:
    mov eax, CMD_ROTATE_WALL
    ret
cmdCancel:
    mov eax, CMD_CANCEL
    ret
cmdNewGame:
    mov eax, CMD_NEW_GAME
    ret
cmdMainMenu:
    mov eax, CMD_MAIN_MENU
    ret
cmdQuit:
    mov eax, CMD_QUIT
commandDone:
    ret
ReadCommand ENDP

; UpdateSelection - update cursor, mode or wall orientation for a command
; in:  pSel (SelectionState), command (CMD_*)
; out: EAX = 1 selection changed (needs redraw), 0 unchanged
; clobbers: eax, ecx, edx, flags
UpdateSelection PROC USES esi, pSel:PTR SelectionState, command:DWORD
    LOCAL maxRow:DWORD, maxCol:DWORD

    mov esi, pSel
    mov eax, command

    cmp eax, CMD_TOGGLE_WALL
    je handleToggleMode
    cmp eax, CMD_ROTATE_WALL
    je handleRotateWall
    cmp eax, CMD_CANCEL
    je handleCancelMode

    mov maxRow, BOARD_ROWS
    mov maxCol, BOARD_COLS
    cmp [esi].SelectionState.selMode, SEL_WALL
    jne checkMoveCommand
    mov maxRow, WALL_ROWS
    mov maxCol, WALL_COLS

checkMoveCommand:
    cmp eax, CMD_UP
    je moveCursorUp
    cmp eax, CMD_DOWN
    je moveCursorDown
    cmp eax, CMD_LEFT
    je moveCursorLeft
    cmp eax, CMD_RIGHT
    je moveCursorRight
    jmp noSelectionChange

moveCursorUp:
    mov ecx, [esi].SelectionState.selRow
    test ecx, ecx
    jz noSelectionChange
    dec ecx
    mov [esi].SelectionState.selRow, ecx
    mov eax, 1
    ret

moveCursorDown:
    mov ecx, [esi].SelectionState.selRow
    inc ecx
    cmp ecx, maxRow
    jae noSelectionChange
    mov [esi].SelectionState.selRow, ecx
    mov eax, 1
    ret

moveCursorLeft:
    mov ecx, [esi].SelectionState.selCol
    test ecx, ecx
    jz noSelectionChange
    dec ecx
    mov [esi].SelectionState.selCol, ecx
    mov eax, 1
    ret

moveCursorRight:
    mov ecx, [esi].SelectionState.selCol
    inc ecx
    cmp ecx, maxCol
    jae noSelectionChange
    mov [esi].SelectionState.selCol, ecx
    mov eax, 1
    ret

handleToggleMode:
    cmp [esi].SelectionState.selMode, SEL_MOVE
    je switchToWall
    mov [esi].SelectionState.selMode, SEL_MOVE
    mov eax, 1
    ret

switchToWall:
    mov [esi].SelectionState.selMode, SEL_WALL
    ; clamp cell 0..8 into wall anchor 0..7 when entering wall mode
    cmp [esi].SelectionState.selRow, WALL_ROWS
    jb clampWallCol
    mov [esi].SelectionState.selRow, WALL_ROWS - 1
clampWallCol:
    cmp [esi].SelectionState.selCol, WALL_COLS
    jb toggleWallDone
    mov [esi].SelectionState.selCol, WALL_COLS - 1
toggleWallDone:
    mov eax, 1
    ret

handleRotateWall:
    cmp [esi].SelectionState.selMode, SEL_WALL
    jne noSelectionChange
    cmp [esi].SelectionState.selWall, WALL_HORIZONTAL
    je setVerticalWall
    mov [esi].SelectionState.selWall, WALL_HORIZONTAL
    mov eax, 1
    ret
setVerticalWall:
    mov [esi].SelectionState.selWall, WALL_VERTICAL
    mov eax, 1
    ret

handleCancelMode:
    ; Esc in wall mode returns to move mode; in move mode it is handled by ReadLocalAction
    cmp [esi].SelectionState.selMode, SEL_WALL
    jne noSelectionChange
    mov [esi].SelectionState.selMode, SEL_MOVE
    mov eax, 1
    ret

noSelectionChange:
    xor eax, eax
    ret
UpdateSelection ENDP

; ReadLocalAction - let the current player pick an action with the keyboard
; in:  pGame (read only), pAction (rejected action or ACTION_NONE), errCode
; out: none; fills pAction
; clobbers: eax, ecx, edx, flags
ReadLocalAction PROC USES ebx esi edi, pGame:PTR GameState, pAction:PTR GameAction, errCode:DWORD
    LOCAL sel:SelectionState

    mov esi, pGame
    mov edi, pAction
    mov ecx, [esi].GameState.currentPlayer
    invoke ResetSelection, esi, ecx, ADDR sel

    cmp errCode, RESULT_OK
    jne retryAction
    invoke PrepareTurn, esi
    jmp redrawSelection
retryAction:
    ; a rejected wall reopens wall mode on the same anchor and orientation
    cmp [edi].GameAction.actKind, ACTION_WALL
    jne redrawSelection
    invoke IsInsideAnchor, [edi].GameAction.actRow, [edi].GameAction.actCol
    test eax, eax
    jz redrawSelection
    mov sel.selMode, SEL_WALL
    mov eax, [edi].GameAction.actRow
    mov sel.selRow, eax
    mov eax, [edi].GameAction.actCol
    mov sel.selCol, eax
    mov eax, [edi].GameAction.actWall
    mov sel.selWall, eax
redrawSelection:
    invoke DrawBoardSelection, esi, ADDR sel, errCode
    call PresentFrame

readActionLoop:
    call ReadCommand
    cmp eax, CMD_INPUT_ERROR
    je exitAppSelection
    mov ebx, eax
    call IsBoardVisible
    test eax, eax
    jz boardHidden
    ; Drop the first key after shrinking below the minimum, even Esc.
    call RefreshLayout
    cmp layoutReady, 0
    je redrawSelection
    cmp ebx, CMD_CONFIRM
    je confirmSelection
    invoke UpdateSelection, ADDR sel, ebx
    test eax, eax
    jnz selectionChanged
    cmp ebx, CMD_CANCEL
    je pauseSelection
    cmp frameValid, 0
    je redrawSelection
    jmp readActionLoop

boardHidden:
    cmp ebx, CMD_CANCEL
    je quitSelection
    call RefreshLayout
    test eax, eax
    jnz redrawSelection
    jmp readActionLoop

pauseSelection:
    invoke ShowMatchMenu, esi, ADDR sel
    cmp eax, CMD_NEW_GAME
    je newGameSelection
    cmp eax, CMD_MAIN_MENU
    je quitSelection
    cmp eax, CMD_QUIT
    je exitAppSelection
selectionChanged:
    mov errCode, RESULT_OK
    jmp redrawSelection

confirmSelection:
    cmp sel.selMode, SEL_WALL
    je confirmWall
    invoke CellToIndex, sel.selRow, sel.selCol
    mov [edi].GameAction.actKind, ACTION_MOVE
    mov [edi].GameAction.actCell, eax
    ret

confirmWall:
    mov [edi].GameAction.actKind, ACTION_WALL
    mov eax, sel.selRow
    mov [edi].GameAction.actRow, eax
    mov eax, sel.selCol
    mov [edi].GameAction.actCol, eax
    mov eax, sel.selWall
    mov [edi].GameAction.actWall, eax
    ret

newGameSelection:
    mov [edi].GameAction.actKind, ACTION_NEW_GAME
    ret

quitSelection:
    mov [edi].GameAction.actKind, ACTION_QUIT
    ret

exitAppSelection:
    mov [edi].GameAction.actKind, ACTION_EXIT_APP
    ret
ReadLocalAction ENDP
