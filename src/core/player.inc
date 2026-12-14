; Player: positions and wall stock. Writes validated data only; no rule checks.
; Seats are fixed: the id decides the start cell and goal edge (goal table in board.inc).

.data
    startCellTable  DWORD P1_START_CELL, P2_START_CELL, P3_START_CELL, P4_START_CELL

.code
; ResetPlayers - place the active players on their start cells with a full wall stock
; in:  pPlayers (MAX_PLAYERS entries), playerCount (2 or 4, checked by InitializeGame)
; out: none
; clobbers: eax, ecx, edx, flags
ResetPlayers PROC USES esi, pPlayers:PTR PlayerState, playerCount:DWORD
    ; unused seats get NO_CELL and 0 walls, so occupancy scans never match them
    mov edx, WALLS_2P
    cmp playerCount, PLAYERS_4P
    jne stockChosen
    mov edx, WALLS_4P
stockChosen:
    mov esi, pPlayers
    xor ecx, ecx
resetSlot:
    cmp ecx, playerCount
    jae emptySlot
    mov eax, startCellTable[ecx*TYPE DWORD]
    mov [esi].PlayerState.cellId, eax
    mov [esi].PlayerState.remainingWalls, edx
    jmp slotDone
emptySlot:
    mov [esi].PlayerState.cellId, NO_CELL
    mov [esi].PlayerState.remainingWalls, 0
slotDone:
    add esi, SIZEOF PlayerState
    inc ecx
    cmp ecx, MAX_PLAYERS
    jb resetSlot
    ret
ResetPlayers ENDP

; GetPlayerAt - find the player standing on a cell
; in:  pGame (read only), cellIndex
; out: EAX = player id, or NO_PLAYER
; clobbers: eax, ecx, edx, flags
GetPlayerAt PROC USES esi, pGame:PTR GameState, cellIndex:DWORD
    ; scan 0..playerCount-1, clamped to MAX_PLAYERS so a garbage count cannot read past the array
    mov esi, pGame
    mov ecx, [esi].GameState.playerCount
    cmp ecx, MAX_PLAYERS
    jbe countClamped
    mov ecx, MAX_PLAYERS
countClamped:
    lea esi, [esi].GameState.players
    mov edx, cellIndex
    xor eax, eax
scanPlayer:
    cmp eax, ecx
    jae nobodyThere
    cmp [esi].PlayerState.cellId, edx
    je playerFound
    add esi, SIZEOF PlayerState
    inc eax
    jmp scanPlayer
nobodyThere:
    mov eax, NO_PLAYER
playerFound:
    ret
GetPlayerAt ENDP

; MovePlayer - move a player to an already validated cell
; in:  pPlayers, playerId, cellIndex
; out: none
; clobbers: eax, edx, flags
MovePlayer PROC, pPlayers:PTR PlayerState, playerId:DWORD, cellIndex:DWORD
    mov edx, pPlayers
    mov eax, playerId
    imul eax, eax, SIZEOF PlayerState
    add edx, eax
    mov eax, cellIndex
    mov [edx].PlayerState.cellId, eax
    ret
MovePlayer ENDP

; SpendWall - take one wall from a player's stock
; in:  pPlayers, playerId
; out: none
; clobbers: eax, edx, flags
SpendWall PROC, pPlayers:PTR PlayerState, playerId:DWORD
    ; ValidateWall already checked the stock is > 0, so this cannot underflow
    mov edx, pPlayers
    mov eax, playerId
    imul eax, eax, SIZEOF PlayerState
    dec [edx+eax].PlayerState.remainingWalls
    ret
SpendWall ENDP
