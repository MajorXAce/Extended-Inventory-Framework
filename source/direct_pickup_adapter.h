/* Own-state adapter: no reads, clocks, native calls or callback pointers.
 * The platform supplies one coherent capture; this layer owns the token and
 * actual binder result. Native effects/patching remain outside this header. */
#ifndef USS_DIRECT_PICKUP_ADAPTER_H
#define USS_DIRECT_PICKUP_ADAPTER_H
#include "direct_pickup_transaction.h"
#include "direct_pickup_call_bridge.h"
#include "extra_slot_state.h"
enum {DPA_FORWARD=0,DPA_ROUTED=1,DPA_WAIT=2,DPA_BOUND=3,DPA_CONFLICT=4,DPA_STOP=5};
typedef enum DpaReason {DPA_OK=0,DPA_ARGUMENT,DPA_THREAD,DPA_CALLER,DPA_EVIDENCE,DPA_BINDING,DPA_SIDECAR,DPA_TRANSACTION,DPA_BIND_FAILED} DpaReason;
typedef struct DpaSample {DpEvidence pickup;BoundSnapshot owner;unsigned interaction_admissible;} DpaSample;
typedef struct DpPickupAdapter {
 DpTransaction transaction;ExtraSlotState* extra;BoundSnapshot reserve_owner;DpPickupCallFrame call;
 uint64_t expected_return,token,handle,base_registration,bound_registration;
 unsigned thread,did_bind;DpaReason reason;DpReason transaction_reason;
} DpPickupAdapter;
static inline int dpa_init(DpPickupAdapter* a,ExtraSlotState* extra,const DpPolicy* policy,uint64_t expected_return,unsigned thread)
{
 if(!a || !extra || !policy || !expected_return || !thread)return 0;
 memset(a,0,sizeof(*a));dp_init(&a->transaction,policy);a->extra=extra;a->expected_return=expected_return;a->thread=thread;return 1;
}
/* Captured stock-set order is not a selector mapping. The provider owns capture
 * completeness; this checks relationships between the two supplied records. */
static inline int dpa_sample_consistent_policy(const DpaSample* s,unsigned any_weapon)
{
 static const unsigned offsets[6]={0,4,8,12,16,24};unsigned i;
 if(!s || !s->pickup.complete || dp_identity_policy(&s->pickup,any_weapon)!=DP_OK ||
    !entity_instance_equal(&s->owner.instance,&s->pickup.actor) ||
    s->owner.binding.owner!=s->pickup.actor.entity ||
    binding_u32(s->owner.binding.identity+8)!=s->pickup.actor.entity ||
    !binding_address(s->owner.binding.manager,0x58) || !binding_address(s->owner.binding.row,48) ||
    !binding_address(s->owner.binding.descriptor,24) ||
    binding_u32(s->owner.row+28)!=s->pickup.active_selector)return 0;
 for(i=0;i<6;++i)if(binding_u32(s->owner.row+offsets[i])!=s->pickup.stock[i])return 0;
 return 1;
}
static inline int dpa_sample_consistent(const DpaSample* s){return dpa_sample_consistent_policy(s,0);}
static inline void dpa_to_extra(const DpaSample* s,ExtraSlotEvidence* x)
{
 memset(x,0,sizeof(*x));x->owner=s->owner;x->member=s->pickup.member;
 memcpy(x->descriptor,s->pickup.descriptor,24);x->parent=s->pickup.parent;
 x->complete=s->pickup.complete;x->settled=s->pickup.settled;
}
static inline int dpa_same_owner(const DpPickupAdapter* a,const DpaSample* s)
{return dpa_sample_consistent_policy(s,a->transaction.policy.held_policy==DP_HELD_WEAPON) && entity_instance_same_lifetime(&a->reserve_owner.instance,&s->owner.instance) && snapshot_binding_equal(&a->reserve_owner.binding,&s->owner.binding);}
static inline unsigned dpa_stop(DpPickupAdapter* a,DpaReason reason,uint64_t now)
{
 a->reason=reason;
 if(a->did_bind && a->extra->phase==EXTRA_BOUND && entity_instance_same_lifetime(&a->extra->evidence.member,&a->transaction.reserved.evidence.member) &&
    a->extra->evidence.owner.binding.owner==a->reserve_owner.binding.owner)extra_slot_invalidate(a->extra,EXTRA_SNAPSHOT);
 (void)dp_context_lost(&a->transaction,DP_CONTEXT_LOST,now);return DPA_STOP;
}
/* No native call occurs here. Only DPA_ROUTED means role0 may be used; a
 * CONFLICT does not authorize skipping the handler or safe vanilla fallback. */
