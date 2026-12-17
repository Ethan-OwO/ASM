; Net: the TCP connection to the relay, 4-byte message framing and the GameAction codec.
; Knows Winsock, not the screen or the rules: the codec only checks message syntax,
; and ApplyAction decides whether a received move or wall is legal.

; Winsock 2 lives in ws2_32.dll. It is loaded at run time with LoadLibraryA/GetProcAddress,
; because the course toolkit has no ws2_32.lib: with INCLUDELIB the link step of make.bat fails.
; Each function is then called through a pointer typed with its prototype, so INVOKE still
; checks the arguments. Parameters are given by type only: C names such as "name", "type"
; and "addr" are MASM reserved words.
IFNDEF LoadLibraryA
    LoadLibraryA PROTO, :PTR BYTE
ENDIF
IFNDEF GetProcAddress
    GetProcAddress PROTO, :DWORD, :PTR BYTE
ENDIF

WsStartupProc   TYPEDEF PROTO :DWORD, :PTR BYTE
WsHostProc      TYPEDEF PROTO :PTR BYTE
WsSocketProc    TYPEDEF PROTO :DWORD, :DWORD, :DWORD
WsConnectProc   TYPEDEF PROTO :DWORD, :PTR NetAddress, :DWORD
WsTransferProc  TYPEDEF PROTO :DWORD, :PTR BYTE, :DWORD, :DWORD
WsSelectProc    TYPEDEF PROTO :DWORD, :PTR NetSocketSet, :PTR NetSocketSet, :PTR NetSocketSet, :PTR NetTimeout
WsCloseProc     TYPEDEF PROTO :DWORD
PWsStartup      TYPEDEF PTR WsStartupProc
PWsHost         TYPEDEF PTR WsHostProc
PWsSocket       TYPEDEF PTR WsSocketProc
PWsConnect      TYPEDEF PTR WsConnectProc
PWsTransfer     TYPEDEF PTR WsTransferProc
PWsSelect       TYPEDEF PTR WsSelectProc
PWsClose        TYPEDEF PTR WsCloseProc

.data
    netSocket       DWORD INVALID_SOCKET
    netSeat         DWORD NO_PLAYER     ; your seat in the online game on screen; NO_PLAYER when local
    netCloseReason  DWORD NETR_NONE     ; why the last online game ended (NETR_*)
    netStarted      DWORD 0             ; 1 after ws2_32.dll is loaded and WSAStartup succeeded
    netPending      DWORD 0             ; bytes of the next message already received
    netInBuffer     BYTE NET_MSG_LEN DUP(?)
    netQuitMessage  BYTE "Q__", 0Ah
    wsaInfo         BYTE WSADATA_SIZE DUP(?)
    ws2DllName      BYTE "ws2_32.dll",0
    ; export names and the pointers they fill, in the same order
    wsNames         BYTE "WSAStartup",0, "gethostbyname",0, "socket",0, "connect",0
                    BYTE "send",0, "recv",0, "select",0, "closesocket",0, 0
    wsStartup       PWsStartup 0
    wsHostByName    PWsHost 0
    wsSocket        PWsSocket 0
    wsConnect       PWsConnect 0
    wsSend          PWsTransfer 0
    wsRecv          PWsTransfer 0
    wsSelect        PWsSelect 0
    wsCloseSocket   PWsClose 0

.code
; EncodeAction - write a move or wall as a 4-byte message (M40 / H34 / V34 + LF)
; in:  pAction (read only), pMsg (NET_MSG_LEN bytes)
; out: EAX = 1 encoded, 0 not a move or wall, or out of range
; clobbers: eax, ecx, edx, flags
EncodeAction PROC USES esi edi, pAction:PTR GameAction, pMsg:PTR BYTE
    mov esi, pAction
    mov edi, pMsg
    mov BYTE PTR [edi + 3], 0Ah
    mov eax, [esi].GameAction.actKind
    cmp eax, ACTION_MOVE
    je encodeMove
    cmp eax, ACTION_WALL
    je encodeWall
    jmp encodeFailed

encodeMove:
    mov eax, [esi].GameAction.actCell
    cmp eax, CELL_COUNT
    jae encodeFailed
    mov BYTE PTR [edi], 'M'
    ; two decimal digits: the quotient of cell / 10 and the remainder
    xor edx, edx
    mov ecx, 10
    div ecx
    add al, '0'
    mov [edi + 1], al
    add dl, '0'
    mov [edi + 2], dl
    jmp encodeDone

encodeWall:
    mov al, 'H'
    cmp [esi].GameAction.actWall, WALL_HORIZONTAL
    je wallLetterReady
    mov al, 'V'
    cmp [esi].GameAction.actWall, WALL_VERTICAL
    jne encodeFailed
wallLetterReady:
    mov [edi], al
    mov eax, [esi].GameAction.actRow
    cmp eax, WALL_ROWS
    jae encodeFailed
    add al, '0'
    mov [edi + 1], al
    mov eax, [esi].GameAction.actCol
    cmp eax, WALL_COLS
    jae encodeFailed
    add al, '0'
    mov [edi + 2], al
