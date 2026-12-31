/* OFFLINE RESEARCH presentation-only CALL binding. Opt-in native-first diagnostic integration; not a gameplay release.
 * Generic low-level allocation/read/hold helpers are reused; no PickupProvider is
 * instantiated for this role and dp_pickup_native_target is never written here.
 * Startup/empty roots are admission, not execution exclusion. Holds cannot exclude
 * future threads or provide global cooperation with unknown code patchers.
 * Forwarding target/relay/wrapper remain process-long after any possible mutation. */
#ifndef USS_PRESENTATION_STARTUP_BINDING_H
#define USS_PRESENTATION_STARTUP_BINDING_H
#include "pickup_provider.h" /* pk_alloc_near/raw read are stateless; pickup concrete binding is not reused */
#include "presentation_call_frame.h"
enum {PSB_SITE=0x181a565,PSB_TARGET=0xfd9d40,PSB_RETURN=0x181a56a,PSB_HISTORY_SITE=0x181a64c,PSB_HISTORY_RETURN=0x181a651};
typedef struct PresentationStartupBinding {
 StartupReader reader,raw_reader;HfApi raw_api;StartupWitness admitted;
 StartupSetup setup;Pause pause;HfCallResearchState* registry;
 uintptr_t wrapper,wrapper_end,relay,original;
 uint32_t site_rva,return_rva;uintptr_t patch_owner;
 void* volatile forward_target;
 unsigned commits,resumes,published_before_commit;
 uintptr_t wrapper_table;RUNTIME_FUNCTION wrapper_metadata;
 void (*test_after_hold)(void*);void (*test_before_write)(void*);void* test_user;
 unsigned test_corrupt_after_write;
} PresentationStartupBinding;
static void psb_init(PresentationStartupBinding* p,const HfApi* platform_api,HfMod* mod,uintptr_t game,size_t size,
 const StartupPin* pins,unsigned pin_count,uintptr_t wrapper,uintptr_t wrapper_end,HfCallResearchState* registry)
{
 memset(p,0,sizeof(*p));p->reader=(StartupReader){platform_api,mod,game,size,pins,pin_count,0};
 p->raw_api.size=sizeof(p->raw_api);p->raw_api.version=platform_api->version;p->raw_api.read=pk_raw_read;
 p->raw_api.build_id=pk_raw_build;p->raw_api.game_state=pk_raw_state;
 p->raw_reader=(StartupReader){&p->raw_api,mod,game,size,pins,pin_count,0};
 p->wrapper=wrapper;p->wrapper_end=wrapper_end;p->registry=registry;
 p->site_rva=PSB_SITE;p->return_rva=PSB_RETURN;p->patch_owner=3;
}
/* Explicit second role; default initializer still selects current-mode lookup. */
static void psb_history_init(PresentationStartupBinding* p,const HfApi* platform_api,HfMod* mod,uintptr_t game,size_t size,
 const StartupPin* pins,unsigned count,uintptr_t wrapper,uintptr_t end,HfCallResearchState* registry)
{
 psb_init(p,platform_api,mod,game,size,pins,count,wrapper,end,registry);
 p->site_rva=PSB_HISTORY_SITE;p->return_rva=PSB_HISTORY_RETURN;p->patch_owner=4;
}
static int psb_role_valid(const PresentationStartupBinding* p)
{return (p->site_rva==PSB_SITE&&p->return_rva==PSB_RETURN&&p->patch_owner==3)||
 (p->site_rva==PSB_HISTORY_SITE&&p->return_rva==PSB_HISTORY_RETURN&&p->patch_owner==4);}
