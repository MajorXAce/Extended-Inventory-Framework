/* Dormant pickup call-site provider (OFFLINE RESEARCH, not wired into any mod, no authorization to install).
 * Retargets ONE exact 5-byte CALL (E8 rel32) inside the game, `site -> target`, to a near FF25 relay that jumps to the root
 * five-argument bridge (dp_pickup_bridge). It is the pickup counterpart of startup_game_provider.h and reuses the same machinery:
 * startup_reader (pre-hold admission), hfcr_retarget (transaction/registry), owned_snapshot_pause (thread holds), near allocation.
 * It does NOT reuse the 7-byte active-assignment contract and does NOT edit any startup file.
 *
 * Rules this file keeps (same as the startup provider unless stated):
 *  - Everything that can allocate or log happens in `prepare`, BEFORE any thread is held. Inside the holds only raw Win32 is used.
 *  - Early empty roots / state NONE are ADMISSION evidence, NOT execution exclusion. The only exclusion is the thread holds,
 *    which cannot stop threads created afterwards and do not prove which thread runs the handler. Hot-game patch safety is NOT claimed.
 *  - The forward target (dp_pickup_native_target) is published BEFORE the first byte of the site changes and is never unpublished.
 *  - Install is DORMANT: the installed bridge forwards every call unchanged until an observer returns exactly 1 (the observers are
 *    separate; this file never enables routing). APPLIED/INDETERMINATE are never auto-unpatched, freed or retried; the relay block,
 *    the bridge, the observers and the target pointer must live for the whole process. */
#ifndef USS_PICKUP_PROVIDER_H
#define USS_PICKUP_PROVIDER_H
#include "startup_reader.h"
#include "owned_snapshot_pause.h"
#include "direct_pickup_call_bridge.h"

typedef struct PickupSpec {
    uint32_t site_rva,target_rva,return_rva;   /* E8 rel32 at site_rva whose target is target_rva; return_rva == site_rva+5 */
    const StartupPin* pins;unsigned pin_count; /* must contain a pin covering all 5 site bytes (including the opcode) */
} PickupSpec;
typedef struct PickupProvider {
    StartupReader reader;                      /* pre-hold: reads through HfApi */
    HfApi raw_api;StartupReader raw_reader;    /* under holds: raw process reads only */
    StartupWitness admitted;                   /* last pre-hold witness: source of build/event flags */
    const PickupSpec* spec;
    uintptr_t wrapper;                         /* address the relay jumps to: &dp_pickup_bridge */
    Pause pause;
    HfCallResearchState own_registry;HfCallResearchState* registry; /* one registry per provider by default; share one to get cross-provider overlap checks */
    uintptr_t relay,original,site;unsigned commits,resumes,published_before_commit;
    /* TEST ONLY hooks (NULL in production): after the holds are taken / right before the first byte is written. */
    void (*test_after_hold)(void*);void (*test_before_write)(void*);void* test_user;
    /* TEST ONLY: corrupt one byte right after the write to model a readback mismatch. */
    unsigned test_corrupt_after_write;
} PickupProvider;

