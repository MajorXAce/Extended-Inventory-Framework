; R767 fixed-site JMP stubs. Each is entered by "jmp rel32" from a 6-byte window at a mid-function site, NOT by a call, so there is no return
; address on the stack and no unwind info is declared: no foreign frame exists below a stub (the hook is a C function that catches its own faults,
; fixed_jmp_hooks.h, and each replay is one mov/jcc). Entry rsp is the game's mid-function rsp; the stub requires it 16-byte aligned and otherwise
; BYPASSES the hook (counts it, replays the stock instruction, continues), so a misaligned entry never reaches C code.
; Saved block (lowest first) = FjiState {r15..r12,rdi,rsi,rbp,rbx,r11..r8,rdx,rcx,rax,flags}. rsp+0A0h points at it while the hook runs. XMM0-5 saved at rsp+20h.
; Continuations are 8-byte absolute addresses in the cells below, written by the installer's caller BEFORE install.
PUBLIC fji_stub_a, fji_stub_b, fji_stub_c, fji_stub_d, fji_stub_e
PUBLIC fji_alt2_c, fji_alt2_d, fji_alt2_e, fji_cont_f, fji_operand_f, fji_stub_f
PUBLIC fji_alt_c, fji_cont_d_fall, fji_cont_d_taken, fji_alt_d, fji_cont_e_fall, fji_cont_e_taken, fji_alt_e
PUBLIC fji_cont_a, fji_cont_b_normal, fji_cont_b_skip, fji_operand_b, fji_cont_c_fall, fji_cont_c_taken, fji_misaligned
EXTERN fji_hook_a:PROC
EXTERN fji_hook_b:PROC
EXTERN fji_hook_c:PROC
EXTERN fji_hook_d:PROC
EXTERN fji_hook_e:PROC
EXTERN fji_hook_f:PROC
.data
fji_cont_a        dq 0     ; 182CB6D  test rax,rax
fji_cont_b_normal dq 0     ; 9AE862   mov [rdi+8],eax
fji_cont_b_skip   dq 0     ; 9AE865   cmp ebp,[rdi+1Ch]  (rejoin after the store)
fji_operand_b     dq 0     ; absolute address of the RIP-relative operand of 9AE85C: (9AE85C+6)+disp32
fji_cont_c_fall   dq 0     ; 198A3A1  movsxd r15,[r14+27B4h]
fji_cont_c_taken  dq 0     ; 198A170  the jb target
fji_alt_c         dq 0     ; test-only alternate for C (no product use)
fji_cont_d_fall   dq 0     ; 9AE78D   cmp ebp,6 (stock/unscoped application)
fji_cont_d_taken  dq 0     ; 9AE828   selector-3 path
fji_alt_d         dq 0     ; 9AE865   admitted extra: rejoin after the raw slot-3 release and clear (R768)
fji_alt2_d        dq 0     ; 9AE871   rejected scoped application: existing probe-complete no-effect epilogue (R768)
fji_cont_e_fall   dq 0     ; A95FEF   accepted same-selector completion
fji_cont_e_taken  dq 0     ; A96078   existing no-survivor exit
fji_alt_e         dq 0     ; A96078   no-survivor exit for a scoped extra whose application failed (R768)
fji_alt2_e        dq 0     ; spare
fji_alt2_c        dq 0     ; spare
fji_cont_f        dq 0     ; 182CACD  instruction after the displaced mov rsi,[rip+disp]
fji_operand_f     dq 0     ; absolute operand of 182CAC6 : (182CAC6+7)+disp32
fji_misaligned    dq 0
.code
FJI_ENTER MACRO            ; after pushfq and the alignment test; 15 registers, then flags below them = FjiState
 push rax
 push rcx
 push rdx
 push r8
 push r9
 push r10
 push r11
 push rbx
 push rbp
 push rsi
 push rdi
 push r12
 push r13
 push r14
 push r15
 sub rsp,0A0h
 movdqu xmmword ptr [rsp+20h],xmm0
 movdqu xmmword ptr [rsp+30h],xmm1
 movdqu xmmword ptr [rsp+40h],xmm2
 movdqu xmmword ptr [rsp+50h],xmm3
 movdqu xmmword ptr [rsp+60h],xmm4
 movdqu xmmword ptr [rsp+70h],xmm5
