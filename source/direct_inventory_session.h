/* ONE shared direct-inventory session (USS-RESEARCH-DEPUTY-065). OFFLINE component: it links no patch, calls no native function and never
 * installs anything. It only COMPOSES accepted modules through their real interfaces:
 *
 *   authority   : the single ExtraSlotState lives in session.runtime.extra (direct_pickup_runtime.h -> adapter -> transaction). The acquisition
 *                 adapter, the selection entry, the bridge query and the active-call binding all point at THAT object.
 *   thread/epoch: the SDK tick that first reaches dis_tick fixes the owner thread (never inferred from a pickup); the epoch is fixed at init and
 *                 lives in epoch_cell, which the active-call scope borrows. Neither changes afterwards.
 *   capture     : every consumer capture is for an EXPLICIT member passed by value into a private copy of the platform reader. The shared
 *                 runtime.platform.member is never written, so it can never silently retarget a consumer.
 *   startup     : pickup (5-byte E8 at 97CB47) and active-member (7-byte at 128649A) patches belong to DIFFERENT accepted providers with
 *                 different registries. The session never installs either; it records each provider's result from its real state objects,
 *                 checks the fixed ranges and relay blocks for cross-family overlap, and treats anything but a clean dormant result as "never
 *                 activate". Patch success is only one input to activation, never the activation.
 *   activation  : dis_activate (owner thread only) requires clean startup for both families, a BOUND registration whose token/handle/epoch/
 *                 owner agree, a fresh capture of the BOUND member that is still the registered one, and the concrete native-readiness query;
 *                 only then does it call active_call_bind_dormant and active_call_arm. One attempt, no retry.
 *   retirement  : dis_retire disables the resolver via active_call_retire BEFORE any borrowed storage may be reused; a busy helper keeps the
 *                 storage reserved until a later poll sees it drained. Nothing waits or spins here and foreign registrations are untouched.
 * Not done here: no hook is installed, no BF0950/A93E90 role change, no selector 9 to events, no automatic selection, no HUD/ADS/placement. */
#ifndef USS_DIRECT_INVENTORY_SESSION_H
#define USS_DIRECT_INVENTORY_SESSION_H
#ifndef USS_ACTIVE_CALLER_ASSIGNMENT
#error The accepted active-member family is the 7-byte caller-assignment variant; define USS_ACTIVE_CALLER_ASSIGNMENT before including.
#endif
#include "direct_pickup_runtime.h"
#include "extra_selection_entry.h"
#include "extra_runtime_bridge.h"
#include "active_member_call_binding.h"
#include "pickup_provider.h"
#include "startup_game_provider.h"

typedef enum DisReason {
    DIS_OK=0,DIS_BAD_ARGUMENT,DIS_STARTUP,DIS_WRONG_THREAD,DIS_RETIRED,DIS_NOT_MISSION,DIS_NOT_BOUND,DIS_EPOCH,DIS_REGISTRATION,
    DIS_CAPTURE_FAILED,DIS_IDENTITY,DIS_NATIVE_NOT_READY,DIS_BIND_FAILED,DIS_ARM_FAILED,DIS_ALREADY_ATTEMPTED
} DisReason;
enum { DIS_DORMANT=0,DIS_ACTIVE=1,DIS_RETIRED_STATE=2 };
typedef int (*DisCapture)(void* user,uint32_t member,ExtraPlatformCapture* out);
/* What the session remembers about one startup family; every field is copied from that family's own accepted state objects. */
typedef struct DisFamily {
    unsigned noted,clean;enum StartupPhase phase;
    uintptr_t site,relay;unsigned site_bytes;
} DisFamily;
typedef struct DirectInventorySession {
    DpRuntime runtime;                      /* MUST stay first: observer ops.user is the DpRuntime pointer, which then equals the session pointer */
    ExtraSelectionEntry entry;              /* the one selection entry; .thread == owner thread, set once */
    uint64_t epoch_cell;                    /* immutable epoch storage, borrowed (by pointer) by the active-call scope */
    DisCapture capture;void* capture_user;  /* optional evidence source (own-process fixtures); NULL = extra_platform_capture on a private copy */
    DisFamily pickup,active;
    volatile LONG thread_set,startup_latched,bind_attempted,activation,retired,drained;
    uint32_t thread;DisReason last_reason;
} DirectInventorySession;
_Static_assert(offsetof(DirectInventorySession,runtime)==0,"session must start with its DpRuntime");

