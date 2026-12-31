/* Private metadata writer. No SDK/provider/native call, allocation or generic
 * reopen. Association comes from a real current registration BEFORE release. */
#ifndef EIF_NATIVE_PICKUP_GENERATION_COMMIT_H
#define EIF_NATIVE_PICKUP_GENERATION_COMMIT_H
#include "native_pickup_platform.h"
enum {NPG_REFUSED=0,NPG_OK=1,NPG_BUSY=2,NPG_UNCERTAIN=3,NPG_EXHAUSTED=4};
static inline int npg_bound(const NativePickupPlatform* p)
{
 const DpRuntime* r;const DpPickupAdapter* a;const DpTransaction* t;
 if(!p||!p->configured||!(r=p->runtime)||!dpr_owner(r)||p->retired||r->retired||p->callbacks.poisoned||!p->context_bound)return 0;
 a=&r->adapter;t=&a->transaction;
 return a->extra==&r->extra&&r->observer.adapter==a&&r->pickup_user==p&&r->pickup_admission==&p->admission&&
  r->pickup_tick==npp_tick&&r->pickup_current==npp_current_sample&&r->pickup_retire==npp_retire&&
  a->thread==GetCurrentThreadId()&&p->admission.thread==a->thread&&p->admission.epoch==r->platform.epoch&&
  p->callbacks.scope==&p->scope&&p->callbacks.pickup==&r->observer&&p->callbacks.route==p->route&&
  p->context.thread==a->thread&&p->context.session==r->platform.epoch&&nps_context(&p->scope,p->context)&&
  a->expected_return==r->expected_return&&p->scope.assignment_return==a->expected_return&&
  t->phase==DP_BOUND&&!t->pending_token&&a->did_bind&&a->token&&a->token==t->current.token&&
  t->current.entered&&t->current.returned&&t->current.verified&&t->current.bound&&t->current.eligible_seen&&t->current.authorized_seen&&
  extra_slot_evidence_valid(&r->extra.evidence)&&
  entity_instance_same_lifetime(&r->extra.evidence.owner.instance,&p->owner.instance)&&snapshot_binding_equal(&r->extra.evidence.owner.binding,&p->owner.binding)&&
  entity_instance_same_lifetime(&r->extra.evidence.member,&t->reserved.evidence.member)&&
  a->bound_registration==t->current.registration&&a->base_registration!=UINT64_MAX&&a->base_registration+1==a->bound_registration&&
  a->bound_registration==r->extra.registration&&a->reserve_owner.binding.owner==p->context.owner&&
  entity_instance_same_lifetime(&a->reserve_owner.instance,&p->owner.instance)&&snapshot_binding_equal(&a->reserve_owner.binding,&p->owner.binding)&&
  t->current.session==p->context.session&&t->current.actor_entity==p->context.owner&&
  t->current.member_entity==r->extra.evidence.member.entity&&a->call.member==t->current.member_entity&&a->call.actor==t->current.actor_entity&&
  a->call.caller_return==a->expected_return&&a->call.manager==a->reserve_owner.binding.manager&&
  binding_u64(r->extra.evidence.descriptor)==r->platform.resource&&r->platform.resource&&
  t->reserved.evidence.resource==r->platform.resource&&binding_u32(r->extra.evidence.descriptor+8)==t->current.member_entity&&
  p->completion.full_native_returned&&p->completion.token==a->token&&p->completion.member==t->current.member_entity&&
  p->completion.route==p->route&&p->completion.invocation&&p->completion.invocation<p->scope.next_serial&&
  p->completion.context.thread==p->context.thread&&p->completion.context.owner==p->context.owner&&
  p->completion.context.session==p->context.session&&p->completion.context.incarnation==p->context.incarnation;
}
/* Called after actual imr/mp registration, before release. No presentation or
 * native authority is fabricated; the registry object is remembered exactly. */
