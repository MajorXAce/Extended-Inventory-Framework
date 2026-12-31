/* Offline single-owner registry. Fixed capacity is a software budget, NOT an engine limit.
 * Borrowed state/entry storage must outlive registry use. All calls on the immutable owner thread.
 * No allocation, game reads/writes, selector allocation or native effect authorization. */
#ifndef USS_INVENTORY_MEMBERSHIP_REGISTRY_H
#define USS_INVENTORY_MEMBERSHIP_REGISTRY_H
#include "extra_selection_entry.h"
#include "slot_capacity.h"
enum {IMR_CAPACITY=EIF_CARRIED_SLOT_LIMIT,IMR_FIRST_EXTRA_SELECTOR=EIF_FIRST_EXTRA_SELECTOR};
enum {IMR_NATIVE=0,IMR_MEMBER=1,IMR_REFUSE=2};
typedef enum InventoryLookupUse {IMR_OWNED=0,IMR_SELECTED,IMR_REQUESTED,IMR_INCOMING,IMR_OUTGOING} InventoryLookupUse;
/* One domain per session; initialize before use, never reset while any registry/handle lives. */
typedef struct InventoryRegistryDomain {unsigned thread;uint64_t session,next_incarnation;} InventoryRegistryDomain;
typedef struct InventorySlotHandle {uint64_t session,incarnation,serial;uint32_t owner;unsigned index;} InventorySlotHandle;
static inline int imr_domain_init(InventoryRegistryDomain* domain,unsigned thread,uint64_t session)
{
    if(!domain||!thread||!session)return 0;
    domain->thread=thread;domain->session=session;domain->next_incarnation=0;return 1;
}
typedef struct InventoryRegistryEntry {
    unsigned used;uint32_t selector;uint64_t serial,registration;
    ExtraSlotState* state;const ExtraSelectionEntry* transition;
} InventoryRegistryEntry;
typedef struct InventoryMembershipRegistry {
    unsigned thread,retired;uint64_t session,incarnation,serial;BoundSnapshot owner;
    InventoryRegistryEntry entries[IMR_CAPACITY];
} InventoryMembershipRegistry;
typedef struct InventoryMemberQuery {
    InventoryLookupUse use;uint32_t owner,selector,held;unsigned thread,session_ready;uint64_t session;
} InventoryMemberQuery;
#ifdef EIF_SLOT_TABLE_A_NO_LEGACY
static unsigned ct_deny_legacy, ct_legacy_stores, ct_legacy_answers;
#endif
typedef struct InventoryMemberResult {uint32_t member;uint64_t member_registration;InventorySlotHandle handle;} InventoryMemberResult;
/* Initialize fresh, unexposed storage. Domain serial never wraps; no live reinitialization. */
static inline int imr_init(InventoryMembershipRegistry* registry,InventoryRegistryDomain* domain,const BoundSnapshot* owner)
{
    if(!registry||!domain||!domain->thread||!owner||!domain->session||domain->session!=owner->instance.session||
       domain->next_incarnation==UINT64_MAX||!owner->instance.entity||owner->instance.entity!=owner->binding.owner||
       !owner->binding.manager||!owner->binding.row)return 0;
    memset(registry,0,sizeof(*registry));registry->thread=domain->thread;registry->session=domain->session;
    registry->incarnation=++domain->next_incarnation;registry->owner=*owner;return 1;
}
static inline int imr_same_owner(const InventoryMembershipRegistry* registry,const ExtraSlotEvidence* current)
{
    return current&&entity_instance_same_lifetime(&registry->owner.instance,&current->owner.instance)&&
        snapshot_binding_equal(&registry->owner.binding,&current->owner.binding);
}
static inline int imr_register(InventoryMembershipRegistry* registry,unsigned thread,uint32_t selector,
    ExtraSlotState* member_state,const ExtraSelectionEntry* transition,const ExtraSlotEvidence* current,InventorySlotHandle* output)
{
#ifdef EIF_SLOT_TABLE_A_NO_LEGACY
    if(ct_deny_legacy){++ct_legacy_stores;return 0;}
#endif
    unsigned i,empty=IMR_CAPACITY;InventoryRegistryEntry* item;
    if(!registry||!output||!member_state||!transition||registry->retired||thread!=registry->thread||transition->thread!=thread||
       transition->active||selector<IMR_FIRST_EXTRA_SELECTOR||selector==UINT32_MAX||registry->serial==UINT64_MAX||
       !imr_same_owner(registry,current)||!extra_slot_current(member_state,current))return 0;
    for(i=0;i<IMR_CAPACITY;++i){
        const InventoryRegistryEntry* prior=&registry->entries[i];
        if(!prior->used){if(empty==IMR_CAPACITY)empty=i;continue;}
        if(prior->selector==selector||prior->state==member_state||prior->state->evidence.member.entity==current->member.entity)return 0;
    }
    if(empty==IMR_CAPACITY)return 0;
    item=&registry->entries[empty];item->used=1;item->selector=selector;item->serial=++registry->serial;
    item->registration=member_state->registration;item->state=member_state;item->transition=transition;
    output->session=registry->session;output->incarnation=registry->incarnation;output->owner=registry->owner.binding.owner;output->serial=item->serial;output->index=empty;return 1;
}
static inline int imr_handle_equal(InventorySlotHandle a,InventorySlotHandle b)
{return a.session==b.session&&a.incarnation==b.incarnation&&a.owner==b.owner&&a.serial==b.serial&&a.index==b.index;}
static inline int imr_remove(InventoryMembershipRegistry* registry,unsigned thread,InventorySlotHandle handle,const ExtraSlotEvidence* current,uint32_t held)
{
    InventoryRegistryEntry* item;
    if(!registry||registry->retired||thread!=registry->thread||handle.session!=registry->session||handle.incarnation!=registry->incarnation||handle.owner!=registry->owner.binding.owner||handle.index>=IMR_CAPACITY)return 0;
    item=&registry->entries[handle.index];
    if(!item->used||item->serial!=handle.serial||item->transition->active||
       item->transition->thread!=registry->thread||item->state->registration!=item->registration||
       !imr_same_owner(registry,current)||!extra_slot_current(item->state,current)||
       binding_u32(current->owner.row+28)==item->selector||held==current->member.entity)return 0;
    item->used=0;return 1; /* removes metadata only; never drops or cleans up a native weapon */
}
static inline int imr_retire(InventoryMembershipRegistry* registry,unsigned thread)
{
    if(!registry||thread!=registry->thread)return 0;
    registry->retired=1;return 1; /* retain records for diagnosis; does not retire/drop borrowed native members */
}
#ifdef EIF_SLOT_TABLE
/* EIF-SLOT-TABLE-026 (carried_shadow.inc): told of each stored item. */
void ct_stored(uint32_t character,uint32_t slot,const ExtraSlotEvidence* evidence,uint64_t resource,
    uint64_t registration,uint64_t serial);
