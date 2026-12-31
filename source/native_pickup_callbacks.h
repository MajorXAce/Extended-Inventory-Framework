/* Actual observer/adapter orchestration; platform supplies fresh context and
 * validated nearest ancestry. No hook install, native call, timer or bind here. */
#ifndef EIF_NATIVE_PICKUP_CALLBACKS_H
#define EIF_NATIVE_PICKUP_CALLBACKS_H
#include <windows.h>
#include "direct_pickup_observer.h"
#include "native_pickup_invocation_scope.h"
typedef struct NpcAncestry {uint64_t nearest_frame,parent_stack;} NpcAncestry;
typedef struct NpcOps {
 void* user;
 int (*context)(void*,NpsContext*); /* nonthrowing; owner-thread/session/incarnation */
 int (*ancestry)(void*,const DpPickupCallFrame*,NpcAncestry*);
} NpcOps;
typedef struct NpcCallbacks {NpsObserver* scope;DpObserver* pickup;NpcOps ops;uint64_t route;unsigned poisoned;} NpcCallbacks;
static inline int npc_init(NpcCallbacks* c,NpsObserver* scope,DpObserver* pickup,NpcOps ops,uint64_t route)
{
 if(!c||!scope||!scope->initialized||!pickup||!pickup->adapter||!ops.context||!ops.ancestry||!route)return 0;
 memset(c,0,sizeof(*c));c->scope=scope;c->pickup=pickup;c->ops=ops;c->route=route;return 1;
}
static inline int npc_context(NpcCallbacks* c,NpsContext* out)
{return c&&c->ops.context&&c->ops.context(c->ops.user,out)&&nps_context(c->scope,*out);}
static inline int npc_entered(const NpcCallbacks* c,NpsContext ctx,uint64_t token,uint32_t member)
{
 const DpTransaction* t=&c->pickup->adapter->transaction;
 return token&&t->current.entered&&t->current.token==token&&t->current.actor_entity==ctx.owner&&
  t->current.member_entity==member&&t->current.session==ctx.session;
}
/* No injected capture/clock/native callbacks during cleanup. Terminal bookkeeping
 * uses the last recorded adapter time and only the exact entered transaction. */
static inline void npc_uncertain(NpcCallbacks* c,NpsContext ctx,uint64_t serial,uint64_t token,uint32_t member)
{
 NpsRecord* p=nps_record(c->scope,serial);
 c->poisoned=1;
 if(!npc_entered(c,ctx,token,member))return;
 if(p&&(uint32_t)p->original.args[2]==member&&(uint32_t)p->original.args[3]==ctx.owner&&
    (!p->route||(p->route==c->route&&p->token==token))){p->route=c->route;p->token=token;p->stage=NPS_LOST;}
 (void)dpa_stop(c->pickup->adapter,DPA_TRANSACTION,c->pickup->adapter->transaction.last_tick);
}
static inline uint64_t npc_outer_before(NpcCallbacks* c,const NpiFrame* frame)
{NpsContext ctx;if(!npc_context(c,&ctx)||c->poisoned)return 0;return nps_open(c->scope,ctx,frame);}
/* Preflight BEFORE dpo_before can consume adapter entry. The final claim is
 * rechecked afterward. Losing evidence after entry cannot change role0 back to3. */
