#if defined(EIF_TMP_PREPICKUP)&&defined(EIF_EQUIPMENT_WHEEL)
/* Provider side of the create-on-equip site installation (private configuration). Included after
 * equipment_wheel_native.inc so it can reuse that installer's conventions: the provider Pause, ewi_write (protect,
 * write, restore, flush, re-read) and a near relay block from gp_alloc_near. Entries are thin: every decision lives in
 * the adapter (temporary_equip_adapter.h) and the hook it wraps. */
#include "temporary_equip_site_install.h"
#include "temporary_grip_probe.inc"

static EifTmpSiteInstall pair_tmp_sites;
static Pause pair_tmp_pause;
static uint8_t* pair_tmp_relay_block;
static size_t pair_tmp_relay_used;
static int pair_tmp_sites_log_once;
static volatile LONG pair_tmp_startup_claimed;   /* EIF-SAMPLES-022: the startup plan runs at most once per process */
static uintptr_t pair_tmp_startup_game;          /* game.dll base the plan was given: the installer needs NO actor context */

#ifdef EIF_SAMPLES_DIRECT_TEST_BINDING
static SRWLOCK tmp_experiment_lock=SRWLOCK_INIT;
static volatile LONG tmp_experiment_active;
static unsigned tmp_experiment_events;
static uint64_t tmp_experiment_first_event;
static unsigned tmp_experiment_has_listener;

static void tmp_experiment_stratagem(HfMod* mod,const HfStratagemEvent* event,void* user)
{
    (void)mod;(void)user;
    if(!event||event->info.size<sizeof *event)return;
    AcquireSRWLockExclusive(&tmp_experiment_lock);
    if(InterlockedCompareExchange(&tmp_experiment_active,0,0)&&tmp_experiment_events!=UINT32_MAX){
        if(++tmp_experiment_events==1)
            tmp_experiment_first_event=((uint64_t)event->thrower<<32)|event->type;
    }
    ReleaseSRWLockExclusive(&tmp_experiment_lock);
}
static void tmp_experiment_subscribe(HfMod* mod)
{
    if(cand_api->size>=offsetof(HfApi,subscribe)+sizeof cand_api->subscribe&&cand_api->subscribe)
        tmp_experiment_has_listener=hf_on_stratagem(mod,tmp_experiment_stratagem,NULL,0)==0;
    cand_log("TMP-EXPERIMENT STRATAGEM listener=%u",tmp_experiment_has_listener);
}
static void tmp_experiment_end(void)
{
    unsigned active,count;uint64_t first;
    AcquireSRWLockExclusive(&tmp_experiment_lock);
    active=InterlockedExchange(&tmp_experiment_active,0)!=0;
    count=tmp_experiment_events;
    first=tmp_experiment_first_event;
    ReleaseSRWLockExclusive(&tmp_experiment_lock);
    if(!active)return;
    cand_log("TMP-EXPERIMENT STRATAGEM ready=%u events=%u first_valid=%u thrower=%u type=%u",
             tmp_experiment_has_listener,count,count!=0,(uint32_t)(first>>32),(uint32_t)first);
}
#endif

