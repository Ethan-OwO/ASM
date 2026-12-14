; Phase 2 只畫一次棋局。版面狀態由 Renderer 管理，規則不讀取這些欄位。
.data
    tileWidth       DWORD TILE_W
    tileHeight      DWORD TILE_H
    panelX          DWORD ?
    footerY         DWORD ?
    boardTitle      BYTE "CROSSGRID",0
    previewTitle    BYTE "PHASE 2   /   LOCAL 2P PREVIEW",0
    playerOneTag    BYTE "P1",0
    playerTwoTag    BYTE "P2",0
    redTitle        BYTE "P1   RED    /  GOAL ROW ",0
    blueTitle       BYTE "P2   BLUE   /  GOAL ROW ",0
    redTurn         BYTE "TURN   >  P1  RED",0
    blueTurn        BYTE "TURN   >  P2  BLUE",0
    stockLabel      BYTE "     Walls  ",0
    fixedLabel      BYTE ".    Anchor    == ||  Fixed",0
    validLabel      BYTE "[ ]  Move      --  Valid wall",0
    invalidLabel    BYTE "!!   Invalid wall preview",0
    keysTitle       BYTE "CONTROLS   /   NOT ACTIVE",0
    moveKeys        BYTE "WASD  Select    Enter  Confirm",0
    wallKeys        BYTE "F     Wall      R      Rotate",0
    cancelKeys      BYTE "Esc   Cancel / Pause",0
    noViewText      BYTE "Console too small or unavailable. Enlarge and restart.",0

.code
; ==================================================
; Procedure : ChooseLayout
; 功能      : 依可見視窗選用主配置或小視窗配置
; 輸入      : 無
; 輸出      : EAX = 1 已選定，0 無法查詢或視窗太小
; 修改      : EAX、ECX、EDX、旗標，EBX、ESI、EDI 由 USES 保存
; 副作用    : 設定 Renderer 的棋格尺寸、側欄及底部輸出位置
; 演算法    : srWindow 含兩端，寬高須加一。捲動緩衝區可能大於可見範圍。
; ==================================================
ChooseLayout PROC USES ebx esi edi
    LOCAL info:CONSOLE_SCREEN_BUFFER_INFO

    invoke GetStdHandle, STD_OUTPUT_HANDLE
    mov ebx, eax
    invoke GetConsoleScreenBufferInfo, ebx, ADDR info
    test eax, eax
    jz layoutFailed
    movzx esi, info.srWindow.Right
    movzx eax, info.srWindow.Left
    sub esi, eax
    inc esi
    movzx edi, info.srWindow.Bottom
    movzx eax, info.srWindow.Top
    sub edi, eax
    inc edi

    ; Gotoxy 使用 DL、DH。保留側欄及測試輸出空間，避免最末字元捲屏。
    cmp esi, 255
    jbe checkViewHeight
    mov esi, 255
checkViewHeight:
    cmp edi, 255
    jbe checkMainView
    mov edi, 255
checkMainView:
    cmp esi, FOOTER_W
    jb layoutFailed
    cmp edi, ORIGIN_Y + PANEL_H + FOOTER_H
    jb layoutFailed
    cmp esi, ORIGIN_X + BOARD_W + PANEL_GAP + PANEL_W
    jb checkSmallView
    cmp edi, ORIGIN_Y + BOARD_H + FOOTER_H
    jb checkSmallView
    mov tileWidth, TILE_W
    mov tileHeight, TILE_H
    mov panelX, ORIGIN_X + BOARD_W + PANEL_GAP
    mov eax, BOARD_H
    jmp selectFooter
checkSmallView:
    cmp esi, ORIGIN_X + SMALL_BOARD_W + PANEL_GAP + PANEL_W
    jb layoutFailed
    cmp edi, ORIGIN_Y + SMALL_BOARD_H + FOOTER_H
    jb layoutFailed
    mov tileWidth, SMALL_TILE_W
    mov tileHeight, SMALL_TILE_H
    mov panelX, ORIGIN_X + SMALL_BOARD_W + PANEL_GAP
    mov eax, SMALL_BOARD_H
selectFooter:
    cmp eax, PANEL_H
    jae gotViewHeight
    mov eax, PANEL_H
gotViewHeight:
    add eax, ORIGIN_Y + 1
    mov footerY, eax
    mov eax, 1
    ret
