; R762 equipment-wheel CALL wrappers. Same frame as the R731-R746 wrappers: 0208h bytes, volatile registers and XMM0-5 saved around
; the native call, RBX in the state pad slot, the other callee-saved registers at state+160h (= rsp+1C0h), eight caller stack slots copied.
; Kinds: 0 setup (before 144C2C0), 1 release (after 144DD70), 2 stock-winner END (before 182D0B0), 3 update (before 182A550),
; 4 action (182BFB0). The parent wrapper returns its choice to the native branch.
; The fallback wrapper preserves the original 1825F40 call and its successor operands.
EXTERN ewn_original:QWORD
EXTERN ewn_pre:PROC
EXTERN ewn_post:PROC
EXTERN ewn_unwind_handler:PROC
EXTERN ewn_selected_label:PROC
EXTERN ewd_name:PROC
EXTERN ewd_available:WORD
EXTERN ewd_pictures:QWORD
EXTERN ewd_picture_original:QWORD
EXTERN ewn_private_donor:QWORD
EXTERN ewn_direct_open_fade_child:QWORD
EXTERN ewn_active_route_child:QWORD
EXTERN ewn_select_input_cell:QWORD
EXTERN ewn_select_tail:QWORD
EXTERN ewn_fade_original:QWORD
EXTERN ewn_backdrop_zeroed:DWORD
EXTERN r829_publisher_unwind:PROC

EWN_SAVE MACRO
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

EWN_RESTORE MACRO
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

EWN_STACK MACRO slot
 mov rax,[rsp+230h+slot*8]      ; caller's [rsp+20h+slot*8] at its CALL
 mov [rsp+20h+slot*8],rax
ENDM

; ewn_pre(kind, state at rsp+60h, token at rsp+100h, incoming stack args at rsp+230h) returns EAX (1 = skip the original for the update and action wrappers).
; ewn_post(kind, state, token, stack): state holds the registers AFTER the original returned.
EWN_BODY MACRO kind
 sub rsp,208h
 .allocstack 208h
 .endprolog
 IF kind EQ 5
  mov qword ptr [rsp+100h],0
 ENDIF
 EWN_SAVE
 mov ecx,kind
 lea rdx,[rsp+60h]
 lea r8,[rsp+100h]
 lea r9,[rsp+230h]
 call ewn_pre
 FOR slot,<0,1,2,3,4,5,6,7>
  EWN_STACK slot
 ENDM
 EWN_RESTORE
 call qword ptr [ewn_original+kind*8]
 EWN_SAVE
 mov ecx,kind
 lea rdx,[rsp+60h]
 lea r8,[rsp+100h]
 lea r9,[rsp+230h]
 call ewn_post
 EWN_RESTORE
 add rsp,208h
 ret
ENDM

; The action wrapper skips the original when ewn_pre handled the private receiver.
EWN_SKIP_BODY MACRO kind
 LOCAL skipped
 sub rsp,208h
 .allocstack 208h
 .endprolog
 EWN_SAVE
 mov ecx,kind
 lea rdx,[rsp+60h]
 lea r8,[rsp+100h]
 lea r9,[rsp+230h]
 call ewn_pre
 test eax,eax
 jnz skipped
 FOR slot,<0,1,2,3,4,5,6,7>
  EWN_STACK slot
 ENDM
 EWN_RESTORE
 call qword ptr [ewn_original+kind*8]
 add rsp,208h
 ret
skipped:
 EWN_RESTORE
 add rsp,208h
 ret
ENDM

EWN_THUNK MACRO name, kind
PUBLIC name
name PROC FRAME:ewn_unwind_handler
 EWN_BODY kind
name ENDP
ENDM

EWN_SKIP_THUNK MACRO name, kind
PUBLIC name
name PROC FRAME:ewn_unwind_handler
 EWN_SKIP_BODY kind
name ENDP
ENDM

.code
 EWN_THUNK ewn_setup_thunk, 0
 EWN_THUNK ewn_release_thunk, 1
 EWN_THUNK ewn_wins_thunk, 2
 EWN_THUNK r829_actor_thunk, 6
PUBLIC r829_publish_thunk
r829_publish_thunk PROC FRAME:r829_publisher_unwind
 EWN_BODY 5
r829_publish_thunk ENDP
PUBLIC ewn_update_thunk
ewn_update_thunk PROC FRAME:ewn_unwind_handler
 sub rsp,208h
 .allocstack 208h
 .endprolog
 EWN_SAVE
 mov ecx,3
 lea rdx,[rsp+60h]
 lea r8,[rsp+100h]
 lea r9,[rsp+230h]
 call ewn_pre
 test eax,eax
 jnz equipment_won
 EWN_RESTORE
 call qword ptr [ewn_original+3*8]   ; original C+9C38, XMM1, R8D and R9D
 mov r9d,esi                         ; displaced 12EC109
 lea rcx,[r14+17620h]                ; displaced 12EC10C
 xor eax,eax
 add rsp,208h
 ret
