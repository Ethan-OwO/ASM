; Match: the game loop. Sits above every other module and connects action sources to GameManager.
;
;   GetNextAction (including local rendering) -> ApplyAction -> win check
;
; Rules and commit never know where an action came from; to change sources, edit playerSource:
;   local 2P   every seat SOURCE_LOCAL
;   local 4P   same, but InitializeGame gets PLAYERS_4P
;   online     own seat (netSeat) SOURCE_LOCAL, other seats SOURCE_REMOTE
;
; Online games are lockstep: every client runs the same rules on its own copy of the game,
; and only actions travel. Your action is sent after your ApplyAction accepted it; a received
; action goes through ApplyAction too, and a rejection means the copies differ (desync).
.data
    playerSource    DWORD MAX_PLAYERS DUP(SOURCE_LOCAL)

.code
; GetNextAction - get the next action from the current player's source
; in:  pGame (read only), pAction (rejected action or ACTION_NONE), errCode
; out: none; fills pAction
; clobbers: eax, ecx, edx, flags
GetNextAction PROC, pGame:PTR GameState, pAction:PTR GameAction, errCode:DWORD
    ; dispatch by compare instead of a function pointer: an indirect INVOKE needs a
    ; TYPEDEF PROTO, and there are only two sources
    mov edx, pGame
    mov eax, [edx].GameState.currentPlayer
    cmp eax, MAX_PLAYERS
    jae sourceUnavailable
    mov eax, playerSource[eax*TYPE DWORD]
    cmp eax, SOURCE_LOCAL
    je localSource
    cmp eax, SOURCE_REMOTE
    jne sourceUnavailable
    invoke ReadRemoteAction, pGame, pAction
    ret
localSource:
    invoke ReadLocalAction, pGame, pAction, errCode
    ret
sourceUnavailable:
    mov edx, pAction
    mov [edx].GameAction.actKind, ACTION_QUIT
    ret
GetNextAction ENDP

; RunMatch - play one game until someone wins or the player quits
; in:  mode (MODE_LOCAL_2P, MODE_LOCAL_4P or MODE_ONLINE)
; out: EAX = MODE_QUIT to exit the application, or nonzero to return to main menu
; clobbers: eax, ecx, edx, flags
RunMatch PROC, mode:DWORD
    LOCAL action:GameAction, lastError:DWORD, seatCount:DWORD, mover:DWORD, moverCell:DWORD
    ; illegal local actions leave the game unchanged; the same player is simply asked again

    mov ecx, MAX_PLAYERS
setSource:
    mov playerSource[ecx*TYPE DWORD - TYPE DWORD], SOURCE_LOCAL
    loop setSource
    mov seatCount, PLAYERS_2P
    cmp mode, MODE_LOCAL_2P
    je startNewGame
    mov seatCount, PLAYERS_4P
    cmp mode, MODE_LOCAL_4P
    je startNewGame
    cmp mode, MODE_ONLINE
    jne backToMenu

    ; online: the relay picks the seats; only netSeat is typed on this keyboard
    call JoinOnlineGame
    test eax, eax
    jz backToMenu
    mov seatCount, eax
    mov ecx, MAX_PLAYERS
setRemote:
    mov playerSource[ecx*TYPE DWORD - TYPE DWORD], SOURCE_REMOTE
    loop setRemote
    mov eax, netSeat
    mov playerSource[eax*TYPE DWORD], SOURCE_LOCAL

startNewGame:
    ; repaint the board with the palette sent again (see PresentFrame)
    call InvalidateFrame
    mov lastError, RESULT_OK
    invoke InitializeGame, ADDR gameData, seatCount
    call ClearLastAction

matchLoop:
    ; Keep a rejected wall's anchor and orientation for the next frame.
    cmp lastError, RESULT_OK
    jne askAction
    mov action.actKind, ACTION_NONE
askAction:
    invoke GetNextAction, ADDR gameData, ADDR action, lastError
    cmp action.actKind, ACTION_NEW_GAME
    je startNewGame             ; local only: the online pause menu has no new game
    cmp action.actKind, ACTION_QUIT
    je backToMenu
    cmp action.actKind, ACTION_EXIT_APP
    je exitApp
    cmp action.actKind, ACTION_NET_CLOSED
    je networkEnded
    mov eax, gameData.currentPlayer
    mov mover, eax
    ; where the mover stands now, for the last-move mark
    imul eax, eax, SIZEOF PlayerState
    lea edx, gameData.players
    mov eax, [edx + eax].PlayerState.cellId
    mov moverCell, eax
    invoke ApplyAction, ADDR gameData, ADDR action
    mov lastError, eax
    cmp eax, RESULT_OK
    jne actionRejected
    invoke NoteLastAction, ADDR action, moverCell
    ; send your own action only once it is committed, so every copy applies the same list
    cmp netSeat, NO_PLAYER
    je checkWinner
    mov eax, mover
    cmp eax, netSeat
    jne checkWinner
    invoke NetSendAction, ADDR action
    test eax, eax
    jnz checkWinner
    mov netCloseReason, NETR_LOST
    jmp networkEnded

actionRejected:
    ; a rejected remote action means the two games are no longer the same: stop, do not guess
    mov eax, mover
    cmp playerSource[eax*TYPE DWORD], SOURCE_REMOTE
    jne matchLoop
    mov netCloseReason, NETR_DESYNC
    jmp networkEnded

checkWinner:
    cmp gameData.winner, NO_PLAYER
    je matchLoop
    ; online: nothing more will be sent, so free the room now (netSeat stays for the menu text)
    call NetClose
    invoke ShowMatchMenu, ADDR gameData, NULL, MENU_GAME_OVER
    cmp eax, CMD_NEW_GAME
    je startNewGame
    cmp eax, CMD_QUIT
    je exitApp
backToMenu:
    call NetLeave
    invoke SetWindowTitle, ADDR appTitle    ; online games show the room in the title
    mov eax, 1
    ret
networkEnded:
    invoke ShowNetworkEnd, ADDR gameData, netCloseReason
    jmp backToMenu
exitApp:
    call NetLeave
    mov eax, MODE_QUIT
    ret
RunMatch ENDP
