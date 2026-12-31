/* Private one-experiment runtime composition. No patch installation or native call here.
 * Only the supported SDK tick establishes ownership. Hooks do not log or allocate.
 * Arm is an explicit owner-thread decision, never inferred from a pickup. */
#ifndef USS_DIRECT_PICKUP_RUNTIME_H
#define USS_DIRECT_PICKUP_RUNTIME_H
#include <windows.h>
#include "direct_pickup_observer.h"
#include "pickup_callback_admission.h"

enum { DPR_EVENTS=64, DPR_DRAIN=8, DPR_BEFORE=1,DPR_AFTER=2,DPR_PHASE=3,DPR_FOREIGN=4 };
typedef struct DprEvent {
    uint64_t tick,manager,caller,native_return,resource;
    uint32_t actor,member,role,fifth,thread,route,phase,reason,kind,observer_reason,capture_member;
    const char* capture_failure; /* reader-owned static literal, never a transient buffer */
} DprEvent;
typedef struct DprJournal {
    volatile LONG lock,dropped;
    unsigned first,count;
    DprEvent records[DPR_EVENTS];
} DprJournal;
/* A nonblocking bounded journal: overlapping writer/drain loses a record and counts it,
 * rather than waiting inside the native function. Full capacity retains newest records. */
static inline void dpr_record(DprJournal* j,const DprEvent* e)
{
    unsigned at;
    if(InterlockedCompareExchange(&j->lock,1,0)){InterlockedIncrement(&j->dropped);return;}
    if(j->count==DPR_EVENTS){j->first=(j->first+1)%DPR_EVENTS;--j->count;InterlockedIncrement(&j->dropped);}
    at=(j->first+j->count)%DPR_EVENTS;j->records[at]=*e;++j->count;
    InterlockedExchange(&j->lock,0);
}
static inline unsigned dpr_take(DprJournal* j,DprEvent* out,unsigned capacity)
{
    unsigned n=0;
    if(InterlockedCompareExchange(&j->lock,1,0))return 0;
    while(n<capacity&&j->count){out[n++]=j->records[j->first];j->first=(j->first+1)%DPR_EVENTS;--j->count;}
    InterlockedExchange(&j->lock,0);return n;
}
typedef struct DpRuntime {
    const HfApi* api;HfMod* mod;
    ExtraPlatformReader platform;
    ExtraSlotState extra;DpPickupAdapter adapter;DpObserver observer;
    DpPolicy policy;uint64_t expected_return,handle;
    volatile LONG owner_thread,ready,armed;
    unsigned prior_phase,seen_mission,retired;
    DprJournal journal;
    /* Optional composed driver; NULL preserves the established observer path.
     * Configure before arming, on the SDK-established owner thread. */
    NpaGuard* pickup_admission; /* immutable optional borrow domain, set before arm */
    unsigned (*pickup_tick)(void*);void (*pickup_retire)(void*);int (*pickup_current)(void*,const DpaSample*);void* pickup_user;
#ifdef EIF_SPLIT_RESIDENT_OWNER
    unsigned resident_owner;
#endif
} DpRuntime;
static inline uint64_t dpr_now(void* user){(void)user;return GetTickCount64();}
static inline unsigned dpr_thread(void* user){(void)user;return GetCurrentThreadId();}
static inline int dpr_capture(void* user,uint32_t member,ExtraPlatformCapture* out)
{
    DpRuntime* r=(DpRuntime*)user;
    r->platform.member=member;
    return extra_platform_capture(&r->platform,out);
}
static inline int dpr_eligible(void* user,const ExtraPlatformCapture* c)
{
    DpRuntime* r=(DpRuntime*)user;
    return c->valid&&binding_u64(c->evidence.descriptor)==r->platform.resource;
}
/* Initial configuration is immutable once callbacks/hooks can run. Caller provides
 * pinned module ranges, one experiment epoch and ONE explicit utility resource. */
