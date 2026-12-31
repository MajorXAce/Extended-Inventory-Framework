; OFFLINE genuine-CALL history wrappers. No installer or game addresses.
option casemap:none
EXTERN history_helper:PROC
IFDEF EIF_SLOT_TABLE_LAST_WEAPON
EXTERN lw_native_ready:DWORD
ENDIF
.code
PUBLIC history_main, history_main_end
history_main PROC FRAME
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
 mov rcx,rdi
 mov edx,esi
 mov r8d,r15d
 mov r9d,1
 ; Fifth argument at +20h; saved RAX lives at +1A0h.
 mov rax,[rsp+1C8h] ; actual CALL return, above frame and saved flags
 mov [rsp+20h],rax
 call history_helper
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
 mov dword ptr [rdi+4],esi
 cmp esi,3
 ret
history_main_end::
history_main ENDP
PUBLIC history_support_reset, history_support_reset_end
history_support_reset PROC FRAME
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
 mov rcx,rdi
 mov edx,esi
 mov r8d,r15d
 mov r9d,2
 ; Fifth argument at +20h; saved RAX lives at +1A0h.
 mov rax,[rsp+1C8h] ; actual CALL return, above frame and saved flags
 mov [rsp+20h],rax
IFDEF EIF_SLOT_TABLE_LAST_WEAPON
 mov dword ptr [rsp+1A8h],0
 cmp dword ptr [lw_native_ready],0
 je history_support_reset_call
 mov dword ptr [rsp+1A8h],1
 mov r8d,dword ptr [rdi+4]
 mov dword ptr [rdi+4],r15d
 mov dword ptr [rdi+0Ch],r15d
history_support_reset_call:
ENDIF
 call history_helper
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
IFDEF EIF_SLOT_TABLE_LAST_WEAPON
 cmp dword ptr [rsp+1A8h],0
 jne history_support_reset_restore
 mov dword ptr [rdi+4],r15d
 mov dword ptr [rdi+0Ch],r15d
history_support_reset_restore:
 lea rsp,[rsp+1C0h]
 popfq
ELSE
 lea rsp,[rsp+1C0h]
 popfq
 mov dword ptr [rdi+4],r15d
 mov dword ptr [rdi+0Ch],r15d
ENDIF
 ret
history_support_reset_end::
history_support_reset ENDP
PUBLIC history_invalid_reset, history_invalid_reset_end
history_invalid_reset PROC FRAME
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
 mov rcx,rdi
 mov edx,4 ; Grenade request at A9409F. The owner hash probes reuse ESI.
 mov r8d,1 ; The reset stores 1. R15 is the owner hash table.
 mov r9d,3
 ; Fifth argument at +20h; saved RAX lives at +1A0h.
 mov rax,[rsp+1C8h] ; actual CALL return, above frame and saved flags
 mov [rsp+20h],rax
IFDEF EIF_SLOT_TABLE_LAST_WEAPON
 mov dword ptr [rsp+1A8h],0
 cmp dword ptr [lw_native_ready],0
 je history_invalid_reset_call
 mov dword ptr [rsp+1A8h],1
 mov r8d,dword ptr [rdi+4]
 mov dword ptr [rdi+4],1
 mov dword ptr [rdi+0Ch],1
history_invalid_reset_call:
ENDIF
 call history_helper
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
IFDEF EIF_SLOT_TABLE_LAST_WEAPON
 cmp dword ptr [rsp+1A8h],0
 jne history_invalid_reset_restore
 mov dword ptr [rdi+4],1
 mov dword ptr [rdi+0Ch],1
history_invalid_reset_restore:
 lea rsp,[rsp+1C0h]
 popfq
ELSE
 lea rsp,[rsp+1C0h]
 popfq
 mov dword ptr [rdi+4],1
 mov dword ptr [rdi+0Ch],1
ENDIF
 ret
history_invalid_reset_end::
history_invalid_reset ENDP
PUBLIC history_ssp_probe
history_ssp_probe PROC
 xor eax,eax
 db 0F3h,048h,00Fh,01Eh,0C8h
 ret
history_ssp_probe ENDP
PUBLIC history_clobber
history_clobber PROC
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
history_clobber ENDP
END
