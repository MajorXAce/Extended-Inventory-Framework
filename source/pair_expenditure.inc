/* Expenditure consumers. R567 shape for tick5 (direct CALL 10A2697), R696 for
 * the finalizer tail, R708 for admission before the flag clear, entered-release
 * identity and retirement. Native keeps publication, selected-word clearing,
 * survivor scheduling and all timing. */
#include "extra_removal_application.h"
#include "departure_observation.h"
#include "psh_exports.h"
typedef void (*PexFunnel)(uint32_t,uint32_t,uint32_t);
typedef struct PexInvocation {
 struct PexInvocation* previous;
 PairSelectionMember* member;
 InventorySlotHandle handle;
 uint64_t registration,activation;
 uint32_t owner,selector,entity;
 void* manager;
 unsigned thread,application_claimed,release_entered,application_returned;
} PexInvocation;
static __declspec(thread) PexInvocation* pex_invocation;
/* EXPEND-LOG: one line at each step from "the weapon ran empty" to "it left the body". */
#ifdef EIF_EXPEND_LOG
static void cand_log(const char*,...);
static volatile LONG xlog_lines;
#define XLOG(...) do{if(InterlockedIncrement(&xlog_lines)<=600)cand_log("XEXP " __VA_ARGS__);}while(0)
/* psh_commit runs in the middle of a game function; it only records, and the owner tick prints. */
static struct {uint32_t ability,kind,selector;uint64_t found,activation;} xlog_commit[8];
static unsigned xlog_committed,xlog_printed;
#else
#define XLOG(...) ((void)0)
#endif
#include "pair_source_handoff.inc"

volatile LONG psh_live=0;
uintptr_t psh_flag_original=0,psh_funnel_original=0;
static volatile LONG psh_holds,psh_retired,psh_abandoned;

/* The one entered release, kept until the departure it caused is observed. */
enum {PSH_RETIRE_TRIES=64};
typedef struct PshDeparture {
 unsigned used,tries,withdrawn,manual;
#ifdef EIF_SLOT_FREE_DESTROYED
 unsigned from_destroy;
#endif
 PairSelectionMember* member;InventorySlotHandle handle;uint64_t registration,activation;uint32_t owner,entity;
 ExtraMemberObservation expected;BoundSnapshot before;uintptr_t inventory_manager,record;
} PshDeparture;
static PshDeparture psh_departures[IMR_CAPACITY];
#ifdef EIF_SLOT_FREE_DESTROYED
/* Observe an original DestroyEntity call without making the slot unavailable. */
static PshDeparture psh_destroy_observations[IMR_CAPACITY];
#ifndef EIF_SLOT_TABLE_A_LOCAL
static void ct_legacy_local_retire(const PshDeparture*,uint32_t);
#endif
#endif
#ifdef EIF_MANUAL_DROP
#include "manual_drop_5f.inc"
#endif
/* Replacement departure: recorded while the victim is still attached, retired inside the pickup that releases it. */
static PshDeparture psh_replacement;static unsigned psh_in_pickup;
#ifdef EIF_SPLIT_RESIDENT_OWNER
/* A departure names a member of one storage bank. Neither may outlive that bank. */
#ifdef EIF_MANUAL_DROP
static int psh_owner_idle(void){return !pex_invocation&&!psh_in_pickup&&!manual_drop_scope;}
#else
static int psh_owner_idle(void){return !pex_invocation&&!psh_in_pickup;}
#endif
static void psh_release_owner(void)
{
 memset(psh_departures,0,sizeof psh_departures);
 memset(&psh_replacement,0,sizeof psh_replacement);
#ifdef EIF_SLOT_FREE_DESTROYED
 memset(psh_destroy_observations,0,sizeof psh_destroy_observations);
#endif
}
#endif

/* Is the captured source still this registered member? Deliberately NOT a
 * question about what is selected or held now: the player may have switched
 * after the activation started. IMR_OWNED asks only for current membership. */
