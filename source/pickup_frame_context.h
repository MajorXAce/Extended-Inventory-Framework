/* Private supplied-context preparation. Selectors are registry metadata only. */
#ifndef EIF_PICKUP_FRAME_CONTEXT_H
#define EIF_PICKUP_FRAME_CONTEXT_H
#include "pickup_raw_observation.h"
#include "native_pickup_platform.h"
#ifdef EIF_PRIVATE_CLAIM_TRIAL
#include "consumer_requests.h"
#endif
#ifdef EIF_RESIDENT_SELECTION_HANDOFF
#include "native_owned_selection_coordinator.h"
#endif
typedef struct PickupOperationAssociation {InventorySlotHandle handle;ExtraSlotState* state;uint64_t registration,lifetime;ExtraSlotEvidence evidence;} PickupOperationAssociation;
#ifdef HIC_PICKUP_ACTIVATION_TRACE
#include "pickup_activation_correction.h"
#define PFC_ACTIVATION_CORRECTION 1
/* Scalar diagnostics only. No native stack or property pointer escapes the
 * live frame choice; this record never authorizes another correction. */
typedef struct PfcActivationRecord {
 uint64_t token,lifetime;unsigned logical,destination,actor,member;
 unsigned attempted,write_attempted,applied,uncertain,mask,reads,bytes;
 unsigned role,flag,preference,selected,held,ordinary,temporary,sentinel,key;uint32_t fault;unsigned logged;
} PfcActivationRecord;
#endif
typedef struct PickupFrameContexts PickupFrameContexts;
/* Opt-in: the first `positions` contexts are interchangeable. Each accepts any eligible resource and keeps the resource
 * of the member it actually holds. NULL policy is the v1 rule: one fixed resource per context. */
/* families: bits of UssUtilityFamily. slots, when set, replaces the family rule: the positions that accept a weapon. */
typedef struct PfqPolicy {uint32_t families,positions;uint32_t (*slots)(uint64_t resource);} PfqPolicy;
typedef struct PickupMemberContext {
 DpRuntime runtime;ExtraSelectionEntry entry;NppGenerationState generation;EmdLedger ledger;
 PickupOperationAssociation operation;NpcCallbacks callbacks;NpsCompletion completion;
 uint64_t lifetime;uint32_t selector;InventorySlotHandle registered;
#ifdef EIF_PRIVATE_CLAIM_TRIAL
 CrHandle completed_claim;
 CrHandle registered_claim;
#endif
 PickupFrameContexts* owner;
 int (*successor_drained)(struct PickupMemberContext*);
#ifdef HIC_PICKUP_ACTIVATION_TRACE
 PfcActivationRecord activation;
#endif
#ifdef EIF_RESIDENT_SELECTION_HANDOFF
 NativeOwnedSelection selection; /* One persistent request history per real registration. */
#endif
} PickupMemberContext;
typedef struct PickupFrameChoice {
 unsigned deferred; /* admitted with its position still bound; prepared only after confirmed departure */
 NpaTicket* ticket;const NpiFrame* frame;PickupMemberContext* member;
 PickupRawObservation raw;InventorySlotHandle held;uint64_t lifetime,registration,token;unsigned used,count;
 /* Native replacement, deferred choice only. bridge is the live 97CB47 frame recorded before the native call.
  * native_victim is set once the outgoing lookup was given that victim; the stock support store is then skipped. */
 const DpPickupCallFrame* bridge;uint32_t native_victim,native_released;
 PickupMemberContext* members;InventoryMembershipRegistry* registry;uint64_t incarnation;
 NppGenerationState generation;
 NpcOps authority;
#ifdef EIF_PRIVATE_CLAIM_TRIAL
 CrHandle claim;
#endif
#ifdef HIC_PICKUP_ACTIVATION_TRACE
 PacCorrection activation; /* One attempt for this live claimed frame only. */
#endif
} PickupFrameChoice;
struct PickupFrameContexts {
#ifdef EIF_PRIVATE_CLAIM_TRIAL
 CrCatalog* claims;
 CrConsumer* trial_consumer;
#endif
 AsrConfig raw;InventoryMembershipRegistry* registry;PickupMemberContext* members;unsigned count,thread,busy;
 NpaGuard admission;NpsObserver scope;NpsContext context;NpcOps ancestry;
 PickupFrameChoice frames[NPA_CAPACITY];
 PickupMemberContext* replacing; /* one-shot: the replacement policy names the position it will empty in the next pickup */
 const PfqPolicy* policy;
 unsigned native_replacement; /* 1 only while the outgoing, post-release and store seams are all installed */
 uint64_t last_confirmed_wield; /* registry serial of the utility last read back as held */
};
static inline int pfc_context(void* user,NpsContext* output)
{PickupFrameContexts* p=user;NpsContext current={0};
 if(!p||!output||GetCurrentThreadId()!=p->thread||!p->raw.epoch_cell||*p->raw.epoch_cell!=p->context.session||p->registry->retired||
    !p->ancestry.context||!p->ancestry.context(p->ancestry.user,&current)||!nps_context(&p->scope,current))return 0;
 *output=current;return 1;}
static inline int pfc_ancestry(void* user,const DpPickupCallFrame* frame,NpcAncestry* output)
{PickupFrameContexts* p=user;return p&&p->ancestry.ancestry&&p->ancestry.ancestry(p->ancestry.user,frame,output);}
static inline int pfc_capture(void*,uint32_t,ExtraPlatformCapture*);
static inline PickupMemberContext* pfc_target(PickupFrameContexts*,InventorySlotHandle);

static inline PickupMemberContext* pfc_held_extra(PickupFrameContexts* p,const PickupFrameChoice* choice)
{
 PickupMemberContext* c=pfc_target(p,choice->held);
 if(!c||c==choice->member||c->selector!=choice->raw.selected||
    c->operation.evidence.member.entity!=choice->raw.held||c->entry.active||
    !cp_receipt(&c->runtime.adapter,&c->completion,p->thread))return NULL;
 return c;
}
/* Existing SDK callback dispatch uses completion-aware service after setup;
 * it must never fall back to the legacy settled-only binding path. */
