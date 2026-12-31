/* Owned offline composition of the exact release/application call contracts.
 * This is NOT a hook installer or native effect authorization. The platform must
 * qualify actual module/callers, original pointers, captured identity, scope
 * residence and owner thread before a real native invocation can use it. */
#ifndef EIF_EXTRA_REMOVAL_APPLICATION_H
#define EIF_EXTRA_REMOVAL_APPLICATION_H
#include "extra_removal_route.h"
enum { ERA_READY=0,ERA_ENTERED,ERA_RELEASE_RETURNED,ERA_APPLICATION_RETURNED,ERA_UNCERTAIN };
enum { ERA_NATIVE=0,ERA_APPLIED=1,ERA_REFUSE=2 };
typedef void (*EraReleaseFn)(void*,uint32_t,uint32_t,uint8_t,void*,uint8_t);
typedef void (*EraOriginalFn)(void*,uintptr_t,uint32_t,uint32_t);
typedef struct EraCall {void* manager;uintptr_t raw_second;uint32_t owner,selector,return_rva,producer_return_rva;} EraCall;
typedef struct EraScope {
    const InventoryMembershipRegistry* registry;ExtraRemovalRequest request;
    ExtraRemovalPlan plan;void* manager;unsigned thread,phase;volatile LONG survivor_claim;
} EraScope;
static inline unsigned era_prepare(EraScope* scope,const InventoryMembershipRegistry* registry,
 const ExtraRemovalRequest* request,const InventorySlotHandle* expected,const ExtraSlotEvidence* current)
{
    ExtraRemovalPlan plan={0};EraScope ready={0};unsigned result;
    if(!scope||scope->registry)return ERR_REFUSE; /* zeroed fresh lifetime only; never reset an entered record */
    result=extra_removal_plan(registry,request,expected,current,&plan);
    if(result!=ERR_EXTRA)return result;
    ready.registry=registry;ready.request=*request;ready.plan=plan;
    ready.manager=(void*)(uintptr_t)current->owner.binding.manager;ready.thread=request->thread;
    ready.phase=ERA_READY;*scope=ready;return ERR_EXTRA;
}
/* One resident record per member registration, supplied by the existing lifetime owner.
 * No reinitialization/recovery API. The platform supplies current outer-producer
 * provenance for each application call. Unmatched calls forward
 * unchanged; a matched scope can enter exact release once. The fresh evidence
 * is captured by the caller at this effect boundary, not recycled from prepare. */
static inline unsigned era_apply(EraScope* scope,const EraCall* call,unsigned thread,
 const ExtraSlotEvidence* current,uint32_t held,EraReleaseFn release,EraOriginalFn original)
{
    ExtraRemovalPlan checked={0};ExtraRemovalRequest request;
    if(!call||!original)return ERA_REFUSE;
    if(!scope||call->return_rva!=0x9af0b9||call->producer_return_rva!=scope->request.caller_return_rva||call->manager!=scope->manager||
       call->owner!=scope->plan.owner||call->selector!=scope->plan.selector){
        original(call->manager,call->raw_second,call->owner,call->selector);return ERA_NATIVE;
    }
    if(thread!=scope->thread||scope->phase!=ERA_READY||!release||!current)return ERA_REFUSE;
    request=scope->request;request.thread=thread;request.held=held;
    if(extra_removal_plan(scope->registry,&request,&scope->plan.handle,current,&checked)!=ERR_EXTRA||
       checked.owner!=scope->plan.owner||checked.selector!=scope->plan.selector||checked.member!=scope->plan.member||
       checked.registration!=scope->plan.registration||!imr_handle_equal(checked.handle,scope->plan.handle)||
       (void*)(uintptr_t)current->owner.binding.manager!=scope->manager)return ERA_REFUSE;
    scope->phase=ERA_ENTERED; /* consume before any native entry or reentrant callback */
    __try {
        release(call->manager,checked.owner,checked.member,0,NULL,1);
        scope->phase=ERA_RELEASE_RETURNED;
        original(call->manager,call->raw_second,call->owner,call->selector);
        scope->phase=ERA_APPLICATION_RETURNED;
    } __finally {
        if(scope->phase!=ERA_APPLICATION_RETURNED)scope->phase=ERA_UNCERTAIN;
    }
    /* Normal call return is not fresh departure proof; registry stays untouched. */
    return ERA_APPLIED;
}
#endif
