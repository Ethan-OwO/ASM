; Board uses 0-based coordinates. Every array access is range-checked first.
; No keyboard input and no console coordinates here.

; IsInsideBoard - 1 if (row, col) is a cell on the board
; in:  gridRow, gridCol
; out: EAX = 1 inside, 0 outside
; clobbers: eax, flags
IsInsideBoard PROC, gridRow:DWORD, gridCol:DWORD
    ; unsigned compares also reject negative values (two's complement is huge)
    xor eax, eax
    cmp gridRow, BOARD_ROWS
    jae boardChecked
    cmp gridCol, BOARD_COLS
    jae boardChecked
    inc eax
boardChecked:
    ret
IsInsideBoard ENDP

; IsInsideAnchor - 1 if (row, col) is a valid wall anchor (top-left of a 2x2 block)
; in:  gridRow, gridCol
; out: EAX = 1 inside, 0 outside
; clobbers: eax, flags
IsInsideAnchor PROC, gridRow:DWORD, gridCol:DWORD
    ; anchors exclude the last row and the last column
    xor eax, eax
    cmp gridRow, WALL_ROWS
    jae anchorChecked
    cmp gridCol, WALL_COLS
    jae anchorChecked
    inc eax
anchorChecked:
    ret
IsInsideAnchor ENDP

; CellToIndex - (row, col) -> cell index
; in:  gridRow, gridCol
; out: EAX = row * BOARD_COLS + col, or NO_CELL if outside
; clobbers: eax, flags
CellToIndex PROC, gridRow:DWORD, gridCol:DWORD
    invoke IsInsideBoard, gridRow, gridCol
    test eax, eax
    jz invalidCell
    imul eax, gridRow, BOARD_COLS
    add eax, gridCol
    ret
invalidCell:
    mov eax, NO_CELL
    ret
CellToIndex ENDP

; IndexToCell - cell index -> (row, col)
; in:  cellIndex, pRow, pCol (DWORD outputs)
; out: EAX = 1 ok (outputs written), 0 invalid index (outputs untouched)
; clobbers: eax, ecx, edx, flags
IndexToCell PROC, cellIndex:DWORD, pRow:PTR DWORD, pCol:PTR DWORD
    mov eax, cellIndex
    cmp eax, CELL_COUNT
    jae invalidIndex
    xor edx, edx
    mov ecx, BOARD_COLS
    div ecx
    mov ecx, pRow
    mov [ecx], eax
    mov ecx, pCol
    mov [ecx], edx
    mov eax, 1
    ret
invalidIndex:
    xor eax, eax
    ret
IndexToCell ENDP

; AnchorToIndex - wall anchor (row, col) -> wall table index
; in:  gridRow, gridCol
; out: EAX = row * WALL_COLS + col, or NO_ANCHOR if outside
; clobbers: eax, flags
AnchorToIndex PROC, gridRow:DWORD, gridCol:DWORD
    ; anchor rows are one shorter than cell rows: use WALL_COLS, not BOARD_COLS
    invoke IsInsideAnchor, gridRow, gridCol
    test eax, eax
    jz invalidAnchor
    imul eax, gridRow, WALL_COLS
    add eax, gridCol
    ret
invalidAnchor:
    mov eax, NO_ANCHOR
    ret
AnchorToIndex ENDP

; ClearBoard - fill a wall table with WALL_NONE
; in:  pWalls (WALL_COUNT bytes)
; out: none
; clobbers: eax, ecx, flags (DF cleared)
ClearBoard PROC USES edi, pWalls:PTR BYTE
    mov edi, pWalls
    mov ecx, WALL_COUNT
    mov al, WALL_NONE
    cld
    rep stosb
    ret
ClearBoard ENDP

; GetWallAt - read one anchor; out-of-range anchors read as empty
; in:  pWalls, gridRow, gridCol
; out: EAX = WALL_HORIZONTAL, WALL_VERTICAL or WALL_NONE
; clobbers: eax, edx, flags
GetWallAt PROC, pWalls:PTR BYTE, gridRow:DWORD, gridCol:DWORD
    ; returning WALL_NONE outside the table lets edge lookups skip bounds checks
    invoke AnchorToIndex, gridRow, gridCol
    cmp eax, NO_ANCHOR
    je outsideWallTable
    mov edx, pWalls
    movzx eax, BYTE PTR [edx+eax]
    ret
outsideWallTable:
    mov eax, WALL_NONE
    ret
GetWallAt ENDP

; WriteWall - write a wall into an empty anchor (caller has validated it)
; in:  pWalls, gridRow, gridCol, wallKind
; out: EAX = 1 written, 0 rejected (bad kind, range or slot taken)
; clobbers: eax, ecx, edx, flags
WriteWall PROC, pWalls:PTR BYTE, gridRow:DWORD, gridCol:DWORD, wallKind:DWORD
    ; overlap with neighbours and path blocking are checked by Rules, not here
    cmp wallKind, WALL_HORIZONTAL
    je checkWallSlot
    cmp wallKind, WALL_VERTICAL
    jne rejectWrite
checkWallSlot:
    invoke AnchorToIndex, gridRow, gridCol
    cmp eax, NO_ANCHOR
    je rejectWrite
    mov edx, pWalls
    cmp BYTE PTR [edx+eax], WALL_NONE
    jne rejectWrite
    mov ecx, wallKind
    mov [edx+eax], cl
    mov eax, 1
    ret
rejectWrite:
    xor eax, eax
    ret
WriteWall ENDP

; IsWallBetween - 1 if a wall sits on the edge shared by two adjacent cells
; in:  pWalls, fromCell, toCell
; out: EAX = 1 wall, 0 open or not adjacent
; clobbers: eax, ecx, edx, flags
IsWallBetween PROC USES esi edi, pWalls:PTR BYTE, fromCell:DWORD, toCell:DWORD
    LOCAL gridRow:DWORD, gridCol:DWORD
    ; use the upper/left cell as the base, then check the two anchors that can cover that edge

    mov esi, fromCell
    mov edi, toCell
    cmp esi, edi
    jbe cellsOrdered
    xchg esi, edi
cellsOrdered:
    cmp edi, CELL_COUNT
    jae noSharedWall
    invoke IndexToCell, esi, ADDR gridRow, ADDR gridCol
    sub edi, esi
    cmp edi, BOARD_COLS
    je checkHorizontal
    cmp edi, 1
    jne noSharedWall

    ; a difference of 1 can also be the end of one row and the start of the next
    cmp gridCol, BOARD_COLS - 1
    je noSharedWall
    invoke GetWallAt, pWalls, gridRow, gridCol
    cmp eax, WALL_VERTICAL
    je foundWall
    dec gridRow
    invoke GetWallAt, pWalls, gridRow, gridCol
    cmp eax, WALL_VERTICAL
    je foundWall
    jmp noSharedWall

checkHorizontal:
    invoke GetWallAt, pWalls, gridRow, gridCol
    cmp eax, WALL_HORIZONTAL
    je foundWall
    dec gridCol
    invoke GetWallAt, pWalls, gridRow, gridCol
    cmp eax, WALL_HORIZONTAL
    jne noSharedWall
foundWall:
    mov eax, 1
    ret
noSharedWall:
    xor eax, eax
    ret
IsWallBetween ENDP

; GetOpenNeighbor - one step in a direction, ignoring pawns
; in:  pWalls, fromCell, direction
; out: EAX = neighbour cell, or NO_CELL if bad direction, off board or walled
; clobbers: eax, ecx, edx, flags
GetOpenNeighbor PROC USES esi, pWalls:PTR BYTE, fromCell:DWORD, direction:DWORD
    LOCAL gridRow:DWORD, gridCol:DWORD

    invoke IndexToCell, fromCell, ADDR gridRow, ADDR gridCol
    test eax, eax
    jz noNeighbor
    cmp direction, DIR_UP
    je stepUp
    cmp direction, DIR_RIGHT
    je stepRight
    cmp direction, DIR_DOWN
    je stepDown
    cmp direction, DIR_LEFT
    jne noNeighbor
    dec gridCol
    jmp checkNeighbor
stepUp:
    dec gridRow
    jmp checkNeighbor
stepRight:
    inc gridCol
    jmp checkNeighbor
stepDown:
    inc gridRow
checkNeighbor:
    invoke CellToIndex, gridRow, gridCol
    cmp eax, NO_CELL
    je noNeighbor
    mov esi, eax
    invoke IsWallBetween, pWalls, fromCell, esi
    test eax, eax
    jnz noNeighbor
    mov eax, esi
    ret
noNeighbor:
    mov eax, NO_CELL
    ret
GetOpenNeighbor ENDP

; IsOnEdge - 1 if the cell lies on the given side of the board
; in:  cellIndex, direction (DIR_*)
; out: EAX = 1 on that edge, 0 otherwise or invalid input
; clobbers: eax, ecx, edx, flags
IsOnEdge PROC, cellIndex:DWORD, direction:DWORD
    LOCAL gridRow:DWORD, gridCol:DWORD

    invoke IndexToCell, cellIndex, ADDR gridRow, ADDR gridCol
    test eax, eax
    jz notOnEdge
    mov eax, gridRow
    xor edx, edx                ; EDX = edge value to compare with
    cmp direction, DIR_UP
    je compareEdge
    mov edx, BOARD_ROWS - 1
    cmp direction, DIR_DOWN
    je compareEdge
    mov eax, gridCol
    xor edx, edx
    cmp direction, DIR_LEFT
    je compareEdge
    mov edx, BOARD_COLS - 1
    cmp direction, DIR_RIGHT
    jne notOnEdge
compareEdge:
    cmp eax, edx
    sete al
    movzx eax, al
    ret
notOnEdge:
    xor eax, eax
    ret
IsOnEdge ENDP

; player id -> goal edge. Seats are fixed, so the goal depends on the id only.
.data
    goalSideTable   DWORD P1_GOAL_SIDE, P2_GOAL_SIDE, P3_GOAL_SIDE, P4_GOAL_SIDE
.code

; IsGoalCell - 1 if the cell is on the player's goal edge
; in:  playerId (0..MAX_PLAYERS-1), cellIndex
; out: EAX = 1 goal reached, 0 not yet or invalid input
; clobbers: eax, ecx, edx, flags
IsGoalCell PROC, playerId:DWORD, cellIndex:DWORD
    ; 2P: same as comparing the goal row. 4P: P3/P4 compare the goal column; BFS needs no change
    mov eax, playerId
    cmp eax, MAX_PLAYERS
    jae outsideGoal
    mov eax, goalSideTable[eax*TYPE DWORD]
    invoke IsOnEdge, cellIndex, eax
    ret
outsideGoal:
    xor eax, eax
    ret
IsGoalCell ENDP
