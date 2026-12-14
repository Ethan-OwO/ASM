; Pathfinding: BFS to decide whether a player can reach their goal edge.
; Uses only Board queries (GetOpenNeighbor, IsGoalCell) and ignores pawns.
; Always test the goal with IsGoalCell(playerId, cell), never a hard-coded row 0 / row 8:
; in 4P the left/right players aim for columns 8 and 0, which IsGoalCell already handles.
; Queue and visited are per search and fully reset before each one.
;
; Placeholder for now: the interface is fixed, the body always returns 1.
; When replacing it with the BFS from docs/ARCHITECTURE.md section 4, keep the name,
; parameters and return value: ValidateWall calls it directly.

; HasPathToGoal - 1 if the player can reach their goal edge on the given wall table
; in:  pWalls (WALL_COUNT bytes, may be a copy), startCell, playerId (selects the goal edge)
; out: EAX = 1 reachable, 0 blocked
; clobbers: eax, ecx, edx, flags
HasPathToGoal PROC, pWalls:PTR BYTE, startCell:DWORD, playerId:DWORD
    mov eax, 1
    ret
HasPathToGoal ENDP