static int pk_raw_read(uintptr_t at,void* out,size_t size)
{SIZE_T n=0;return ReadProcessMemory(GetCurrentProcess(),(void*)at,out,size,&n)&&n==size?0:1;}
static const char* pk_raw_build(void){return "";}
static uint32_t pk_raw_state(HfMod* m){(void)m;return HF_STATE_NONE;}
/* A spec is valid only if one pin covers the whole 5-byte site and the return address is the byte after the call. */
static int pickup_spec_valid(const PickupSpec* s)
{
    unsigned i;
    if(!s||!s->pins||!s->pin_count||s->pin_count>16||s->site_rva>UINT32_MAX-5||s->return_rva!=s->site_rva+5||!s->target_rva)return 0;
    for(i=0;i<s->pin_count;++i){
        const StartupPin* p=&s->pins[i];
        if(p->bytes&&p->length&&p->rva<=s->site_rva&&p->length<=64&&s->site_rva+5<=p->rva+p->length&&p->bytes[s->site_rva-p->rva]==0xe8)return 1;
    }
    return 0;
}
static void pickup_provider_init(PickupProvider* p,const HfApi* api,HfMod* mod,uintptr_t game,size_t size,const PickupSpec* spec,uintptr_t wrapper)
{
    memset(p,0,sizeof(*p));
    p->spec=spec;p->wrapper=wrapper;p->registry=&p->own_registry;
    if(!spec)return;
    p->reader=(StartupReader){api,mod,game,size,spec->pins,spec->pin_count,0};
    p->raw_api.size=sizeof(p->raw_api);p->raw_api.version=api?api->version:0;p->raw_api.read=pk_raw_read;p->raw_api.build_id=pk_raw_build;p->raw_api.game_state=pk_raw_state;
    p->raw_reader=(StartupReader){&p->raw_api,mod,game,size,spec->pins,spec->pin_count,0};
}
/* Use a registry shared with other call-retarget providers so overlapping sites are refused across providers. */
static void pickup_provider_share_registry(PickupProvider* p,HfCallResearchState* shared){if(p&&shared)p->registry=shared;}
/* Same inclusive reach rules as startup_game_provider.h (kept separate so no startup file changes). */
static int pk_near_bounds(uintptr_t site,size_t bytes,uintptr_t minimum,uintptr_t maximum,uintptr_t* low,uintptr_t* high)
{
    const uintptr_t reach=0x7ff00000u;
    if(!bytes||minimum>maximum||bytes-1>maximum-minimum||site<minimum||site>maximum||site>UINTPTR_MAX-5)return 0;
    *low=site-minimum>reach?site-reach:minimum;
    *high=maximum-site>reach?site+reach:maximum;
    if(*high>maximum-(bytes-1))*high=maximum-(bytes-1);
    return *low<=*high;
}
static int pk_align_up(uintptr_t value,uintptr_t granularity,uintptr_t* out)
{
    if(!granularity||(granularity&(granularity-1))||value>UINTPTR_MAX-(granularity-1))return 0;
    *out=(value+granularity-1)&~(granularity-1);return 1;
}
static uint8_t* pk_alloc_near(uintptr_t site,size_t bytes)
{
    SYSTEM_INFO si;MEMORY_BASIC_INFORMATION mbi;uintptr_t low,high,cursor;unsigned queries=0,attempts=0;
    GetSystemInfo(&si);
    if(!pk_near_bounds(site,bytes,(uintptr_t)si.lpMinimumApplicationAddress,(uintptr_t)si.lpMaximumApplicationAddress,&low,&high))return NULL;
    cursor=low;
    while(cursor<=high&&queries++<4096){uintptr_t base,end,candidate,start;uint8_t encoded[5];
        if(!VirtualQuery((void*)cursor,&mbi,sizeof(mbi)))break;
        base=(uintptr_t)mbi.BaseAddress;
        if(!mbi.RegionSize||mbi.RegionSize>UINTPTR_MAX-base)break;
        end=base+mbi.RegionSize;if(base>cursor||end<=cursor)break;
        start=base>cursor?base:cursor;
        if(mbi.State==MEM_FREE&&pk_align_up(start,si.dwAllocationGranularity,&candidate)&&candidate<=high&&candidate<end&&bytes<=end-candidate&&hfcr_encode(site,candidate,encoded)){
            void* got;
            if(attempts++==16)break;
            got=VirtualAlloc((void*)candidate,bytes,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);if(got)return got;
            if(candidate>UINTPTR_MAX-si.dwAllocationGranularity)break;
            cursor=candidate+si.dwAllocationGranularity;continue;
        }
        cursor=end;
    }
    return NULL;
}
/* The relay is exactly FF 25 00000000 <wrapper>: a pure jump through memory. It never touches rsp, registers or flags, so the bridge
 * sees the original return address and the relay is never on the stack (no unwind data needed for it). */
