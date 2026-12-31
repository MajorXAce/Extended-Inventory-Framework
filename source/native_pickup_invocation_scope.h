/* Correlated native-return evidence only. No native call, timer, queue,
 * inventory mutation, allocation or binding. Platform proves gateway/frame ABI. */
#ifndef EIF_NATIVE_PICKUP_INVOCATION_SCOPE_H
#define EIF_NATIVE_PICKUP_INVOCATION_SCOPE_H
#include <string.h>
#include "native_pickup_invocation_bridge.h"
#include "direct_pickup_transaction.h"
enum {NPS_CAPACITY=8}; /* bounded observer fixture, NOT slot capacity */
typedef struct NpsContext {unsigned thread;uint32_t owner;uint64_t session,incarnation;} NpsContext;
typedef enum NpsStage {NPS_FREE=0,NPS_OPEN,NPS_CLAIMED,NPS_VERIFIED,NPS_COMPLETE,NPS_LOST} NpsStage;
typedef enum NpsResult {NPS_REFUSED=0,NPS_OK,NPS_UNCLAIMED,NPS_STALE,NPS_DUPLICATE,NPS_UNCERTAIN} NpsResult;
typedef struct NpsRecord {
 NpiFrame original;uint64_t serial,native_stack,route,token;NpsStage stage;
} NpsRecord;
typedef struct NpsCompletion {NpsContext context;uint64_t invocation,route,token;uint32_t member;unsigned full_native_returned;} NpsCompletion;
typedef struct NpsObserver {
 NpsContext context;uint64_t next_serial,frame_delta,assignment_return;
 NpsRecord records[NPS_CAPACITY];unsigned initialized,abandoned;
} NpsObserver;
/* Valid ONLY for the original pointer passed by dp_pickup_bridge to its own
 * before/after callback, not a copied C frame. Frame at wrapperRSP+90h;
 * parent native RSP is wrapperRSP+F0h. Own-executable ABI fixture proves it. */
static inline uint64_t nps_owned_assignment_parent(const DpPickupCallFrame* frame)
{return frame&&(uintptr_t)frame<=UINTPTR_MAX-0x60?(uint64_t)(uintptr_t)frame+0x60:0;}
static inline int nps_context(const NpsObserver* o,NpsContext c)
{return o&&o->initialized&&o->context.thread==c.thread&&o->context.owner==c.owner&&o->context.session==c.session&&o->context.incarnation==c.incarnation;}
static inline int nps_init(NpsObserver* o,NpsContext c,uint64_t frame_delta,uint64_t assignment_return)
{
 if(!o||o->initialized||!c.thread||!c.owner||c.owner==UINT32_MAX||!c.session||!c.incarnation||!frame_delta||!assignment_return)return 0;
 memset(o,0,sizeof(*o));o->context=c;o->frame_delta=frame_delta;o->assignment_return=assignment_return;o->next_serial=1;o->initialized=1;return 1;
}
static inline NpsRecord* nps_record(NpsObserver* o,uint64_t serial)
{unsigned i;for(i=0;i<NPS_CAPACITY;++i)if(o->records[i].stage!=NPS_FREE&&o->records[i].serial==serial)return &o->records[i];return NULL;}
/* Called by the genuine outer wrapper BEFORE the original. Zero means no
 * tracked observation; it NEVER means skip the native interaction. */
static inline uint64_t nps_open(NpsObserver* o,NpsContext c,const NpiFrame* f)
{
 unsigned i;NpsRecord* free_record=NULL;
 if(!nps_context(o,c)||!f||f->scope||!f->caller_return||
    (uint32_t)f->args[3]!=c.owner||!(uint32_t)f->args[2]||(uint32_t)f->args[2]==UINT32_MAX||
    !f->callee_entry_stack||f->callee_entry_stack<=o->frame_delta||
    (f->callee_entry_stack&15)!=8||(f->caller_stack&15)||
    f->caller_stack<f->callee_entry_stack||f->caller_stack-f->callee_entry_stack!=0xf8)return 0;
 for(i=0;i<NPS_CAPACITY;++i){
  NpsRecord* p=&o->records[i];
  if((p->stage==NPS_OPEN||p->stage==NPS_CLAIMED||p->stage==NPS_VERIFIED)&&p->original.callee_entry_stack==f->callee_entry_stack){
   ++o->abandoned;
   /* A reused frame cannot complete the old invocation. Preserve uncertain
    * owned effects; an unclaimed observation owns no effect to retain. */
   p->stage=p->token?NPS_LOST:NPS_FREE;
  }
  if(p->stage==NPS_FREE&&!free_record)free_record=p;
 }
 if(!free_record||o->next_serial==UINT64_MAX)return 0;
 *free_record=(NpsRecord){0};free_record->original=*f;free_record->serial=o->next_serial++;
 free_record->native_stack=f->callee_entry_stack-o->frame_delta;free_record->stage=NPS_OPEN;return free_record->serial;
}
/* parent_stack must come from the OWNED inner CALL frame layout. The pinned
 * original native prologue/gateway must establish frame_delta. No latest-ID fallback. */
