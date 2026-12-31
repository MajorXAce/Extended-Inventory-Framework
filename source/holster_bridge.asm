; Holster positions (EIF-HOLSTER-POSITIONS-029). Ported from R845 (December 17); the register use is unchanged.
; Every site is a CALL over native instructions; each entry replays what it replaced.
EXTERN hsp_pickup_key:PROC
EXTERN hsp_stow_key:PROC
EXTERN hsp_pose_rotation:DWORD
EXTERN hsp_pose_position:DWORD
EXTERN hsp_pose_world_cell:QWORD
PUBLIC hsp_has_key_bridge, hsp_node_key_bridge, hsp_angles_bridge, hsp_position_bridge
PUBLIC hsp_stow_key_bridge, hsp_stow_rotation_bridge, hsp_stow_position_bridge

SAVE_VOLATILE MACRO
    mov [rsp+030h], rcx
    mov [rsp+038h], r8
    mov [rsp+040h], r9
    mov [rsp+048h], r10
    mov [rsp+050h], r11
    movaps [rsp+060h], xmm0
    movaps [rsp+070h], xmm1
    movaps [rsp+080h], xmm2
    movaps [rsp+090h], xmm3
    movaps [rsp+0A0h], xmm4
    movaps [rsp+0B0h], xmm5
ENDM
RESTORE_VOLATILE MACRO
    movaps xmm5, [rsp+0B0h]
    movaps xmm4, [rsp+0A0h]
    movaps xmm3, [rsp+090h]
    movaps xmm2, [rsp+080h]
    movaps xmm1, [rsp+070h]
    movaps xmm0, [rsp+060h]
    mov r11, [rsp+050h]
    mov r10, [rsp+048h]
    mov r9, [rsp+040h]
    mov r8, [rsp+038h]
    mov rcx, [rsp+030h]
ENDM

.code
; --- attach at pickup (function holding 8BF9EE). EBX child, ESI holder, R12 weapon definition, R13 row (+4 parent). ---
; 8BF9EE: replaces "mov edx,[r12+1Ch]" before the native HasNode call.
hsp_has_key_bridge PROC FRAME
    sub rsp, 0C8h
    .allocstack 0C8h
    .endprolog
    mov [rsp+0C0h], rax
    SAVE_VOLATILE
    mov eax, [r13+4]
    mov dword ptr [rsp+020h], eax       ; 5th argument: parent
    mov edx, ebx
    mov r8d, esi
    mov r9d, [r12+1Ch]
    mov [rsp+028h], r9d
    call hsp_pickup_key
    ; Caller +40h receives the chosen key; both native exits overwrite it with the Node result or zero.
    mov [rsp+110h], eax
    ; Caller +44h is the assignment flag. Its three padding bytes carry "use the corrected pose" for this
    ; invocation only; the high half of the answer says so.
    and dword ptr [rsp+114h], 0ffh
    mov edx, eax
    shr rax, 32
    jz no_pose
    or dword ptr [rsp+114h], 50484900h
no_pose:
    test edx, edx
    cmovz edx, [rsp+028h]
    RESTORE_VOLATILE
    mov rax, [rsp+0C0h]
    add rsp, 0C8h
    ret
hsp_has_key_bridge ENDP

; 8BFA0A: the same key for the native Node call.
hsp_node_key_bridge PROC
    mov edx, [r12+1Ch]
    cmp dword ptr [rsp+48h], 0
    je node_done
    mov edx, [rsp+48h]
    cmp byte ptr [rsp+4Ch], 0
    je node_done
    and dword ptr [rsp+4Ch], 0ffh       ; the game's other assignment path keeps the stock pose
node_done:
    ret
hsp_node_key_bridge ENDP

; 8BFA29: rotation inputs.
hsp_angles_bridge PROC
    mov eax, [r12+28h]
    xorps xmm6, xmm6
    movsd xmm7, qword ptr [r12+20h]
    cmp dword ptr [rsp+4Ch], 50484900h
    jne angles_done
    cmp dword ptr [rsp+48h], 0
    jne angles_apply
    and dword ptr [rsp+4Ch], 0ffh
    jmp angles_done
angles_apply:
    mov eax, dword ptr [hsp_pose_rotation+8]
    movsd xmm7, qword ptr [hsp_pose_rotation]
angles_done:
    ret
hsp_angles_bridge ENDP

; 8BFBA0: offset inputs.
hsp_position_bridge PROC
    movsd xmm0, qword ptr [r12+2Ch]
    mov [rsp+70h], eax
    cmp dword ptr [rsp+4Ch], 50484900h
    jne position_done
    movss xmm0, dword ptr [hsp_pose_position+8]
    movss dword ptr [rsp+70h], xmm0
    movsd xmm0, qword ptr [hsp_pose_position]
position_done:
    ret
hsp_position_bridge ENDP

; --- stow (8C0280, mode 1). EBX child, EDI holder, EDX stock key, R13 row (+4 parent), R15 weapon definition. ---
; 8C04B7: replaces "mov rax,[rcx+6D8h]" before the native Node call.
hsp_stow_key_bridge PROC FRAME
    sub rsp, 0C8h
    .allocstack 0C8h
    .endprolog
    SAVE_VOLATILE
    mov rax, [rsp+238h]                 ; return address of 8C0280's caller, for the log
    mov [rsp+028h], rax
    mov eax, [r13+4]
    mov dword ptr [rsp+020h], eax       ; 5th argument: parent
    mov r9d, edx
    mov r8d, edi
    mov edx, ebx
    call hsp_stow_key
    mov edx, eax
    shr rax, 32
    mov [rsp+128h], eax                 ; caller +58h: apply the corrected pose
    RESTORE_VOLATILE
    mov rax, [rcx+06D8h]
    add rsp, 0C8h
    ret
hsp_stow_key_bridge ENDP

; 8C051C: rotation inputs.
hsp_stow_rotation_bridge PROC
    mov eax, [r15+28h]
    xorps xmm6, xmm6
    movsd xmm7, qword ptr [r15+20h]
    cmp dword ptr [r15+1Ch], 0
    je stow_rotation_done
    cmp dword ptr [rsp+60h], 1
    jne stow_rotation_done
    mov eax, dword ptr [hsp_pose_rotation+8]
    movsd xmm7, qword ptr [hsp_pose_rotation]
stow_rotation_done:
    ret
hsp_stow_rotation_bridge ENDP

; 8C0685: offset, then replay the world-pointer load.
hsp_stow_position_bridge PROC
    cmp dword ptr [r15+1Ch], 0
    je stow_position_done
    cmp dword ptr [rsp+60h], 1
    jne stow_position_done
    mov rax, qword ptr [hsp_pose_position]
    mov [rsp+68h], rax
    mov eax, dword ptr [hsp_pose_position+8]
    mov [rsp+70h], eax
stow_position_done:
    mov rcx, [hsp_pose_world_cell]
    mov rcx, [rcx]
    ret
hsp_stow_position_bridge ENDP
END