static __declspec(noinline) unsigned npc_inner_before(NpcCallbacks* c,const DpPickupCallFrame* frame)
{
 NpsContext ctx;NpcAncestry ancestry;uint64_t token,serial;unsigned route=0,finished=0;
 if(!frame||!npc_context(c,&ctx)||c->poisoned||c->pickup->adapter->transaction.phase!=DP_NONE)return 0;
 if(!c->ops.ancestry(c->ops.user,frame,&ancestry))return 0;
 token=c->pickup->adapter->transaction.next_token;
 serial=nps_ancestor_preflight(c->scope,ctx,ancestry.nearest_frame,ancestry.parent_stack,frame->caller_return,
  (uint32_t)frame->actor,(uint32_t)frame->member,c->route,token);
 if(!serial)return 0;
 __try {
  route=dpo_before(c->pickup,frame);
  if(route==1){
   if(c->pickup->adapter->token!=token||nps_claim_ancestor(c->scope,ctx,ancestry.nearest_frame,ancestry.parent_stack,
      frame->caller_return,(uint32_t)frame->actor,(uint32_t)frame->member,c->route,token)!=NPS_OK)
    npc_uncertain(c,ctx,serial,c->pickup->adapter->token,(uint32_t)frame->member);
  }else if(npc_entered(c,ctx,token,(uint32_t)frame->member)){
   npc_uncertain(c,ctx,serial,token,(uint32_t)frame->member);route=1;
  }
  finished=1;
 } __finally {
  if(!finished&&npc_entered(c,ctx,token,(uint32_t)frame->member))npc_uncertain(c,ctx,serial,token,(uint32_t)frame->member);
 }
 return route;
}
static inline uint64_t npc_claimed_scope(NpcCallbacks* c,NpsContext ctx,const DpPickupCallFrame* frame)
{
 NpcAncestry a;unsigned i;const DpTransaction* t=&c->pickup->adapter->transaction;
 if(!frame||frame->route!=1||!c->ops.ancestry(c->ops.user,frame,&a))return 0;
 for(i=0;i<NPS_CAPACITY;++i){const NpsRecord* p=&c->scope->records[i];
  if(p->stage==NPS_CLAIMED&&p->route==c->route&&p->token==t->current.token&&
     p->native_stack==a.parent_stack&&a.nearest_frame>=0x98&&p->original.callee_entry_stack==a.nearest_frame-0x98&&
     frame->caller_return==c->scope->assignment_return&&(uint32_t)frame->actor==ctx.owner&&
     (uint32_t)p->original.args[2]==(uint32_t)frame->member)return p->serial;
 }return 0;
}
static inline void npc_inner_after(NpcCallbacks* c,const DpPickupCallFrame* frame,uint64_t result)
{
 NpsContext ctx;uint64_t serial;
 if(!frame||frame->route!=1||!npc_context(c,&ctx)||c->poisoned)return;
 serial=npc_claimed_scope(c,ctx,frame);
 if(!serial){npc_uncertain(c,ctx,0,c->pickup->adapter->token,(uint32_t)frame->member);return;}
 dpo_after(c->pickup,frame,result);
 if(nps_attached(c->scope,ctx,serial,&c->pickup->adapter->transaction)!=NPS_OK)
  npc_uncertain(c,ctx,serial,c->pickup->adapter->token,(uint32_t)frame->member);
}
static inline NpsResult npc_outer_after(NpcCallbacks* c,const NpiFrame* frame)
{
 NpsContext ctx;NpsResult result;NpsRecord* p;
 if(!frame||!frame->scope||!npc_context(c,&ctx))return NPS_REFUSED;
 p=nps_record(c->scope,frame->scope);
 if(!p)return NPS_STALE;
 result=nps_close(c->scope,ctx,frame,&c->pickup->adapter->transaction);
 if(result==NPS_UNCERTAIN&&p->route==c->route)npc_uncertain(c,ctx,p->serial,p->token,(uint32_t)p->original.args[2]);
 return result;
}
static inline void npc_outer_abandoned(NpcCallbacks* c,const NpiFrame* frame)
{
 NpsContext ctx;NpsRecord* p=NULL;unsigned i;
 if(!frame||!npc_context(c,&ctx))return;
 if(frame->scope)p=nps_record(c->scope,frame->scope);
 else for(i=0;i<NPS_CAPACITY;++i)if(c->scope->records[i].stage==NPS_OPEN&&
  c->scope->records[i].original.callee_entry_stack==frame->callee_entry_stack){p=&c->scope->records[i];break;}
 if(p&&p->route==c->route)npc_uncertain(c,ctx,p->serial,p->token,(uint32_t)p->original.args[2]);
 (void)nps_abandon_frame(c->scope,ctx,frame);
}
#endif
