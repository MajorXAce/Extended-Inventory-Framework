; R779 mode-2 tail only, after the native producer restores its frame.
; No new stack frame. The native 182BAF0 prologue overwrites arithmetic
; flags before inspecting any and consumes the same incoming RCX/stack.
EXTERN ewn_private_donor:QWORD
EXTERN ewn_layout_original:QWORD
EXTERN ewn_definition_count:DWORD
EXTERN ewn_definition_layout_seen:DWORD
PUBLIC ewn_donor_layout_thunk
.code
ewn_donor_layout_thunk PROC
    cmp rcx,qword ptr [ewn_private_donor]
    jne forward
    cmp dword ptr [rcx+1ce0h],2
    jne forward
    mov eax,dword ptr [ewn_definition_count]
    test eax,eax
    jz donor_default
    mov dword ptr [rcx+1cd4h],eax
    mov dword ptr [ewn_definition_layout_seen],1
    jmp forward
donor_default:
    mov dword ptr [rcx+1cd4h],6
forward:
    jmp qword ptr [ewn_layout_original]
ewn_donor_layout_thunk ENDP

IFDEF EIF_ASTRA_LINKED_WINDOWS
; Build 25480438. Leaf tail adapters for the nine shared Equipment windows.
; No calls, stack edits or new nonvolatile clobbers. The original surrounding
; function owns the stack and nonvolatile frame at each resumed instruction.
OPTION CASEMAP:NONE

EXTERN astra_child:QWORD
EXTERN astra_payload:QWORD
EXTERN astra_pictures:QWORD
EXTERN astra_mode:DWORD
EXTERN astra_count:DWORD
EXTERN astra_available:DWORD
EXTERN astra_dormant_child:QWORD
EXTERN astra_dst:QWORD

.code

; Destination slots follow the pinned C table in mode-014-fixture.c.
TAIL MACRO index
    DB 040h  ; Redundant REX preserves the memory operand and makes this an inherited-frame tail.
    jmp QWORD PTR [astra_dst + index * 8]
ENDM

CHECK_CHILD MACRO wheel, rejected
    cmp wheel,QWORD PTR [astra_child]
    jne rejected
    mov r10d,DWORD PTR [astra_mode]
    cmp r10d,DWORD PTR [wheel+1CE0h]
    jne rejected
ENDM

PUBLIC astra_setup_default
astra_setup_default PROC
    je donor
    ; This setup belongs to the closed child under its original constructor.
    cmp rcx,QWORD PTR [astra_dormant_child]
    jne active
    cmp edx,2                  ; original dispatcher has subtracted one
    jne active
    cmp DWORD PTR [rcx+1CE0h],3
    jne active
    cmp BYTE PTR [rcx+1CD0h],1
    jne active
    mov DWORD PTR [rcx+1CD4h],0
    TAIL 3                     ; stock availability clear and population
active:
    CHECK_CHILD rcx, fallback
donor:
    TAIL 0
fallback:
    TAIL 1
PUBLIC astra_setup_default_end
astra_setup_default_end LABEL BYTE
astra_setup_default ENDP

PUBLIC astra_setup_count
astra_setup_count PROC
    CHECK_CHILD rcx, stock
    mov r10d,DWORD PTR [astra_count]
    mov DWORD PTR [rcx+1CD4h],r10d
    TAIL 2
stock:
    mov DWORD PTR [rcx+1CD4h],8
    TAIL 2
PUBLIC astra_setup_count_end
astra_setup_count_end LABEL BYTE
astra_setup_count ENDP

PUBLIC astra_setup_tail
astra_setup_tail PROC
    CHECK_CHILD rbx, stock
    TAIL 3
stock:
    mov rcx,rbx
    mov rbx,QWORD PTR [rsp+38h]
    TAIL 4
PUBLIC astra_setup_tail_end
astra_setup_tail_end LABEL BYTE
astra_setup_tail ENDP