encodeDone:
    mov eax, 1
    ret
encodeFailed:
    xor eax, eax
    ret
EncodeAction ENDP

; DecodeMessage - turn a message from another player into a GameAction
; in:  pMsg (NET_MSG_LEN bytes), pAction (out)
; out: EAX = ACTION_MOVE or ACTION_WALL (pAction filled), ACTION_QUIT for Q, ACTION_NONE if malformed
; clobbers: eax, ecx, edx, flags
DecodeMessage PROC USES esi edi, pMsg:PTR BYTE, pAction:PTR GameAction
    ; syntax only; a well-formed but illegal action is caught by ApplyAction
    mov esi, pMsg
    mov edi, pAction
    cmp BYTE PTR [esi + 3], 0Ah
    jne decodeBad
    movzx eax, BYTE PTR [esi]
    cmp al, 'Q'
    je decodeQuit
    ; digit - '0' compared unsigned against 10 also rejects characters below '0',
    ; because their difference wraps around to a huge unsigned number
    movzx ecx, BYTE PTR [esi + 1]
    sub ecx, '0'
    cmp ecx, 10
    jae decodeBad
    movzx edx, BYTE PTR [esi + 2]
    sub edx, '0'
    cmp edx, 10
    jae decodeBad
    cmp al, 'M'
    je decodeMove
    cmp al, 'H'
    jne checkVertical
    mov eax, WALL_HORIZONTAL
    jmp decodeWall
checkVertical:
    cmp al, 'V'
    jne decodeBad
    mov eax, WALL_VERTICAL
decodeWall:
    mov [edi].GameAction.actKind, ACTION_WALL
    mov [edi].GameAction.actRow, ecx
    mov [edi].GameAction.actCol, edx
    mov [edi].GameAction.actWall, eax
    mov eax, ACTION_WALL
    ret
decodeMove:
    imul ecx, ecx, 10
    add ecx, edx
    mov [edi].GameAction.actKind, ACTION_MOVE
    mov [edi].GameAction.actCell, ecx
    mov eax, ACTION_MOVE
    ret
decodeQuit:
    mov eax, ACTION_QUIT
    ret
decodeBad:
    mov eax, ACTION_NONE
    ret
DecodeMessage ENDP

; NetClose - close the connection if one is open (netSeat is kept for the menus)
; in:  none
; out: none
; clobbers: eax, ecx, edx, flags
NetClose PROC
    cmp netSocket, INVALID_SOCKET
    je closeDone
    invoke wsCloseSocket, netSocket
    mov netSocket, INVALID_SOCKET
closeDone:
    mov netPending, 0
    ret
NetClose ENDP

; NetSendBytes - send a whole buffer to the relay
; in:  pData, byteCount
; out: EAX = 1 sent, 0 not connected or the connection failed
; clobbers: eax, ecx, edx, flags
NetSendBytes PROC USES ebx esi, pData:PTR BYTE, byteCount:DWORD
    ; send may accept only part of the buffer; keep sending the rest
    mov esi, pData
    mov ebx, byteCount
sendMore:
    test ebx, ebx
    jz sendDone
    cmp netSocket, INVALID_SOCKET
    je sendFailed
    invoke wsSend, netSocket, esi, ebx, 0
    test eax, eax
    jle sendFailed                  ; SOCKET_ERROR is -1; 0 would loop forever
    add esi, eax
    sub ebx, eax
    jmp sendMore
sendDone:
    mov eax, 1
    ret
sendFailed:
    xor eax, eax
    ret
NetSendBytes ENDP

; NetLoadWinsock - load ws2_32.dll, look up the functions and start Winsock (once)
; in:  none
; out: EAX = 1 ready, 0 the DLL, a function or WSAStartup failed
; clobbers: eax, ecx, edx, flags
NetLoadWinsock PROC USES ebx esi edi
    cmp netStarted, 0
    jne winsockLoaded
    invoke LoadLibraryA, ADDR ws2DllName
    test eax, eax
    jz loadFailed
    mov ebx, eax                    ; module handle
    ; walk the zero-separated name list; the empty name at the end stops the loop
    mov esi, OFFSET wsNames
    mov edi, OFFSET wsStartup
    cld
nextExport:
    cmp BYTE PTR [esi], 0
    je exportsLoaded
    invoke GetProcAddress, ebx, esi
    test eax, eax
    jz loadFailed
    mov [edi], eax
    add edi, TYPE DWORD
skipName:
    lodsb
    test al, al
    jnz skipName
    jmp nextExport
exportsLoaded:
    ; WSAStartup returns 0 on success, an error code otherwise
    invoke wsStartup, WINSOCK_VERSION, ADDR wsaInfo
    test eax, eax
    jnz loadFailed
    mov netStarted, 1
winsockLoaded:
    mov eax, 1
    ret
loadFailed:
    xor eax, eax
    ret
NetLoadWinsock ENDP