static inline int dpr_init(DpRuntime* r,const ExtraPlatformReader* platform,
    const DpPolicy* policy,uint64_t expected_return,uint64_t handle)
{
    if(!r||!platform||!platform->api||!platform->mod||!policy||!expected_return||!handle||
       !platform->epoch||!platform->resource||!platform->api->log||!platform->api->game_state)return 0;
    memset(r,0,sizeof(*r));r->api=platform->api;r->mod=platform->mod;r->platform=*platform;
    r->policy=*policy;r->expected_return=expected_return;r->handle=handle;return 1;
}
static inline int dpr_owner(const DpRuntime* r)
{return r&&InterlockedCompareExchange((volatile LONG*)&r->ready,0,0)&&
    (unsigned)InterlockedCompareExchange((volatile LONG*)&r->owner_thread,0,0)==GetCurrentThreadId();}
/* Must be called from an already established SDK tick, after an explicit test
 * admission decision. Does not install a patch or authorize any extra native call. */
static inline int dpr_arm(DpRuntime* r)
{
    if(!dpr_owner(r)||r->retired||r->adapter.transaction.phase!=DP_NONE||
       r->api->game_state(r->mod)!=HF_STATE_MISSION)return 0;
    r->observer.enabled=1;InterlockedExchange(&r->armed,1);return 1;
}
static inline DprEvent dpr_event(DpRuntime* r,const DpPickupCallFrame* f,unsigned kind,uint64_t result)
{
    DprEvent e={0};e.kind=kind;e.tick=GetTickCount64();e.thread=GetCurrentThreadId();e.native_return=result;
    if(f){e.manager=f->manager;e.caller=f->caller_return;e.actor=(uint32_t)f->actor;e.member=(uint32_t)f->member;
        e.role=(uint32_t)f->original_role;e.fifth=(uint32_t)f->fifth_byte;e.route=(uint32_t)f->route;}
    if(dpr_owner(r)){e.phase=(unsigned)r->adapter.transaction.phase;e.reason=(unsigned)r->adapter.transaction_reason;
        e.observer_reason=(unsigned)r->observer.reason;e.capture_member=r->platform.member;e.capture_failure=r->platform.failure;
        if(f&&r->observer.last.pickup.member.entity==(uint32_t)f->member)
            e.resource=binding_u64(r->observer.last.pickup.descriptor);}
    return e;
}
static inline unsigned dpr_before(DpRuntime* r,const DpPickupCallFrame* f)
{
    unsigned route=0;DprEvent e;
    if(!r||!f)return 0;
    if(dpr_owner(r)&&InterlockedCompareExchange(&r->armed,0,0))route=dpo_before(&r->observer,f);
    e=dpr_event(r,f,dpr_owner(r)?DPR_BEFORE:DPR_FOREIGN,0);e.route=route;dpr_record(&r->journal,&e);return route;
}
static inline void dpr_after(DpRuntime* r,const DpPickupCallFrame* f,uint64_t result)
{
    DprEvent e;if(!r||!f)return;
    if(dpr_owner(r)&&InterlockedCompareExchange(&r->armed,0,0))dpo_after(&r->observer,f,result);
    e=dpr_event(r,f,dpr_owner(r)?DPR_AFTER:DPR_FOREIGN,result);dpr_record(&r->journal,&e);
}
/* SDK callback, not an event listener guessed to be on the game thread. Drain
 * at most eight events/update. Capture/binding is never invoked on another thread. */
