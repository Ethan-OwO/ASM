; Online: join a room on the relay before a match, and read the other players' actions during it.
; Uses Net for the connection and the back buffer for the screen; never changes gameData.
; Every screen here is composed in full from the lobby state below and presented in one write,
; so a resize or a failed write can always redraw it.
;
;   menu 3 -> JoinOnlineGame (player count, server, room) -> JOIN -> wait for S<seat><count>
;   during the match, SOURCE_REMOTE seats -> ReadRemoteAction -> GameAction
IFNDEF GetTickCount
GetTickCount PROTO STDCALL
ENDIF
IFNDEF Sleep
Sleep PROTO STDCALL, milliseconds:DWORD
ENDIF

.data
    onlineTitle     BYTE "CROSSGRID  ONLINE",0
    askPlayersText  BYTE "Players (2 or 4, Esc: back): ",0
    askServerText   BYTE "Server (Enter: ",0
    askServerTail   BYTE "): ",0
    askRoomText     BYTE "Room (1-8 letters or digits, Enter: back): ",0
    inputCursor     BYTE "_",0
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
    waitForText     BYTE "Waiting for ",0
    waitTailText    BYTE "s    Esc  Pause",0
    spinnerGlyphs   BYTE "|/-", 5Ch     ; 5Ch is a backslash
    introRoomText   BYTE "Room ",0
    introFullText   BYTE " is full. The match is starting.",0
    introSeatText   BYTE "You are     ",0
    introGoalText   BYTE "Your goal   reach the ",0
    introFirstText  BYTE "First turn  ",0
    introYouText    BYTE "(you)",0
    introSkipText   BYTE "Press any key to start now.",0
    edgeTop         BYTE "top edge",0
    edgeRight       BYTE "right edge",0
    edgeBottom      BYTE "bottom edge",0
    edgeLeft        BYTE "left edge",0
    edgeBySide      DWORD OFFSET edgeTop, OFFSET edgeRight, OFFSET edgeBottom, OFFSET edgeLeft  ; DIR_*
    ; the room code is copied right after the prefix, so the two read as one title string
    roomTitle       BYTE "CROSSGRID - Room "
    roomTitleCode   BYTE NET_ROOM_MAX + 1 DUP(0)
    peerLeftText    BYTE "A player left the match. Press any key.",0
    lostText        BYTE "Connection to the server lost. Press any key.",0
    desyncText      BYTE "Out of sync with the other players. Press any key.",0
    defaultHost     BYTE NET_DEFAULT_HOST,0
    joinPrefix      BYTE "JOIN "
    hostInput       BYTE NET_HOST_MAX + 1 DUP(0)    ; as typed; empty means defaultHost
    connectHost     BYTE NET_HOST_MAX + 1 DUP(0)    ; split in place by ParsePort
    roomInput       BYTE NET_ROOM_MAX + 1 DUP(0)
    joinLine        BYTE SIZEOF joinPrefix + NET_ROOM_MAX + 3 DUP(?)
    ; lobby state read by DrawLobby
    lobbyStage      DWORD LOBBY_PLAYERS
    lobbyPlayers    DWORD 0         ; 0 until chosen
    lobbyRoomError  DWORD 0         ; 1 shows badRoomText
    lobbyStatus     DWORD 0         ; 0, OFFSET connectingText, or OFFSET waitRoomText (waiting line)
    lobbyError      DWORD 0         ; error text shown with anyKeyText, or 0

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

; DrawLobby - compose and present the whole lobby screen from the lobby state
; in:  none
; out: none
; clobbers: eax, ecx, edx, flags
DrawLobby PROC
    call ClearBackBuffer
    invoke PrintAt, MENU_X, MENU_Y, COLOR_TITLE, ADDR onlineTitle
    invoke PrintAt, MENU_X, MENU_Y + 2, COLOR_TEXT, ADDR askPlayersText
    cmp lobbyPlayers, 0
    je playersCursor
    invoke PutNumberAt, eax, MENU_Y + 2, COLOR_TEXT, lobbyPlayers
    jmp drawServer
playersCursor:
    invoke PrintAt, eax, MENU_Y + 2, COLOR_TEXT, ADDR inputCursor
