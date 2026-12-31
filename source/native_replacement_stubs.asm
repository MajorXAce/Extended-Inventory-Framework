; Replacement 019: the two mid-function seams of the native group replacement.
; These are TEMPLATES. The installer copies each one into its own block next to game.dll, fills the two address
; slots at its end, and registers an unwind record built from the game's own record for the interrupted
; function. So each template must be position independent, and its first instruction must be the only change to rsp.
; The stock body rsp is 16-byte aligned at both sites; 70h keeps it aligned for the call.
; The 3Eh (DS) prefix on each final jump changes nothing when it runs. Without it Windows' unwinder reads
; "add rsp,70h; jmp" as a function exit and skips the interrupted game function's saved registers.
option casemap:none
PUBLIC r019_victim_stub, r019_victim_tail, r019_victim_target, r019_victim_resume, r019_victim_stub_end
PUBLIC r019_store_stub, r019_store_tail, r019_store_target, r019_store_resume, r019_store_stub_end
.code

SAVE_VOLATILE MACRO
    mov [rsp+30h], rax
    mov [rsp+38h], rcx
    mov [rsp+40h], rdx
    mov [rsp+48h], r8
    mov [rsp+50h], r9
    mov [rsp+58h], r10
    mov [rsp+60h], r11
ENDM
RESTORE_VOLATILE MACRO
    mov rax, [rsp+30h]
    mov rcx, [rsp+38h]
    mov rdx, [rsp+40h]
    mov r8,  [rsp+48h]
    mov r9,  [rsp+50h]
    mov r10, [rsp+58h]
    mov r11, [rsp+60h]
ENDM

; Replaces 9AE0F9 "mov edi,[r9+8]; jmp 9AE109". r9 actor row, ebx actor, r12d role, ebp incoming, r13 manager.
; C: uint32 operand(manager,row,owner,role,incoming,stock) -> edi.
r019_victim_stub LABEL PROC
    sub rsp, 70h
    SAVE_VOLATILE
    mov edi, dword ptr [r9+8]
    mov dword ptr [rsp+20h], ebp
    mov dword ptr [rsp+28h], edi
    mov rcx, r13
    mov rdx, r9
    mov r8d, ebx
    mov r9d, r12d
    call qword ptr [r019_victim_target]
    mov edi, eax
    RESTORE_VOLATILE
    add rsp, 70h
r019_victim_tail LABEL PROC
    db 3Eh
    jmp qword ptr [r019_victim_resume]
r019_victim_target LABEL QWORD
    dq 0
r019_victim_resume LABEL QWORD
    dq 0
r019_victim_stub_end LABEL PROC

; Replaces 9AA491 "mov [rcx+8],esi; jmp 9AA49D". rcx actor row, esi incoming, r12 manager. rdx stays live.
; C: void store(cell,incoming,manager); it performs the stock store unless the victim was substituted.
r019_store_stub LABEL PROC
    sub rsp, 70h
    SAVE_VOLATILE
    lea rcx, [rcx+8]
    mov edx, esi
    mov r8, r12
    call qword ptr [r019_store_target]
    RESTORE_VOLATILE
    add rsp, 70h
r019_store_tail LABEL PROC
    db 3Eh
    jmp qword ptr [r019_store_resume]
r019_store_target LABEL QWORD
    dq 0
r019_store_resume LABEL QWORD
    dq 0
r019_store_stub_end LABEL PROC
END
