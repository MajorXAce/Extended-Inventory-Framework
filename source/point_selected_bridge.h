/* Post-collector call frame. Observation is not native-call authority.
 * The callback returns 0 to preserve RBX, or bit63|member32 after independent
 * owner/registration/thread/lifetime qualification. No game reads here. */
#ifndef EIF_POINT_SELECTED_BRIDGE_H
#define EIF_POINT_SELECTED_BRIDGE_H
#include <stdint.h>
#include <stddef.h>
typedef struct PointSelectedFrame {
 uint64_t rax,rcx,rdx,rbx,parent_rbp,rsi,rdi,r8,r9,r10,r11,r12,r13,r14,r15;
 uint64_t private_result;
 unsigned char xmm[16][16];uint32_t mxcsr;uint16_t fp_control,reserved;
 uint64_t native_rsp,return_address;
} PointSelectedFrame;
_Static_assert(offsetof(PointSelectedFrame,xmm)==0x80,"assembly XMM offset");
_Static_assert(offsetof(PointSelectedFrame,native_rsp)==0x188,"assembly stack offset");
_Static_assert(sizeof(PointSelectedFrame)==0x198,"assembly frame size");
#endif