drawServer:
    cmp lobbyStage, LOBBY_SERVER
    jb drawLobbyStatus
    invoke PrintAt, MENU_X, MENU_Y + 3, COLOR_TEXT, ADDR askServerText
    invoke PrintAt, eax, MENU_Y + 3, COLOR_TEXT, ADDR defaultHost
    invoke PrintAt, eax, MENU_Y + 3, COLOR_TEXT, ADDR askServerTail
    invoke PrintAt, eax, MENU_Y + 3, COLOR_TEXT, ADDR hostInput
    cmp lobbyStage, LOBBY_SERVER
    jne drawRoom
    invoke PrintAt, eax, MENU_Y + 3, COLOR_TEXT, ADDR inputCursor
    jmp drawLobbyStatus
drawRoom:
    invoke PrintAt, MENU_X, MENU_Y + 4, COLOR_TEXT, ADDR askRoomText
    invoke PrintAt, eax, MENU_Y + 4, COLOR_TEXT, ADDR roomInput
    cmp lobbyStage, LOBBY_ROOM
    jne drawLobbyStatus
    invoke PrintAt, eax, MENU_Y + 4, COLOR_TEXT, ADDR inputCursor
    cmp lobbyRoomError, 0
    je drawLobbyStatus
    invoke PrintAt, MENU_X, MENU_Y + 5, COLOR_INVALID, ADDR badRoomText
drawLobbyStatus:
    mov edx, lobbyStatus
    test edx, edx
    jz drawError
    cmp edx, OFFSET waitRoomText
    je drawWaiting
    invoke PrintAt, MENU_X, MENU_Y + 7, COLOR_MUTED, edx
    jmp drawError
drawWaiting:
    invoke PrintAt, MENU_X, MENU_Y + 7, COLOR_TEXT, ADDR waitRoomText
    invoke PrintAt, eax, MENU_Y + 7, COLOR_TEXT, ADDR roomInput
    invoke PrintAt, eax, MENU_Y + 7, COLOR_TEXT, ADDR waitRoomTail
drawError:
    cmp lobbyError, 0
    je lobbyComposed
    invoke PrintAt, MENU_X, MENU_Y + 9, COLOR_INVALID, lobbyError
    invoke PrintAt, MENU_X, MENU_Y + 10, COLOR_TEXT, ADDR anyKeyText
lobbyComposed:
    call PresentFrame
    ret
DrawLobby ENDP

; ReadLobbyKey - redraw the lobby, then wait for a key; window changes only redraw
; in:  none
; out: EAX = key (bit 16 set, AL = ASCII code, AH = scan code) or CMD_INPUT_ERROR
; clobbers: eax, ecx, edx, flags
ReadLobbyKey PROC
redrawLobby:
    call DrawLobby
waitLobbyKey:
    call ReadKeyEvent
    cmp eax, CMD_INPUT_ERROR
    je lobbyKeyDone
    cmp eax, KEY_RESIZE
    je lobbyResized
    push eax
    ; a resize may also come without an event: check once per key, like the main menu
    call RefreshLayout
    pop eax
lobbyKeyDone:
    ret
lobbyResized:
    call RefreshLayout
    jmp redrawLobby
ReadLobbyKey ENDP

; ReadLobbyLine - edit one line of text in the lobby (typed characters, Backspace, Enter, Esc)
; in:  pText (buffer shown by DrawLobby, maxLength + 1 bytes), maxLength
; out: EAX = length after Enter, or -1 after Esc or an input error
; clobbers: eax, ecx, edx, flags
ReadLobbyLine PROC USES ebx esi, pText:PTR BYTE, maxLength:DWORD
    mov esi, pText
    xor ebx, ebx
    mov BYTE PTR [esi], 0
nextLineKey:
    call ReadLobbyKey
    cmp eax, CMD_INPUT_ERROR
    je lineCancelled
    cmp al, 0Dh                 ; Enter
    je lineDone
    cmp al, 1Bh                 ; Esc
    je lineCancelled
    cmp al, 08h                 ; Backspace
    je eraseChar
    ; printable ASCII only; arrows and other special keys have AL = 0
    cmp al, ' '
    jb nextLineKey
    cmp al, '~'
    ja nextLineKey
    cmp ebx, maxLength
    jae nextLineKey
    mov [esi + ebx], al
    inc ebx
    mov BYTE PTR [esi + ebx], 0
    jmp nextLineKey
