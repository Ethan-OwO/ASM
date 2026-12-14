; Input：讀取按鍵並轉成命令（Phase 5）。
; 只能改變介面選取狀態（游標、模式、牆方向），不得直接修改正式棋局。

; ==================================================
; Procedure : ResetSelection
; 功能      : 依指定玩家目前位置重設選取游標與預設模式
; 輸入      : pGame（唯讀）、playerId、pSel 指向 SelectionState
; 輸出      : 無
; 修改      : EAX、ECX、EDX、旗標，ESI 由 USES 保存
; 副作用    : 將 mode 設為 MODE_MOVE、wallKind 設為 WALL_HORIZONTAL，
;             游標對齊該玩家目前所在列與欄
; 演算法    : 讀取玩家 cellId 後呼叫 IndexToCell 還原行列座標
; ==================================================
ResetSelection PROC USES esi, pGame:PTR GameState, playerId:DWORD, pSel:PTR SelectionState
    LOCAL gridRow:DWORD, gridCol:DWORD

    mov esi, pSel
    mov [esi].SelectionState.mode, MODE_MOVE
    mov [esi].SelectionState.wallKind, WALL_HORIZONTAL
    mov [esi].SelectionState.cursorRow, 0
    mov [esi].SelectionState.cursorCol, 0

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
    mov [esi].SelectionState.cursorRow, eax
    mov eax, gridCol
    mov [esi].SelectionState.cursorCol, eax
resetSelDone:
    ret
ResetSelection ENDP

; ==================================================
; Procedure : ReadCommand
; 功能      : 透過 ReadChar 讀取單次按鍵並對應為標準命令碼
; 輸入      : 無
; 輸出      : EAX = CMD_NONE 或 CMD_UP..CMD_QUIT
; 修改      : EAX、旗標
; 副作用    : 阻塞等待使用者按下一個鍵
; 演算法    : 先檢查 ASCII 字元（不分大小寫），擴充鍵（AL = 0 或 0E0h）則比對掃描碼
; ==================================================
ReadCommand PROC
    call ReadChar
    test al, al
    jz checkScanCode
    cmp al, 0E0h
    je checkScanCode

    ; 英文字母統一轉小寫，避免開啟 CapsLock 時失效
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
    cmp ah, 48h                 ; 上方向鍵
    je cmdUp
    cmp ah, 50h                 ; 下方向鍵
    je cmdDown
    cmp ah, 4Bh                 ; 左方向鍵
    je cmdLeft
    cmp ah, 4Dh                 ; 右方向鍵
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
    ret
ReadCommand ENDP

; ==================================================
; Procedure : UpdateSelection
; 功能      : 依命令在棋格或錨點範圍內更新游標、模式或牆方向
; 輸入      : pSel 指向 SelectionState、command
; 輸出      : EAX = 1 選取狀態已改變（需重畫預覽），0 無變化（撞邊或交由外層處理）
; 修改      : EAX、ECX、EDX、旗標，ESI 由 USES 保存
; 副作用    : 修改 pSel 內容；進入放牆模式時將游標夾限在 0..WALL_ROWS-1/WALL_COLS-1
; 演算法    : 依 mode 決定上限，WASD 移動不跨列；F 切換模式；
;             R 僅在 MODE_WALL 旋轉牆向；Esc 僅在 MODE_WALL 取消回 MODE_MOVE
; ==================================================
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

    ; 決定當前模式的界限（不含上限值）
    mov maxRow, BOARD_ROWS
    mov maxCol, BOARD_COLS
    cmp [esi].SelectionState.mode, MODE_WALL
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
    mov ecx, [esi].SelectionState.cursorRow
    test ecx, ecx
    jz noSelectionChange
    dec ecx
    mov [esi].SelectionState.cursorRow, ecx
    mov eax, 1
    ret

moveCursorDown:
    mov ecx, [esi].SelectionState.cursorRow
    inc ecx
    cmp ecx, maxRow
    jae noSelectionChange
    mov [esi].SelectionState.cursorRow, ecx
    mov eax, 1
    ret

moveCursorLeft:
    mov ecx, [esi].SelectionState.cursorCol
    test ecx, ecx
    jz noSelectionChange
    dec ecx
    mov [esi].SelectionState.cursorCol, ecx
    mov eax, 1
    ret

moveCursorRight:
    mov ecx, [esi].SelectionState.cursorCol
    inc ecx
    cmp ecx, maxCol
    jae noSelectionChange
    mov [esi].SelectionState.cursorCol, ecx
    mov eax, 1
    ret

handleToggleMode:
    cmp [esi].SelectionState.mode, MODE_MOVE
    je switchToWall
    mov [esi].SelectionState.mode, MODE_MOVE
    mov eax, 1
    ret

switchToWall:
    mov [esi].SelectionState.mode, MODE_WALL
    ; 棋格 0..8 轉錨點 0..7：若原游標在最末列或最末欄，內縮至合法錨點上限
    cmp [esi].SelectionState.cursorRow, WALL_ROWS
    jb clampWallCol
    mov [esi].SelectionState.cursorRow, WALL_ROWS - 1
clampWallCol:
    cmp [esi].SelectionState.cursorCol, WALL_COLS
    jb toggleWallDone
    mov [esi].SelectionState.cursorCol, WALL_COLS - 1
toggleWallDone:
    mov eax, 1
    ret

handleRotateWall:
    cmp [esi].SelectionState.mode, MODE_WALL
    jne noSelectionChange
    cmp [esi].SelectionState.wallKind, WALL_HORIZONTAL
    je setVerticalWall
    mov [esi].SelectionState.wallKind, WALL_HORIZONTAL
    mov eax, 1
    ret
setVerticalWall:
    mov [esi].SelectionState.wallKind, WALL_VERTICAL
    mov eax, 1
    ret

handleCancelMode:
    ; 放牆模式下按 Esc 取消放牆並退回移動模式；移動模式下回傳 0 交由主迴圈觸發暫停
    cmp [esi].SelectionState.mode, MODE_WALL
    jne noSelectionChange
    mov [esi].SelectionState.mode, MODE_MOVE
    mov eax, 1
    ret

noSelectionChange:
    xor eax, eax
    ret
UpdateSelection ENDP