#ifdef EIF_TMP_OBSERVE
#include "temporary_equip_observe.h"
/* Passive observers (private observer builds only). They report; they never choose, write or retry. */
static EifObs pair_tmp_obs;
static uint32_t pair_tmp_obs_logged;
static void pair_tmp_obs_context(EifObsContext* x)
{
    const EifTmpAdapter* a=pair_tmp_adapter;
    memset(x,0,sizeof *x);
    x->stock_resource=UINT64_C(0x16F397CA5F51F271);
    x->thread=GetCurrentThreadId();
    if(a&&a->bound&&a->cfg.valid&&a->begun&&a->state_taken&&!a->bad){x->admitted=1;x->registered_resource=a->entry.resource;x->admitted_owner_key=a->owner_key;}
}
static void pair_tmpsite_observe_lookup(uint64_t resource,uint64_t result,uint64_t owner_src)
{EifObsContext x;pair_tmp_obs_context(&x);eif_obs_lookup(&pair_tmp_obs,&x,eif_obs_read_seh,resource,result,owner_src);}
static void pair_tmpsite_observe_spawn(uint64_t creation,uint64_t resource,uint64_t owner_src)
{EifObsContext x;pair_tmp_obs_context(&x);eif_obs_spawn(&pair_tmp_obs,&x,eif_obs_read_seh,creation,resource,owner_src);}
/* Owner lane: log each joined record once (never from the game thread inside a window). */
static void pair_tmp_obs_flush(void)
{
    EifObsRecord ready[EIF_OBS_RING];
    unsigned count=0;
    if(!eif_obs_enter(&pair_tmp_obs))return;
    const uint32_t written=pair_tmp_obs.written;
    if(written-pair_tmp_obs_logged>EIF_OBS_RING)pair_tmp_obs_logged=written-EIF_OBS_RING;
    while(pair_tmp_obs_logged<written){
        ready[count++]=pair_tmp_obs.ring[pair_tmp_obs_logged%EIF_OBS_RING];
        ++pair_tmp_obs_logged;
    }
    eif_obs_leave(&pair_tmp_obs);
    for(unsigned i=0;i<count;++i){
        const EifObsRecord r=ready[i];
        cand_log("TMP-OBS seq=%u class=%s resource=%016llx owner=%u lookup=%s first=%u list=%s count=%u",r.seq,r.cls==EIF_OBS_CLASS_SUBJECT?"SUBJECT":"CONTROL",
                 (unsigned long long)r.resource,r.owner_key,r.lookup==EIF_OBS_LK_MISS?"MISS":r.lookup==EIF_OBS_LK_ZERO?"ZERO":r.lookup==EIF_OBS_LK_VALUE?"VALUE":r.lookup==EIF_OBS_LK_UNREADABLE?"UNREADABLE":"NONE",
                 r.first_dword,r.list==EIF_OBS_LS_COUNT?"COUNT":r.list==EIF_OBS_LS_NONE?"NO_LIST":r.list==EIF_OBS_LS_INVALID?"INVALID":"UNREADABLE",r.count);
    }
}
#endif
static int pair_tmpsite_request(uint8_t* record,SwPath path)
{
    EifTmpAdapter* a=pair_tmp_adapter;
#ifdef EIF_SAMPLES_DIRECT_TEST_BINDING
    if(pair_tmp_trace_matches(record)){
        const unsigned bit=path==SW_PATH_FRESH?1u:2u;
        if(!(pair_tmp_trace.paths&bit)){
            const unsigned phase=a?(1u|(a->bound?2u:0u)|(a->begun?4u:0u)|(a->state_taken?8u:0u)):0u;
            if(bit==1u)pair_tmp_trace.fresh_phase=phase;
            else pair_tmp_trace.existing_phase=phase;
            pair_tmp_trace.paths|=bit;
        }
    }
#endif
    if(!a)return EIF_TMPAD_PASS;
    {   /* EIF-SAMPLES-026: a delayed request's actual creation call (A93950 FRESH or A954A8 EXISTING). Admission is call-scoped; only the request identity outlives the stow. */
        int armed=0,result;
        if(a->deferred.open&&!a->begun)armed=pair_tmp_creation_begin(record,path);
        if(armed){result=eif_tmpad_route(a,record,path);pair_tmp_creation_end(record,path,armed);return result;}
    }
#ifdef EIF_SAMPLES_DIRECT_TEST_BINDING
    if(record&&InterlockedCompareExchange(&tmp_experiment_active,0,0)&&
       eif_pair_actor.thread==GetCurrentThreadId()&&a->hold_open){
        const uint32_t requested=sw_u32(record,path==SW_PATH_FRESH?SW_REC_REQUESTED:SW_REC_CURRENT);
        if(requested!=a->cfg.sample_selector){
            const eif_smp_ident member=a->held_temp;
            const uint32_t owner=a->owner_key;
            const uint64_t incarnation=a->owner_incarnation;
            const unsigned calls=a->hook.original_calls,verified=a->swap_verified,unwitnessed=a->swap_unwitnessed;
            const int result=eif_tmpad_route(a,record,path);
            cand_log("TMP-EXPERIMENT SWAP owner=%u incarnation=%llu temp=%u generation=%u requested=%u result=%d status=%u departure=%u hold=%u originals=%u verified=%u unwitnessed=%u",
                     owner,(unsigned long long)incarnation,member.id,member.generation,requested,result,(unsigned)a->hook.last_status,
                     (unsigned)a->departure,a->hold_open,a->hook.original_calls-calls,a->swap_verified-verified,a->swap_unwitnessed-unwitnessed);
            tmp_experiment_end();
            return result;
        }
    }
#endif
    return eif_tmpad_route(a,record,path);
}
static int pair_tmpsite_fresh(uint8_t* record){return pair_tmpsite_request(record,SW_PATH_FRESH);}
static int pair_tmpsite_existing(uint8_t* record){return pair_tmpsite_request(record,SW_PATH_EXISTING);}
static uint64_t pair_tmpsite_spawn(uint32_t key,uint64_t resource){return pair_tmp_adapter?eif_tmpad_spawn(pair_tmp_adapter,key,resource):resource;}
static void pair_tmpsite_handoff(uint32_t owner,uint32_t member){if(pair_tmp_adapter)eif_tmpad_handoff(pair_tmp_adapter,owner,member);}
static uint32_t pair_tmpsite_incoming(uint32_t selector,uint32_t row){return pair_tmp_adapter?eif_tmpad_consumer(pair_tmp_adapter,selector,row,0):0u;}
static uint64_t pair_tmpsite_resource(uint64_t resource){return pair_tmp_adapter?eif_tmpad_resource(pair_tmp_adapter,resource):resource;}
static uint32_t pair_tmpsite_admitted(uint32_t selector){return pair_tmp_adapter?eif_tmpad_admitted(pair_tmp_adapter,selector):0u;}
static uint32_t pair_tmpsite_final(uint32_t selector,uint32_t row){return pair_tmp_adapter?eif_tmpad_consumer(pair_tmp_adapter,selector,row,1):0u;}

