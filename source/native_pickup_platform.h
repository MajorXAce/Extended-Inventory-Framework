/* One-owner candidate platform composition. Uses the EXISTING observer capture
 * (dis_capture_member in candidate), never a duplicate inventory reader. */
#ifndef EIF_NATIVE_PICKUP_PLATFORM_H
#define EIF_NATIVE_PICKUP_PLATFORM_H
#include "direct_pickup_runtime.h"
#include "pickup_callback_admission.h"
#include "native_pickup_callbacks.h"
#include "completed_pickup_binding.h"
#include "native_pickup_unwind_ancestry.h"
#include "extra_membership_release.h"
typedef struct NppGenerationOutput {
 NpsCompletion completed;DpIdentity binding;EmdReceipt released;InventorySlotHandle handle;
 BoundSnapshot owner;EntityInstance member;DpPickupCallFrame call;ExtraSlotState* target;unsigned char resource[8];
 uint64_t next_token,next_registration,commit;
} NppGenerationOutput;
typedef struct NppGenerationState {
 const InventoryMembershipRegistry* registry;InventorySlotHandle handle;uint64_t token,commits;
 NppGenerationOutput previous;
} NppGenerationState;
typedef struct NativePickupPlatform {
 NppGenerationState generation;
 NpaGuard admission;DpRuntime* runtime;NpsObserver scope;NpcCallbacks callbacks;BoundSnapshot owner;
 NpsContext context;NpsCompletion completion;uint64_t route,wrapper_return;
 unsigned configured,context_bound,retired;NuaResult last_unwind;
} NativePickupPlatform;
static inline unsigned npp_tick(void*);
static inline int npp_current_sample(void*,const DpaSample*);
static inline void npp_retire(void* user)
{
 NativePickupPlatform* p=user;DpTransaction* t;unsigned i;
 if(!p||!p->configured||!dpr_owner(p->runtime)||p->retired)return;
 p->retired=1;p->runtime->retired=1;InterlockedExchange(&p->runtime->armed,0);
 p->callbacks.poisoned=1;p->runtime->observer.enabled=0;t=&p->runtime->adapter.transaction;
 for(i=0;i<NPS_CAPACITY;++i)if(p->scope.records[i].route==p->route&&p->scope.records[i].token)
  p->scope.records[i].stage=NPS_LOST;
 if(p->context_bound&&t->current.actor_entity==p->context.owner&&t->current.session==p->context.session&&
    (t->phase==DP_ENTERED||t->phase==DP_PENDING_SETTLE||t->phase==DP_BOUND))
  (void)dpa_stop(&p->runtime->adapter,DPA_EVIDENCE,t->last_tick);
 memset(&p->completion,0,sizeof p->completion);
}
static inline int npp_context(void* user,NpsContext* out)
{
 NativePickupPlatform* p=user;
 if(!p||!out||!p->configured||!p->context_bound||p->retired||p->runtime->retired||
    !dpr_owner(p->runtime)||p->runtime->platform.epoch!=p->context.session)return 0;
 *out=p->context;out->thread=GetCurrentThreadId();return 1;
}
static __declspec(noinline) int npp_ancestry(void* user,const DpPickupCallFrame* frame,NpcAncestry* out)
{
 NativePickupPlatform* p=user;CONTEXT c;ULONG_PTR low,high;NuaWitness w;
 if(!p||!frame||!out||!dpr_owner(p->runtime))return 0;
 RtlCaptureContext(&c);GetCurrentThreadStackLimits(&low,&high);
 p->last_unwind=nua_nearest(&c,p->wrapper_return,0x90,sizeof(NpiFrame),low,high,32,&w);
 if(p->last_unwind!=NUA_MATCH)return 0;
 out->nearest_frame=w.frame_address;out->parent_stack=nps_owned_assignment_parent(frame);return out->parent_stack!=0;
}
/* Consumes an already-fresh sample from the existing consumer/activation reader.
 * No second capture, no animation-idle predicate, no native selection effect. */
