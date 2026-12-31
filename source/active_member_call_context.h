/* Captured CALL-site values -> validated frame. No native calls or raw game dereferences.
 * Platform supplies current-thread stack bounds, pinned game base and fault-safe reader. */
#ifndef USS_ACTIVE_MEMBER_CALL_CONTEXT_H
#define USS_ACTIVE_MEMBER_CALL_CONTEXT_H
#include "active_member_sdk.h"
/* Legacy field name original_rcx denotes the original member argument. The
 * caller-assignment bridge captures it from RBX before any helper call. */
#ifdef USS_ACTIVE_CALLER_ASSIGNMENT
enum { ACTIVE_CALL_RETURN_RVA=0x128649f };
#else
enum { ACTIVE_CALL_RETURN_RVA=0x12864a1 };
#endif
typedef struct ActiveCallCapture {
    uint64_t original_rcx,rows,index6,manager,action_manager,request,rbp,consumer_rsp,return_address;
} ActiveCallCapture;
typedef struct ActiveCallBounds {uint64_t game,stack_low,stack_high;} ActiveCallBounds;
/* These consistency checks do not replace session/thread/byte-pin and ownership gates.
 * False leaves output untouched; caller must forward original ECX exactly once. */
static inline int active_call_frame_for_selector(ActiveMemberRead* read,const ActiveCallCapture* c,
    const ActiveCallBounds* b,uint32_t expected,ActiveMemberFrame* output)
{
    ActiveMemberFrame f={0};uint64_t rows=0,row,descriptor=0;uint32_t actor=0,index=0,selector=0;
    if(!read || !c || !b || !output || (uint32_t)c->original_rcx ||
       !binding_address(b->game,0x12864a2) || c->return_address!=b->game+ACTIVE_CALL_RETURN_RVA ||
       b->stack_low>=b->stack_high || !binding_address(c->consumer_rsp,0x108) ||
       c->consumer_rsp<b->stack_low || c->consumer_rsp+0x108>b->stack_high ||
       c->consumer_rsp<8 || c->consumer_rsp-8<b->stack_low ||
       c->rbp!=c->consumer_rsp+0x100 || (c->consumer_rsp&15) ||
       c->index6%6 || c->index6/6>=4096 ||
       !binding_address(c->manager,0x58) || !binding_address(c->request,8) ||
       !binding_address(c->rows,c->index6*8+48))return 0;
    row=c->rows+c->index6*8;
    if(!active_member_read(read,c->manager+0x50,&rows,8) || rows!=c->rows ||
       !active_member_read(read,row+0x1c,&selector,4) || (expected?selector!=expected:selector<9u) ||
       !active_member_read(read,c->request+4,&actor,4) || !actor || actor==UINT32_MAX ||
       !active_member_read(read,c->rbp-0x58,&descriptor,8) || !binding_address(descriptor,24) ||
       !active_member_read(read,c->consumer_rsp+0x48,&index,4) || index>=4096)return 0;
    f.member=(ActiveMemberInput){c->manager,c->rows,row,descriptor,actor,selector};
    f.action_manager=c->action_manager;f.action_index=index;
    *output=f;return 1;
}
static inline int active_call_frame(ActiveMemberRead* read,const ActiveCallCapture* c,
    const ActiveCallBounds* b,ActiveMemberFrame* output)
{return active_call_frame_for_selector(read,c,b,EIF163_EXTRA_SELECTOR,output);}
#endif