static int pex_capture(PairSelectionMember* member,uint32_t owner,ExtraPlatformCapture* cap)
{
 InventoryMemberResult result={0};InventoryMemberQuery query={0};
 if(!member||!pair_capture(member,cap)||!cap->interaction_admissible||cap->inventory.avatar!=owner)return 0;
 query=(InventoryMemberQuery){IMR_OWNED,owner,member->pickup->selector,cap->inventory.held,
   GetCurrentThreadId(),1,pair_selection.epoch};
 return imr_lookup(cand_registry(),&query,&member->pickup->registered,&cap->evidence,&result)==IMR_MEMBER&&
   result.member==cap->evidence.member.entity&&result.member_registration==member->pickup->runtime.extra.registration;
}

static PairSelectionMember* pex_member(const PshSource* source)
{
 for(unsigned i=0;i<eif_pair_actor.count;++i){
  PairSelectionMember* member=&pair_selection.members[i];
  if(member->pickup&&imr_handle_equal(member->pickup->registered,source->handle)&&pair_member_current(member)&&
     member->pickup->runtime.extra.registration==source->registration&&
     member->pickup->runtime.extra.evidence.member.entity==source->weapon)return member;
 }
 return NULL;
}

/* The whole admission: source first, then, for an exact release whose member is
 * still registered, proof that the effect can be attempted from here. A member
 * that is registered but cannot be captured is HELD while the flag is still set.
 * A member whose registration is gone takes the unentered same-selector path. */
static unsigned pex_admit(uint32_t owner,unsigned tick5,PshSource* source,uint64_t* activation)
{
 ExtraPlatformCapture cap={0};
 unsigned verdict=psh_decide(owner,tick5,source,activation);
 if(verdict!=PSH_EXACT||!psh_registered(cand_registry(),source))return verdict;
 return pair_owner()&&pex_capture(pex_member(source),owner,&cap)?PSH_EXACT:PSH_HOLD;
}

/* This adapter is for the SDK original slot at 9AE6E0; opaque second argument
 * is forwarded verbatim, NEVER interpreted as an owner. Only the exact direct
 * caller 9AF0B9 under the lexical event invocation may extend physical release. */
static unsigned pex_application(void* manager,uintptr_t opaque,uint32_t owner,uint32_t selector,
 uintptr_t caller,EraReleaseFn release,void* volatile* original_slot)
{
 PexInvocation* c=pex_invocation;ExtraPlatformCapture cap={0};EraOriginalFn original;
 PshDeparture departure={0};unsigned index;
 if(!original_slot)return ERA_REFUSE;
 original=(EraOriginalFn)InterlockedCompareExchangePointer(original_slot,NULL,NULL);
 if(!original)return ERA_REFUSE;
 if(!c||caller!=cand_session.runtime.platform.game+0x9af0b9||owner!=c->owner||
    manager!=c->manager||selector!=c->selector){original(manager,opaque,owner,selector);return ERA_NATIVE;}
 if(c->application_claimed||c->thread!=GetCurrentThreadId())return ERA_REFUSE;
 c->application_claimed=1; /* before capture callbacks: one application invocation, not effect admission */
 if(!release||!c->member||
    !pex_capture(c->member,owner,&cap)||c!=pex_invocation||
    /* the activation that was offered must still be the row's activation */
    c->activation!=psh_activation||psh_row.entered||
    !imr_handle_equal(c->handle,c->member->pickup->registered)||c->registration!=c->member->pickup->runtime.extra.registration||
    cap.evidence.member.entity!=c->entity||cap.evidence.owner.binding.manager!=(uintptr_t)manager){
  /* Native stock3 with an absent member still executes the original tail.
   * Withhold the unproved extra member, not native clearing/publication/survivor.
   * No exact release has entered. Original slot is reloaded after callbacks. */
  original=(EraOriginalFn)InterlockedCompareExchangePointer(original_slot,NULL,NULL);
  if(!original)return ERA_REFUSE;
  original(manager,opaque,owner,selector);c->application_returned=1;return ERA_NATIVE;
 }
 /* What the later departure observation compares against, read before the effect. */
 {Reader reader={0};reader.api=c->member->pickup->runtime.api;reader.slot=-1;
  departure.used=extra_member_capture(extra_platform_read,&reader,cap.evidence.member.session,cap.evidence.member.registry,
    cap.inventory.roots[4],c->entity,c->member->pickup->runtime.platform.resource,&departure.expected)?1u:0u;}
 departure.member=c->member;departure.handle=c->handle;departure.registration=c->registration;
 departure.activation=c->activation;departure.owner=owner;departure.entity=c->entity;
 departure.before=cap.evidence.owner;departure.inventory_manager=cap.inventory.roots[2];
 departure.record=cap.action.action.record;
 index=(unsigned)(c->member-pair_selection.members);
 if(c!=pex_invocation||c->activation!=psh_activation||psh_row.entered)return ERA_REFUSE;
 c->release_entered=1; /* never repeat a partial effect */
 psh_row.entered=1;    /* ...including by a later offer of this activation */
 pair_native_before_effect(); /* withdraw supplied presentation; no native operation */
 release(manager,owner,c->entity,0,NULL,1);
 psh_departures[index]=departure;  /* only after native returned from the release */
 /* SDK chain storage outlives callbacks. Release may change the chain; load the
  * original at dispatch, not before entering native release. */
 original=(EraOriginalFn)InterlockedCompareExchangePointer(original_slot,NULL,NULL);
 if(!original)return ERA_REFUSE;
 original(manager,opaque,owner,selector); /* original selected-word tail, then caller publication */
 c->application_returned=1;
 return ERA_APPLIED; /* normal forwarding only, NOT departure or gameplay success */
}

