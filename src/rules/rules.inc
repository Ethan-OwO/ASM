; Rules：移動、跳躍與放牆驗證。
; 只讀正式棋局，結果寫到呼叫端提供的落點清單或局部牆表副本。
; 不讀鍵盤、不畫畫面、不直接改 gameData。查邊一律走 GetOpenNeighbor，
; 牆表只讀 wallAt，不讀 wallOwner。

; ==================================================
; Procedure : BuildLegalMoves
; 功能      : 列舉指定玩家這一步所有合法落點（一般移動、直跳、側跳）
; 輸入      : pGame（唯讀）、playerId、pMoves 指向 MAX_MOVES 個 DWORD
; 輸出      : EAX = 落點數 0 到 MAX_MOVES；玩家編號無效時為 0
; 修改      : EAX、ECX、EDX、旗標，EBX、ESI、EDI 由 USES 保存
; 副作用    : 只寫入 pMoves 前 EAX 個 DWORD
; 演算法    : 對四個方向各問一次 GetOpenNeighbor：
;             1. 被擋或越界就略過。
;             2. 鄰格不是對手就是一般落點。
;             3. 鄰格是對手時，再從對手同方向問一次；通就是直跳。
;             4. 直跳不通（牆或邊界）才從對手往左右兩個垂直方向各問一次。
;             對手只佔一個方向，所以最多 3 + 2 = MAX_MOVES 個，且不會重複。
; ==================================================
BuildLegalMoves PROC USES ebx esi edi, pGame:PTR GameState, playerId:DWORD, pMoves:PTR DWORD
    LOCAL pWalls:DWORD, myCell:DWORD, oppCell:DWORD, direction:DWORD, sideDir:DWORD

    xor edi, edi                        ; EDI = 已寫入的落點數
    cmp playerId, MAX_PLAYERS
    jae movesDone

    mov esi, pGame
    lea eax, [esi].GameState.wallAt
    mov pWalls, eax
    lea ebx, [esi].GameState.players
    mov eax, playerId
    imul eax, eax, SIZEOF PlayerState
    mov ecx, [ebx+eax].PlayerState.cellId
    mov myCell, ecx
    ; 雙人局：對手編號 = (MAX_PLAYERS - 1) - 自己
    mov eax, MAX_PLAYERS - 1
    sub eax, playerId
    imul eax, eax, SIZEOF PlayerState
    mov ecx, [ebx+eax].PlayerState.cellId
    mov oppCell, ecx

    mov esi, pMoves                     ; ESI = 落點清單
    mov direction, DIR_UP
nextDirection:
    invoke GetOpenNeighbor, pWalls, myCell, direction
    cmp eax, NO_CELL
    je directionDone
    cmp eax, oppCell
    je tryStraightJump
    mov [esi+edi*TYPE DWORD], eax
    inc edi
    jmp directionDone

tryStraightJump:
    ; 對手後方同方向：GetOpenNeighbor 同時處理牆與邊界
    invoke GetOpenNeighbor, pWalls, oppCell, direction
    cmp eax, NO_CELL
    je trySideJumps
    mov [esi+edi*TYPE DWORD], eax
    inc edi
    jmp directionDone

trySideJumps:
    ; 方向順時針編號，+1 與 +3 (mod DIR_COUNT) 即兩個垂直方向
    mov eax, direction
    inc eax
    and eax, DIR_COUNT - 1
    mov sideDir, eax
    invoke GetOpenNeighbor, pWalls, oppCell, sideDir
    cmp eax, NO_CELL
    je trySecondSide
    mov [esi+edi*TYPE DWORD], eax
    inc edi
trySecondSide:
    mov eax, sideDir
    add eax, DIR_COUNT / 2
    and eax, DIR_COUNT - 1
    mov sideDir, eax
    invoke GetOpenNeighbor, pWalls, oppCell, sideDir
    cmp eax, NO_CELL
    je directionDone
    mov [esi+edi*TYPE DWORD], eax
    inc edi

directionDone:
    inc direction
    cmp direction, DIR_COUNT
    jb nextDirection
movesDone:
    mov eax, edi
    ret
BuildLegalMoves ENDP

; ==================================================
; Procedure : ValidateMove
; 功能      : 確認玩家選的落點是否合法，Enter 時呼叫
; 輸入      : pGame（唯讀）、playerId、targetCell
; 輸出      : EAX = RESULT_OK、ERR_BAD_PLAYER 或 ERR_ILLEGAL_MOVE
; 修改      : EAX、ECX、EDX、旗標，EBX 由 USES 保存
; 副作用    : 無
; 演算法    : 重用 BuildLegalMoves 的列舉結果做線性搜尋，
;             確保畫面提示與實際判定永遠一致
; ==================================================
ValidateMove PROC USES ebx, pGame:PTR GameState, playerId:DWORD, targetCell:DWORD
    LOCAL moves[MAX_MOVES]:DWORD

    cmp playerId, MAX_PLAYERS
    jae moveBadPlayer
    ; NO_CELL 與其他越界值在這裡擋掉
    cmp targetCell, CELL_COUNT
    jae moveIllegal
    invoke BuildLegalMoves, pGame, playerId, ADDR moves
    mov ecx, eax
    mov edx, targetCell
    lea ebx, moves
searchMove:
    test ecx, ecx
    jz moveIllegal
    dec ecx
    cmp [ebx+ecx*TYPE DWORD], edx
    jne searchMove
    mov eax, RESULT_OK
    ret
moveBadPlayer:
    mov eax, ERR_BAD_PLAYER
    ret
moveIllegal:
    mov eax, ERR_ILLEGAL_MOVE
    ret
ValidateMove ENDP