static inline unsigned pfc_tick_context(void* user)
{
 PickupMemberContext* c=user;NpsContext context;
 if(!c||!c->owner||!pfc_context(c->owner,&context)||!dpr_owner(&c->runtime))return DPA_STOP;
 if(c->owner->busy)return DPA_WAIT;
 if(c->runtime.adapter.transaction.phase==DP_BOUND)return DPA_BOUND;
 if(c->runtime.adapter.transaction.phase!=DP_PENDING_SETTLE)return DPA_WAIT;
 if(!c->completion.full_native_returned)return DPA_WAIT;
 return dpo_tick_completed(&c->runtime.observer,&c->completion);
}
static inline void pfc_retire_context(void* user)
{PickupMemberContext* c=user;unsigned i;if(!c||!c->owner||GetCurrentThreadId()!=c->owner->thread)return;
 c->callbacks.poisoned=1;for(i=0;i<NPS_CAPACITY;++i)if(c->owner->scope.records[i].route==c->callbacks.route&&c->owner->scope.records[i].token)c->owner->scope.records[i].stage=NPS_LOST;}
static inline int pfc_current_context(void* user,const DpaSample* sample)
{PickupMemberContext* c=user;NpsContext context;return c&&c->owner&&pfc_context(c->owner,&context)&&
 dpa_current_completed(&c->runtime.adapter,sample,GetCurrentThreadId(),c->runtime.observer.ops.now(c->runtime.observer.ops.user),&c->completion);}
static inline int pfc_init(PickupFrameContexts* p,const AsrConfig* raw,InventoryMembershipRegistry* registry,
 PickupMemberContext* members,unsigned count,NpcOps ancestry,uint64_t frame_delta,uint64_t expected_return)
{
 unsigned i,j;NpsContext context;
 if(!p||p->thread||p->admission.thread||p->scope.initialized||!frame_delta||!expected_return||
    !raw||!registry||!members||!count||count>IMR_CAPACITY||!ancestry.ancestry||!ancestry.context||registry->retired||
    registry->thread!=GetCurrentThreadId()||registry->session!=raw->epoch||registry->owner.instance.entity!=raw->actor)return 0;
 for(i=0;i<count;++i){DpRuntime* r=&members[i].runtime;
  if(!members[i].lifetime||members[i].selector<IMR_FIRST_EXTRA_SELECTOR||members[i].selector==UINT32_MAX||!dpr_owner(r)||r->retired||
     r->api!=raw->api||r->mod!=raw->mod||r->platform.epoch!=raw->epoch||!r->platform.resource||r->expected_return!=expected_return||
     r->platform.game!=raw->game||r->platform.exe!=raw->exe||r->platform.game_size!=raw->game_size||r->platform.exe_size!=raw->exe_size||
     r->observer.adapter!=&r->adapter||r->adapter.extra!=&r->extra||r->extra.phase!=EXTRA_EMPTY||
     InterlockedCompareExchange(&r->armed,0,0)||r->observer.enabled||
     r->observer.ops.user!=r||r->observer.ops.capture!=dpr_capture||r->observer.ops.eligible!=dpr_eligible||
     r->adapter.transaction.phase!=DP_NONE||!dpo_ops_ok(&r->observer)||members[i].entry.thread!=GetCurrentThreadId()||
     members[i].operation.state||members[i].generation.registry||members[i].completion.full_native_returned||members[i].owner||
     r->pickup_user||r->pickup_tick||r->pickup_retire||r->pickup_current||r->pickup_admission)return 0;
#ifdef EIF_SPLIT_PROVIDER
  /* Two slots may list the same weapon; a position's resource follows whatever it holds. */
  for(j=0;j<i;++j)if(members[i].selector==members[j].selector)return 0;
#else
  for(j=0;j<i;++j)if(members[i].selector==members[j].selector||members[i].runtime.platform.resource==members[j].runtime.platform.resource)return 0;
#endif
 }
 context=(NpsContext){GetCurrentThreadId(),raw->actor,raw->epoch,registry->incarnation};
 p->raw=*raw;p->registry=registry;p->members=members;p->count=count;p->thread=context.thread;p->context=context;p->ancestry=ancestry;
 if(!npa_init(&p->admission,p->thread,raw->epoch)||!nps_init(&p->scope,context,frame_delta,expected_return))return 0;
 for(i=0;i<count;++i){NpcOps ops={p,pfc_context,pfc_ancestry};DpRuntime* r=&members[i].runtime;
  if(!npc_init(&members[i].callbacks,&p->scope,&r->observer,ops,i+1))return 0;
  members[i].owner=p;r->pickup_admission=&p->admission;r->pickup_user=&members[i];
  r->observer.ops.capture=pfc_capture;
  r->pickup_tick=pfc_tick_context;r->pickup_retire=pfc_retire_context;r->pickup_current=pfc_current_context;
 }
 return 1;
}
static inline PickupFrameChoice* pfc_choice(PickupFrameContexts* p,const NpiFrame* frame)
{
 PickupFrameChoice* c;
 if(!p||GetCurrentThreadId()!=p->thread||!npa_frame_matches(&p->admission,frame)||npa_top.slot>=NPA_CAPACITY)return NULL;
 c=&p->frames[npa_top.slot];
 if(!c->used||c->frame!=frame||!c->ticket||!npa_match(c->ticket)||c->ticket->serial!=npa_top.serial||
    c->member->lifetime!=c->lifetime||c->member->runtime.extra.registration!=c->registration||
    (!c->deferred&&c->member->runtime.platform.resource!=c->raw.resource)||*p->raw.epoch_cell!=c->raw.owner.instance.session||
    p->members!=c->members||p->count!=c->count||p->registry!=c->registry||p->registry->retired||
    p->registry->incarnation!=c->incarnation||p->registry->session!=c->raw.owner.instance.session||
    memcmp(&c->member->generation,&c->generation,sizeof c->generation)||
    !entity_instance_same_lifetime(&p->registry->owner.instance,&c->raw.owner.instance)||
    !snapshot_binding_equal(&p->registry->owner.binding,&c->raw.owner.binding)||
    c->member->runtime.adapter.extra!=&c->member->runtime.extra||c->member->runtime.observer.adapter!=&c->member->runtime.adapter||
    c->member->runtime.observer.ops.user!=&c->member->runtime||c->member->runtime.observer.ops.capture!=pfc_capture||
    c->member->runtime.observer.ops.eligible!=dpr_eligible||c->member->owner!=p||!dpr_owner(&c->member->runtime)||c->member->runtime.retired||
    p->ancestry.user!=c->authority.user||p->ancestry.context!=c->authority.context||p->ancestry.ancestry!=c->authority.ancestry)return NULL;
 return c;
}
/* The one scope record a replacement may coexist with: this invocation's own, still unclaimed. */
static inline int pfc_current_record(const NpsRecord* r,const NpiFrame* f)
{return f&&f->scope&&r->stage==NPS_OPEN&&!r->token&&!r->route&&r->serial==f->scope&&
 r->original.caller_return==f->caller_return&&r->original.caller_stack==f->caller_stack&&
 r->original.callee_entry_stack==f->callee_entry_stack&&!memcmp(r->original.args,f->args,sizeof f->args);}
