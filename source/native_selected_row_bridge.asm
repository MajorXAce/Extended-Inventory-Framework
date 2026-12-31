; Native selected-row load/test extension. Native fallback/switch stays in game.
; A validated extra sets a private overflow-branch marker in the replacement pad.
option casemap:none
EXTERN native_selected_row_helper:PROC
PUBLIC native_selected_row_bridge,native_selected_row_bridge_end
.code
native_selected_row_bridge PROC FRAME
 push rbp
 .pushreg rbp
 pushfq
 .allocstack 8
 sub rsp, 1C8h
 .allocstack 1C8h
 mov [rsp+20h], rax
 mov [rsp+28h], rcx
 mov [rsp+30h], rdx
 mov [rsp+38h], rbx
 .savereg rbx, 38h
 mov [rsp+48h], rsi
 .savereg rsi, 48h
 mov [rsp+50h], rdi
 .savereg rdi, 50h
 mov [rsp+58h], r8
 mov [rsp+60h], r9
 mov [rsp+68h], r10
 mov [rsp+70h], r11
 mov [rsp+78h], r12
 .savereg r12, 78h
 mov [rsp+80h], r13
 .savereg r13, 80h
 mov [rsp+88h], r14
 .savereg r14, 88h
 mov [rsp+90h], r15
 .savereg r15, 90h
 movdqu xmmword ptr [rsp+0A0h], xmm0
 movdqu xmmword ptr [rsp+0B0h], xmm1
 movdqu xmmword ptr [rsp+0C0h], xmm2
 movdqu xmmword ptr [rsp+0D0h], xmm3
 movdqu xmmword ptr [rsp+0E0h], xmm4
 movdqu xmmword ptr [rsp+0F0h], xmm5
 movdqu xmmword ptr [rsp+100h], xmm6
 .savexmm128 xmm6, 100h
 movdqu xmmword ptr [rsp+110h], xmm7
 .savexmm128 xmm7, 110h
 movdqu xmmword ptr [rsp+120h], xmm8
 .savexmm128 xmm8, 120h
 movdqu xmmword ptr [rsp+130h], xmm9
 .savexmm128 xmm9, 130h
 movdqu xmmword ptr [rsp+140h], xmm10
 .savexmm128 xmm10, 140h
 movdqu xmmword ptr [rsp+150h], xmm11
 .savexmm128 xmm11, 150h
 movdqu xmmword ptr [rsp+160h], xmm12
 .savexmm128 xmm12, 160h
 movdqu xmmword ptr [rsp+170h], xmm13
 .savexmm128 xmm13, 170h
 movdqu xmmword ptr [rsp+180h], xmm14
 .savexmm128 xmm14, 180h
 movdqu xmmword ptr [rsp+190h], xmm15
 .savexmm128 xmm15, 190h
 lea rbp, [rsp]
 .setframe rbp, 0
 .endprolog
 mov rax, [rbp+1D0h]
 mov [rbp+40h], rax
 stmxcsr dword ptr [rbp+1A0h]
 fnstcw word ptr [rbp+1A4h]
 lea rax, [rbp+1E0h]
 mov [rbp+1A8h], rax
 mov rax, [rbp+1D8h]
 mov [rbp+1B0h], rax
 mov eax, dword ptr [r8+rdx*8+1Ch]
 mov [rbp+20h], rax
 mov qword ptr [rbp+98h], 0
 cmp dword ptr [rbp+20h], 9
 jb KEEP_SELECTED
 cmp dword ptr [rbp+20h], 0FFFFFFFFh
 je KEEP_SELECTED
 cld
 lea rcx, [rbp+20h]
 call native_selected_row_helper
 mov [rbp+98h], rax
 mov rbx, [rbp+38h]
 mov rcx, rax
 shr rcx, 32
 cmp ecx, 80000000h
 jne KEEP_SELECTED
 test eax, eax
 je KEEP_SELECTED
 cmp eax, 0FFFFFFFFh
 je KEEP_SELECTED
 mov ebx, eax
 mov qword ptr [rbp+98h], 1
 jmp NATIVE_FLAGS
KEEP_SELECTED:
 mov rbx, [rbp+38h]
 mov qword ptr [rbp+98h], 0
NATIVE_FLAGS:
 ; Reproduce native TEST flags; OF is otherwise always zero. The private
 ; replacement-pad JO consumes the marker before native code recomputes flags.
 push qword ptr [rbp+1C8h]
 popfq
 mov eax, dword ptr [rbp+20h]
 test eax, eax
 pushfq
 pop qword ptr [rbp+1C8h]
 cmp qword ptr [rbp+98h], 0
 je FLAGS_READY
 or qword ptr [rbp+1C8h], 800h
FLAGS_READY:
 ldmxcsr dword ptr [rbp+1A0h]
 fldcw word ptr [rbp+1A4h]
 movdqu xmm0, xmmword ptr [rbp+0A0h]
 movdqu xmm1, xmmword ptr [rbp+0B0h]
 movdqu xmm2, xmmword ptr [rbp+0C0h]
 movdqu xmm3, xmmword ptr [rbp+0D0h]
 movdqu xmm4, xmmword ptr [rbp+0E0h]
 movdqu xmm5, xmmword ptr [rbp+0F0h]
 movdqu xmm6, xmmword ptr [rbp+100h]
 movdqu xmm7, xmmword ptr [rbp+110h]
 movdqu xmm8, xmmword ptr [rbp+120h]
 movdqu xmm9, xmmword ptr [rbp+130h]
 movdqu xmm10, xmmword ptr [rbp+140h]
 movdqu xmm11, xmmword ptr [rbp+150h]
 movdqu xmm12, xmmword ptr [rbp+160h]
 movdqu xmm13, xmmword ptr [rbp+170h]
 movdqu xmm14, xmmword ptr [rbp+180h]
 movdqu xmm15, xmmword ptr [rbp+190h]
 push qword ptr [rbp+1C8h]
 popfq
 mov rax, [rbp+20h]
 mov rcx, [rbp+28h]
 mov rdx, [rbp+30h]
 mov rsi, [rbp+48h]
 mov rdi, [rbp+50h]
 mov r8, [rbp+58h]
 mov r9, [rbp+60h]
 mov r10, [rbp+68h]
 mov r11, [rbp+70h]
 mov r12, [rbp+78h]
 mov r13, [rbp+80h]
 mov r14, [rbp+88h]
 mov r15, [rbp+90h]
 lea rsp, [rbp+1D0h]
 pop rbp
 ret
native_selected_row_bridge_end::
native_selected_row_bridge ENDP
END
