/* OFFLINE RESEARCH ONLY. Not included by HellForge, not a public SDK API.
 * Separates the retarget transaction from the UNIMPLEMENTED general process-quiescence
 * provider. No threads, code pages or allocations are touched by this core. */
#ifndef HF_CALL_RETARGET_RESEARCH_H
#define HF_CALL_RETARGET_RESEARCH_H
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <limits.h>
enum HfCallResearchStatus { HFCR_NOT_APPLIED=0,HFCR_APPLIED=1,HFCR_INDETERMINATE=2 };
typedef struct HfCallResearchEntry {uintptr_t site,owner,target;int status;} HfCallResearchEntry;
typedef struct HfCallResearchState {volatile LONG busy;HfCallResearchEntry entries[16];} HfCallResearchState;
typedef struct HfCallResearchOps {
    void* user;
    int (*read)(void*,uintptr_t,uint8_t[5]);
    /* Must account for all possible callers, refuse RIP in WHOLE instruction,
     * resume must accept partial/empty acquisition after false or exception.
     * This core cannot certify caller coverage. */
    int (*quiesce)(void*,uintptr_t,unsigned);
    /* Idempotent cleanup of this operation's acquired holds, including partial acquisition. */
    void (*resume)(void*);
    /* NOT_APPLIED promises no mutation. Any post-write doubt => INDETERMINATE.
     * Protection/cache/readback handling is provider responsibility. */
    int (*commit)(void*,uintptr_t,const uint8_t[5]);
} HfCallResearchOps;
static int hfcr_target(uintptr_t site,const uint8_t bytes[5],uintptr_t* out)
{
    int32_t delta;uintptr_t next,magnitude;
    if(site>UINTPTR_MAX-5 || bytes[0]!=0xe8)return 0;
    next=site+5;memcpy(&delta,bytes+1,4);
    if(delta>=0){if((uintptr_t)delta>UINTPTR_MAX-next)return 0;*out=next+(uintptr_t)delta;}
    else{magnitude=(uintptr_t)(-(int64_t)delta);if(magnitude>next)return 0;*out=next-magnitude;}
    return 1;
}
static int hfcr_encode(uintptr_t site,uintptr_t target,uint8_t bytes[5])
{
    uintptr_t next,diff;uint32_t delta;
    if(site>UINTPTR_MAX-5)return 0;next=site+5;
    if(target>=next){diff=target-next;if(diff>INT32_MAX)return 0;delta=(uint32_t)diff;}
    else{diff=next-target;if(diff>UINT64_C(2147483648))return 0;delta=(uint32_t)(0u-(uint32_t)diff);}
    bytes[0]=0xe8;memcpy(bytes+1,&delta,4);return 1;
}
static int hfcr_retarget(HfCallResearchState* state,const HfCallResearchOps* ops,
    uintptr_t owner,uintptr_t site,uintptr_t expected_target,uintptr_t wrapper,uintptr_t* original_out)
{
    uint8_t before[5],again[5],replacement[5];uintptr_t target=0,previous_original=0;unsigned i,slot=16;
    int status=HFCR_NOT_APPLIED,frozen=0;
    if(!state || !ops || !ops->read || !ops->quiesce || !ops->resume || !ops->commit ||
       !owner || !site || !expected_target || !wrapper || !original_out || site>UINTPTR_MAX-5 ||
       !hfcr_encode(site,wrapper,replacement) || InterlockedCompareExchange(&state->busy,1,0))return status;
    /* A single shared registry is the prototype boundary, NOT global overlap ownership.
     * Existing SDK hooks/raw writes do not participate until explicitly integrated. */
    __try {
    for(i=0;i<16;++i){
        if(!state->entries[i].owner){if(slot==16)slot=i;continue;}
        if(site<state->entries[i].site+5 && state->entries[i].site<site+5)goto done;
    }
    if(slot==16 || !ops->read(ops->user,site,before) || !hfcr_target(site,before,&target) || target!=expected_target)goto done;
    /* Acquisition may raise after taking only some holds. Arm cleanup first. */
    frozen=1;
    if(!ops->quiesce(ops->user,site,5))goto done;
    if(!ops->read(ops->user,site,again) || memcmp(before,again,5))goto done;
    /* Reserve an indeterminate record BEFORE the only mutating callback: if it
     * raises after changing bytes, ownership/target survive exception propagation. */
    previous_original=*original_out;
    state->entries[slot]=(HfCallResearchEntry){site,owner,wrapper,HFCR_INDETERMINATE};
    *original_out=target;
    status=ops->commit(ops->user,site,replacement);
    if(status!=HFCR_NOT_APPLIED && status!=HFCR_APPLIED)status=HFCR_INDETERMINATE;
    if(status==HFCR_NOT_APPLIED){memset(&state->entries[slot],0,sizeof(state->entries[slot]));*original_out=previous_original;}
    else state->entries[slot].status=status;
done: ;
    } __finally {
        __try {if(frozen)ops->resume(ops->user);}
        __finally {InterlockedExchange(&state->busy,0);}
    }
    return status;
}
#endif
