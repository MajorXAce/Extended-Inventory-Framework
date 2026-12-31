; The join sync's held-item lookup (EIF-MULTIPLAYER-022). Entered by a redirected CALL at 9B03F8, which was "call FD9D40"
; with ecx = ebx = the item the game found in the selected slot. Its table covers slots 1 to 6, so for an added slot
; both are zero. Then ask EIF's table, leave the answer in ebx (the game passes ebx on to its message) and go to the
; function the game was calling. r14+8 = the character, rsi+rdi*8 = its inventory row. Every volatile register is dead
; here: this is a call site. rbx, rsi, rdi, r14 and xmm6 are preserved by the C function.
option casemap:none
EXTERN stj_answer:PROC
PUBLIC stj_bridge, stj_entity
.data
stj_entity dq 0
.code
stj_bridge PROC FRAME
 sub rsp, 28h
 .allocstack 28h
 .endprolog
 test ebx, ebx
 jnz done
 mov ecx, dword ptr [r14+8]
 lea rdx, [rsi+rdi*8]
 call stj_answer
 mov ebx, eax
done:
 mov ecx, ebx
 add rsp, 28h
 jmp qword ptr [stj_entity]
stj_bridge ENDP
END
