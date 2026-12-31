/* Process-long diagnostic binding. No allocation, native effects or teardown.
 * Owner-thread publication only; guard before retiring borrowed storage. */
#ifndef EIF_ADS_EXIT_REPLAY_RUNTIME_H
#define EIF_ADS_EXIT_REPLAY_RUNTIME_H
#include "ads_exit_replay_lookup.h"
#include "ads_exit_patch_transaction.h"
#include "extra_membership_release.h"
/* Member-specific, nonterminal, owner-thread withdrawal of ONE bound replay slot. It never touches enabled/blocked/busy, the immutable binding or any other slot.
 * The slot is found by exact handle equality in binding.slots (selector and array index are different things). Closure is per slot: withdrawing selector 9
 * leaves an independently bound selector 10 resolving. A safe-point recheck of the same identity stays withdrawn; receipt-qualified resume installs a later full handle. */
typedef struct AerWithdrawalIdentity {
 const InventoryMembershipRegistry* registry;const ExtraSlotState* state;
 InventorySlotHandle handle;uint64_t registration;uint32_t member;uint32_t thread;
} AerWithdrawalIdentity;
enum {AER_WITHDRAW_REFUSED=0,AER_WITHDRAW_BUSY,AER_WITHDRAW_RETAINED,AER_WITHDRAW_TERMINAL};
typedef struct AerRuntime {
 AemReplayBinding binding;uintptr_t caller;uint32_t installer_thread,thread;uint32_t(*thread_id)(void*);void* thread_user;
 uint64_t epoch,incarnation;unsigned prepared,sealed,bound,busy;
 volatile LONG enabled,blocked;unsigned accepted,refused;AemReplayProof last;
 volatile LONG withdrawn[IMR_CAPACITY];AerWithdrawalIdentity retained[IMR_CAPACITY],prior[IMR_CAPACITY];   /* parallel to binding.slots; owner-only generation identity; prior retains the last ended identity */
} AerRuntime;
/* Is the slot bound to this extra selector currently withdrawn? Selector is only a lookup key into the immutable binding; unbound or unknown selectors are not closed. */
static inline int aer_selector_withdrawn(const AerRuntime* r,uint64_t selector)
{
 for(unsigned i=0;i<r->binding.count&&i<IMR_CAPACITY;++i)
  if(r->binding.slots[i].selector==selector)return InterlockedCompareExchange((volatile LONG*)&r->withdrawn[i],0,0)!=0;
 return 0;
}
static inline int aer_prepare(AerRuntime* r,uint32_t thread,uint32_t(*thread_id)(void*),void* user,uintptr_t caller)
{
 if(!r||r->prepared||!thread||!thread_id||thread_id(user)!=thread||!caller)return 0;
 r->installer_thread=thread;r->thread_id=thread_id;r->thread_user=user;r->caller=caller;r->prepared=1;return 1;
}
/* Installer identity is separate from the owner established at bind. */
/* Leaf predicate for installation while other threads may be held. */
static inline int aer_dormant(void* user,uintptr_t caller)
{
 AerRuntime* r=user;
 return r&&r->prepared&&caller==r->caller&&!InterlockedCompareExchange(&r->enabled,0,0)&&
        !InterlockedCompareExchange(&r->blocked,0,0)&&!r->bound&&!r->busy;
}
static inline void aer_guard(AerRuntime* r)
{if(r){InterlockedExchange(&r->blocked,1);InterlockedExchange(&r->enabled,0);}}
static inline int aer_seal(AerRuntime* r,const AepState* installed)
{
 if(!r||!r->prepared||r->sealed||r->thread_id(r->thread_user)!=r->installer_thread||!installed||
    installed->status!=HFCR_APPLIED||!installed->claimed||!installed->verified||!installed->released||
    !installed->owner||!installed->target||installed->site>UINTPTR_MAX-5||installed->site+5!=r->caller||!aer_dormant(r,r->caller))return 0;
 r->sealed=1;return 1;
}
/* Owner-only temporary unavailability. An admitted callback can still
 * finish its original; the resolver rechecks enabled before returning a tag. */
