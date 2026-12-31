#include "radial_native_provider.h"
#include "radial_provider_pins.h"
#include "radial_forwarding_pilot.h"
#include <intrin.h>
extern void rlc_adapter_0(void),rlc_adapter_1(void),rlc_adapter_2(void),rlc_adapter_3(void);
static const HfApi* sdk;static HfMod* sdk_mod;
static volatile LONG initialized,attempted,ready,withdrawn,faults;
static volatile LONG64 current_epoch,current_tick;
static DWORD owner_thread;
static uintptr_t game;static size_t game_size;static uint64_t setup_epoch,setup_nonce;
static IMAGE_SECTION_HEADER executable[32];static unsigned executable_count;
static unsigned setup_reads,setup_bytes,module_queries,build_queries,hook_calls,installed_mask;
static volatile LONG observation_reads,observation_bytes,observation_modules,field_reads,field_bytes;
static int reason;
static volatile LONG matched_callers,unmatched_callers,last_native_thread;
static volatile LONG64 last_caller;
static RlcOriginal detours[4]={rlc_adapter_0,rlc_adapter_1,rlc_adapter_2,rlc_adapter_3};
static void* code_pointer(RlcOriginal f){void* p;_Static_assert(sizeof p==sizeof f,"Win64 pointer representation");memcpy(&p,&f,sizeof p);return p;}
static int setup_read(uintptr_t at,void* out,size_t n,int code){
 int r=1;if(setup_reads>=16||n>4096-setup_bytes)return 0;++setup_reads;setup_bytes+=(unsigned)n;
 __try{r=code?sdk->read_code(at,out,n):sdk->read(at,out,n);}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedIncrement(&faults);}
 return r==0;
}
static int observe_read(uintptr_t at,void* out,size_t n,int code){
 LONG reads,bytes;int r=1;
 reads=InterlockedIncrement(&observation_reads);bytes=InterlockedAdd(&observation_bytes,(LONG)n);
 if(reads>192||bytes>1856){InterlockedDecrement(&observation_reads);InterlockedAdd(&observation_bytes,-(LONG)n);return 0;}
 __try{r=code?sdk->read_code(at,out,n):sdk->read(at,out,n);}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedIncrement(&faults);}
 return r==0;
}
static int executable_rva(uintptr_t rva,size_t n){
 unsigned j;if(rva>=game_size||n>game_size-rva)return 0;
 for(j=0;j<executable_count;++j){size_t at=executable[j].VirtualAddress,len=executable[j].Misc.VirtualSize;if(rva>=at&&rva-at<=len&&n<=len-(rva-at))return 1;}return 0;
}
/* Configure the existing bounded state primitive before any detour can be
 * visible, including disabled pass-through and partial setup. */
