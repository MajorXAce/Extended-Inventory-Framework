/* Diagnostic interpretation of the pinned native branch; never requests a transition. */
#ifndef SELECTION_ROUTE_OBSERVATION_H
#define SELECTION_ROUTE_OBSERVATION_H
#include <stdint.h>
#include <stddef.h>
typedef struct SelectionRouteFrame {
 unsigned char shadow[0x28];
 uint64_t rcx,rdx,rbx,rbp,rsi,rdi,r8,r9,r10,r11,r12,r13,r14,r15;
 unsigned char reserved[8],xmm[16][16];
 uint64_t rax;unsigned char spare[0x18];uint64_t flags,return_address;
} SelectionRouteFrame;
_Static_assert(offsetof(SelectionRouteFrame,rax)==0x1a0,"saved original RAX");
_Static_assert(offsetof(SelectionRouteFrame,flags)==0x1c0,"saved original flags");
_Static_assert(offsetof(SelectionRouteFrame,return_address)==0x1c8,"original native return");
enum SelectionRouteClause { SR_UNOBSERVED,SR_NULL_OUTGOING,SR_SAME_MEMBER,SR_HELPER_TRUE,SR_ACTOR_PREDICATE,SR_DEFERRED };
static inline const char* selection_route_clause_name(enum SelectionRouteClause clause)
{
 switch(clause){
 case SR_NULL_OUTGOING:return "NULL_OUTGOING";
 case SR_SAME_MEMBER:return "SAME_MEMBER";
 case SR_HELPER_TRUE:return "HELPER_TRUE";
 case SR_ACTOR_PREDICATE:return "ACTOR_PREDICATE";
 case SR_DEFERRED:return "DEFERRED";
 default:return "UNOBSERVED";
 }
}
/* The caller supplies fresh identity/code/sentinel-read proof. Missing proof is
 * unknown evidence, never a reason to interrupt or repair native behavior. */
static inline enum SelectionRouteClause selection_route_clause(const SelectionRouteFrame* frame,uint32_t null_member,int context_valid)
{
 if(!frame||!context_valid)return SR_UNOBSERVED;
 if((uint32_t)frame->rbx==null_member)return SR_NULL_OUTGOING;
 if((uint32_t)frame->rbx==(uint32_t)frame->rsi)return SR_SAME_MEMBER;
 if((uint8_t)frame->rax)return SR_HELPER_TRUE;
 if((uint8_t)frame->rdi)return SR_ACTOR_PREDICATE;
 return SR_DEFERRED;
}
#endif
