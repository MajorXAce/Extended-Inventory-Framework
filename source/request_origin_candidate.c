/* PRIVATE observation wrapper. Base source/guard/selection logic is unchanged.
 * SDK-managed extra hook, no additional native effect calls. Process-long storage. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "extra_sdk_hooks.h"
#include "native_calls.h"   /* path fix only: the file was relocated into a stage */
static int ro_install(ExtraBridgeRuntime*,ExtraHookInstall*,ExtraSdkHooks*,const ExtraHookSite*,unsigned);
#ifdef EIF_RECOVERY_DEPARTURE_READBACK
enum {
    RDR_WINDOWS=2,RDR_EVENTS=24,RDR_WINDOW_MS=20000,
    RDR_ARM=0,RDR_STATE_IN,RDR_STATE_OUT,RDR_APPLY_IN,RDR_APPLY_OUT,RDR_UNWIND
};
static void recovery_departure_read(unsigned,uintptr_t,uint32_t,uint32_t,uint64_t,uintptr_t);
static void recovery_departure_drain(void);
static void recovery_departure_arm(uint32_t owner,uint32_t selector,uint32_t entity,uintptr_t record);
#endif
#ifndef USS_INVENTORY_CANDIDATE_EMBEDDED
#define USS_INVENTORY_CANDIDATE_EMBEDDED
#define RO_EXPORT_INIT
#endif
#define extra_sdk_install ro_install
#ifdef RO_EXPLICIT_CALLER
#include "request_origin_caller_base.inc"
#else
#include "native_first_inventory_candidate.c"
#endif
#undef extra_sdk_install

enum {RO_EVENTS=64,RO_REQUESTS=16,RO_DEPTH=8,RO_READS=64};
enum {RO_STATE_BEGIN=1,RO_STATE_END,RO_STATE_EXCEPTION,RO_APPLY_BEGIN,RO_APPLY_END,RO_APPLY_EXCEPTION};
typedef struct RoFrame {uint64_t id,record,parent;} RoFrame;
typedef struct RoEvent {
    uint64_t sequence,id,parent,active,latest,record,caller,manager;
    uint32_t owner,selection,flags,thread,depth,kind,valid,words[8],guard;
} RoEvent;
static RoEvent ro_events[RO_EVENTS];
static unsigned ro_written,ro_drained,ro_requests,ro_reads,ro_dropped,ro_suppressed;
/* Latched when an owner-thread native call this wrapper brackets raised, whether or not a recorder row could be written. Gameplay
   termination on native uncertainty reads this, not the finite recorder rows. */
