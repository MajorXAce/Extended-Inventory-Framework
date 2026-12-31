/* Synchronous owner-thread request binding. No installation/activation.
 * Config is immutable while reachable; original is the SDK-managed trampoline.
 * The outer hook must establish current module/session readiness independently. */
#ifndef EIF_HISTORY_REQUEST_LIFETIME_H
#define EIF_HISTORY_REQUEST_LIFETIME_H
/* Native mode/request0 is valid; it is not a remembered weapon/entity identity.
 * All owner, provenance, serial and publication checks remain independent. */
#include <windows.h>
#include "history_request_capture.h"
typedef void (*HistoryOriginalState)(void*,uint32_t,uint32_t);
typedef struct HistoryRequestLifetime {
 unsigned thread;uint32_t owner;uint64_t session,serial;uintptr_t record,manager,action_global,returns[3];
 HistoryOriginalState original;int(*ready)(void*);void(*poison)(void*);void* user;
#ifdef EIF_SLOT_TABLE_LAST_WEAPON
 HistoryNativeWords native_main; /* observed history after this scope's main writer */
#endif
 HistoryCallbackScope scope;HistoryRequestWitness before;unsigned active,failed;int(*unavailable)(void*);
} HistoryRequestLifetime;
static inline void hrl_poison(HistoryRequestLifetime* binding)
{
 binding->failed=1;if(binding->poison)binding->poison(binding->user);
}
static inline int hrl_unavailable(const HistoryRequestLifetime* binding)
{return binding->unavailable&&binding->unavailable(binding->user);}
/* Return value reports observation only; original return type remains void.
 * Foreign threads/records forward without touching owner-thread mutable state. */
static int hrl_invoke(HistoryRequestLifetime* binding,Reader* reader,void* record,uint32_t requested,uint32_t flags,uint64_t current_epoch)
{
 HistoryCallbackIdentity identity;HistoryRequestWitness witness={0};unsigned normal=0;
 if(!binding||!binding->original)return 0;
 if(GetCurrentThreadId()!=binding->thread||(uintptr_t)record!=binding->record){binding->original(record,requested,flags);return 0;}
 if(!binding->failed&&hrl_unavailable(binding)){binding->original(record,requested,flags);return 0;}
 if(binding->failed||binding->active||!binding->ready||!binding->ready(binding->user)||current_epoch!=binding->session||requested==UINT32_MAX||binding->serial==UINT64_MAX){hrl_poison(binding);binding->original(record,requested,flags);return 0;}
 identity=(HistoryCallbackIdentity){binding->record,binding->manager,binding->owner,requested,binding->thread,binding->session,++binding->serial};
 if(!hrc_capture(reader,binding->action_global,&identity,GetCurrentThreadId(),current_epoch,&witness)){if(!hrl_unavailable(binding))hrl_poison(binding);binding->original(record,requested,flags);return 0;}
 if(hrl_unavailable(binding)){binding->original(record,requested,flags);return 0;}
 /* A fresh request scope follows successful observation; publication is separate
  * and MUST NOT be reinitialized here. Failed scopes never reach this branch. */
 memset(&binding->scope,0,sizeof(binding->scope));
 if(!binding->ready(binding->user)||!hcs_open(&binding->scope,&identity,&witness.identity,binding->returns,1)){hrl_poison(binding);binding->original(record,requested,flags);return 0;}
 binding->before=witness;binding->active=1;
 __try{binding->original(record,requested,flags);normal=1;}
 __finally{
  binding->active=0;
  if(!normal||binding->failed||binding->scope.failed||binding->scope.busy||(!hrl_unavailable(binding)&&!binding->ready(binding->user))){binding->scope.open=0;hrl_poison(binding);}
  /* Completed writes stay completed when later native work expires the
   * observation. Failed/busy writes above still fail; no receipt is reset. */
  else if(hrl_unavailable(binding))binding->scope.open=0;
  else if(binding->scope.open&&binding->scope.seen){if(!hcs_close(&binding->scope,&identity))hrl_poison(binding);}
  else binding->scope.open=0; /* Native no-op request: no callback, no substitution. */
 }
 return !binding->failed;
}
#endif
