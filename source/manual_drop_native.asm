; Utility row drop: CALL wrapper for the default event-zero funnel (10A2402 -> A95F30). Frame: 0208h bytes, volatile registers and
; XMM0-5 saved around the native call, RBX in the state pad slot, the other callee-saved registers at state+160h, eight stack slots copied.
; One body serves every kind: pre may EDIT the saved state (restored before the original) and may return nonzero to SKIP the original; post then
; runs either way and receives the pre result as a qword at the token (rsp+100h): 0 = original ran, nonzero = it was skipped.
; Kind 0 is the funnel, the only one.
EXTERN mdn_original:QWORD
EXTERN mdn_pre:PROC
EXTERN mdn_post:PROC
EXTERN mdn_unwind_handler:PROC

MDN_SAVE MACRO
 mov [rsp+60h],rax
 mov [rsp+68h],rcx
 mov [rsp+70h],rdx
 mov [rsp+78h],r8
 mov [rsp+80h],r9
 mov [rsp+88h],r10
 mov [rsp+90h],r11
 mov [rsp+98h],rbx
 mov [rsp+1C0h],rbp
 mov [rsp+1C8h],rsi
 mov [rsp+1D0h],rdi
 mov [rsp+1D8h],r12
 mov [rsp+1E0h],r13
 mov [rsp+1E8h],r14
 mov [rsp+1F0h],r15
 movdqu xmmword ptr [rsp+0A0h],xmm0
 movdqu xmmword ptr [rsp+0B0h],xmm1
 movdqu xmmword ptr [rsp+0C0h],xmm2
 movdqu xmmword ptr [rsp+0D0h],xmm3
 movdqu xmmword ptr [rsp+0E0h],xmm4
 movdqu xmmword ptr [rsp+0F0h],xmm5
ENDM

MDN_RESTORE MACRO
 movdqu xmm0,xmmword ptr [rsp+0A0h]
 movdqu xmm1,xmmword ptr [rsp+0B0h]
 movdqu xmm2,xmmword ptr [rsp+0C0h]
 movdqu xmm3,xmmword ptr [rsp+0D0h]
 movdqu xmm4,xmmword ptr [rsp+0E0h]
 movdqu xmm5,xmmword ptr [rsp+0F0h]
 mov r11,[rsp+90h]
 mov r10,[rsp+88h]
 mov r9,[rsp+80h]
 mov r8,[rsp+78h]
 mov rdx,[rsp+70h]
 mov rcx,[rsp+68h]
 mov rax,[rsp+60h]
ENDM

MDN_STACK MACRO slot
 mov rax,[rsp+230h+slot*8]      ; caller's [rsp+20h+slot*8] at its CALL
 mov [rsp+20h+slot*8],rax
ENDM


; mdn_pre(kind, state at rsp+60h, token at rsp+100h, incoming stack args at rsp+230h) returns EAX (nonzero = skip the original).
; mdn_post(kind, state, token, stack): state holds the registers AFTER the original returned (or the pre state when it was skipped).
MDN_BODY MACRO kind
 LOCAL skipped
 sub rsp,208h
 .allocstack 208h
 .endprolog
 MDN_SAVE
 mov ecx,kind
 lea rdx,[rsp+60h]
 lea r8,[rsp+100h]
 lea r9,[rsp+230h]
 call mdn_pre
 mov dword ptr [rsp+100h],eax
 mov dword ptr [rsp+104h],0
 test eax,eax
 jnz skipped
 FOR slot,<0,1,2,3,4,5,6,7>
  MDN_STACK slot
 ENDM
 MDN_RESTORE
 call qword ptr [mdn_original+kind*8]
 MDN_SAVE
 mov ecx,kind
 lea rdx,[rsp+60h]
 lea r8,[rsp+100h]
 lea r9,[rsp+230h]
 call mdn_post
 MDN_RESTORE
 add rsp,208h
 ret
skipped:
 mov ecx,kind
 lea rdx,[rsp+60h]
 lea r8,[rsp+100h]
 lea r9,[rsp+230h]
 call mdn_post
 MDN_RESTORE
 add rsp,208h
 ret
ENDM

MDN_THUNK MACRO name, kind
PUBLIC name
name PROC FRAME:mdn_unwind_handler
 MDN_BODY kind
name ENDP
ENDM

.code
 MDN_THUNK mdn_funnel_thunk, 0
END