equipment_won:
 EWN_RESTORE
 mov eax,1
 add rsp,208h
 ret
ewn_update_thunk ENDP
 EWN_SKIP_THUNK ewn_action_thunk, 4
; UPDATE keeps its child in R15. Tail transfer keeps the caller's output
; pointer and key in RCX/EDX and preserves the original return address.
PUBLIC ewn_label_thunk
ewn_label_thunk PROC
 mov r8,r15
 jmp ewn_selected_label
ewn_label_thunk ENDP

; Reproduce each stock CMP exactly for stock receivers. Private W has
; its own native active update, reached after the original phase gate.
PUBLIC ewn_active_nav_thunk
ewn_active_nav_thunk PROC
 cmp dword ptr [r15+1CE0h],0
 jne nav_compare
 cmp dword ptr [r15+1CD4h],6
 jne nav_compare
 movzx eax,word ptr [ewd_available]
 mov word ptr [r15+1CCCh],ax
nav_compare:
 cmp r15,qword ptr [ewn_private_donor]
 je nav_done
 cmp r15,qword ptr [ewn_active_route_child]
 je nav_done
 cmp byte ptr [r15+1CF0h],r12b
nav_done:
 ret
ewn_active_nav_thunk ENDP

; Radial 069. Both are tail jumps or plain jumps: no frame, so a leaf to the unwinder.
; 182BE47, the Drop row picture setter: R13 wheel, EDI ordinal, R8 picture.
PUBLIC ewd_picture_thunk
ewd_picture_thunk PROC
 cmp dword ptr [r13+1CE0h],0
 jne picture_go
 mov eax,edi
 sub eax,4
 cmp eax,1
 ja picture_go
 lea r10,ewd_pictures
 mov r8,qword ptr [r10+rax*8]
picture_go:
 jmp qword ptr [ewd_picture_original]
ewd_picture_thunk ENDP

; 182AC40, the selected item's name parameter: R15 is the wheel.
PUBLIC ewd_name_thunk
ewd_name_thunk PROC
 mov r9,r15
 jmp ewd_name
ewd_name_thunk ENDP

PUBLIC ewn_active_pointer_thunk
ewn_active_pointer_thunk PROC
 cmp r15,qword ptr [ewn_private_donor]
 je pointer_done
 cmp r15,qword ptr [ewn_active_route_child]
 je pointer_done
 cmp byte ptr [r15+1CF0h],0
pointer_done:
 ret
ewn_active_pointer_thunk ENDP

; R821 comparison. 182D010 is the OPEN fade of the option-1 backdrop node. For the private W only, DL=1 selects the
; native helper's own zero target. No stack change (a leaf to the unwinder), so XMM2, XMM3 and the stacked argument
; reach 1450DD0 untouched; RAX is volatile and not an argument.
PUBLIC ewn_backdrop_thunk
ewn_backdrop_thunk PROC
 lea rax,[rcx-330h]
 cmp rax,qword ptr [ewn_private_donor]
 je backdrop_zero
 cmp rax,qword ptr [ewn_direct_open_fade_child]
 jne backdrop_forward
backdrop_zero:
 lock inc dword ptr [ewn_backdrop_zeroed]
 mov dl,1
backdrop_forward:
 jmp qword ptr [ewn_fade_original]
ewn_backdrop_thunk ENDP

; R823 observer. Replaces CALL 585B80 (action index of the key in RCX) ahead of a Fire byte test. The original runs
; first; everything it left in the volatile registers is restored after the record, so the caller sees no difference.
; Enter the original Select block after its pointer/direction paths.
; Match 182AE10's original frame and saved-register locations at 182B0B0.
PUBLIC ewn_native_select_only
ewn_native_select_only PROC FRAME
 push rbx
 .pushreg rbx
 push rdi
 .pushreg rdi
 sub rsp,88h
 .allocstack 88h
 mov [rsp+0A0h],rbp
 .savereg rbp,0A0h
 movaps [rsp+70h],xmm6
 .savexmm128 xmm6,70h
 movaps [rsp+60h],xmm7
 .savexmm128 xmm7,60h
 movaps [rsp+40h],xmm9
 .savexmm128 xmm9,40h
 movaps [rsp+30h],xmm10
 .savexmm128 xmm10,30h
 movaps [rsp+20h],xmm11
 .savexmm128 xmm11,20h
 .endprolog
 mov rdi,rcx
 mov rbx,qword ptr [ewn_select_input_cell]
 mov rbx,qword ptr [rbx]
 ; A memory-indirect JMP here would be decoded as an epilogue.
 mov rax,qword ptr [ewn_select_tail]
 jmp rax
ewn_native_select_only ENDP

END