enum { DIS_RELAY_BYTES=4096 };
/* Half-open ranges [start,start+bytes). dis_range_ok rejects empty, null and wrapping ranges first, so the overlap test cannot be fooled by overflow. */
static inline int dis_range_ok(uint64_t start,uint64_t bytes){return bytes&&start&&start<=UINT64_MAX-bytes;}
static inline int dis_overlap(uint64_t a,uint64_t a_bytes,uint64_t b,uint64_t b_bytes)
{return dis_range_ok(a,a_bytes)&&dis_range_ok(b,b_bytes)&&a<b+b_bytes&&b<a+a_bytes;}
/* Fixed cross-family check: the two patch sites, the two relay blocks, and each site against the other family's relay. */
static inline int dis_families_disjoint(const DisFamily* pickup,const DisFamily* active)
{
    if(!pickup||!active||!dis_range_ok(pickup->site,pickup->site_bytes)||!dis_range_ok(active->site,active->site_bytes)||
       !dis_range_ok(pickup->relay,DIS_RELAY_BYTES)||!dis_range_ok(active->relay,DIS_RELAY_BYTES))return 0;
    return !dis_overlap(pickup->site,pickup->site_bytes,active->site,active->site_bytes)&&
           !dis_overlap(pickup->relay,DIS_RELAY_BYTES,active->relay,DIS_RELAY_BYTES)&&
           !dis_overlap(pickup->site,pickup->site_bytes,active->relay,DIS_RELAY_BYTES)&&!dis_overlap(active->site,active->site_bytes,pickup->relay,DIS_RELAY_BYTES);
}
static inline int dis_pause_clean(const Pause* p)
{return p&&!p->count&&!p->failure&&!p->release_failure&&!p->release_failures&&!p->lost_holds;}
/* "Clean" = the accepted provider finished APPLIED_DORMANT, published its forward target before the one commit, released every hold,
 * and (active family) the concrete binding-readiness query agrees. A refused/uncertain/partial/retained-hold result is never clean. */
