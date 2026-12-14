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
    winnerText      BYTE "  Winner: P",0

.code
; GetNextAction - get the next action from the current player's source
; in:  pGame (read only), pAction (output)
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
; in:  mode (MODE_LOCAL_2P; other modes return at once for now)
; out: none
; clobbers: eax, ecx, edx, flags
RunMatch PROC, mode:DWORD
    LOCAL action:GameAction
    ; illegal actions leave the game unchanged; the same player is simply asked again

    cmp mode, MODE_LOCAL_2P
    jne matchDone
    mov ecx, MAX_PLAYERS
setSource:
    mov playerSource[ecx*TYPE DWORD - TYPE DWORD], SOURCE_LOCAL
    loop setSource
    invoke InitializeGame, ADDR gameData, PLAYERS_2P

matchLoop:
    invoke DrawBoard, ADDR gameData
    invoke GetNextAction, ADDR gameData, ADDR action
    cmp action.actKind, ACTION_QUIT
    je matchDone
    invoke ApplyAction, ADDR gameData, ADDR action
    ; online: if EAX = RESULT_OK and the mover is SOURCE_LOCAL, send the action to the peer here
    cmp gameData.winner, NO_PLAYER
    je matchLoop

    invoke DrawBoard, ADDR gameData
    mov edx, OFFSET winnerText
    call WriteString
    mov eax, gameData.winner
    inc eax                     ; ids start at 0; the screen shows P1, P2
    call WriteDec
    call Crlf
    call WaitMsg
matchDone:
    ret
RunMatch ENDP