/* One 4096-byte block anchored at the highest RAW window (every raw window must reach it with rel32); 16 bytes per relay. */
static void* pair_tmpsite_alloc(void* ctx,uintptr_t near_address,size_t bytes)
{
    (void)ctx;
    if(!pair_tmp_relay_block){
        uintptr_t anchor=pair_tmp_startup_game;uint32_t highest=0;
        (void)near_address;
        for(unsigned i=0;i<EIF_TMPSITE_COUNT;++i)if(!EIF_TMPSITE_IS_MANAGED(i)&&eif_tmp_sites[i].rva>highest)highest=eif_tmp_sites[i].rva;
        if(!anchor||!highest)return NULL;
        pair_tmp_relay_block=gp_alloc_near(anchor+highest,4096);
        if(!pair_tmp_relay_block)return NULL;
    }
    if(pair_tmp_relay_used+bytes>4096)return NULL;
    pair_tmp_relay_used+=bytes;
    return pair_tmp_relay_block+pair_tmp_relay_used-bytes;
}
static int pair_tmpsite_write(void* ctx,uintptr_t at,const void* bytes,size_t n)
{
    DWORD old,ignored;int ok;
    (void)ctx;
    if((uint8_t*)at>=pair_tmp_relay_block&&(uint8_t*)at<pair_tmp_relay_block+4096){ /* relay block: still writable until sealed */
        __try{memcpy((void*)at,bytes,n);ok=1;}__except(EXCEPTION_EXECUTE_HANDLER){ok=0;}
        (void)old;(void)ignored;
        return ok;
    }
    return ewi_write(at,(const unsigned char*)bytes,(uint32_t)n);
}
static int pair_tmpsite_seal(void* ctx)
{
    DWORD old;
    (void)ctx;
    return pair_tmp_relay_block&&VirtualProtect(pair_tmp_relay_block,4096,PAGE_EXECUTE_READ,&old)&&
           FlushInstructionCache(GetCurrentProcess(),pair_tmp_relay_block,4096);
}
static int pair_tmpsite_pause(void* ctx){(void)ctx;return pause_reserve_for_process(&pair_tmp_pause,8)&&acquire_holds(&pair_tmp_pause,0,0);}
static void pair_tmpsite_resume(void* ctx){(void)ctx;release_holds(&pair_tmp_pause);}
/* A held thread may not stand inside any window about to change. */
static int pair_tmpsite_resident(void* ctx,uintptr_t game)
{
    (void)ctx;
    for(unsigned i=0;i<pair_tmp_pause.count;++i){CONTEXT context={0};
        if(!pair_tmp_pause.held[i]||!pair_tmp_pause.suspended[i])continue;
        context.ContextFlags=CONTEXT_CONTROL;
        if(!GetThreadContext(pair_tmp_pause.held[i],&context))return 1;
        for(unsigned s=0;s<EIF_TMPSITE_COUNT;++s)
            if(!EIF_TMPSITE_IS_MANAGED(s)&&(uintptr_t)context.Rip>game+eif_tmp_sites[s].rva&&(uintptr_t)context.Rip<game+eif_tmp_sites[s].rva+eif_tmp_sites[s].length)return 1;
    }
    return 0;
}
/* The provider image must never be unloaded once a window can reach a relay (and after an UNCERTAIN rollback it may still be reachable). */
static int pair_tmpsite_pin(void* ctx)
{
    HMODULE pinned=NULL;
    (void)ctx;
    return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN|GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,(LPCWSTR)(void*)&pair_tmpsite_pin,&pinned)&&pinned!=NULL;
}
static int pair_tmpsite_register_unwind(void* ctx,uintptr_t base,void* table,unsigned count){(void)ctx;return RtlAddFunctionTable((PRUNTIME_FUNCTION)table,(DWORD)count,(DWORD64)base)!=FALSE;}
static void pair_tmpsite_unregister_unwind(void* ctx,void* table){(void)ctx;(void)RtlDeleteFunctionTable((PRUNTIME_FUNCTION)table);}
/* EIF-SAMPLES-022: THE startup plan. Called exactly once, from cand_install_hooks (the original provider startup, on the game-thread tick, outside the
 * loader lock and outside GAME_LOADED), right after the 13 managed registrations were attempted. It coordinates two halves and publishes readiness only when
 * BOTH succeeded:
 *   (a) managed: extra_sdk_install already registered XR_IN/XR_LABEL/XR_PENDING (the three bridges that now also route the admitted temporary) with every other
 *       managed hook through api->hook, which chains with any other mod's hook at that address and keeps its priority. Nothing is re-inspected here: the plan
 *       consumes only that call's own outcome (managed_ok, ready, the three installed bits) and the label temporary continuation that cand_install_hooks set.
 *   (b) raw: the remaining disjoint private windows (EIF_TMPSITE_RAW_COUNT, never the three managed ones), all-or-none, through the unchanged installer
 *       (pinned bytes, unwind pins, relay/unwind registration, pause + residency + re-read under the hold, rollback).
 * Order is managed first. If (a) failed or is partial, (b) is not attempted (zero game writes). If (b) refuses, the managed hooks stay forwarding-only (the temporary
 * route is gated by the published flag, which stays 0) and the adapter never becomes ready; stock behavior is whatever the installed hooks forward. Hooks of other
 * mods are never touched, unhooked or reordered; there is no 'EIF must be alone' condition. F6 never installs and never inspects any chain: it only reads
 * pair_tmp_startup_published. No retry. Returns 1 only when readiness was published by this call. */
