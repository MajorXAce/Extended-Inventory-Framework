option casemap:none
EXTERN extra_runtime_prepare:PROC
EXTERN extra_runtime_original:QWORD,extra_runtime_continue:QWORD,extra_runtime_refuse:QWORD,extra_runtime_temporary:QWORD
.code
PUBLIC extra_out_bridge
extra_out_bridge PROC
 pushfq
 push rax
 push rcx
 push rdx
 push rbx
 push rbp
 push rsi
 push rdi
 push r8
 push r9
 push r10
 push r11
 push r12
 push r13
 push r14
 push r15
 sub rsp, 120h
 movdqu xmmword ptr [rsp+20h], xmm0
 movdqu xmmword ptr [rsp+30h], xmm1
 movdqu xmmword ptr [rsp+40h], xmm2
 movdqu xmmword ptr [rsp+50h], xmm3
 movdqu xmmword ptr [rsp+60h], xmm4
 movdqu xmmword ptr [rsp+70h], xmm5
 movdqu xmmword ptr [rsp+80h], xmm6
 movdqu xmmword ptr [rsp+90h], xmm7
 movdqu xmmword ptr [rsp+0A0h], xmm8
 movdqu xmmword ptr [rsp+0B0h], xmm9
 movdqu xmmword ptr [rsp+0C0h], xmm10
 movdqu xmmword ptr [rsp+0D0h], xmm11
 movdqu xmmword ptr [rsp+0E0h], xmm12
 movdqu xmmword ptr [rsp+0F0h], xmm13
 movdqu xmmword ptr [rsp+100h], xmm14
 movdqu xmmword ptr [rsp+110h], xmm15
 mov edx, 0
 mov rcx, rsp
 xchg rcx, rdx
 call extra_runtime_prepare
 cmp eax, 1
 je extra_out_bridge_extra
 test eax, eax
 jz extra_out_bridge_native
 jmp extra_out_bridge_refuse
extra_out_bridge_native:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_original+0]
extra_out_bridge_extra:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_continue+0]
extra_out_bridge_refuse:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_refuse+0]
extra_out_bridge ENDP
PUBLIC extra_in_bridge
extra_in_bridge PROC
 pushfq
 push rax
 push rcx
 push rdx
 push rbx
 push rbp
 push rsi
 push rdi
 push r8
 push r9
 push r10
 push r11
 push r12
 push r13
 push r14
 push r15
 sub rsp, 120h
 movdqu xmmword ptr [rsp+20h], xmm0
 movdqu xmmword ptr [rsp+30h], xmm1
 movdqu xmmword ptr [rsp+40h], xmm2
 movdqu xmmword ptr [rsp+50h], xmm3
 movdqu xmmword ptr [rsp+60h], xmm4
 movdqu xmmword ptr [rsp+70h], xmm5
 movdqu xmmword ptr [rsp+80h], xmm6
 movdqu xmmword ptr [rsp+90h], xmm7
 movdqu xmmword ptr [rsp+0A0h], xmm8
 movdqu xmmword ptr [rsp+0B0h], xmm9
 movdqu xmmword ptr [rsp+0C0h], xmm10
 movdqu xmmword ptr [rsp+0D0h], xmm11
 movdqu xmmword ptr [rsp+0E0h], xmm12
 movdqu xmmword ptr [rsp+0F0h], xmm13
 movdqu xmmword ptr [rsp+100h], xmm14
 movdqu xmmword ptr [rsp+110h], xmm15
 mov edx, 1
 mov rcx, rsp
 xchg rcx, rdx
 call extra_runtime_prepare
 cmp eax, 1
 je extra_in_bridge_extra
 test eax, eax
 jz extra_in_bridge_native
 jmp extra_in_bridge_refuse
