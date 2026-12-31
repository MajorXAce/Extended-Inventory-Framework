option casemap:none
; Entry-only borrowed research boundary; setup-bounded enabled XSTATE and legacy state.
EXTERN drop_original_1:QWORD,drop_observe_1:PROC,drop_xstate_mask:QWORD
PUBLIC drop_bridge_1,dc1_ep_lea,dc1_ep_pop,dc1_ep_jmp,dc1_bridge_end
.code
drop_bridge_1 PROC FRAME
PUBLIC dc1_pc_0
dc1_pc_0 LABEL BYTE
 pushfq
 .allocstack 8
PUBLIC dc1_pc_1
dc1_pc_1 LABEL BYTE
 sub rsp,0FC0h
 .allocstack 0FC0h
PUBLIC dc1_pc_2
dc1_pc_2 LABEL BYTE
 mov [rsp+020h],rax
PUBLIC dc1_pc_3
dc1_pc_3 LABEL BYTE
 mov [rsp+028h],rcx
PUBLIC dc1_pc_4
dc1_pc_4 LABEL BYTE
 mov [rsp+030h],rdx
PUBLIC dc1_pc_5
dc1_pc_5 LABEL BYTE
 mov [rsp+038h],rbx
 .savereg rbx,038h
PUBLIC dc1_pc_6
dc1_pc_6 LABEL BYTE
 mov [rsp+040h],rbp
 .savereg rbp,040h
PUBLIC dc1_pc_7
dc1_pc_7 LABEL BYTE
 mov [rsp+048h],rsi
 .savereg rsi,048h
PUBLIC dc1_pc_8
dc1_pc_8 LABEL BYTE
 mov [rsp+050h],rdi
 .savereg rdi,050h
PUBLIC dc1_pc_9
dc1_pc_9 LABEL BYTE
 mov [rsp+058h],r8
PUBLIC dc1_pc_10
dc1_pc_10 LABEL BYTE
 mov [rsp+060h],r9
PUBLIC dc1_pc_11
dc1_pc_11 LABEL BYTE
 mov [rsp+068h],r10
PUBLIC dc1_pc_12
dc1_pc_12 LABEL BYTE
 mov [rsp+070h],r11
PUBLIC dc1_pc_13
dc1_pc_13 LABEL BYTE
 mov [rsp+078h],r12
 .savereg r12,078h
PUBLIC dc1_pc_14
dc1_pc_14 LABEL BYTE
 mov [rsp+080h],r13
 .savereg r13,080h
PUBLIC dc1_pc_15
dc1_pc_15 LABEL BYTE
 mov [rsp+088h],r14
 .savereg r14,088h
PUBLIC dc1_pc_16
dc1_pc_16 LABEL BYTE
 mov [rsp+090h],r15
 .savereg r15,090h
PUBLIC dc1_pc_17
dc1_pc_17 LABEL BYTE
 fxsave64 [rsp+100h]
 .savexmm128 xmm6,200h
 .savexmm128 xmm7,210h
 .savexmm128 xmm8,220h
 .savexmm128 xmm9,230h
 .savexmm128 xmm10,240h
 .savexmm128 xmm11,250h
 .savexmm128 xmm12,260h
 .savexmm128 xmm13,270h
 .savexmm128 xmm14,280h
 .savexmm128 xmm15,290h
PUBLIC dc1_body
dc1_body LABEL BYTE
 .endprolog
 ; Save enabled user XSTATE only after setup qualified size<=3072.
 cld
 cmp qword ptr drop_xstate_mask,0
 je dc1_state_saved
 xor ecx,ecx
 xgetbv
 cmp eax,dword ptr drop_xstate_mask
 jne dc1_gpr_restore
 cmp edx,dword ptr drop_xstate_mask+4
 jne dc1_gpr_restore
 lea rdi,[rsp+33Fh]
 and rdi,-64
 mov r10,rdi
 xor eax,eax
 mov ecx,384
 rep stosq
 mov eax,dword ptr drop_xstate_mask
 mov edx,dword ptr drop_xstate_mask+4
 xsave64 [r10]
