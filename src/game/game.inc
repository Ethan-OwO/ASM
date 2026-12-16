; GameManager: the only module that commits changes to the real game.
; No keyboard, no network: every action comes in as a GameAction through ApplyAction,
; so local, 4P and online games share one commit path.

; InitializeGame - reset a game for 2 or 4 players
; in:  pGame, playerCount (PLAYERS_2P or PLAYERS_4P)
; out: EAX = RESULT_OK, or ERR_BAD_PLAYER_COUNT (pGame untouched)
; clobbers: eax, ecx, edx, flags
InitializeGame PROC USES esi edi, pGame:PTR GameState, playerCount:DWORD
    cmp playerCount, PLAYERS_2P
    je countValid
    cmp playerCount, PLAYERS_4P
    je countValid
    mov eax, ERR_BAD_PLAYER_COUNT
    ret
countValid:
    mov esi, pGame
    lea edx, [esi].GameState.wallAt
    invoke ClearBoard, edx
    ; rules only read wallAt. Empty anchors have no owner; P1's id 0 cannot mean empty.
    lea edi, [esi].GameState.wallOwner
    mov ecx, WALL_COUNT
    mov al, OWNER_NONE
    cld
    rep stosb
    lea edx, [esi].GameState.players
    invoke ResetPlayers, edx, playerCount
    mov eax, playerCount
    mov [esi].GameState.playerCount, eax
    mov [esi].GameState.currentPlayer, FIRST_PLAYER
    mov [esi].GameState.winner, NO_PLAYER
    mov eax, RESULT_OK
    ret
InitializeGame ENDP

; Next seat in 4P, indexed by the current seat. Seats are top, bottom, left, right,
; so clockwise on screen is P2 (bottom) -> P3 (left) -> P1 (top) -> P4 (right) -> P2.
.data
    nextSeat4P      DWORD PLAYER_FOUR, PLAYER_THREE, PLAYER_ONE, PLAYER_TWO
.code

; AdvanceTurn - pass the turn to the next player (2P alternates, 4P goes clockwise)
; in:  pGame
; out: none
; clobbers: eax, edx, flags
AdvanceTurn PROC, pGame:PTR GameState
    mov edx, pGame
    mov eax, [edx].GameState.currentPlayer
    cmp [edx].GameState.playerCount, PLAYERS_4P
    jne nextInOrder
    cmp eax, PLAYERS_4P
    jae nextInOrder
    mov eax, nextSeat4P[eax*TYPE DWORD]
    jmp turnChosen
nextInOrder:
    ; (current + 1) mod playerCount, done as increment-and-wrap instead of div:
    ; no EDX setup and no divide-by-zero if playerCount is 0
    inc eax
    cmp eax, [edx].GameState.playerCount
    jb turnChosen
    xor eax, eax
turnChosen:
    mov [edx].GameState.currentPlayer, eax
    ret
AdvanceTurn ENDP

; ApplyAction - validate and commit the current player's action, then check the win or pass the turn
; in:  pGame, pAction (GameAction, read only)
; out: EAX = RESULT_OK, a Rules error, ERR_BAD_ACTION or ERR_GAME_OVER; on error the game is unchanged
; clobbers: eax, ecx, edx, flags
ApplyAction PROC USES ebx esi edi, pGame:PTR GameState, pAction:PTR GameAction
    ; Move: ValidateMove -> MovePlayer -> goal edge? record winner (no turn change) : next turn.
    ; Wall: ValidateWall -> WriteWall + owner + SpendWall -> next turn.
    ; Always acts for currentPlayer, so the action source never passes a player id.
    mov esi, pGame
    mov edi, pAction
    cmp [esi].GameState.winner, NO_PLAYER
    jne actionGameOver
    mov ebx, [esi].GameState.currentPlayer
    mov eax, [edi].GameAction.actKind
    cmp eax, ACTION_MOVE
    je applyMove
    cmp eax, ACTION_WALL
    je applyWall
    mov eax, ERR_BAD_ACTION
    ret

applyMove:
    mov ecx, [edi].GameAction.actCell
    invoke ValidateMove, esi, ebx, ecx
    cmp eax, RESULT_OK
    jne actionDone
    lea edx, [esi].GameState.players
    mov ecx, [edi].GameAction.actCell
    invoke MovePlayer, edx, ebx, ecx
    mov ecx, [edi].GameAction.actCell
    invoke IsGoalCell, ebx, ecx
    test eax, eax
    jz passTurn
    ; check the win before passing the turn; the winner keeps it
    mov [esi].GameState.winner, ebx
    mov eax, RESULT_OK
    ret

applyWall:
    mov eax, [edi].GameAction.actRow
    mov ecx, [edi].GameAction.actCol
    mov edx, [edi].GameAction.actWall
    invoke ValidateWall, esi, ebx, eax, ecx, edx
    cmp eax, RESULT_OK
    jne actionDone
    lea edx, [esi].GameState.wallAt
    mov eax, [edi].GameAction.actRow
    mov ecx, [edi].GameAction.actCol
    invoke WriteWall, edx, eax, ecx, [edi].GameAction.actWall
    invoke AnchorToIndex, [edi].GameAction.actRow, [edi].GameAction.actCol
    mov [esi+eax].GameState.wallOwner, bl
    lea edx, [esi].GameState.players
    invoke SpendWall, edx, ebx

passTurn:
    invoke AdvanceTurn, esi
    mov eax, RESULT_OK
actionDone:
    ret
actionGameOver:
    mov eax, ERR_GAME_OVER
    ret
ApplyAction ENDP
