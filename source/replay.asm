; Owned replay only: no target address, installer or game invocation.
option casemap:none
EXTERN aem_replay_helper:PROC
.code
PUBLIC aem_replay_bridge,aem_replay_bridge_end
aem_replay_bridge PROC FRAME
 pushfq
 .allocstack 8
 sub rsp,1C0h
 .allocstack 1C0h
 mov [rsp+1A0h],rax
 mov [rsp+28h],rcx
 mov [rsp+30h],rdx
 mov [rsp+38h],rbx
 .savereg rbx,38h
 mov [rsp+40h],rbp
 .savereg rbp,40h
 mov [rsp+48h],rsi
 .savereg rsi,48h
 mov [rsp+50h],rdi
 .savereg rdi,50h
 mov [rsp+58h],r8
 mov [rsp+60h],r9
 mov [rsp+68h],r10
 mov [rsp+70h],r11
 mov [rsp+78h],r12
 .savereg r12,78h
 mov [rsp+80h],r13
 .savereg r13,80h
 mov [rsp+88h],r14
 .savereg r14,88h
 mov [rsp+90h],r15
 .savereg r15,90h
 movdqu xmmword ptr [rsp+0A0h],xmm0
 movdqu xmmword ptr [rsp+0B0h],xmm1
 movdqu xmmword ptr [rsp+0C0h],xmm2
 movdqu xmmword ptr [rsp+0D0h],xmm3
 movdqu xmmword ptr [rsp+0E0h],xmm4
 movdqu xmmword ptr [rsp+0F0h],xmm5
 movdqu xmmword ptr [rsp+100h],xmm6
 .savexmm128 xmm6,100h
 movdqu xmmword ptr [rsp+110h],xmm7
 .savexmm128 xmm7,110h
 movdqu xmmword ptr [rsp+120h],xmm8
 .savexmm128 xmm8,120h
 movdqu xmmword ptr [rsp+130h],xmm9
 .savexmm128 xmm9,130h
 movdqu xmmword ptr [rsp+140h],xmm10
 .savexmm128 xmm10,140h
 movdqu xmmword ptr [rsp+150h],xmm11
 .savexmm128 xmm11,150h
 movdqu xmmword ptr [rsp+160h],xmm12
 .savexmm128 xmm12,160h
 movdqu xmmword ptr [rsp+170h],xmm13
 .savexmm128 xmm13,170h
 movdqu xmmword ptr [rsp+180h],xmm14
 .savexmm128 xmm14,180h
 movdqu xmmword ptr [rsp+190h],xmm15
 .savexmm128 xmm15,190h
 .endprolog
 stmxcsr dword ptr [rsp+1B8h]
 fnstcw word ptr [rsp+1BCh]
 mov [rsp+98h],rdi
 ; Execute the displaced load once. Helper cannot cause a second native load.
 mov eax,dword ptr [rdx+1Ch]
 mov [rsp+20h],rax
 mov [rsp+1A8h],rax
 mov rax,[rsp+1C8h]
 mov [rsp+1B0h],rax
 cmp dword ptr [rsp+20h],9
 jb AEM_RESTORE
 cmp dword ptr [rsp+20h],-1
 je AEM_RESTORE
 mov rcx,rsp
 call aem_replay_helper
 mov r11,rax
 shr r11,32
 cmp r11d,80000000h
 jne AEM_RESTORE
 test eax,eax
 je AEM_RESTORE
 cmp eax,-1
 je AEM_RESTORE
 ; Keep the unwind save at+50h unchanged;+98h holds the normal-return output.
 mov eax,eax
 mov [rsp+98h],rax
AEM_RESTORE:
 ldmxcsr dword ptr [rsp+1B8h]
 fldcw word ptr [rsp+1BCh]
 movdqu xmm0,xmmword ptr [rsp+0A0h]
 movdqu xmm1,xmmword ptr [rsp+0B0h]
 movdqu xmm2,xmmword ptr [rsp+0C0h]
 movdqu xmm3,xmmword ptr [rsp+0D0h]
 movdqu xmm4,xmmword ptr [rsp+0E0h]
 movdqu xmm5,xmmword ptr [rsp+0F0h]
 movdqu xmm6,xmmword ptr [rsp+100h]
 movdqu xmm7,xmmword ptr [rsp+110h]
 movdqu xmm8,xmmword ptr [rsp+120h]
 movdqu xmm9,xmmword ptr [rsp+130h]
 movdqu xmm10,xmmword ptr [rsp+140h]
 movdqu xmm11,xmmword ptr [rsp+150h]
 movdqu xmm12,xmmword ptr [rsp+160h]
 movdqu xmm13,xmmword ptr [rsp+170h]
 movdqu xmm14,xmmword ptr [rsp+180h]
 movdqu xmm15,xmmword ptr [rsp+190h]
 mov rax,[rsp+1A8h]
 mov rcx,[rsp+28h]
 mov rdx,[rsp+30h]
 mov rbx,[rsp+38h]
 mov rbp,[rsp+40h]
 mov rsi,[rsp+48h]
 mov rdi,[rsp+98h]
 mov r8,[rsp+58h]
 mov r9,[rsp+60h]
 mov r10,[rsp+68h]
 mov r11,[rsp+70h]
 mov r12,[rsp+78h]
 mov r13,[rsp+80h]
 mov r14,[rsp+88h]
 mov r15,[rsp+90h]
 lea rsp,[rsp+1C0h]
 popfq
 test eax,eax
 ret
aem_replay_bridge_end::
aem_replay_bridge ENDP
END
