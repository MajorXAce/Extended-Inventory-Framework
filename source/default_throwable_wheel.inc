/* Private 071 integration. Native reader and response logic are independent of wheel presentation. */
#ifndef EIF_THROWABLE_WHEEL_INC
#define EIF_THROWABLE_WHEEL_INC
#include "throwable_native_layout.h"
#include "throwable_gesture.h"
#include "fixed_jmp_install.h"
#include "fixed_jmp_hooks.h"
#if !defined(EIF_SPLIT_PROVIDER) || !defined(EIF_EQUIPMENT_WHEEL) || !defined(EIF_ASTRA_DIRECT_MODE3_REVIEW)
#error The throwable hold requires the existing split equipment wheel.
#endif

extern void dtw_native_stub(void);
extern uint64_t dtw_native_yes,dtw_native_quick,dtw_native_operand;
static Fji dtw_site;
static TnrReader dtw_reader;
static TngGesture dtw_gesture;
static uintptr_t dtw_game;
static size_t dtw_game_size;
static volatile LONG dtw_enabled,dtw_other_caller;
static EifSplitTicket dtw_ticket;
enum {DTW_END_RELEASE, DTW_END_CONSUMED, DTW_END_SAMPLE, DTW_END_IDENTITY,
      DTW_END_CONTEXT, DTW_END_MISSED, DTW_END_OPEN_REFUSED, DTW_END_HOLD_REFUSED};
static volatile LONG dtw_reasons_logged;

static void dtw_end_reason(unsigned cause)
{
    static const char* const reasons[]={"projected-release","consumed","context-or-sample",
        "identity-or-publication","context-or-wheel-owner","missed-publication",
        "open-refused","hold-refused"};
    const LONG bit=(LONG)(1u<<cause);
    if(!(InterlockedOr(&dtw_reasons_logged,bit)&bit))
        cand_log("DEFAULT-WHEEL end=%s",reasons[cause]);
}
static const EifSplitWheelRows dtw_rows={.rows={[2]={1u,0x6989844cu},[3]={2u,0x60ffccdfu}}};

static int dtw_memory(void* unused,uintptr_t at,void* out,size_t size)
{
    (void)unused;
    return cand_api->read(at,out,size)==0;
}

static uintptr_t dtw_binding(void* unused,uintptr_t root,uint64_t action)
{
    (void)unused;
    __try{return (uintptr_t)ewn_resolve_binding((void*)root,action,1);}
    __except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}

static EifSplitStatus dtw_send(uint32_t phase)
{
    return split_provider_apply_wheel_input(
        dtw_ticket,phase,phase==EIF_SPLIT_WHEEL_HELD?&dtw_rows:NULL,1);
}

static void dtw_wheel(unsigned action)
{
    if(action==TNG_OPEN){
        if(split_provider_wheel_phase==SPLIT_WHEEL_HOLDING ||
           split_provider_resolve_uss(&dtw_ticket)!=EIF_SPLIT_OK){
            dtw_end_reason(DTW_END_OPEN_REFUSED);
            (void)tng_cancel(&dtw_gesture);
            return;
        }
        (void)dtw_send(EIF_SPLIT_WHEEL_RELEASED);
        if(dtw_send(EIF_SPLIT_WHEEL_HELD)!=EIF_SPLIT_OK){
            dtw_end_reason(DTW_END_OPEN_REFUSED);
            (void)tng_cancel(&dtw_gesture);
            return;
        }
        split_provider_default_owns=1;
    }else if(split_provider_default_owns){
        if(action==TNG_HELD){
            if(dtw_send(EIF_SPLIT_WHEEL_HELD)!=EIF_SPLIT_OK){
                dtw_end_reason(DTW_END_HOLD_REFUSED);
                dtw_wheel(tng_cancel(&dtw_gesture).wheel);
            }
        }else if(action==TNG_RELEASE || action==TNG_LOST){
            (void)dtw_send(action==TNG_RELEASE?EIF_SPLIT_WHEEL_RELEASED:EIF_SPLIT_WHEEL_LOST);
            split_provider_default_owns=0;
#ifdef EIF_DEDICATED_THROWABLE_ROUTE
            if(action==TNG_RELEASE)
#endif
                split_provider_wheel_phase=SPLIT_WHEEL_BLOCKED;
        }
    }
}

static int dtw_context(void)
{
    return pair_owner() && pair_identity() && cand_api->game_state(cand_mod)==HF_STATE_MISSION &&
        CAND_FOREGROUND() && split_provider_wheel_ready();
}

#ifdef EIF_DEDICATED_THROWABLE_ROUTE
static void dtw_reset(void)
{
    (void)tng_cancel(&dtw_gesture);
    dtw_ticket=(EifSplitTicket){0};
}
#endif

static void dtw_tick(void)
{
    if(!InterlockedCompareExchange(&dtw_enabled,0,0) || !pair_owner())return;
    if(dtw_gesture.phase==TNG_WAIT_NEUTRAL)return;
    if(!dtw_context() ||
       (dtw_gesture.phase==TNG_WHEEL && !split_provider_default_owns)){
        if(dtw_gesture.phase==TNG_WHEEL)dtw_end_reason(DTW_END_CONTEXT);
        dtw_wheel(tng_cancel(&dtw_gesture).wheel);
        return;
    }
    /* A skipped actor invocation can occur after a publication but before
     * this tick. Wait one publication for the actor; two is a missed sample. */
    const uint64_t latest=r829_pub_snapshot(&r829_publication,dtw_gesture.last.root);
    if(latest && latest>dtw_gesture.last.publication+2){
        if(dtw_gesture.phase==TNG_WHEEL)dtw_end_reason(DTW_END_MISSED);
        dtw_wheel(tng_cancel(&dtw_gesture).wheel);
    }
}