layoutFailed:
    xor eax, eax
    ret
ChooseLayout ENDP

; ==================================================
; Procedure : GridToScreen
; 功能      : 將有效棋格換成左上角字元座標，所有繪圖共用此公式
; 輸入      : gridRow、gridCol，均由呼叫端確認在界內
; 輸出      : EAX = x，EDX = y
; 修改      : EAX、EDX、旗標
; 副作用    : 無
; 演算法    : 原點加上欄號與列號分別乘以水平及垂直間距
; ==================================================
GridToScreen PROC, gridRow:DWORD, gridCol:DWORD
    mov eax, tileWidth
    add eax, GAP_W
    imul eax, gridCol
    add eax, ORIGIN_X
    mov edx, tileHeight
    add edx, GAP_H
    imul edx, gridRow
    add edx, ORIGIN_Y
    ret
GridToScreen ENDP

; 只有輸出時才縮成 Irvine32 的位元組座標。下列輸出輔助程序可修改 EAX、ECX、EDX、旗標。
PositionAt PROC, screenX:DWORD, screenY:DWORD
    mov dl, BYTE PTR screenX
    mov dh, BYTE PTR screenY
    call Gotoxy
    ret
PositionAt ENDP

PrintAt PROC, screenX:DWORD, screenY:DWORD, ink:DWORD, pText:PTR BYTE
    invoke PositionAt, screenX, screenY
    mov eax, ink
    call SetTextColor
    mov edx, pText
    call WriteString
    ret
PrintAt ENDP

; ==================================================
; Procedure : PaintBlock
; 功能      : 用相同字元和顏色畫一塊棋格或正式牆
; 輸入      : 左上角、寬高、顏色及 ASCII 字元
; 輸出      : 無
; 修改      : EAX、ECX、EDX、旗標，ESI、EDI 由 USES 保存
; 副作用    : 寫入 Console，方向旗標清零
; 演算法    : 最長一行等於水平牆長度。先填好字串，每行只輸出一次。
; ==================================================
PaintBlock PROC USES esi edi, screenX:DWORD, screenY:DWORD, spanX:DWORD, spanY:DWORD, ink:DWORD, glyph:DWORD
    LOCAL stripe[2 * TILE_W + GAP_W + 1]:BYTE

    mov ecx, spanX
    cmp ecx, SIZEOF stripe - 1
    ja blockDone
    lea edi, stripe
    mov eax, glyph
    cld
    rep stosb
    mov BYTE PTR [edi], 0
    mov eax, ink
    call SetTextColor
    xor esi, esi
paintStripe:
    cmp esi, spanY
    jae blockDone
    mov eax, screenY
    add eax, esi
    invoke PositionAt, screenX, eax
    lea edx, stripe
    call WriteString
    inc esi
    jmp paintStripe
blockDone:
    ret
PaintBlock ENDP

; 顯示從 0 起算的欄號。僅寫入 Console，修改 EAX、ECX、EDX、旗標。
DrawColumnLabels PROC USES esi
    mov eax, COLOR_TEXT
    call SetTextColor
    xor esi, esi
nextColumnLabel:
    invoke GridToScreen, 0, esi
    mov ecx, tileWidth
    shr ecx, 1
    add eax, ecx
    dec eax
    invoke PositionAt, eax, ORIGIN_Y - 1
    mov eax, esi
    call WriteDec
    inc esi
    cmp esi, BOARD_COLS
    jb nextColumnLabel
    ret
DrawColumnLabels ENDP

; ==================================================
; Procedure : DrawBoardRow
; 功能      : 繪製列標、整排底色與內部交點
; 輸入      : gridRow 是有效列號
; 輸出      : 無
; 修改      : EAX、ECX、EDX、旗標，EBX、ESI、EDI 由 USES 保存
; 副作用    : 寫入 Console
; 演算法    : 上下兩排套用起始方底色，右緣和下緣不畫交點
; ==================================================
DrawBoardRow PROC USES ebx esi edi, gridRow:DWORD
    LOCAL tileInk:DWORD

    mov tileInk, COLOR_TILE
    cmp gridRow, P1_START_ROW
    jne checkBottomRow
    mov tileInk, COLOR_TOP
checkBottomRow:
    cmp gridRow, P2_START_ROW
    jne drawRowLabel
    mov tileInk, COLOR_BOTTOM