eraseChar:
    test ebx, ebx
    jz nextLineKey
    dec ebx
    mov BYTE PTR [esi + ebx], 0
    jmp nextLineKey
lineDone:
    mov eax, ebx
    ret
lineCancelled:
    mov eax, -1
    ret
ReadLobbyLine ENDP

; ShowLobbyError - close the connection, say why joining failed and wait for a key
; in:  pText
; out: none
; clobbers: eax, ecx, edx, flags
ShowLobbyError PROC, pText:PTR BYTE
    call NetClose
    mov lobbyStatus, 0
    mov eax, pText
    mov lobbyError, eax
    call ReadLobbyKey
    mov lobbyError, 0
    ret
ShowLobbyError ENDP

; WaitForStart - wait until the relay fills the room and assigns your seat
; in:  playerCount (as sent in JOIN)
; out: EAX = 1 started (netSeat set), 0 cancelled with Esc or refused (message shown)
; clobbers: eax, ecx, edx, flags
WaitForStart PROC, playerCount:DWORD
    LOCAL reply[NET_MSG_LEN]:BYTE
redrawWaiting:
    call DrawLobby
waitReply:
    invoke NetPollMessage, ADDR reply, NET_POLL_MS
    cmp eax, NET_POLL_MESSAGE
    je gotReply
    cmp eax, NET_POLL_CLOSED
    je serverGone
    ; between polls: Esc cancels, a resize redraws, other keys are dropped
    call PeekKeyEvent
    test eax, eax
    jz waitReply
    cmp eax, KEY_RESIZE
    je waitResized
    cmp al, 1Bh
    jne waitReply
    call NetClose
    xor eax, eax
    ret
waitResized:
    call RefreshLayout
    jmp redrawWaiting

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

; ShowSeatIntro - show your seat, colour and goal for a moment before the first turn
; in:  none (netSeat, roomInput)
; out: none
; clobbers: eax, ecx, edx, flags
ShowSeatIntro PROC USES ebx
    LOCAL shownAt:DWORD

    ; an action that arrives meanwhile simply waits in the socket buffer
    invoke GetTickCount
    mov shownAt, eax
    mov ebx, netSeat
drawIntro:
    call ClearBackBuffer
    invoke PrintAt, MENU_X, MENU_Y, COLOR_TITLE, ADDR onlineTitle
    invoke PrintAt, MENU_X, MENU_Y + 2, COLOR_TEXT, ADDR introRoomText
    invoke PrintAt, eax, MENU_Y + 2, COLOR_TEXT, ADDR roomInput
    invoke PrintAt, eax, MENU_Y + 2, COLOR_TEXT, ADDR introFullText
    invoke PrintAt, MENU_X, MENU_Y + 4, COLOR_TEXT, ADDR introSeatText
    invoke PrintAt, eax, MENU_Y + 4, playerInk[ebx*TYPE DWORD], playerNames[ebx*TYPE DWORD]
    invoke PrintAt, MENU_X, MENU_Y + 5, COLOR_TEXT, ADDR introGoalText
    mov ecx, goalSideTable[ebx*TYPE DWORD]
    invoke PrintAt, eax, MENU_Y + 5, playerInk[ebx*TYPE DWORD], edgeBySide[ecx*TYPE DWORD]
    invoke PrintAt, MENU_X, MENU_Y + 6, COLOR_TEXT, ADDR introFirstText
    invoke PrintAt, eax, MENU_Y + 6, playerInk[FIRST_PLAYER*TYPE DWORD], playerNames[FIRST_PLAYER*TYPE DWORD]
    cmp ebx, FIRST_PLAYER
    jne introHint
    invoke PrintAt, eax, MENU_Y + 6, COLOR_TEXT, ADDR introYouText
introHint:
    invoke PrintAt, MENU_X, MENU_Y + 8, COLOR_MUTED, ADDR introSkipText
    call PresentFrame