static inline int dis_pickup_clean(const PickupProvider* p,const StartupSetup* s,unsigned exception)
{
    return p&&s&&p->spec&&s->phase==STARTUP_APPLIED_DORMANT&&s->patch_may_exist&&s->resources_may_exist&&!exception&&dis_pause_clean(&p->pause)&&
        p->commits==1&&p->resumes==1&&p->published_before_commit==1&&p->relay&&p->site&&p->original&&
        (uintptr_t)dp_pickup_native_target==p->original&&p->site==p->reader.game+p->spec->site_rva;
}
static inline int dis_active_clean(const GameProvider* p,const StartupSetup* s,unsigned exception)
{
    return p&&s&&s->phase==STARTUP_APPLIED_DORMANT&&s->patch_may_exist&&s->resources_may_exist&&!exception&&dis_pause_clean(&p->pause)&&
        p->commits==1&&p->resumes==1&&p->relay&&
        active_call_native_ready(p->reader.game,p->reader.size,p->reader.game+0xfd9d40);
}
static inline int dis_init(DirectInventorySession* s,const ExtraPlatformReader* platform,const DpPolicy* policy,uint64_t expected_return,uint64_t handle)
{
    if(!s||!platform||!platform->epoch)return 0;
    memset(s,0,sizeof(*s));s->epoch_cell=platform->epoch;                       /* immutable from here on */
    return dpr_init(&s->runtime,platform,policy,expected_return,handle);
}
/* Record one family's startup result. First call per family wins (the providers are one-shot; no retry). Returns the clean verdict. */
static inline int dis_note_pickup(DirectInventorySession* s,const PickupProvider* p,const StartupSetup* setup,unsigned exception)
{
    if(!s||!p||!setup||s->pickup.noted)return 0;
    s->pickup=(DisFamily){1,(unsigned)dis_pickup_clean(p,setup,exception),setup->phase,p->site,p->relay,5};return (int)s->pickup.clean;
}
static inline int dis_note_active(DirectInventorySession* s,const GameProvider* p,const StartupSetup* setup,unsigned exception)
{
    if(!s||!p||!setup||s->active.noted)return 0;
    s->active=(DisFamily){1,(unsigned)dis_active_clean(p,setup,exception),setup->phase,p->reader.game+STARTUP_PATCH_RVA,p->relay,STARTUP_PATCH_BYTES};return (int)s->active.clean;
}
static inline int dis_startup_ok(const DirectInventorySession* s)
{return s&&s->pickup.noted&&s->pickup.clean&&s->active.noted&&s->active.clean&&dis_families_disjoint(&s->pickup,&s->active);}
static inline unsigned dis_thread_id(void* user){(void)user;return GetCurrentThreadId();}
/* The private platform reader a capture uses: a COPY of the session's, pinned to the explicit member. The shared reader is never written. */
static inline void dis_pin_platform(const DirectInventorySession* s,uint32_t member,ExtraPlatformReader* out)
{
    *out=s->runtime.platform;
    out->member=member;
}
/* The ONLY capture entry. The member is an argument; a private copy of the platform reader is pinned to it. */
static inline int dis_capture_member_report(void* user,uint32_t member,ExtraPlatformCapture* out,const char** why)
{
    DirectInventorySession* s=(DirectInventorySession*)user;ExtraPlatformReader local;
    if(why)*why="ARGUMENT";
    if(!s||!out||!member||member==UINT32_MAX)return 0;
    if(s->capture){int result=s->capture(s->capture_user,member,out);if(why)*why=result?NULL:"PROVIDER_CAPTURE_FAILED";return result;}
    dis_pin_platform(s,member,&local);
    {int result=extra_platform_capture(&local,out);if(why)*why=local.failure;return result;}
}
/* Fresh capture of the member the ONE registration is bound to; refuses anything else. */
static inline int dis_capture_bound_report(DirectInventorySession* s,ExtraPlatformCapture* out,const char** why)
{
    uint32_t member;
    if(why)*why="NOT_BOUND";
    if(!s||!out||s->runtime.extra.phase!=EXTRA_BOUND)return 0;
    member=s->runtime.extra.evidence.member.entity;
    if(!dis_capture_member_report(s,member,out,why))return 0;
    if(!out->valid||!out->evidence.complete||out->evidence.member.entity!=member){if(why)*why="BOUND_RESULT_INVALID";return 0;}
    return 1;
}
static inline int dis_capture_member(void* user,uint32_t member,ExtraPlatformCapture* out){return dis_capture_member_report(user,member,out,NULL);}
static inline int dis_capture_bound(DirectInventorySession* s,ExtraPlatformCapture* out){return dis_capture_bound_report(s,out,NULL);}