drawRowLabel:
    invoke GridToScreen, gridRow, 0
    mov ecx, tileHeight
    shr ecx, 1
    add edx, ecx
    invoke PositionAt, ORIGIN_X - 3, edx
    mov eax, COLOR_TEXT
    call SetTextColor
    mov eax, gridRow
    call WriteDec

    xor esi, esi
drawNextCell:
    invoke GridToScreen, gridRow, esi
    mov ebx, eax
    mov edi, edx
    invoke PaintBlock, ebx, edi, tileWidth, tileHeight, tileInk, ' '
    cmp gridRow, WALL_ROWS
    jae advanceColumn
    cmp esi, WALL_COLS
    jae advanceColumn
    add ebx, tileWidth
    add edi, tileHeight
    invoke PositionAt, ebx, edi
    mov eax, COLOR_MUTED
    call SetTextColor
    mov al, '.'
    call WriteChar
advanceColumn:
    inc esi
    cmp esi, BOARD_COLS
    jb drawNextCell
    ret
DrawBoardRow ENDP

; ==================================================
; Procedure : DrawPlayers
; 功能      : 將棋子代號置中，顏色隨玩家移動
; 輸入      : pGame，唯讀
; 輸出      : 無
; 修改      : EAX、ECX、EDX、旗標，ESI、EDI 由 USES 保存
; 副作用    : 只畫有效格號的棋子
; 演算法    : 從正式格號還原列欄，中心預留兩個字元給代號
; ==================================================
DrawPlayers PROC USES esi edi, pGame:PTR GameState
    LOCAL gridRow:DWORD, gridCol:DWORD

    mov edi, pGame
    lea edi, [edi].GameState.players
    xor esi, esi
drawPawn:
    invoke IndexToCell, [edi].PlayerState.cellId, ADDR gridRow, ADDR gridCol
    test eax, eax
    jz nextPawn
    invoke GridToScreen, gridRow, gridCol
    mov ecx, tileWidth
    shr ecx, 1
    add eax, ecx
    dec eax
    mov ecx, tileHeight
    shr ecx, 1
    add edx, ecx
    cmp esi, PLAYER_ONE
    jne drawBluePawn
    invoke PrintAt, eax, edx, COLOR_TOP, ADDR playerOneTag
    jmp nextPawn
drawBluePawn:
    invoke PrintAt, eax, edx, COLOR_BOTTOM, ADDR playerTwoTag
nextPawn:
    add edi, SIZEOF PlayerState
    inc esi
    mov eax, pGame
    cmp esi, [eax].GameState.playerCount
    jb drawPawn
    ret
DrawPlayers ENDP

; ==================================================
; Procedure : DrawWalls
; 功能      : 從方向表定位正式牆，再從所有權表決定紅藍色
; 輸入      : pGame，唯讀
; 輸出      : 無
; 修改      : EAX、ECX、EDX、旗標，EBX、ESI、EDI 由 USES 保存
; 副作用    : 只在格間繪圖，無所屬方的測試牆使用中性色
; 演算法    : 依錨點索引還原座標，長度為兩個棋格加一個間隙
; ==================================================
DrawWalls PROC USES ebx esi edi, pGame:PTR GameState
    LOCAL wallInk:DWORD

    mov edi, pGame
    xor esi, esi
drawAnchor:
    movzx ebx, [edi+esi].GameState.wallAt
    cmp ebx, WALL_NONE
    je nextWall
    mov wallInk, COLOR_TEXT
    movzx eax, [edi+esi].GameState.wallOwner
    cmp eax, PLAYER_ONE
    jne checkBlueWall
    mov wallInk, COLOR_P1
checkBlueWall:
    cmp eax, PLAYER_TWO
    jne locateWall
    mov wallInk, COLOR_P2
locateWall:
    mov eax, esi
    xor edx, edx
    mov ecx, WALL_COLS
    div ecx
    invoke GridToScreen, eax, edx
    cmp ebx, WALL_HORIZONTAL
    jne drawVertical
    add edx, tileHeight
    mov ecx, tileWidth
    lea ecx, [ecx*2 + GAP_W]
    invoke PaintBlock, eax, edx, ecx, GAP_H, wallInk, '='
    jmp nextWall
drawVertical:
    cmp ebx, WALL_VERTICAL
    jne nextWall
    add eax, tileWidth
    mov ecx, tileHeight
    lea ecx, [ecx*2 + GAP_H]
    invoke PaintBlock, eax, edx, GAP_W, ecx, wallInk, '|'
