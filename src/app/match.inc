; Match: the game loop. Sits above every other module and connects action sources to GameManager.
;
;   draw -> GetNextAction (by current player's source) -> ApplyAction -> win check
;
; Rules and commit never know where an action came from; to change sources, edit playerSource:
;   local 2P   every seat SOURCE_LOCAL
;   local 4P   same, but InitializeGame gets PLAYERS_4P
;   online     own seat SOURCE_LOCAL, other seats SOURCE_REMOTE
.data
    playerSource    DWORD MAX_PLAYERS DUP(SOURCE_LOCAL)

.code
; GetNextAction - get the next action from the current player's source
; in:  pGame (read only), pAction (in: the rejected previous action or ACTION_NONE; out: next action)
; out: none; fills pAction
; clobbers: eax, ecx, edx, flags
GetNextAction PROC, pGame:PTR GameState, pAction:PTR GameAction
    ; dispatch by compare instead of a function pointer: an indirect INVOKE needs a
    ; TYPEDEF PROTO, and there are only two or three sources
    mov edx, pGame
    mov eax, [edx].GameState.currentPlayer
    cmp eax, MAX_PLAYERS
    jae sourceUnavailable
    mov eax, playerSource[eax*TYPE DWORD]
    cmp eax, SOURCE_LOCAL
    jne sourceUnavailable
    invoke ReadLocalAction, pGame, pAction
    ret
sourceUnavailable:
    ; SOURCE_REMOTE: the online version calls ReadRemoteAction(pGame, pAction) here
    mov edx, pAction
    mov [edx].GameAction.actKind, ACTION_QUIT
    ret
GetNextAction ENDP

; RunMatch - play one game until someone wins or the player quits
; in:  mode (MODE_LOCAL_2P or MODE_LOCAL_4P)
; out: EAX = MODE_QUIT to exit the application, or nonzero to return to main menu
; clobbers: eax, ecx, edx, flags
RunMatch PROC, mode:DWORD
    LOCAL action:GameAction, lastError:DWORD, seatCount:DWORD
    ; illegal actions leave the game unchanged; the same player is simply asked again

    mov seatCount, PLAYERS_2P
    cmp mode, MODE_LOCAL_2P
    je localSeats
    cmp mode, MODE_LOCAL_4P
    jne backToMenu
    mov seatCount, PLAYERS_4P
localSeats:
    mov ecx, MAX_PLAYERS
setSource:
    mov playerSource[ecx*TYPE DWORD - TYPE DWORD], SOURCE_LOCAL
    loop setSource

startNewGame:
    mov lastError, RESULT_OK
    invoke InitializeGame, ADDR gameData, seatCount

matchLoop:
    invoke DrawBoard, ADDR gameData
    cmp lastError, RESULT_OK
    jne showActionError
    ; nothing was rejected: the next player starts from a fresh selection
    mov action.actKind, ACTION_NONE
    jmp askAction
showActionError:
    ; action still holds the rejected try, so a rejected wall can be reopened in place
    invoke DrawActionMessage, lastError
askAction:
    invoke GetNextAction, ADDR gameData, ADDR action
    mov lastError, RESULT_OK
    cmp action.actKind, ACTION_NEW_GAME
    je startNewGame
    cmp action.actKind, ACTION_QUIT
    je backToMenu
    cmp action.actKind, ACTION_EXIT_APP
    je exitApp
    invoke ApplyAction, ADDR gameData, ADDR action
    mov lastError, eax
    ; online: if EAX = RESULT_OK and the mover is SOURCE_LOCAL, send the action to the peer here
    cmp gameData.winner, NO_PLAYER
    je matchLoop

    invoke DrawBoard, ADDR gameData
    invoke ShowGameOverMenu, gameData.winner
    cmp eax, CMD_NEW_GAME
    je startNewGame
    cmp eax, CMD_QUIT
    je exitApp
backToMenu:
    mov eax, 1
    ret
exitApp:
    mov eax, COLOR_TEXT
    call SetTextColor
    call Clrscr
    mov eax, MODE_QUIT
    ret
RunMatch ENDP
