/* Game-facing startup provider (OFFLINE RESEARCH, not wired into any mod, no authorization to install).
 * Composes startup_reader (pre-hold admission through HfApi), near allocation + FF25 relay, the owned snapshot pause,
 * the transaction core and the binding into the callbacks startup_setup() expects.
 *
 * Ownership rules this file keeps:
 *  - Everything that can allocate, log or take a HellForge/loader lock happens in `prepare`, BEFORE any thread is held.
 *  - Inside the holds only raw Win32 is used (ReadProcessMemory, VirtualProtect, FlushInstructionCache); HfApi is not called
 *    there because a held thread may own a lock that HfApi would need. The hook-aware read_code pin therefore degrades to
 *    raw bytes under the holds: a hooked FD9D40 entry refuses (conservative) instead of being trusted.
 *  - Build/GAME_LOADED flags are retained from admission; roots, pins and raw state are re-read under the holds.
 *  - The relay block is never freed (a published CALL may reach it); the resolver stays disabled; no automatic retry. */
#ifndef USS_STARTUP_GAME_PROVIDER_H
#define USS_STARTUP_GAME_PROVIDER_H
#include "startup_reader.h"
#include "active_member_call_binding.h"
#include "owned_snapshot_pause.h"
typedef struct GameProvider {
 StartupReader reader;      /* pre-hold: reads through HfApi */
 HfApi raw_api;StartupReader raw_reader; /* under holds: raw process reads only */
 StartupWitness admitted;   /* last pre-hold witness: source of build/state/event flags */
 Pause pause;
#ifdef USS_ACTIVE_CALLER_ASSIGNMENT
 AssignmentPatchState transaction;
#else
 HfCallResearchState transaction;
#endif
 uintptr_t relay,original;unsigned commits,resumes;
 /* TEST ONLY: runs once right after the holds are taken, to model a state change before the fresh check. NULL in production. */
 void (*test_after_hold)(void*);void* test_user;
} GameProvider;
static int gp_raw_read(uintptr_t at,void* out,size_t size)
{SIZE_T n=0;return ReadProcessMemory(GetCurrentProcess(),(void*)at,out,size,&n)&&n==size?0:1;}
static const char* gp_raw_build(void){return "";}
static uint32_t gp_raw_state(HfMod* m){(void)m;return HF_STATE_NONE;}
static void game_provider_init(GameProvider* p,const HfApi* api,HfMod* mod,uintptr_t game,size_t size,const StartupPin* pins,unsigned pin_count)
{
 memset(p,0,sizeof(*p));
 p->reader=(StartupReader){api,mod,game,size,pins,pin_count,0};
 p->raw_api.size=sizeof(p->raw_api);p->raw_api.version=api->version;p->raw_api.read=gp_raw_read;p->raw_api.build_id=gp_raw_build;p->raw_api.game_state=gp_raw_state;
 p->raw_reader=(StartupReader){&p->raw_api,mod,game,size,pins,pin_count,0};
}
/* Address calculations are separate so overflow/application bounds can be tested.
 * Inclusive candidate bounds, with the whole allocation inside the application range. */
static int gp_near_bounds(uintptr_t site,size_t bytes,uintptr_t minimum,uintptr_t maximum,uintptr_t* low,uintptr_t* high)
{
 const uintptr_t reach=0x7ff00000u;
 if(!bytes||minimum>maximum||bytes-1>maximum-minimum||site<minimum||site>maximum||site>UINTPTR_MAX-5)return 0;
 *low=site-minimum>reach?site-reach:minimum;
 *high=maximum-site>reach?site+reach:maximum;
 if(*high>maximum-(bytes-1))*high=maximum-(bytes-1);
 return *low<=*high;
}
static int gp_align_up(uintptr_t value,uintptr_t granularity,uintptr_t* out)
{
 if(!granularity||(granularity&(granularity-1))||value>UINTPTR_MAX-(granularity-1))return 0;
 *out=(value+granularity-1)&~(granularity-1);return 1;
}
/* Bounded free-region walk. Start the candidate at the current cursor, not at a
 * free region's earlier base. All allocation occurs BEFORE any thread holds. */