nextWall:
    inc esi
    cmp esi, WALL_COUNT
    jb drawAnchor
    ret
DrawWalls ENDP

; ==================================================
; Procedure : DrawStatus
; 功能      : 顯示回合、兩方目標與庫存，註明操作鍵尚未啟用
; 輸入      : pGame，唯讀
; 輸出      : 無
; 修改      : EAX、ECX、EDX、旗標，ESI、EDI 由 USES 保存
; 副作用    : 寫入側欄
; 演算法    : 數值直接讀取正式欄位，側欄隨版面向右平移
; ==================================================
DrawStatus PROC USES esi edi, pGame:PTR GameState
    mov esi, pGame
    lea edi, [esi].GameState.players
    invoke PrintAt, panelX, 0, COLOR_TITLE, ADDR previewTitle
    cmp [esi].GameState.currentPlayer, PLAYER_ONE
    jne showBlueTurn
    invoke PrintAt, panelX, ORIGIN_Y, COLOR_P1, ADDR redTurn
    jmp showStocks
showBlueTurn:
    invoke PrintAt, panelX, ORIGIN_Y, COLOR_P2, ADDR blueTurn
showStocks:
    invoke PrintAt, panelX, ORIGIN_Y + 3, COLOR_P1, ADDR redTitle
    mov eax, P1_GOAL_ROW
    call WriteDec
    invoke PrintAt, panelX, ORIGIN_Y + 4, COLOR_TEXT, ADDR stockLabel
    mov eax, [edi].PlayerState.remainingWalls
    call WriteDec
    add edi, SIZEOF PlayerState
    invoke PrintAt, panelX, ORIGIN_Y + 6, COLOR_P2, ADDR blueTitle
    mov eax, P2_GOAL_ROW
    call WriteDec
    invoke PrintAt, panelX, ORIGIN_Y + 7, COLOR_TEXT, ADDR stockLabel
    mov eax, [edi].PlayerState.remainingWalls
    call WriteDec
    invoke PrintAt, panelX, ORIGIN_Y + 9, COLOR_TEXT, ADDR fixedLabel
    invoke PrintAt, panelX, ORIGIN_Y + 10, COLOR_VALID, ADDR validLabel
    invoke PrintAt, panelX, ORIGIN_Y + 11, COLOR_INVALID, ADDR invalidLabel
    invoke PrintAt, panelX, ORIGIN_Y + 13, COLOR_TITLE, ADDR keysTitle
    invoke PrintAt, panelX, ORIGIN_Y + 14, COLOR_TEXT, ADDR moveKeys
    invoke PrintAt, panelX, ORIGIN_Y + 15, COLOR_TEXT, ADDR wallKeys
    invoke PrintAt, panelX, ORIGIN_Y + 16, COLOR_TEXT, ADDR cancelKeys
    ret
DrawStatus ENDP

; ==================================================
; Procedure : DrawBoard
; 功能      : 在足夠大的視窗中預覽一次棋盤與狀態
; 輸入      : pGame，唯讀
; 輸出      : 無
; 修改      : EAX、ECX、EDX、旗標，ESI、EDI 由 USES 保存
; 副作用    : 僅首次進入畫面清屏，結束時還原文字屬性並定位至測試區
; 演算法    : 先畫底格，依序疊上正式牆、棋子及側欄
; ==================================================
DrawBoard PROC USES esi edi, pGame:PTR GameState
    call ChooseLayout
    test eax, eax
    jnz viewReady
    mov edx, OFFSET noViewText
    call WriteString
    call Crlf
    ret
viewReady:
    call GetTextColor
    movzx edi, al
    mov eax, COLOR_TEXT
    call SetTextColor
    call Clrscr
    invoke PrintAt, 1, 0, COLOR_TITLE, ADDR boardTitle
    call DrawColumnLabels
    xor esi, esi
drawNextRow:
    invoke DrawBoardRow, esi
    inc esi
    cmp esi, BOARD_ROWS
    jb drawNextRow
    invoke DrawWalls, pGame
    invoke DrawPlayers, pGame
    invoke DrawStatus, pGame
    invoke PositionAt, 0, footerY
    mov eax, edi
    call SetTextColor
    ret
DrawBoard ENDP