/* Shared-PFC metadata turnover. The live native frame still owns acceptance,
 * attachment and whole-return completion. Keep the old completion and release
 * receipt intact until nps_take supplies the NEW callback completion. */
static inline int pfc_successor_prepare_at(PickupFrameContexts* p,PickupMemberContext* c,
 const PickupRawObservation* raw,NpaTicket* ticket,const NpiFrame* current)
{
 DpRuntime* r=&c->runtime;DpPickupAdapter* a=&r->adapter;DpTransaction* t=&a->transaction;
 const EmdReceipt* receipt=&c->ledger.last;NpsContext context;NppGenerationOutput prior={0};
 if(!pfc_context(p,&context)||!p->busy||!ticket||!npa_match(ticket)||ticket->guard!=&p->admission||
    npa_top.guard!=&p->admission||npa_top.slot!=ticket->slot||npa_top.serial!=ticket->serial||
    p->admission.borrows[ticket->slot].kind!=NPA_FRAME||
    p->admission.closed||p->admission.lost||c->owner!=p||!dpr_owner(r)||r->retired||c->callbacks.poisoned||
    c->callbacks.scope!=&p->scope||c->callbacks.pickup!=&r->observer||!c->callbacks.route||
    c->callbacks.ops.user!=p||c->callbacks.ops.context!=pfc_context||c->callbacks.ops.ancestry!=pfc_ancestry||
    r->pickup_user!=c||r->pickup_admission!=&p->admission||r->pickup_tick!=pfc_tick_context||
    r->pickup_current!=pfc_current_context||r->pickup_retire!=pfc_retire_context||
    r->observer.ops.capture!=pfc_capture||r->observer.adapter!=a||a->extra!=&r->extra||
    t->phase!=DP_BOUND||t->pending_token||!a->did_bind||!cp_receipt(a,&c->completion,p->thread)||
    c->completion.route!=c->callbacks.route||c->completion.context.incarnation!=context.incarnation||
    c->completion.invocation>=p->scope.next_serial||
    r->extra.phase!=EXTRA_EMPTY||r->extra.handle||r->extra.active||c->entry.active||
    !c->operation.state||c->operation.state!=&r->extra||c->operation.lifetime!=c->lifetime||
    !imr_handle_equal(c->operation.handle,c->registered)||!imr_handle_equal(c->generation.handle,c->registered)||
    c->generation.registry!=p->registry||c->generation.token!=a->token||
    !receipt->valid||c->ledger.uncertain||c->ledger.consumed||!c->ledger.releases||
    receipt->session!=context.session||receipt->incarnation!=context.incarnation||receipt->owner!=context.owner||
    receipt->index>=IMR_CAPACITY||receipt->index!=c->registered.index||receipt->serial!=c->registered.serial||
    receipt->selector!=c->selector||receipt->registration!=c->operation.registration||
    receipt->registration!=r->extra.registration||receipt->registration!=a->bound_registration||
    receipt->registration!=t->current.registration||receipt->member!=t->current.member_entity||
    (receipt->how!=EMD_DETACHED&&receipt->how!=EMD_DESTROYED)||
    raw->resource!=r->platform.resource||
    !entity_instance_same_lifetime(&raw->owner.instance,&a->reserve_owner.instance)||
    !snapshot_binding_equal(&raw->owner.binding,&a->reserve_owner.binding))return 0;
 const InventoryRegistryEntry* e=&p->registry->entries[receipt->index];
 /* A freed entry goes to whichever position stores next, under a later serial (the rule npg_commit uses).
  * What must hold: the old entry is not this position's live one, and this position has no other. */
 if(e->serial<receipt->serial||(e->serial==receipt->serial&&(e->used||e->state!=&r->extra||
    e->registration!=receipt->registration||e->selector!=c->selector||e->transition!=&c->entry)))return 0;
 for(unsigned i=0;i<IMR_CAPACITY;++i){const InventoryRegistryEntry* live=&p->registry->entries[i];
  if(live->used&&(live->state==&r->extra||live->selector==c->selector))return 0;}
 for(unsigned i=0;i<NPA_CAPACITY;++i)if(p->admission.borrows[i].used&&i!=ticket->slot)return 0;
 for(unsigned i=0;i<NPS_CAPACITY;++i)if(p->scope.records[i].stage!=NPS_FREE&&!pfc_current_record(&p->scope.records[i],current))return 0;
 if(!t->next_token||t->next_token<=a->token||t->next_token==UINT64_MAX||
    r->extra.registration==UINT64_MAX||p->registry->serial==UINT64_MAX||c->generation.commits==UINT64_MAX||
    c->lifetime==UINT64_MAX||!r->observer.enabled||!InterlockedCompareExchange(&r->armed,0,0)||
    !c->successor_drained||!c->successor_drained(c))return 0;
 /* No injected calls after the drain. No sibling state or shared admission reset. */
 prior.completed=c->completion;prior.binding=t->current;prior.released=*receipt;prior.handle=c->registered;
 prior.owner=a->reserve_owner;prior.call=a->call;prior.target=&r->extra;prior.next_token=t->next_token;
 prior.member=r->extra.evidence.member;memcpy(prior.resource,r->extra.evidence.descriptor,8);
 prior.next_registration=r->extra.registration+1;prior.commit=c->generation.commits+1;
 c->generation.previous=prior;c->generation.commits=prior.commit;c->generation.registry=NULL;
 c->generation.handle=(InventorySlotHandle){0};c->generation.token=0;
 t->phase=DP_NONE;t->pending_token=0;t->eligible=t->authorized=0;t->eligible_tick=t->authorized_tick=0;
 t->reserve_deadline=t->settle_deadline=0;memset(&t->current,0,sizeof t->current);memset(&t->reserved,0,sizeof t->reserved);
 a->did_bind=0;a->token=a->handle=a->base_registration=a->bound_registration=0;
 memset(&a->reserve_owner,0,sizeof a->reserve_owner);memset(&a->call,0,sizeof a->call);
 a->reason=DPA_OK;a->transaction_reason=DP_OK;
 c->operation=(PickupOperationAssociation){0};c->registered=(InventorySlotHandle){0};
 ++c->lifetime;c->ledger.consumed=1;return 1;
}

