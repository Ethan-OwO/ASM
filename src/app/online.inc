; Online: join a room on the relay before a match, and read the other players' actions during it.
; Uses Net for the connection and Renderer for messages; never changes gameData.
;
;   menu 3 -> JoinOnlineGame (player count, server, room) -> JOIN -> wait for S<seat><count>
;   during the match, SOURCE_REMOTE seats -> ReadRemoteAction -> GameAction
.data
    onlineTitle     BYTE "CROSSGRID  ONLINE",0
    askPlayersText  BYTE "Players (2 or 4, Esc: back): ",0
    askServerText   BYTE "Server (Enter: ",0
    askServerTail   BYTE "): ",0
    askRoomText     BYTE "Room (1-8 letters or digits, Enter: back): ",0
    badRoomText     BYTE "Use 1 to 8 letters or digits.",0
    connectingText  BYTE "Connecting to the server...",0
    waitRoomText    BYTE "Room ",0
    waitRoomTail    BYTE ": waiting for the other players.   Esc  Cancel",0
    anyKeyText      BYTE "Press any key to return to the menu.",0
    badPortText     BYTE "The port after ':' must be a number from 1 to 65535.",0
    winsockText     BYTE "Winsock could not start.",0
    hostFailText    BYTE "Server not found. Check the address.",0
    connectFailText BYTE "Cannot connect to the server.",0
    roomFullText    BYTE "That room is already playing. Pick another code.",0
    roomCountText   BYTE "That room is waiting for a different player count.",0
    refusedText     BYTE "The server refused to start the game.",0
    serverGoneText  BYTE "The server closed the connection.",0
    waitTurnText    BYTE "Waiting for the other player...   Esc  Pause",0
    peerLeftText    BYTE "A player left the match. Press any key.",0
    lostText        BYTE "Connection to the server lost. Press any key.",0
    desyncText      BYTE "Out of sync with the other players. Press any key.",0
    defaultHost     BYTE NET_DEFAULT_HOST,0
    joinPrefix      BYTE "JOIN "
    hostInput       BYTE NET_HOST_MAX + 1 DUP(0)
    roomInput       BYTE NET_ROOM_MAX + 2 DUP(0)    ; one spare byte to notice a 9th character
    joinLine        BYTE SIZEOF joinPrefix + NET_ROOM_MAX + 3 DUP(?)

.code
; ParsePort - split "host:port" in place and read the port
; in:  pText (zero-terminated; a ':' is replaced by 0)
; out: EAX = port, NET_DEFAULT_PORT when there is no ':', 0 if not a number from 1 to 65535
; clobbers: eax, edx, flags
ParsePort PROC USES esi, pText:PTR BYTE
    mov esi, pText
findColon:
    mov al, [esi]
    test al, al
    jz noPortGiven
    inc esi
    cmp al, ':'
    jne findColon
    mov BYTE PTR [esi - 1], 0
    ; port = port * 10 + digit; stop as soon as it passes 65535 so it cannot overflow
    xor eax, eax
readPortDigit:
    movzx edx, BYTE PTR [esi]
    test edx, edx
    jz portRead
    sub edx, '0'
    cmp edx, 10
    jae badPort
    imul eax, eax, 10
    add eax, edx
    cmp eax, 65535
    ja badPort
    inc esi
    jmp readPortDigit
portRead:
    test eax, eax               ; empty or 0
    jz badPort
    ret
noPortGiven:
    mov eax, NET_DEFAULT_PORT
    ret
badPort:
    xor eax, eax
    ret
ParsePort ENDP

; IsRoomCode - check a typed room code: 1..NET_ROOM_MAX letters or digits
; in:  pText, textLength
; out: EAX = 1 valid, 0 not
; clobbers: eax, ecx, flags
IsRoomCode PROC USES esi, pText:PTR BYTE, textLength:DWORD
    mov ecx, textLength
    test ecx, ecx
    jz notRoomCode
    cmp ecx, NET_ROOM_MAX
    ja notRoomCode
    mov esi, pText
checkRoomChar:
    mov al, [esi]
    cmp al, '0'
    jb notRoomCode
    cmp al, '9'
    jbe roomCharOk
    ; ASCII letters differ from their capitals only in bit 5, so clearing it folds a-z onto A-Z
    and al, 0DFh
    cmp al, 'A'
    jb notRoomCode
    cmp al, 'Z'
    ja notRoomCode
roomCharOk:
    inc esi
    loop checkRoomChar
    mov eax, 1
    ret
notRoomCode:
    xor eax, eax
    ret
IsRoomCode ENDP

; ShowLobbyError - close the connection, say why joining failed and wait for a key
; in:  pText
; out: none
; clobbers: eax, ecx, edx, flags
ShowLobbyError PROC, pText:PTR BYTE
    call NetClose
    invoke PrintAt, MENU_X, MENU_Y + 9, COLOR_INVALID, pText
    invoke PrintAt, MENU_X, MENU_Y + 10, COLOR_TEXT, ADDR anyKeyText
    call ReadKeyEvent
    ret
