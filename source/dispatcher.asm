option casemap:none
; Target-specific 1279190 observation wrapper. Not a generic native bridge.
; r12 holds this frame while the original runs: pinned target saves it before use.
; Direct native ABI reviewed separately; owned fixture proof is not game acceptance.
; Native entry/exit flags and the caller r12 are reconstructed by the thunks.
; Session-long hook/DLL integration is separately gated; no standalone install authority.
EXTERN ads_dispatcher_original:QWORD,ads_dispatcher_observe:PROC
.code
PUBLIC ads_dispatcher_observe_pre_thunk
ads_dispatcher_observe_pre_thunk PROC FRAME
 push rbp
 .pushreg rbp
 pushfq
 .allocstack 8
 sub rsp, 01F8h
 .allocstack 01F8h
 lea rbp, [rsp]
 .setframe rbp, 0
 .endprolog
 mov [rsp+01F0h], rax
 mov [rsp+0180h], r15
 mov [rsp+0188h], r14
 mov [rsp+0190h], r13
 mov [rsp+01A0h], r11
 mov [rsp+01A8h], r10
 mov [rsp+01B0h], r9
 mov [rsp+01B8h], r8
 mov [rsp+01C0h], rdi
 mov [rsp+01C8h], rsi
 mov [rsp+01D8h], rbx
 mov [rsp+01E0h], rdx
 mov [rsp+01E8h], rcx
 mov [r12+028h], rcx
 mov [r12+030h], rdx
 mov [r12+038h], r8
 mov [r12+040h], r9
 mov rax, [r12+78h]
 mov [r12+48h], rax
 mov rax, [rbp+200h]
 mov [rsp+01D0h], rax
 mov rax, [r12+70h]
 mov [rsp+0198h], rax
 mov rax, [r12+68h]
 mov [rsp+01F8h], rax
 movdqu xmmword ptr [rsp+070h], xmm0
 movdqu xmmword ptr [rsp+080h], xmm1
 movdqu xmmword ptr [rsp+090h], xmm2
 movdqu xmmword ptr [rsp+0A0h], xmm3
 movdqu xmmword ptr [rsp+0B0h], xmm4
 movdqu xmmword ptr [rsp+0C0h], xmm5
 movdqu xmmword ptr [rsp+0D0h], xmm6
 movdqu xmmword ptr [rsp+0E0h], xmm7
 movdqu xmmword ptr [rsp+0F0h], xmm8
 movdqu xmmword ptr [rsp+0100h], xmm9
 movdqu xmmword ptr [rsp+0110h], xmm10
 movdqu xmmword ptr [rsp+0120h], xmm11
 movdqu xmmword ptr [rsp+0130h], xmm12
 movdqu xmmword ptr [rsp+0140h], xmm13
 movdqu xmmword ptr [rsp+0150h], xmm14
 movdqu xmmword ptr [rsp+0160h], xmm15
 stmxcsr dword ptr [rsp+0170h]
 fnstcw word ptr [rsp+0174h]
 mov ecx, 0
 lea rdx, [r12+28h]
 lea r8, [rsp+50h]
 xor r9d, r9d
 call ads_dispatcher_observe
 mov [r12+20h], rax
 ldmxcsr dword ptr [rsp+0170h]
 fldcw word ptr [rsp+0174h]
 movdqu xmm0, xmmword ptr [rsp+070h]
 movdqu xmm1, xmmword ptr [rsp+080h]
 movdqu xmm2, xmmword ptr [rsp+090h]
 movdqu xmm3, xmmword ptr [rsp+0A0h]
 movdqu xmm4, xmmword ptr [rsp+0B0h]
 movdqu xmm5, xmmword ptr [rsp+0C0h]
 movdqu xmm6, xmmword ptr [rsp+0D0h]
 movdqu xmm7, xmmword ptr [rsp+0E0h]
 movdqu xmm8, xmmword ptr [rsp+0F0h]
 movdqu xmm9, xmmword ptr [rsp+0100h]
 movdqu xmm10, xmmword ptr [rsp+0110h]
 movdqu xmm11, xmmword ptr [rsp+0120h]
 movdqu xmm12, xmmword ptr [rsp+0130h]
 movdqu xmm13, xmmword ptr [rsp+0140h]
 movdqu xmm14, xmmword ptr [rsp+0150h]
 movdqu xmm15, xmmword ptr [rsp+0160h]
 push qword ptr [rsp+01F8h]
 popfq
 mov r15, [rsp+0180h]
 mov r14, [rsp+0188h]
 mov r13, [rsp+0190h]
 mov r11, [rsp+01A0h]
 mov r10, [rsp+01A8h]
 mov r9, [rsp+01B0h]
 mov r8, [rsp+01B8h]
 mov rdi, [rsp+01C0h]
 mov rsi, [rsp+01C8h]
 mov rbx, [rsp+01D8h]
 mov rdx, [rsp+01E0h]
 mov rcx, [rsp+01E8h]
 mov rax, [rsp+01F0h]
 lea rsp, [rbp+200h]
 pop rbp
 ret
