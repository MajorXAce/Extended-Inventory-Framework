option casemap:none
EXTERN extra_snapshot_original:QWORD
EXTERN extra_snapshot_enter:PROC
EXTERN extra_snapshot_leave:PROC
EXTERN extra_snapshot_unwind:PROC
PUBLIC extra_snapshot_bridge
.code
extra_snapshot_bridge PROC FRAME:extra_snapshot_unwind
 sub rsp, 0E8h
 .allocstack 0E8h
 ; The handler reads this slot only after this prologue.
 mov qword ptr [rsp+0B0h], 0
 .endprolog
 mov rax, [rsp+110h]
 mov [rsp+20h], rax
 mov rax, [rsp+118h]
 mov [rsp+28h], rax
 mov rax, [rsp+120h]
 mov [rsp+30h], rax
 mov rax, [rsp+128h]
 mov [rsp+38h], rax
 mov rax, [rsp+130h]
 mov [rsp+40h], rax
 mov [rsp+90h], rcx
 mov [rsp+98h], rdx
 mov [rsp+0A0h], r8
 mov [rsp+0A8h], r9
 mov rdx, r8
 mov r8, [rsp+0E8h]
 call extra_snapshot_enter
 mov [rsp+0B0h], rax
 mov rcx, [rsp+90h]
 mov rdx, [rsp+98h]
 mov r8, [rsp+0A0h]
 mov r9, [rsp+0A8h]
 call qword ptr [extra_snapshot_original]
 mov [rsp+50h], rax
 mov [rsp+58h], rdx
 movdqu [rsp+60h], xmm0
 movdqu [rsp+70h], xmm1
 pushfq
 pop rax
 mov [rsp+80h], rax
 lea rcx, [rsp+0B0h]
 call extra_snapshot_leave
 mov rax, [rsp+80h]
 push rax
 popfq
 mov rax, [rsp+50h]
 mov rdx, [rsp+58h]
 movdqu xmm0, [rsp+60h]
 movdqu xmm1, [rsp+70h]
 lea rsp, [rsp+0E8h]
 ret
extra_snapshot_bridge ENDP
END
