option casemap:none
; Shims for the create-on-equip path (EIF_TMPSITE_* in temporary_equip_sites.h). Each shim is entered by a 5-byte
; jmp that replaces a pinned window; it calls one C entry through eif_tmpsite_fn, then either runs the displaced
; instructions (stock) or diverts to a pinned native label. Native addresses are game-base + RVA (eif_tmpsite_base),
; never absolute. r11 is the only scratch register left clobbered: the pinned windows and their continuations do not
; read it (checked with Capstone), and every stock path that follows a native call overwrites it anyway.
; Stack: body rsp is 16-byte aligned at every window; the 50h allocation keeps the C call aligned with shadow space.
; Unwind data (012): each shim carries flattened RUNTIME_FUNCTION ranges that describe its own pushes/alloc plus the
; stock frame of the function that holds the window (decoded from the retained exception directory by tools/gen_unwind.py).
; They restore caller state only; the stock frame's own exception handler (state-based) is NOT invoked through a shim.
EXTERN eif_tmpsite_gs_delegate:PROC   ; temporary_equip_gs_delegate.h: runs the stock GS handler for the stock frame a shim stands in
.data
PUBLIC eif_tmpsite_base
PUBLIC eif_tmpsite_fn
eif_tmpsite_base QWORD 0
IFDEF EIF_TMP_OBSERVE
eif_tmpsite_fn   QWORD 10 dup(0)  ; slots 8 lookup observer(resource,result,owner_src)  9 spawn observer(creation,resource,owner_src)
ELSE
eif_tmpsite_fn   QWORD 8 dup(0)
ENDIF
; 0 fresh(record)  1 existing(record)  2 spawn(key,res)  3 handoff(owner,member)
                                   ; 4 incoming consumer(selector,row_member)  5 final consumer(selector,row_member)  6 admitted(selector)
.code
; The tag names a label before and after the stack adjustment. The unwind table (temporary_equip_sites_unwind.inc, produced
; by unwind/gen_unwind.py from these tags) gives each of the two stack states its own RUNTIME_FUNCTION range, so the label
; positions are part of the unwind contract: do not reorder or insert instructions inside these two macros.
; One 50h allocation (not pushes): the volatile registers are saved into it, which needs no unwind code, and the allocation is a
; multiple of 16, so the stock frame's xmm save slots stay representable when the flattened record rebases them (see gen_unwind.py).
; Layout: [rsp+0..20h) shadow space for the C call, then rax rcx rdx r8 r9 r10. Same alignment as six pushes + 20h.
SAVE_REGS macro tag
tag&_0::
 sub rsp, 50h
tag&_1::
 mov qword ptr [rsp+20h], rax
 mov qword ptr [rsp+28h], rcx
 mov qword ptr [rsp+30h], rdx
 mov qword ptr [rsp+38h], r8
 mov qword ptr [rsp+40h], r9
 mov qword ptr [rsp+48h], r10
endm
RESTORE_REGS macro tag
 mov r10, qword ptr [rsp+48h]
 mov r9, qword ptr [rsp+40h]
 mov r8, qword ptr [rsp+38h]
 mov rdx, qword ptr [rsp+30h]
 mov rcx, qword ptr [rsp+28h]
 mov rax, qword ptr [rsp+20h]
tag&_0::
 add rsp, 50h
tag&_1::
endm
TO_RVA macro rva
 mov r11, qword ptr [eif_tmpsite_base]
 add r11, rva
 jmp r11
endm

PUBLIC eif_tmpsite_shim_fresh
eif_tmpsite_shim_fresh PROC          ; A93949: mov rcx,r15 / mov [r15+14h],r8d / call A94340
 SAVE_REGS fresh_s1
 mov rcx, r15
 call qword ptr [eif_tmpsite_fn]
 mov r11d, eax
 RESTORE_REGS fresh_r1
 cmp r11d, 0FFFFFFFFh                ; adapter not configured or not our request: stock
 je fresh_stock
 test r11d, r11d
 je fresh_consume
	TO_RVA 0A93957h                       ; declined: stock no-request path
fresh_consume:
	TO_RVA 0A93955h
fresh_stock:
 mov rcx, r15
 mov dword ptr [r15+14h], r8d
 mov r11, qword ptr [eif_tmpsite_base]
 add r11, 0A94340h
 call r11
	TO_RVA 0A93955h
PUBLIC eif_tmpsite_shim_fresh_uwend
eif_tmpsite_shim_fresh_uwend::
eif_tmpsite_shim_fresh ENDP