/* Before the pickup: keep the victim's registered observation. Reads only. */
static int psh_replacement_note(PairSelectionMember* member)
{
 ExtraPlatformCapture cap={0};PshDeparture d={0};Reader reader={0};
 psh_replacement.used=0;
 if(!pair_owner()||!member||!member->pickup||!pex_capture(member,cand_registry()->owner.binding.owner,&cap))return 0;
 reader.api=member->pickup->runtime.api;reader.slot=-1;
 if(!extra_member_capture(extra_platform_read,&reader,cap.evidence.member.session,cap.evidence.member.registry,
    cap.inventory.roots[4],cap.evidence.member.entity,member->pickup->runtime.platform.resource,&d.expected))return 0;
 d.used=1;d.member=member;d.handle=member->pickup->registered;d.registration=member->pickup->runtime.extra.registration;
 d.owner=cap.inventory.avatar;d.entity=cap.evidence.member.entity;d.before=cap.evidence.owner;
 d.inventory_manager=cap.inventory.roots[2];d.record=cap.action.action.record;
 psh_replacement=d;return 1;
}

/* Carry out one admitted verdict. */
static unsigned psh_offer(uint32_t owner,uint32_t publish,PexFunnel original,unsigned verdict,
 const PshSource* source,uint64_t activation)
{
 PexInvocation c={0};
 if(verdict==PSH_NATIVE){original(owner,3,publish);return ERA_NATIVE;}
 if(verdict!=PSH_EXACT||pex_invocation||psh_row.entered)return ERA_REFUSE;
 /* A retired registration leaves c.member NULL: the funnel still runs with the
  * captured selector and its application takes the unentered path. */
 c.member=pex_member(source);
 c.previous=pex_invocation;c.handle=source->handle;c.registration=source->registration;
 c.activation=activation;c.owner=owner;c.selector=source->selector;c.entity=source->weapon;
 c.manager=(void*)(uintptr_t)cand_registry()->owner.binding.manager;c.thread=GetCurrentThreadId();
 pex_invocation=&c;
 __try {original(owner,source->selector,publish);} /* native A95F30 survivor comparison sees the SAME selector */
 __finally {pex_invocation=c.previous;}
 return c.application_returned?(c.release_entered?ERA_APPLIED:ERA_NATIVE):ERA_REFUSE;
}

/* The verdict taken before the flag clear, handed to the CALL that follows it in
 * the same handler. Nothing native runs between the two. */
static __declspec(thread) struct {unsigned armed,verdict;uint32_t owner;uint64_t activation;PshSource source;} psh_ticket;