; ==================================================
; Procedure : CheckWallGeometry
; 功能      : 只看牆表，判斷一道牆能否放在指定錨點（不含庫存與路徑）
; 輸入      : pWalls 指向 WALL_COUNT 個 BYTE、gridRow、gridCol、wallKind
; 輸出      : EAX = RESULT_OK、ERR_WALL_KIND、ERR_WALL_RANGE、
;             ERR_WALL_OCCUPIED 或 ERR_WALL_OVERLAP
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 無
; 演算法    : 1. 方向與錨點範圍。
;             2. 同錨點有任何牆：同向是完全重疊，異向是十字交叉，
;                兩者中心點相同，所以只要查這一格。
;             3. 同向部分重疊：水平查左右 (r,c-1)、(r,c+1)，垂直查上下
;                (r-1,c)、(r+1,c)。GetWallAt 對界外錨點回 WALL_NONE，
;                邊上的錨點不必特判。端點相接、L 型、T 型不會落在這些格。
; ==================================================
CheckWallGeometry PROC, pWalls:PTR BYTE, gridRow:DWORD, gridCol:DWORD, wallKind:DWORD
    cmp wallKind, WALL_HORIZONTAL
    je wallKindOk
    cmp wallKind, WALL_VERTICAL
    jne wallBadKind
wallKindOk:
    invoke AnchorToIndex, gridRow, gridCol
    cmp eax, NO_ANCHOR
    je wallBadRange
    mov edx, pWalls
    cmp BYTE PTR [edx+eax], WALL_NONE
    jne wallOccupied

    cmp wallKind, WALL_HORIZONTAL
    jne checkVerticalOverlap
    mov ecx, gridCol
    dec ecx
    invoke GetWallAt, pWalls, gridRow, ecx
    cmp eax, WALL_HORIZONTAL
    je wallOverlap
    mov ecx, gridCol
    inc ecx
    invoke GetWallAt, pWalls, gridRow, ecx
    cmp eax, WALL_HORIZONTAL
    je wallOverlap
    jmp wallGeometryOk

checkVerticalOverlap:
    mov ecx, gridRow
    dec ecx
    invoke GetWallAt, pWalls, ecx, gridCol
    cmp eax, WALL_VERTICAL
    je wallOverlap
    mov ecx, gridRow
    inc ecx
    invoke GetWallAt, pWalls, ecx, gridCol
    cmp eax, WALL_VERTICAL
    je wallOverlap

wallGeometryOk:
    mov eax, RESULT_OK
    ret
wallBadKind:
    mov eax, ERR_WALL_KIND
    ret
wallBadRange:
    mov eax, ERR_WALL_RANGE
    ret
wallOccupied:
    mov eax, ERR_WALL_OCCUPIED
    ret
wallOverlap:
    mov eax, ERR_WALL_OVERLAP
    ret
CheckWallGeometry ENDP

; ==================================================
; Procedure : ValidateWall
; 功能      : 完整判斷玩家能否放這道牆；不扣牆、不寫正式牆表
; 輸入      : pGame（唯讀）、playerId、gridRow、gridCol、wallKind
; 輸出      : EAX = RESULT_OK、ERR_BAD_PLAYER、ERR_NO_WALLS_LEFT、
;             CheckWallGeometry 的錯誤碼或 ERR_WALL_BLOCKS_PATH
; 修改      : EAX、ECX、EDX、旗標，EBX、ESI、EDI 由 USES 保存
; 副作用    : 只寫入堆疊上的牆表副本
; 演算法    : 依 ARCHITECTURE.md 放牆表的順序檢查：玩家與庫存、幾何，
;             最後把正式 wallAt 複製到 LOCAL 副本、試放，
;             對每位玩家從目前位置跑 HasPathToGoal，任一方為 0 就拒絕
; ==================================================
ValidateWall PROC USES ebx esi edi, pGame:PTR GameState, playerId:DWORD, gridRow:DWORD, gridCol:DWORD, wallKind:DWORD
    LOCAL trialWalls[WALL_COUNT]:BYTE

    cmp playerId, MAX_PLAYERS
    jae wallBadPlayer
    mov esi, pGame
    lea ebx, [esi].GameState.players
    mov eax, playerId
    imul eax, eax, SIZEOF PlayerState
    cmp [ebx+eax].PlayerState.remainingWalls, 0
    je wallNoneLeft

    lea edx, [esi].GameState.wallAt
    invoke CheckWallGeometry, edx, gridRow, gridCol, wallKind
    cmp eax, RESULT_OK
    jne wallRejected

    ; 正式牆表 → 副本。之後只寫副本。
    lea esi, [esi].GameState.wallAt
    lea edi, trialWalls
    mov ecx, WALL_COUNT
    cld
    rep movsb
    lea edi, trialWalls
    invoke WriteWall, edi, gridRow, gridCol, wallKind
    test eax, eax
    jz wallUnexpected

    ; EBX 仍指向 players[0]；ESI 當玩家編號
    xor esi, esi
checkPlayerPath:
    mov eax, [ebx].PlayerState.cellId
    invoke HasPathToGoal, edi, eax, esi
    test eax, eax
    jz wallBlocksPath
    add ebx, SIZEOF PlayerState
    inc esi
    cmp esi, MAX_PLAYERS
    jb checkPlayerPath
    mov eax, RESULT_OK
    ret

wallBadPlayer:
    mov eax, ERR_BAD_PLAYER
    ret
wallNoneLeft:
    mov eax, ERR_NO_WALLS_LEFT
    ret
wallUnexpected:
    ; 幾何已通過時 WriteWall 不應失敗；保守地當作佔用
    mov eax, ERR_WALL_OCCUPIED
    ret
wallBlocksPath:
    mov eax, ERR_WALL_BLOCKS_PATH
wallRejected:
    ret
ValidateWall ENDP
