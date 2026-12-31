/* Registered extra-role active-member resolution, not a camera payload override.
 * No SDK/native calls, writes to game memory, hook install or slot3 alias.
 * Platform must supply current session/thread/roots and native frame provenance. */
#ifndef USS_ACTIVE_MEMBER_AUTHORITY_H
#define USS_ACTIVE_MEMBER_AUTHORITY_H
#include "extra_getter_resolve.h"
enum { ACTIVE_MEMBER_READ_LIMIT=64,ACTIVE_MEMBER_BYTE_LIMIT=4096 };
typedef struct ActiveMemberInput {
    uint64_t manager,rows,row,action_descriptor;
    uint32_t request_actor,selector;
} ActiveMemberInput;
typedef struct ActiveMemberRead {
    SnapshotRead read;void* user;unsigned calls,bytes,failed;
} ActiveMemberRead;
static inline int active_member_read(void* user,uint64_t address,void* output,unsigned size)
{
    ActiveMemberRead* b=user;
    if(!b || !b->read || b->failed || !output || !size || !binding_address(address,size) ||
       b->calls>=ACTIVE_MEMBER_READ_LIMIT || b->bytes>ACTIVE_MEMBER_BYTE_LIMIT || size>ACTIVE_MEMBER_BYTE_LIMIT-b->bytes){if(b)b->failed=1;return 0;}
    ++b->calls;b->bytes+=size;
    if(!b->read(b->user,address,output,size)){b->failed=1;return 0;}return 1;
}
/* False means unhandled: preserve native path and leave output untouched.
 * Native1..6 and all other non-extra values require no resolver memory member_reads. */
static inline int active_member_resolve(ActiveMemberRead* member_reads,const ExtraSlotState* state,
    uint64_t epoch,uint64_t registry,uint64_t member_manager,const ActiveMemberInput* input,uint32_t* output)
{
    unsigned char descriptor[24],again[24];uint32_t selected=0,after=0,member=0;uint64_t registration;
    if(!member_reads || !state || !input || !output || input->selector!=extra_slot_selector(state) || state->phase!=EXTRA_BOUND ||
       input->request_actor!=state->evidence.owner.binding.owner || input->manager!=state->evidence.owner.binding.manager ||
       input->rows!=binding_u64(state->evidence.owner.binding.arrays+16) || input->row!=state->evidence.owner.binding.row ||
       !binding_address(input->row,48) || epoch!=state->evidence.owner.instance.session)return 0;
    registration=state->registration;
    if(!snapshot_binding_read(active_member_read,member_reads,input->action_descriptor,descriptor,24) || binding_u32(descriptor+8)!=input->request_actor ||
       !active_member_read(member_reads,input->row+28,&selected,4) || selected!=input->selector ||
       !extra_getter_resolve(active_member_read,member_reads,state,epoch,registry,member_manager,input->manager,state->evidence.owner.binding.index,&member) ||
       !snapshot_binding_read(active_member_read,member_reads,input->action_descriptor,again,24) || memcmp(descriptor,again,24) ||
       !active_member_read(member_reads,input->row+28,&after,4) || after!=selected || member_reads->failed ||
       state->registration!=registration || state->phase!=EXTRA_BOUND)return 0;
    *output=member;return 1;
}
#endif