PUBLIC astra_population_default
astra_population_default PROC
    je stock_mode2
    CHECK_CHILD r13, fallback
    ; The native setup cleared availability. Empty display sectors go
    ; directly to the original transform without borrowing row zero's icon.
    cmp DWORD PTR [astra_count],4
    je configured_row
    cmp DWORD PTR [astra_count],8
    jne owned_row
    test edi,edi
    jne fallback
    ; Supply the occupied row and picture to the stock Drop setter and
    ; its material property. The stock arm restores RBP before layout.
    mov BYTE PTR [rbp],1
    mov rbp,QWORD PTR [astra_payload]
    TAIL 20
configured_row:
    cmp edi,4
    jae fallback
    bt DWORD PTR [astra_available],edi
    setc BYTE PTR [rbp]
    lea r10,astra_pictures
    mov r10,QWORD PTR [r10+rdi*8]
    test r10,r10
    jz fallback
    mov rbp,r10
    TAIL 20
owned_row:
    mov rbx,QWORD PTR [astra_payload]
    TAIL 6
stock_mode2:
    TAIL 5
fallback:
    TAIL 7
PUBLIC astra_population_default_end
astra_population_default_end LABEL BYTE
astra_population_default ENDP

PUBLIC astra_open_setup
astra_open_setup PROC
    CHECK_CHILD rcx, stock
    cmp edx,r10d
    jne stock
    TAIL 8
stock:
    xor r8b,r8b
    cmp edx,2
    jne normal
    TAIL 9
normal:
    TAIL 10
PUBLIC astra_open_setup_end
astra_open_setup_end LABEL BYTE
astra_open_setup ENDP

PUBLIC astra_open_operation
astra_open_operation PROC
    mov DWORD PTR [rbx+1CD8h],8
    cmp eax,2
    jbe stock
    CHECK_CHILD rbx, refusal
    cmp eax,r10d
    jne refusal
    cmp BYTE PTR [rbx+1CD0h],0
    jne refusal
    mov edx,22200946h
    TAIL 12
stock:
    TAIL 11
refusal:
    TAIL 13
PUBLIC astra_open_operation_end
astra_open_operation_end LABEL BYTE
astra_open_operation ENDP

PUBLIC astra_update_input
astra_update_input PROC
    cmp eax,2
    jbe stock
    CHECK_CHILD r15, refusal
    cmp eax,r10d
    jne refusal
    cmp BYTE PTR [r15+1CD0h],0
    jne refusal
    mov edx,0DD274583h
    TAIL 14
stock:
    mov edx,DWORD PTR [rcx+rax*4+2307520h]
    TAIL 14
refusal:
    TAIL 15
PUBLIC astra_update_input_end
astra_update_input_end LABEL BYTE
astra_update_input ENDP

PUBLIC astra_update_selected
astra_update_selected PROC
    cmp eax,2
    jbe stock
    CHECK_CHILD r15, refusal
    cmp eax,r10d
    jne refusal
    cmp BYTE PTR [r15+1CD0h],0
    jne refusal
    mov edx,39425A55h
    TAIL 16
stock:
    mov edx,DWORD PTR [rcx+rax*4+2307540h]
    TAIL 16
refusal:
    TAIL 17
PUBLIC astra_update_selected_end
astra_update_selected_end LABEL BYTE
astra_update_selected ENDP

PUBLIC astra_end_operation
astra_end_operation PROC
    mov eax,DWORD PTR [rbx+1CE0h]
    cmp eax,2
    jbe resume_compare
    CHECK_CHILD rbx, refusal
    cmp BYTE PTR [rbx+1CD0h],1
    jne refusal
    mov eax,2
resume_compare:
    ; Reproduce the exact ordinal comparison before the saved JNE; no stack edits.
    cmp DWORD PTR [rbx+1CD8h],-1
    TAIL 18
refusal:
    TAIL 19
PUBLIC astra_end_operation_end
astra_end_operation_end LABEL BYTE
astra_end_operation ENDP



OPTION DOTNAME
EXTERN ewn_astra_gs_delegate:PROC
.xdata SEGMENT READONLY
 ALIGN 4
PUBLIC astra_setup_default_unwind
astra_setup_default_unwind LABEL BYTE
 DB 001h,000h,004h,000h,000h,034h,007h,000h,000h,032h,000h,070h
 ALIGN 4
