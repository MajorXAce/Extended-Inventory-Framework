/* Read-only bridge frame. Pointer/storage valid only during helper invocation. */
#ifndef USS_ADS_EXIT_REPLAY_CAPTURE_H
#define USS_ADS_EXIT_REPLAY_CAPTURE_H
#include <stdint.h>
#include <stddef.h>
typedef struct AemReplayCapture {
 unsigned char shadow[32];uint64_t selector;
 uint64_t gpr[14]; /* RCX,RDX,RBX,RBP,RSI,RDI,R8,R9,R10,R11,R12,R13,R14,R15 */
 uint64_t chosen;unsigned char xmm[16][16];
 uint64_t incoming_rax,loaded_selector,caller;
 uint32_t mxcsr;uint16_t x87_control,reserved;uint64_t flags;
} AemReplayCapture;
_Static_assert(offsetof(AemReplayCapture,gpr)==0x28&&offsetof(AemReplayCapture,chosen)==0x98&&offsetof(AemReplayCapture,xmm)==0xa0&&offsetof(AemReplayCapture,incoming_rax)==0x1a0&&offsetof(AemReplayCapture,loaded_selector)==0x1a8&&offsetof(AemReplayCapture,caller)==0x1b0&&offsetof(AemReplayCapture,mxcsr)==0x1b8&&offsetof(AemReplayCapture,flags)==0x1c0&&sizeof(AemReplayCapture)==0x1c8,"Replay MASM frame layout");
#define AEM_REPLAY_TAG UINT64_C(0x8000000000000000)
#endif
