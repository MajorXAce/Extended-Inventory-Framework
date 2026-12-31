/* Finite diagnostic journal only. The adapter owns reads and native forwarding. */
#ifndef USS_ADS_CREATION_TRACE_H
#define USS_ADS_CREATION_TRACE_H
#include <stdint.h>
#include <string.h>
enum { ACT_EVENTS=8, ACT_ORDINARY=4, ACT_SCOPED=6 };
enum { ACT_UNFINISHED,ACT_NO_TAIL_CHANGE,ACT_MATCHING_STEP,ACT_OTHER_STEP,
       ACT_OTHER_DELTA,ACT_NESTED,ACT_READ_REFUSED,ACT_CONTEXT_LOST };
typedef struct ActIdentity { uint64_t epoch,controller; uint32_t actor,member,thread; } ActIdentity;
typedef struct ActQueue {
 unsigned valid,head,tail,inspected_slot; unsigned char prefix[16];
} ActQueue;
typedef struct ActCall {
 ActIdentity identity; uint64_t caller,third,fourth; unsigned kind;
} ActCall;
typedef struct ActEvent {
 ActCall call; ActQueue before,after; uint64_t entered,returned,token;
 unsigned outcome,nested;
} ActEvent;
typedef struct ActTrace {
 ActIdentity expected; uint64_t deadline,serial; unsigned armed,busy,count;
 ActEvent events[ACT_EVENTS];
} ActTrace;
static inline int act_same(const ActIdentity* a,const ActIdentity* b)
{return a&&b&&a->epoch==b->epoch&&a->controller==b->controller&&a->actor==b->actor&&a->member==b->member&&a->thread==b->thread;}
static inline int act_identity_valid(const ActIdentity* a)
{return a&&a->epoch&&a->controller&&a->actor&&a->actor!=UINT32_MAX&&a->member&&a->member!=UINT32_MAX&&a->thread;}
static inline int act_queue_valid(const ActQueue* q)
{return q&&q->valid==1&&q->head<32&&q->tail<32&&q->inspected_slot<32;}
static inline int act_arm(ActTrace* s,const ActIdentity* id,uint64_t now,uint64_t duration)
{
 if(!s||s->armed||s->busy||s->count||!act_identity_valid(id)||!duration||duration>3000||now>UINT64_MAX-duration)return 0;
 s->expected=*id;s->deadline=now+duration;s->armed=1;return 1;
}
/* Call before any memory reads. Exhaustion/expiry stops observation, not gameplay. */
static inline int act_wants(ActTrace* s,const ActCall* call,uint64_t now)
{
 if(!s||!call||!s->armed||s->count>=ACT_EVENTS)return 0;
 if(now>=s->deadline){s->armed=0;return 0;}
 if(call->identity.thread!=s->expected.thread)return 0;
 if(s->busy){ActEvent* event=&s->events[s->count];if(event->nested<UINT32_MAX)++event->nested;return 0;}
 return act_same(&call->identity,&s->expected)&&call->caller&&
  (call->kind==ACT_ORDINARY||call->kind==ACT_SCOPED)&&
  (call->kind!=ACT_SCOPED||call->third==s->expected.member);
}
/* Adapter must have called act_wants before snapshotting; native args are copied only. */
static inline uint64_t act_begin(ActTrace* s,const ActCall* call,uint64_t now,const ActQueue* before)
{
 ActEvent* event;
 if(!act_wants(s,call,now)||s->serial==UINT64_MAX)return 0;
 event=&s->events[s->count];memset(event,0,sizeof(*event));event->call=*call;
 if(before)event->before=*before;
 event->entered=now;event->token=++s->serial;s->busy=1;return event->token;
}
/* Owning-thread tick only, after control has returned to the host. A missing
 * post callback is retained as unfinished, never retried or treated as rollback. */
static inline int act_expire(ActTrace* s,uint64_t now)
{
 if(!s||now<s->deadline||(!s->armed&&!s->busy))return 0;
 s->armed=0;
 if(s->busy&&s->count<ACT_EVENTS){
  ActEvent* event=&s->events[s->count];event->outcome=ACT_UNFINISHED;
  event->returned=0;s->busy=0;++s->count;
 }
 return 1;
}
static inline uint32_t act_u32(const unsigned char* p)
{uint32_t value;memcpy(&value,p,4);return value;}
static inline int act_finish(ActTrace* s,uint64_t token,const ActIdentity* current,uint64_t now,const ActQueue* after)
{
 ActEvent* event;unsigned delta;uint16_t type;
 if(!s||!s->busy||!token||s->count>=ACT_EVENTS)return 0;
 event=&s->events[s->count];if(event->token!=token)return 0;
 if(after)event->after=*after;event->returned=now;
 if(!act_same(current,&s->expected)||now<event->entered){event->outcome=ACT_CONTEXT_LOST;s->armed=0;}
 else if(event->nested)event->outcome=ACT_NESTED;
 else if(!act_queue_valid(&event->before)||!act_queue_valid(after)||
         event->before.inspected_slot!=event->before.tail||after->inspected_slot!=event->before.tail)event->outcome=ACT_READ_REFUSED;
 else {
  delta=(after->tail+32-event->before.tail)%32;
  if(!delta)event->outcome=ACT_NO_TAIL_CHANGE;
  else if(delta!=1)event->outcome=ACT_OTHER_DELTA;
  else {
   memcpy(&type,after->prefix,2);
   event->outcome=type==event->call.kind&&act_u32(after->prefix+4)==s->expected.actor&&
    (type!=ACT_SCOPED||act_u32(after->prefix+8)==s->expected.member)?ACT_MATCHING_STEP:ACT_OTHER_STEP;
  }
 }
 s->busy=0;++s->count;if(s->count==ACT_EVENTS||now>=s->deadline)s->armed=0;return 1;
}
#endif
