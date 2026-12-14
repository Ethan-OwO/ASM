; Pathfinding: BFS to decide whether a player can reach their goal edge.
; Uses only Board queries (GetOpenNeighbor, IsGoalCell) and ignores pawns.
; Always test the goal with IsGoalCell(playerId, cell), never a hard-coded row 0 / row 8:
; in 4P the left/right players aim for columns 8 and 0, which IsGoalCell already handles.

; HasPathToGoal - 1 if the player can reach their goal edge on the given wall table
; in:  pWalls (WALL_COUNT bytes, may be a copy), startCell, playerId (selects the goal edge)
; out: EAX = 1 reachable, 0 blocked or invalid input
; clobbers: eax, ecx, edx, flags
HasPathToGoal PROC USES ebx esi edi, pWalls:PTR BYTE, startCell:DWORD, playerId:DWORD
    LOCAL head:DWORD, tail:DWORD
    LOCAL cellQueue[QUEUE_CAPACITY]:DWORD
    LOCAL visited[VISITED_COUNT]:BYTE

    cmp pWalls, 0
    je noPath
    cmp playerId, MAX_PLAYERS
    jae noPath
    cmp startCell, CELL_COUNT
    jae noPath

    ; Reset visited on every call. Only [head, tail) holds pending cells.
    lea edi, visited
    mov ecx, VISITED_COUNT
    xor eax, eax
    cld
    rep stosb

    lea edi, cellQueue              ; queue base
    mov eax, startCell
    mov visited[eax], 1
    mov [edi], eax
    mov head, 0                     ; next cell to dequeue
    mov tail, 1                     ; next free slot after the start cell

dequeueCell:
    mov ecx, head
    cmp ecx, tail
    jae noPath
    mov esi, [edi+ecx*TYPE DWORD]   ; keep the current cell across calls
    inc head
    invoke IsGoalCell, playerId, esi
    test eax, eax
    jnz pathFound

    mov ebx, DIR_UP                 ; up, right, down, left
visitDirection:
    invoke GetOpenNeighbor, pWalls, esi, ebx
    cmp eax, CELL_COUNT             ; unsigned check also rejects NO_CELL
    jae skipNeighbor
    cmp visited[eax], 0
    jne skipNeighbor

    ; Defensive guard only: marking on enqueue limits us to CELL_COUNT entries.
    ; If this invariant breaks, ValidateWall treats the failure as ERR_WALL_BLOCKS_PATH.
    mov ecx, tail
    cmp ecx, QUEUE_CAPACITY
    jae noPath
    mov visited[eax], 1
    mov [edi+ecx*TYPE DWORD], eax
    inc tail
skipNeighbor:
    inc ebx
    cmp ebx, DIR_COUNT
    jb visitDirection
    jmp dequeueCell

pathFound:
    mov eax, 1
    ret
noPath:
    xor eax, eax
    ret
HasPathToGoal ENDP
