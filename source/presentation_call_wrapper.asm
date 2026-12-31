; OFFLINE candidate only. Site-specific return contract: RAX record plus EDI member.
; Entered by a genuine CALL. The parent owns [caller_rsp+60h]; no inherited unwind replica.
option casemap:none
EXTERN pcw_lookup:PROC
PUBLIC pcw_bridge,pcw_bridge_end,pcw_ssp_probe
.code
pcw_bridge PROC FRAME
 sub rsp,68h
 .allocstack 68h
 .endprolog
 ; PcwFrame begins at +20h after the mandatory outgoing shadow area.
 mov [rsp+20h],rdi
 mov eax,ebx
 mov [rsp+28h],rax
 mov eax,dword ptr [rsp+0D0h]
 mov [rsp+30h],rax
 lea rax,[rsp+70h]
 mov [rsp+38h],rax
 mov rax,[rsp+68h]
 mov [rsp+40h],rax
 lea rcx,[rsp+20h]
 call pcw_lookup
 mov rax,[rsp+50h]
 cmp dword ptr [rsp+4Ch],0
 je pcw_return
 mov edi,dword ptr [rsp+48h]
pcw_return:
 add rsp,68h
 ret
pcw_bridge_end::
pcw_bridge ENDP
pcw_ssp_probe PROC
 xor eax,eax
 db 0F3h,048h,00Fh,01Eh,0C8h
 ret
pcw_ssp_probe ENDP
END