static inline int pfc_successor_prepare(PickupFrameContexts* p,PickupMemberContext* c,
 const PickupRawObservation* raw,NpaTicket* ticket)
{return pfc_successor_prepare_at(p,c,raw,ticket,NULL);}

static inline int pfq_eligible(const PfqPolicy* q,UssUtilityFamily family)
{return (family==USS_UTILITY_FAMILY_SILO||family==USS_UTILITY_FAMILY_C4)&&(q->families&(unsigned)family);}
static inline uint32_t pfq_all(const PfqPolicy* q){return (1u<<q->positions)-1u;}
/* The positions this pickup may use, as bits. 0: no slot takes it and the pickup stays stock. */
static inline uint32_t pfq_set(const PfqPolicy* q,uint64_t resource,UssUtilityFamily family)
{return q->slots?q->slots(resource)&pfq_all(q):pfq_eligible(q,family)?pfq_all(q):0u;}
/* Lowest free position first: position order is the stable original/hip order. */
static inline PickupMemberContext* pfq_free_in(PickupFrameContexts* p,uint32_t set)
{for(unsigned i=0;i<p->policy->positions;++i){PickupMemberContext* c=&p->members[i];
#if defined(EIF_PICKUP_FREE_PHASE_FILTER) && EIF_PICKUP_FREE_PHASE_FILTER
  /* Match fresh admission before touching the position's claim. A bound
   * transaction still needs the existing exact successor checks. */
  const DpPhase phase=c->runtime.adapter.transaction.phase;
  if(phase!=DP_NONE&&phase!=DP_BOUND)continue;
#endif
  if((set&(1u<<i))&&c->runtime.extra.phase==EXTRA_EMPTY&&!c->callbacks.poisoned&&!c->runtime.retired)return c;}
 return NULL;}
static inline PickupMemberContext* pfq_free(PickupFrameContexts* p){return pfq_free_in(p,pfq_all(p->policy));}
/* Oldest by the registry serial given at successful bind. NULL while any position is free or not currently registered. */
static inline PickupMemberContext* pfq_oldest_in(PickupFrameContexts* p,uint32_t set)
{
 PickupMemberContext* oldest=NULL;
 if(!p||!p->policy)return NULL;
 for(unsigned i=0;i<p->policy->positions;++i){PickupMemberContext* c=&p->members[i];
  if(!(set&(1u<<i)))continue;
  if(c->runtime.extra.phase!=EXTRA_BOUND||pfc_target(p,c->registered)!=c)return NULL;
  if(!oldest||c->registered.serial<oldest->registered.serial)oldest=c;
 }
 return oldest;
}
/* Call only after native readback confirmed this member as selected and held. */
static inline void pfc_confirmed_wield(PickupMemberContext* member)
{
 PickupFrameContexts* p=member->owner;
 if(p&&p->policy&&pfc_target(p,member->registered)==member)p->last_confirmed_wield=member->registered.serial;
}
/* Full group victim: the utility last confirmed held, otherwise the newest admitted. NULL unless every
 * position is currently registered. Read only; it names a victim and refuses nothing. */
static inline PickupMemberContext* pfq_full_victim_in(PickupFrameContexts* p,uint32_t set)
{
 PickupMemberContext* newest=NULL;PickupMemberContext* held=NULL;
 if(!p||!p->policy)return NULL;
 for(unsigned i=0;i<p->policy->positions;++i){PickupMemberContext* c=&p->members[i];
  if(!(set&(1u<<i)))continue;
  if(c->runtime.extra.phase!=EXTRA_BOUND||pfc_target(p,c->registered)!=c)return NULL;
  if(c->registered.serial==p->last_confirmed_wield)held=c;
  if(!newest||c->registered.serial>newest->registered.serial)newest=c;
 }
 return held?held:newest;
}
static inline PickupMemberContext* pfq_oldest(PickupFrameContexts* p)
{return p&&p->policy?pfq_oldest_in(p,pfq_all(p->policy)):NULL;}
static inline PickupMemberContext* pfq_full_victim(PickupFrameContexts* p)
{return p&&p->policy?pfq_full_victim_in(p,pfq_all(p->policy)):NULL;}
/* Set before the pickup loop runs; refused unless every covered position is empty. */
static inline int pfq_set_policy(PickupFrameContexts* p,const PfqPolicy* q)
{
 if(!p||!q||GetCurrentThreadId()!=p->thread||p->busy||p->policy||(!q->families&&!q->slots)||
    !q->positions||q->positions>p->count)return 0;
 for(unsigned i=0;i<q->positions;++i)if(p->members[i].runtime.extra.phase!=EXTRA_EMPTY||p->members[i].operation.state)return 0;
 p->policy=q;return 1;
}

/* Freeze inside the real frame ticket, before expected-resource NPC capture.
 * A failed selection releases only its unclaimed frame ticket. */