static int configure_state(void){
 int cp[4];uint64_t mask;__cpuidex(cp,1,0);rlc_mask=0;
 if(!(cp[2]&(1<<26))||!(cp[2]&(1<<27)))return 1;
 mask=_xgetbv(0);__cpuidex(cp,13,0);
 if((mask!=3&&mask!=7)||cp[1]<512||cp[1]>3072||(mask&~((uint64_t)(uint32_t)cp[0]|((uint64_t)(uint32_t)cp[3]<<32))))return 0;
 rlc_mask=mask;return 1;
}
static int headers(void){
 IMAGE_DOS_HEADER dos;IMAGE_NT_HEADERS64 nt;IMAGE_SECTION_HEADER sections[32];size_t at;unsigned j;
 if(!setup_read(game,&dos,sizeof dos,0)||dos.e_magic!=IMAGE_DOS_SIGNATURE||dos.e_lfanew<64||dos.e_lfanew>1024)return 0;
 if(!setup_read(game+(uintptr_t)dos.e_lfanew,&nt,sizeof nt,0)||nt.Signature!=IMAGE_NT_SIGNATURE||nt.FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64||nt.FileHeader.TimeDateStamp!=0x6AB3B43F||nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC||nt.OptionalHeader.SizeOfImage!=0x4744000||nt.FileHeader.SizeOfOptionalHeader!=sizeof(IMAGE_OPTIONAL_HEADER64)||!nt.FileHeader.NumberOfSections||nt.FileHeader.NumberOfSections>32)return 0;
 at=(size_t)dos.e_lfanew+4+sizeof(IMAGE_FILE_HEADER)+nt.FileHeader.SizeOfOptionalHeader;
 if(at>4096||nt.FileHeader.NumberOfSections*sizeof sections[0]>4096-at||!setup_read(game+at,sections,nt.FileHeader.NumberOfSections*sizeof sections[0],0))return 0;
 for(j=0;j<nt.FileHeader.NumberOfSections;++j){size_t begin=sections[j].VirtualAddress,length=sections[j].Misc.VirtualSize;if(begin>=game_size||length>game_size-begin)return 0;if(sections[j].Characteristics&IMAGE_SCN_MEM_EXECUTE)executable[executable_count++]=sections[j];}
 return executable_count!=0;
}
static int native_metadata(void* user,unsigned kind,unsigned phase,uintptr_t entry,RloFrame* out){
 uintptr_t caller=0,base;size_t size=0;unsigned char pin[16];uint64_t epoch,tick;LONG queries;
 (void)user;(void)phase;if(kind>=4||!InterlockedCompareExchange(&ready,0,0)||InterlockedCompareExchange(&withdrawn,0,0))return 0;
 epoch=(uint64_t)InterlockedCompareExchange64(&current_epoch,0,0);tick=(uint64_t)InterlockedCompareExchange64(&current_tick,0,0);if(epoch!=setup_epoch)return 0;
 queries=InterlockedIncrement(&observation_modules);if(queries>64){InterlockedDecrement(&observation_modules);return 0;}
 __try{base=sdk->module_base("game.dll",&size);}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedIncrement(&faults);return 0;}
 if(base!=game||size!=game_size||!entry||(entry&7)||entry>0x00007fffffff0000ull-8||!observe_read(entry,&caller,8,0))return 0;
 out->thread=GetCurrentThreadId();out->now_ms=GetTickCount64();out->update=tick;out->caller_rva=0;
 InterlockedExchange(&last_native_thread,(LONG)out->thread);InterlockedExchange64(&last_caller,(LONG64)caller);
 /* A different hook may CALL this link. Refuse the observation without guessing
  * its upstream game caller; the actual original still forwards through slot. */
 if(caller<game||caller-game!=rnp_returns[kind]||!executable_rva(caller-game-5,5)){InterlockedIncrement(&unmatched_callers);return 1;}
 if(!observe_read(game+rnp_targets[kind],pin,16,1)||memcmp(pin,rnp_target_pins[kind],16)||!observe_read(caller-5,pin,5,1)||memcmp(pin,rnp_call_pins[kind],5))return 0;
 if(epoch!=(uint64_t)InterlockedCompareExchange64(&current_epoch,0,0)||tick!=(uint64_t)InterlockedCompareExchange64(&current_tick,0,0))return 0;
 out->caller_rva=(uint32_t)(caller-game);InterlockedIncrement(&matched_callers);return 1;
}
static int native_provider_init(const HfApi* api,HfMod* mod){
 if(InterlockedCompareExchange(&initialized,1,0))return RNP_BAD_INIT;
 if(!api||!mod||api->version<13||api->size<offsetof(HfApi,read_code)+sizeof api->read_code||!api->hook||!api->read||!api->read_code||!api->module_base||!api->build_id){InterlockedExchange(&initialized,-1);return RNP_BAD_INIT;}
 sdk=api;sdk_mod=mod;return RNP_DISABLED;
}
int radial_lifecycle_native_component_init(const HfApi* api,HfMod* mod){
 /* One named host entry binds the identical original SDK/mod tuple to both
  * existing component and provider. Initialization performs no SDK operation. */
 if(radial_lifecycle_component_init(api,mod)!=RLC_DISABLED)return RNP_BAD_INIT;
 return native_provider_init(api,mod);
}
int radial_native_provider_tick(uint64_t epoch,uint64_t tick){
 DWORD thread=GetCurrentThreadId();if(!sdk||!epoch)return RNP_BAD_INIT;
 if(!owner_thread)owner_thread=thread;
 if(owner_thread!=thread){InterlockedExchange(&withdrawn,1);radial_lifecycle_component_disable();return RNP_NOT_ON_OWNER;}
 if(setup_epoch&&epoch!=setup_epoch){InterlockedExchange(&withdrawn,1);radial_lifecycle_component_disable();}
 InterlockedExchange64(&current_epoch,(LONG64)epoch);InterlockedExchange64(&current_tick,(LONG64)tick);
 radial_lifecycle_component_tick(epoch,GetTickCount64(),tick);return RNP_DISABLED;
}
int radial_native_provider_prepare(uint64_t epoch,uint64_t run_nonce){
 unsigned j;unsigned char pin[16];const char* build=NULL;
 if(!sdk||!owner_thread||owner_thread!=GetCurrentThreadId()||!epoch||!run_nonce||(uint64_t)InterlockedCompareExchange64(&current_epoch,0,0)!=epoch)return RNP_NOT_ON_OWNER;
 if(InterlockedCompareExchange(&attempted,1,0))return RNP_ALREADY_ATTEMPTED;
 radial_lifecycle_component_disable();setup_epoch=epoch;setup_nonce=run_nonce;
 if(!configure_state()){reason=RNP_IDENTITY;return reason;}
 __try{++build_queries;build=sdk->build_id();++module_queries;game=sdk->module_base("game.dll",&game_size);}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedIncrement(&faults);reason=RNP_IDENTITY;return reason;}
 if(!build||strcmp(build,"25480438")||!game||(game&0xFFF)||game_size!=0x4744000||game>0x00007fffffff0000ull-game_size||!headers()){reason=RNP_IDENTITY;return reason;}
 for(j=0;j<4;++j){if(!executable_rva(rnp_targets[j],16)||!executable_rva(rnp_returns[j]-5,5)||!setup_read(game+rnp_targets[j],pin,16,1)||memcmp(pin,rnp_target_pins[j],16)||!setup_read(game+rnp_returns[j]-5,pin,5,1)||memcmp(pin,rnp_call_pins[j],5)){reason=RNP_IDENTITY;return reason;}}
 for(j=0;j<4;++j){int result=1;if(InterlockedCompareExchange(&withdrawn,0,0)){reason=RNP_PARTIAL;return reason;}if(((uintptr_t)&rlc_originals[j]&7)!=0){reason=RNP_PARTIAL;return reason;}
  ++hook_calls;
  __try{result=sdk->hook(sdk_mod,game+rnp_targets[j],code_pointer(detours[j]),(void**)&rlc_originals[j]);}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedIncrement(&faults);}
  /* Never clear any resident slot, including partial failure. Already visible
   * links remain pass-through. A successful-null slot violates the SDK contract. */
  if(result||!rlc_originals[j]||InterlockedCompareExchange(&withdrawn,0,0)){reason=RNP_PARTIAL;return reason;}installed_mask|=1u<<j;
 }
 InterlockedExchange(&ready,1);reason=RNP_HELD_PHASE;return RNP_HELD_PHASE;
}
int radial_native_provider_enable(void){return RNP_HELD_PHASE;}
void radial_native_provider_stats(RnpStats* s){
 if(!s)return;memset(s,0,sizeof *s);s->setup_reads=setup_reads;s->setup_bytes=setup_bytes;s->module_queries=module_queries;s->build_queries=build_queries;s->hook_calls=hook_calls;s->installed_mask=installed_mask;s->observation_reads=InterlockedCompareExchange(&observation_reads,0,0);s->observation_bytes=InterlockedCompareExchange(&observation_bytes,0,0);s->observation_modules=InterlockedCompareExchange(&observation_modules,0,0);s->field_reads=InterlockedCompareExchange(&field_reads,0,0);s->field_bytes=InterlockedCompareExchange(&field_bytes,0,0);s->ready=InterlockedCompareExchange(&ready,0,0);s->withdrawn=InterlockedCompareExchange(&withdrawn,0,0);s->faults=InterlockedCompareExchange(&faults,0,0);s->owner_thread=owner_thread;s->epoch=(uint64_t)InterlockedCompareExchange64(&current_epoch,0,0);s->tick=(uint64_t)InterlockedCompareExchange64(&current_tick,0,0);s->reason=reason;s->matched_callers=InterlockedCompareExchange(&matched_callers,0,0);s->unmatched_callers=InterlockedCompareExchange(&unmatched_callers,0,0);s->last_caller=(uintptr_t)InterlockedCompareExchange64(&last_caller,0,0);s->last_native_thread=(DWORD)InterlockedCompareExchange(&last_native_thread,0,0);
}
int radial_native_provider_arm_metadata(uint64_t epoch,uint64_t nonce){
 RlcHost h={NULL,native_metadata,{NULL,NULL}};
 if(!ready||withdrawn||owner_thread!=GetCurrentThreadId()||epoch!=setup_epoch||epoch!=(uint64_t)InterlockedCompareExchange64(&current_epoch,0,0)||!nonce||nonce==setup_nonce)return RFP_REFUSED;
 return radial_forwarding_pilot_arm(&h,epoch,nonce,GetTickCount64(),(uint64_t)InterlockedCompareExchange64(&current_tick,0,0));
}

/* Explicit command boundary only, reuses existing bounded normalized read budget.
 * A failed module/code identity withdraws raw admission; originals stay resident. */
int radial_native_provider_check_identity(void){unsigned j;uintptr_t base;size_t n=0;unsigned char pin[16];int ok=0;
 if(!ready||withdrawn||(uint64_t)InterlockedCompareExchange64(&current_epoch,0,0)!=setup_epoch)return 0;
 if(InterlockedIncrement(&observation_modules)>64){InterlockedDecrement(&observation_modules);return 0;}
 __try{base=sdk->module_base("game.dll",&n);if(base==game&&n==game_size){ok=1;for(j=0;j<4;++j)if(!observe_read(game+rnp_targets[j],pin,16,1)||memcmp(pin,rnp_target_pins[j],16)||!observe_read(game+rnp_returns[j]-5,pin,5,1)||memcmp(pin,rnp_call_pins[j],5)){ok=0;break;}}}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedIncrement(&faults);}
 if(!ok){InterlockedExchange(&withdrawn,1);radial_lifecycle_component_disable();}return ok;
}

void radial_native_provider_withdraw(void){InterlockedExchange(&withdrawn,1);radial_lifecycle_component_disable();}