ENDM
FJI_CALL MACRO hook
 lea rcx,[rsp+0A0h]
 call hook
 mov [rsp+80h],eax         ; hook result survives in the spare frame bytes until the branch below
 movdqu xmm0,xmmword ptr [rsp+20h]
 movdqu xmm1,xmmword ptr [rsp+30h]
 movdqu xmm2,xmmword ptr [rsp+40h]
 movdqu xmm3,xmmword ptr [rsp+50h]
 movdqu xmm4,xmmword ptr [rsp+60h]
 movdqu xmm5,xmmword ptr [rsp+70h]
ENDM
FJI_POPS MACRO             ; every register, then flags; add/pop do not touch flags before popfq
 add rsp,0A0h
 pop r15
 pop r14
 pop r13
 pop r12
 pop rdi
 pop rsi
 pop rbp
 pop rbx
 pop r11
 pop r10
 pop r9
 pop r8
 pop rdx
 pop rcx
 pop rax
 popfq
ENDM

; Site A: 182CB67  mov [rbp+1CC8h],cl. The hook runs first and may change CL (state.rcx); the store is replayed with the restored RCX.
fji_stub_a PROC
 pushfq
 test spl,8
 jz a_bypass
 FJI_ENTER
 FJI_CALL fji_hook_a
 FJI_POPS
 mov [rbp+1CC8h],cl
 jmp qword ptr [fji_cont_a]
a_bypass:
 lock inc qword ptr [fji_misaligned]
 popfq
 mov [rbp+1CC8h],cl
 jmp qword ptr [fji_cont_a]
fji_stub_a ENDP

; Site B: 9AE85C  mov eax,[rip+disp32]. The load is replayed first through the TRUE operand address (absolute, from the cell) so EAX is the stock value
; when the hook runs; a nonzero hook result continues at the rejoin 9AE865 and skips the store at 9AE862.
fji_stub_b PROC
 mov rax,qword ptr [fji_operand_b]
 mov eax,dword ptr [rax]
 pushfq
 test spl,8
 jz b_bypass
 FJI_ENTER
 FJI_CALL fji_hook_b
 cmp dword ptr [rsp+80h],0
 jne b_skip
 FJI_POPS
 jmp qword ptr [fji_cont_b_normal]
b_skip:
 FJI_POPS
 jmp qword ptr [fji_cont_b_skip]
b_bypass:
 lock inc qword ptr [fji_misaligned]
 popfq
 jmp qword ptr [fji_cont_b_normal]
fji_stub_b ENDP

; Conditional sites (a displaced jcc rel32): C 198A39B jb, D 9AE787 je, E A95FE9 jne. The flags set by the preceding cmp are live at entry and are
; restored before the replayed jcc, which therefore tests the real flags (or the flags a hook edited in state.flags). Hook result 0 = replay the stock
; branch (taken or fall-through); nonzero = continue at the site's alternate cell (one bounded alternative, e.g. an existing epilogue), flags restored.
COND_STUB MACRO name,hook,jcc,fall,taken,alt1,alt2
 LOCAL bypass,takenpath,takenbp,alt1path,alt2path
name PROC
 pushfq
 test spl,8
 jz bypass
 FJI_ENTER
 FJI_CALL hook
 cmp dword ptr [rsp+80h],1
 je alt1path
 cmp dword ptr [rsp+80h],2
 je alt2path
 FJI_POPS
 jcc takenpath
 jmp qword ptr [fall]
takenpath:
 jmp qword ptr [taken]
alt1path:
 FJI_POPS
 jmp qword ptr [alt1]
alt2path:
 FJI_POPS
 jmp qword ptr [alt2]
bypass:
 lock inc qword ptr [fji_misaligned]
 popfq
 jcc takenbp
 jmp qword ptr [fall]
takenbp:
 jmp qword ptr [taken]
name ENDP
ENDM
COND_STUB fji_stub_c,fji_hook_c,jb,fji_cont_c_fall,fji_cont_c_taken,fji_alt_c,fji_alt2_c
COND_STUB fji_stub_d,fji_hook_d,je,fji_cont_d_fall,fji_cont_d_taken,fji_alt_d,fji_alt2_d
COND_STUB fji_stub_e,fji_hook_e,jne,fji_cont_e_fall,fji_cont_e_taken,fji_alt_e,fji_alt2_e
; Site F: 182CAC6  mov rsi,[rip+disp32] (7 bytes). The hook runs BEFORE the replay so RSI still holds the first manager and EDX the owner; the replay then loads the
; second manager through the true absolute operand into RSI, exactly the displaced instruction's effect.
fji_stub_f PROC
 pushfq
 test spl,8
 jz f_bypass
 FJI_ENTER
 FJI_CALL fji_hook_f
 FJI_POPS
 mov rsi,qword ptr [fji_operand_f]
 mov rsi,qword ptr [rsi]
 jmp qword ptr [fji_cont_f]