#ifdef EIF_PRIVATE_CLAIM_TRIAL
/* Called only after the existing raw pickup checks selected this context. */
static inline int pfc_claim_pickup(PickupFrameContexts* p,PickupMemberContext* member,
                                  uint64_t resource,CrHandle* output)
{
 CrHandle candidate;
 CrRequest* claim;
 if(!p->claims)return 1;
 if(GetCurrentThreadId()!=p->thread||p->claims->registry!=p->registry||
    ((!p->policy||!p->native_replacement)&&resource!=member->runtime.platform.resource)|| /* a full position still holds its old member's resource */
    (p->policy?cr_position(p->claims,member->selector,&candidate):cr_destination(p->claims,1,resource,&candidate))!=CR_OK)return 0;
 claim=cr_resolve(p->claims,candidate);
 if(!claim||claim->definition.selector!=member->selector||claim->bound||claim->borrowing)return 0;
 if(p->policy)claim->definition.resource=resource; /* only ever an unbound, unborrowed claim */
 *output=candidate;return 1;
}
#endif
static inline int pfc_frame_enter(PickupFrameContexts* p,const NpiFrame* frame,NpaTicket* ticket)
{
 PickupRawObservation raw;AsrAccounting accounting;PickupMemberContext* member=NULL;unsigned i;PickupFrameChoice choice={0};volatile unsigned observed=0;NpsContext current;
 PickupMemberContext* rebound=NULL;uint64_t previous=0;
 if(!p||GetCurrentThreadId()!=p->thread||p->busy||p->registry->retired||!pfc_context(p,&current)||!npa_frame_enter(&p->admission,frame,ticket))return 0;
 p->busy=1;
 PickupMemberContext* replacing=p->replacing;p->replacing=NULL; /* never outlives this pickup */
 /* This pre-adapter phase has made no pickup effect. An exceptional read
  * closes further observation, releases the unclaimed ticket, and preserves
  * the dispatcher's single original forward. Never retry the reader here. */
 __try{observed=(unsigned)pickup_raw_observe(&p->raw,frame,&raw,&accounting);}
 __except(EXCEPTION_EXECUTE_HANDLER){p->admission.closed=p->admission.lost=1;}
 if(!observed||!pfc_context(p,&current)||!entity_instance_same_lifetime(&raw.owner.instance,&p->registry->owner.instance)||
    !snapshot_binding_equal(&raw.owner.binding,&p->registry->owner.binding))goto fail;
 if(p->policy){
  /* Free first. Only with every position full may the one-shot replacement apply, and only to the oldest. */
  const uint32_t set=pfq_set(p->policy,raw.resource,raw.family);
  if(!set)goto fail;
  member=pfq_free_in(p,set);
  if(!member&&replacing&&replacing==pfq_oldest_in(p,set))member=replacing;
  if(!member&&p->native_replacement){member=pfq_full_victim_in(p,set);replacing=member;}
 }else for(i=0;i<p->count;++i){PickupMemberContext* c=&p->members[i];uint64_t resource=c->runtime.platform.resource;
  if(resource==raw.resource){if(member)goto fail;member=c;}
 }
 if(!member||!member->lifetime||!dpr_owner(&member->runtime)||member->runtime.retired||member->callbacks.poisoned||
    (member->runtime.extra.phase!=EXTRA_EMPTY&&
     !(member==replacing&&member->runtime.extra.phase==EXTRA_BOUND&&member->runtime.adapter.transaction.phase==DP_BOUND))||
    !member->runtime.observer.enabled||!InterlockedCompareExchange(&member->runtime.armed,0,0)||
    uss_utility_family(raw.member.descriptor)!=raw.family)goto fail;
#ifdef EIF_SLOT_TABLE_A_LOCAL
 if(!ct_local_space(p->registry,member->selector,&raw.member.instance,member==replacing))goto fail;
#endif
#ifdef EIF_PRIVATE_CLAIM_TRIAL
 choice.deferred=member->runtime.extra.phase==EXTRA_BOUND; /* decided before the claim check: a bound position keeps its claim until departure */
 /* A free position takes the incoming resource now; a full one keeps its member's resource until that member has departed. */
 if(p->policy&&!choice.deferred){rebound=member;previous=member->runtime.platform.resource;member->runtime.platform.resource=raw.resource;}
 if(!choice.deferred&&!pfc_claim_pickup(p,member,raw.resource,&choice.claim))goto fail;
#endif
 choice.raw=raw;choice.member=member;
 /* Preserve the possible OUT binding for the later native operand.
  * Missing or stale outgoing membership does not veto attachment. */
 if(raw.selected>=IMR_FIRST_EXTRA_SELECTOR&&raw.held!=raw.member.instance.entity){
  for(i=0;i<p->count;++i){
   const PickupMemberContext* held=&p->members[i];
   if(held->selector!=raw.selected||held==member)continue;
   choice.held=held->registered;
   break;
  }
 }
 if(!choice.deferred&&member->runtime.adapter.transaction.phase!=DP_NONE&&
    (member->runtime.adapter.transaction.phase!=DP_BOUND||!pfc_successor_prepare(p,member,&raw,ticket)))goto fail;
 choice.ticket=ticket;choice.frame=frame;choice.lifetime=member->lifetime;
 choice.registration=member->runtime.extra.registration;choice.token=member->runtime.adapter.transaction.next_token;choice.used=1;
 choice.members=p->members;choice.count=p->count;choice.registry=p->registry;choice.incarnation=p->registry->incarnation;
 choice.generation=member->generation;
 choice.authority=p->ancestry;
 p->frames[ticket->slot]=choice;return 1;
fail:if(rebound)rebound->runtime.platform.resource=previous;
 p->busy=0;(void)npa_frame_leave(frame,ticket,1);return 0;
}
static inline uint64_t pfc_before(PickupFrameContexts* p,const NpiFrame* frame)
{PickupFrameChoice* c=pfc_choice(p,frame);return c?npc_outer_before(&c->member->callbacks,frame):0;}
static inline PickupFrameChoice* pfc_inner_choice(PickupFrameContexts* p,const DpPickupCallFrame* frame)
{if(!p||GetCurrentThreadId()!=p->thread||!npa_inner_matches(&p->admission,frame))return NULL;return pfc_choice(p,p->admission.borrows[npa_top.slot].frame);}
static inline int pfc_sample_matches(const PickupFrameChoice* c,const DpaSample* s)
{return c&&s&&entity_instance_same_lifetime(&c->raw.owner.instance,&s->pickup.actor)&&
 snapshot_binding_equal(&c->raw.owner.binding,&s->owner.binding)&&entity_instance_same_lifetime(&c->raw.member.instance,&s->pickup.member)&&
 s->pickup.resource==c->raw.resource&&!memcmp(c->raw.member.descriptor,s->pickup.descriptor,24);}
/* NPC still qualifies nearest ancestry before invoking this service. Stage the
 * existing expected-resource capture, then corroborate against the frozen
 * context before any adapter entry. No additional capture or ancestry query. */