; NetConnect - resolve the server and open a TCP connection to it
; in:  pHost (zero-terminated name or dotted address), port (1..65535)
; out: EAX = RESULT_OK (netSocket open) or NETERR_WINSOCK / NETERR_HOST / NETERR_CONNECT
; clobbers: eax, ecx, edx, flags
NetConnect PROC USES ebx, pHost:PTR BYTE, port:DWORD
    LOCAL server:NetAddress

    call NetClose
    call NetLoadWinsock
    test eax, eax
    jz failWinsock
    ; gethostbyname takes names and dotted addresses alike and returns a hostent,
    ; whose h_addr_list is a NULL-terminated list of pointers to 4-byte IPv4 addresses
    invoke wsHostByName, pHost
    test eax, eax
    jz failHost
    mov eax, [eax + HOSTENT_ADDR_LIST]
    mov eax, [eax]
    test eax, eax
    jz failHost
    mov eax, [eax]                  ; already in network byte order
    mov server.addrIp, eax
    mov server.addrFamily, AF_INET
    ; the port goes on the wire big-endian, but x86 stores the low byte first:
    ; swapping the two bytes of AX is htons()
    mov eax, port
    xchg al, ah
    mov server.addrPort, ax
    lea edx, server.addrZero
    mov DWORD PTR [edx], 0
    mov DWORD PTR [edx + 4], 0

    invoke wsSocket, AF_INET, SOCK_STREAM, IPPROTO_TCP
    cmp eax, INVALID_SOCKET
    je failConnect
    mov ebx, eax
    ; blocking connect: returns 0 when the server accepted, SOCKET_ERROR otherwise
    invoke wsConnect, ebx, ADDR server, SIZEOF NetAddress
    test eax, eax
    jnz failSocket
    mov netSocket, ebx
    mov netPending, 0
    mov eax, RESULT_OK
    ret
failSocket:
    invoke wsCloseSocket, ebx
failConnect:
    mov eax, NETERR_CONNECT
    ret
failHost:
    mov eax, NETERR_HOST
    ret
failWinsock:
    mov eax, NETERR_WINSOCK
    ret
NetConnect ENDP

; NetLeave - end the online session: tell the others you left if still connected, then close
; in:  none
; out: none
; clobbers: eax, ecx, edx, flags
NetLeave PROC
    cmp netSocket, INVALID_SOCKET
    je leaveClosed
    invoke NetSendBytes, OFFSET netQuitMessage, NET_MSG_LEN
leaveClosed:
    call NetClose
    mov netSeat, NO_PLAYER
    ret
NetLeave ENDP

; NetSendAction - send a committed move or wall to the other players
; in:  pAction (read only)
; out: EAX = 1 sent, 0 failed
; clobbers: eax, ecx, edx, flags
NetSendAction PROC, pAction:PTR GameAction
    LOCAL message[NET_MSG_LEN]:BYTE
    invoke EncodeAction, pAction, ADDR message
    test eax, eax
    jz sendActionDone
    invoke NetSendBytes, ADDR message, NET_MSG_LEN
sendActionDone:
    ret
NetSendAction ENDP

; NetPollMessage - wait up to timeoutMs for data and collect one 4-byte message
; in:  pMsg (NET_MSG_LEN bytes), timeoutMs
; out: EAX = NET_POLL_MESSAGE (pMsg filled), NET_POLL_IDLE or NET_POLL_CLOSED
; clobbers: eax, ecx, edx, flags
NetPollMessage PROC USES esi edi, pMsg:PTR BYTE, timeoutMs:DWORD
    LOCAL readSet:NetSocketSet, waitTime:NetTimeout

    cmp netSocket, INVALID_SOCKET
    je pollClosed
    ; select sleeps until the socket has data or the time is up. A plain recv would block
    ; until the other player moves, and Esc or a dead connection could not be noticed.
    mov readSet.setCount, 1
    mov eax, netSocket
    mov readSet.setSocket, eax
    mov eax, timeoutMs
    xor edx, edx
    mov ecx, 1000
    div ecx
    mov waitTime.toSeconds, eax
    imul edx, edx, 1000
    mov waitTime.toMicros, edx
    invoke wsSelect, 0, ADDR readSet, 0, 0, ADDR waitTime
    cmp eax, SOCKET_ERROR
    je pollClosed
    test eax, eax
    jz pollIdle

    ; TCP is a byte stream: one recv may return part of a message, or the start of the next.
    ; Ask only for the bytes this message still lacks, so later messages wait in the socket.
    mov ecx, NET_MSG_LEN
    sub ecx, netPending
    mov edx, OFFSET netInBuffer
    add edx, netPending
    invoke wsRecv, netSocket, edx, ecx, 0
    test eax, eax
    jle pollClosed                  ; 0 = closed by the relay, SOCKET_ERROR = failed
    add netPending, eax
    cmp netPending, NET_MSG_LEN
    jb pollIdle
    mov netPending, 0
    mov esi, OFFSET netInBuffer
    mov edi, pMsg
    mov ecx, NET_MSG_LEN
    cld
    rep movsb
    mov eax, NET_POLL_MESSAGE
    ret
pollIdle:
    mov eax, NET_POLL_IDLE
    ret
pollClosed:
    mov eax, NET_POLL_CLOSED
    ret
NetPollMessage ENDP