static void* psb_forward(const PresentationStartupBinding* p)
{return InterlockedCompareExchangePointer((void* volatile*)&p->forward_target,NULL,NULL);}
static int psb_site_pin(const PresentationStartupBinding* p)
{
 unsigned i;
 if(!psb_role_valid(p)||!p->reader.pins||p->reader.pin_count>16)return 0;
 for(i=0;i<p->reader.pin_count;++i){const StartupPin* pin=&p->reader.pins[i];
  if(pin->bytes&&pin->rva<=p->site_rva&&pin->length<=64&&pin->rva<=UINT32_MAX-pin->length&&
   pin->rva+pin->length>=p->return_rva&&pin->bytes[p->site_rva-pin->rva]==0xe8)return 1;
 }
 return 0;
}
static int psb_wrapper_ready(PresentationStartupBinding* p)
{
 DWORD64 module=0;PRUNTIME_FUNCTION function;
 if(!p->wrapper||p->wrapper_end<=p->wrapper||p->wrapper_end-p->wrapper>4096)return 0;
 function=RtlLookupFunctionEntry((DWORD64)p->wrapper,&module,NULL);
 if(!function||module>p->wrapper||function->BeginAddress!=p->wrapper-module||
  function->EndAddress<p->wrapper_end-module)return 0;
 p->wrapper_table=(uintptr_t)function;p->wrapper_metadata=*function;return 1;
}
/* No loader/unwinder lookup under thread holds: compare the prequalified immutable entry. */
static int psb_wrapper_unchanged(const PresentationStartupBinding* p)
{
 RUNTIME_FUNCTION now;
 return p->wrapper_table&&pk_raw_read(p->wrapper_table,&now,sizeof(now))==0&&
  !memcmp(&now,&p->wrapper_metadata,sizeof(now));
}
static int psb_relay_ready(const PresentationStartupBinding* p)
{
 uint8_t actual[14],expected[14]={0xff,0x25};MEMORY_BASIC_INFORMATION info;uint8_t call[5];
 memcpy(expected+6,&p->wrapper,8);
 return p->relay&&hfcr_encode(p->reader.game+p->site_rva,p->relay,call)&&
  VirtualQuery((void*)p->relay,&info,sizeof(info))==sizeof(info)&&info.State==MEM_COMMIT&&
  (info.Protect&0xff)==PAGE_EXECUTE_READ&&pk_raw_read(p->relay,actual,14)==0&&!memcmp(actual,expected,14);
}
static int psb_observe(PresentationStartupBinding* p,StartupWitness* out,unsigned held)
{
 if(!startup_reader_observe(held?&p->raw_reader:&p->reader,out))return 0;
 if(held){out->build_matches=p->admitted.build_matches;out->game_loaded_event=p->admitted.game_loaded_event;}
 return startup_witness_valid(out);
}
static int psb_read(void* user,uintptr_t at,uint8_t out[5])
{(void)user;return pk_raw_read(at,out,5)==0;}
static int psb_hold(void* user,uintptr_t at,unsigned bytes)
{
 PresentationStartupBinding* p=user;StartupWitness now={0};
 if(!acquire_holds(&p->pause,at,bytes))return 0;
 if(p->test_after_hold)p->test_after_hold(p->test_user);
 return psb_observe(p,&now,1)&&now.game==p->admitted.game&&now.size==p->admitted.size&&
  psb_wrapper_unchanged(p)&&psb_relay_ready(p);
}
static void psb_resume(void* user)
{PresentationStartupBinding* p=user;++p->resumes;release_holds(&p->pause);}
static int psb_commit(void* user,uintptr_t at,const uint8_t bytes[5])
{
 PresentationStartupBinding* p=user;DWORD old,unused;uint8_t actual[5];int restore,flush;
 void* previous=psb_forward(p);
 ++p->commits;
 /* Own per-binding slot, published before any site mutation. No pickup global access. */
 InterlockedExchangePointer(&p->forward_target,(void*)p->original);p->published_before_commit=1;
 if(p->test_before_write)p->test_before_write(p->test_user);
 if(!VirtualProtect((void*)at,5,PAGE_EXECUTE_READWRITE,&old)){
  InterlockedExchangePointer(&p->forward_target,previous);p->published_before_commit=0;return HFCR_NOT_APPLIED;
 }
 memcpy((void*)at,bytes,5);if(p->test_corrupt_after_write)((uint8_t*)at)[4]^=1;
 restore=VirtualProtect((void*)at,5,old,&unused);flush=FlushInstructionCache(GetCurrentProcess(),(void*)at,5);
 return restore&&flush&&pk_raw_read(at,actual,5)==0&&!memcmp(actual,bytes,5)?HFCR_APPLIED:HFCR_INDETERMINATE;
}
static enum StartupPhase psb_setup(PresentationStartupBinding* p)
{
 uint8_t encoded[5];uint8_t* relay;DWORD old;StartupWitness before={0},again={0};int result;
 HfCallResearchOps ops={p,psb_read,psb_hold,psb_resume,psb_commit};
 if(!p)return STARTUP_BAD_ARGUMENTS;
 if(InterlockedCompareExchange(&p->setup.claimed,1,0))return STARTUP_ALREADY_ATTEMPTED;
 p->setup.phase=STARTUP_REFUSED;p->reader.game_loaded_event=1;
 if(!p->registry||!psb_site_pin(p)||!psb_wrapper_ready(p)||!psb_observe(p,&before,0))return p->setup.phase;
 p->admitted=before;p->setup.resources_may_exist=1;p->setup.phase=STARTUP_PREPARATION_UNCERTAIN;
 if(!pause_reserve_for_process(&p->pause,8))return p->setup.phase;
 relay=pk_alloc_near(before.game+p->site_rva,4096);if(!relay)return p->setup.phase;
 p->relay=(uintptr_t)relay;memset(relay,0,14);relay[0]=0xff;relay[1]=0x25;memcpy(relay+6,&p->wrapper,8);
 if(!VirtualProtect(relay,4096,PAGE_EXECUTE_READ,&old)||!FlushInstructionCache(GetCurrentProcess(),relay,14))return p->setup.phase;
 p->setup.phase=STARTUP_PREPARED_REFUSED;
 if(!hfcr_encode(before.game+p->site_rva,p->relay,encoded)||!psb_relay_ready(p)||
  !psb_observe(p,&again,0)||before.game!=again.game||before.size!=again.size)return p->setup.phase;
 p->setup.patch_may_exist=1;p->setup.phase=STARTUP_PATCH_UNCERTAIN;
 result=hfcr_retarget(p->registry,&ops,p->patch_owner,before.game+p->site_rva,before.game+PSB_TARGET,p->relay,&p->original);
 if(p->pause.count||p->pause.release_failure||p->pause.lost_holds)return p->setup.phase;
 if(result==HFCR_NOT_APPLIED){p->setup.patch_may_exist=0;p->setup.phase=STARTUP_NOT_APPLIED;}
 else if(result==HFCR_APPLIED)p->setup.phase=STARTUP_APPLIED_DORMANT;
 return p->setup.phase;
}
#endif