static inline int dis_pickup_current_sample(DirectInventorySession* s,const DpaSample* sample)
{
 if(s->runtime.pickup_current)return s->runtime.pickup_current(s->runtime.pickup_user,sample);
 return dpa_same_owner(&s->runtime.adapter,sample)&&dp_verify_post(&s->runtime.adapter.transaction,&sample->pickup)==DP_OK;
}
static inline int dis_bridge_capture(void* user,ExtraSlotEvidence* evidence)   /* extra_platform_bridge_capture contract, bound-member pinned */
{
    DirectInventorySession* s=user;ExtraPlatformCapture capture;DpaSample sample;
    if(!evidence||!dis_capture_bound(s,&capture)||capture.evidence.parent!=capture.inventory.avatar)return 0;
    if(s->runtime.pickup_current){
        if(!dpo_sample_from_capture(&capture,&sample)||!dis_pickup_current_sample(s,&sample))return 0;
    }else if(!capture.interaction_admissible)return 0;
    *evidence=capture.evidence;return 1;
}
/* SDK tick. Replaces dpr_tick as the registered callback; the first call fixes the owner thread, the entry thread and the pinned capture. */
static inline void dis_poll_retire(DirectInventorySession* s);
static inline void dis_tick(HfMod* mod,float dt,void* user)
{
    DirectInventorySession* s=(DirectInventorySession*)user;
    if(!s)return;
    dpr_tick(mod,dt,&s->runtime);
    if(!InterlockedCompareExchange(&s->thread_set,0,0)&&dpr_owner(&s->runtime)){
        s->thread=GetCurrentThreadId();s->entry.thread=s->thread;
        s->runtime.observer.ops.capture=dis_capture_member;                         /* ops.user is already &runtime == s */
        InterlockedExchange(&s->thread_set,1);
    }
    if(s->runtime.retired&&!InterlockedCompareExchange(&s->retired,0,0)){
        InterlockedExchange(&s->retired,1);InterlockedExchange(&s->activation,DIS_RETIRED_STATE);(void)active_call_retire();
    }
    dis_poll_retire(s);
}
static inline void dis_bridge_runtime(DirectInventorySession* s,ExtraBridgeRuntime* out)
{
    memset(out,0,sizeof(*out));
    out->state=&s->runtime.extra;out->entry=&s->entry;out->user=s;out->capture=dis_bridge_capture;out->thread_id=dis_thread_id;
    out->enabled=(unsigned)(InterlockedCompareExchange(&s->activation,0,0)==DIS_ACTIVE);   /* script/continuation/selector readers: not wired (separate layer) */
}
static inline unsigned dis_query(DirectInventorySession* s,unsigned kind,ExtraRegisterFrame* frame)
{ExtraBridgeRuntime r;dis_bridge_runtime(s,&r);return extra_runtime_query(&r,kind,frame);}
/* A bound registration alone cannot issue/finish extra selection while its
 * shared resolver is dormant or retired. Check before reading or mutating it. */
static inline int dis_selection_ready(const DirectInventorySession* s)
{
    return s&&InterlockedCompareExchange((volatile LONG*)&s->activation,0,0)==DIS_ACTIVE&&
        !s->runtime.retired&&!InterlockedCompareExchange((volatile LONG*)&s->retired,0,0)&&
        InterlockedCompareExchange((volatile LONG*)&s->thread_set,0,0)&&dpr_owner(&s->runtime)&&GetCurrentThreadId()==s->thread;
}
/* Selection adapter entry points over the one slot and one entry. They request nothing from the game and are not wired to any trigger. */
static inline unsigned dis_entry_begin(DirectInventorySession* s,uint32_t requested,uint64_t* token)
{
    ExtraPlatformCapture capture;
    if(token)*token=0;
    if(!token||!dis_selection_ready(s)||!dis_capture_bound(s,&capture))return EXTRA_ENTRY_REFUSE;
    return extra_entry_begin(&s->entry,&s->runtime.extra,&capture.evidence,GetCurrentThreadId(),capture.inventory.roots[2],capture.inventory.avatar,requested,token);
}
static inline int dis_entry_finish(DirectInventorySession* s,uint64_t token)
{
    ExtraPlatformCapture capture;
    if(!dis_selection_ready(s)||!dis_capture_bound(s,&capture))return 0;
    return extra_entry_finish(&s->entry,&s->runtime.extra,&capture.evidence,GetCurrentThreadId(),token,capture.inventory.active_selector,capture.inventory.held);
}
static inline int dis_active_context(DirectInventorySession* s,ActiveMemberSdk* ctx)
{
    const ExtraPlatformReader* p;
    if(!s||!ctx||!s->runtime.api||!s->runtime.api->session)return 0;
    memset(ctx,0,sizeof(*ctx));p=&s->runtime.platform;
    ctx->slot=&s->runtime.extra;ctx->scope.api=s->runtime.api;ctx->scope.mod=s->runtime.mod;
    ctx->scope.game=p->game;ctx->scope.exe=p->exe;ctx->scope.game_size=p->game_size;ctx->scope.exe_size=p->exe_size;
    ctx->scope.epoch=&s->epoch_cell;ctx->scope.thread=s->thread;ctx->scope.thread_id=dis_thread_id;
    s->runtime.api->session(s->runtime.mod,&ctx->scope.armed_session);return 1;
}
/* Activation gate. Completed-pickup freshness may retire only its own stale
 * registration; otherwise checks are read-only until accepted calls at the end; a refusal changes nothing and consumes no attempt, except
 * that once the one-shot active-call binding has been attempted it is never retried. */