#endif
#ifdef EIF_SLOT_TABLE_A_LOCAL
unsigned ct_local_selected(const InventoryMembershipRegistry*,uint32_t,const InventorySlotHandle*,
    int,InventoryMemberResult*);
int ct_local_has_member(const InventoryMembershipRegistry*);
unsigned ct_local_lookup(const InventoryMembershipRegistry*,const InventoryMemberQuery*,
    const InventorySlotHandle*,const ExtraSlotEvidence*,InventoryMemberResult*);
int ct_local_space(const InventoryMembershipRegistry*,uint32_t,const EntityInstance*,int);
int ct_local_reserve(const InventoryMembershipRegistry*,uint32_t,const ExtraSlotEvidence*,
    uint64_t,InventorySlotHandle*,unsigned*);
void ct_local_publish(unsigned,const InventorySlotHandle*,uint32_t,const ExtraSlotEvidence*,uint64_t,uint64_t);
int ct_local_matches(const InventoryMembershipRegistry*,uint32_t,const InventorySlotHandle*,const ExtraSlotEvidence*,uint64_t);
void ct_local_retire_owner(const InventoryMembershipRegistry*);
void ct_local_retire(const InventoryMembershipRegistry*,uint32_t,const InventorySlotHandle*,const ExtraSlotEvidence*,uint64_t);
#endif
#ifdef EIF_SLOT_SHADOW
/* Shadow comparison: told of each answer. Changes none. */
void ct_shadow_lookup(const InventoryMembershipRegistry* registry,const InventoryMemberQuery* query,
    const InventorySlotHandle* expected,const ExtraSlotEvidence* current,unsigned answer,
    const InventoryMemberResult* output,const char* file,int line);