static inline int pfc_capture_role(void* user,uint32_t member,ExtraPlatformCapture* output,unsigned allow_outgoing)
{
 DpRuntime* r=user;PickupMemberContext* c;PickupFrameContexts* p;PickupFrameChoice* choice=NULL;
 ExtraPlatformCapture value;DpaSample sample;NpsContext context;
 unsigned outgoing=0;
 if(!r||!output||!dpr_owner(r)||!(c=r->pickup_user)||&c->runtime!=r||!(p=c->owner)||!pfc_context(p,&context))return 0;
 if(p->busy){
  if(npa_top.guard!=&p->admission||npa_top.slot>=NPA_CAPACITY)return 0;
  choice=pfc_choice(p,p->admission.borrows[npa_top.slot].frame);
  if(!choice)return 0;
  if(choice->member!=c){
   /* The unchanged native post-assignment selection may look up its own OUT
    * operand. During this pickup it can borrow only the qualified holder. */
   if(!allow_outgoing||!choice->held.serial||choice->raw.held!=member||pfc_held_extra(p,choice)!=c)return 0;
   outgoing=1;
  }else if(choice->raw.member.instance.entity!=member)return 0;
 }else if(!c->completion.full_native_returned||c->completion.member!=member)return 0;
 if(!dpr_capture(r,member,&value)||!dpo_sample_from_capture(&value,&sample)||!pfc_context(p,&context))return 0;
 if(choice&&!outgoing&&r->adapter.transaction.phase==DP_NONE)
  value.owned_pickup_frame=1;
 if(choice&&(!pfc_choice(p,choice->frame)||
    (outgoing?(pfc_held_extra(p,choice)!=c||!extra_slot_current(&r->extra,&value.evidence)):
              !pfc_sample_matches(choice,&sample))))return 0;
 *output=value;return 1;
}
static inline int pfc_capture(void* user,uint32_t member,ExtraPlatformCapture* output)
{return pfc_capture_role(user,member,output,0);}

#ifdef HIC_PICKUP_ACTIVATION_TRACE
typedef struct PfcActivationRead {
 PickupFrameContexts* pool;PickupFrameChoice* choice;const DpPickupCallFrame* frame;
 const NpsRecord* claim;int (*read)(uintptr_t,void*,size_t);
} PfcActivationRead;
static inline int pfc_activation_current(const PfcActivationRead* r)
{
 NpsContext context;PickupMemberContext* member=r->choice->member;DpRuntime* runtime=&member->runtime;
 return pfc_context(r->pool,&context)&&pfc_inner_choice(r->pool,r->frame)==r->choice&&
  !member->callbacks.poisoned&&pfc_sample_matches(r->choice,&runtime->observer.last)&&
  runtime->api==r->pool->raw.api&&runtime->mod==r->pool->raw.mod&&runtime->api->read==r->read&&
  r->claim->stage==NPS_CLAIMED&&r->claim->route==member->callbacks.route&&r->claim->token==runtime->adapter.token&&
  runtime->adapter.transaction.phase==DP_ENTERED&&runtime->adapter.transaction.current.token==r->claim->token&&
  r->claim->native_stack==nps_owned_assignment_parent(r->frame)&&
  (uint32_t)r->claim->original.args[2]==(uint32_t)r->frame->member&&(uint32_t)r->claim->original.args[3]==context.owner;
}
static inline int pfc_activation_read(void* user,uint64_t at,void* out,unsigned bytes)
{
 PfcActivationRead* r=user;
 if(!pfc_activation_current(r)||r->read((uintptr_t)at,out,bytes))return 0;
 return pfc_activation_current(r);
}
static inline void pfc_activation_correct(PickupFrameContexts* p,PickupFrameChoice* c,const DpPickupCallFrame* frame)
{
 PickupMemberContext* member=c->member;DpRuntime* runtime=&member->runtime;NpsRecord* claim=NULL;PfcActivationRead read={0};
 unsigned destination=member->selector;
 if(c->activation.attempted||member->callbacks.poisoned)return;
 for(unsigned i=0;i<NPS_CAPACITY;++i){NpsRecord* r=&p->scope.records[i];
  if(r->stage==NPS_CLAIMED&&r->route==member->callbacks.route&&r->token==runtime->adapter.token&&
   r->native_stack==nps_owned_assignment_parent(frame)&&(uint32_t)r->original.args[2]==(uint32_t)frame->member&&
   (uint32_t)r->original.args[3]==(uint32_t)frame->actor){claim=r;break;}
 }
 if(!claim||!runtime->api||!runtime->api->read)return;
 read=(PfcActivationRead){p,c,frame,claim,runtime->api->read};if(!pfc_activation_current(&read))return;
#ifdef EIF_RESIDENT_MEMBER_ENCODING
 destination=eif_native_code(member->selector);
#endif
 pac_correct(&c->activation,pfc_activation_read,&read,frame,claim,&runtime->adapter.transaction,
  &runtime->observer.last.pickup,runtime->platform.game+0x3483c4c,destination);
 {const PickupActivationSnapshot* s=&c->activation.snapshot;
  member->activation=(PfcActivationRecord){runtime->adapter.token,c->lifetime,member->selector,destination,(unsigned)frame->actor,(unsigned)frame->member,
   c->activation.attempted,c->activation.write_attempted,c->activation.applied,c->activation.uncertain,s->mask,s->reads,s->bytes,
   s->role,s->flag,s->preference,s->selected,s->held,s->ordinary,s->temporary,s->sentinel,s->key,c->activation.fault,0};
 }
 if(c->activation.uncertain||!pfc_activation_current(&read))
  npc_uncertain(&member->callbacks,p->context,claim->serial,runtime->adapter.token,(uint32_t)frame->member);
}
#endif

