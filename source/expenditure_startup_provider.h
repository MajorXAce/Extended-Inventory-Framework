/* Exact dormant event5 CALL provider. Reuses existing startup witness,
 * bounded near allocation, owned snapshot pause and CALL transaction.
 * SDK/log/allocation work is outside the held-thread span. No enable API. */
#ifndef EIF_EXPENDITURE_STARTUP_PROVIDER_H
#define EIF_EXPENDITURE_STARTUP_PROVIDER_H
#include "startup_game_provider.h"
typedef struct EcpProvider {
 StartupReader reader,raw_reader;HfApi raw_api;StartupWitness admitted;Pause pause;
 HfCallResearchState transaction;StartupPin pin;uint8_t expected[5];
 uintptr_t site,wrapper,relay,original,table;RUNTIME_FUNCTION metadata;
 volatile LONG claimed;enum StartupPhase phase;unsigned commits,resumes,resources_may_exist;
 DWORD exception;int(*dormant)(void*,uintptr_t);void* user;
#ifdef ECP_OWNED_TEST
 unsigned test_mode,test_holds,test_releases;int test_closed;
#endif
} EcpProvider;
static int ecp_read(void* user,uintptr_t at,uint8_t out[5]){(void)user;return !gp_raw_read(at,out,5);}
static int ecp_ready(EcpProvider* p){
 MEMORY_BASIC_INFORMATION info;RUNTIME_FUNCTION now;uint8_t actual[14],expected[14]={0xff,0x25};
 if(!p->dormant||!p->dormant(p->user,p->site+5)||!p->relay||!p->table||
 !VirtualQuery((void*)p->relay,&info,sizeof info)||info.State!=MEM_COMMIT||(info.Protect&0xff)!=PAGE_EXECUTE_READ)return 0;
 memcpy(expected+6,&p->wrapper,8);
 return !gp_raw_read(p->relay,actual,14)&&!memcmp(actual,expected,14)&&!gp_raw_read(p->table,&now,sizeof now)&&!memcmp(&now,&p->metadata,sizeof now);
}
static int ecp_hold(void* user,uintptr_t at,unsigned bytes){
 EcpProvider* p=user;StartupWitness now={0};
#ifdef ECP_OWNED_TEST
 ++p->test_holds;if(at!=p->site||bytes!=5)return 0;
 if(p->test_mode==1){uint64_t root=0x12340000;memcpy((void*)(p->reader.game+startup_root_rvas[0]),&root,8);}
#else
 if(!acquire_holds(&p->pause,at,bytes))return 0;
#endif
 if(!startup_reader_observe(&p->raw_reader,&now))return 0;
 now.build_matches=p->admitted.build_matches;now.game_loaded_event=p->admitted.game_loaded_event;
 return startup_witness_valid(&now)&&now.game==p->admitted.game&&now.size==p->admitted.size&&ecp_ready(p);
}
static void ecp_resume(void* user){EcpProvider* p=user;++p->resumes;
#ifdef ECP_OWNED_TEST
 ++p->test_releases;if(p->test_mode==3)p->pause.release_failure=1;
#else
 release_holds(&p->pause);
#endif
}
static int ecp_commit(void* user,uintptr_t at,const uint8_t replacement[5]){
 EcpProvider* p=user;DWORD old,ignored;uint8_t actual[5];int restored=0,flushed=0;
 if(at!=p->site||!ecp_ready(p))return HFCR_NOT_APPLIED;
 ++p->commits;if(!VirtualProtect((void*)at,5,PAGE_EXECUTE_READWRITE,&old))return HFCR_NOT_APPLIED;
 __try{memcpy((void*)at,replacement,5);}
 __finally{restored=VirtualProtect((void*)at,5,old,&ignored);flushed=FlushInstructionCache(GetCurrentProcess(),(void*)at,5);}
#ifdef ECP_OWNED_TEST
 if(p->test_mode==2)return HFCR_INDETERMINATE;
 if(p->test_mode==5)p->test_closed=1;
#endif
 return restored&&flushed&&!gp_raw_read(at,actual,5)&&!memcmp(actual,replacement,5)?HFCR_APPLIED:HFCR_INDETERMINATE;
}
/* Fresh zero resident provider only; no reinitialization or resource reclamation. */
static int ecp_init(EcpProvider* p,const HfApi* api,HfMod* mod,uintptr_t game,size_t size,uintptr_t wrapper,int(*dormant)(void*,uintptr_t),void* user){
 if(!p||p->reader.api||p->claimed||!api||!mod||!game||size<=0x346d568||game>UINTPTR_MAX-size||!wrapper||!dormant)return 0;
 p->site=game+0x10a2697;p->wrapper=wrapper;p->dormant=dormant;p->user=user;
 if(!hfcr_encode(p->site,game+0xa95f30,p->expected))return 0;
 p->pin=(StartupPin){0x10a2697,5,p->expected,0};p->reader=(StartupReader){api,mod,game,size,&p->pin,1,0};
 p->raw_api.version=api->version;p->raw_api.size=sizeof p->raw_api;p->raw_api.read=gp_raw_read;p->raw_api.build_id=gp_raw_build;p->raw_api.game_state=gp_raw_state;
 p->raw_reader=(StartupReader){&p->raw_api,mod,game,size,&p->pin,1,0};return 1;
}
static enum StartupPhase ecp_run(EcpProvider* p,unsigned loaded_event){
 StartupWitness again={0};DWORD old;DWORD64 module=0;PRUNTIME_FUNCTION entry;uint8_t relay[14]={0xff,0x25},actual[5];uintptr_t target=0;HfCallResearchOps ops;int status;
 if(!p||!p->reader.api)return STARTUP_BAD_ARGUMENTS;
 if(InterlockedCompareExchange(&p->claimed,1,0))return STARTUP_ALREADY_ATTEMPTED;
 p->phase=STARTUP_REFUSED;p->reader.game_loaded_event=loaded_event;
 if(!startup_reader_observe(&p->reader,&p->admitted)||!startup_witness_valid(&p->admitted))return p->phase;
 p->phase=STARTUP_PREPARATION_UNCERTAIN;p->resources_may_exist=1;
 if(!pause_reserve_for_process(&p->pause,8))return p->phase;
 entry=RtlLookupFunctionEntry(p->wrapper,&module,NULL);
 if(!entry||module>p->wrapper||module+entry->BeginAddress!=p->wrapper||entry->EndAddress<=entry->BeginAddress)return p->phase;
 p->table=(uintptr_t)entry;p->metadata=*entry;
 p->relay=(uintptr_t)gp_alloc_near(p->site,4096);if(!p->relay)return p->phase;
 memcpy(relay+6,&p->wrapper,8);memcpy((void*)p->relay,relay,14);
 if(!VirtualProtect((void*)p->relay,4096,PAGE_EXECUTE_READ,&old)||!FlushInstructionCache(GetCurrentProcess(),(void*)p->relay,14))return p->phase;
 p->phase=STARTUP_PREPARED_REFUSED;
 if(!startup_reader_observe(&p->reader,&again)||!startup_witness_valid(&again)||again.game!=p->admitted.game||again.size!=p->admitted.size||!ecp_ready(p))return p->phase;
 ops=(HfCallResearchOps){p,ecp_read,ecp_hold,ecp_resume,ecp_commit};p->phase=STARTUP_PATCH_UNCERTAIN;
 status=hfcr_retarget(&p->transaction,&ops,1,p->site,p->reader.game+0xa95f30,p->relay,&p->original);
 if(p->pause.count||p->pause.release_failure||p->pause.lost_holds)return p->phase;
 if(status==HFCR_NOT_APPLIED){p->phase=STARTUP_NOT_APPLIED;return p->phase;}
 if(status==HFCR_APPLIED&&p->commits==1&&p->resumes==1&&p->original==p->reader.game+0xa95f30&&ecp_ready(p)&&
 !gp_raw_read(p->site,actual,5)&&hfcr_target(p->site,actual,&target)&&target==p->relay)p->phase=STARTUP_APPLIED_DORMANT;
 return p->phase;
}
static enum StartupPhase ecp_attempt(EcpProvider* p,unsigned loaded_event){
 if(!p)return STARTUP_BAD_ARGUMENTS;
 __try{return ecp_run(p,loaded_event);}
 __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){p->exception=GetExceptionCode();p->phase=p->transaction.entries[0].owner?STARTUP_PATCH_UNCERTAIN:STARTUP_PREPARATION_UNCERTAIN;return p->phase;}
}
#endif