static inline int npg_associate(NativePickupPlatform* p,const InventoryMembershipRegistry* registry,
 InventorySlotHandle handle,const ExtraSlotEvidence* current)
{
 InventoryMemberQuery q={0};InventoryMemberResult result={0};const InventoryRegistryEntry* e;
 if(!npg_bound(p)||p->admission.closed||p->admission.lost||!registry||registry->retired||
    registry->thread!=GetCurrentThreadId()||handle.index>=IMR_CAPACITY||p->runtime->extra.phase!=EXTRA_BOUND)return 0;
 e=&registry->entries[handle.index];
 if(e->state!=&p->runtime->extra||e->registration!=p->runtime->extra.registration)return 0;
 q.use=IMR_OWNED;q.owner=p->context.owner;q.thread=GetCurrentThreadId();q.session=p->context.session;q.session_ready=1;q.selector=e->selector;
 /* session_ready is derived above from the existing source context, not a caller input. */
 if(imr_lookup(registry,&q,&handle,current,&result)!=IMR_MEMBER||result.member!=p->completion.member||
    result.member_registration!=p->runtime->extra.registration||!entity_instance_same_lifetime(&registry->owner.instance,&p->owner.instance)||
    !snapshot_binding_equal(&registry->owner.binding,&p->owner.binding))return 0;
 if(p->generation.registry)return p->generation.registry==registry&&imr_handle_equal(p->generation.handle,handle)&&p->generation.token==p->completion.token;
 p->generation.registry=registry;p->generation.handle=handle;p->generation.token=p->completion.token;return 1;
}
static inline unsigned npg_commit(NativePickupPlatform* p,const InventoryMembershipRegistry* registry,
 EmdLedger* ledger,const EmdReceipt* receipt,NppGenerationOutput* output)
{
 DpRuntime* r;DpPickupAdapter* a;DpTransaction* t;const InventoryRegistryEntry* e;unsigned i,free_entries=0;
 NppGenerationOutput next={0};
 if(!output||!p||!p->runtime||!dpr_owner(p->runtime)||!registry||!ledger||!receipt)return NPG_REFUSED;
 r=p->runtime;a=&r->adapter;t=&a->transaction;
 if(p->admission.lost||ledger->uncertain||p->callbacks.poisoned)return NPG_UNCERTAIN;
 if(t->phase==DP_ENTERED||t->phase==DP_PENDING_SETTLE||t->phase==DP_RESERVED)return NPG_BUSY;
 if(t->phase==DP_TERMINAL)return NPG_UNCERTAIN;
 if(!npg_bound(p))return NPG_REFUSED;
 if(!p->admission.closed)return NPG_REFUSED;
 if(npa_close(&p->admission)!=NPA_DRAINED)return NPG_BUSY;
 if(!p->generation.registry||p->generation.registry!=registry||p->generation.token!=a->token||registry->retired||
    registry->thread!=a->thread||registry->session!=p->context.session||registry->incarnation!=p->generation.handle.incarnation||
    registry->owner.binding.owner!=p->context.owner||!entity_instance_same_lifetime(&registry->owner.instance,&p->owner.instance)||
    !snapshot_binding_equal(&registry->owner.binding,&p->owner.binding)||!receipt->valid||!ledger->releases||ledger->consumed||
    !emd_receipt_equal(receipt,&ledger->last)||receipt->session!=registry->session||receipt->incarnation!=registry->incarnation||
    receipt->owner!=p->context.owner||receipt->registration!=a->bound_registration||receipt->member!=t->current.member_entity||
    p->generation.handle.session!=receipt->session||p->generation.handle.owner!=receipt->owner||
    receipt->index!=p->generation.handle.index||receipt->serial!=p->generation.handle.serial||
    receipt->index>=IMR_CAPACITY||(receipt->how!=EMD_DETACHED&&receipt->how!=EMD_DESTROYED)||
    r->extra.phase!=EXTRA_EMPTY||r->extra.active||r->extra.handle||r->extra.registration!=receipt->registration)return NPG_REFUSED;
 e=&registry->entries[receipt->index];
 if(e->serial<receipt->serial||(e->serial==receipt->serial&&(e->used||e->state!=&r->extra||e->registration!=receipt->registration||e->selector!=receipt->selector))||
    (e->serial>receipt->serial&&e->used&&e->state==&r->extra))return NPG_REFUSED;
 for(i=0;i<IMR_CAPACITY;++i){e=&registry->entries[i];if(!e->used)++free_entries;else if(e->state==&r->extra)return NPG_REFUSED;}
 if(!free_entries)return NPG_BUSY;
 for(i=0;i<NPS_CAPACITY;++i){if(p->scope.records[i].stage==NPS_LOST)return NPG_UNCERTAIN;if(p->scope.records[i].stage!=NPS_FREE)return NPG_BUSY;}
 if(!t->next_token||t->next_token<=a->token||t->next_token==UINT64_MAX||p->scope.next_serial==UINT64_MAX||
    p->admission.next_serial==UINT64_MAX||r->extra.registration==UINT64_MAX||registry->serial==UINT64_MAX||p->generation.commits==UINT64_MAX)return NPG_EXHAUSTED;
 if(!InterlockedCompareExchange(&r->armed,0,0)||!r->observer.enabled||!dpo_ops_ok(&r->observer))return NPG_REFUSED;
 next.completed=p->completion;next.binding=t->current;next.released=*receipt;next.handle=p->generation.handle;
 next.owner=a->reserve_owner;next.call=a->call;next.target=&r->extra;next.next_token=t->next_token;
 memcpy(next.resource,r->extra.evidence.descriptor,8);
 next.member=r->extra.evidence.member;
 next.next_registration=r->extra.registration+1;next.commit=p->generation.commits+1;
 /* No injected calls, callbacks or failure branches after this final check.
  * Foreign borrowers cannot enter this owner-local domain. */
 if(npa_close(&p->admission)!=NPA_DRAINED||!npg_bound(p)||!emd_receipt_equal(receipt,&ledger->last)||ledger->uncertain||ledger->consumed)return NPG_REFUSED;
 p->generation.previous=next;p->generation.commits=next.commit;
 p->generation.registry=NULL;p->generation.handle=(InventorySlotHandle){0};p->generation.token=0;
 t->phase=DP_NONE;t->pending_token=0;t->eligible=t->authorized=0;t->eligible_tick=t->authorized_tick=0;
 t->reserve_deadline=t->settle_deadline=0;memset(&t->current,0,sizeof t->current);memset(&t->reserved,0,sizeof t->reserved);
 a->did_bind=0;a->token=a->handle=a->base_registration=a->bound_registration=0;
 memset(&a->reserve_owner,0,sizeof a->reserve_owner);memset(&a->call,0,sizeof a->call);a->reason=DPA_OK;a->transaction_reason=DP_OK;
 memset(&p->completion,0,sizeof p->completion);ledger->consumed=1;*output=next;
 p->admission.closed=0; /* only the successful source-qualified writer reopens */
 return NPG_OK;
}
#endif
