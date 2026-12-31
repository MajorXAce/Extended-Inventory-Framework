/* Own return wrapper: actual SDK original pointer cells, MSVC SEH/finally.
 * Owner-thread/caller/fresh capture admission belongs to the platform adapter. */
#ifndef USS_NATIVE_TEMPORARY_RETURN_CALL_BOUNDARY_H
#define USS_NATIVE_TEMPORARY_RETURN_CALL_BOUNDARY_H
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "native_temporary_return_adapter.h"
#include "native_calls.h"
#include "upstream_readout.h"
typedef uint64_t (*NrwClock)(void*);
typedef struct NativeReturnCallBoundary {NativeTemporaryReturn* adapter;unsigned thread,state_calls,apply_calls;} NativeReturnCallBoundary;
static int nrw_apply(NativeReturnCallBoundary* b,void* volatile* original,void* manager,uint32_t owner,uint32_t selection,NrwClock clock,void* user)
{
 NativeTemporaryReturn* r;unsigned normal=0;
 if(!b||!(r=b->adapter)||!original||!*original||!clock||!r->prepared||r->failed||r->completed||
  b->thread!=r->departure->scope.identity.thread||!b->state_calls||b->apply_calls||!r->apply_open||selection!=r->target.selector||
  (uint64_t)(uintptr_t)manager!=r->departure->scope.identity.manager||owner!=r->departure->scope.identity.owner)return 0;
 ++b->apply_calls;
 __try {UPR_ORIG_CALL(UPR_P_RETURN_APPLY,selection,LAP_ORIG(LAP_O_RETURN_APPLY,((UssSelectWeaponFn)(*original))(manager,owner,selection)));normal=1;}
 __finally {if(!normal)(void)ntr_fail(r,b->thread);}
 if(!ntr_apply_end(r,b->thread,clock(user))){(void)ntr_fail(r,b->thread);return 0;}return 1;
}
static int nrw_state(NativeReturnCallBoundary* b,UssSelectStateFn volatile* original,void* record,uint32_t selection,uint32_t flags,NrwClock clock,void* user)
{
 NativeTemporaryReturn* r;unsigned normal=0;
 if(!b||!(r=b->adapter)||!original||!*original||!clock||!r->prepared||r->failed||r->completed||
  b->thread!=r->departure->scope.identity.thread||b->state_calls||r->state_returned||flags||selection!=r->target.selector||
  (uint64_t)(uintptr_t)record!=r->departure->scope.identity.record)return 0;
 ++b->state_calls;
 __try {UPR_ORIG_CALL(UPR_P_RETURN_STATE,selection,(*original)(record,selection,flags));normal=1;}
 __finally {if(!normal)(void)ntr_fail(r,b->thread);}
 if(!ntr_state_return(r,b->thread,clock(user))){(void)ntr_fail(r,b->thread);return 0;}return 1;
}
#endif
