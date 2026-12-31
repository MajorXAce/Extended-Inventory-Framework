/* Offline single-span publication contract; callbacks own platform operations.
 * One attempt per state. Retain bindings/relays after possible exposure or uncertain cleanup. */
#ifndef EIF_NATIVE_SELECTED_PATCH_TRANSACTION_H
#define EIF_NATIVE_SELECTED_PATCH_TRANSACTION_H
#include "call_retarget_research.h"
typedef struct NspOps {
 void* user;int(*read)(void*,uintptr_t,uint8_t*,unsigned);
 int(*ready)(void*);int(*hold)(void*,uintptr_t,unsigned);int(*resume)(void*);
 int(*commit)(void*,uintptr_t,const uint8_t*,unsigned);
} NspOps;
typedef struct NspState {
 volatile LONG claimed;uintptr_t owner,site,target;int status;
 unsigned held,commit_entered,verified,released;
 const char* check;
} NspState;
static int nsp_install(NspState* state,const NspOps* ops,uintptr_t owner,uintptr_t site,uintptr_t target)
{
 static const uint8_t expected[9]={0x41,0x8b,0x44,0xd0,0x1c,0x85,0xc0,0x75,0x05};
 uint8_t replacement[9],actual[9];int result;
 if(!state||!ops||!owner||!site||!target||!ops->read||!ops->ready||!ops->hold||!ops->resume||!ops->commit||
    !hfcr_encode(site,target,replacement)||InterlockedCompareExchange(&state->claimed,1,0))return HFCR_NOT_APPLIED;
 replacement[5]=0x70;replacement[6]=0x99;replacement[7]=0x75;replacement[8]=0x05; /* JO collector; JNE original native switch. */
 state->owner=owner;state->site=site;state->target=target;state->status=HFCR_NOT_APPLIED;
 __try {
  state->check="ready_before_pause";
  if(!ops->ready(ops->user))goto done;
  state->check="original_before_pause";
  if(!ops->read(ops->user,site,actual,9)||memcmp(actual,expected,9))goto done;
  state->check="pause_and_witness";
  state->held=1; /* cleanup is required even if acquisition raises after taking some holds */
  if(!ops->hold(ops->user,site,9))goto done;
  state->check="ready_under_pause";
  if(!ops->ready(ops->user))goto done;
  state->check="original_under_pause";
  if(!ops->read(ops->user,site,actual,9)||memcmp(actual,expected,9))goto done;
  state->commit_entered=1;state->status=HFCR_INDETERMINATE;
  state->check="commit";
  result=ops->commit(ops->user,site,replacement,9);
  if(result==HFCR_NOT_APPLIED){state->status=HFCR_NOT_APPLIED;goto done;}
  if(result!=HFCR_APPLIED)goto done;
  state->check="verify_patch";
  if(!ops->read(ops->user,site,actual,9)||memcmp(actual,replacement,9))goto done;
  state->verified=1;
  state->check="ready_after_commit";
  if(ops->ready(ops->user)){
   state->check="release";
   state->status=HFCR_APPLIED;
  }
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