static volatile LONG ro_native_exception;
static uint64_t ro_next,ro_latest;
static volatile LONG ro_ready,ro_install_attempted,ro_register_attempted,ro_install_status;
static LONG ro_logged_status;
static UssSelectStateFn volatile ro_original_state;
static const HfApi* ro_real_api;static HfApi ro_proxy;
static HfTickCallback ro_base_tick;static void* ro_base_user;
static __declspec(thread) unsigned ro_depth,ro_busy;
static __declspec(thread) RoFrame ro_frames[RO_DEPTH];
static void ro_state(void*,uint32_t,uint32_t);
static void ro_apply(void*,uint32_t,uint32_t);
static int ro_owner_thread(void)
{
#ifdef EIF_163_PAIR_PICKUP
 return InterlockedCompareExchange(&ro_ready,0,0)&&pair_owner();
#else
 return InterlockedCompareExchange(&ro_ready,0,0)&&InterlockedCompareExchange(&cand_session.thread_set,0,0)&&
    cand_session.thread==GetCurrentThreadId()&&InterlockedCompareExchange(&cand.registered_owner,0,0)!=0;
#endif
}
/* Returns invalid bytes as zeros. Fixed budget; no native pointer dereference. */
static unsigned ro_sample(uint64_t record,uint32_t words[8])
{
    int result=1;memset(words,0,32);
    if(!record||ro_reads>=RO_READS||!cand_api||!cand_api->read)return 0;
    ++ro_reads;
    __try {result=cand_api->read((uintptr_t)record,words,32);}
    __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){result=1;}
    if(result){memset(words,0,32);return 0;}return 1;
}
static int ro_event(unsigned kind,RoFrame frame,uint64_t caller,uint64_t manager,uint32_t owner,uint32_t selection,uint32_t flags,unsigned sample)
{
    RoEvent e={0};
    if(ro_written>=RO_EVENTS){++ro_dropped;return 0;}
    e.sequence=ro_written+1;e.kind=kind;e.id=frame.id;e.parent=frame.parent;e.record=frame.record;
    e.caller=caller;e.manager=manager;e.owner=owner;e.selection=selection;e.flags=flags;e.thread=GetCurrentThreadId();e.depth=ro_depth;e.latest=ro_latest;
    e.active=ro_depth&&ro_depth<=RO_DEPTH?ro_frames[ro_depth-1].id:0;
    if(sample)e.valid=ro_sample(frame.record,e.words);
    e.guard=cand.guard_source;ro_events[ro_written]=e;++ro_written;return 1;
}
static void ro_state_with_caller(void* record,uint32_t requested,uint32_t flags,uint64_t caller)
{
    RoFrame frame={0};unsigned prior=ro_depth,normal=0,observe,valid;
    uint32_t words[8];
    /* The managed SDK original-pointer contract is the same as the base hooks. */
    if(!ro_owner_thread()||cand.stopped){UPR_ORIG_CALL(UPR_P_RO_STATE_FAST,requested,ro_original_state(record,requested,flags));return;}
    ro_depth=prior<RO_DEPTH+1?prior+1:RO_DEPTH+1;
    if(prior<RO_DEPTH){frame.parent=prior?ro_frames[prior-1].id:0;ro_frames[prior]=frame;}
    observe=!ro_busy&&prior<RO_DEPTH&&ro_requests<RO_REQUESTS;
    if(observe){
        ro_busy=1;
        valid=ro_sample((uint64_t)(uintptr_t)record,words);
        if(valid&&words[0]==(uint32_t)InterlockedCompareExchange(&cand.registered_owner,0,0)){
            frame.id=++ro_next;frame.record=(uint64_t)(uintptr_t)record;++ro_requests;ro_frames[prior]=frame;
            if(ro_event(RO_STATE_BEGIN,frame,caller,0,words[0],requested,flags,0)){ro_events[ro_written-1].valid=1;memcpy(ro_events[ro_written-1].words,words,32);}
        }else if(!valid){
            ++ro_requests;frame.record=(uint64_t)(uintptr_t)record;ro_frames[prior]=frame;
            (void)ro_event(RO_STATE_BEGIN,frame,caller,0,0,requested,flags,0);++ro_suppressed;
        }else ++ro_suppressed;
        ro_busy=0;
    }else ++ro_suppressed;
#ifdef EIF_RECOVERY_DEPARTURE_READBACK
    recovery_departure_read(RDR_STATE_IN,(uintptr_t)record,0,requested,caller,0);
#endif
    __try {UPR_ORIG_CALL(UPR_P_RO_STATE_OBS,requested,ro_original_state(record,requested,flags));normal=1;}
    __finally {
        if(!normal)InterlockedExchange(&ro_native_exception,1);
#ifdef EIF_RECOVERY_DEPARTURE_READBACK
        recovery_departure_read(normal?RDR_STATE_OUT:RDR_UNWIND,(uintptr_t)record,0,requested,caller,0);
#endif
        if(frame.id&&!ro_busy){
            ro_busy=1;ro_event(normal?RO_STATE_END:RO_STATE_EXCEPTION,frame,caller,0,(uint32_t)InterlockedCompareExchange(&cand.registered_owner,0,0),requested,flags,normal);
            ro_busy=0;ro_latest=frame.id;
        }
        if(prior<RO_DEPTH)memset(&ro_frames[prior],0,sizeof(ro_frames[prior]));ro_depth=prior;
    }
}
static void ro_state(void* record,uint32_t requested,uint32_t flags)
{ro_state_with_caller(record,requested,flags,(uint64_t)(uintptr_t)_ReturnAddress());}
static void ro_apply_with_caller(void* manager,uint32_t owner,uint32_t selection,uint64_t caller)
{
    RoFrame frame={0};unsigned normal=0,observe=ro_owner_thread()&&!cand.stopped&&owner==(uint32_t)InterlockedCompareExchange(&cand.registered_owner,0,0);
    if(!observe||ro_busy){cand_selection_with_caller(manager,owner,selection,caller);return;}
    if(ro_depth&&ro_depth<=RO_DEPTH)frame=ro_frames[ro_depth-1];
    /* With no active frame id, latest is context only, never causal proof. */
    ro_busy=1;ro_event(RO_APPLY_BEGIN,frame,caller,(uint64_t)(uintptr_t)manager,owner,selection,0,frame.id!=0);ro_busy=0;
#ifdef EIF_RECOVERY_DEPARTURE_READBACK
    recovery_departure_read(RDR_APPLY_IN,0,owner,selection,caller,(uintptr_t)manager);
#endif
    __try {cand_selection_with_caller(manager,owner,selection,caller);normal=1;}
    __finally {
        if(!normal)InterlockedExchange(&ro_native_exception,1);
#ifdef EIF_RECOVERY_DEPARTURE_READBACK
        recovery_departure_read(normal?RDR_APPLY_OUT:RDR_UNWIND,0,owner,selection,caller,(uintptr_t)manager);
#endif
        ro_busy=1;ro_event(normal?RO_APPLY_END:RO_APPLY_EXCEPTION,frame,caller,(uint64_t)(uintptr_t)manager,owner,selection,0,normal&&frame.id!=0);ro_busy=0;
    }
}
static void ro_apply(void* manager,uint32_t owner,uint32_t selection)
{ro_apply_with_caller(manager,owner,selection,(uint64_t)(uintptr_t)_ReturnAddress());}
#ifndef RO_STATE_ENTRY
#define RO_STATE_ENTRY ro_state
#endif
#ifndef RO_APPLY_ENTRY
#define RO_APPLY_ENTRY ro_apply
#endif
#ifndef RO_TICK_ENTRY
#define RO_TICK_ENTRY ro_tick
#endif
static int ro_hook(HfMod* mod,uintptr_t address,void* detour,void** original)
{return ro_real_api->hook(mod,address,detour==(void*)cand_selection_detour?(void*)RO_APPLY_ENTRY:detour,original);}
static int ro_install(ExtraBridgeRuntime* runtime,ExtraHookInstall* plan,ExtraSdkHooks* context,const ExtraHookSite* sites,unsigned count)
{
    if(InterlockedCompareExchange(&ro_install_attempted,1,0))return 0;
    if(!context||!extra_sdk_pin(context,context->game+0xa93e90,extra_state_pin,sizeof(extra_state_pin))){InterlockedExchange(&ro_install_status,1);return 0;}
    if(!extra_sdk_install(runtime,plan,context,sites,count)){InterlockedExchange(&ro_install_status,2);return 0;}
    if(context->api->hook(context->mod,context->game+0xa93e90,(void*)RO_STATE_ENTRY,(void**)&ro_original_state)||!ro_original_state){runtime->enabled=0;plan->ready=0;InterlockedExchange(&ro_install_status,3);return 0;}
#ifdef EIF_SPLIT_NATIVE_RETURN_OWNER
    /* After the state hook, before any owner publishes. A refusal is not a startup
     * failure: the provider keeps its first owner and publishes no successor. */
    {int return_status=eif_return_adapter_install(context->api,context->mod,context->game);
     context->api->log(context->mod,"EIF split return adapter status=%d armed=%d successor=%s",return_status,
         eif_return_adapter_armed(),eif_return_adapter_armed()?"enabled":"withheld");}
#endif
    InterlockedExchange(&ro_install_status,4);InterlockedExchange(&ro_ready,1);return 1;
}
/* Report only after startup has returned and every provider released its holds.
 * These are retained outcomes, not a fresh/reconstructed admission witness. */