static inline uint64_t nps_assignment_scope(NpsObserver* o,NpsContext c,uint64_t parent_stack,uint64_t caller,uint32_t actor,uint32_t member)
{
 unsigned i;if(!nps_context(o,c)||caller!=o->assignment_return||actor!=c.owner)return 0;
 for(i=0;i<NPS_CAPACITY;++i){NpsRecord* p=&o->records[i];
  if(p->stage==NPS_OPEN&&p->native_stack==parent_stack&&(uint32_t)p->original.args[2]==member&&(uint32_t)p->original.args[3]==actor)return p->serial;
 }return 0;
}
static inline NpsResult nps_claim(NpsObserver* o,NpsContext c,uint64_t serial,uint64_t parent_stack,uint32_t member,uint64_t route,uint64_t token)
{
 NpsRecord* p;unsigned i;
 if(!nps_context(o,c)||!serial||!route||!token||token==UINT64_MAX)return NPS_REFUSED;
 p=nps_record(o,serial);if(!p||p->stage!=NPS_OPEN||p->native_stack!=parent_stack||(uint32_t)p->original.args[2]!=member)return NPS_REFUSED;
 for(i=0;i<NPS_CAPACITY;++i){NpsRecord* q=&o->records[i];if(q->token&&q->stage!=NPS_FREE&&
  ((q->route==route&&q->token==token)||(uint32_t)q->original.args[2]==member))return NPS_REFUSED;}
 p->route=route;p->token=token;p->stage=NPS_CLAIMED;return NPS_OK;
}
/* Platform must supply the NEAREST wrapper frame from validated unwind ancestry
 * and the actual parent stack from the owned inner callback. Never scan for a
 * convenient outer record or substitute the predicted native-entry delta. */
static inline uint64_t nps_ancestor_preflight(const NpsObserver* o,NpsContext c,uint64_t nearest_frame,
 uint64_t parent_stack,uint64_t caller,uint32_t actor,uint32_t member,uint64_t route,uint64_t token)
{
 unsigned i;uint64_t serial=0;
 if(!nps_context(o,c)||caller!=o->assignment_return||actor!=c.owner||!route||!token||token==UINT64_MAX||
    nearest_frame<0x98||(nearest_frame&15)||(parent_stack&15)||!parent_stack||parent_stack>=nearest_frame-0x98)return 0;
 for(i=0;i<NPS_CAPACITY;++i){const NpsRecord* p=&o->records[i];
  if(p->token&&p->stage!=NPS_FREE&&((p->route==route&&p->token==token)||(uint32_t)p->original.args[2]==member))return 0;
  if(p->stage==NPS_OPEN&&p->original.callee_entry_stack==nearest_frame-0x98&&
     (uint32_t)p->original.args[2]==member&&(uint32_t)p->original.args[3]==actor)serial=p->serial;
 }
 return serial;
}
static inline NpsResult nps_claim_ancestor(NpsObserver* o,NpsContext c,uint64_t nearest_frame,
 uint64_t parent_stack,uint64_t caller,uint32_t actor,uint32_t member,uint64_t route,uint64_t token)
{
 uint64_t serial=nps_ancestor_preflight(o,c,nearest_frame,parent_stack,caller,actor,member,route,token);
 NpsRecord* p;uint64_t prior;NpsResult result;
 if(!serial)return NPS_REFUSED;p=nps_record(o,serial);prior=p->native_stack;p->native_stack=parent_stack;
 result=nps_claim(o,c,serial,parent_stack,member,route,token);
 if(result!=NPS_OK)p->native_stack=prior;
 return result;
}
static inline int nps_verified_transaction(const NpsObserver* o,const NpsRecord* p,const DpTransaction* t)
{
 return t&&t->phase==DP_PENDING_SETTLE&&t->current.token==p->token&&
  t->current.session==o->context.session&&t->current.actor_entity==o->context.owner&&
  t->current.member_entity==(uint32_t)p->original.args[2]&&t->current.parent_seen==o->context.owner&&
  t->current.entered&&t->current.returned&&t->current.verified;
}
static inline NpsResult nps_attached(NpsObserver* o,NpsContext c,uint64_t serial,const DpTransaction* t)
{
 NpsRecord* p;if(!nps_context(o,c))return NPS_REFUSED;p=nps_record(o,serial);
 if(!p)return NPS_STALE;if(p->stage==NPS_VERIFIED)return NPS_DUPLICATE;
 if(p->stage!=NPS_CLAIMED||!nps_verified_transaction(o,p,t))return NPS_REFUSED;
 p->stage=NPS_VERIFIED;return NPS_OK;
}
/* Only the outer POST observer can call close after ORIGINAL returned. A
 * verified inner attach alone is not full pickup completion. */
