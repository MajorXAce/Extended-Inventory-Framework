; Lifetime variant: C finally handles abnormal exit; assembly preserves outputs.
; No game address or routing policy. Native outputs survive the post observer.
option casemap:none
EXTERN npl_dispatch:PROC,npl_native_target:QWORD
PUBLIC npl_bridge,npl_after_dispatch,npl_bridge_end,npl_call_original
.code
npl_bridge PROC FRAME
 sub rsp,0E8h
 .allocstack 0E8h
 .endprolog
 mov [rsp+90h],rcx
 mov [rsp+98h],rdx
 mov [rsp+0A0h],r8
 mov [rsp+0A8h],r9
 mov rax,[rsp+110h]
 mov [rsp+0B0h],rax
 mov rax,[rsp+118h]
 mov [rsp+0B8h],rax
 mov rax,[rsp+120h]
 mov [rsp+0C0h],rax
 mov rax,[rsp+0E8h]
 mov [rsp+0C8h],rax
 lea rax,[rsp+0F0h]
 mov [rsp+0D0h],rax
 lea rax,[rsp-8]
 mov [rsp+0D8h],rax
 mov qword ptr [rsp+0E0h],0
 lea rcx,[rsp+90h]
 lea rdx,[rsp+50h]
 call npl_dispatch
npl_after_dispatch::
 mov rax,[rsp+50h]
 mov rdx,[rsp+58h]
 movdqu xmm0,[rsp+60h]
 movdqu xmm1,[rsp+70h]
 add rsp,0E8h
 ret
npl_bridge_end::
npl_bridge ENDP
; This private helper receives snapshots, not the game's ABI. Its target receives
; the original seven args, exactly once. Nonvolatile registers are untouched.
npl_call_original PROC FRAME
 sub rsp,68h
 .allocstack 68h
 .endprolog
 mov [rsp+40h],rcx
 mov [rsp+48h],rdx
 mov r10,rcx
 mov rax,[r10+20h]
 mov [rsp+20h],rax
 mov rax,[r10+28h]
 mov [rsp+28h],rax
 mov rax,[r10+30h]
 mov [rsp+30h],rax
 mov rcx,[r10]
 mov rdx,[r10+8]
 mov r8,[r10+10h]
 mov r9,[r10+18h]
 call qword ptr [npl_native_target]
 mov r10,[rsp+48h]
 mov [r10],rax
 mov [r10+8],rdx
 movdqu [r10+10h],xmm0
 movdqu [r10+20h],xmm1
 add rsp,68h
 ret
npl_call_original ENDP
END