PUBLIC astra_setup_count_unwind
astra_setup_count_unwind LABEL BYTE
 DB 001h,000h,004h,000h,000h,034h,007h,000h,000h,032h,000h,070h
 ALIGN 4
PUBLIC astra_setup_tail_unwind
astra_setup_tail_unwind LABEL BYTE
 DB 001h,000h,004h,000h,000h,034h,007h,000h,000h,032h,000h,070h
 ALIGN 4
PUBLIC astra_population_default_unwind
astra_population_default_unwind LABEL BYTE
 DB 001h,000h,016h,000h,000h,078h,00Bh,000h,000h,068h,00Ch,000h,000h,0B8h,007h,000h,000h,0A8h,008h,000h,000h,098h,009h,000h,000h,088h,00Ah,000h,000h,001h,01Bh,000h,000h,0F0h,000h,0E0h,000h,0D0h,000h,0C0h,000h,070h,000h,060h,000h,050h,000h,030h
 ALIGN 4
PUBLIC astra_open_setup_unwind
astra_open_setup_unwind LABEL BYTE
 DB 001h,000h,004h,000h,000h,078h,003h,000h,000h,072h,000h,030h
 ALIGN 4
PUBLIC astra_open_operation_unwind
astra_open_operation_unwind LABEL BYTE
 DB 001h,000h,004h,000h,000h,078h,003h,000h,000h,072h,000h,030h
 ALIGN 4
PUBLIC astra_update_input_unwind
astra_update_input_unwind LABEL BYTE
 DB 019h,000h,013h,000h,000h,088h,00Bh,000h,000h,078h,00Ch,000h,000h,068h,00Dh,000h,000h,074h,024h,000h,000h,064h,023h,000h,000h,034h,022h,000h,000h,001h,01Ch,000h,000h,0F0h,000h,0E0h,000h,0D0h,000h,0C0h,000h,050h,000h,000h
 DD IMAGEREL ewn_astra_gs_delegate
 DD 0182A807h,0,02575890h
 ALIGN 4
PUBLIC astra_update_selected_unwind
astra_update_selected_unwind LABEL BYTE
 DB 019h,000h,013h,000h,000h,088h,00Bh,000h,000h,078h,00Ch,000h,000h,068h,00Dh,000h,000h,074h,024h,000h,000h,064h,023h,000h,000h,034h,022h,000h,000h,001h,01Ch,000h,000h,0F0h,000h,0E0h,000h,0D0h,000h,0C0h,000h,050h,000h,000h
 DD IMAGEREL ewn_astra_gs_delegate
 DD 0182A926h,0,02575890h
 ALIGN 4
PUBLIC astra_end_operation_unwind
astra_end_operation_unwind LABEL BYTE
 DB 001h,000h,00Ah,000h,000h,088h,003h,000h,000h,078h,004h,000h,000h,068h,005h,000h,000h,034h,00Eh,000h,000h,0B2h,000h,070h
.xdata ENDS
.pdata SEGMENT READONLY
 ALIGN 4
 DD IMAGEREL astra_setup_default,IMAGEREL astra_setup_default_end,IMAGEREL astra_setup_default_unwind
 DD IMAGEREL astra_setup_count,IMAGEREL astra_setup_count_end,IMAGEREL astra_setup_count_unwind
 DD IMAGEREL astra_setup_tail,IMAGEREL astra_setup_tail_end,IMAGEREL astra_setup_tail_unwind
 DD IMAGEREL astra_population_default,IMAGEREL astra_population_default_end,IMAGEREL astra_population_default_unwind
 DD IMAGEREL astra_open_setup,IMAGEREL astra_open_setup_end,IMAGEREL astra_open_setup_unwind
 DD IMAGEREL astra_open_operation,IMAGEREL astra_open_operation_end,IMAGEREL astra_open_operation_unwind
 DD IMAGEREL astra_update_input,IMAGEREL astra_update_input_end,IMAGEREL astra_update_input_unwind
 DD IMAGEREL astra_update_selected,IMAGEREL astra_update_selected_end,IMAGEREL astra_update_selected_unwind
 DD IMAGEREL astra_end_operation,IMAGEREL astra_end_operation_end,IMAGEREL astra_end_operation_unwind
.pdata ENDS
ENDIF
END