static inline int aer_suspend_owner(AerRuntime* r)
{
 if(!r||!r->bound||r->thread_id(r->thread_user)!=r->thread)return 0;
 InterlockedExchange(&r->enabled,0);
 return !r->busy;
}
#ifdef EIF_SPLIT_RESIDENT_OWNER
static inline int aer_detach_retired_owner(AerRuntime* r,const InventoryMembershipRegistry* prior)
{
 if(!r||!prior||!prior->retired||r->binding.registry!=prior||r->incarnation!=prior->incarnation||
    !aer_suspend_owner(r)||InterlockedCompareExchange(&r->blocked,0,0))return 0;
 r->binding.registry=NULL;
 for(unsigned i=0;i<IMR_CAPACITY;++i){
  r->binding.slots[i]=(AemReplaySlot){0};
  r->retained[i]=(AerWithdrawalIdentity){0};r->prior[i]=(AerWithdrawalIdentity){0};
  InterlockedExchange(&r->withdrawn[i],0);
 }
 return 1;
}
#endif
static inline int aer_enable_owner(AerRuntime* r)
{
 if(!r||!r->bound||r->thread_id(r->thread_user)!=r->thread||r->busy||
    !r->binding.registry||r->binding.registry->retired||r->binding.registry->incarnation!=r->incarnation||
    InterlockedCompareExchange(&r->blocked,0,0))return 0;
 InterlockedExchange(&r->enabled,1);
 if(!InterlockedCompareExchange(&r->blocked,0,0))return 1;
 InterlockedExchange(&r->enabled,0);return 0;
}
static inline int aer_bind_lifetime(AerRuntime* r,const AemReplayBinding* source,int successor)
{
 AemReplayBinding copy;const InventoryMembershipRegistry* bound_registry;uint32_t owner_thread;unsigned members=0;
 if(!r||!r->prepared||!r->sealed||!source||r->busy||
    InterlockedCompareExchange(&r->blocked,0,0)||r->bound!=(unsigned)successor)return 0;
 copy=*source;bound_registry=copy.registry;owner_thread=r->thread_id(r->thread_user);
 if(successor){
  const InventoryMembershipRegistry* prior=r->binding.registry;
  const ConstructorSdkScope* old_scope=&r->binding.scope;
  const ConstructorSdkScope* next_scope=&copy.scope;
  if(old_scope->api!=next_scope->api||old_scope->mod!=next_scope->mod||
     old_scope->game!=next_scope->game||old_scope->exe!=next_scope->exe||
     old_scope->game_size!=next_scope->game_size||old_scope->exe_size!=next_scope->exe_size||
     old_scope->epoch!=next_scope->epoch)return 0;
  if(owner_thread!=r->thread||InterlockedCompareExchange(&r->enabled,0,0)||
     (prior&&(prior==bound_registry||!prior->retired||prior->incarnation!=r->incarnation))||
#ifndef EIF_SPLIT_RESIDENT_OWNER
     !prior||
#endif
     !bound_registry||bound_registry->session!=r->epoch||bound_registry->incarnation<=r->incarnation||
     copy.count!=r->binding.count)return 0;
 }
 if(!bound_registry||bound_registry->retired||bound_registry->thread!=owner_thread||!bound_registry->session||!bound_registry->incarnation||
    copy.expected_return!=r->caller||copy.scope.thread!=owner_thread||copy.scope.thread_id!=r->thread_id||copy.scope.thread_user!=r->thread_user||
    !copy.scope.epoch||!*copy.scope.epoch||*copy.scope.epoch!=bound_registry->session||!copy.count||copy.count>IMR_CAPACITY)return 0;
 for(unsigned i=0;i<copy.count;++i){
  const AemReplaySlot* slot=&copy.slots[i];const InventoryRegistryEntry* entry;
#ifdef EIF_163_PAIR_PICKUP
  if(!slot->selector&&!slot->handle.serial)continue; /* configured position with no completed member */
#endif
  if(slot->selector<IMR_FIRST_EXTRA_SELECTOR||slot->selector==UINT32_MAX||slot->handle.index>=IMR_CAPACITY||
     slot->handle.session!=bound_registry->session||slot->handle.incarnation!=bound_registry->incarnation||slot->handle.owner!=bound_registry->owner.binding.owner)return 0;
  entry=&bound_registry->entries[slot->handle.index];
  if(!entry->used||entry->selector!=slot->selector||entry->serial!=slot->handle.serial)return 0;
  for(unsigned j=0;j<i;++j)if(copy.slots[j].selector&&
   (copy.slots[j].selector==slot->selector||copy.slots[j].handle.index==slot->handle.index))return 0;
  ++members;
 }
 if(!members)return 0;
 if(InterlockedCompareExchange(&r->blocked,0,0))return 0;
 if(successor)
  for(unsigned i=0;i<IMR_CAPACITY;++i){
   r->retained[i]=(AerWithdrawalIdentity){0};r->prior[i]=(AerWithdrawalIdentity){0};
   InterlockedExchange(&r->withdrawn[i],0);
  }
 r->thread=owner_thread;r->binding=copy;r->epoch=bound_registry->session;r->incarnation=bound_registry->incarnation;r->bound=1;
 return successor?!InterlockedCompareExchange(&r->blocked,0,0):aer_enable_owner(r);
}
static inline int aer_bind(AerRuntime* r,const AemReplayBinding* source)
{return aer_bind_lifetime(r,source,0);}
/* Exact committed owner association supplied by the owning tick. Stays dormant
 * until the paired active helper has also accepted that association. */
