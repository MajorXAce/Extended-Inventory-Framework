/* OFFLINE synchronous native-action scope. No SDK/native calls or slot writes.
 * Caller supplies independently validated endpoints and live owner/record identity.
 * Counters are forwarding permits, never actual native execution. */
#ifndef USS_NATIVE_ACTION_SCOPE_H
#define USS_NATIVE_ACTION_SCOPE_H
#include "owner_transition_authority.h"
typedef struct NasIdentity {unsigned thread;uint32_t owner;uint64_t session,record,manager,request_caller,apply_caller;} NasIdentity;
typedef struct NativeActionScope {
 OwnerTransitionAuthority* authority;OtaToken token;NasIdentity identity;
 unsigned open,apply_open,apply_finished,returned,failed,state_permits,apply_permits;
} NativeActionScope;
static inline int nas_identity(const NasIdentity* a,const NasIdentity* b)
{return a&&b&&a->thread==b->thread&&a->owner==b->owner&&a->session==b->session&&a->record==b->record&&a->manager==b->manager;}
static inline int nas_begin(NativeActionScope* s,OwnerTransitionAuthority* a,const NasIdentity* expected,const NasIdentity* actual,
 const OtaEndpoint* outgoing,const OtaEndpoint* temporary,uint64_t now,uint64_t timeout)
{
 OtaToken token={0};
 if(!s||!a||!expected||!actual||s->open||s->returned||s->failed||!nas_identity(expected,actual)||
  !expected->record||!expected->manager||!expected->request_caller||!expected->apply_caller||actual->request_caller!=expected->request_caller||
  !outgoing||!temporary||outgoing->kind!=OTA_EXTRA||temporary->kind!=OTA_NATIVE||temporary->selector!=5||temporary->resolved||
  outgoing->owner.entity!=expected->owner||outgoing->owner.session!=expected->session)return 0;
 if(a->serial==UINT64_MAX)return 0;
 if(!ota_prepare(a,actual->thread,outgoing,temporary,OTA_TEMPORARY,a->serial+1,now,timeout,&token))return 0;
 /* Token serial is this framework's action identity, not a native request generation. */
 if(!ota_enter(a,actual->thread,token,now,outgoing))return 0;
 s->authority=a;s->token=token;s->identity=*expected;s->open=1;s->state_permits=1;return 1;
}
static inline int nas_apply_begin_diagnostic(NativeActionScope* s,const NasIdentity* actual,uint32_t selector,const OtaEndpoint* incoming,uint64_t now,const char** stage)
{
 if(stage)*stage="SCOPE_STATE";
 if(!s||!s->open||s->apply_open||s->apply_finished||s->failed||!nas_identity(&s->identity,actual)||
  actual->apply_caller!=s->identity.apply_caller||selector!=5||!incoming||incoming->selector!=selector)return 0;
 if(!ota_resolve_incoming_diagnostic(s->authority,actual->thread,s->token,now,incoming,stage))return 0;
 s->apply_open=1;++s->apply_permits;return 1;
}
static inline int nas_apply_begin(NativeActionScope* s,const NasIdentity* actual,uint32_t selector,const OtaEndpoint* incoming,uint64_t now)
{return nas_apply_begin_diagnostic(s,actual,selector,incoming,now,NULL);}
static inline int nas_apply_end(NativeActionScope* s,const NasIdentity* actual)
{
 if(!s||!s->open||!s->apply_open||s->failed||!nas_identity(&s->identity,actual))return 0;
 s->apply_open=0;s->apply_finished=1;return 1;
}
static inline int nas_interrupt(NativeActionScope* s,unsigned thread)
{
 if(!s||!s->authority||thread!=s->identity.thread)return 0;
 if(!ota_interrupt(s->authority,thread,s->token))return 0;
 s->failed=1;s->open=s->apply_open=0;return 1;
}
static inline int nas_return(NativeActionScope* s,unsigned thread,uint64_t now)
{
 if(!s||!s->open||thread!=s->identity.thread||s->apply_open||s->failed)return 0;
 if(!s->apply_finished){(void)nas_interrupt(s,thread);return 0;}
 if(!ota_leave(s->authority,thread,s->token,now))return 0;
 s->open=0;s->returned=1;return 1;
}
static inline int nas_complete(NativeActionScope* s,unsigned thread,uint64_t now,const OtaEndpoint* fresh_outgoing,const OtaEndpoint* fresh_incoming)
{
 if(!s||!s->returned||s->open||s->apply_open||s->failed||!s->apply_finished||s->state_permits!=1||s->apply_permits!=1)return 0;
 return ota_commit(s->authority,thread,s->token,now,fresh_outgoing,fresh_incoming);
}
#endif