static inline int npp_current_sample_body(void* user,const DpaSample* sample)
{
 NativePickupPlatform* p=user;int current;
 if(!p||!p->configured||!dpr_owner(p->runtime))return 0;
 if(p->retired||p->runtime->retired||p->callbacks.poisoned||!p->context_bound||
    p->runtime->platform.epoch!=p->context.session||p->completion.context.incarnation!=p->context.incarnation||
    p->completion.route!=p->route){npp_retire(p);return 0;}
 current=dpa_current_completed(&p->runtime->adapter,sample,GetCurrentThreadId(),
  p->runtime->observer.ops.now(p->runtime->observer.ops.user),&p->completion);
 if(!current&&p->runtime->adapter.transaction.phase==DP_TERMINAL)npp_retire(p);
 return current;
}
static inline unsigned npp_tick_body(void* user)
{
 NativePickupPlatform* p=user;DpTransaction* t;NpsRecord* record=NULL;unsigned i,result;
 if(!p||!p->configured||!dpr_owner(p->runtime))return DPA_FORWARD;
 if(p->retired)return DPA_STOP;
 if(p->runtime->retired||(p->context_bound&&p->runtime->platform.epoch!=p->context.session)){npp_retire(p);return DPA_STOP;}
 if(p->callbacks.poisoned)return DPA_STOP;
 t=&p->runtime->adapter.transaction;
 if(t->phase==DP_NONE)return DPA_FORWARD;
 if(t->phase==DP_BOUND){
  if(!p->completion.full_native_returned||p->completion.token!=t->current.token||p->completion.member!=t->current.member_entity){npp_retire(p);return DPA_STOP;}
  return DPA_BOUND;
 }
 if(t->phase==DP_TERMINAL)return DPA_STOP;
 if(t->phase==DP_ENTERED)return DPA_WAIT; /* no reentrant tick can finish an active native call */
 if(t->phase!=DP_PENDING_SETTLE||!p->context_bound)return DPA_WAIT;
 if(!p->completion.full_native_returned){
  for(i=0;i<NPS_CAPACITY;++i)if(p->scope.records[i].route==p->route&&p->scope.records[i].token==t->current.token){record=&p->scope.records[i];break;}
  if(!record||record->stage==NPS_LOST){npp_retire(p);return DPA_STOP;}
  if(record->stage!=NPS_COMPLETE)return DPA_WAIT;
  if(nps_take(&p->scope,p->context,record->serial,p->route,t,&p->completion)!=NPS_OK){npp_retire(p);return DPA_STOP;}
 }
 if(p->completion.context.owner!=p->context.owner||p->completion.context.session!=p->context.session||
    p->completion.context.incarnation!=p->context.incarnation||p->completion.context.thread!=p->context.thread||p->completion.token!=t->current.token||
    p->completion.route!=p->route||p->completion.member!=t->current.member_entity){npp_retire(p);return DPA_STOP;}
 result=dpo_tick_completed(&p->runtime->observer,&p->completion);
 if(result==DPA_STOP)npp_retire(p);
 return result;
}
static inline int npp_init(NativePickupPlatform* p,DpRuntime* runtime,uint64_t route,uint64_t wrapper_return)
{
 if(!p||!runtime||!route||!wrapper_return||!dpr_owner(runtime)||runtime->retired||
    InterlockedCompareExchange(&runtime->armed,0,0)||runtime->pickup_tick||runtime->pickup_retire||runtime->pickup_current||
    runtime->adapter.transaction.phase!=DP_NONE||runtime->extra.phase!=EXTRA_EMPTY||!runtime->expected_return||!runtime->platform.epoch||
    runtime->observer.adapter!=&runtime->adapter||!dpo_ops_ok(&runtime->observer))return 0;
 memset(p,0,sizeof(*p));p->runtime=runtime;p->route=route;p->wrapper_return=wrapper_return;p->configured=1;
 if(!npa_init(&p->admission,GetCurrentThreadId(),runtime->platform.epoch))return 0;
 runtime->pickup_admission=&p->admission;
 runtime->pickup_user=p;runtime->pickup_tick=npp_tick;runtime->pickup_retire=npp_retire;runtime->pickup_current=npp_current_sample;return 1;
}
static inline uint64_t npp_outer_before_body(NativePickupPlatform* p,const NpiFrame* frame)
{
 ExtraPlatformCapture capture;DpaSample sample;NpcOps ops;
 if(!p||!p->configured||!frame||!dpr_owner(p->runtime)||p->retired||p->runtime->retired||
    !InterlockedCompareExchange(&p->runtime->armed,0,0)||!p->runtime->observer.enabled)return 0;
 if(p->context_bound&&p->runtime->platform.epoch!=p->context.session){npp_retire(p);return 0;}
 memset(&capture,0,sizeof capture);
 if(!p->runtime->observer.ops.capture(p->runtime->observer.ops.user,(uint32_t)frame->args[2],&capture)||
    !dpo_sample_from_capture(&capture,&sample)||!p->runtime->observer.ops.eligible(p->runtime->observer.ops.user,&capture)||
    sample.owner.instance.entity!=(uint32_t)frame->args[3]||sample.owner.instance.session!=p->runtime->platform.epoch)return 0;
 if(!p->context_bound){
  p->owner=sample.owner;p->context=(NpsContext){GetCurrentThreadId(),sample.owner.instance.entity,p->runtime->platform.epoch,1};
  if(!nps_init(&p->scope,p->context,0x218,p->runtime->expected_return))return 0;
  ops=(NpcOps){p,npp_context,npp_ancestry};
  if(!npc_init(&p->callbacks,&p->scope,&p->runtime->observer,ops,p->route))return 0;
  p->context_bound=1; /* one captured lifetime; no automatic rebind/incarnation reuse */
 }else if(!entity_instance_same_lifetime(&p->owner.instance,&sample.owner.instance)||
          !snapshot_binding_equal(&p->owner.binding,&sample.owner.binding)){npp_retire(p);return 0;}
 if(p->admission.closed)return 0; /* capture may have reentered a close */
 return npc_outer_before(&p->callbacks,frame);
}