static inline unsigned dpa_enter(DpPickupAdapter* a,const DpPickupCallFrame* call,const DpCandidate* candidate,
    const BoundSnapshot* owner,unsigned thread,uint64_t handle,uint64_t now)
{
 DpaSample sample;DpDecision decision;uint32_t role=99;
 if(!a || !a->extra || !call || !candidate || !owner)return DPA_FORWARD;
 a->reason=DPA_OK;
 if(thread!=a->thread){a->reason=DPA_THREAD;return DPA_FORWARD;}
 if(call->caller_return!=a->expected_return || call->route || call->fifth_byte ||
    call->manager!=owner->binding.manager || (uint32_t)call->actor!=candidate->evidence.actor.entity ||
    (uint32_t)call->member!=candidate->evidence.member.entity || (uint32_t)call->original_role!=candidate->observed_role ||
    candidate->observed_role!=3){a->reason=DPA_CALLER;return DPA_FORWARD;}
 if(a->transaction.phase!=DP_NONE){a->reason=DPA_TRANSACTION;return a->transaction.phase==DP_TERMINAL?DPA_STOP:DPA_CONFLICT;}
 if(a->extra->phase!=EXTRA_EMPTY || a->extra->registration==UINT64_MAX){a->reason=DPA_SIDECAR;return DPA_CONFLICT;}
 memset(&sample,0,sizeof(sample));sample.pickup=candidate->evidence;sample.owner=*owner;
 if(!handle || !dpa_sample_consistent_policy(&sample,a->transaction.policy.held_policy==DP_HELD_WEAPON)){a->reason=DPA_EVIDENCE;return DPA_FORWARD;}
 decision=dp_reserve(&a->transaction,candidate,now,&a->transaction_reason,&a->token);
 if(decision!=DP_ROUTED){a->reason=DPA_TRANSACTION;return decision==DP_PASS_THROUGH?DPA_FORWARD:decision==DP_CONFLICT?DPA_CONFLICT:DPA_STOP;}
 a->reserve_owner=*owner;a->call=*call;a->handle=handle;a->base_registration=a->extra->registration;
 a->transaction_reason=dp_enter(&a->transaction,a->token,(uint32_t)call->actor,(uint32_t)call->member,now,&role);
 if(a->transaction_reason!=DP_OK || role!=0){a->reason=DPA_TRANSACTION;return DPA_FORWARD;}
 return DPA_ROUTED;
}
static inline unsigned dpa_returned(DpPickupAdapter* a,const DpPickupCallFrame* call,const DpaSample* s,unsigned thread,uint64_t now)
{
 if(!a || !a->extra)return DPA_STOP;
 if(!call)return dpa_stop(a,DPA_CALLER,now);
 if(thread!=a->thread)return dpa_stop(a,DPA_THREAD,now);
 if(call->route!=1 || memcmp(call,&a->call,offsetof(DpPickupCallFrame,route)))return dpa_stop(a,DPA_CALLER,now);
 if(!dpa_sample_consistent_policy(s,a->transaction.policy.held_policy==DP_HELD_WEAPON))return dpa_stop(a,DPA_EVIDENCE,now);
 if(!dpa_same_owner(a,s))return dpa_stop(a,DPA_BINDING,now);
 if(a->extra->phase!=EXTRA_EMPTY || a->extra->registration!=a->base_registration)return dpa_stop(a,DPA_SIDECAR,now);
 a->transaction_reason=dp_returned(&a->transaction,a->token,&s->pickup,now);
 if(a->transaction_reason!=DP_OK)return dpa_stop(a,DPA_TRANSACTION,now);
 return DPA_WAIT;
}
/* Poll, authorize and bind use this SAME capture, with no provider/SDK call
 * between them. The platform must sample time immediately before invoking us. */