PUBLIC eif_tmpsite_shim_existing
eif_tmpsite_shim_existing PROC       ; A954A5: mov rcx,r15 / call A94340
 SAVE_REGS existing_s1
 mov rcx, r15
 call qword ptr [eif_tmpsite_fn+8]
 mov r11d, eax
 RESTORE_REGS existing_r1
 cmp r11d, 0FFFFFFFFh
 je exist_stock
 test r11d, r11d
 je exist_consume
	TO_RVA 0A954AFh
exist_consume:
	TO_RVA 0A954ADh
exist_stock:
 mov rcx, r15
 mov r11, qword ptr [eif_tmpsite_base]
 add r11, 0A94340h
 call r11
	TO_RVA 0A954ADh
PUBLIC eif_tmpsite_shim_existing_uwend
eif_tmpsite_shim_existing_uwend::
eif_tmpsite_shim_existing ENDP

PUBLIC eif_tmpsite_shim_spawn
eif_tmpsite_shim_spawn PROC          ; A94C57: mov r8,rdi / mov edx,eax   (eax = allocated key)
IFDEF EIF_TMP_OBSERVE
 SAVE_REGS spawn_o1                           ; passive observation first: r9 = creation data (lea r9,[rbp-50h] at A94C53), rdi = frame resource, r13 = request
 mov rcx, r9
 mov rdx, rdi
 mov r8, r13
 call qword ptr [eif_tmpsite_fn+48h]
 RESTORE_REGS spawn_or1
ENDIF
 SAVE_REGS spawn_s1
 mov ecx, eax
 mov rdx, rdi
 call qword ptr [eif_tmpsite_fn+10h]
 mov r11, rax                        ; resource chosen by the entry (stock unless admitted)
 RESTORE_REGS spawn_r1
 mov r8, r11
 mov edx, eax
	TO_RVA 0A94C5Ch
PUBLIC eif_tmpsite_shim_spawn_uwend
eif_tmpsite_shim_spawn_uwend::
eif_tmpsite_shim_spawn ENDP

IFDEF EIF_TMP_OBSERVE
PUBLIC eif_tmpsite_shim_lookup
eif_tmpsite_shim_lookup PROC         ; A94B14: call 508E90   (rcx = rdi = resource; the stock frame reads rax at A94B19)
 mov r11, qword ptr [eif_tmpsite_base]
 add r11, 508E90h
 call r11                            ; the ORIGINAL call, once, with the stock registers and stock stack alignment
 SAVE_REGS lookup_s1                           ; rax (the unchanged result) is preserved and restored
 mov rcx, rdi
 mov rdx, rax
 mov r8, r13
 call qword ptr [eif_tmpsite_fn+40h]
 RESTORE_REGS lookup_r1
	TO_RVA 0A94B19h
PUBLIC eif_tmpsite_shim_lookup_uwend
eif_tmpsite_shim_lookup_uwend::
eif_tmpsite_shim_lookup ENDP
ENDIF

PUBLIC eif_tmpsite_shim_handoff
eif_tmpsite_shim_handoff PROC        ; A94C69 is shared by selector 4 and the selector-5 frame.
 test r9b, r9b                       ; stock grenade enters with flag 1; skip the Samples binding callback
 jnz handoff_stock
 SAVE_REGS handoff_s1
 mov ecx, dword ptr [r13+8]
 mov edx, ebx
 call qword ptr [eif_tmpsite_fn+18h]
 RESTORE_REGS handoff_r1
handoff_stock:
 mov edx, dword ptr [r13+8]
 mov r8d, ebx
	TO_RVA 0A94C70h
PUBLIC eif_tmpsite_shim_handoff_uwend
eif_tmpsite_shim_handoff_uwend::
eif_tmpsite_shim_handoff ENDP

PUBLIC eif_tmpsite_shim_incoming
eif_tmpsite_shim_incoming PROC       ; 9AAC33: cmp eax,5 / ja 9AAF68   (ebp = selector, rdx = row, row+10h = held slot)
 cmp eax, 5
 jbe incoming_stock                  ; stock selectors 1..6 stay in the original table
 SAVE_REGS incoming_s1
 mov ecx, ebp
 mov edx, dword ptr [rdx+10h]
 call qword ptr [eif_tmpsite_fn+20h]
 mov r11d, eax
 RESTORE_REGS incoming_r1
 test r11d, r11d
 jz incoming_stock
 mov edi, r11d                       ; the exact member, as the stock table would have loaded it
	TO_RVA 09AAC5Fh
incoming_stock:
 cmp eax, 5
 jbe incoming_table
	TO_RVA 09AAF68h
incoming_table:
	TO_RVA 09AAC3Ch