extra_in_bridge_native:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_original+8]
extra_in_bridge_extra:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_continue+8]
extra_in_bridge_refuse:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_refuse+8]
extra_in_bridge ENDP
PUBLIC extra_label_bridge
extra_label_bridge PROC
 pushfq
 push rax
 push rcx
 push rdx
 push rbx
 push rbp
 push rsi
 push rdi
 push r8
 push r9
 push r10
 push r11
 push r12
 push r13
 push r14
 push r15
 sub rsp, 120h
 movdqu xmmword ptr [rsp+20h], xmm0
 movdqu xmmword ptr [rsp+30h], xmm1
 movdqu xmmword ptr [rsp+40h], xmm2
 movdqu xmmword ptr [rsp+50h], xmm3
 movdqu xmmword ptr [rsp+60h], xmm4
 movdqu xmmword ptr [rsp+70h], xmm5
 movdqu xmmword ptr [rsp+80h], xmm6
 movdqu xmmword ptr [rsp+90h], xmm7
 movdqu xmmword ptr [rsp+0A0h], xmm8
 movdqu xmmword ptr [rsp+0B0h], xmm9
 movdqu xmmword ptr [rsp+0C0h], xmm10
 movdqu xmmword ptr [rsp+0D0h], xmm11
 movdqu xmmword ptr [rsp+0E0h], xmm12
 movdqu xmmword ptr [rsp+0F0h], xmm13
 movdqu xmmword ptr [rsp+100h], xmm14
 movdqu xmmword ptr [rsp+110h], xmm15
 mov edx, 2
 mov rcx, rsp
 xchg rcx, rdx
 call extra_runtime_prepare
 cmp eax, 1
 je extra_label_bridge_extra
 cmp eax, 3
 je extra_label_bridge_temporary
 test eax, eax
 jz extra_label_bridge_native
 jmp extra_label_bridge_refuse
extra_label_bridge_native:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_original+16]
extra_label_bridge_extra:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_continue+16]
extra_label_bridge_temporary:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_temporary+16]
extra_label_bridge_refuse:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_refuse+16]
extra_label_bridge ENDP
PUBLIC extra_action_bridge
extra_action_bridge PROC
 pushfq
 push rax
 push rcx
 push rdx
 push rbx
 push rbp
 push rsi
 push rdi
 push r8
 push r9
 push r10
 push r11
 push r12
 push r13
 push r14
 push r15
 sub rsp, 120h
 movdqu xmmword ptr [rsp+20h], xmm0
 movdqu xmmword ptr [rsp+30h], xmm1
 movdqu xmmword ptr [rsp+40h], xmm2
 movdqu xmmword ptr [rsp+50h], xmm3
 movdqu xmmword ptr [rsp+60h], xmm4
 movdqu xmmword ptr [rsp+70h], xmm5
 movdqu xmmword ptr [rsp+80h], xmm6
 movdqu xmmword ptr [rsp+90h], xmm7
 movdqu xmmword ptr [rsp+0A0h], xmm8
 movdqu xmmword ptr [rsp+0B0h], xmm9
 movdqu xmmword ptr [rsp+0C0h], xmm10
 movdqu xmmword ptr [rsp+0D0h], xmm11
 movdqu xmmword ptr [rsp+0E0h], xmm12
 movdqu xmmword ptr [rsp+0F0h], xmm13
 movdqu xmmword ptr [rsp+100h], xmm14
 movdqu xmmword ptr [rsp+110h], xmm15
 mov edx, 3
 mov rcx, rsp
 xchg rcx, rdx
 call extra_runtime_prepare
 cmp eax, 1
 je extra_action_bridge_extra
 test eax, eax
 jz extra_action_bridge_native
 jmp extra_action_bridge_refuse
extra_action_bridge_native:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_original+24]
extra_action_bridge_extra:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_continue+24]
extra_action_bridge_refuse:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_refuse+24]
extra_action_bridge ENDP
PUBLIC extra_desired_bridge
extra_desired_bridge PROC
 pushfq
 push rax
 push rcx
 push rdx
 push rbx
 push rbp
 push rsi
 push rdi
 push r8
 push r9
 push r10
 push r11
 push r12
 push r13
 push r14
 push r15
 sub rsp, 120h
 movdqu xmmword ptr [rsp+20h], xmm0
 movdqu xmmword ptr [rsp+30h], xmm1
 movdqu xmmword ptr [rsp+40h], xmm2
 movdqu xmmword ptr [rsp+50h], xmm3
 movdqu xmmword ptr [rsp+60h], xmm4
 movdqu xmmword ptr [rsp+70h], xmm5
 movdqu xmmword ptr [rsp+80h], xmm6
 movdqu xmmword ptr [rsp+90h], xmm7
 movdqu xmmword ptr [rsp+0A0h], xmm8
 movdqu xmmword ptr [rsp+0B0h], xmm9
 movdqu xmmword ptr [rsp+0C0h], xmm10
 movdqu xmmword ptr [rsp+0D0h], xmm11
 movdqu xmmword ptr [rsp+0E0h], xmm12
 movdqu xmmword ptr [rsp+0F0h], xmm13
 movdqu xmmword ptr [rsp+100h], xmm14
 movdqu xmmword ptr [rsp+110h], xmm15
 mov edx, 4
 mov rcx, rsp
 xchg rcx, rdx
 call extra_runtime_prepare
 cmp eax, 3
 je extra_desired_bridge_temporary
 cmp eax, 1
 je extra_desired_bridge_extra
 test eax, eax
 jz extra_desired_bridge_native
 jmp extra_desired_bridge_refuse
