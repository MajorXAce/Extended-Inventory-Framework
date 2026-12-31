extern ping_original:qword
extern ping_current_extra:proc
public ping_call

.code
ping_call proc frame
    sub rsp, 0d8h
    .allocstack 0d8h
    .endprolog

    mov [rsp+20h], rcx
    mov [rsp+28h], edx
    mov [rsp+30h], r8d
    call qword ptr [ping_original]

    test al, al
    jnz done

    ; The caller tests AL. Keep the native outputs, changing only AL on a match.
    mov [rsp+38h], rax
    mov [rsp+40h], rcx
    mov [rsp+48h], rdx
    mov [rsp+50h], r8
    mov [rsp+58h], r9
    mov [rsp+60h], r10
    mov [rsp+68h], r11
    movaps [rsp+70h], xmm0
    movaps [rsp+80h], xmm1
    movaps [rsp+90h], xmm2
    movaps [rsp+0a0h], xmm3
    movaps [rsp+0b0h], xmm4
    movaps [rsp+0c0h], xmm5
    mov rcx, [rsp+20h]
    mov edx, [rsp+28h]
    mov r8d, [rsp+30h]
    call ping_current_extra
    test eax, eax
    jz restore
    mov byte ptr [rsp+38h], 1
restore:
    mov rax, [rsp+38h]
    mov rcx, [rsp+40h]
    mov rdx, [rsp+48h]
    mov r8, [rsp+50h]
    mov r9, [rsp+58h]
    mov r10, [rsp+60h]
    mov r11, [rsp+68h]
    movaps xmm0, [rsp+70h]
    movaps xmm1, [rsp+80h]
    movaps xmm2, [rsp+90h]
    movaps xmm3, [rsp+0a0h]
    movaps xmm4, [rsp+0b0h]
    movaps xmm5, [rsp+0c0h]
done:
    add rsp, 0d8h
    ret
ping_call endp
end
