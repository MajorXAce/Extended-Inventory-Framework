/* Named dormant SDK application binding. No CALL retarget or enable API. */
#include "hellforge_mod.h"
#include "removal_native_adapter.h"
#include <intrin.h>
#include "pins.h"
#include "psh_exports.h"
__declspec(thread) ErnRuntime* ern_active;
static ErnRuntime binding;
static const HfApi* sdk;static HfMod* mod;
static uintptr_t game;static size_t image_size;static volatile LONG initialized,attempted,prepared;
static unsigned pin_reads,hook_calls;
static int ern_sdk_context(void){size_t n=0;const char* build=sdk->build_id();return build&&!strcmp(build,"25480438")&&sdk->module_base("game.dll",&n)==game&&n==image_size;}
static int ern_sdk_pins(void){unsigned i;unsigned char bytes[16];static const uintptr_t at[4]={0xa95f30,0x9ae6e0,0x9a8840,0x10a2697};
 const unsigned char* expected[4]={ern_pin0,ern_pin1,ern_pin2,ern_pin3};
 for(i=0;i<4;++i){unsigned n=i==3?5:16;++pin_reads;if(sdk->read_code(game+at[i],bytes,n)||memcmp(bytes,expected[i],n))return 0;}return 1;}
static void ern_sdk_application(void* manager,uintptr_t raw,uint32_t owner,uint32_t selector){
 uintptr_t caller=(uintptr_t)_ReturnAddress();EraCall invocation={manager,raw,owner,selector,0,0};
 /* Expenditure release under its own lexical invocation (dormant unless psh_live). */
 if(psh_application(manager,raw,owner,selector,caller,binding.release,(void* volatile*)&binding.application_original))return;
 /* Dormant, wrong-thread and foreign-call cases always retain native forwarding.
  * No attempt to infer another hook's upstream return provenance. */
 if(!InterlockedCompareExchange(&prepared,0,0)||ern_active!=&binding||!ern_effect_thread_current(&binding)||
    caller<game||caller-game!=0x9af0b9||!ern_sdk_context()){
  ern_original_application(&binding,&invocation);return;
 }
 (void)ern_application(&binding,manager,raw,owner,selector,0x9af0b9);
}
int ern_sdk_init(const HfApi* api,HfMod* owner){
 if(!api||!owner||api->version<13||api->size<offsetof(HfApi,read_code)+sizeof api->read_code||
 !api->hook||!api->read_code||!api->module_base||!api->build_id||InterlockedCompareExchange(&initialized,1,0))return 1;
 sdk=api;mod=owner;return 0; /* zero SDK operations, no registration */
}
int ern_sdk_prepare(uintptr_t base,size_t size){
 if(!sdk||!base||(base&0xfff)||size<=0x10a269c||base>UINTPTR_MAX-size||InterlockedCompareExchange(&attempted,1,0))return 1;
 game=base;image_size=size;binding.owner_thread=GetCurrentThreadId();
 if(!ern_sdk_context()||!ern_sdk_pins())return 1;
 /* The CALL bridge must invoke the function entry, preserving any SDK chain at
  * A95F30. It must NOT bypass that chain by using a cached next-link address. */
 InterlockedExchangePointer((PVOID volatile*)&binding.funnel_original,(void*)(game+0xa95f30));
 binding.release=(EraReleaseFn)(game+0x9a8840);
 ++hook_calls;
 if(sdk->hook(mod,game+0x9ae6e0,(void*)ern_sdk_application,&binding.application_original)||!binding.application_original)return 1;
 InterlockedExchange(&prepared,1);return 0;
}
/* Scope/capture/activeTLS remain unset. Actual event5 CALL retarget, native owner
 * lifecycle setup and all-consumer withdrawal/drain are separate integration. */