waitIntro:
    call PeekKeyEvent
    cmp eax, KEY_RESIZE
    je introResized
    test eax, eax
    jnz introDone               ; the key is used up here, so it cannot move a pawn
    invoke GetTickCount
    sub eax, shownAt            ; unsigned difference: still right after the 49-day wrap
    cmp eax, INTRO_MS
    jae introDone
    invoke Sleep, INTRO_POLL_MS
    jmp waitIntro
introResized:
    call RefreshLayout
    jmp drawIntro
introDone:
    ret
ShowSeatIntro ENDP

; JoinOnlineGame - ask for player count, server and room, connect, and wait for the game to start
; in:  none
; out: EAX = player count (connected, netSeat set), or 0 to go back to the main menu
; clobbers: eax, ecx, edx, flags
JoinOnlineGame PROC USES ebx esi edi
    LOCAL port:DWORD

    mov lobbyStage, LOBBY_PLAYERS
    mov lobbyPlayers, 0
    mov lobbyRoomError, 0
    mov lobbyStatus, 0
    mov lobbyError, 0
    mov hostInput[0], 0
    mov roomInput[0], 0
    call RefreshLayout
readPlayers:
    call ReadLobbyKey
    cmp eax, CMD_INPUT_ERROR
    je joinCancelled
    cmp al, 1Bh
    je joinCancelled
    mov lobbyPlayers, PLAYERS_2P
    cmp al, '2'
    je playersChosen
    mov lobbyPlayers, PLAYERS_4P
    cmp al, '4'
    je playersChosen
    mov lobbyPlayers, 0
    jmp readPlayers
playersChosen:
    mov lobbyStage, LOBBY_SERVER
    invoke ReadLobbyLine, ADDR hostInput, NET_HOST_MAX
    cmp eax, -1
    je joinCancelled
    ; ParsePort splits its text, so work on a copy and keep hostInput as typed
    mov esi, OFFSET hostInput
    mov ecx, SIZEOF hostInput
    test eax, eax
    jnz copyHost
    mov esi, OFFSET defaultHost
    mov ecx, SIZEOF defaultHost
copyHost:
    mov edi, OFFSET connectHost
    cld
    rep movsb
    invoke ParsePort, ADDR connectHost
    mov port, eax
    test eax, eax
    jz portRejected
    cmp connectHost[0], 0       ; ":7777" has no host
    jne askRoom
portRejected:
    invoke ShowLobbyError, ADDR badPortText
    jmp joinCancelled

askRoom:
    mov lobbyStage, LOBBY_ROOM
    invoke ReadLobbyLine, ADDR roomInput, NET_ROOM_MAX
    cmp eax, -1
    je joinCancelled
    test eax, eax
    jz joinCancelled
    mov ebx, eax                ; room code length
    invoke IsRoomCode, ADDR roomInput, ebx
    mov lobbyRoomError, 1
    test eax, eax
    jz askRoom
    mov lobbyRoomError, 0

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
    mov eax, lobbyPlayers
    add al, '0'
    mov [edi + 1], al
    mov BYTE PTR [edi + 2], 0Ah
    add edi, 3
    sub edi, OFFSET joinLine

    mov lobbyStage, LOBBY_JOIN
    mov lobbyStatus, OFFSET connectingText
    call DrawLobby
    invoke NetConnect, ADDR connectHost, port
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
    mov lobbyStatus, OFFSET waitRoomText
    invoke WaitForStart, lobbyPlayers
    test eax, eax
    jz joinCancelled
    mov esi, OFFSET roomInput
    mov edi, OFFSET roomTitleCode
    mov ecx, SIZEOF roomInput
    cld
    rep movsb
    invoke SetWindowTitle, ADDR roomTitle
    call ShowSeatIntro
    mov eax, lobbyPlayers
    ret
joinCancelled:
    xor eax, eax
    ret
JoinOnlineGame ENDP

