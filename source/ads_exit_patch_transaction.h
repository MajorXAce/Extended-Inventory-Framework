/* Offline single-span publication contract; callbacks own platform operations.
 * One attempt per state. Retain bindings/relays after possible exposure or uncertain cleanup. */
#ifndef EIF_ADS_EXIT_PATCH_TRANSACTION_H
#define EIF_ADS_EXIT_PATCH_TRANSACTION_H
#include "call_retarget_research.h"
typedef struct AepOps {
 void* user;int(*read)(void*,uintptr_t,uint8_t*,unsigned);
 int(*ready)(void*);int(*hold)(void*,uintptr_t,unsigned);int(*resume)(void*);
 int(*commit)(void*,uintptr_t,const uint8_t*,unsigned);
} AepOps;
typedef struct AepState {
 volatile LONG claimed;uintptr_t owner,site,target;int status;
 unsigned held,commit_entered,verified,released;
} AepState;
static int aep_install(AepState* state,const AepOps* ops,uintptr_t owner,uintptr_t site,uintptr_t target)
{
 static const uint8_t expected[5]={0x8b,0x42,0x1c,0x85,0xc0};
 uint8_t replacement[5],actual[5];int result;
 if(!state||!ops||!owner||!site||!target||!ops->read||!ops->ready||!ops->hold||!ops->resume||!ops->commit||
    !hfcr_encode(site,target,replacement)||InterlockedCompareExchange(&state->claimed,1,0))return HFCR_NOT_APPLIED;
 state->owner=owner;state->site=site;state->target=target;state->status=HFCR_NOT_APPLIED;
 __try {
  if(!ops->ready(ops->user)||!ops->read(ops->user,site,actual,5)||memcmp(actual,expected,5))goto done;
  state->held=1; /* cleanup is required even if acquisition raises after taking some holds */
  if(!ops->hold(ops->user,site,5)||!ops->ready(ops->user))goto done;
  if(!ops->read(ops->user,site,actual,5)||memcmp(actual,expected,5))goto done;
  state->commit_entered=1;state->status=HFCR_INDETERMINATE;
  result=ops->commit(ops->user,site,replacement,5);
  if(result==HFCR_NOT_APPLIED){state->status=HFCR_NOT_APPLIED;goto done;}
  if(result!=HFCR_APPLIED||!ops->read(ops->user,site,actual,5)||memcmp(actual,replacement,5))goto done;
  state->verified=1;
  if(ops->ready(ops->user))state->status=HFCR_APPLIED;
 done:;
 } __finally {
  if(state->held){
   /* An exception during resume must not leave a misleading APPLIED/NOT_APPLIED receipt. */
   result=state->status;state->status=HFCR_INDETERMINATE;
   if(ops->resume(ops->user)){state->released=1;state->status=result;}
  }
 }
 return state->status;
}
#endif
