/* MSVC native-call boundary. Call only after adapter admission on owner thread.
 * Original pointer cells are SDK-owned/live; never cache across observations.
 * Exceptions propagate after software invalidation; native effects are not undone. */
#ifndef USS_NATIVE_ACTION_CALL_BOUNDARY_H
#define USS_NATIVE_ACTION_CALL_BOUNDARY_H
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "native_action_adapter.h"
#include "native_calls.h"
#include "upstream_readout.h"
typedef uint64_t (*NawClock)(void*);
typedef struct NativeActionCallBoundary {NativeActionAdapter* adapter;unsigned thread,state_calls,apply_calls;} NativeActionCallBoundary;
static int naw_apply(NativeActionCallBoundary* b,void* volatile* original,void* manager,uint32_t owner,uint32_t selection)
{
 unsigned normal=0;NativeActionAdapter* a;
 if(!b||!(a=b->adapter)||!original||!*original||b->thread!=a->scope.identity.thread||!a->prepared||a->failed||a->completed||
  !b->state_calls||b->apply_calls||!a->scope.open||!a->scope.apply_open||selection!=5||
  (uint64_t)(uintptr_t)manager!=a->scope.identity.manager||owner!=a->scope.identity.owner)return 0;
 ++b->apply_calls;
 __try {UPR_ORIG_CALL(UPR_P_ARM_APPLY,selection,LAP_ORIG(LAP_O_ARM_APPLY,((UssSelectWeaponFn)(*original))(manager,owner,selection)));normal=1;}
 __finally {if(!normal)(void)naa_fail(a,b->thread);}
 if(!naa_apply_end(a,&a->scope.identity)){(void)naa_fail(a,b->thread);return 0;}return 1;
}
static int naw_state(NativeActionCallBoundary* b,UssSelectStateFn volatile* original,void* record,uint32_t selection,uint32_t flags,NawClock clock,void* user)
{
 unsigned normal=0;NativeActionAdapter* a;
 if(!b||!(a=b->adapter)||!original||!*original||!clock||b->thread!=a->scope.identity.thread||!a->prepared||a->failed||a->completed||
  b->state_calls||!a->scope.open||selection!=5||(uint64_t)(uintptr_t)record!=a->scope.identity.record)return 0;
 ++b->state_calls; LAP_STATE_DECL(a,selection,flags)
 __try {UPR_ORIG_CALL(UPR_P_ARM_STATE,selection,(*original)(record,selection,flags));normal=1;}
 __finally {LAP_STATE_ABNORMAL_IF(!normal) if(!normal)(void)naa_fail(a,b->thread);}
 PSN_RETURN_STATE(a,record,selection,b->thread,LAP_CLOCK(clock,user))
}
#endif