static inline DisReason dis_activate(DirectInventorySession* s)
{
    ExtraPlatformCapture capture;DpaSample sample;ActiveMemberSdk context;const ExtraSlotState* slot;DisReason why=DIS_OK;uintptr_t target;
    if(!s)return DIS_BAD_ARGUMENT;
    slot=&s->runtime.extra;
    if(InterlockedCompareExchange(&s->activation,0,0)==DIS_ACTIVE)why=DIS_ALREADY_ATTEMPTED;
    else if(!dis_startup_ok(s))why=DIS_STARTUP;
    else if(!InterlockedCompareExchange(&s->thread_set,0,0)||!dpr_owner(&s->runtime)||GetCurrentThreadId()!=s->thread)why=DIS_WRONG_THREAD;
    else if(s->runtime.retired||InterlockedCompareExchange(&s->retired,0,0))why=DIS_RETIRED;
    else if(s->runtime.api->game_state(s->runtime.mod)!=HF_STATE_MISSION)why=DIS_NOT_MISSION;
    else if(s->runtime.adapter.transaction.phase!=DP_BOUND||slot->phase!=EXTRA_BOUND)why=DIS_NOT_BOUND;
    else if(!s->epoch_cell||s->epoch_cell!=s->runtime.platform.epoch||slot->evidence.owner.instance.session!=s->epoch_cell)why=DIS_EPOCH;
    else if(!slot->registration||slot->registration!=s->runtime.adapter.bound_registration||slot->registration!=s->runtime.adapter.transaction.current.registration||
            slot->handle!=s->runtime.adapter.handle)why=DIS_REGISTRATION;
    else if(!dis_capture_bound(s,&capture)||!dpo_sample_from_capture(&capture,&sample))why=DIS_CAPTURE_FAILED;
    else if(!dis_pickup_current_sample(s,&sample)||
            !extra_slot_current(slot,&capture.evidence)||!dp_extra_visible(&s->runtime.adapter.transaction))why=DIS_IDENTITY;
    else{
        target=s->runtime.platform.game+0xfd9d40;
        if(!active_call_native_ready(s->runtime.platform.game,s->runtime.platform.game_size,target))why=DIS_NATIVE_NOT_READY;
        else if(InterlockedCompareExchange(&s->bind_attempted,1,0))why=DIS_ALREADY_ATTEMPTED;                       /* the global binding is one-shot */
        else if(!dis_active_context(s,&context)||!active_call_bind_dormant(&context,target))why=DIS_BIND_FAILED;
        else if(!active_call_arm(s->epoch_cell,slot->registration))why=DIS_ARM_FAILED;
        else InterlockedExchange(&s->activation,DIS_ACTIVE);
    }
    s->last_reason=why;return why;
}
/* Retire: disable the resolver FIRST (any thread), then retire only THIS adapter's own registration on the owner thread. Returns 1 only when the
 * active-call helper is drained; on 0 the borrowed storage (this struct, its slot/epoch cells) must stay untouched and a later poll decides. */
static inline int dis_retire(DirectInventorySession* s)
{
    int drained;
    if(!s)return 0;
    InterlockedExchange(&s->retired,1);InterlockedExchange(&s->activation,DIS_RETIRED_STATE);
    drained=active_call_retire();
    if(drained)InterlockedExchange(&s->drained,1);
    if(dpr_owner(&s->runtime))(void)dpa_stop(&s->runtime.adapter,DPA_EVIDENCE,GetTickCount64());   /* ownership-checked: foreign registrations untouched */
    return drained;
}
static inline void dis_poll_retire(DirectInventorySession* s)
{
    if(s&&InterlockedCompareExchange(&s->retired,0,0)&&!InterlockedCompareExchange(&s->drained,0,0)&&active_call_retire())InterlockedExchange(&s->drained,1);
}
static inline int dis_storage_reusable(const DirectInventorySession* s)
{return s&&InterlockedCompareExchange((volatile LONG*)&s->retired,0,0)&&InterlockedCompareExchange((volatile LONG*)&s->drained,0,0);}
#endif
