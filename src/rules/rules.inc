; Rules：移動、跳躍與放牆驗證。
; 只讀正式棋局，結果寫到呼叫端提供的落點清單或局部牆表副本。
; 不讀鍵盤、不畫畫面、不直接改 gameData。查邊一律走 GetOpenNeighbor，
; 牆表只讀 wallAt，不讀 wallOwner。

; ==================================================
; Procedure : AppendMove
; 功能      : 把落點加進清單，已經在清單裡就不重複加
; 輸入      : pMoves、moveCount（目前筆數）、cellIndex
; 輸出      : EAX = 新的筆數
; 修改      : EAX、ECX、EDX、旗標，EBX 由 USES 保存
; 副作用    : 不重複時寫入 pMoves[moveCount]
; 演算法    : 線性搜尋。四人局兩個方向的側跳可能落在同一個斜角格，
;             去重後 ValidateMove 與畫面提示看到的都是集合
; ==================================================
AppendMove PROC USES ebx, pMoves:PTR DWORD, moveCount:DWORD, cellIndex:DWORD
    mov ebx, pMoves
    mov ecx, moveCount
    mov edx, cellIndex
searchDuplicate:
    test ecx, ecx
    jz appendNew
    dec ecx
    cmp [ebx+ecx*TYPE DWORD], edx
    jne searchDuplicate
    mov eax, moveCount
    ret
appendNew:
    mov ecx, moveCount
    mov [ebx+ecx*TYPE DWORD], edx
    lea eax, [ecx+1]
    ret
AppendMove ENDP

; ==================================================
; Procedure : AddLanding
; 功能      : 落點存在且沒有人站時才加入清單
; 輸入      : pGame（唯讀）、pMoves、moveCount、cellIndex（可為 NO_CELL）
; 輸出      : EAX = 新的筆數
; 修改      : EAX、ECX、EDX、旗標
; 副作用    : 可能寫入 pMoves 一筆
; 演算法    : NO_CELL 表示被牆或邊界擋住；GetPlayerAt 不是 NO_PLAYER 表示有棋子
; ==================================================
AddLanding PROC, pGame:PTR GameState, pMoves:PTR DWORD, moveCount:DWORD, cellIndex:DWORD
    cmp cellIndex, NO_CELL
    je landingSkipped
    invoke GetPlayerAt, pGame, cellIndex
    cmp eax, NO_PLAYER
    jne landingSkipped
    invoke AppendMove, pMoves, moveCount, cellIndex
    ret
landingSkipped:
    mov eax, moveCount
    ret
AddLanding ENDP

; ==================================================
; Procedure : BuildLegalMoves
; 功能      : 列舉指定玩家這一步所有合法落點（一般移動、直跳、側跳）
; 輸入      : pGame（唯讀）、playerId、pMoves 指向 MAX_MOVES 個 DWORD
; 輸出      : EAX = 落點數 0 到 MAX_MOVES；玩家編號不在本局時為 0
; 修改      : EAX、ECX、EDX、旗標，EBX、ESI、EDI 由 USES 保存
; 副作用    : 只寫入 pMoves 前 EAX 個 DWORD
; 演算法    : 對四個方向各問一次 GetOpenNeighbor：
;             1. 被擋或越界就略過。
;             2. 鄰格沒人就是一般落點。
;             3. 鄰格有人（任何一位對手）時，再從他同方向問一次；
;                通而且沒人就是直跳。
;             4. 直跳不行（牆、邊界或後方還有棋子，不能一次跳兩人）時，
;                才從他往左右兩個垂直方向各問一次，落點同樣要沒人。
;             雙人局只有一位對手，結果和舊版完全相同；四人局可能有多個方向
;             同時有人，所以落點用 AppendMove 去重。
; ==================================================
BuildLegalMoves PROC USES ebx esi edi, pGame:PTR GameState, playerId:DWORD, pMoves:PTR DWORD
    LOCAL pWalls:DWORD, myCell:DWORD, nextCell:DWORD, jumpCell:DWORD, direction:DWORD, sideDir:DWORD

    xor edi, edi                        ; EDI = 已寫入的落點數
    mov esi, pGame                      ; ESI = 棋局
    mov eax, playerId
    cmp eax, [esi].GameState.playerCount
    jae movesDone

    lea eax, [esi].GameState.wallAt
    mov pWalls, eax
    lea ebx, [esi].GameState.players
    mov eax, playerId
    imul eax, eax, SIZEOF PlayerState
    mov ecx, [ebx+eax].PlayerState.cellId
    mov myCell, ecx

    mov ebx, pMoves                     ; EBX = 落點清單
    mov direction, DIR_UP
nextDirection:
    invoke GetOpenNeighbor, pWalls, myCell, direction
    cmp eax, NO_CELL
    je directionDone
    mov nextCell, eax
    invoke GetPlayerAt, esi, eax
    cmp eax, NO_PLAYER
    jne tryStraightJump
    invoke AppendMove, ebx, edi, nextCell
    mov edi, eax
    jmp directionDone

tryStraightJump:
    ; 鄰格有人：看他後方同方向。GetOpenNeighbor 同時處理牆與邊界
    invoke GetOpenNeighbor, pWalls, nextCell, direction
    cmp eax, NO_CELL
    je trySideJumps
    mov jumpCell, eax
    invoke GetPlayerAt, esi, eax
    cmp eax, NO_PLAYER
    jne trySideJumps                    ; 後方還有人，視同被擋
    invoke AppendMove, ebx, edi, jumpCell
    mov edi, eax
    jmp directionDone

trySideJumps:
    ; 方向順時針編號，+1 與 +3 (mod DIR_COUNT) 即兩個垂直方向
    mov eax, direction
    inc eax
    and eax, DIR_COUNT - 1
    mov sideDir, eax
    invoke GetOpenNeighbor, pWalls, nextCell, sideDir
    invoke AddLanding, esi, ebx, edi, eax
    mov edi, eax
    mov eax, sideDir
    add eax, DIR_COUNT / 2
    and eax, DIR_COUNT - 1
    mov sideDir, eax
    invoke GetOpenNeighbor, pWalls, nextCell, sideDir
    invoke AddLanding, esi, ebx, edi, eax
    mov edi, eax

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

    mov edx, pGame
    mov eax, playerId
    cmp eax, [edx].GameState.playerCount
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
;             對本局每位玩家（playerCount 位）從目前位置跑 HasPathToGoal，
;             任一方為 0 就拒絕
; ==================================================
ValidateWall PROC USES ebx esi edi, pGame:PTR GameState, playerId:DWORD, gridRow:DWORD, gridCol:DWORD, wallKind:DWORD
    LOCAL trialWalls[WALL_COUNT]:BYTE

    mov esi, pGame
    mov eax, playerId
    cmp eax, [esi].GameState.playerCount
    jae wallBadPlayer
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
    mov edx, pGame
    cmp esi, [edx].GameState.playerCount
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