static LONG ro_startup_logged;
static void ro_startup_report(void)
{
    LONG state=InterlockedCompareExchange(&cand_startup_state,0,0);
    if(!state||state==3||cand_pickup.pause.count||cand_active.pause.count)return;
#ifdef USS_PRESENTATION_BINDING
    if(cand_presenter.pause.count)return;
#endif
    if(InterlockedCompareExchange(&ro_startup_logged,1,0))return;
    cand_log("REQUEST-ORIGIN STARTUP_RESULT state=%ld pickup_phase=%s pickup_clean=%u pickup_commits=%u pickup_resumes=%u pickup_failure=%u pickup_release_failure=%u pickup_lost=%u active_phase=%s active_clean=%u active_commits=%u active_resumes=%u active_failure=%u active_release_failure=%u active_lost=%u disjoint=%u admission_witness=NOT_RECORDED no_retry=1",
        state,startup_phase_name(cand_pickup_setup.phase),cand_session.pickup.clean,cand_pickup.commits,cand_pickup.resumes,
        (unsigned)cand_pickup.pause.failure,(unsigned)cand_pickup.pause.release_failure,(unsigned)cand_pickup.pause.lost_holds,
        startup_phase_name(cand_active_setup.phase),cand_session.active.clean,cand_active.commits,cand_active.resumes,
        (unsigned)cand_active.pause.failure,(unsigned)cand_active.pause.release_failure,(unsigned)cand_active.pause.lost_holds,
        (unsigned)dis_families_disjoint(&cand_session.pickup,&cand_session.active));
#ifdef RO_PAUSE_DIAGNOSTICS
    cand_log("REQUEST-ORIGIN PAUSE_COUNTS pickup_enumerated=%u pickup_opened=%u pickup_suspend=%u pickup_context=%u pickup_resume=%u pickup_enum_call=%u active_enumerated=%u active_opened=%u active_suspend=%u active_context=%u active_resume=%u active_enum_call=%u no_retry=1",
        cand_pickup.pause.enumerated,cand_pickup.pause.opened,cand_pickup.pause.suspend_calls,cand_pickup.pause.context_calls,cand_pickup.pause.resume_calls,cand_pickup.pause.enumeration_call,
        cand_active.pause.enumerated,cand_active.pause.opened,cand_active.pause.suspend_calls,cand_active.pause.context_calls,cand_active.pause.resume_calls,cand_active.pause.enumeration_call);
#endif
#ifdef RO_PAUSE_DIAGNOSTICS
    cand_log("REQUEST-ORIGIN PAUSE_VANISHED pickup_checks=%u pickup_skipped=%u active_checks=%u active_skipped=%u",cand_pickup.pause.absence_checks,cand_pickup.pause.vanished,cand_active.pause.absence_checks,cand_active.pause.vanished);
#endif
#ifdef RO_PAUSE_DIAGNOSTICS
    cand_log("REQUEST-ORIGIN PAUSE_FAILURE pickup_stage=%u pickup_thread=%u active_stage=%u active_thread=%u stages=0:NONE,1:SNAPSHOT,2:CAPACITY,3:ENUMERATION,4:OPEN_THREAD,5:OWNER,6:SUSPEND,7:CONTEXT,8:IP_OVERLAP no_retry=1",
        cand_pickup.pause.failure_stage,(unsigned)cand_pickup.pause.failure_thread,cand_active.pause.failure_stage,(unsigned)cand_active.pause.failure_thread);
#endif
#ifdef USS_PRESENTATION_BINDING
    cand_log("REQUEST-ORIGIN PRESENTATION_RESULT phase=%s commits=%u resumes=%u failure=%u release_failure=%u lost=%u",
        startup_phase_name(cand_presenter.setup.phase),cand_presenter.commits,cand_presenter.resumes,
        (unsigned)cand_presenter.pause.failure,(unsigned)cand_presenter.pause.release_failure,(unsigned)cand_presenter.pause.lost_holds);
#endif
}
/* Drain without running the base gameplay tick: post-entry observation must not
 * restart controlled selection or refresh the old extra publisher. */
