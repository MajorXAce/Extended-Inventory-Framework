; Observe the original helper result without changing its native branch inputs.
option casemap:none
EXTERN selection_route_original:QWORD
EXTERN selection_route_observe:PROC
.code
PUBLIC selection_route_bridge,selection_route_bridge_end
selection_route_bridge PROC FRAME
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
 ; Restore incoming flags before the one original call. The mapped helper has no
 ; stack arguments or caller-frame reads; its home area belongs to this frame.
 push qword ptr [rsp+1C0h]
 popfq
 call qword ptr [selection_route_original]
 ; Capture the original EXIT, including private volatile results and flags.
 pushfq
 pop qword ptr [rsp+1C0h]
 mov [rsp+1A0h],rax
 mov [rsp+28h],rcx
 mov [rsp+30h],rdx
 mov [rsp+38h],rbx
 mov [rsp+40h],rbp
 mov [rsp+48h],rsi
 mov [rsp+50h],rdi
 mov [rsp+58h],r8
 mov [rsp+60h],r9
 mov [rsp+68h],r10
 mov [rsp+70h],r11
 mov [rsp+78h],r12
 mov [rsp+80h],r13
 mov [rsp+88h],r14
 mov [rsp+90h],r15
 movdqu xmmword ptr [rsp+0A0h],xmm0
 movdqu xmmword ptr [rsp+0B0h],xmm1
 movdqu xmmword ptr [rsp+0C0h],xmm2
 movdqu xmmword ptr [rsp+0D0h],xmm3
 movdqu xmmword ptr [rsp+0E0h],xmm4
 movdqu xmmword ptr [rsp+0F0h],xmm5
 movdqu xmmword ptr [rsp+100h],xmm6
 movdqu xmmword ptr [rsp+110h],xmm7
 movdqu xmmword ptr [rsp+120h],xmm8
 movdqu xmmword ptr [rsp+130h],xmm9
 movdqu xmmword ptr [rsp+140h],xmm10
 movdqu xmmword ptr [rsp+150h],xmm11
 movdqu xmmword ptr [rsp+160h],xmm12
 movdqu xmmword ptr [rsp+170h],xmm13
 movdqu xmmword ptr [rsp+180h],xmm14
 movdqu xmmword ptr [rsp+190h],xmm15
 mov rcx,rsp
 call selection_route_observe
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
 mov rax,[rsp+1A0h]
 mov rcx,[rsp+28h]
 mov rdx,[rsp+30h]
 mov rbx,[rsp+38h]
 mov rbp,[rsp+40h]
 mov rsi,[rsp+48h]
 mov rdi,[rsp+50h]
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
 ret
selection_route_bridge_end::
selection_route_bridge ENDP
PUBLIC selection_route_clobber
selection_route_clobber PROC
 mov eax,0A5A5A5A5h
 mov ecx,eax
 mov edx,eax
 mov r8d,eax
 mov r9d,eax
 mov r10d,eax
 mov r11d,eax
 pxor xmm0,xmm0
 pxor xmm1,xmm1
 pxor xmm2,xmm2
 pxor xmm3,xmm3
 pxor xmm4,xmm4
 pxor xmm5,xmm5
 stc
 ret
selection_route_clobber ENDP
PUBLIC selection_route_ssp_probe
selection_route_ssp_probe PROC
 xor eax,eax
 db 0F3h,048h,00Fh,01Eh,0C8h
 ret
selection_route_ssp_probe ENDP
END