; DrawRemoteWait - present the board with "Waiting for <player> <spinner> <seconds>s"
; in:  pGame (read only), waitStart (GetTickCount when the wait began)
; out: EAX = spinner step shown (elapsed / SPIN_STEP_MS)
; clobbers: eax, ecx, edx, flags
DrawRemoteWait PROC USES ebx esi, pGame:PTR GameState, waitStart:DWORD
    LOCAL elapsed:DWORD, step:DWORD

    invoke GetTickCount
    sub eax, waitStart
    mov elapsed, eax
    xor edx, edx
    mov ecx, SPIN_STEP_MS
    div ecx
    mov step, eax
    invoke DrawBoardSelection, pGame, NULL, RESULT_OK
    cmp layoutReady, 0
    jne composeWait
    invoke DrawFooterMessage, COLOR_MUTED, ADDR waitTurnText
    jmp presentWait
composeWait:
    mov edx, pGame
    mov esi, [edx].GameState.currentPlayer
    invoke PrintAt, ORIGIN_X, footerY, COLOR_MUTED, ADDR waitForText
    invoke PrintAt, eax, footerY, playerInk[esi*TYPE DWORD], playerNames[esi*TYPE DWORD]
    mov ebx, eax
    ; four spinner glyphs; AND 3 is step mod 4
    mov ecx, step
    and ecx, 3
    movzx ecx, spinnerGlyphs[ecx]
    invoke PaintBlock, ebx, footerY, 1, 1, COLOR_TITLE, ecx
    add ebx, 3
    mov eax, elapsed
    xor edx, edx
    mov ecx, 1000
    div ecx
    invoke PutNumberAt, ebx, footerY, COLOR_MUTED, eax
    invoke PrintAt, eax, footerY, COLOR_MUTED, ADDR waitTailText
presentWait:
    call PresentFrame
    mov eax, step
    ret
DrawRemoteWait ENDP

; ReadRemoteAction - wait for the current player's action to arrive from the relay
; in:  pGame (read only), pAction (out; the previous contents are ignored)
; out: none; pAction = move or wall, ACTION_QUIT / ACTION_EXIT_APP (you left from the pause menu),
;      or ACTION_NET_CLOSED with netCloseReason set
; clobbers: eax, ecx, edx, flags
ReadRemoteAction PROC USES edi, pGame:PTR GameState, pAction:PTR GameAction
    LOCAL message[NET_MSG_LEN]:BYTE, waitStart:DWORD, shownStep:DWORD

    mov edi, pAction
    invoke GetTickCount
    mov waitStart, eax
showWaiting:
    invoke DrawRemoteWait, pGame, waitStart
    mov shownStep, eax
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
    jz checkSpinner
    cmp eax, KEY_RESIZE
    je waitResized
    cmp al, 1Bh
    jne waitLoop
    ; the pause menu blocks; messages that arrive meanwhile wait in the socket buffer
    invoke ShowMatchMenu, pGame, NULL, MENU_PAUSE
    cmp eax, CMD_MAIN_MENU
    je leaveMatch
    cmp eax, CMD_QUIT
    je exitApp
    jmp showWaiting
waitResized:
    call RefreshLayout
    jmp showWaiting
checkSpinner:
    ; redraw only when the spinner moves on, not after every 50 ms poll
    invoke GetTickCount
    sub eax, waitStart
    xor edx, edx
    mov ecx, SPIN_STEP_MS
    div ecx
    cmp eax, shownStep
    jne showWaiting
    jmp waitLoop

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
; in:  pGame (read only), reason (NETR_*)
; out: none
; clobbers: eax, ecx, edx, flags
ShowNetworkEnd PROC USES esi, pGame:PTR GameState, reason:DWORD
    mov esi, OFFSET lostText
    cmp reason, NETR_PEER_LEFT
    jne checkDesync
    mov esi, OFFSET peerLeftText
checkDesync:
    cmp reason, NETR_DESYNC
    jne showReason
    mov esi, OFFSET desyncText
showReason:
    invoke DrawBoardSelection, pGame, NULL, RESULT_OK
    invoke DrawFooterMessage, COLOR_INVALID, esi
    call PresentFrame
    call ReadKeyEvent
    cmp eax, KEY_RESIZE
    jne reasonSeen
    call RefreshLayout
    jmp showReason
reasonSeen:
    ret
ShowNetworkEnd ENDP