ShowLobbyError ENDP

; WaitForStart - wait until the relay fills the room and assigns your seat
; in:  playerCount (as sent in JOIN)
; out: EAX = 1 started (netSeat set), 0 cancelled with Esc or refused (message shown)
; clobbers: eax, ecx, edx, flags
WaitForStart PROC, playerCount:DWORD
    LOCAL reply[NET_MSG_LEN]:BYTE
waitReply:
    invoke NetPollMessage, ADDR reply, NET_POLL_MS
    cmp eax, NET_POLL_MESSAGE
    je gotReply
    cmp eax, NET_POLL_CLOSED
    je serverGone
    ; between polls: Esc cancels, other keys are dropped
    call PeekKeyEvent
    test eax, eax
    jz waitReply
    cmp al, 1Bh
    jne waitReply
    call NetClose
    xor eax, eax
    ret

gotReply:
    ; S<seat><count>: seats follow the join order
    cmp reply[0], 'S'
    jne notStarted
    cmp reply[3], 0Ah
    jne refused
    movzx eax, reply[2]
    sub eax, '0'
    cmp eax, playerCount
    jne refused
    movzx edx, reply[1]
    sub edx, '0'
    cmp edx, eax                ; unsigned: a character below '0' is rejected too
    jae refused
    mov netSeat, edx
    mov eax, 1
    ret

notStarted:
    ; E<code>_: F room already playing, N different player count
    cmp reply[0], 'E'
    jne refused
    mov edx, OFFSET roomFullText
    cmp reply[1], 'F'
    je showRefusal
    mov edx, OFFSET roomCountText
    cmp reply[1], 'N'
    je showRefusal
refused:
    mov edx, OFFSET refusedText
showRefusal:
    invoke ShowLobbyError, edx
    xor eax, eax
    ret
serverGone:
    invoke ShowLobbyError, ADDR serverGoneText
    xor eax, eax
    ret
WaitForStart ENDP

; JoinOnlineGame - ask for player count, server and room, connect, and wait for the game to start
; in:  none
; out: EAX = player count (connected, netSeat set), or 0 to go back to the main menu
; clobbers: eax, ecx, edx, flags
JoinOnlineGame PROC USES ebx esi edi
    LOCAL players:DWORD, port:DWORD

    mov eax, COLOR_TEXT
    call SetTextColor
    call Clrscr
    invoke PrintAt, MENU_X, MENU_Y, COLOR_TITLE, ADDR onlineTitle
    invoke PrintAt, MENU_X, MENU_Y + 2, COLOR_TEXT, ADDR askPlayersText
readPlayers:
    call ReadKeyEvent
    cmp al, 1Bh
    je joinCancelled
    mov players, PLAYERS_2P
    cmp al, '2'
    je playersChosen
    mov players, PLAYERS_4P
    cmp al, '4'
    je playersChosen
    jmp readPlayers
playersChosen:
    call WriteChar              ; echo the digit after the prompt

    ; server: Irvine ReadString echoes the typing and returns the length in EAX
    invoke PrintAt, MENU_X, MENU_Y + 3, COLOR_TEXT, ADDR askServerText
    mov edx, OFFSET defaultHost
    call WriteString
    mov edx, OFFSET askServerTail
    call WriteString
    mov edx, OFFSET hostInput
    mov ecx, NET_HOST_MAX
    call ReadString
    test eax, eax
    jnz hostTyped
    mov esi, OFFSET defaultHost
    mov edi, OFFSET hostInput
    mov ecx, SIZEOF defaultHost
    cld
    rep movsb
hostTyped:
    invoke ParsePort, ADDR hostInput
    mov port, eax
    test eax, eax
    jz portRejected
    cmp hostInput[0], 0         ; ":7777" has no host
    jne askRoom
portRejected:
    invoke ShowLobbyError, ADDR badPortText
    jmp joinCancelled

askRoom:
    invoke PrintAt, MENU_X, MENU_Y + 4, COLOR_TEXT, ADDR clearFooterLine
    invoke PrintAt, MENU_X, MENU_Y + 4, COLOR_TEXT, ADDR askRoomText
    mov edx, OFFSET roomInput
    mov ecx, NET_ROOM_MAX + 1
    call ReadString
    test eax, eax
    jz joinCancelled
    mov ebx, eax                ; room code length
    invoke IsRoomCode, ADDR roomInput, ebx
    test eax, eax
    jnz roomReady
    invoke PrintAt, MENU_X, MENU_Y + 5, COLOR_INVALID, ADDR badRoomText
    jmp askRoom

