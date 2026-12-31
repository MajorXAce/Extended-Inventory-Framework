/* Research provider for a single dormant replay wrapper. Not wired to a mod.
 * Reuses the existing bounded snapshot component; it has no thread-creation barrier. */
#ifndef EIF_NATIVE_SELECTED_PATCH_PROVIDER_H
#define EIF_NATIVE_SELECTED_PATCH_PROVIDER_H
#include "startup_game_provider.h"
#include "native_selected_patch_transaction.h"
typedef struct NspProvider {
 StartupReader reader,raw_reader;HfApi raw_api;StartupWitness admitted;Pause pause;NspState transaction;
 uintptr_t site,wrapper,end,relay,table;RUNTIME_FUNCTION metadata;
 const char* stage;
 const char* hold_check;
 StartupWitness rechecked,paused;
 volatile LONG claimed;enum StartupPhase phase;unsigned commits,resumes,resources_may_exist;DWORD exception;
 int(*dormant)(void*,uintptr_t);void* helper_user;
#ifdef NSP_PROVIDER_TEST
 /* Owned-fixture injection only; absent from candidate builds. */
 void(*after_hold)(void*);void* test_user;unsigned corrupt_commit;DWORD throw_commit;
#endif
} NspProvider;
static int nsp_provider_read(void* ignored,uintptr_t at,uint8_t* out,unsigned n)
{(void)ignored;return !gp_raw_read(at,out,n);}
static int nsp_provider_ready(void* user)
{
 NspProvider* p=user;MEMORY_BASIC_INFORMATION info;RUNTIME_FUNCTION now;uint8_t actual[14],expected[14]={0xff,0x25};
 if(!p->dormant||!p->dormant(p->helper_user,p->site+5)||!p->relay||!p->table||
    !VirtualQuery((void*)p->relay,&info,sizeof(info))||info.State!=MEM_COMMIT||(info.Protect&0xff)!=PAGE_EXECUTE_READ)return 0;
 memcpy(expected+6,&p->wrapper,8);
 return !gp_raw_read(p->relay,actual,14)&&!memcmp(actual,expected,14)&&
        !gp_raw_read(p->table,&now,sizeof(now))&&!memcmp(&now,&p->metadata,sizeof(now));
}
static int nsp_provider_hold(void* user,uintptr_t at,unsigned n)
{
 NspProvider* p=user;StartupWitness* now=&p->paused;
 p->hold_check="acquire_threads";
 if(!acquire_holds(&p->pause,at,n))return 0;
#ifdef NSP_PROVIDER_TEST
 if(p->after_hold)p->after_hold(p->test_user);
#endif
 p->hold_check="paused_witness";
 if(!startup_reader_observe(&p->raw_reader,now))return 0;
 now->build_matches=p->admitted.build_matches;now->game_loaded_event=p->admitted.game_loaded_event;
 if(!startup_witness_valid(now)||now->game!=p->admitted.game||now->size!=p->admitted.size)return 0;
 p->hold_check="paused_ready";
 return nsp_provider_ready(p);
}
static int nsp_provider_resume(void* user)
{NspProvider* p=user;++p->resumes;release_holds(&p->pause);return !p->pause.count&&!p->pause.release_failure&&!p->pause.lost_holds;}
static int nsp_provider_commit(void* user,uintptr_t at,const uint8_t* bytes,unsigned n)
{
 NspProvider* p=user;DWORD old,unused;int restored=0,flushed=0;uint8_t actual[9];
 if(n!=9||at!=p->site||!nsp_provider_ready(p))return HFCR_NOT_APPLIED;
 ++p->commits;if(!VirtualProtect((void*)at,n,PAGE_EXECUTE_READWRITE,&old))return HFCR_NOT_APPLIED;
 __try{
  memcpy((void*)at,bytes,n);
#ifdef NSP_PROVIDER_TEST
  if(p->corrupt_commit)((uint8_t*)at)[8]^=1;
  if(p->throw_commit)RaiseException(p->throw_commit,0,0,NULL);
#endif
 }
 __finally{restored=VirtualProtect((void*)at,n,old,&unused);flushed=FlushInstructionCache(GetCurrentProcess(),(void*)at,n);}
 return restored&&flushed&&!gp_raw_read(at,actual,n)&&!memcmp(actual,bytes,n)?HFCR_APPLIED:HFCR_INDETERMINATE;
}
static void nsp_provider_init(NspProvider* p,const HfApi* platform_api,HfMod* mod,uintptr_t game,size_t size,
 const StartupPin* code_pins,unsigned count,uintptr_t wrapper,uintptr_t end,int(*dormant)(void*,uintptr_t),void* user)
{
 memset(p,0,sizeof(*p));p->stage="provider_arguments";if(!platform_api||game>UINTPTR_MAX-0x82a8c0||size<0x82a8c0)return;
 p->reader=(StartupReader){platform_api,mod,game,size,code_pins,count,0};p->site=game+0x82a8b2;p->wrapper=wrapper;p->end=end;p->dormant=dormant;p->helper_user=user;
 p->raw_api.size=sizeof(p->raw_api);p->raw_api.version=platform_api->version;p->raw_api.read=gp_raw_read;p->raw_api.build_id=gp_raw_build;p->raw_api.game_state=gp_raw_state;
 p->raw_reader=(StartupReader){&p->raw_api,mod,game,size,code_pins,count,0};
}
static enum StartupPhase nsp_provider_run(NspProvider* p,unsigned loaded_event)
{
 DWORD old;DWORD64 module=0;PRUNTIME_FUNCTION entry;StartupWitness* again=&p->rechecked;uint8_t relay[14]={0xff,0x25};NspOps ops;int status;
 if(!p||!p->reader.api)return STARTUP_BAD_ARGUMENTS;
 if(InterlockedCompareExchange(&p->claimed,1,0))return STARTUP_ALREADY_ATTEMPTED;
 p->stage="initial_witness";
 p->phase=STARTUP_REFUSED;p->reader.game_loaded_event=loaded_event;
 if(!startup_reader_observe(&p->reader,&p->admitted)||!startup_witness_valid(&p->admitted))return p->phase;
 p->phase=STARTUP_PREPARATION_UNCERTAIN;p->resources_may_exist=1;
 p->stage="wrapper_range";
 if(!p->wrapper||p->end<=p->wrapper||p->end-p->wrapper>4096)return p->phase;
 p->stage="reserve_threads";
 if(!pause_reserve_for_process(&p->pause,8))return p->phase;
 p->stage="wrapper_unwind";
 entry=RtlLookupFunctionEntry(p->wrapper,&module,NULL);
 if(!entry||module>p->wrapper||module+entry->BeginAddress!=p->wrapper||module+entry->EndAddress<p->end)return p->phase;
 p->table=(uintptr_t)entry;p->metadata=*entry;
 p->stage="relay_allocation";
 p->relay=(uintptr_t)gp_alloc_near(p->site,4096);if(!p->relay)return p->phase;
 p->stage="relay_preparation";
 memcpy(relay+6,&p->wrapper,8);memcpy((void*)p->relay,relay,14);
 if(!VirtualProtect((void*)p->relay,4096,PAGE_EXECUTE_READ,&old)||!FlushInstructionCache(GetCurrentProcess(),(void*)p->relay,14))return p->phase;
 p->phase=STARTUP_PREPARED_REFUSED;
 p->stage="prepared_witness";
 if(!startup_reader_observe(&p->reader,again)||!startup_witness_valid(again)||again->game!=p->admitted.game||again->size!=p->admitted.size)return p->phase;
 p->stage="prepared_ready";
 if(!nsp_provider_ready(p))return p->phase;
 p->stage="transaction";
 p->phase=STARTUP_PATCH_UNCERTAIN;ops=(NspOps){p,nsp_provider_read,nsp_provider_ready,nsp_provider_hold,nsp_provider_resume,nsp_provider_commit};
 status=nsp_install(&p->transaction,&ops,1,p->site,p->relay);
 if(status==HFCR_APPLIED)p->phase=STARTUP_APPLIED_DORMANT;
 else if(status==HFCR_NOT_APPLIED)p->phase=STARTUP_NOT_APPLIED;
 return p->phase;
}
/* Dormant startup seal only, not a recurring enabled-helper readiness query. */
static int nsp_provider_clean(NspProvider* p)
{
 static const uint8_t continuation[9]={0x70,0x99,0x75,0x05,0x41,0x8b,0xdf,0xeb,0x92};
 uint8_t actual[14];uintptr_t target=0;
 if(p&&p->phase==STARTUP_APPLIED_DORMANT)p->stage="seal_accounting";
 if(!p||p->phase!=STARTUP_APPLIED_DORMANT||p->exception||!p->claimed||p->commits!=1||p->resumes!=1||
    p->pause.count||p->pause.release_failure||p->pause.lost_holds||p->transaction.status!=HFCR_APPLIED||
    !p->transaction.claimed||!p->transaction.verified||!p->transaction.released||!p->transaction.commit_entered||
    p->transaction.owner!=1||p->transaction.site!=p->site||p->transaction.target!=p->relay)return 0;
 p->stage="seal_ready";
 if(!nsp_provider_ready(p))return 0;
 p->stage="seal_target";
 if(gp_raw_read(p->site,actual,sizeof actual)||!hfcr_target(p->site,actual,&target)||target!=p->relay)return 0;
 p->stage="seal_continuation";
 if(memcmp(actual+5,continuation,9))return 0;
 p->stage="sealed";
 return 1;
}
/* Retained handles can include entries whose suspension was already released.
 * Keep Pause's per-entry flags and counters available even when text is unsafe. */
static int nsp_provider_startup_log_safe(const NspProvider* p)
{return p->stage&&!p->pause.count&&!p->pause.release_failure&&!p->pause.lost_holds;}
/* Same narrow exception boundary as the existing observer's startup call sites.
 * Caller must inspect held-thread state before any SDK/log/next-provider work. */
static enum StartupPhase nsp_provider_attempt(NspProvider* p,unsigned loaded_event)
{
 if(!p)return STARTUP_BAD_ARGUMENTS;
 __try{return nsp_provider_run(p,loaded_event);}
 __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){
  p->exception=GetExceptionCode();
  p->phase=p->transaction.commit_entered?STARTUP_PATCH_UNCERTAIN:STARTUP_PREPARATION_UNCERTAIN;
 }
 return p->phase;
}
#endif