/* Call inside the current pickup, after the old member's receipted departure and before the native incoming commit. */
static inline int pfc_successor_current(PickupFrameContexts* p)
{
 PickupFrameChoice* c;
 if(!p||GetCurrentThreadId()!=p->thread||npa_top.guard!=&p->admission||npa_top.slot>=NPA_CAPACITY)return 0;
 c=pfc_choice(p,p->frames[npa_top.slot].frame);
 if(!c||!c->deferred)return 0;
#ifdef EIF_PRIVATE_CLAIM_TRIAL
 if(!pfc_claim_pickup(p,c->member,c->raw.resource,&c->claim))return 0;
#endif
 {uint64_t held=c->member->runtime.platform.resource;
  if(p->policy)c->member->runtime.platform.resource=c->raw.resource; /* the old member has departed */
  if(!pfc_successor_prepare_at(p,c->member,&c->raw,c->ticket,c->frame)){c->member->runtime.platform.resource=held;return 0;}}
 c->deferred=0;c->lifetime=c->member->lifetime;c->generation=c->member->generation;return 1;
}
static inline unsigned pfc_inner_before(PickupFrameContexts* p,const DpPickupCallFrame* frame)
{
 PickupFrameChoice* c=pfc_inner_choice(p,frame);unsigned route;
 if(c&&c->deferred&&p->native_replacement)c->bridge=frame; /* route 0: native keeps role 3 and releases */
 if(!c||c->deferred||c->member->runtime.adapter.transaction.next_token!=c->token||!c->member->runtime.observer.enabled||
    !InterlockedCompareExchange(&c->member->runtime.armed,0,0))return 0;
 route=npc_inner_before(&c->member->callbacks,frame);
 if(route&&(!pfc_sample_matches(c,&c->member->runtime.observer.last)||!pfc_inner_choice(p,frame)))
  {npc_uncertain(&c->member->callbacks,p->context,0,c->member->runtime.adapter.token,(uint32_t)frame->member);return route;}
#ifdef HIC_PICKUP_ACTIVATION_TRACE
 if(route)pfc_activation_correct(p,c,frame);
#endif
 return route;
}
static inline void pfc_inner_after(PickupFrameContexts* p,const DpPickupCallFrame* frame,uint64_t result)
{PickupFrameChoice* c=pfc_inner_choice(p,frame);if(c)npc_inner_after(&c->member->callbacks,frame,result);}
static inline NpsResult pfc_after(PickupFrameContexts* p,const NpiFrame* frame)
{
 PickupFrameChoice* c=pfc_choice(p,frame);NpsResult result;
 if(!c){
  /* A drifted choice cannot complete or choose a new context. Retire only the
   * resident context frozen by this still-owned frame if it already entered. */
  if(p&&GetCurrentThreadId()==p->thread&&npa_frame_matches(&p->admission,frame)){
   PickupFrameChoice* frozen=&p->frames[npa_top.slot];
   if(frozen->used)npc_uncertain(&frozen->member->callbacks,p->context,frame->scope,
     frozen->member->runtime.adapter.token,(uint32_t)frame->args[2]);
  }return NPS_REFUSED;
 }
 if(c->member->completion.full_native_returned&&c->member->completion.invocation==frame->scope)return NPS_DUPLICATE;
 result=npc_outer_after(&c->member->callbacks,frame);
 if(result!=NPS_OK){if(result==NPS_REFUSED&&npc_entered(&c->member->callbacks,p->context,c->member->runtime.adapter.token,(uint32_t)frame->args[2]))
   npc_uncertain(&c->member->callbacks,p->context,frame->scope,c->member->runtime.adapter.token,(uint32_t)frame->args[2]);return result;}
 if(!pfc_sample_matches(c,&c->member->runtime.observer.last)||
    nps_take(&p->scope,p->context,frame->scope,c->member->callbacks.route,&c->member->runtime.adapter.transaction,&c->member->completion)!=NPS_OK)return NPS_UNCERTAIN;
#ifdef EIF_PRIVATE_CLAIM_TRIAL
 c->member->completed_claim=c->claim;
#endif
 return NPS_OK;
}
static inline void pfc_abandoned(PickupFrameContexts* p,const NpiFrame* frame)
{PickupFrameChoice* c=pfc_choice(p,frame);if(c)npc_outer_abandoned(&c->member->callbacks,frame);}
static inline int pfc_frame_leave(PickupFrameContexts* p,const NpiFrame* frame,NpaTicket* ticket,unsigned completed)
{int result;if(!p||GetCurrentThreadId()!=p->thread||ticket->slot>=NPA_CAPACITY)return 0;result=npa_frame_leave(frame,ticket,completed);if(result){p->frames[ticket->slot]=(PickupFrameChoice){0};p->busy=0;}return result;}
enum {PFC_STORE_REFUSED=0,PFC_STORE_COMMITTED,PFC_STORE_PENDING};
/* Registration is downstream of actual completed bind, never selected by an
 * unregistered entity ID. This association carries no removal-effect permit. */
