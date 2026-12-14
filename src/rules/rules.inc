; Rules: move, jump and wall validation.
; Reads the real game only; results go to a caller-supplied move list or a local wall copy.
; No keyboard, no drawing, never writes gameData. Edge checks always go through GetOpenNeighbor;
; only wallAt is read, never wallOwner.

; AppendMove - add a landing cell to the list unless it is already there
; in:  pMoves, moveCount, cellIndex
; out: EAX = new count
; clobbers: eax, ecx, edx, flags
AppendMove PROC USES ebx, pMoves:PTR DWORD, moveCount:DWORD, cellIndex:DWORD
    ; 4P: side jumps from two directions can land on the same diagonal cell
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

; AddLanding - add a landing cell if it exists and nobody stands on it
; in:  pGame (read only), pMoves, moveCount, cellIndex (may be NO_CELL)
; out: EAX = new count
; clobbers: eax, ecx, edx, flags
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

; BuildLegalMoves - list every legal landing cell for a player (steps, straight and side jumps)
; in:  pGame (read only), playerId, pMoves (MAX_MOVES DWORDs)
; out: EAX = number of distinct cells; 0 if playerId is not in this game
; clobbers: eax, ecx, edx, flags
BuildLegalMoves PROC USES ebx esi edi, pGame:PTR GameState, playerId:DWORD, pMoves:PTR DWORD
    LOCAL pWalls:DWORD, myCell:DWORD, nextCell:DWORD, jumpCell:DWORD, direction:DWORD, sideDir:DWORD
    ; For each direction:
    ;   1. blocked or off board -> skip
    ;   2. neighbour empty -> plain step
    ;   3. neighbour occupied -> straight jump if the cell behind is open and empty
    ;   4. otherwise (wall, edge, or another pawn: no double jumps) -> the two side cells,
    ;      each must be open and empty
    ; 2P gives the same list as before; 4P may produce duplicates, removed by AppendMove.

    xor edi, edi                        ; EDI = landings written so far
    mov esi, pGame                      ; ESI = game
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

    mov ebx, pMoves                     ; EBX = move list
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
    ; neighbour occupied: look behind it in the same direction (GetOpenNeighbor covers walls and edges)
    invoke GetOpenNeighbor, pWalls, nextCell, direction
    cmp eax, NO_CELL
    je trySideJumps
    mov jumpCell, eax
    invoke GetPlayerAt, esi, eax
    cmp eax, NO_PLAYER
    jne trySideJumps                    ; another pawn behind: treat as blocked
    invoke AppendMove, ebx, edi, jumpCell
    mov edi, eax
    jmp directionDone

trySideJumps:
    ; directions are clockwise, so +1 and +3 (mod DIR_COUNT) are the two perpendicular ones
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

; ValidateMove - check that the chosen target is a legal move
; in:  pGame (read only), playerId, targetCell
; out: EAX = RESULT_OK, ERR_BAD_PLAYER or ERR_ILLEGAL_MOVE
; clobbers: eax, ecx, edx, flags
ValidateMove PROC USES ebx, pGame:PTR GameState, playerId:DWORD, targetCell:DWORD
    LOCAL moves[MAX_MOVES]:DWORD
    ; reuse BuildLegalMoves so the on-screen hints and the real check never disagree

    mov edx, pGame
    mov eax, playerId
    cmp eax, [edx].GameState.playerCount
    jae moveBadPlayer
    ; rejects NO_CELL and any other out-of-range value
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

; CheckWallGeometry - wall-table-only checks for placing a wall (no stock, no path)
; in:  pWalls (WALL_COUNT bytes), gridRow, gridCol, wallKind
; out: EAX = RESULT_OK, ERR_WALL_KIND, ERR_WALL_RANGE, ERR_WALL_OCCUPIED or ERR_WALL_OVERLAP
; clobbers: eax, ecx, edx, flags
CheckWallGeometry PROC, pWalls:PTR BYTE, gridRow:DWORD, gridCol:DWORD, wallKind:DWORD
    ; Same anchor taken: same kind is a full overlap, other kind is a cross.
    ; Both share the centre point, so one lookup covers them.
    ; Partial overlap: H checks (r,c-1) and (r,c+1); V checks (r-1,c) and (r+1,c).
    ; GetWallAt returns WALL_NONE off the table, so edge anchors need no special case.
    ; End-to-end, L and T shapes never hit these cells, so they stay legal.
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

; ValidateWall - full check for placing a wall; writes nothing to the real board
; in:  pGame (read only), playerId, gridRow, gridCol, wallKind
; out: EAX = RESULT_OK, ERR_BAD_PLAYER, ERR_NO_WALLS_LEFT, a CheckWallGeometry error or ERR_WALL_BLOCKS_PATH
; clobbers: eax, ecx, edx, flags
ValidateWall PROC USES ebx esi edi, pGame:PTR GameState, playerId:DWORD, gridRow:DWORD, gridCol:DWORD, wallKind:DWORD
    LOCAL trialWalls[WALL_COUNT]:BYTE
    ; order: player and stock, geometry, then try the wall on a stack copy of wallAt
    ; and run HasPathToGoal for every player in this game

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

    ; real wall table -> copy; only the copy is written from here on
    lea esi, [esi].GameState.wallAt
    lea edi, trialWalls
    mov ecx, WALL_COUNT
    cld
    rep movsb
    lea edi, trialWalls
    invoke WriteWall, edi, gridRow, gridCol, wallKind
    test eax, eax
    jz wallUnexpected

    ; EBX still points at players[0]; ESI is the player id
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
    ; cannot fail after the geometry check; report "occupied" to be safe
    mov eax, ERR_WALL_OCCUPIED
    ret
wallBlocksPath:
    mov eax, ERR_WALL_BLOCKS_PATH
wallRejected:
    ret
ValidateWall ENDP
