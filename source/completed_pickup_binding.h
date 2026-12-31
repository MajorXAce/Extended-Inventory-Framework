/* Explicit whole-pickup completion plus fresh ownership, no fake settled bit.
 * Immediate native attachment verification and legacy APIs remain unchanged. */
#ifndef EIF_COMPLETED_PICKUP_BINDING_H
#define EIF_COMPLETED_PICKUP_BINDING_H
#include "direct_pickup_observer.h"
#include "native_pickup_invocation_scope.h"
static inline int cp_receipt(const DpPickupAdapter* a,const NpsCompletion* proof,unsigned thread)
{
 const DpIdentity* i;
 if(!a||!proof)return 0;i=&a->transaction.current;
 return proof->full_native_returned==1&&proof->invocation&&proof->route&&proof->context.incarnation&&
  proof->context.thread==thread&&thread==a->thread&&proof->context.owner==i->actor_entity&&
  proof->context.session==i->session&&proof->member==i->member_entity&&proof->token==i->token&&
  a->token==i->token&&i->entered&&i->returned&&i->verified;
}
static inline int cp_owner(const DpPickupAdapter* a,const DpaSample* s)
{return dpa_sample_consistent_policy(s,1)&&entity_instance_same_lifetime(&a->reserve_owner.instance,&s->owner.instance)&&snapshot_binding_equal(&a->reserve_owner.binding,&s->owner.binding);}
static inline DpReason cp_poll(DpTransaction* t,const DpEvidence* post,uint64_t now)
{
 DpReason result;
 if(!t||t->phase!=DP_PENDING_SETTLE)return DP_WRONG_PHASE;
 result=dp_poll(t,NULL,now); /* existing evidence clock/deadline, revokes old eligibility */
 if(result!=DP_WAITING||!post)return result;
 result=dp_verify_owned(t,post);
 if(result!=DP_OK){dp_finish(t,DP_PENDING_SETTLE,result,now);return result;}
 t->current.parent_seen=post->parent;t->eligible=1;t->eligible_tick=now;t->current.eligible_seen=1;
 return DP_BIND_ELIGIBLE;
}
static inline int extra_slot_bind_completed(ExtraSlotState* slot,uint64_t handle,const ExtraSlotEvidence* evidence,const NpsCompletion* proof)
{
 if(!evidence||!proof||proof->full_native_returned!=1||!proof->invocation||!proof->route||!proof->token||
    !proof->context.thread||!proof->context.incarnation||proof->context.session!=evidence->owner.instance.session||
    proof->context.owner!=evidence->owner.instance.entity||proof->member!=evidence->member.entity)return 0;
 return extra_slot_store_binding(slot,handle,evidence);
}
static inline unsigned dpa_poll_bind_completed(DpPickupAdapter* a,const DpaSample* s,unsigned thread,uint64_t now,const NpsCompletion* proof)
{
 ExtraSlotEvidence x;
 if(!a||!a->extra)return DPA_STOP;
 if(thread!=a->thread)return DPA_FORWARD; /* foreign caller owns no mutation */
 if(a->transaction.phase!=DP_PENDING_SETTLE||!cp_receipt(a,proof,thread))return dpa_stop(a,DPA_TRANSACTION,now);
 if(!s){a->transaction_reason=cp_poll(&a->transaction,NULL,now);return a->transaction_reason==DP_WAITING?DPA_WAIT:dpa_stop(a,DPA_TRANSACTION,now);}
 if(!cp_owner(a,s))return dpa_stop(a,DPA_BINDING,now);
 if(a->extra->phase!=EXTRA_EMPTY||a->extra->registration!=a->base_registration)return dpa_stop(a,DPA_SIDECAR,now);
 a->transaction_reason=cp_poll(&a->transaction,&s->pickup,now);
 if(a->transaction_reason!=DP_BIND_ELIGIBLE)return dpa_stop(a,DPA_TRANSACTION,now);
 a->transaction_reason=dp_authorize_bind(&a->transaction,a->token,now);
 if(a->transaction_reason!=DP_OK)return dpa_stop(a,DPA_TRANSACTION,now);
 dpa_to_extra(s,&x);
 if(!extra_slot_bind_completed(a->extra,a->handle,&x,proof)){
  a->transaction_reason=dp_commit_failed(&a->transaction,a->token,now);return dpa_stop(a,DPA_BIND_FAILED,now);
 }
 a->did_bind=1;a->bound_registration=a->extra->registration;
 a->transaction_reason=dp_commit_bound(&a->transaction,a->token,a->bound_registration,now);
 if(a->transaction_reason!=DP_OK||a->transaction.current.registration!=a->extra->registration||!extra_slot_current(a->extra,&x))return dpa_stop(a,DPA_TRANSACTION,now);
 a->reason=DPA_OK;return DPA_BOUND;
}
static inline int dpa_current_completed(DpPickupAdapter* a,const DpaSample* s,unsigned thread,uint64_t now,const NpsCompletion* proof)
{
 ExtraSlotEvidence x;
 if(!a||!a->extra||thread!=a->thread||!dp_extra_visible(&a->transaction))return 0;
 if(!cp_receipt(a,proof,thread)||!cp_owner(a,s)||a->extra->registration!=a->transaction.current.registration||
    a->extra->registration!=a->bound_registration||a->extra->handle!=a->handle||dp_verify_owned(&a->transaction,&s->pickup)!=DP_OK){(void)dpa_stop(a,DPA_EVIDENCE,now);return 0;}
 dpa_to_extra(s,&x);if(!extra_slot_current(a->extra,&x)){(void)dpa_stop(a,DPA_SIDECAR,now);return 0;}
 return 1;
}
static inline unsigned dpo_tick_completed(DpObserver* o,const NpsCompletion* proof)
{
 ExtraPlatformCapture cap;DpaSample sample;unsigned ok;uint64_t now;
 if(!o||!dpo_on_owner_thread(o)||!o->enabled||!dpo_ops_ok(o))return DPA_FORWARD;
 if(o->adapter->transaction.phase!=DP_PENDING_SETTLE)return o->adapter->transaction.phase==DP_BOUND?DPA_BOUND:DPA_FORWARD;
 ++o->ticks;ok=dpo_read_sample(o,o->adapter->transaction.current.member_entity,&cap,&sample);now=o->ops.now(o->ops.user);
 return dpa_poll_bind_completed(o->adapter,ok?&sample:NULL,o->adapter->thread,now,proof);
}
#endif
