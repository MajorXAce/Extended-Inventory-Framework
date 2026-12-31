/* Research-only register boundary. Not linked into the installed observer. */
#ifndef USS_CONSTRUCTOR_OBSERVATION_BRIDGE_H
#define USS_CONSTRUCTOR_OBSERVATION_BRIDGE_H
#include <stdint.h>
#include <stddef.h>
typedef struct ConstructorCall { uint64_t controller,actor,weapon,fourth,caller; } ConstructorCall;
typedef struct ConstructorContext {
    unsigned char shadow[32],xmm[16][16];
    uint32_t mxcsr; uint16_t x87_control; unsigned char padding[10];
    uint64_t gpr[15],flags; /* r15,r14,...,r8,rdi,rsi,rbp,rbx,rdx,rcx,rax */
} ConstructorContext;
_Static_assert(offsetof(ConstructorContext,gpr)==0x130 && offsetof(ConstructorContext,flags)==0x1a8 && sizeof(ConstructorContext)==0x1b0,"Constructor assembly layout");
extern void* constructor_original;
extern void constructor_observation_bridge(void);
/* Callback result is a private recording token, never a native return value. */
uint64_t constructor_observe(unsigned stage,const ConstructorCall*,const ConstructorContext*,uint64_t token);
#endif
