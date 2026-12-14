; Menu：開始畫面。只回傳玩家選的模式，不初始化棋局。
; 四人版與連線版先列出來但標成未開放，按了不會有反應。
.data
    menuTitle       BYTE "CROSSGRID",0
    menuLocal2      BYTE "1   Local  2P",0
    menuLocal4      BYTE "2   Local  4P      (not yet)",0
    menuOnline      BYTE "3   Online         (not yet)",0
    menuQuit        BYTE "Q   Quit",0

.code
; ==================================================
; Procedure : ShowMainMenu
; 功能      : 畫出主選單並等待玩家選擇
; 輸入      : 無
; 輸出      : EAX = MODE_LOCAL_2P 或 MODE_QUIT
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 清屏並寫入 Console、讀取按鍵
; 演算法    : 只接受已開放的選項，其他按鍵（含 2、3）忽略後繼續等。
;             之後開放四人或連線版時，在 readMenuKey 加一個比較即可
; ==================================================
ShowMainMenu PROC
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
