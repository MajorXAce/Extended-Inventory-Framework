; EIF-SAMPLES-RAGDOLL-079. Entered by the CALL that replaces "cmp r13d,4 / jne A980D3" at A98142 (see
; samples_restart_site.h). At entry: r13d current slot, edi the character's id, r14 the character.
;   slot 4                        return (continues at A98148, as the game did)
;   the Samples container in hand ebx = the item, continue at A981A3 (the game checks it and calls A98230)
;   anything else                 continue at A980D3, as the game did
; r11 is not live at any of the three (each path writes it before reading it, or never does), so it carries the answer.
option casemap:none
EXTERN srg_item:PROC
EXTERN srg_leave_at:QWORD
EXTERN srg_ready_at:QWORD
PUBLIC srg_restart_bridge
.code
srg_restart_bridge PROC FRAME
    sub rsp, 0C8h
    .allocstack 0C8h
    .endprolog
    cmp r13d, 4
    je grenade
    mov [rsp+028h], rax
    mov [rsp+030h], rcx
    mov [rsp+038h], rdx
    mov [rsp+040h], r8
    mov [rsp+048h], r9
    mov [rsp+050h], r10
    movaps [rsp+060h], xmm0
    movaps [rsp+070h], xmm1
    movaps [rsp+080h], xmm2
    movaps [rsp+090h], xmm3
    movaps [rsp+0A0h], xmm4
    movaps [rsp+0B0h], xmm5
    mov ecx, r13d                   ; slot
    mov edx, edi                    ; character
    call srg_item
    mov r11, qword ptr [srg_leave_at]
    test eax, eax
    jz go
    mov ebx, eax
    mov r11, qword ptr [srg_ready_at]
go:
    mov [rsp+0C8h], r11             ; the return address
    movaps xmm5, [rsp+0B0h]
    movaps xmm4, [rsp+0A0h]
    movaps xmm3, [rsp+090h]
    movaps xmm2, [rsp+080h]
    movaps xmm1, [rsp+070h]
    movaps xmm0, [rsp+060h]
    mov r10, [rsp+050h]
    mov r9, [rsp+048h]
    mov r8, [rsp+040h]
    mov rdx, [rsp+038h]
    mov rcx, [rsp+030h]
    mov rax, [rsp+028h]
grenade:
    add rsp, 0C8h
    ret
srg_restart_bridge ENDP
END
