; EIF-R708 site stubs. Register facts come from the frozen image (R603, R602,
; R601 and the R708 decode). expenditure_site_install.h writes the branches.
EXTERN psh_arm:PROC
EXTERN psh_commit:PROC
EXTERN psh_activation:QWORD
EXTERN psh_loop_activation:QWORD
EXTERN psh_loop_owner:DWORD
PUBLIC psh_start_original
PUBLIC psh_commit_resume
PUBLIC psh_loop_resume

.data
psh_start_original dq 0          ; StartAbility 7CAF40
psh_commit_resume  dq 0          ; 7CB0F7
psh_loop_resume    dq 0          ; 7C898E

.code

; CALL 753CFA retargeted here. EBX = source weapon W (true at this site only,
; which is why 7CAF40 itself must not be detoured for this). RCX, EDX, R8D, R9D
; and the fifth stack argument reach StartAbility unchanged, and the return
; address on the stack stays 753CFF.
psh_start_site PROC FRAME
    push rcx
    .allocstack 8
    push rdx
    .allocstack 8
    push r8
    .allocstack 8
    push r9
    .allocstack 8
    sub rsp, 28h
    .allocstack 28h
    .endprolog
    lea rcx, [rsp+48h]           ; this invocation's entry slot
    mov r9d, ebx                 ; W; EDX already is owner, R8D already is ability
    call psh_arm
    add rsp, 28h
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp qword ptr [psh_start_original]
psh_start_site ENDP

; 7CB0EE..7CB0F6 replaced by a JMP here; the three displaced instructions are
; repeated below. Live at entry: EBX = owner, RSI = ability manager, RSP = entry
; slot - 0D8h (16-byte aligned), [RSP+30h] = ability. Volatile registers are all
; rewritten by native code after this point. The unwind data describes 7CAF40's
; frame, so an exception inside psh_commit still unwinds to StartAbility's caller.
psh_commit_site PROC FRAME
    sub rsp, 20h
    .pushreg rbp
    .pushreg rsi
    .pushreg rdi
    .pushreg r13
    .pushreg r14
    .allocstack 0B0h
    .allocstack 20h
    .savereg rbx, 110h
    .savereg r15, 108h
    .savexmm128 xmm6, 0C0h
    .endprolog
    lea rcx, [rsp+0F8h]          ; the same entry slot psh_arm saw
    mov edx, ebx                 ; owner, before the displaced load overwrites EBX
    mov r8d, dword ptr [rsp+50h] ; ability
    call psh_commit
    add rsp, 20h
    mov ebx, dword ptr [rsp+30h] ; displaced 7CB0EE
    xor eax, eax                 ; displaced 7CB0F2
    xorps xmm1, xmm1             ; displaced 7CB0F4
    jmp qword ptr [psh_commit_resume]
psh_commit_site ENDP

; 7C8989..7C898D (inc esi / cmp esi,r12d) replaced by a JMP here. Runs once per
; row per update, before that row's first tick dispatch. R15 = the row's Q.
; No call, no stack change; RAX is dead here (nothing reads it before writing it)
; and the final cmp leaves the flags the native JA at 7C898E consumes.
psh_loop_site PROC FRAME
    nop
    .pushreg rbp
    .pushreg r13
    .allocstack 1B8h
    .savereg rbx, 1E0h
    .savereg rsi, 1B0h
    .savereg rdi, 1A8h
    .savereg r12, 1A0h
    .savereg r14, 198h
    .savereg r15, 190h
    .savexmm128 xmm6, 180h
    .savexmm128 xmm7, 170h
    .savexmm128 xmm8, 160h
    .savexmm128 xmm9, 150h
    .savexmm128 xmm10, 140h
    .savexmm128 xmm11, 130h
    .savexmm128 xmm12, 120h
    .savexmm128 xmm13, 110h
    .savexmm128 xmm14, 100h
    .savexmm128 xmm15, 0F0h
    .endprolog
    mov eax, dword ptr [r15+8]
    cmp eax, dword ptr [psh_loop_owner]
    jne keep
    mov rax, qword ptr [psh_activation]
    mov qword ptr [psh_loop_activation], rax
keep:
    inc esi
    cmp esi, r12d
    jmp qword ptr [psh_loop_resume]
psh_loop_site ENDP

END