static inline int aer_rebind_owner(AerRuntime* r,const AemReplayBinding* source)
{return aer_bind_lifetime(r,source,1);}
/* Owner thread only. REFUSED: identity/thread/binding mismatch, nothing changed. TERMINAL: the runtime or registry is already terminal (blocked, retired,
 * epoch/incarnation drift); nothing is mutated here, aer_resolve keeps its own guard. BUSY: closure is in force but an actual reader is still inside aer_resolve.
 * RETAINED: closed, bindings and storage stay resident. This is local helper admission for one member, not a drain of copied ids or of native execution. */
static inline unsigned aer_withdraw_member(AerRuntime* r,const AerWithdrawalIdentity* id)
{
 const InventoryMembershipRegistry* reg;const InventoryRegistryEntry* entry;unsigned slot=IMR_CAPACITY;
 if(!r||!id||!r->prepared||!r->sealed||!r->bound||r->thread_id(r->thread_user)!=r->thread||id->thread!=r->thread)return AER_WITHDRAW_REFUSED;
 if(InterlockedCompareExchange(&r->blocked,0,0))return AER_WITHDRAW_TERMINAL;
 reg=r->binding.registry;
 if(!reg||reg->retired||reg->thread!=r->thread||reg->session!=r->epoch||reg->incarnation!=r->incarnation||
    !r->binding.scope.epoch||*r->binding.scope.epoch!=r->epoch)return AER_WITHDRAW_TERMINAL;
 if(id->registry!=reg||!id->state||!id->registration||id->handle.index>=IMR_CAPACITY)return AER_WITHDRAW_REFUSED;
 for(unsigned i=0;i<r->binding.count&&i<IMR_CAPACITY;++i)if(imr_handle_equal(r->binding.slots[i].handle,id->handle)){slot=i;break;}
 if(slot==IMR_CAPACITY)return AER_WITHDRAW_REFUSED;
 entry=&reg->entries[id->handle.index];
 if(!entry->used||entry->selector!=r->binding.slots[slot].selector||entry->serial!=id->handle.serial||entry->state!=id->state||
    entry->registration!=id->registration||id->state->registration!=id->registration||id->state->phase!=EXTRA_BOUND||
    id->state->evidence.member.entity!=id->member)return AER_WITHDRAW_REFUSED;
 if(InterlockedCompareExchange(&r->withdrawn[slot],0,0)){
  const AerWithdrawalIdentity* old=&r->retained[slot];                       /* recheck of the SAME identity only; never replaces the retained one */
  if(old->registry!=id->registry||old->state!=id->state||old->thread!=id->thread||old->registration!=id->registration||
     old->member!=id->member||!imr_handle_equal(old->handle,id->handle))return AER_WITHDRAW_REFUSED;
 }else{
  r->retained[slot]=*id;InterlockedExchange(&r->withdrawn[slot],1);
 }
 return r->busy?AER_WITHDRAW_BUSY:AER_WITHDRAW_RETAINED;
}
/* A mapping-only successor handover. The existing scope/native binding and
 * all sibling slots stay fixed. Busy covers this helper, not native use of IDs. */