static inline unsigned dpa_poll_bind(DpPickupAdapter* a,const DpaSample* s,unsigned thread,uint64_t now)
{
 DpEvidence ready;ExtraSlotEvidence x;
 if(!a || !a->extra)return DPA_STOP;
 if(thread!=a->thread)return dpa_stop(a,DPA_THREAD,now);
 if(a->transaction.phase!=DP_PENDING_SETTLE){a->reason=DPA_TRANSACTION;return DPA_STOP;}
 if(a->token!=a->transaction.current.token)return dpa_stop(a,DPA_TRANSACTION,now);
 if(!s){a->transaction_reason=dp_poll(&a->transaction,NULL,now);return a->transaction_reason==DP_WAITING?DPA_WAIT:dpa_stop(a,DPA_TRANSACTION,now);}
 if(!dpa_same_owner(a,s))return dpa_stop(a,DPA_BINDING,now);
 if(a->extra->phase!=EXTRA_EMPTY || a->extra->registration!=a->base_registration)return dpa_stop(a,DPA_SIDECAR,now);
 ready=s->pickup;ready.settled=ready.settled && s->interaction_admissible;
 a->transaction_reason=dp_poll(&a->transaction,&ready,now);
 if(a->transaction_reason==DP_WAITING)return DPA_WAIT;
 if(a->transaction_reason!=DP_BIND_ELIGIBLE)return dpa_stop(a,DPA_TRANSACTION,now);
 a->transaction_reason=dp_authorize_bind(&a->transaction,a->token,now);
 if(a->transaction_reason!=DP_OK)return dpa_stop(a,DPA_TRANSACTION,now);
 dpa_to_extra(s,&x);
 if(!extra_slot_bind(a->extra,a->handle,&x)){
  a->transaction_reason=dp_commit_failed(&a->transaction,a->token,now);return dpa_stop(a,DPA_BIND_FAILED,now);
 }
 a->did_bind=1;a->bound_registration=a->extra->registration;
 a->transaction_reason=dp_commit_bound(&a->transaction,a->token,a->bound_registration,now);
 if(a->transaction_reason!=DP_OK || a->transaction.current.registration!=a->extra->registration ||
    !extra_slot_current(a->extra,&x))return dpa_stop(a,DPA_TRANSACTION,now);
 a->reason=DPA_OK;return DPA_BOUND;
}
/* Every consumer supplies fresh evidence. Bound state alone is not authority. */
static inline int dpa_current(DpPickupAdapter* a,const DpaSample* s,unsigned thread,uint64_t now)
{
 ExtraSlotEvidence x;
 if(!a || !a->extra || !dp_extra_visible(&a->transaction))return 0;
 if(thread!=a->thread || !dpa_same_owner(a,s) || a->token!=a->transaction.current.token ||
    a->extra->registration!=a->transaction.current.registration || a->extra->registration!=a->bound_registration ||
    a->extra->handle!=a->handle || dp_verify_post(&a->transaction,&s->pickup)!=DP_OK){(void)dpa_stop(a,DPA_EVIDENCE,now);return 0;}
 dpa_to_extra(s,&x);if(!extra_slot_current(a->extra,&x)){(void)dpa_stop(a,DPA_SIDECAR,now);return 0;}
 return 1;
}
#endif
