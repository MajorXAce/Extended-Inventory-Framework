/* Repeatable extra membership within ONE valid owner/session (private, additive; no change to any existing header).
 *
 * Existing contracts this builds on, unchanged:
 *  - ExtraSlotState goes EMPTY -> BOUND -> INVALID and extra_slot_store_binding() only accepts EMPTY, so a state can be bound again
 *    only after something legitimately returns it to EMPTY. Nothing did: this file is that one narrow step.
 *  - InventoryMembershipRegistry entries carry a per-registry serial and a per-domain incarnation; imr_remove() frees an entry
 *    but only while the member is still current ("metadata only; never drops or cleans up a native weapon").
 *  - PresentationLifecycle is ONE immutable registration per object (bound_once; its handle and registration are read by consumers
 *    without a lock), so a second lifetime is a NEW object in process-long storage, never a rewrite of the old one.
 *
 * What a release proves. emd_release() does not call, and cannot prove, a native drop. It admits one thing: given a freshly
 * captured observation of the owner and of the registered member (supplied by the caller, produced by a native reader this file
 * does not contain), the member is no longer the registered extra of this owner (destroyed, or alive but detached from the owner),
 * nothing native is outstanding, and no borrower still holds the slot. A member that is still the owner's extra stays registered:
 * invalidating metadata while it is still carried is NOT a departure and never frees the slot for another pickup. */
#ifndef EIF_EXTRA_MEMBERSHIP_RELEASE_H
#define EIF_EXTRA_MEMBERSHIP_RELEASE_H
#include <limits.h>
#include "presentation_lifecycle.h"

enum {EMD_LIFETIMES=8};   /* software budget for process-long lifecycle objects; exhaustion refuses, it never recycles storage */

typedef enum EmdDeparture {
    EMD_UNKNOWN=0,         /* unreadable, inconsistent or unqualified movement: sticky uncertainty, never retried as if it were safe */
    EMD_PRESENT,           /* still the owner's registered extra */
    EMD_DETACHED,          /* alive, same lifetime, but its parent is no longer the owner */
    EMD_DESTROYED,         /* generation byte was read and differs from the registered generation */
    EMD_OWNER_CHANGED      /* the owner lifetime or binding differs: another slice, never handled here */
} EmdDeparture;

/* Fresh observation. Every field is produced by the caller from a new capture; nothing here is cached from registration time. */
typedef struct EmdObservation {
    BoundSnapshot owner;           /* fresh owner snapshot */
    EntityInstance member;         /* fresh capture of the registered member entity, valid only when member_alive */
    unsigned member_alive;         /* entity_instance_capture succeeded */
    unsigned member_dead_proven;   /* the generation byte WAS read and differs from the registered one (an unread byte is not death) */
    uint32_t member_parent;        /* read only when alive */
    unsigned parent_read;
    unsigned outstanding_actions;  /* native action callbacks resident or an outstanding request, from existing counters */
    unsigned resident_borrowers;   /* presenter readers, startup/provider holds or any other borrower of the slot's storage */
} EmdObservation;

typedef enum EmdResult {
    EMD_OK=0,EMD_BAD_ARGUMENT,EMD_UNCERTAIN_LATCHED,EMD_STALE_HANDLE,EMD_NOT_BOUND,EMD_ACTIVE,EMD_OWNER_MISMATCH,
    EMD_STILL_PRESENT,EMD_UNKNOWN_OBSERVATION,EMD_DEFERRED
} EmdResult;

typedef struct EmdReceipt {
    uint64_t session,incarnation,serial,registration;uint32_t owner,member,selector;unsigned index;EmdDeparture how;unsigned valid;
} EmdReceipt;
/* Per ExtraSlotState: how many times it was released, the last receipt, whether a receipt was already consumed, and the sticky uncertainty. */
typedef struct EmdLedger {EmdReceipt last;unsigned releases,consumed,uncertain,deferred;} EmdLedger;