static uint8_t* gp_alloc_near(uintptr_t site,size_t bytes)
{
 SYSTEM_INFO si;MEMORY_BASIC_INFORMATION mbi;uintptr_t low,high,cursor;unsigned queries=0,attempts=0;
 GetSystemInfo(&si);
 if(!gp_near_bounds(site,bytes,(uintptr_t)si.lpMinimumApplicationAddress,(uintptr_t)si.lpMaximumApplicationAddress,&low,&high))return NULL;
 cursor=low;
 while(cursor<=high&&queries++<4096){uintptr_t base,end,candidate,start;uint8_t encoded[5];
  if(!VirtualQuery((void*)cursor,&mbi,sizeof(mbi)))break;
  base=(uintptr_t)mbi.BaseAddress;
  if(!mbi.RegionSize||mbi.RegionSize>UINTPTR_MAX-base)break;
  end=base+mbi.RegionSize;if(base>cursor||end<=cursor)break;
  start=base>cursor?base:cursor;
  if(mbi.State==MEM_FREE&&gp_align_up(start,si.dwAllocationGranularity,&candidate)&&candidate<=high&&candidate<end&&bytes<=end-candidate&&hfcr_encode(site,candidate,encoded)){
   void* got;
   if(attempts++==16)break;
   got=VirtualAlloc((void*)candidate,bytes,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);if(got)return got;
   /* A concurrent allocation can consume this candidate. Requery, with bounded
    * forward progress, rather than skipping a large otherwise usable free region. */
   if(candidate>UINTPTR_MAX-si.dwAllocationGranularity)break;
   cursor=candidate+si.dwAllocationGranularity;continue;
  }
  cursor=end;
 }
 return NULL;
}
static int gp_ready(void* user,const StartupWitness* w,const StartupPlan* plan)
{(void)user;return active_call_native_ready(w->game,w->size,plan->native_target);}
/* Prepare: all allocation/publication, pre-hold. Failure may leave a relay block or published binding; the coordinator retains it. */
static int gp_prepare(void* user,const StartupWitness* w,StartupPlan* plan)
{
 GameProvider* p=user;uint8_t* block;DWORD old;uint8_t relay[14]={0xff,0x25,0,0,0,0,0,0,0,0,0,0,0,0};uintptr_t wrapper=(uintptr_t)active_call_bridge;
 plan->site=w->game+STARTUP_PATCH_RVA;plan->native_target=w->game+0xfd9d40;plan->wrapper=wrapper;plan->resolver_disabled=1;
 if(!pause_reserve_for_process(&p->pause,8))return 0; /* storage first: acquire_holds never allocates */
 block=gp_alloc_near(plan->site,4096);if(!block)return 0;
 p->relay=(uintptr_t)block;plan->relay=p->relay;
 memcpy(relay+6,&wrapper,8);memcpy(block,relay,sizeof(relay));
 if(!VirtualProtect(block,4096,PAGE_EXECUTE_READ,&old)||!FlushInstructionCache(GetCurrentProcess(),block,sizeof(relay)))return 0;
 return gp_ready(p,w,plan)||active_call_prepare_native(w->game,w->size,plan->native_target);
}
static int gp_read_code(void* user,uintptr_t at,uint8_t out[STARTUP_PATCH_BYTES]){(void)user;return gp_raw_read(at,out,STARTUP_PATCH_BYTES)==0;}
/* Under holds: raw re-read of roots, pins and state; immutable build/event flags come from admission. */
static int gp_observe_under_hold(GameProvider* p,StartupWitness* now)
{
 if(!startup_reader_observe(&p->raw_reader,now))return 0;
 now->build_matches=p->admitted.build_matches;now->game_loaded_event=p->admitted.game_loaded_event;
 return 1;
}
static int gp_observe(void* user,StartupWitness* out)
{
 GameProvider* p=user;int ok;
 p->reader.game_loaded_event=1; /* the only caller is the GAME_LOADED path */
 ok=startup_reader_observe(&p->reader,out);if(ok)p->admitted=*out;return ok;
}
static int gp_quiesce(void* user,uintptr_t at,unsigned size)
{
 GameProvider* p=user;StartupWitness now={0};StartupPlan plan={0};
 if(!acquire_holds(&p->pause,at,size))return 0;
 if(p->test_after_hold)p->test_after_hold(p->test_user);
 plan.native_target=p->reader.game+0xfd9d40;
 return gp_observe_under_hold(p,&now)&&startup_witness_valid(&now)&&gp_ready(p,&now,&plan);
}
/* quiesce and resume are a PAIR: quiesce can return 0 with holds still taken; the core always calls resume after. */
static void gp_resume(void* user){GameProvider* p=user;++p->resumes;release_holds(&p->pause);}
static int gp_commit(void* user,uintptr_t at,const uint8_t bytes[STARTUP_PATCH_BYTES])
{
 GameProvider* p=user;DWORD old,unused;uint8_t actual[STARTUP_PATCH_BYTES];int restore,flush;
 ++p->commits;
 if(!VirtualProtect((void*)at,STARTUP_PATCH_BYTES,PAGE_EXECUTE_READWRITE,&old))return HFCR_NOT_APPLIED;
 memcpy((void*)at,bytes,STARTUP_PATCH_BYTES);
 restore=VirtualProtect((void*)at,STARTUP_PATCH_BYTES,old,&unused);
 flush=FlushInstructionCache(GetCurrentProcess(),(void*)at,STARTUP_PATCH_BYTES);
 return restore&&flush&&gp_raw_read(at,actual,STARTUP_PATCH_BYTES)==0&&!memcmp(actual,bytes,STARTUP_PATCH_BYTES)?HFCR_APPLIED:HFCR_INDETERMINATE;
}
static int gp_install(void* user,const StartupWitness* w,const StartupPlan* plan)
{
 GameProvider* p=user;int status;(void)w;
#ifdef USS_ACTIVE_CALLER_ASSIGNMENT
 AssignmentPatchOps ops={p,gp_read_code,gp_quiesce,gp_resume,gp_commit};
 status=assignment_retarget(&p->transaction,&ops,1,plan->site,plan->native_target,plan->relay,&p->original);
#else
 HfCallResearchOps ops={p,gp_read_code,gp_quiesce,gp_resume,gp_commit};
 status=hfcr_retarget(&p->transaction,&ops,1,plan->site,plan->native_target,plan->relay,&p->original);
#endif
 if(p->pause.count||p->pause.release_failure||p->pause.lost_holds)return HFCR_INDETERMINATE; /* held handles: keep everything, report uncertain */
 return status;
}
/* Entry for the GAME_LOADED callback. One-shot (the coordinator claims it). Returns the phase for logging; never arms the resolver. */
static enum StartupPhase game_provider_run(GameProvider* p,StartupSetup* setup)
{
 StartupOps ops={p,gp_observe,gp_prepare,gp_ready,gp_install};
 return startup_setup(setup,&ops);
}
static const char* startup_phase_name(enum StartupPhase s)
{
 switch(s){case STARTUP_NEW:return "NEW";case STARTUP_REFUSED:return "REFUSED";case STARTUP_PREPARATION_UNCERTAIN:return "PREPARATION_UNCERTAIN";
  case STARTUP_PREPARED_REFUSED:return "PREPARED_REFUSED";case STARTUP_NOT_APPLIED:return "NOT_APPLIED";case STARTUP_APPLIED_DORMANT:return "APPLIED_DORMANT";
  case STARTUP_PATCH_UNCERTAIN:return "PATCH_UNCERTAIN";case STARTUP_BAD_ARGUMENTS:return "BAD_ARGUMENTS";case STARTUP_ALREADY_ATTEMPTED:return "ALREADY_ATTEMPTED";}
 return "UNKNOWN";
}
#endif