static void ro_drain(void)
{
 unsigned n=0;if(ro_busy||!ro_owner_thread())return;
    while(ro_drained<ro_written&&n++<8){
        const RoEvent* e=&ro_events[ro_drained++];
        cand_api->log(cand_mod,"REQUEST-ORIGIN seq=%llu kind=%u id=%llu parent=%llu active=%llu latest_context_only=%llu record=%llx caller=%llx manager=%llx owner=%x selection=%u flags=%u thread=%u depth=%u valid=%u record_owner=%x mode=%u history=%u/%u phase=%u pending=%u raw18=%08x raw1c=%08x guard=%u dropped=%u suppressed=%u reads=%u",
            e->sequence,e->kind,e->id,e->parent,e->active,e->latest,e->record,e->caller,e->manager,e->owner,e->selection,e->flags,e->thread,e->depth,e->valid,e->words[0],e->words[1],e->words[2],e->words[3],e->words[4],e->words[5],e->words[6],e->words[7],e->guard,ro_dropped,ro_suppressed,ro_reads);
    }
}
static void ro_tick(HfMod* mod,float dt,void* user)
{
    LONG status,startup;(void)user;
    if(ro_base_tick)ro_base_tick(mod,dt,ro_base_user);
#ifdef EIF_RECOVERY_DEPARTURE_READBACK
    recovery_departure_drain();
#endif
    ro_startup_report();
    startup=InterlockedCompareExchange(&cand_startup_state,0,0);
    if(startup==0||startup==3||ro_busy)return;
    status=InterlockedCompareExchange(&ro_install_status,0,0);
    if(status&&status!=ro_logged_status){ro_logged_status=status;cand_api->log(mod,"REQUEST-ORIGIN setup=%ld ready=%ld wrapper=request-origin-1 base=presentation-1; status1=PIN_REFUSED 2=BASE_REFUSED 3=OBSERVER_REFUSED 4=READY; limits events64 requests16 reads64x32 depth8; source4 unchanged",status,InterlockedCompareExchange(&ro_ready,0,0));}
    if(!ro_owner_thread())return;
    ro_drain();
}
static int ro_on_tick(HfMod* mod,HfTickCallback callback,void* user)
{ro_base_tick=callback;ro_base_user=user;return ro_real_api->on_game_thread(mod,RO_TICK_ENTRY,NULL);}
static int ro_register(const HfApi* api,HfMod* mod)
{
    size_t bytes;
    if(InterlockedCompareExchange(&ro_register_attempted,1,0))return 1;
    if(!uss_sdk_has_read_code(api)||!api->hook||!api->on_game_thread||!api->read||!api->log)return 1;
    ro_real_api=api;bytes=api->size<sizeof(ro_proxy)?api->size:sizeof(ro_proxy);
    memset(&ro_proxy,0,sizeof(ro_proxy));memcpy(&ro_proxy,api,bytes);ro_proxy.size=(uint32_t)bytes;ro_proxy.hook=ro_hook;ro_proxy.on_game_thread=ro_on_tick;
    return cand_register(&ro_proxy,mod);
}
#ifdef RO_EXPORT_INIT
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api,HfMod* mod){return ro_register(api,mod);}
#endif