static inline EmdDeparture emd_classify(const ExtraSlotState* state,const EmdObservation* o)
{
    unsigned i;
    if(!state||!o||state->phase!=EXTRA_BOUND)return EMD_UNKNOWN;
    if(!entity_instance_same_lifetime(&state->evidence.owner.instance,&o->owner.instance)||
       !snapshot_binding_equal(&state->evidence.owner.binding,&o->owner.binding))return EMD_OWNER_CHANGED;
    /* The member now appearing in one of the owner's six native slots is a movement this file does not qualify. */
    for(i=0;i<6;++i){static const unsigned offsets[6]={0,4,8,12,16,24};if(binding_u32(o->owner.row+offsets[i])==state->evidence.member.entity)return EMD_UNKNOWN;}
    if(!o->member_alive)return o->member_dead_proven?EMD_DESTROYED:EMD_UNKNOWN;
    if(!entity_instance_same_lifetime(&state->evidence.member,&o->member)||!o->parent_read)return EMD_UNKNOWN;
    return o->member_parent!=state->evidence.owner.binding.owner?EMD_DETACHED:EMD_PRESENT;
}
/* Owner thread only. Nothing waits. On EMD_OK the entry is free, the state is EMPTY and a one-use receipt exists. */
static inline EmdResult emd_release(InventoryMembershipRegistry* registry,unsigned thread,InventorySlotHandle handle,ExtraSlotState* state,
    EmdLedger* ledger,const EmdObservation* o,EmdReceipt* receipt)
{
    InventoryRegistryEntry* item;EmdDeparture how;
    if(!registry||!state||!ledger||!o||!receipt||thread!=registry->thread)return EMD_BAD_ARGUMENT;
    if(ledger->uncertain)return EMD_UNCERTAIN_LATCHED;
    if(registry->retired||handle.session!=registry->session||handle.incarnation!=registry->incarnation||handle.owner!=registry->owner.binding.owner||handle.index>=IMR_CAPACITY)return EMD_STALE_HANDLE;
    item=&registry->entries[handle.index];
    if(!item->used||item->serial!=handle.serial||item->state!=state||state->registration!=item->registration)return EMD_STALE_HANDLE;
    if(state->phase!=EXTRA_BOUND)return EMD_NOT_BOUND;
    /* R569: active is an EIF selection cache, not native attachment evidence.
     * Fresh departure below and actual actions/borrowers still govern release.
     * Retain the real entered transition's residence/thread protection. */
    if(item->transition->active||item->transition->thread!=registry->thread)return EMD_ACTIVE;
    how=emd_classify(state,o);
    if(how==EMD_OWNER_CHANGED)return EMD_OWNER_MISMATCH;
#ifndef EMD_MUT_NO_UNCERTAIN_LATCH
    if(how==EMD_UNKNOWN){ledger->uncertain=1;return EMD_UNKNOWN_OBSERVATION;}   /* uncertainty is terminal for this ledger: no automatic retry */
#else
    if(how==EMD_UNKNOWN)return EMD_UNKNOWN_OBSERVATION;
#endif
#ifndef EMD_MUT_RELEASE_WHEN_PRESENT
    if(how==EMD_PRESENT)return EMD_STILL_PRESENT;
#else
    (void)0;
#endif
#ifndef EMD_MUT_IGNORE_BORROWERS
    if(o->outstanding_actions||o->resident_borrowers){if(ledger->deferred<UINT_MAX)++ledger->deferred;return EMD_DEFERRED;}   /* no change; a later poll may succeed */
#else
    (void)0;
#endif
    *receipt=(EmdReceipt){registry->session,registry->incarnation,item->serial,item->registration,registry->owner.binding.owner,state->evidence.member.entity,item->selector,handle.index,how,1};
    item->used=0;state->phase=EXTRA_EMPTY;state->active=0;state->handle=0;state->invalid_reason=0;
    ledger->last=*receipt;ledger->consumed=0;if(ledger->releases<UINT_MAX)++ledger->releases;
    return EMD_OK;
}
static inline int emd_receipt_equal(const EmdReceipt* a,const EmdReceipt* b)
{return a->session==b->session&&a->incarnation==b->incarnation&&a->serial==b->serial&&a->registration==b->registration&&a->owner==b->owner&&a->member==b->member&&a->selector==b->selector&&a->index==b->index&&a->how==b->how&&a->valid==b->valid;}
/* Prepare the same state for a DIFFERENT member after a release. The receipt is single-use and must be this state's latest. */
static inline int emd_rebind_state(ExtraSlotState* state,EmdLedger* ledger,const EmdReceipt* receipt,uint64_t handle,const ExtraSlotEvidence* current)
{
    if(!state||!ledger||!receipt||!current)return 0;
#ifndef EMD_MUT_NO_RECEIPT_MATCH
    if(!emd_receipt_equal(receipt,&ledger->last))return 0;   /* only this state's latest receipt authorizes a rebind */
#endif
    if(!receipt->valid||ledger->uncertain||ledger->consumed||!ledger->releases||
       state->phase!=EXTRA_EMPTY||state->registration!=receipt->registration||
       current->member.entity==receipt->member||current->owner.binding.owner!=receipt->owner||
       !extra_slot_store_binding(state,handle,current))return 0;
    ledger->consumed=1;return 1;
}
/* A new lifetime object for the new registration. The old object must already be retired; its storage is never touched again. */
typedef struct EmdLifetimeSet {PresentationLifecycle lifetime[EMD_LIFETIMES];unsigned count;_Atomic unsigned current;} EmdLifetimeSet;
static inline PresentationLifecycle* emd_current(EmdLifetimeSet* set){unsigned i;if(!set)return NULL;i=atomic_load(&set->current);return i<EMD_LIFETIMES&&i<set->count?&set->lifetime[i]:NULL;}
/* Retire the live lifetime BEFORE the release (poison and invalidate first: consumers refuse from here on). Metadata only. */
static inline int emd_retire_current(EmdLifetimeSet* set,unsigned thread)
{
    PresentationLifecycle* p=emd_current(set);
    return p&&pl_before_effect(p,thread)&&pl_retire(p,thread);
}
static inline int emd_lifetime_begin(EmdLifetimeSet* set,unsigned thread,uint64_t session,uint64_t max_age,ExtraSlotState* state,
    const ExtraSelectionEntry* transition,const ExtraSlotEvidence* current)
{
    PresentationLifecycle* previous=set->count?&set->lifetime[set->count-1]:NULL;PresentationLifecycle* next;uint64_t incarnation=0;
    if(!set||set->count>=EMD_LIFETIMES)return 0;
    if(previous){
        if(!atomic_load(&previous->retired)||previous->domain.session!=session)return 0;
#ifndef EMD_MUT_NO_INCARNATION_CARRY
        incarnation=previous->domain.next_incarnation;
#else
        incarnation=0;
#endif
    }
    next=&set->lifetime[set->count];
    if(!pl_init(next,thread,session,max_age))return 0;   /* nothing exposed yet: the slot may be tried again */
    /* Handles must stay unique across lifetimes of one session: each object owns a domain, so carry the counter forward. */
    next->domain.next_incarnation=incarnation;
    ++set->count;                                         /* from here the object is consumed and is never recycled */
    if(!pl_bind(next,thread,state,transition,current)){atomic_store(&next->blocked,1);atomic_store(&next->retired,1);return 0;}
    atomic_store(&set->current,set->count-1);return 1;
}
#endif