static unsigned pex_event(uint32_t owner,uint32_t requested,uint32_t publish,uintptr_t caller,PexFunnel original)
{
 PshSource source={0};uint64_t activation=0;unsigned verdict,ticket;
 if(!original)return ERA_REFUSE;
 ticket=psh_ticket.armed;psh_ticket.armed=0;
 /* The return address of each discard handler's release CALL: Silo, EAT family, MGX-42, ability 2333. */
 const uintptr_t at=caller-cand_session.runtime.platform.game;
 if((at!=0x10a269c&&at!=0x10a24cc&&at!=0x10a25cc&&at!=0x1118b97)||requested!=3||publish!=1){
  original(owner,requested,publish);return ERA_NATIVE;}
 if(ticket&&psh_ticket.owner==owner){verdict=psh_ticket.verdict;source=psh_ticket.source;activation=psh_ticket.activation;}
 else verdict=pex_admit(owner,1,&source,&activation);
 {const unsigned result=psh_offer(owner,publish,original,verdict,&source,activation);
  XLOG("release at=%llx owner=%u verdict=%u selector=%u result=%u",(unsigned long long)at,owner,verdict,source.selector,result);
  return result;}
}

/* old-activation finalizer: TAIL JMP 10A26EE. A tail jump leaves no call site of
 * its own on the stack, so the patched jump target IS the site identity. */
static unsigned pex_final_event(uint32_t owner,uint32_t requested,uint32_t publish,PexFunnel original)
{
 PshSource source={0};uint64_t activation=0;unsigned verdict;
 if(!original)return ERA_REFUSE;
 if(requested!=3||publish!=1){original(owner,requested,publish);return ERA_NATIVE;}
 verdict=pex_admit(owner,0,&source,&activation);
 {const unsigned result=psh_offer(owner,publish,original,verdict,&source,activation);
  XLOG("release at=final owner=%u verdict=%u selector=%u result=%u",owner,verdict,source.selector,result);
  return result;}
}

/* ---- the seam the host unit calls ---- */
void psh_admit(const void* q,uint32_t mask)
{
 void (*clear)(const void*,uint32_t)=(void(*)(const void*,uint32_t))psh_flag_original;
 if(InterlockedCompareExchange(&psh_live,0,0)){
  psh_ticket.owner=q?*(const uint32_t*)((const uint8_t*)q+8):0;
  psh_ticket.verdict=pex_admit(psh_ticket.owner,1,&psh_ticket.source,&psh_ticket.activation);
  psh_ticket.armed=1;
  XLOG("admit at=%llx owner=%u verdict=%u kind=%u selector=%u activation=%llu loop=%llu entered=%u",
       (unsigned long long)((uintptr_t)_ReturnAddress()-cand_session.runtime.platform.game),psh_ticket.owner,psh_ticket.verdict,
       psh_row.source.kind,psh_row.source.selector,(unsigned long long)psh_activation,(unsigned long long)psh_loop_activation,psh_row.entered);
  if(psh_ticket.verdict==PSH_HOLD){
   /* Flag stays set, nothing is released. Not silent: counted and logged once. */
   if(InterlockedIncrement(&psh_holds)==1)cand_log("INVENTORY-CAND EXPENDITURE_HELD owner=%u source_kind=%u activation=%llu loop=%llu flag_left_set=1",
     psh_ticket.owner,psh_row.source.kind,(unsigned long long)psh_activation,(unsigned long long)psh_loop_activation);
   return;
  }
 }
 if(clear)clear(q,mask);
}
void psh_tick5(uint32_t owner,uint32_t requested,uint32_t publish,uintptr_t caller,PshFunnel original)
{
 if(!InterlockedCompareExchange(&psh_live,0,0)){original(owner,requested,publish);return;}
 (void)pex_event(owner,requested,publish,caller,original);
}
void psh_final(uint32_t owner,uint32_t requested,uint32_t publish)
{
 PexFunnel original=(PexFunnel)psh_funnel_original;
 if(!InterlockedCompareExchange(&psh_live,0,0)){if(original)original(owner,requested,publish);return;}
 (void)pex_final_event(owner,requested,publish,original);
}
int psh_application(void* manager,uintptr_t opaque,uint32_t owner,uint32_t selector,uintptr_t caller,
 EraReleaseFn release,void* volatile* original_slot)
{
 if(!InterlockedCompareExchange(&psh_live,0,0)||!pex_invocation||
    caller!=cand_session.runtime.platform.game+0x9af0b9)return 0;
 (void)pex_application(manager,opaque,owner,selector,caller,release,original_slot);
 return 1;
}