f_bypass:
 lock inc qword ptr [fji_misaligned]
 popfq
 mov rsi,qword ptr [fji_operand_f]
 mov rsi,qword ptr [rsi]
 jmp qword ptr [fji_cont_f]
fji_stub_f ENDP
IFDEF EIF_SLOT_TABLE_LAST_WEAPON
PUBLIC lw_recent, lw_weapon, lw_return
PUBLIC lw_distinct, lw_skip, lw_weapon_store, lw_support, lw_continue, lw_compare
EXTERN lw_admit_departure:PROC, lw_read_vacancy:PROC
.data
lw_distinct dq 0
lw_skip dq 0
lw_weapon_store dq 0
lw_support dq 0
lw_continue dq 0
lw_compare dq 0
.code

; The original equality test and stores stay in A93E90. The second predicate
; is reached for an added selector only after the first admitted it.
lw_recent PROC
 lea eax,[rcx-1]
 cmp eax,3
 jbe lw_recent_accept
 cmp ecx,9
 jb lw_recent_reject
 pushfq
 test spl,8
 jz lw_recent_bypass
 FJI_ENTER
 FJI_CALL lw_admit_departure
 cmp dword ptr [rsp+80h],1
 je lw_recent_proven
 FJI_POPS
 jmp lw_recent_reject
lw_recent_proven:
 FJI_POPS
lw_recent_accept:
 cmp eax,3
 jmp qword ptr [lw_distinct]
lw_recent_bypass:
 popfq
lw_recent_reject:
 cmp eax,3
 jmp qword ptr [lw_skip]
lw_recent ENDP

lw_weapon PROC
 cmp eax,2
 jbe lw_write_weapon
 cmp ecx,9
 jb lw_no_weapon
lw_write_weapon:
 cmp eax,2
 jmp qword ptr [lw_weapon_store]
lw_no_weapon:
 cmp eax,2
 jmp qword ptr [lw_skip]
lw_weapon ENDP

; Entry is after [rdi+4] has been set to the remembered slot. Only a verified
; vacancy supplies EBX to the existing comparison. Reproduce the native CMP
; before the stock continuations so their incoming flags are identical.
lw_return PROC
 cmp r14d,3
 je lw_stock_support
 cmp r14d,9
 jb lw_same_route
 pushfq
 test spl,8
 jz lw_return_bypass
 FJI_ENTER
 FJI_CALL lw_read_vacancy
 cmp dword ptr [rsp+80h],1
 je lw_empty
 FJI_POPS
 jmp lw_same_route
lw_empty:
 FJI_POPS
 jmp qword ptr [lw_compare]
lw_return_bypass:
 popfq
lw_same_route:
 cmp r14d,3
 jmp qword ptr [lw_continue]
lw_stock_support:
 jmp qword ptr [lw_support]
lw_return ENDP
ENDIF
IFDEF EIF_DEFAULT_THROWABLE_WHEEL
PUBLIC dtw_native_stub,dtw_native_yes,dtw_native_quick,dtw_native_operand
EXTERN dtw_native_decide:PROC
.data
dtw_native_yes dq 0
dtw_native_quick dq 0
dtw_native_operand dq 0
.code
dtw_native_stub PROC
 pushfq
 test spl,8
 jz dtw_native_bypass
 FJI_ENTER
 FJI_CALL dtw_native_decide
 cmp dword ptr [rsp+80h],2
 je dtw_equip_true
 cmp dword ptr [rsp+80h],1
 je dtw_equip_false
 FJI_POPS
 jmp dtw_equip_stock
dtw_equip_true:
 FJI_POPS
 jmp qword ptr [dtw_native_yes]
dtw_equip_false:
 FJI_POPS
 cmp eax,eax
 jmp qword ptr [dtw_native_quick]
dtw_native_bypass:
 popfq
dtw_equip_stock:
 push rax
 mov rax,qword ptr [dtw_native_operand]
 lea rax,[r12+rax]
 cmp byte ptr [rax+r9],0
 pop rax
 jmp qword ptr [dtw_native_quick]
dtw_native_stub ENDP
ENDIF
END