roomReady:
    invoke PrintAt, MENU_X, MENU_Y + 5, COLOR_TEXT, ADDR clearFooterLine
    ; build "JOIN <room> <players>" + LF; EDI ends up as the line length
    cld
    mov edi, OFFSET joinLine
    mov esi, OFFSET joinPrefix
    mov ecx, SIZEOF joinPrefix
    rep movsb
    mov esi, OFFSET roomInput
    mov ecx, ebx
    rep movsb
    mov BYTE PTR [edi], ' '
    mov eax, players
    add al, '0'
    mov [edi + 1], al
    mov BYTE PTR [edi + 2], 0Ah
    add edi, 3
    sub edi, OFFSET joinLine

    invoke PrintAt, MENU_X, MENU_Y + 7, COLOR_MUTED, ADDR connectingText
    invoke NetConnect, ADDR hostInput, port
    cmp eax, RESULT_OK
    je connected
    mov edx, OFFSET connectFailText
    cmp eax, NETERR_HOST
    jne checkWinsock
    mov edx, OFFSET hostFailText
checkWinsock:
    cmp eax, NETERR_WINSOCK
    jne showConnectError
    mov edx, OFFSET winsockText
showConnectError:
    invoke ShowLobbyError, edx
    jmp joinCancelled

connected:
    invoke NetSendBytes, ADDR joinLine, edi
    test eax, eax
    jnz joinSent
    invoke ShowLobbyError, ADDR serverGoneText
    jmp joinCancelled
joinSent:
    invoke PrintAt, MENU_X, MENU_Y + 7, COLOR_TEXT, ADDR clearFooterLine
    invoke PrintAt, MENU_X, MENU_Y + 7, COLOR_TEXT, ADDR waitRoomText
    mov edx, OFFSET roomInput
    call WriteString
    mov edx, OFFSET waitRoomTail
    call WriteString
    invoke WaitForStart, players
    test eax, eax
    jz joinCancelled
    mov eax, players
    ret
joinCancelled:
    xor eax, eax
    ret
JoinOnlineGame ENDP

; ReadRemoteAction - wait for the current player's action to arrive from the relay
; in:  pGame (read only), pAction (out; the previous contents are ignored)
; out: none; pAction = move or wall, ACTION_QUIT / ACTION_EXIT_APP (you left from the pause menu),
;      or ACTION_NET_CLOSED with netCloseReason set
; clobbers: eax, ecx, edx, flags
ReadRemoteAction PROC USES edi, pGame:PTR GameState, pAction:PTR GameAction
    LOCAL message[NET_MSG_LEN]:BYTE

    mov edi, pAction
showWaiting:
    invoke DrawFooterMessage, COLOR_MUTED, ADDR waitTurnText
waitLoop:
    ; poll the socket for up to NET_POLL_MS, then the keyboard, so neither can starve the other
    invoke NetPollMessage, ADDR message, NET_POLL_MS
    cmp eax, NET_POLL_MESSAGE
    je gotMessage
    cmp eax, NET_POLL_CLOSED
    je connectionLost
    ; keys typed while waiting are dropped, so they cannot leak into your next turn
    call PeekKeyEvent
    test eax, eax
    jz waitLoop
    cmp al, 1Bh
    jne waitLoop
    ; the pause menu blocks; messages that arrive meanwhile wait in the socket buffer
    call ShowPauseMenu
    cmp eax, CMD_MAIN_MENU
    je leaveMatch
    cmp eax, CMD_QUIT
    je exitApp
    invoke DrawBoard, pGame
    jmp showWaiting

gotMessage:
    invoke DecodeMessage, ADDR message, edi
    cmp eax, ACTION_MOVE
    je actionReady
    cmp eax, ACTION_WALL
    je actionReady
    mov netCloseReason, NETR_PEER_LEFT
    cmp eax, ACTION_QUIT
    je networkEnded
    mov netCloseReason, NETR_DESYNC
    jmp networkEnded
connectionLost:
    mov netCloseReason, NETR_LOST
networkEnded:
    mov [edi].GameAction.actKind, ACTION_NET_CLOSED
actionReady:
    ret
leaveMatch:
    mov [edi].GameAction.actKind, ACTION_QUIT
    ret
exitApp:
    mov [edi].GameAction.actKind, ACTION_EXIT_APP
    ret
ReadRemoteAction ENDP

; ShowNetworkEnd - tell the player why the online match ended and wait for a key
; in:  reason (NETR_*)
; out: none
; clobbers: eax, ecx, edx, flags
ShowNetworkEnd PROC, reason:DWORD
    mov edx, OFFSET lostText
    cmp reason, NETR_PEER_LEFT
    jne checkDesync
    mov edx, OFFSET peerLeftText
checkDesync:
    cmp reason, NETR_DESYNC
    jne showReason
    mov edx, OFFSET desyncText
showReason:
    invoke DrawFooterMessage, COLOR_INVALID, edx
    call ReadKeyEvent
    ret
ShowNetworkEnd ENDP