#endif
#if defined(EIF_SLOT_SHADOW) || defined(EIF_SLOT_TABLE_A_LOCAL)
#define imr_lookup imr_lookup_registry
#endif
static inline unsigned imr_lookup(const InventoryMembershipRegistry* registry,const InventoryMemberQuery* query,
    const InventorySlotHandle* expected,const ExtraSlotEvidence* current,InventoryMemberResult* output)
{
#ifdef EIF_SLOT_TABLE_A_NO_LEGACY
    if(ct_deny_legacy){++ct_legacy_answers;return IMR_REFUSE;}
#endif
    unsigned i;
    if(!query)return IMR_REFUSE;
    if(query->selector<IMR_FIRST_EXTRA_SELECTOR)return IMR_NATIVE; /* reserved/native behavior stays with platform */
    if(!registry||!output||registry->retired||!query->session_ready||query->thread!=registry->thread||query->session!=registry->session||
       query->owner!=registry->owner.binding.owner||!imr_same_owner(registry,current))return IMR_REFUSE;
    /* Membership does not authorize transition effects. Unsupported identity questions stay explicit. */
    if(query->use!=IMR_OWNED&&query->use!=IMR_SELECTED)return IMR_REFUSE;
    for(i=0;i<IMR_CAPACITY;++i){
        const InventoryRegistryEntry* item=&registry->entries[i];InventorySlotHandle handle;
        if(!item->used||item->selector!=query->selector)continue;
        handle.session=registry->session;handle.incarnation=registry->incarnation;handle.owner=registry->owner.binding.owner;handle.serial=item->serial;handle.index=i;
        if((expected&&!imr_handle_equal(handle,*expected))||item->state->registration!=item->registration||item->transition->thread!=registry->thread||
           !extra_slot_current(item->state,current))return IMR_REFUSE;
        if(query->use==IMR_SELECTED&&(item->transition->active||
           binding_u32(current->owner.row+28)!=query->selector||query->held!=current->member.entity))return IMR_REFUSE;
        output->member=current->member.entity;output->member_registration=item->registration;output->handle=handle;return IMR_MEMBER;
    }
    return IMR_REFUSE;
}
#if defined(EIF_SLOT_SHADOW) || defined(EIF_SLOT_TABLE_A_LOCAL)
#undef imr_lookup
static inline unsigned imr_lookup_at(const char* file,int line,const InventoryMembershipRegistry* registry,
    const InventoryMemberQuery* query,const InventorySlotHandle* expected,const ExtraSlotEvidence* current,
    InventoryMemberResult* output)
{
#ifdef EIF_SLOT_TABLE_A_LOCAL
#if defined(EIF_SLOT_SHADOW) && !defined(EIF_SLOT_TABLE_A_NO_LEGACY)
    InventoryMemberResult comparison={0};
    const unsigned legacy=imr_lookup_registry(registry,query,expected,current,&comparison);
    ct_shadow_lookup(registry,query,expected,current,legacy,&comparison,file,line);
#else
    (void)file;(void)line;
#endif
    return ct_local_lookup(registry,query,expected,current,output);
#else
    const unsigned answer=imr_lookup_registry(registry,query,expected,current,output);
    ct_shadow_lookup(registry,query,expected,current,answer,output,file,line);
    return answer;
#endif
}
#define imr_lookup(...) imr_lookup_at(__FILE__,__LINE__,__VA_ARGS__)
#endif
#endif
