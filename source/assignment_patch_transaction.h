/* Research-only seven-byte MOV+CALL -> CALL+MOV transaction. No writes itself.
 * Separate registry from the legacy five-byte CALL experiment. */
#ifndef USS_ASSIGNMENT_PATCH_TRANSACTION_H
#define USS_ASSIGNMENT_PATCH_TRANSACTION_H
#include "call_retarget_research.h"
typedef struct AssignmentPatchEntry {uintptr_t site,owner,target;int status;} AssignmentPatchEntry;
typedef struct AssignmentPatchState {volatile LONG busy;AssignmentPatchEntry entries[16];} AssignmentPatchState;
typedef struct AssignmentPatchOps {
 void* user;
 int (*read)(void*,uintptr_t,uint8_t[7]);
 int (*quiesce)(void*,uintptr_t,unsigned);
 void (*resume)(void*);
 int (*commit)(void*,uintptr_t,const uint8_t[7]);
} AssignmentPatchOps;
static int assignment_original_target(uintptr_t site,const uint8_t bytes[7],uintptr_t* target)
{
 if(site>UINTPTR_MAX-7 || bytes[0]!=0x8b || bytes[1]!=0xcb)return 0;
 return hfcr_target(site+2,bytes+2,target);
}
static int assignment_encode(uintptr_t site,uintptr_t wrapper,uint8_t out[7])
{
 if(site>UINTPTR_MAX-7 || !hfcr_encode(site,wrapper,out))return 0;
 out[5]=0x8b;out[6]=0xd9;return 1;
}
static int assignment_retarget(AssignmentPatchState* state,const AssignmentPatchOps* ops,
    uintptr_t owner,uintptr_t site,uintptr_t expected_target,uintptr_t wrapper,uintptr_t* original_out)
{
    uint8_t before[7],again[7],replacement[7];uintptr_t target=0,previous_original=0;unsigned i,slot=16;
    int status=HFCR_NOT_APPLIED,frozen=0;
    if(!state || !ops || !ops->read || !ops->quiesce || !ops->resume || !ops->commit ||
       !owner || !site || !expected_target || !wrapper || !original_out || site>UINTPTR_MAX-7 ||
       !assignment_encode(site,wrapper,replacement) || InterlockedCompareExchange(&state->busy,1,0))return status;
    /* A single shared registry is the prototype boundary, NOT global overlap ownership.
     * Existing SDK hooks/raw writes do not participate until explicitly integrated. */
    __try {
    for(i=0;i<16;++i){
        if(!state->entries[i].owner){if(slot==16)slot=i;continue;}
        if(!state->entries[i].site || state->entries[i].site>UINTPTR_MAX-7)goto done;
        if(site<state->entries[i].site+7 && state->entries[i].site<site+7)goto done;
    }
    if(slot==16 || !ops->read(ops->user,site,before) || !assignment_original_target(site,before,&target) || target!=expected_target)goto done;
    /* Acquisition may raise after taking only some holds. Arm cleanup first. */
    frozen=1;
    if(!ops->quiesce(ops->user,site,7))goto done;
    if(!ops->read(ops->user,site,again) || memcmp(before,again,7))goto done;
    /* Reserve an indeterminate record BEFORE the only mutating callback: if it
     * raises after changing bytes, ownership/target survive exception propagation. */
    previous_original=*original_out;
    state->entries[slot]=(AssignmentPatchEntry){site,owner,wrapper,HFCR_INDETERMINATE};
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