/* Tickets are owned by these real entry scopes, including injected providers.
 * Existing frame continuations may finish while closed; no new pickup may route. */
static inline int npp_current_sample(void* user,const DpaSample* sample)
{NativePickupPlatform* p=user;NpaTicket t={0};int r=0;
 if(!p||!npa_enter(&p->admission,&t,NPA_CALLBACK))return 0;
 __try{r=npp_current_sample_body(user,sample);}__finally{(void)npa_leave(&t);}return r;}
static inline unsigned npp_tick(void* user)
{NativePickupPlatform* p=user;NpaTicket t={0};unsigned r=DPA_FORWARD;
 if(!p||!npa_enter(&p->admission,&t,NPA_CALLBACK))return DPA_FORWARD;
 __try{r=npp_tick_body(user);}__finally{(void)npa_leave(&t);}return r;}
static inline uint64_t npp_outer_before(NativePickupPlatform* p,const NpiFrame* f)
{NpaTicket t={0};uint64_t r=0;if(!p||!npa_enter(&p->admission,&t,NPA_CALLBACK))return 0;
 __try{r=npp_outer_before_body(p,f);}__finally{(void)npa_leave(&t);}return r;}
static inline unsigned npp_inner_before(NativePickupPlatform* p,const DpPickupCallFrame* f)
{NpaTicket t={0};unsigned r=0;if(!p||!npa_enter(&p->admission,&t,NPA_CALLBACK))return 0;
 __try{r=npc_inner_before(&p->callbacks,f);}__finally{(void)npa_leave(&t);}return r;}
static inline void npp_inner_after(NativePickupPlatform* p,const DpPickupCallFrame* f,uint64_t result)
{NpaTicket t={0};if(!p||!npa_inner_matches(&p->admission,f)||!npa_enter(&p->admission,&t,NPA_CONTINUATION))return;
 __try{npc_inner_after(&p->callbacks,f,result);}__finally{(void)npa_leave(&t);}}
static inline NpsResult npp_outer_after(NativePickupPlatform* p,const NpiFrame* f)
{NpaTicket t={0};NpsResult r=NPS_REFUSED;if(!p||!npa_frame_matches(&p->admission,f)||!npa_enter(&p->admission,&t,NPA_CONTINUATION))return r;
 __try{r=npc_outer_after(&p->callbacks,f);}__finally{(void)npa_leave(&t);}return r;}
static inline void npp_outer_abandoned(NativePickupPlatform* p,const NpiFrame* f)
{NpaTicket t={0};if(!p||!npa_frame_matches(&p->admission,f)||!npa_enter(&p->admission,&t,NPA_CONTINUATION))return;
 __try{npc_outer_abandoned(&p->callbacks,f);}__finally{(void)npa_leave(&t);}}

#include "native_pickup_generation_commit.h"
#endif