static int dtw_lane_sample(uintptr_t manager,uint32_t slot,uintptr_t lane,
                           uint32_t actor,TnrSample* sample)
{
    TnrReader reader=dtw_reader;
    const uint64_t incarnation=cand_registry()->incarnation;
    if(!tnr_refresh_lane(dtw_memory,NULL,dtw_game,dtw_game_size,&reader.layout) ||
       !tnr_lane_matches(&reader.layout,manager,slot,lane) ||
       !tnr_sample(&reader,actor,incarnation,slot,lane,sample))return 0;

    TnrLayout closing=reader.layout;
    Reader owner={0};owner.api=cand_api;owner.slot=-1;
    uintptr_t current_manager=0;
    uint32_t current_slot=0,count=0;
    return dtw_context() && cand_registry()->incarnation==incarnation &&
        (uint32_t)cand_registry()->owner.binding.owner==actor &&
        get_ptr(&owner,reader.layout.manager_cell,&current_manager) && current_manager==manager &&
        get(&owner,manager+0x70,&count,sizeof count) &&
        lookup(&owner,manager+0xf8,actor,&current_slot) && current_slot==slot && slot<count &&
        tnr_refresh_lane(dtw_memory,NULL,dtw_game,dtw_game_size,&closing) &&
        closing.lane_base==reader.layout.lane_base && closing.lane_end==reader.layout.lane_end;
}

static unsigned dtw_decide(FjiState* live)
{
    if(!InterlockedCompareExchange(&dtw_enabled,0,0))return TNG_STOCK;
    uintptr_t caller=0,manager=0;
    /* Five saved nonvolatiles and 0x70 of locals above the mid-function rsp. */
    if(!dtw_memory(NULL,(uintptr_t)(live+1)+0x98,&caller,sizeof caller))return TNG_STOCK;
    if(caller!=dtw_game+0xa3e848){
        if(!InterlockedCompareExchange(&dtw_other_caller,1,0))
            cand_log("DEFAULT-WHEEL unexpected Equip caller %llx",(unsigned long long)caller);
        return TNG_STOCK;
    }
    if(!pair_owner())return TNG_STOCK;
#ifdef EIF_DEDICATED_THROWABLE_ROUTE
    if(split_provider_dedicated()||!split_provider_route_ready())return TNG_STOCK;
#endif
    TnrSample sample={0};
    uint32_t slot=0,count=0;
    const uint32_t actor=(uint32_t)live->rbx;
    Reader reader={0};reader.api=cand_api;reader.slot=-1;
    EifSplitTicket ticket={0};
    const int current=dtw_context() && live->r9==TNR_INDEX*32u &&
        actor==(uint32_t)cand_registry()->owner.binding.owner &&
        get_ptr(&reader,dtw_reader.layout.manager_cell,&manager) &&
        get(&reader,manager+0x70,&count,sizeof count) &&
        lookup(&reader,manager+0xf8,actor,&slot) && slot<count &&
        dtw_lane_sample(manager,slot,live->r12,actor,&sample) &&
        split_provider_resolve_uss(&ticket)==EIF_SPLIT_OK;
    const TngResult output=tng_sample(&dtw_gesture,current?&sample:NULL,CAND_NOW());
    if(output.wheel==TNG_RELEASE)dtw_end_reason(DTW_END_RELEASE);
    if(output.wheel==TNG_LOST)
        dtw_end_reason(!current?DTW_END_SAMPLE:sample.consumed?DTW_END_CONSUMED:DTW_END_IDENTITY);
    dtw_wheel(output.wheel);
    return output.equip;
}

unsigned dtw_native_decide(FjiState* live)
{
    __try{return dtw_decide(live);}
    __except(EXCEPTION_EXECUTE_HANDLER){return TNG_STOCK;}
}

static int dtw_install(uintptr_t image,size_t size)
{
    static const unsigned char compare_prefix[]={0x43,0x80,0xbc,0x21};
    unsigned char expected[9];
    if(ewn_sites.status!=EWI_APPLIED || !tnr_layout(dtw_memory,NULL,image,size,&dtw_reader.layout) ||
       !dtw_memory(NULL,image+0x831703,expected,sizeof expected))return 1;
    const uint32_t operand=dtw_reader.layout.total+2u*97u*32u;
    if(memcmp(expected,compare_prefix,sizeof compare_prefix) ||
       memcmp(expected+sizeof compare_prefix,&operand,sizeof operand) || expected[8])return 1;
    const FjiSite site={0x831703,sizeof expected,expected,(void*)dtw_native_stub,0};
    const FjiPlan plan={&site,1,NULL,0,NULL};
    dtw_game=image;
    dtw_game_size=size;
    dtw_reader.read=dtw_memory;
    dtw_reader.resolve=dtw_binding;
    dtw_reader.publisher=&r829_publication;
    dtw_native_yes=image+0x831717;
    dtw_native_quick=image+0x83170c;
    dtw_native_operand=operand;
    const unsigned status=fji_install(&dtw_site,image,size,&plan,gp_alloc_near);
    if(status==FJI_APPLIED)InterlockedExchange(&dtw_enabled,1);
    if(dtw_site.pause.count || dtw_site.pause.release_failure || status==FJI_UNCERTAIN)return 0;
    cand_log("DEFAULT-WHEEL install=%u why=%u",status,dtw_site.why);
    return 1;
}
#endif