ads_dispatcher_observe_pre_thunk ENDP
PUBLIC ads_dispatcher_observe_post_thunk
ads_dispatcher_observe_post_thunk PROC FRAME
 push rbp
 .pushreg rbp
 pushfq
 .allocstack 8
 sub rsp, 01F8h
 .allocstack 01F8h
 lea rbp, [rsp]
 .setframe rbp, 0
 .endprolog
 mov [rsp+01F0h], rax
 mov [rsp+0180h], r15
 mov [rsp+0188h], r14
 mov [rsp+0190h], r13
 mov [rsp+01A0h], r11
 mov [rsp+01A8h], r10
 mov [rsp+01B0h], r9
 mov [rsp+01B8h], r8
 mov [rsp+01C0h], rdi
 mov [rsp+01C8h], rsi
 mov [rsp+01D8h], rbx
 mov [rsp+01E0h], rdx
 mov [rsp+01E8h], rcx
 mov rax, [rbp+200h]
 mov [rsp+01D0h], rax
 mov rax, [r12+70h]
 mov [rsp+0198h], rax
 movdqu xmmword ptr [rsp+070h], xmm0
 movdqu xmmword ptr [rsp+080h], xmm1
 movdqu xmmword ptr [rsp+090h], xmm2
 movdqu xmmword ptr [rsp+0A0h], xmm3
 movdqu xmmword ptr [rsp+0B0h], xmm4
 movdqu xmmword ptr [rsp+0C0h], xmm5
 movdqu xmmword ptr [rsp+0D0h], xmm6
 movdqu xmmword ptr [rsp+0E0h], xmm7
 movdqu xmmword ptr [rsp+0F0h], xmm8
 movdqu xmmword ptr [rsp+0100h], xmm9
 movdqu xmmword ptr [rsp+0110h], xmm10
 movdqu xmmword ptr [rsp+0120h], xmm11
 movdqu xmmword ptr [rsp+0130h], xmm12
 movdqu xmmword ptr [rsp+0140h], xmm13
 movdqu xmmword ptr [rsp+0150h], xmm14
 movdqu xmmword ptr [rsp+0160h], xmm15
 stmxcsr dword ptr [rsp+0170h]
 fnstcw word ptr [rsp+0174h]
 mov ecx, 1
 lea rdx, [r12+28h]
 lea r8, [rsp+50h]
 mov r9, [r12+20h]
 call ads_dispatcher_observe
 ldmxcsr dword ptr [rsp+0170h]
 fldcw word ptr [rsp+0174h]
 movdqu xmm0, xmmword ptr [rsp+070h]
 movdqu xmm1, xmmword ptr [rsp+080h]
 movdqu xmm2, xmmword ptr [rsp+090h]
 movdqu xmm3, xmmword ptr [rsp+0A0h]
 movdqu xmm4, xmmword ptr [rsp+0B0h]
 movdqu xmm5, xmmword ptr [rsp+0C0h]
 movdqu xmm6, xmmword ptr [rsp+0D0h]
 movdqu xmm7, xmmword ptr [rsp+0E0h]
 movdqu xmm8, xmmword ptr [rsp+0F0h]
 movdqu xmm9, xmmword ptr [rsp+0100h]
 movdqu xmm10, xmmword ptr [rsp+0110h]
 movdqu xmm11, xmmword ptr [rsp+0120h]
 movdqu xmm12, xmmword ptr [rsp+0130h]
 movdqu xmm13, xmmword ptr [rsp+0140h]
 movdqu xmm14, xmmword ptr [rsp+0150h]
 movdqu xmm15, xmmword ptr [rsp+0160h]
 push qword ptr [rsp+01F8h]
 popfq
 mov r15, [rsp+0180h]
 mov r14, [rsp+0188h]
 mov r13, [rsp+0190h]
 mov r11, [rsp+01A0h]
 mov r10, [rsp+01A8h]
 mov r9, [rsp+01B0h]
 mov r8, [rsp+01B8h]
 mov rdi, [rsp+01C0h]
 mov rsi, [rsp+01C8h]
 mov rbx, [rsp+01D8h]
 mov rdx, [rsp+01E0h]
 mov rcx, [rsp+01E8h]
 mov rax, [rsp+01F0h]
 lea rsp, [rbp+200h]
 pop rbp
 ret
ads_dispatcher_observe_post_thunk ENDP
PUBLIC ads_dispatcher_observation_bridge
ads_dispatcher_observation_bridge PROC FRAME
 push r12
 .pushreg r12
 pushfq
 .allocstack 8
 sub rsp, 68h
 .allocstack 68h
 lea r12, [rsp]
 .setframe r12, 0
 .endprolog
 call ads_dispatcher_observe_pre_thunk
 call qword ptr [ads_dispatcher_original]
 call ads_dispatcher_observe_post_thunk
 lea rsp, [r12+70h]
 pop r12
 ret
ads_dispatcher_observation_bridge ENDP
PUBLIC ads_dispatcher_bridge_end
ads_dispatcher_bridge_end PROC
 ret
ads_dispatcher_bridge_end ENDP
END
