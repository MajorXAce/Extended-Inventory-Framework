/* Single-slot functional prototype storage. No native selector allocation,
 * utility classification, pair state, function pointers or native writes. */
#ifndef USS_EXTRA_SLOT_STATE_H
#define USS_EXTRA_SLOT_STATE_H
#include "bound_snapshot.h"
enum { EXTRA_EMPTY=0,EXTRA_BOUND=1,EXTRA_INVALID=2 };
enum { EXTRA_SNAPSHOT=1,EXTRA_OWNER_CHANGE=2,EXTRA_MANUAL_RESET=3 };
typedef struct ExtraSlotEvidence {
    BoundSnapshot owner;
    EntityInstance member;
    unsigned char descriptor[24];
    uint32_t parent;
    unsigned settled,complete;
} ExtraSlotEvidence;
typedef struct ExtraSlotState {
    unsigned phase,active,invalid_reason;
    uint32_t selector;
    uint64_t registration,handle;
    ExtraSlotEvidence evidence;
} ExtraSlotState;
/* The legacy single-slot caller keeps its profile default. Additional slots
 * are configured before a pickup can publish borrowed state. */
static inline uint32_t extra_slot_selector(const ExtraSlotState* state)
{return state && state->selector ? state->selector : EIF163_EXTRA_SELECTOR;}
static inline int extra_slot_configure(ExtraSlotState* state,uint32_t selector)
{
    if(!state || state->phase!=EXTRA_EMPTY || state->registration || state->selector ||
       selector<9 || selector==UINT32_MAX)return 0;
    state->selector=selector;
    return 1;
}

static inline int extra_slot_evidence_valid(const ExtraSlotEvidence* value)
{
    static const unsigned offsets[6]={0,4,8,12,16,24};unsigned i;
    if(!value || !value->complete || !value->owner.instance.session ||
       value->owner.instance.entity!=value->owner.binding.owner ||
       value->member.session!=value->owner.instance.session ||
       !value->member.entity || value->member.entity==UINT32_MAX ||
       value->member.registry!=value->owner.instance.registry ||
       value->member.index!=(value->member.entity&0x3fffff) || value->member.index>=value->member.capacity ||
       value->member.generation!=((value->member.entity>>22)&0xff) ||
       value->member.entity==value->owner.binding.owner ||
       value->parent!=value->owner.binding.owner ||
       binding_u32(value->descriptor+8)!=value->member.entity || !binding_u64(value->descriptor))return 0;
    for(i=0;i<6;++i)if(binding_u32(value->owner.row+offsets[i])==value->member.entity)return 0;
    return 1;
}
static inline int extra_slot_store_binding(ExtraSlotState* state,uint64_t handle,const ExtraSlotEvidence* value)
{
    if(!state || state->phase!=EXTRA_EMPTY || !handle || state->registration==UINT64_MAX || !value || !extra_slot_evidence_valid(value))return 0;
    ++state->registration;state->handle=handle;state->evidence=*value;state->phase=EXTRA_BOUND;return 1;
}
/* Legacy settled admission remains unchanged. Explicit completed-pickup entry
 * supplies its own typed proof before calling the shared storage operation. */
static inline int extra_slot_bind(ExtraSlotState* state,uint64_t handle,const ExtraSlotEvidence* value)
{return value&&value->settled&&extra_slot_store_binding(state,handle,value);}
static inline int extra_slot_current(const ExtraSlotState* state,const ExtraSlotEvidence* current)
{
    return state && state->phase==EXTRA_BOUND && extra_slot_evidence_valid(current) &&
        entity_instance_same_lifetime(&state->evidence.owner.instance,&current->owner.instance) &&
        snapshot_binding_equal(&state->evidence.owner.binding,&current->owner.binding) &&
        entity_instance_same_lifetime(&state->evidence.member,&current->member) &&
        !memcmp(state->evidence.descriptor,current->descriptor,24);
}
/* This records a proven effect result; it does not invoke or authorize an effect. */
static inline int extra_slot_note_selection(ExtraSlotState* state,uint64_t registration,
    const ExtraSlotEvidence* current,unsigned active)
{
    if(!state || registration!=state->registration || active>1 || !extra_slot_current(state,current))return 0;
    state->active=active;return 1;
}
static inline void extra_slot_invalidate(ExtraSlotState* state,unsigned reason)
{
    if(state && state->phase==EXTRA_BOUND){state->phase=EXTRA_INVALID;state->invalid_reason=reason;}
    /* Retain the member and active marker for diagnosis. Invalidation is NOT
     * native cleanup or proof a drawn member is safe to forget/reuse. */
}
#endif
