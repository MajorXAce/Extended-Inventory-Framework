/* OFFLINE exact-span transaction model. No OS writes/holds itself.
 * Ops must provide dormant native-replay wrappers and truthful write status.
 * No global exclusion against unknown patchers/future threads is claimed. */
#ifndef EIF_HISTORY_PATCH_TRANSACTION_H
#define EIF_HISTORY_PATCH_TRANSACTION_H
#include "call_retarget_research.h"
enum {HPT_SITES=3,HPT_BATCHES=4,HPT_MAX=14};
typedef struct HistoryPatchSite {uintptr_t site,wrapper;unsigned length;uint8_t expected[HPT_MAX];} HistoryPatchSite;
typedef struct HistoryPatchBatch {uintptr_t owner;int status;unsigned attempted,verified;HistoryPatchSite sites[HPT_SITES];} HistoryPatchBatch;
typedef struct HistoryPatchState {volatile LONG busy;HistoryPatchBatch batches[HPT_BATCHES];} HistoryPatchState;
typedef struct HistoryPatchOps {
 void* user;int(*read)(void*,uintptr_t,uint8_t*,unsigned);
 int(*dormant_ready)(void*);int(*quiesce)(void*,uintptr_t,unsigned);int(*resume)(void*);
 int(*commit)(void*,uintptr_t,const uint8_t*,unsigned);
} HistoryPatchOps;
static int history_patch_install(HistoryPatchState* state,const HistoryPatchOps* ops,uintptr_t owner,const HistoryPatchSite sites[HPT_SITES])
{
 uint8_t replacements[HPT_SITES][HPT_MAX],actual[HPT_MAX];unsigned i,j,k,slot=HPT_BATCHES,held=0,reserved=0,changed=0,released=0;
 uintptr_t low,high;int status=HFCR_NOT_APPLIED,result;
 if(!state||!ops||!sites||!owner||!ops->read||!ops->dormant_ready||!ops->quiesce||!ops->resume||!ops->commit||InterlockedCompareExchange(&state->busy,1,0))return status;
 __try{
 low=sites[0].site;high=low;
 for(i=0;i<HPT_SITES;++i){
  const HistoryPatchSite* s=&sites[i];
  if(!s->site||!s->wrapper||s->length!=(i==0?6u:i==1?8u:14u)||s->site>UINTPTR_MAX-s->length||
   (i&&s->site<sites[i-1].site+sites[i-1].length))goto done;
  memset(replacements[i],0x90,HPT_MAX);if(!hfcr_encode(s->site,s->wrapper,replacements[i]))goto done;
  high=s->site+s->length;
 }
 if(high-low>65536)goto done; /* bounded union exclusion, not three independent hold windows */
 for(k=0;k<HPT_BATCHES;++k){
  if(!state->batches[k].owner){if(slot==HPT_BATCHES)slot=k;continue;}
  for(i=0;i<HPT_SITES;++i)for(j=0;j<HPT_SITES;++j){
   const HistoryPatchSite* old=&state->batches[k].sites[j];
   if(!old->site||!old->length||old->length>HPT_MAX||old->site>UINTPTR_MAX-old->length||
    (sites[i].site<old->site+old->length&&old->site<sites[i].site+sites[i].length))goto done;
  }
 }
 if(slot==HPT_BATCHES||!ops->dormant_ready(ops->user))goto done;
 for(i=0;i<HPT_SITES;++i)if(!ops->read(ops->user,sites[i].site,actual,sites[i].length)||memcmp(actual,sites[i].expected,sites[i].length))goto done;
 state->batches[slot].owner=owner;state->batches[slot].status=HFCR_INDETERMINATE;
 for(i=0;i<HPT_SITES;++i)state->batches[slot].sites[i]=sites[i];reserved=1;
 held=1; /* arm release before quiesce: acquisition can throw after partial holds */
 if(!ops->quiesce(ops->user,low,(unsigned)(high-low))||!ops->dormant_ready(ops->user))goto done;
 for(i=0;i<HPT_SITES;++i)if(!ops->read(ops->user,sites[i].site,actual,sites[i].length)||memcmp(actual,sites[i].expected,sites[i].length))goto done;
 for(i=0;i<HPT_SITES;++i){
  ++state->batches[slot].attempted;
  /* Mark uncertainty BEFORE callback, including an exception or partial write. */
  status=HFCR_INDETERMINATE;
  result=ops->commit(ops->user,sites[i].site,replacements[i],sites[i].length);
  if(result==HFCR_NOT_APPLIED){status=changed?HFCR_INDETERMINATE:HFCR_NOT_APPLIED;goto done;}
  changed=1;status=HFCR_INDETERMINATE;
  if(result!=HFCR_APPLIED||!ops->read(ops->user,sites[i].site,actual,sites[i].length)||memcmp(actual,replacements[i],sites[i].length))goto done;
  ++state->batches[slot].verified;
 }
 if(ops->dormant_ready(ops->user))status=HFCR_APPLIED;
 done:;
 }__finally{
  __try{
   if(held){released=(unsigned)ops->resume(ops->user);if(!released&&reserved)status=HFCR_INDETERMINATE;}
   else released=1;
   if(reserved){
    if(status==HFCR_NOT_APPLIED&&released)memset(&state->batches[slot],0,sizeof(state->batches[slot]));
    else state->batches[slot].status=status;
   }
  }__finally{InterlockedExchange(&state->busy,0);}
 }
 return status;
}
#endif