extra_desired_bridge_native:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_original+32]
extra_desired_bridge_extra:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_continue+32]
extra_desired_bridge_temporary:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_temporary+32]
extra_desired_bridge_refuse:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_refuse+32]
extra_desired_bridge ENDP
PUBLIC extra_current_bridge
extra_current_bridge PROC
 pushfq
 push rax
 push rcx
 push rdx
 push rbx
 push rbp
 push rsi
 push rdi
 push r8
 push r9
 push r10
 push r11
 push r12
 push r13
 push r14
 push r15
 sub rsp, 120h
 movdqu xmmword ptr [rsp+20h], xmm0
 movdqu xmmword ptr [rsp+30h], xmm1
 movdqu xmmword ptr [rsp+40h], xmm2
 movdqu xmmword ptr [rsp+50h], xmm3
 movdqu xmmword ptr [rsp+60h], xmm4
 movdqu xmmword ptr [rsp+70h], xmm5
 movdqu xmmword ptr [rsp+80h], xmm6
 movdqu xmmword ptr [rsp+90h], xmm7
 movdqu xmmword ptr [rsp+0A0h], xmm8
 movdqu xmmword ptr [rsp+0B0h], xmm9
 movdqu xmmword ptr [rsp+0C0h], xmm10
 movdqu xmmword ptr [rsp+0D0h], xmm11
 movdqu xmmword ptr [rsp+0E0h], xmm12
 movdqu xmmword ptr [rsp+0F0h], xmm13
 movdqu xmmword ptr [rsp+100h], xmm14
 movdqu xmmword ptr [rsp+110h], xmm15
 mov edx, 5
 mov rcx, rsp
 xchg rcx, rdx
 call extra_runtime_prepare
 cmp eax, 1
 je extra_current_bridge_extra
 test eax, eax
 jz extra_current_bridge_native
 jmp extra_current_bridge_refuse
extra_current_bridge_native:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_original+40]
extra_current_bridge_extra:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_continue+40]
extra_current_bridge_refuse:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_refuse+40]
extra_current_bridge ENDP
PUBLIC extra_pending_bridge
extra_pending_bridge PROC
 pushfq
 push rax
 push rcx
 push rdx
 push rbx
 push rbp
 push rsi
 push rdi
 push r8
 push r9
 push r10
 push r11
 push r12
 push r13
 push r14
 push r15
 sub rsp, 120h
 movdqu xmmword ptr [rsp+20h], xmm0
 movdqu xmmword ptr [rsp+30h], xmm1
 movdqu xmmword ptr [rsp+40h], xmm2
 movdqu xmmword ptr [rsp+50h], xmm3
 movdqu xmmword ptr [rsp+60h], xmm4
 movdqu xmmword ptr [rsp+70h], xmm5
 movdqu xmmword ptr [rsp+80h], xmm6
 movdqu xmmword ptr [rsp+90h], xmm7
 movdqu xmmword ptr [rsp+0A0h], xmm8
 movdqu xmmword ptr [rsp+0B0h], xmm9
 movdqu xmmword ptr [rsp+0C0h], xmm10
 movdqu xmmword ptr [rsp+0D0h], xmm11
 movdqu xmmword ptr [rsp+0E0h], xmm12
 movdqu xmmword ptr [rsp+0F0h], xmm13
 movdqu xmmword ptr [rsp+100h], xmm14
 movdqu xmmword ptr [rsp+110h], xmm15
 mov edx, 6
 mov rcx, rsp
 xchg rcx, rdx
 call extra_runtime_prepare
 cmp eax, 1
 je extra_pending_bridge_extra
 test eax, eax
 jz extra_pending_bridge_native
 jmp extra_pending_bridge_refuse