static int pk_relay_ok(const PickupProvider* p)
{
    uint8_t expected[14]={0xff,0x25,0,0,0,0,0,0,0,0,0,0,0,0},actual[14];MEMORY_BASIC_INFORMATION mbi;
    memcpy(expected+6,&p->wrapper,8);
    return p->relay&&p->wrapper&&pk_raw_read(p->relay,actual,sizeof(actual))==0&&!memcmp(actual,expected,sizeof(actual))&&
        VirtualQuery((void*)p->relay,&mbi,sizeof(mbi))&&mbi.Protect==PAGE_EXECUTE_READ;
}
static int pk_witness_ok(const PickupProvider* p,const StartupWitness* w)
{
    return startup_witness_valid(w)&&w->game==p->reader.game&&w->size==p->reader.size&&
        (uint64_t)p->spec->site_rva+5<=w->size&&(uint64_t)p->spec->target_rva<w->size;
}
static int pk_ready(void* user,const StartupWitness* w,const StartupPlan* plan)
{
    PickupProvider* p=user;uint8_t bytes[5];uintptr_t target=0;
    return pk_witness_ok(p,w)&&plan->site==w->game+p->spec->site_rva&&plan->native_target==w->game+p->spec->target_rva&&plan->relay==p->relay&&
        pk_relay_ok(p)&&pk_raw_read(plan->site,bytes,5)==0&&hfcr_target(plan->site,bytes,&target)&&target==plan->native_target;
}
/* Prepare: all allocation/publication, pre-hold. Failure may leave a relay block; it is retained, never freed. */
static int pk_prepare(void* user,const StartupWitness* w,StartupPlan* plan)
{
    PickupProvider* p=user;uint8_t* block;DWORD old;uint8_t relay[14]={0xff,0x25,0,0,0,0,0,0,0,0,0,0,0,0};
    if(!p->wrapper||!pickup_spec_valid(p->spec))return 0;
    plan->site=w->game+p->spec->site_rva;plan->native_target=w->game+p->spec->target_rva;plan->wrapper=p->wrapper;plan->resolver_disabled=1;
    p->site=plan->site;
    if(!pause_reserve_for_process(&p->pause,8))return 0;            /* storage first: acquire_holds never allocates */
    block=pk_alloc_near(plan->site,4096);if(!block)return 0;
    p->relay=(uintptr_t)block;plan->relay=p->relay;
    memcpy(relay+6,&p->wrapper,8);memcpy(block,relay,sizeof(relay));
    if(!VirtualProtect(block,4096,PAGE_EXECUTE_READ,&old)||!FlushInstructionCache(GetCurrentProcess(),block,sizeof(relay)))return 0;
    return pk_ready(p,w,plan);
}
static int pk_read_code(void* user,uintptr_t at,uint8_t out[5]){(void)user;return pk_raw_read(at,out,5)==0;}
static int pk_observe_under_hold(PickupProvider* p,StartupWitness* now)
{
    if(!startup_reader_observe(&p->raw_reader,now))return 0;
    now->build_matches=p->admitted.build_matches;now->game_loaded_event=p->admitted.game_loaded_event;
    return 1;
}
static int pk_observe(void* user,StartupWitness* out)
{
    PickupProvider* p=user;int ok;
    p->reader.game_loaded_event=1;                                      /* the only caller is the GAME_LOADED path */
    ok=startup_reader_observe(&p->reader,out);if(ok)p->admitted=*out;return ok;
}
static int pk_quiesce(void* user,uintptr_t at,unsigned size)
{
    PickupProvider* p=user;StartupWitness now={0};StartupPlan plan={0};
    if(!acquire_holds(&p->pause,at,size))return 0;                      /* refuses any held thread whose RIP is inside [at, at+size) */
    if(p->test_after_hold)p->test_after_hold(p->test_user);
    plan.site=p->site;plan.native_target=p->reader.game+p->spec->target_rva;plan.relay=p->relay;
    return pk_observe_under_hold(p,&now)&&pk_ready(p,&now,&plan);
}
/* quiesce and resume are a PAIR: quiesce can return 0 with holds still taken; the core always calls resume after. */
static void pk_resume(void* user){PickupProvider* p=user;++p->resumes;release_holds(&p->pause);}
static int pk_commit(void* user,uintptr_t at,const uint8_t bytes[5])
{
    PickupProvider* p=user;DWORD old,unused;uint8_t actual[5];int restore,flush;void* previous=dp_pickup_native_target;
    ++p->commits;
    /* Publish the forward target first. The transaction core already stored it in p->original; this is the pointer the bridge calls. */
    dp_pickup_native_target=(void*)p->original;MemoryBarrier();p->published_before_commit=1;
    if(p->test_before_write)p->test_before_write(p->test_user);
    if(!VirtualProtect((void*)at,5,PAGE_EXECUTE_READWRITE,&old)){dp_pickup_native_target=previous;p->published_before_commit=0;return HFCR_NOT_APPLIED;}
    memcpy((void*)at,bytes,5);
    if(p->test_corrupt_after_write)((uint8_t*)at)[4]^=1;
    restore=VirtualProtect((void*)at,5,old,&unused);
    flush=FlushInstructionCache(GetCurrentProcess(),(void*)at,5);
    return restore&&flush&&pk_raw_read(at,actual,5)==0&&!memcmp(actual,bytes,5)?HFCR_APPLIED:HFCR_INDETERMINATE;
}
static int pk_install(void* user,const StartupWitness* w,const StartupPlan* plan)
{
    PickupProvider* p=user;int status;(void)w;
    HfCallResearchOps ops={p,pk_read_code,pk_quiesce,pk_resume,pk_commit};
    status=hfcr_retarget(p->registry,&ops,2,plan->site,plan->native_target,plan->relay,&p->original);
    if(p->pause.count||p->pause.release_failure||p->pause.lost_holds)return HFCR_INDETERMINATE;   /* held handles: keep everything, report uncertain */
    return status;
}
/* One-shot, like startup_setup. Same phases; never arms routing. */
static enum StartupPhase pickup_setup(PickupProvider* p,StartupSetup* s)
{
    StartupWitness before={0},again={0};StartupPlan plan={0};uint8_t encoded[5];int status;
    if(!p||!s||!p->spec)return STARTUP_BAD_ARGUMENTS;
    if(InterlockedCompareExchange(&s->claimed,1,0))return STARTUP_ALREADY_ATTEMPTED;
    s->phase=STARTUP_REFUSED;
    if(!pickup_spec_valid(p->spec)||!pk_observe(p,&before)||!pk_witness_ok(p,&before))return s->phase;
    s->resources_may_exist=1;s->phase=STARTUP_PREPARATION_UNCERTAIN;
    if(!pk_prepare(p,&before,&plan))return s->phase;
    s->phase=STARTUP_PREPARED_REFUSED;
    if(plan.site!=before.game+p->spec->site_rva||plan.native_target!=before.game+p->spec->target_rva||!plan.wrapper||!plan.relay||!plan.resolver_disabled||
       !hfcr_encode(plan.site,plan.relay,encoded))return s->phase;
    if(!pk_observe(p,&again)||!pk_witness_ok(p,&again)||before.game!=again.game||before.size!=again.size||!pk_ready(p,&again,&plan))return s->phase;
    s->patch_may_exist=1;s->phase=STARTUP_PATCH_UNCERTAIN;              /* published BEFORE the first potentially mutating call */
    status=pk_install(p,&again,&plan);
    if(status==HFCR_NOT_APPLIED){s->patch_may_exist=0;s->phase=STARTUP_NOT_APPLIED;}
    else if(status==HFCR_APPLIED)s->phase=STARTUP_APPLIED_DORMANT;
    return s->phase;
}
#endif