PUBLIC eif_tmpsite_shim_incoming_uwend
eif_tmpsite_shim_incoming_uwend::
eif_tmpsite_shim_incoming ENDP

PUBLIC eif_tmpsite_shim_event
eif_tmpsite_shim_event PROC          ; 9AACBC: mov ecx,ebp / lea rax,[module base]
 cmp ebp, 6
 ja event_skip                       ; a private selector never indexes the stock event table
 mov ecx, ebp
 mov rax, qword ptr [eif_tmpsite_base]
	TO_RVA 09AACC5h
event_skip:
	TO_RVA 09AAE35h
PUBLIC eif_tmpsite_shim_event_uwend
eif_tmpsite_shim_event_uwend::
eif_tmpsite_shim_event ENDP

PUBLIC eif_tmpsite_shim_resource
eif_tmpsite_shim_resource PROC       ; A94AF6: movabs rdi,16F397CA5F51F271h   (rax = live pointer, must survive)
 SAVE_REGS resource_s1
 mov rcx, 16F397CA5F51F271h          ; the stock selector-5 resource id, exactly the displaced immediate
 call qword ptr [eif_tmpsite_fn+38h] ; the registered resource while an admitted equip runs, else the argument
 mov rdi, rax
 RESTORE_REGS resource_r1
	TO_RVA 0A94B00h
PUBLIC eif_tmpsite_shim_resource_uwend
eif_tmpsite_shim_resource_uwend::
eif_tmpsite_shim_resource ENDP

PUBLIC eif_tmpsite_shim_donor
eif_tmpsite_shim_donor PROC          ; A94784: cmp eax,5 / jne A94C8B   (eax = request+14h selector)
 cmp eax, 5
 je donor_five
 cmp eax, 6
 jbe donor_other                     ; stock selectors never ask the entry
 SAVE_REGS donor_s1
 mov ecx, eax
 call qword ptr [eif_tmpsite_fn+30h] ; the selector itself when an admitted private equip is running its original, else 0
 mov r11d, eax
 RESTORE_REGS donor_r1
 cmp r11d, eax
 jne donor_other
donor_five:
 TO_RVA 0A9478Dh
donor_other:
 TO_RVA 0A94C8Bh
PUBLIC eif_tmpsite_shim_donor_uwend
eif_tmpsite_shim_donor_uwend::
eif_tmpsite_shim_donor ENDP

PUBLIC eif_tmpsite_shim_final
eif_tmpsite_shim_final PROC          ; A94D62: cmp eax,5 / ja A94D93   (ecx = selector, rdx = row)
 cmp ecx, 6
 jbe final_stock
 SAVE_REGS final_s1
 mov edx, dword ptr [rdx+10h]
 call qword ptr [eif_tmpsite_fn+28h]
 mov r11d, eax
 RESTORE_REGS final_r1
 test r11d, r11d
 jz final_stock
 mov ebx, r11d
	TO_RVA 0A94D96h
final_stock:
 cmp eax, 5
 jbe final_lookup
	TO_RVA 0A94D93h
final_lookup:
	TO_RVA 0A94D67h
PUBLIC eif_tmpsite_shim_final_uwend
eif_tmpsite_shim_final_uwend::
eif_tmpsite_shim_final ENDP

include temporary_equip_sites_unwind.inc

; The displaced stock instructions as callable functions: this is the "original" the hook runs exactly once for an
; admitted request (rcx = request record). The fresh form is A93949..A93955 verbatim: r8d = [record+4] was loaded
; by the stock block at A93945 (mov r8d,[r15+4]) and is the value stored at +14h.
PUBLIC eif_tmpsite_original_fresh
eif_tmpsite_original_fresh PROC FRAME
 push r15
 .pushreg r15
 sub rsp, 20h
 .allocstack 20h
 .endprolog
 mov r15, rcx
 mov r8d, dword ptr [r15+4]
 mov rcx, r15
 mov dword ptr [r15+14h], r8d
 mov rax, qword ptr [eif_tmpsite_base]
 add rax, 0A94340h
 call rax
 add rsp, 20h
 pop r15
 ret
eif_tmpsite_original_fresh ENDP

PUBLIC eif_tmpsite_original_existing
eif_tmpsite_original_existing PROC FRAME
 push r15
 .pushreg r15
 sub rsp, 20h
 .allocstack 20h
 .endprolog
 mov r15, rcx
 mov rax, qword ptr [eif_tmpsite_base]
 add rax, 0A94340h
 call rax
 add rsp, 20h
 pop r15
 ret
eif_tmpsite_original_existing ENDP
END
