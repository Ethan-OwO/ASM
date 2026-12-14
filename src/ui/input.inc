; Input: keys -> GameAction (Phase 5; placeholder for now).
; May change UI selection state only (cursor, mode, wall kind), never the real game.
;
; ReadLocalAction is the only entry point and its interface is fixed:
;   GetNextAction in match.inc calls it for SOURCE_LOCAL seats;
;   the online version calls ReadRemoteAction there instead, producing the same GameAction.
;
; Planned for Phase 5 (see docs/ARCHITECTURE.md section 5):
;   ReadCommand       ReadChar -> command (WASD, Enter, F, R, Esc)
;   UpdateSelection   move the cursor within cells or anchors depending on mode, no row wrap
;   ReadLocalAction   read commands until Enter confirms an action or Esc quits

; ReadLocalAction - let the current player pick an action with the keyboard
; in:  pGame (read only; currentPlayer is the one to move), pAction (output)
; out: none; fills pAction
; clobbers: eax, ecx, edx, flags
ReadLocalAction PROC, pGame:PTR GameState, pAction:PTR GameAction
    ; Placeholder: wait for any key and return ACTION_QUIT so the menu flow already works.
    ; Phase 5 replaces the body; keep the name and parameters.
    call ReadChar
    mov edx, pAction
    mov [edx].GameAction.actKind, ACTION_QUIT
    ret
ReadLocalAction ENDP