dc1_state_saved:
 fninit
 ldmxcsr dword ptr dc1_helper_mxcsr
 lea rdx,[rsp+0FC8h]
 mov rcx,rsp
 call drop_observe_1
 IFNDEF OMIT_FPU_RESTORE
 cmp qword ptr drop_xstate_mask,0
 je dc1_legacy_restore
 lea r10,[rsp+33Fh]
 and r10,-64
 mov eax,dword ptr drop_xstate_mask
 mov edx,dword ptr drop_xstate_mask+4
 xrstor64 [r10]
dc1_legacy_restore:
 fxrstor64 [rsp+100h]
 ENDIF
dc1_gpr_restore:
 mov r15,[rsp+090h]
 mov r14,[rsp+088h]
 mov r13,[rsp+080h]
 mov r12,[rsp+078h]
 mov r11,[rsp+070h]
 mov r10,[rsp+068h]
 mov r9,[rsp+060h]
 mov r8,[rsp+058h]
 mov rdi,[rsp+050h]
 mov rsi,[rsp+048h]
 mov rbp,[rsp+040h]
 mov rbx,[rsp+038h]
 mov rdx,[rsp+030h]
 mov rcx,[rsp+028h]
 mov rax,[rsp+020h]
drop_bridge_1 ENDP
dc1_ep_lea LABEL BYTE
 lea rsp,[rsp+0FC0h]
dc1_ep_pop LABEL BYTE
 popfq
dc1_ep_jmp LABEL BYTE
 jmp qword ptr [drop_original_1]
dc1_bridge_end LABEL BYTE
.const
dc1_helper_mxcsr DD 01F80h
dc1_uw_full LABEL BYTE
 DB 1,0,2,0,0,1
 DW 1F9h
dc1_uw_flags LABEL BYTE
 DB 1,0,1,0,0,2,0,0
dc1_uw_leaf LABEL BYTE
 DB 1,0,0,0
rbpdata SEGMENT ALIGN(4) READONLY ALIAS(".pdata")
 DD imagerel dc1_ep_lea, imagerel dc1_ep_pop, imagerel dc1_uw_full
 DD imagerel dc1_ep_pop, imagerel dc1_ep_jmp, imagerel dc1_uw_flags
 DD imagerel dc1_ep_jmp, imagerel dc1_bridge_end, imagerel dc1_uw_leaf
rbpdata ENDS
.const
PUBLIC dc1_steps,dc1_step_count
dc1_step_count DD 19
ALIGN 8
dc1_steps LABEL QWORD
 DQ dc1_pc_0
 DD 1,0,0,0
 DQ dc1_pc_1
 DD 2,0,4032,0
 DQ dc1_pc_2
 DD 3,0,32,0
 DQ dc1_pc_3
 DD 3,1,40,0
 DQ dc1_pc_4
 DD 3,2,48,0
 DQ dc1_pc_5
 DD 3,3,56,0
 DQ dc1_pc_6
 DD 3,4,64,0
 DQ dc1_pc_7
 DD 3,5,72,0
 DQ dc1_pc_8
 DD 3,6,80,0
 DQ dc1_pc_9
 DD 3,7,88,0
 DQ dc1_pc_10
 DD 3,8,96,0
 DQ dc1_pc_11
 DD 3,9,104,0
 DQ dc1_pc_12
 DD 3,10,112,0
 DQ dc1_pc_13
 DD 3,11,120,0
 DQ dc1_pc_14
 DD 3,12,128,0
 DQ dc1_pc_15
 DD 3,13,136,0
 DQ dc1_pc_16
 DD 3,14,144,0
 DQ dc1_pc_17
 DD 4,0,256,0
 DQ dc1_body
 DD 0,0,0,0
END
