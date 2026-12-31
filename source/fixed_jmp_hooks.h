/* R767 hook side of the fixed-site JMP stubs. A stub saves registers and flags into FjiState, calls one of these C entries, restores
 * (possibly modified) state, replays its own displaced instruction and jumps to a continuation. Hooks are inert (NULL) until a caller
 * sets a policy. A hook runs on a COPY of the state under SEH: a fault commits nothing and counts, so stock behaviour continues. */
#ifndef FIXED_JMP_HOOKS_H
#define FIXED_JMP_HOOKS_H
#include <windows.h>
#include <stdint.h>
/* Layout equals the push order in fixed_jmp_stubs.asm, lowest address first. flags is RFLAGS as pushed by pushfq at stub entry. */
typedef struct FjiState {uint64_t r15,r14,r13,r12,rdi,rsi,rbp,rbx,r11,r10,r9,r8,rdx,rcx,rax,flags;} FjiState;   /* callee-saved registers are saved, exposed and restored; a hook that edits one owns the result */
/* Return value: 0 = continue normally. B: nonzero = skip the store. C/D/E: 1 = first alternate cell, 2 = second alternate cell, anything else = stock. A and F ignore it. */
typedef unsigned (*FjiPolicy)(FjiState*);
enum {FJI_SITE_A=0,FJI_SITE_B,FJI_SITE_C,FJI_SITE_D,FJI_SITE_E,FJI_SITE_F,FJI_SITES};
static FjiPolicy fji_policy[FJI_SITES];
static volatile LONG fji_calls[FJI_SITES],fji_faults[FJI_SITES];
static unsigned fji_run(unsigned site,FjiState* live)
{
 FjiState copy=*live;unsigned result=0;
 InterlockedIncrement(&fji_calls[site]);
 if(!fji_policy[site])return 0;
 __try{result=fji_policy[site](&copy);}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedIncrement(&fji_faults[site]);return 0;}
 *live=copy;return result;
}
unsigned fji_hook_a(FjiState* s){return fji_run(FJI_SITE_A,s);}   /* before 182CB67 (availability store): state.rcx low byte is the byte that will be stored */
unsigned fji_hook_b(FjiState* s){return fji_run(FJI_SITE_B,s);}   /* after the 9AE85C load: state.rax low 32 bits is the loaded value; nonzero return = skip 9AE862's store */
unsigned fji_hook_c(FjiState* s){return fji_run(FJI_SITE_C,s);}   /* at 198A39B: state.flags is the compare result that jb will use */
unsigned fji_hook_d(FjiState* s){return fji_run(FJI_SITE_D,s);}   /* at 9AE787 (je): state.flags is the ZF from cmp ebp,3; nonzero = alternate cell */
unsigned fji_hook_e(FjiState* s){return fji_run(FJI_SITE_E,s);}   /* at A95FE9 (jne): state.flags is the ZF from the selection compare; nonzero = alternate cell */
unsigned fji_hook_f(FjiState* s){return fji_run(FJI_SITE_F,s);}   /* before 182CAC6 (first manager still in RSI, owner in EDX, row in RDI) */
#endif