static inline const char* dpr_phase_name(unsigned phase)
{
    switch(phase){case DP_NONE:return "NONE";case DP_RESERVED:return "RESERVED";case DP_ENTERED:return "ENTERED";
    case DP_PENDING_SETTLE:return "PENDING_SETTLE";case DP_BOUND:return "BOUND";case DP_TERMINAL:return "TERMINAL";}
    return "UNKNOWN";
}
static inline void dpr_tick_body(HfMod* mod,float dt,void* user)
{
    DpRuntime* r=(DpRuntime*)user;unsigned tid=GetCurrentThreadId(),n,i,state;DpObserverOps ops={0};DprEvent batch[DPR_DRAIN];
    (void)mod;(void)dt;if(!r)return;
    InterlockedCompareExchange(&r->owner_thread,(LONG)tid,0);
    if((unsigned)InterlockedCompareExchange(&r->owner_thread,0,0)!=tid)return;
    if(!InterlockedCompareExchange(&r->ready,0,0)){
        if(!dpa_init(&r->adapter,&r->extra,&r->policy,r->expected_return,tid))return;
        ops.user=r;ops.capture=dpr_capture;ops.eligible=dpr_eligible;ops.now=dpr_now;ops.thread=dpr_thread;
        dpo_init(&r->observer,&r->adapter,&ops,r->handle);InterlockedExchange(&r->ready,1);
        r->api->log(r->mod,"PICKUP-RUNTIME owner_callback_thread=%u dormant=1 journal=%llx bytes=%u layout=2 capacity=%u",tid,
            (unsigned long long)(uintptr_t)&r->journal,(unsigned)sizeof(r->journal),DPR_EVENTS);
    }
    state=r->api->game_state(r->mod);
    if(state==HF_STATE_MISSION)r->seen_mission=1;
    else if(r->seen_mission&&!r->retired
#ifdef EIF_SPLIT_RESIDENT_OWNER
            &&!r->resident_owner
#endif
            ){
        r->retired=1;InterlockedExchange(&r->armed,0);r->observer.enabled=0;
        (void)dpa_stop(&r->adapter,DPA_EVIDENCE,GetTickCount64());
        if(r->pickup_retire)r->pickup_retire(r->pickup_user);
    }
    if(InterlockedCompareExchange(&r->armed,0,0)){
        if(r->pickup_tick)(void)r->pickup_tick(r->pickup_user);else (void)dpo_tick(&r->observer);
        if((unsigned)r->adapter.transaction.phase!=r->prior_phase){DprEvent e=dpr_event(r,NULL,DPR_PHASE,0);dpr_record(&r->journal,&e);r->prior_phase=(unsigned)r->adapter.transaction.phase;}
    }
    n=dpr_take(&r->journal,batch,DPR_DRAIN);
    for(i=0;i<n;++i){const DprEvent* e=&batch[i];r->api->log(r->mod,
        "PICKUP-RUNTIME event=%u tick=%llu thread=%u member=%x actor=%x role=%u fifth=%u route=%u caller=%llx manager=%llx native_return=%llx resource=%llx phase=%s phase_id=%u reason=%u observer_reason=%u capture_member=%x last_capture_failure=%s dropped=%ld",
        e->kind,(unsigned long long)e->tick,e->thread,e->member,e->actor,e->role,e->fifth,e->route,
        (unsigned long long)e->caller,(unsigned long long)e->manager,(unsigned long long)e->native_return,
        (unsigned long long)e->resource,dpr_phase_name(e->phase),e->phase,e->reason,e->observer_reason,e->capture_member,e->capture_failure?e->capture_failure:"NONE",InterlockedCompareExchange(&r->journal.dropped,0,0));}
}
static inline void dpr_tick(HfMod* mod,float dt,void* user)
{
 DpRuntime* r=user;NpaTicket t={0};
 /* Before platform setup, retain original SDK owner-thread initialization. */
 if(!dpr_owner(r)||!r->pickup_admission){dpr_tick_body(mod,dt,user);return;}
 if(!npa_enter(r->pickup_admission,&t,NPA_CALLBACK))return;
 __try{dpr_tick_body(mod,dt,user);}__finally{(void)npa_leave(&t);}
}
static inline int dpr_register_tick(DpRuntime* r)
{
    if(!r||!r->api||r->api->version<6||
       r->api->size<offsetof(HfApi,on_game_thread)+sizeof(r->api->on_game_thread)||!r->api->on_game_thread)return 0;
    /* on_game_thread returns ONE on successful registration (unlike on()). */
    return r->api->on_game_thread(r->mod,dpr_tick,r)!=0;
}
#endif
