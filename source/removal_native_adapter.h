/* Private native-ABI composition. event5 entry belongs ONLY to reviewed CALL
 * 10A2697 (caller discards result); not an arbitrary A95F30 entry detour.
 * Actual caller/module/SDK setup and lifecycle ownership remain external. */
#ifndef EIF_REMOVAL_NATIVE_ADAPTER_H
#define EIF_REMOVAL_NATIVE_ADAPTER_H
#include <windows.h>
#include "extra_removal_application.h"
typedef void (*ErnFunnel)(uint32_t,uint32_t,uint32_t);
typedef int (*ErnFresh)(void*,ExtraSlotEvidence*,uint32_t*);
struct ErnRuntime;
typedef int (*ErnApplicationReturned)(void*,struct ErnRuntime*);
typedef struct ErnRuntime {
 EraScope* scope;ErnFresh capture;void* user;EraReleaseFn release;
 ErnApplicationReturned application_returned;
 __declspec(align(8)) void* funnel_original;
 __declspec(align(8)) void* application_original;
 volatile LONG inflight,uncertain;
 /* owner_thread = INSTALLER/startup transaction identity: written once by ern_sdk_prepare on the GAME_LOADED/SDK thread and read ONLY by the startup
  * predicate. effect_thread = the gameplay thread that may run owned effects: zero until the owner binds it from the actual registration context
  * (eif_owner_removal_bind_effect_thread), then written never again. A thread id is not a lifetime proof; the shared inflight/uncertain fields are. */
 unsigned owner_thread;volatile LONG effect_thread;
} ErnRuntime;
extern __declspec(thread) ErnRuntime* ern_active;
#define ERN_EFFECT_THREAD(r) ((unsigned)InterlockedCompareExchange((volatile LONG*)&(r)->effect_thread,0,0))
static inline int ern_effect_thread_current(ErnRuntime* r){unsigned t=ERN_EFFECT_THREAD(r);return t&&t==GetCurrentThreadId();}
static inline void ern_original_application(ErnRuntime* r,const EraCall* c){
 EraOriginalFn next=(EraOriginalFn)InterlockedCompareExchangePointer((PVOID volatile*)&r->application_original,NULL,NULL);
 if(next)next(c->manager,c->raw_second,c->owner,c->selector);
 else InterlockedExchange(&r->uncertain,1);
}
/* Original slot is loaded at dispatch, AFTER exact release can change a chain. */
static void ern_scoped_application(void* manager,uintptr_t raw,uint32_t owner,uint32_t selector){
 ErnRuntime* r=ern_active;EraCall invocation={0};
 if(!r)return; /* reachable only through synchronous era_apply under the TLS scope */
 invocation.manager=manager;invocation.raw_second=raw;invocation.owner=owner;invocation.selector=selector;ern_original_application(r,&invocation);
}
static inline unsigned ern_application(ErnRuntime* r,void* manager,uintptr_t raw,uint32_t owner,uint32_t selector,uint32_t caller_rva){
 EraCall invocation={manager,raw,owner,selector,caller_rva,0};ExtraSlotEvidence now={0};uint32_t held=0;unsigned result;
 if(!r)return ERA_REFUSE;
 /* Unrelated entries retain original arguments and never consume the scope. */
 if(ern_active!=r||!ern_effect_thread_current(r)||!r->scope||caller_rva!=0x9af0b9||
 manager!=r->scope->manager||owner!=r->scope->plan.owner||selector!=r->scope->plan.selector){ern_original_application(r,&invocation);return ERA_NATIVE;}
 if(InterlockedCompareExchange(&r->uncertain,0,0)||!r->capture||!r->release||
 !InterlockedCompareExchangePointer((PVOID volatile*)&r->application_original,NULL,NULL)||
 !r->capture(r->user,&now,&held))return ERA_REFUSE;
 invocation.producer_return_rva=r->scope->request.caller_return_rva;
 result=era_apply(r->scope,&invocation,GetCurrentThreadId(),&now,held,r->release,ern_scoped_application);
 /* Application return alone is not departure. The owning registration commits
  * from a fresh independent observation before the funnel chooses a survivor. */
 if(result==ERA_APPLIED&&r->application_returned&&!r->application_returned(r->user,r)){
  InterlockedExchange(&r->uncertain,1);return ERA_REFUSE;
 }
 return result;
}
/* Caller owns a resident already-prepared scope for ONE member registration.
 * Count includes the entire original funnel, hence its native survivor branch.
 * Zero after return is only this adapter's drain, not other consumers' drain. */
static inline unsigned ern_event5(ErnRuntime* r,uint32_t owner,uint32_t requested,uint32_t publish){
 ErnFunnel original;unsigned complete=0;ErnRuntime* prior;ExtraSlotEvidence fresh={0};uint32_t held=0;ExtraRemovalRequest req;ExtraRemovalPlan checked={0};
 if(!r)return ERA_REFUSE;
 original=(ErnFunnel)InterlockedCompareExchangePointer((PVOID volatile*)&r->funnel_original,NULL,NULL);
 if(!original)return ERA_REFUSE;
 if(requested!=3||publish!=1||!r->scope||owner!=r->scope->plan.owner){original(owner,requested,publish);return ERA_NATIVE;}
 if(!ern_effect_thread_current(r)||ern_active||InterlockedCompareExchange(&r->uncertain,0,0)||
 r->scope->phase!=ERA_READY)return ERA_REFUSE;
 if(!r->capture||!r->capture(r->user,&fresh,&held))return ERA_REFUSE;
 req=r->scope->request;req.thread=GetCurrentThreadId();req.held=held;
 if(extra_removal_plan(r->scope->registry,&req,&r->scope->plan.handle,&fresh,&checked)!=ERR_EXTRA||
 checked.member!=r->scope->plan.member||checked.registration!=r->scope->plan.registration||checked.selector!=r->scope->plan.selector)return ERA_REFUSE;
 if(InterlockedCompareExchange(&r->inflight,1,0)!=0)return ERA_REFUSE;
 prior=ern_active;ern_active=r;
 __try {
  original(owner,r->scope->plan.selector,publish);
  complete=r->scope->phase==ERA_APPLICATION_RETURNED&&!InterlockedCompareExchange(&r->uncertain,0,0);
 } __finally {
  if(!complete)InterlockedExchange(&r->uncertain,1);
  ern_active=prior;InterlockedExchange(&r->inflight,0);
 }
 return complete?ERA_APPLIED:ERA_REFUSE;
}
#endif