extra_pending_bridge_native:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_original+48]
extra_pending_bridge_extra:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_continue+48]
extra_pending_bridge_refuse:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_refuse+48]
extra_pending_bridge ENDP
PUBLIC extra_apply_current_bridge
extra_apply_current_bridge PROC
 pushfq
 push rax
 push rcx
 push rdx
 push rbx
 push rbp
 push rsi
 push rdi
 push r8
 push r9
 push r10
 push r11
 push r12
 push r13
 push r14
 push r15
 sub rsp, 120h
 movdqu xmmword ptr [rsp+20h], xmm0
 movdqu xmmword ptr [rsp+30h], xmm1
 movdqu xmmword ptr [rsp+40h], xmm2
 movdqu xmmword ptr [rsp+50h], xmm3
 movdqu xmmword ptr [rsp+60h], xmm4
 movdqu xmmword ptr [rsp+70h], xmm5
 movdqu xmmword ptr [rsp+80h], xmm6
 movdqu xmmword ptr [rsp+90h], xmm7
 movdqu xmmword ptr [rsp+0A0h], xmm8
 movdqu xmmword ptr [rsp+0B0h], xmm9
 movdqu xmmword ptr [rsp+0C0h], xmm10
 movdqu xmmword ptr [rsp+0D0h], xmm11
 movdqu xmmword ptr [rsp+0E0h], xmm12
 movdqu xmmword ptr [rsp+0F0h], xmm13
 movdqu xmmword ptr [rsp+100h], xmm14
 movdqu xmmword ptr [rsp+110h], xmm15
 mov edx, 7
 mov rcx, rsp
 xchg rcx, rdx
 call extra_runtime_prepare
 cmp eax, 1
 je extra_apply_current_bridge_extra
 test eax, eax
 jz extra_apply_current_bridge_native
 jmp extra_apply_current_bridge_refuse
extra_apply_current_bridge_native:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_original+56]
extra_apply_current_bridge_extra:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_continue+56]
extra_apply_current_bridge_refuse:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_refuse+56]
extra_apply_current_bridge ENDP
PUBLIC extra_apply_requested_bridge
extra_apply_requested_bridge PROC
 pushfq
 push rax
 push rcx
 push rdx
 push rbx
 push rbp
 push rsi
 push rdi
 push r8
 push r9
 push r10
 push r11
 push r12
 push r13
 push r14
 push r15
 sub rsp, 120h
 movdqu xmmword ptr [rsp+20h], xmm0
 movdqu xmmword ptr [rsp+30h], xmm1
 movdqu xmmword ptr [rsp+40h], xmm2
 movdqu xmmword ptr [rsp+50h], xmm3
 movdqu xmmword ptr [rsp+60h], xmm4
 movdqu xmmword ptr [rsp+70h], xmm5
 movdqu xmmword ptr [rsp+80h], xmm6
 movdqu xmmword ptr [rsp+90h], xmm7
 movdqu xmmword ptr [rsp+0A0h], xmm8
 movdqu xmmword ptr [rsp+0B0h], xmm9
 movdqu xmmword ptr [rsp+0C0h], xmm10
 movdqu xmmword ptr [rsp+0D0h], xmm11
 movdqu xmmword ptr [rsp+0E0h], xmm12
 movdqu xmmword ptr [rsp+0F0h], xmm13
 movdqu xmmword ptr [rsp+100h], xmm14
 movdqu xmmword ptr [rsp+110h], xmm15
 mov edx, 8
 mov rcx, rsp
 xchg rcx, rdx
 call extra_runtime_prepare
 cmp eax, 1
 je extra_apply_requested_bridge_extra
 test eax, eax
 jz extra_apply_requested_bridge_native
 jmp extra_apply_requested_bridge_refuse
extra_apply_requested_bridge_native:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_original+64]
extra_apply_requested_bridge_extra:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_continue+64]
extra_apply_requested_bridge_refuse:
 movdqu xmm0, xmmword ptr [rsp+20h]
 movdqu xmm1, xmmword ptr [rsp+30h]
 movdqu xmm2, xmmword ptr [rsp+40h]
 movdqu xmm3, xmmword ptr [rsp+50h]
 movdqu xmm4, xmmword ptr [rsp+60h]
 movdqu xmm5, xmmword ptr [rsp+70h]
 movdqu xmm6, xmmword ptr [rsp+80h]
 movdqu xmm7, xmmword ptr [rsp+90h]
 movdqu xmm8, xmmword ptr [rsp+0A0h]
 movdqu xmm9, xmmword ptr [rsp+0B0h]
 movdqu xmm10, xmmword ptr [rsp+0C0h]
 movdqu xmm11, xmmword ptr [rsp+0D0h]
 movdqu xmm12, xmmword ptr [rsp+0E0h]
 movdqu xmm13, xmmword ptr [rsp+0F0h]
 movdqu xmm14, xmmword ptr [rsp+100h]
 movdqu xmm15, xmmword ptr [rsp+110h]
 add rsp, 120h
 pop r15
 pop r14
 pop r13
 pop r12
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop rdx
 pop rcx
 pop rax
 popfq
 jmp qword ptr [extra_runtime_refuse+64]
extra_apply_requested_bridge ENDP
END