/* Owner tick, shipping profile. Consumes an entered release once: its own fresh
 * observation decides; a release call that returned is not treated as departure.
 * Waits (bounded) only for local readers to drain. No native effect is made. */
static void psh_retire_tick(void)
{
 if(!pair_owner()||pex_invocation)return;
#ifdef EIF_EXPEND_LOG
 if(xlog_committed-xlog_printed>8u)xlog_printed=xlog_committed-8u;
 for(;xlog_printed<xlog_committed;++xlog_printed){const unsigned at=xlog_printed&7u;
  XLOG("commit ability=%u kind=%u selector=%u activation=%llu returns_to=%llx expected=%llx",xlog_commit[at].ability,xlog_commit[at].kind,
       xlog_commit[at].selector,(unsigned long long)xlog_commit[at].activation,(unsigned long long)xlog_commit[at].found,(unsigned long long)psh_start_return);}
#endif
#ifdef EIF_MANUAL_DROP
 if(manual_drop_scope)return;
#endif
 for(unsigned i=0;i<eif_pair_actor.count;++i){
  PshDeparture* d=&psh_departures[i];PairSelectionMember* member;const InventoryRegistryEntry* item;
  EdoFacts facts={0};EdoDiag probe={0};EmdObservation seen={0};EmdReceipt receipt={0};unsigned result;
#ifdef EIF_SLOT_FREE_DESTROYED
  PshDeparture* observation=&psh_destroy_observations[i];
  if(d->used)observation->used=0;
  const int watching=!d->used&&observation->used&&!psh_in_pickup;
  if(watching)d=observation;
  if(d->from_destroy&&d->used&&
     (d->member!=&pair_selection.members[i]||!d->member->pickup||!d->handle.session||
      d->handle.session!=cand_registry()->session||d->handle.incarnation!=cand_registry()->incarnation||
      d->handle.owner!=cand_registry()->owner.binding.owner)){d->used=0;continue;}
#endif
  if(!d->used)continue;
  if(d->handle.index>=IMR_CAPACITY){d->used=0;continue;}
  member=d->member;item=&cand_registry()->entries[d->handle.index];
  if(cand_registry()->retired||!item->used||item->serial!=d->handle.serial||
     !imr_handle_equal(member->pickup->registered,d->handle)){d->used=0;continue;}
#ifdef EIF_SLOT_TABLE_A_LOCAL
  if(d->handle.session!=cand_registry()->session||d->handle.incarnation!=cand_registry()->incarnation||
     d->handle.owner!=cand_registry()->owner.binding.owner||item->registration!=d->registration||
     item->state!=&member->pickup->runtime.extra){d->used=0;continue;}
  /* A disagreement cannot erase a carried row, but it does not block the
   * independent native departure proof or the resident drain. */
#elif defined(EIF_SLOT_FREE_DESTROYED)
  if(d->from_destroy&&(item->registration!=d->registration||
     item->state!=&member->pickup->runtime.extra)){d->used=0;continue;}
#endif
  if(d->tries++>=PSH_RETIRE_TRIES){d->used=0;InterlockedIncrement(&psh_abandoned);
   cand_log("INVENTORY-CAND EXPENDITURE_RETIRE abandoned=1 member=%u registration_kept=1",d->entity);continue;}
  {const ExtraPlatformReader* at=&member->pickup->runtime.platform;
   AsrConfig config={member->pickup->runtime.api,member->pickup->runtime.mod,at->game,at->exe,at->game_size,at->exe_size,
     &cand_session.epoch_cell,cand_session.epoch_cell,d->owner,0,d->inventory_manager,d->record,2165,20000};
   if(!edo_capture_diag(&config,&d->before,&d->expected,&facts,&probe))continue;}
  if(facts.member.kind==MDR_PRESENT){
#ifdef EIF_SLOT_FREE_DESTROYED
   if(watching)continue;
#endif
   d->used=0;
   cand_log("INVENTORY-CAND EXPENDITURE_RETIRE member=%u still_attached=1 registration_kept=1",d->entity);continue;}
  seen.owner=facts.actor.actor;
  if(facts.member.kind==MDR_DETACHED){seen.member_alive=1;seen.member=facts.member.live.instance;
   seen.member_parent=facts.member.live.parent;seen.parent_read=1;}
  else if(facts.member.kind==MDR_DESTROYED)seen.member_dead_proven=1;
  else continue;
#ifdef EIF_SLOT_FREE_DESTROYED
  if(watching){
   if(psh_departures[i].used){observation->used=0;continue;}
   psh_departures[i]=*observation;
   observation->used=0;
   d=&psh_departures[i];
  }
#endif
  if(ro_depth||hic_action_owner.callbacks||cand_presenter_depth||ael.runtime.busy||nsx.writer||
     (eif_pair_actor.frames.busy&&psh_in_pickup!=i+1)||pair_selection.pending||member->pickup->entry.active)continue;
  (void)cpr_withdraw(PAIR_READERS(member));
  mp_guard(pair_hud_presentation(member));
  (void)mp_retire(pair_hud_presentation(member),GetCurrentThreadId());
  if(!pair_pickup_readers_closed(member))continue;
  if(!d->withdrawn&&ael.runtime.bound&&!InterlockedCompareExchange(&ael.runtime.blocked,0,0)){
   const AemReplaySlot* ads=&ael.runtime.binding.slots[i];
   if(ads->selector==member->pickup->selector&&ael.runtime.withdrawn[i]&&
      !imr_handle_equal(ads->handle,d->handle))
    (void)ael_resume_pair_slot(i);
   if(imr_handle_equal(ads->handle,d->handle)){
    AerWithdrawalIdentity withdraw={cand_registry(),&member->pickup->runtime.extra,d->handle,d->registration,d->entity,GetCurrentThreadId()};
    if(ael_withdraw_member(&withdraw)!=AER_WITHDRAW_RETAINED)continue;
    d->withdrawn=1;
   }
  }
  result=(unsigned)emd_release(cand_registry(),GetCurrentThreadId(),d->handle,&member->pickup->runtime.extra,&member->pickup->ledger,&seen,&receipt);
  if(result==EMD_DEFERRED)continue;
  d->used=0;
  if(result==EMD_OK){
#ifdef EIF_SLOT_TABLE_A_LOCAL
   ct_local_retire(cand_registry(),member->pickup->selector,&d->handle,
                   &member->pickup->operation.evidence,d->registration);
#elif defined(EIF_SLOT_FREE_DESTROYED)
   if(d->from_destroy)ct_legacy_local_retire(d,member->pickup->selector);
#endif
#ifdef EIF_PRIVATE_CLAIM_TRIAL
   if(eif_pair_actor.frames.claims&&
      cr_retired_member(eif_pair_actor.frames.claims,GetCurrentThreadId(),d->handle,
         &member->pickup->runtime.extra,&member->pickup->ledger,&receipt)!=CR_OK)
      cand_log("INVENTORY-CAND CLAIM_RETIRE_REFUSED selector=%u",member->pickup->selector);
#ifdef EIF_SPLIT_PROVIDER
   split_provider_collect_closed(); /* no effect unless the consumer already withdrew */
#endif
#endif
   InterlockedIncrement(&psh_retired);
#ifdef EIF_UTILITY_POPUPS
   up_note_loss(receipt.member,receipt.owner);
#endif
  }
  cand_log(d->manual?"INVENTORY-CAND MANUAL_DROP_RETIRE member=%u selector=%u result=%u":"INVENTORY-CAND EXPENDITURE_RETIRE member=%u selector=%u result=%u",d->entity,member->pickup->selector,result);
 }
}
/* After the native release, inside the same pickup. The existing tick does the fresh departure read, closes the old
 * readers and issues the one receipt; a member that is still attached keeps its registration. */
static int psh_replacement_retire(void)
{
 unsigned index;long before=psh_retired;
 if(!psh_replacement.used)return 0;
 index=(unsigned)(psh_replacement.member-pair_selection.members);
 if(psh_departures[index].used)return 0;
 psh_departures[index]=psh_replacement;psh_replacement.used=0;
 psh_in_pickup=index+1;psh_retire_tick();psh_in_pickup=0;
 psh_departures[index].used=0; /* never left for a later tick */
 return psh_retired==before+1;
}

#ifdef EIF_FRAME_CONTEXT_PREPARATION
#include "native_group_replacement.inc"
#endif
