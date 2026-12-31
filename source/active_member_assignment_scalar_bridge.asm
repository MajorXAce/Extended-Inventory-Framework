; Caller assignment with the consumer live scalar preserved across our helper.
; Ordinary ABI: wrapper never modifies RBX; object RAX and chosen ID ECX outputs.
; No game pointer/consumer stack-local loads. Session-long helper/target lifetime required.
option casemap:none
EXTERN active_call_helper:PROC,active_call_native_target:QWORD
PUBLIC active_call_bridge,active_call_bridge_end
.code
active_call_bridge PROC FRAME
 sub rsp, 88h
 .allocstack 88h
 .endprolog
 mov [rsp+20h], rbx
 mov [rsp+28h], r8
 mov [rsp+30h], rdx
 mov [rsp+38h], r11
 mov [rsp+40h], r13
 mov [rsp+48h], r15
 mov [rsp+50h], rbp
 lea rax, [rsp+90h]
 mov [rsp+58h], rax
 mov rax, [rsp+88h]
 mov [rsp+60h], rax
 movaps [rsp+70h], xmm2
 lea rcx, [rsp+20h]
 call active_call_helper
 movaps xmm2, [rsp+70h]
 mov ecx, dword ptr [rsp+20h]
 test rax, rax
 jns ACTIVE_CALL_NATIVE
 mov ecx, eax
ACTIVE_CALL_NATIVE:
 mov [rsp+20h], ecx
 call qword ptr [active_call_native_target]
 mov ecx, dword ptr [rsp+20h]
 lea rsp, [rsp+88h]
 ret
active_call_bridge_end::
active_call_bridge ENDP
END