static inline NpsResult nps_close(NpsObserver* o,NpsContext c,const NpiFrame* after,const DpTransaction* t)
{
 NpsRecord* p;if(!nps_context(o,c)||!after||!after->scope)return NPS_REFUSED;
 p=nps_record(o,after->scope);if(!p)return NPS_STALE;
 if(p->stage==NPS_LOST)return NPS_UNCERTAIN;
 if(p->stage==NPS_COMPLETE)return NPS_DUPLICATE;
 if(p->original.caller_return!=after->caller_return||p->original.caller_stack!=after->caller_stack||
    p->original.callee_entry_stack!=after->callee_entry_stack||memcmp(p->original.args,after->args,sizeof(after->args))){p->stage=NPS_LOST;return NPS_UNCERTAIN;}
 if(p->stage==NPS_OPEN){p->stage=NPS_FREE;return NPS_UNCLAIMED;}
 if(p->stage!=NPS_VERIFIED||!nps_verified_transaction(o,p,t)){p->stage=NPS_LOST;return NPS_UNCERTAIN;}
 p->stage=NPS_COMPLETE;return NPS_OK;
}
/* Structured cleanup identifies this original outer frame, including before()
 * abandonment before its returned scope was stored. Never rolls back native
 * effects; the runtime must retire the matching adapter separately. */
static inline NpsResult nps_abandon_frame(NpsObserver* o,NpsContext c,const NpiFrame* frame)
{
 unsigned i;
 if(!nps_context(o,c)||!frame)return NPS_REFUSED;
 for(i=0;i<NPS_CAPACITY;++i){NpsRecord* p=&o->records[i];
  if(p->stage!=NPS_FREE&&(frame->scope||p->stage==NPS_OPEN)&&p->original.callee_entry_stack==frame->callee_entry_stack&&
     p->original.caller_stack==frame->caller_stack&&p->original.caller_return==frame->caller_return&&
     !memcmp(p->original.args,frame->args,sizeof(frame->args))&&(!frame->scope||frame->scope==p->serial)){
   if(p->stage==NPS_LOST)return NPS_UNCERTAIN;
   if(p->token){p->stage=NPS_LOST;return NPS_UNCERTAIN;}
   p->stage=NPS_FREE;return NPS_UNCLAIMED;
  }
 }
 return NPS_STALE;
}
/* One-shot native-completion evidence. Receiver STILL owes fresh member/owner/
 * parent/membership proof before binding/activation. No settled bit is edited. */
static inline NpsResult nps_take(NpsObserver* o,NpsContext c,uint64_t serial,uint64_t route,const DpTransaction* t,NpsCompletion* output)
{
 NpsRecord* p;NpsCompletion result;
 if(!nps_context(o,c)||!output)return NPS_REFUSED;p=nps_record(o,serial);if(!p)return NPS_STALE;
 if(p->stage==NPS_LOST)return NPS_UNCERTAIN;
 if(p->stage!=NPS_COMPLETE||p->route!=route||!nps_verified_transaction(o,p,t))return NPS_REFUSED;
 result=(NpsCompletion){c,p->serial,p->route,p->token,(uint32_t)p->original.args[2],1};
 p->stage=NPS_FREE;*output=result;return NPS_OK;
}
#endif
