; Reuses snapshot_probe_bridge's E8-frame, output preservation and FRAME metadata.
; Five integer arguments only. No game pointer dereference or install operation.
option casemap:none
EXTERN dp_pickup_before:PROC,dp_pickup_after:PROC,dp_pickup_native_target:QWORD
PUBLIC dp_pickup_bridge,dp_pickup_after_native,dp_pickup_bridge_end
.code
dp_pickup_bridge PROC FRAME
 sub rsp,0E8h
 .allocstack 0E8h
 .endprolog
 mov [rsp+90h],rcx
 mov [rsp+98h],rdx
 mov [rsp+0A0h],r8
 mov [rsp+0A8h],r9
 movzx eax,byte ptr [rsp+110h]
 mov [rsp+0B0h],rax
 mov rax,[rsp+0E8h]
 mov [rsp+0B8h],rax
 mov qword ptr [rsp+0C0h],0
 lea rcx,[rsp+90h]
 call dp_pickup_before
 mov eax,eax
 mov [rsp+0C0h],rax
 mov rax,[rsp+0B0h]
 mov [rsp+20h],rax
 mov rcx,[rsp+90h]
 mov rdx,[rsp+98h]
 mov r8,[rsp+0A0h]
 mov r9,[rsp+0A8h]
 cmp qword ptr [rsp+0C0h],1
 jne PICKUP_FORWARD
 xor r9d,r9d
PICKUP_FORWARD:
 call qword ptr [dp_pickup_native_target]
dp_pickup_after_native::
 mov [rsp+50h],rax
 mov [rsp+58h],rdx
 movdqu [rsp+60h],xmm0
 movdqu [rsp+70h],xmm1
 mov rdx,[rsp+50h]
 lea rcx,[rsp+90h]
 call dp_pickup_after
 mov rax,[rsp+50h]
 mov rdx,[rsp+58h]
 movdqu xmm0,[rsp+60h]
 movdqu xmm1,[rsp+70h]
 add rsp,0E8h
 ret
dp_pickup_bridge_end::
dp_pickup_bridge ENDP
END
