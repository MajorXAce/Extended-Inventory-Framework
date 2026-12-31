/* Process-long pair association. Owner thread only, while the callback owns its lease. */
#ifndef EIF_ACTIVE_MEMBER_CALL_PAIR_H
#define EIF_ACTIVE_MEMBER_CALL_PAIR_H
#include "inventory_membership_registry.h"

typedef struct ActiveCallMember {
    InventorySlotHandle handle;
    const ExtraSlotState* state;
    const ExtraSelectionEntry* transition;
    uint64_t registration;
    uint32_t selector;
    ExtraSlotEvidence evidence;
} ActiveCallMember;

typedef struct ActiveCallPair {
    const InventoryMembershipRegistry* registry;
    unsigned count;
    ActiveCallMember slots[IMR_CAPACITY];
} ActiveCallPair;

static inline int active_pair_member(const ActiveCallPair* pair,const ActiveCallMember* member,
    unsigned thread,uint64_t epoch,uint32_t selector)
{
    const InventoryMembershipRegistry* registry=pair->registry;
    const InventorySlotHandle* handle=&member->handle;
    const InventoryRegistryEntry* entry;
    if(!registry || registry->retired || thread!=registry->thread || epoch!=registry->session ||
       handle->session!=epoch || handle->incarnation!=registry->incarnation ||
       handle->owner!=registry->owner.binding.owner || handle->index>=IMR_CAPACITY)return 0;
    entry=&registry->entries[handle->index];
    return entry->used && entry->selector==selector && entry->serial==handle->serial &&
        entry->state && entry->state==member->state && entry->transition &&
        entry->transition==member->transition && entry->transition->thread==thread &&
        !entry->transition->active && entry->registration==member->registration &&
        entry->state->registration==member->registration &&
        extra_slot_selector(entry->state)==selector && extra_slot_current(entry->state,&member->evidence) &&
        imr_same_owner(registry,&entry->state->evidence);
}

static inline int active_pair_intact(const ActiveCallPair* pair,unsigned thread,uint64_t epoch)
{
    unsigned present=0;
    for(unsigned i=0;i<pair->count;++i){
        const ActiveCallMember* slot=&pair->slots[i];
        if(!slot->state)continue;
        if(!active_pair_member(pair,slot,thread,epoch,slot->selector))return 0;
        ++present;
    }
    return present!=0;
}

static inline int active_pair_capture_member(const ActiveCallPair* pair,ActiveCallMember* slot,
    InventorySlotHandle handle,unsigned thread,uint64_t epoch)
{
    const InventoryRegistryEntry* entry;
    ActiveCallMember value=*slot;
    if(value.state||!handle.serial||handle.index>=IMR_CAPACITY)return 0;
    entry=&pair->registry->entries[handle.index];
    if(!entry->used||!entry->state||!entry->transition)return 0;
    value.handle=handle;value.state=entry->state;value.transition=entry->transition;
    value.registration=entry->registration;value.evidence=entry->state->evidence;
    if(!active_pair_member(pair,&value,thread,epoch,value.selector))return 0;
    *slot=value;return 1;
}

static inline int active_pair_capture(ActiveCallPair* output,const InventoryMembershipRegistry* registry,
    const InventorySlotHandle* handles,const uint32_t* selectors,unsigned count,unsigned thread,uint64_t epoch)
{
    ActiveCallPair value={0};
    if(!output||!registry||!handles||!selectors||!count||count>IMR_CAPACITY||
       registry->retired||registry->thread!=thread||registry->session!=epoch||!epoch)return 0;
    value.registry=registry;value.count=count;
    for(unsigned i=0;i<count;++i){
        if(selectors[i]<IMR_FIRST_EXTRA_SELECTOR||selectors[i]==UINT32_MAX)return 0;
        for(unsigned j=0;j<i;++j)if(selectors[i]==selectors[j])return 0;
        value.slots[i].selector=selectors[i];
        if(handles[i].serial&&!active_pair_capture_member(&value,&value.slots[i],handles[i],thread,epoch))return 0;
    }
    if(!active_pair_intact(&value,thread,epoch))return 0;
    *output=value;return 1;
}

/* Selector is the word just read by the actual CALL-frame reader. The SDK
 * resolver checks it again around member capture and finalizes the observation. */
static inline int active_pair_selected(const ActiveCallPair* pair,unsigned thread,uint64_t epoch,
    uint32_t selector,ActiveCallMember* output)
{
    const InventoryMembershipRegistry* registry=pair->registry;
    ActiveCallMember selected={0};
    unsigned configured=0;
    if(!registry||registry->retired||registry->thread!=thread||registry->session!=epoch)return 0;
    for(unsigned i=0;i<pair->count;++i)if(pair->slots[i].selector==selector)++configured;
    if(configured!=1)return 0;
    selected.selector=selector;
#ifdef EIF_SLOT_TABLE_A_LOCAL
    InventoryMemberResult publication={0};
    if(ct_local_selected(registry,selector,NULL,1,&publication)!=IMR_MEMBER||
       !active_pair_capture_member(pair,&selected,publication.handle,thread,epoch))return 0;
#else
    for(unsigned i=0;i<IMR_CAPACITY;++i){
        const InventoryRegistryEntry* entry=&registry->entries[i];
        if(!entry->used||entry->selector!=selector)continue;
        InventorySlotHandle handle={epoch,registry->incarnation,entry->serial,registry->owner.binding.owner,i};
        if(!active_pair_capture_member(pair,&selected,handle,thread,epoch))return 0;
    }
    if(!selected.state)return 0;
#endif
    *output=selected;return 1;
}
#endif
