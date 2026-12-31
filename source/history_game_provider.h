/* OFFLINE RESEARCH provider: concrete Win32 operations, not wired to any mod.
 * Stateless raw/near-allocation helpers and owned pause reused unchanged.
 * All wrappers remain dormant; no activation API or resource free after exposure. */
#ifndef EIF_HISTORY_GAME_PROVIDER_H
#define EIF_HISTORY_GAME_PROVIDER_H
#include "startup_game_provider.h"
#include "history_patch_transaction.h"
typedef struct HistoryGameProvider {
 StartupReader reader,raw_reader;HfApi raw_api;StartupWitness admitted;Pause pause;
 HistoryPatchState transaction;HistoryPatchSite sites[3];uintptr_t wrappers[3],ends[3],tables[3];RUNTIME_FUNCTION metadata[3];
 uintptr_t relay;volatile LONG claimed;enum StartupPhase phase;unsigned helpers_disabled,resources_may_exist,patch_may_exist,commits,resumes;
 int(*helper_dormant)(void*);void* helper_user;
 void(*test_after_hold)(void*);void* test_user;unsigned test_corrupt_commit;
} HistoryGameProvider;
static int hgp_read(void* ignored,uintptr_t at,uint8_t* out,unsigned length)
{(void)ignored;return gp_raw_read(at,out,length)==0;}
static int hgp_ready(void* user)
{
 HistoryGameProvider* p=user;unsigned i;MEMORY_BASIC_INFORMATION info;uint8_t relay[14],expected[14]={0xff,0x25};RUNTIME_FUNCTION now;
 if(!p->helpers_disabled||!p->helper_dormant||!p->helper_dormant(p->helper_user)||!p->relay||!VirtualQuery((void*)p->relay,&info,sizeof(info))||info.State!=MEM_COMMIT||(info.Protect&0xff)!=PAGE_EXECUTE_READ)return 0;
 for(i=0;i<3;++i){
  memcpy(expected+6,&p->wrappers[i],8);
  if(gp_raw_read(p->relay+i*32,relay,14)||memcmp(relay,expected,14)||!p->tables[i]||
   gp_raw_read(p->tables[i],&now,sizeof(now))||memcmp(&now,&p->metadata[i],sizeof(now)))return 0;
 }
 return 1;
}
static int hgp_hold(void* user,uintptr_t at,unsigned length)
{
 HistoryGameProvider* p=user;StartupWitness now={0};
 if(!acquire_holds(&p->pause,at,length))return 0;
 if(p->test_after_hold)p->test_after_hold(p->test_user);
 if(!startup_reader_observe(&p->raw_reader,&now))return 0;
 now.build_matches=p->admitted.build_matches;now.game_loaded_event=p->admitted.game_loaded_event;
 return startup_witness_valid(&now)&&now.game==p->admitted.game&&now.size==p->admitted.size&&hgp_ready(p);
}
static int hgp_resume(void* user)
{
 HistoryGameProvider* p=user;++p->resumes;release_holds(&p->pause);
 return !p->pause.count&&!p->pause.release_failure&&!p->pause.lost_holds;
}
static int hgp_commit(void* user,uintptr_t at,const uint8_t* bytes,unsigned length)
{
 HistoryGameProvider* p=user;DWORD old,unused;uint8_t actual[14];int restored=0,flushed=0;
 ++p->commits;if(length>14||!p->helpers_disabled)return HFCR_NOT_APPLIED;
 if(!VirtualProtect((void*)at,length,PAGE_EXECUTE_READWRITE,&old))return HFCR_NOT_APPLIED;
 __try{
  memcpy((void*)at,bytes,length);
  if(p->test_corrupt_commit==p->commits)((uint8_t*)at)[length-1]^=1;
 }__finally{
  restored=VirtualProtect((void*)at,length,old,&unused);flushed=FlushInstructionCache(GetCurrentProcess(),(void*)at,length);
 }
 return restored&&flushed&&!gp_raw_read(at,actual,length)&&!memcmp(actual,bytes,length)?HFCR_APPLIED:HFCR_INDETERMINATE;
}
static void history_game_provider_init(HistoryGameProvider* p,const HfApi* platform_api,HfMod* mod,uintptr_t game,size_t size,
 const StartupPin* code_pins,unsigned count,const uintptr_t wrappers[3],const uintptr_t ends[3],int(*helper_dormant)(void*),void* helper_user)
{
 unsigned i;static const unsigned rvas[3]={0xa94037,0xa94064,0xa94195};
 static const uint8_t original[3][14]={{0x89,0x77,4,0x83,0xfe,3},{0x44,0x89,0x7f,4,0x44,0x89,0x7f,0xc},{0xc7,0x47,4,1,0,0,0,0xc7,0x47,0xc,1,0,0,0}};
 if(!p)return;memset(p,0,sizeof(*p));if(!platform_api||!wrappers||!ends)return;p->helper_dormant=helper_dormant;p->helper_user=helper_user;p->helpers_disabled=1;p->reader=(StartupReader){platform_api,mod,game,size,code_pins,count,0};
 p->raw_api.size=sizeof(p->raw_api);p->raw_api.version=platform_api->version;p->raw_api.read=gp_raw_read;p->raw_api.build_id=gp_raw_build;p->raw_api.game_state=gp_raw_state;
 p->raw_reader=(StartupReader){&p->raw_api,mod,game,size,code_pins,count,0};
 for(i=0;i<3;++i){p->wrappers[i]=wrappers[i];p->ends[i]=ends[i];p->sites[i].site=game+rvas[i];p->sites[i].length=i==0?6:i==1?8:14;memcpy(p->sites[i].expected,original[i],14);}
}
static enum StartupPhase history_game_provider_run(HistoryGameProvider* p,unsigned game_loaded_event)
{
 unsigned i;DWORD old;DWORD64 module;PRUNTIME_FUNCTION entry;StartupWitness again={0};HistoryPatchOps ops;int status;uint8_t relay[14]={0xff,0x25};
 if(!p||!p->reader.api)return STARTUP_BAD_ARGUMENTS;
 if(InterlockedCompareExchange(&p->claimed,1,0))return STARTUP_ALREADY_ATTEMPTED;
 p->phase=STARTUP_REFUSED;p->reader.game_loaded_event=game_loaded_event;
 if(!startup_reader_observe(&p->reader,&p->admitted)||!startup_witness_valid(&p->admitted))return p->phase;
 p->resources_may_exist=1;p->phase=STARTUP_PREPARATION_UNCERTAIN;
 if(!pause_reserve_for_process(&p->pause,8))return p->phase;
 for(i=0;i<3;++i){
  module=0;if(!p->wrappers[i]||p->ends[i]<=p->wrappers[i]||p->ends[i]-p->wrappers[i]>4096)return p->phase;
  entry=RtlLookupFunctionEntry(p->wrappers[i],&module,NULL);
  if(!entry||module>p->wrappers[i]||module+entry->BeginAddress!=p->wrappers[i]||module+entry->EndAddress<p->ends[i])return p->phase;
  p->tables[i]=(uintptr_t)entry;p->metadata[i]=*entry;
 }
 p->relay=(uintptr_t)gp_alloc_near(p->sites[0].site,4096);if(!p->relay)return p->phase;
 for(i=0;i<3;++i){memcpy(relay+6,&p->wrappers[i],8);memcpy((void*)(p->relay+i*32),relay,14);p->sites[i].wrapper=p->relay+i*32;}
 if(!VirtualProtect((void*)p->relay,4096,PAGE_EXECUTE_READ,&old)||!FlushInstructionCache(GetCurrentProcess(),(void*)p->relay,96))return p->phase;
 p->phase=STARTUP_PREPARED_REFUSED;
 if(!startup_reader_observe(&p->reader,&again)||!startup_witness_valid(&again)||again.game!=p->admitted.game||again.size!=p->admitted.size||!hgp_ready(p))return p->phase;
 p->phase=STARTUP_PATCH_UNCERTAIN;p->patch_may_exist=1;
 ops=(HistoryPatchOps){p,hgp_read,hgp_ready,hgp_hold,hgp_resume,hgp_commit};
 status=history_patch_install(&p->transaction,&ops,1,p->sites);
 if(status==HFCR_NOT_APPLIED){p->patch_may_exist=0;p->phase=STARTUP_NOT_APPLIED;}
 else if(status==HFCR_APPLIED)p->phase=STARTUP_APPLIED_DORMANT;
 return p->phase;
}
#endif