#define PAIR_TMP_BRIDGE_BITS ((1u<<XR_IN)|(1u<<XR_LABEL)|(1u<<XR_PENDING)|(1u<<XR_DESIRED))
#ifdef EIF_TEST_TMP_ORIGINAL
/* HOST only. Runs INSIDE the one real startup call, after it is claimed and before any input is evaluated, so the fixture can author the retained image bytes,
 * the stock unwind/handler spans and any specific fault BEFORE the one-shot plan reads them, and can alter the managed inputs. Defined by the owner-host fixture. */
static void w022_before_startup(int* managed_ok,unsigned* installed_mask,unsigned* install_ready,uintptr_t* game,size_t* game_size);
#endif
static const char* pair_tmp_site_why_name(unsigned why)
{
    static const char* const names[]={"NONE","ONCE","ARGUMENT","IMAGE","BYTES","RELAY","REACH","WRITE","ROLLBACK","HOLD","RESIDENT","CHANGED","UNWIND","HANDLER","OWNER","REGISTER"};
    return why<sizeof names/sizeof names[0]?names[why]:"UNKNOWN";
}
static int pair_tmp_startup_plan(int managed_ok,unsigned installed_mask,unsigned install_ready,uintptr_t game,size_t game_size)
{
    EifTmpInstallOps ops;EifTmpSiteEntries entries;EifTmpSiteResult result;const char* skipped=NULL;
    if(InterlockedCompareExchange(&pair_tmp_startup_claimed,1,0))return 0;
#ifdef EIF_TEST_TMP_ORIGINAL
    w022_before_startup(&managed_ok,&installed_mask,&install_ready,&game,&game_size);
#endif
    if(!managed_ok||!install_ready)skipped="managed_partial_or_failed";                                       /* managed half failed or partial */
    else if((installed_mask&PAIR_TMP_BRIDGE_BITS)!=PAIR_TMP_BRIDGE_BITS||!extra_runtime_temporary[XR_LABEL]||!extra_runtime_temporary[XR_DESIRED])skipped="routed_bridge_or_label_continuation_missing";
    else if(!game||game_size<0x347cef8)skipped="image_range";
    if(skipped){
        cand_log("TMP-STARTUP plan=not_attempted reason=%s managed=%d ready=%u mask=0x%x game_size=0x%llx written=0 published=0",skipped,managed_ok,install_ready,installed_mask,
                 (unsigned long long)game_size);
        return 0;
    }
    pair_tmp_startup_game=game;
    memset(&ops,0,sizeof ops);memset(&entries,0,sizeof entries);
    ops.alloc_near=pair_tmpsite_alloc;ops.write=pair_tmpsite_write;ops.seal=pair_tmpsite_seal;
    ops.pin=pair_tmpsite_pin;ops.register_unwind=pair_tmpsite_register_unwind;ops.unregister_unwind=pair_tmpsite_unregister_unwind;ops.pause=pair_tmpsite_pause;ops.resume=pair_tmpsite_resume;ops.resident=pair_tmpsite_resident;
    entries.fresh=pair_tmpsite_fresh;entries.existing=pair_tmpsite_existing;entries.spawn=pair_tmpsite_spawn;
    entries.handoff=pair_tmpsite_handoff;entries.consumer_incoming=pair_tmpsite_incoming;entries.consumer_final=pair_tmpsite_final;entries.admitted=pair_tmpsite_admitted;entries.resource=pair_tmpsite_resource;
#ifdef EIF_TMP_OBSERVE
    entries.observe_lookup=pair_tmpsite_observe_lookup;entries.observe_spawn=pair_tmpsite_observe_spawn;
#endif
    result=eif_tmpsite_install(&pair_tmp_sites,game,game_size,&ops,&entries);
    if(!InterlockedExchange((volatile LONG*)&pair_tmp_sites_log_once,1))
        cand_log("TMP-SITES result=%u why=%u site=%u written=%u rolled_back=%u of=%u retained=%d",(unsigned)result,(unsigned)pair_tmp_sites.why,   /* field order unchanged; of= is the RAW plan size, the 3 managed windows are named on the TMP-STARTUP line */
                 pair_tmp_sites.failed_site,pair_tmp_sites.written,pair_tmp_sites.rolled_back,pair_tmp_sites.planned,pair_tmp_sites.retained);
    if(result==EIF_TMPSITE_APPLIED&&pair_tmp_sites.written==pair_tmp_sites.planned){
        InterlockedExchange(&pair_tmp_startup_published,1);
#ifdef EIF_TEST_TMP_GRIP_OBSERVE
        tmp_grip_probe_install(game,game_size);
#endif
        cand_log("TMP-STARTUP plan=ok managed=1 ready=%u mask=0x%x raw_result=APPLIED raw_why=NONE(0) written=%u/%u managed_windows=%u published=1",install_ready,installed_mask,
                 pair_tmp_sites.written,pair_tmp_sites.planned,(unsigned)(EIF_TMPSITE_COUNT-pair_tmp_sites.planned));
        return 1;
    }
    /* the ACTUAL installer outcome, never a plan-local code */
    cand_log("TMP-STARTUP plan=raw_not_published managed=1 ready=%u mask=0x%x raw_result=%s raw_why=%s(%u) site=%u written=%u/%u rolled_back=%u retained=%d published=0",install_ready,installed_mask,
             result==EIF_TMPSITE_APPLIED?"APPLIED_COUNT_MISMATCH":result==EIF_TMPSITE_UNCERTAIN?"UNCERTAIN":"REFUSED",pair_tmp_site_why_name((unsigned)pair_tmp_sites.why),(unsigned)pair_tmp_sites.why,
             pair_tmp_sites.failed_site,pair_tmp_sites.written,pair_tmp_sites.planned,pair_tmp_sites.rolled_back,pair_tmp_sites.retained);
    return 0;
}
#endif