static inline int pfc_register_bound(PickupFrameContexts* p,PickupMemberContext* c)
{
 InventorySlotHandle handle;unsigned i;
#ifdef EIF_PRIVATE_CLAIM_TRIAL
 CrRequest* claim=NULL;
#endif
 if(!p||!c||GetCurrentThreadId()!=p->thread||p->busy)return 0;
 for(i=0;i<p->count;++i)if(c==&p->members[i])break;
 if(i==p->count||c->operation.state||
    c->runtime.extra.phase!=EXTRA_BOUND||c->runtime.adapter.transaction.phase!=DP_BOUND||!c->runtime.adapter.did_bind||
    c->runtime.adapter.bound_registration!=c->runtime.extra.registration||!c->completion.full_native_returned||
    !cp_receipt(&c->runtime.adapter,&c->completion,p->thread)||
    !entity_instance_same_lifetime(&c->runtime.adapter.transaction.reserved.evidence.member,&c->runtime.extra.evidence.member)||
    memcmp(c->runtime.adapter.transaction.reserved.evidence.descriptor,c->runtime.extra.evidence.descriptor,24)||
    c->runtime.platform.resource!=binding_u64(c->runtime.extra.evidence.descriptor))return 0;
 if(extra_slot_selector(&c->runtime.extra)!=c->selector)return 0;
#ifdef EIF_SLOT_TABLE_A_LOCAL
 ExtraPlatformCapture fresh={0};
 if(!pfc_capture(&c->runtime,c->completion.member,&fresh)||
    !extra_slot_current(&c->runtime.extra,&fresh.evidence))return PFC_STORE_PENDING;
#endif
#ifdef EIF_PRIVATE_CLAIM_TRIAL
 if(p->claims&&(!(claim=cr_resolve(p->claims,c->completed_claim))||!cr_source(p->claims)||
    p->claims->registry!=p->registry||claim->closing||claim->borrowing||claim->bound||
    !claim->consumer->open||claim->consumer_generation!=claim->consumer->generation||
    claim->definition.selector!=c->selector||claim->definition.resource!=c->runtime.platform.resource||
    c->completion.context.incarnation!=p->registry->incarnation))
#ifdef EIF_SLOT_TABLE_A_LOCAL
   return PFC_STORE_PENDING;
#else
   return PFC_STORE_REFUSED;
#endif
#endif
#ifdef EIF_SLOT_TABLE_A_LOCAL
 /* Prepare the exact owner-thread commit. The resident cell is indexed by
  * position and keeps transition users alive. It contributes no membership answer. */
 unsigned row=0;
 if(i>=IMR_CAPACITY||p->registry->entries[i].used||c->entry.active||c->entry.thread!=p->thread||
    !ct_local_reserve(p->registry,c->selector,&c->runtime.extra.evidence,
                      c->runtime.extra.registration,&handle,&row))return PFC_STORE_PENDING;
 handle.index=i;
#ifdef EIF_PRIVATE_CLAIM_TRIAL
 if(p->claims){
   for(unsigned j=0;j<IMR_CAPACITY;++j)
     if(p->claims->requests[j].bound&&imr_handle_equal(p->claims->requests[j].member,handle))
       return PFC_STORE_PENDING;
   claim->member=handle;
   claim->bound=1;
 }
#endif
 /* No callbacks or game reads from here until the row and claim are committed. */
 p->registry->serial=handle.serial;
 p->registry->entries[i]=(InventoryRegistryEntry){1,c->selector,handle.serial,
     c->runtime.extra.registration,&c->runtime.extra,&c->entry};
 ct_local_publish(row,&handle,c->selector,&c->runtime.extra.evidence,
                  c->runtime.extra.registration,c->runtime.platform.resource);
#else
 if(!imr_register(p->registry,p->thread,c->selector,&c->runtime.extra,&c->entry,&c->runtime.extra.evidence,&handle))return 0;
#ifdef EIF_SLOT_TABLE
 ct_stored(p->registry->owner.binding.owner,c->selector,&c->runtime.extra.evidence,c->runtime.platform.resource,
    c->runtime.extra.registration,handle.serial);
#endif
#endif
 #ifdef EIF_RESIDENT_SELECTION_HANDOFF
 c->entry.logical_extra=c->selector;
#endif
 c->registered=handle;c->generation.registry=p->registry;c->generation.handle=handle;c->generation.token=c->runtime.adapter.token;
 c->operation=(PickupOperationAssociation){0};c->operation.handle=handle;c->operation.state=&c->runtime.extra;
 c->operation.registration=c->runtime.extra.registration;c->operation.lifetime=c->lifetime;c->operation.evidence=c->runtime.extra.evidence;
#ifdef EIF_PRIVATE_CLAIM_TRIAL
 if(claim){
#ifndef EIF_SLOT_TABLE_A_LOCAL
   if(cr_bind(p->claims,claim->consumer,c->completed_claim,&handle,&c->operation.evidence,c->selector)!=CR_OK)
     return 0;
#endif
   c->registered_claim=c->completed_claim;
   c->completed_claim=(CrHandle){0};
 }
#endif
 return 1;
}
static inline PickupMemberContext* pfc_target(PickupFrameContexts* p,InventorySlotHandle handle)
{
 unsigned i;if(!p||GetCurrentThreadId()!=p->thread||p->registry->retired)return NULL;
 for(i=0;i<p->count;++i){PickupMemberContext* c=&p->members[i];const InventoryRegistryEntry* e;
  if(!c->operation.state||!imr_handle_equal(handle,c->registered)||handle.index>=IMR_CAPACITY)continue;
#ifdef EIF_SLOT_TABLE_A_LOCAL
  if(!ct_local_matches(p->registry,c->selector,&handle,&c->operation.evidence,c->operation.registration))continue;
#endif
  e=&p->registry->entries[handle.index];
  if(e->used&&e->state==&c->runtime.extra&&e->registration==c->operation.registration&&e->serial==handle.serial&&
     p->registry->session==handle.session&&p->registry->incarnation==handle.incarnation&&
     handle.owner==p->registry->owner.binding.owner&&c->runtime.extra.registration==c->operation.registration&&
     e->transition==&c->entry&&imr_same_owner(p->registry,&c->operation.evidence)&&
     c->runtime.extra.phase==EXTRA_BOUND&&c->runtime.adapter.transaction.phase==DP_BOUND&&c->runtime.adapter.did_bind&&
     c->runtime.adapter.bound_registration==c->operation.registration&&c->lifetime==c->operation.lifetime&&c->generation.registry==p->registry&&
     imr_handle_equal(c->generation.handle,handle)&&imr_handle_equal(c->operation.handle,handle)&&
     c->generation.token==c->runtime.adapter.token&&c->runtime.platform.resource==binding_u64(c->operation.evidence.descriptor)&&
     extra_slot_current(&c->runtime.extra,&c->operation.evidence))return c;
 }return NULL;
}
#ifdef EIF_PRIVATE_CLAIM_TRIAL
/* Same requested-member identity used by the existing selection continuation. */
static inline int pfc_claim_draw(PickupFrameContexts* p,PickupMemberContext* c,InventorySlotHandle handle,
                                const ExtraSlotEvidence* current)
{
 InventoryMemberResult result;
 CrRequest* claim;
 if(!p->claims)return 1;
 claim=cr_resolve(p->claims,c->registered_claim);
 return claim&&pfc_target(p,handle)==c&&
    cr_draw_member(p->claims,claim->consumer,c->registered_claim,GetCurrentThreadId(),current,&result)==CR_OK&&
    imr_handle_equal(result.handle,handle)&&result.member_registration==c->operation.registration;
}

/* A full original return awaiting registration also pins its open admission. */
static inline unsigned pfc_claim_withdraw(PickupFrameContexts* p,CrConsumer* owner)
{
 if(!p||!p->claims||!owner)return CR_ARGUMENT;
 if(GetCurrentThreadId()!=p->thread||p->busy)return CR_BUSY;
 for(unsigned i=0;i<p->count;++i)
    if(p->members[i].completed_claim.consumer&&p->members[i].completed_claim.consumer==owner->key)
      return CR_BUSY;
 return cr_withdraw(p->claims,owner);
}
#endif
#endif
