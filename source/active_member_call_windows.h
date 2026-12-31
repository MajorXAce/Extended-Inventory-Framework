/* Dormant Windows call helper; no patch, arming or native invocation.
 * Platform owns immutable context/slot lifetime and enables only after reviewed install.
 * Disable/drain before changing context; a shared busy flag does not publish context safely. */
#ifndef USS_ACTIVE_MEMBER_CALL_WINDOWS_H
#define USS_ACTIVE_MEMBER_CALL_WINDOWS_H
#include <windows.h>
#include <stddef.h>
#include "active_member_call_context.h"
#include "active_member_call_pair.h"
#ifdef EIF_SLOT_TABLE_AIM_SHADOW
void stg_aim_request_shadow(const ActiveMemberInput* input,uint32_t native_member,uint64_t legacy);
#endif
_Static_assert(sizeof(ActiveCallCapture)==72,"capture size");
_Static_assert(offsetof(ActiveCallCapture,original_rcx)==0 && offsetof(ActiveCallCapture,rows)==8 &&
    offsetof(ActiveCallCapture,index6)==16 && offsetof(ActiveCallCapture,manager)==24 &&
    offsetof(ActiveCallCapture,action_manager)==32 && offsetof(ActiveCallCapture,request)==40 &&
    offsetof(ActiveCallCapture,rbp)==48 && offsetof(ActiveCallCapture,consumer_rsp)==56 &&
    offsetof(ActiveCallCapture,return_address)==64,"capture offsets");
typedef struct ActiveCallWindows {
    ActiveMemberSdk context;
    volatile LONG enabled,busy,retired;
    uint64_t bound_epoch,bound_registration;
    uint32_t bound_owner,bound_member;
    ActiveCallPair pair;
    HfApi pair_api;
    size_t pair_api_bytes;
} ActiveCallWindows;
static inline int active_call_pair_source_current(const ActiveCallWindows* r)
{
    const HfApi* api=r->context.scope.api;
    return api && r->pair_api_bytes && r->pair_api.size==api->size &&
        !memcmp(&r->pair_api,api,r->pair_api_bytes);
}
/* Caller must hold busy, or own disabled/unpublished storage. Context and borrowed
 * slot/epoch storage must remain alive until disable reports drained. */
static inline int active_call_lifetime_matches(const ActiveCallWindows* r)
{
 const ExtraSlotState* slot=r->context.slot;
 return r->bound_epoch&&r->bound_registration&&r->context.scope.epoch&&
  *r->context.scope.epoch==r->bound_epoch&&slot&&slot->phase==EXTRA_BOUND&&slot->active<=1&&
  slot->registration==r->bound_registration&&slot->evidence.owner.instance.session==r->bound_epoch&&
  slot->evidence.owner.binding.owner==r->bound_owner&&slot->evidence.member.entity==r->bound_member;
}
/* False/zero tells the assembly wrapper to call its native target with original ECX.
 * Exceptions propagate; finally releases the guard instead of leaving future calls stuck. */
static inline uint64_t active_call_windows_resolve(ActiveCallWindows* runtime,const ActiveCallCapture* capture)
{
    uint64_t result=0;ULONG_PTR low=0,high=0;ActiveCallBounds bounds={0};
    ActiveMemberFrame frame={0};ActiveMemberRead frame_reads={0};ActiveCallMember pinned={0};ActiveSdkBudget receipt={0};uint32_t member=0;
    if(!runtime || !capture || (uint32_t)capture->original_rcx ||
       InterlockedCompareExchange(&runtime->retired,0,0) ||
       !InterlockedCompareExchange(&runtime->enabled,0,0) ||
       InterlockedCompareExchange(&runtime->busy,1,0)){
#ifdef EIF_SLOT_TABLE_AIM_SHADOW
        stg_aim_request_shadow(NULL,capture?(uint32_t)capture->original_rcx:0,0);
#endif
        return 0;
    }
    __try {
        const unsigned thread=GetCurrentThreadId();
        if(!InterlockedCompareExchange(&runtime->retired,0,0)&&InterlockedCompareExchange(&runtime->enabled,0,0)&&
           thread==runtime->context.scope.thread){
            ActiveMemberSdk context=runtime->context;
            if(runtime->pair.registry){
                if(!context.scope.epoch || *context.scope.epoch!=runtime->bound_epoch ||
                   !active_call_pair_source_current(runtime))__leave;
                /* R569: native CALL frame below selects one current member.
                 * Its own full lifetime is checked before and after capture;
                 * another independently departed registration is not authority. */
            }else if(!active_call_lifetime_matches(runtime))__leave;
            GetCurrentThreadStackLimits(&low,&high);
            bounds=(ActiveCallBounds){context.scope.game,(uint64_t)low,(uint64_t)high};
            frame_reads=(ActiveMemberRead){constructor_sdk_read,&context.scope,0,0,0};
            if(!active_call_frame_for_selector(&frame_reads,capture,&bounds,
               runtime->pair.registry?0:EIF163_EXTRA_SELECTOR,&frame))__leave;
            if(runtime->pair.registry){
                if(!active_pair_selected(&runtime->pair,thread,runtime->bound_epoch,frame.member.selector,&pinned))__leave;
                context.slot=pinned.state;
            }
            if(active_member_sdk_resolve(&context,&frame,&member,&receipt) &&
               (!runtime->pair.registry || (InterlockedCompareExchange(&runtime->enabled,0,0) &&
                 !InterlockedCompareExchange(&runtime->retired,0,0) && *context.scope.epoch==runtime->bound_epoch &&
                 active_call_pair_source_current(runtime) &&
                 active_pair_member(&runtime->pair,&pinned,thread,runtime->bound_epoch,frame.member.selector))))
            {
#ifdef EIF_SLOT_TABLE_A_LOCAL
                if(runtime->pair.registry){
                    InventoryMemberResult closing={0};
                    if(ct_local_selected(runtime->pair.registry,frame.member.selector,&pinned.handle,1,&closing)!=IMR_MEMBER||
                       closing.member!=member||closing.member_registration!=pinned.registration)__leave;
                }
#endif
                result=UINT64_C(0x8000000000000000)|member;
            }
        }
    } __finally {
#ifdef EIF_SLOT_TABLE_AIM_SHADOW
        if(!AbnormalTermination())stg_aim_request_shadow(&frame.member,0,result);
#endif
        InterlockedExchange(&runtime->busy,0);
    }
    return result;
}
#endif
