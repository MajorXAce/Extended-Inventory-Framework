/* Actual SDK/context bridge for the finite diagnostic. No hooks or native calls. */
#ifndef USS_ADS_CORRELATED_SDK_H
#define USS_ADS_CORRELATED_SDK_H
#include "ads_correlated_journal.h"
#include "constructor_observation_sdk.h"
#include "constructor_observation_bridge.h"

enum { DCR_SDK_NONE,DCR_SDK_WITNESS_LOST,DCR_SDK_EPOCH_LOST };
typedef struct DcrSdk {
    DcrJournal journal;ConstructorSdkObservation* scope;
    const uint64_t* witness;uint64_t expected_witness;unsigned stopped;
} DcrSdk;
static inline int dcr_sdk_read(void* user,uint64_t at,void* out,unsigned bytes)
{
    DcrSdk* adapter=user;
    return adapter && adapter->scope && constructor_sdk_read(&adapter->scope->scope,at,out,bytes);
}
/* Owner thread must be checked before accessing the mutable journal/witness. */
static inline int dcr_sdk_lifetime(DcrSdk* adapter)
{
    if(!adapter->witness || *adapter->witness!=adapter->expected_witness){adapter->stopped=DCR_SDK_WITNESS_LOST;return 0;}
    if(!adapter->scope->scope.epoch || *adapter->scope->scope.epoch!=adapter->journal.expected.epoch){adapter->stopped=DCR_SDK_EPOCH_LOST;return 0;}
    return 1;
}
static inline int dcr_sdk_current(void* user,DcrWork* work,ActIdentity* output)
{
    DcrSdk* adapter=user;ConstructorNativeIo native;ConstructorReadIo io;
    ConstructorReadBudget budget={0};ConstructorIdentity identity={0};
    if(!adapter || !adapter->scope || !work || !output || !dcr_sdk_lifetime(adapter))return 0;
    /* Copy the immutable plan; redirect every real context read through the
     * recorder's outer budget without changing the SDK/session scope service. */
    native=adapter->scope->native;native.memory_user=work;native.read=dcr_read;
    io=adapter->scope->io;io.user=&native;io.read=constructor_native_read;
    budget.io=&io;
    if(!constructor_native_context(&budget,&identity) || !constructor_sdk_observation_final(&adapter->scope->scope,&budget,identity.epoch,identity.thread) || budget.failed || work->failed ||
       !constructor_identity_equal(&identity,&adapter->scope->record.expected) ||
       !dcr_sdk_lifetime(adapter))return 0;
    *output=(ActIdentity){identity.epoch,identity.controller,identity.actor,identity.weapon,identity.thread};return 1;
}
static inline int dcr_sdk_arm(DcrSdk* adapter,ConstructorSdkObservation* scope,
    const uint64_t* witness,uint64_t now)
{
    const ConstructorIdentity* expected;ActIdentity id;DcrIo io;
    if(!adapter || adapter->journal.attempted || !scope || !scope->record.armed ||
       !scope->scope.thread_id || scope->scope.thread_id(scope->scope.thread_user)!=scope->record.expected.thread ||
       !scope->scope.epoch || *scope->scope.epoch!=scope->record.expected.epoch ||
       !witness || !*witness || scope->io.context!=constructor_native_context ||
       scope->io.read!=constructor_native_read)return 0;
    expected=&scope->record.expected;
    if(expected->selector!=3 && expected->selector!=EIF163_EXTRA_SELECTOR)return 0;
    id=(ActIdentity){expected->epoch,expected->controller,expected->actor,expected->weapon,expected->thread};
    adapter->scope=scope;adapter->witness=witness;adapter->expected_witness=*witness;
    io=(DcrIo){adapter,scope->scope.game,dcr_sdk_read,dcr_sdk_current,scope->scope.game+0x12b2a7b,scope->scope.game+0x1279648};
    return dcr_arm(&adapter->journal,&io,&id,now);
}
static inline uint64_t dcr_sdk_observe(DcrSdk* adapter,unsigned kind,unsigned stage,
    const ConstructorCall* native,const ConstructorContext* frame,uint64_t token,uint64_t now)
{
    DcrCall call;DcrEvent* active;uint32_t thread;
    if(!adapter || !adapter->scope || !native || stage>1 || !adapter->scope->scope.thread_id)return 0;
    thread=adapter->scope->scope.thread_id(adapter->scope->scope.thread_user);
    if(thread!=adapter->journal.expected.thread)return 0;
    if(!adapter->journal.armed && !adapter->journal.depth)return 0;
    if(!dcr_sdk_lifetime(adapter)){dcr_stop(&adapter->journal,DCR_CONTEXT_LOST);return 0;}
    if(!stage){
        memset(&call,0,sizeof call);call.identity=adapter->journal.expected;
        call.identity.controller=native->controller;call.caller=native->caller;call.kind=kind;
        if(kind==DCR_CONSUMER){
            if(!frame)return 0;
            call.request=native->actor; /* RDX is a full pointer, not actor ID. */
            memcpy(&call.scalar_bits,frame->xmm[2],sizeof call.scalar_bits);
        }else if(kind!=DCR_DISPATCH){
            call.identity.actor=(uint32_t)native->actor;
            call.member_argument=(uint32_t)native->weapon;
        }
        return dcr_begin(&adapter->journal,&call,now);
    }
    if(!adapter->journal.depth)return 0;
    active=&adapter->journal.events[adapter->journal.stack[adapter->journal.depth-1]];
    if(active->call.kind!=kind)return 0;
    (void)dcr_finish(&adapter->journal,token,thread,now);return 0;
}
static inline int dcr_sdk_expire(DcrSdk* adapter,uint64_t now)
{
    uint32_t thread;
    if(!adapter || !adapter->scope || !adapter->scope->scope.thread_id)return 0;
    thread=adapter->scope->scope.thread_id(adapter->scope->scope.thread_user);
    if(thread!=adapter->journal.expected.thread || (!adapter->journal.armed && !adapter->journal.depth))return 0;
    if(!dcr_sdk_lifetime(adapter)){dcr_stop(&adapter->journal,DCR_CONTEXT_LOST);return 1;}
    return dcr_expire(&adapter->journal,thread,now);
}
#endif