enum {AER_RESUME_REFUSED=0,AER_RESUME_BUSY,AER_RESUME_DONE,AER_RESUME_TERMINAL,AER_RESUME_INTERRUPTED};
static inline int aer_same_withdrawal(const AerWithdrawalIdentity* a,const AerWithdrawalIdentity* b)
{return a->registry==b->registry&&a->state==b->state&&a->thread==b->thread&&a->registration==b->registration&&a->member==b->member&&imr_handle_equal(a->handle,b->handle);}
static inline unsigned aer_resume_member(AerRuntime* r,const AerWithdrawalIdentity* old_id,const AerWithdrawalIdentity* next,
 const EmdLedger* ledger,const EmdReceipt* receipt,const ExtraSlotEvidence* current)
{
 const InventoryMembershipRegistry* registry;const InventoryRegistryEntry* entry;const InventoryRegistryEntry* gone;
 InventoryMemberQuery query={0};InventoryMemberResult member={0};unsigned slot=IMR_CAPACITY,i;
 if(!r||!old_id||!next||!ledger||!receipt||!current||!r->prepared||!r->sealed||!r->bound||
    GetCurrentThreadId()!=r->thread||old_id->thread!=r->thread||next->thread!=r->thread)return AER_RESUME_REFUSED;
 if(InterlockedCompareExchange(&r->blocked,0,0))return AER_RESUME_TERMINAL;
 registry=r->binding.registry;
 if(!registry||registry->retired||registry->thread!=r->thread||registry->session!=r->epoch||registry->incarnation!=r->incarnation||
    !r->binding.scope.epoch||*r->binding.scope.epoch!=r->epoch)return AER_RESUME_TERMINAL;
 if(old_id->registry!=registry||next->registry!=registry||!old_id->state||!next->state||!old_id->registration||!next->registration||
    !old_id->member||!next->member||old_id->handle.index>=IMR_CAPACITY||next->handle.index>=IMR_CAPACITY)return AER_RESUME_REFUSED;
 for(i=0;i<r->binding.count&&i<IMR_CAPACITY;++i)if(imr_handle_equal(r->binding.slots[i].handle,old_id->handle)){slot=i;break;}
 if(slot==IMR_CAPACITY||!InterlockedCompareExchange(&r->withdrawn[slot],0,0)||!aer_same_withdrawal(&r->retained[slot],old_id))return AER_RESUME_REFUSED;
 if(!receipt->valid||!ledger->releases||ledger->uncertain||!emd_receipt_equal(receipt,&ledger->last)||
    receipt->session!=old_id->handle.session||receipt->incarnation!=old_id->handle.incarnation||receipt->serial!=old_id->handle.serial||
    receipt->index!=old_id->handle.index||receipt->owner!=old_id->handle.owner||receipt->registration!=old_id->registration||
    receipt->member!=old_id->member||receipt->selector!=r->binding.slots[slot].selector||
    (receipt->how!=EMD_DETACHED&&receipt->how!=EMD_DESTROYED)||next->handle.serial<=old_id->handle.serial||
    (next->state==old_id->state&&next->registration<=old_id->registration))return AER_RESUME_REFUSED;
 gone=&registry->entries[old_id->handle.index];if(gone->used&&gone->serial==old_id->handle.serial)return AER_RESUME_REFUSED;
 entry=&registry->entries[next->handle.index];
 if(!entry->used||entry->serial!=next->handle.serial||entry->selector!=r->binding.slots[slot].selector||entry->state!=next->state||
    entry->registration!=next->registration||next->state->registration!=next->registration||next->state->phase!=EXTRA_BOUND||
    next->state->evidence.member.entity!=next->member||!entry->transition||entry->transition->thread!=r->thread||entry->transition->active)return AER_RESUME_REFUSED;
 for(i=0;i<r->binding.count&&i<IMR_CAPACITY;++i)if(i!=slot&&imr_handle_equal(r->binding.slots[i].handle,next->handle))return AER_RESUME_REFUSED;
 query.use=IMR_OWNED;query.owner=registry->owner.binding.owner;query.selector=entry->selector;query.thread=r->thread;query.session_ready=1;query.session=r->epoch;
 if(imr_lookup(registry,&query,&next->handle,current,&member)!=IMR_MEMBER||member.member!=next->member||member.member_registration!=next->registration)return AER_RESUME_REFUSED;
 if(r->busy)return AER_RESUME_BUSY;
 /* No SDK/provider call follows admission. Resolver metadata is owner-local;
  * any foreign guard remains sticky and is checked after the publication. */
 r->prior[slot]=r->retained[slot];r->retained[slot]=*next;r->binding.slots[slot].handle=next->handle;
 InterlockedExchange(&r->withdrawn[slot],0);
 if(InterlockedCompareExchange(&r->blocked,0,0)){InterlockedExchange(&r->withdrawn[slot],1);return AER_RESUME_INTERRUPTED;}
 return AER_RESUME_DONE;
}
static inline uint64_t aer_resolve_checked(AerRuntime* r,const AemReplayCapture* capture,
    int (*closing_authority)(void))
{
 uint64_t result=0;const InventoryMembershipRegistry* bound_registry;
 if(!r||!r->prepared||!InterlockedCompareExchange(&r->enabled,0,0)||
    r->thread_id(r->thread_user)!=r->thread||InterlockedCompareExchange(&r->blocked,0,0)||!r->sealed||!r->bound||r->busy)return 0;
 bound_registry=r->binding.registry;
 if(!bound_registry||bound_registry->retired||bound_registry->thread!=r->thread||bound_registry->session!=r->epoch||bound_registry->incarnation!=r->incarnation||
    !r->binding.scope.epoch||*r->binding.scope.epoch!=r->epoch){aer_guard(r);return 0;}
 if(capture&&aer_selector_withdrawn(r,capture->selector))return 0;       /* closed member: no SDK read happens at all */
 r->busy=1;
 __try{
  result=aem_replay_resolve(&r->binding,capture,&r->last);
  /* SDK finalization may call the provider. Recheck owning authority under
   * the same lease before counting or exposing its provisional result. */
  if(closing_authority&&!closing_authority())result=0;
  /* Sample the foreign guard after reads. Borrowed storage must survive in-flight callbacks. */
  if(InterlockedCompareExchange(&r->blocked,0,0)||!InterlockedCompareExchange(&r->enabled,0,0))result=0;
  if(result&&aer_selector_withdrawn(r,capture->selector))result=0;        /* withdrawn during the actual reader: its copied member tag is not returned */
  if(result)++r->accepted;else ++r->refused;
 }__finally{r->busy=0;}
 return result;
}
static inline uint64_t aer_resolve(AerRuntime* r,const AemReplayCapture* capture)
{return aer_resolve_checked(r,capture,NULL);}
#endif
