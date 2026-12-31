/* Thin adapter to the reviewed SDK managed hook API. Never raw-patches code. */
#ifndef USS_EXTRA_SDK_HOOKS_H
#define USS_EXTRA_SDK_HOOKS_H
#include "sdk_compat.h"
#include "extra_runtime_bridge.h"
typedef struct ExtraSdkHooks {const HfApi* api;HfMod* mod;uintptr_t game;size_t game_size;} ExtraSdkHooks;
static inline int extra_sdk_pin(void* user,uint64_t address,const unsigned char* pin,unsigned size)
{
    ExtraSdkHooks* context=(ExtraSdkHooks*)user;unsigned char actual[64];
    return context && size && size<=sizeof(actual) && size<=context->game_size &&
        address>=context->game && address-context->game<=context->game_size-size &&
        context->api->read_code((uintptr_t)address,actual,size)==0 && !memcmp(actual,pin,size);
}
static inline int extra_sdk_hook(void* user,uint64_t address,void* detour,void** original)
{ExtraSdkHooks* context=(ExtraSdkHooks*)user;return context->api->hook(context->mod,(uintptr_t)address,detour,original);}
static inline int extra_sdk_install(ExtraBridgeRuntime* runtime,ExtraHookInstall* plan,ExtraSdkHooks* context,const ExtraHookSite* sites,unsigned count)
{
    const char* build;size_t size=0;
    if(!runtime || !plan || plan->attempted)return 0;
    runtime->enabled=0;
    if(!context || !context->mod || !uss_sdk_has_read_code(context->api) || !context->api->hook ||
       !context->api->module_base || !context->api->build_id){plan->attempted=1;return 0;}
    build=context->api->build_id();
    if(!build || strcmp(build,"25480438") || context->api->module_base("game.dll",&size)!=context->game || size!=context->game_size){plan->attempted=1;return 0;}
    if(!extra_install_hooks(plan,context,sites,count,extra_sdk_pin,extra_sdk_hook))return 0;
    runtime->enabled=1;return 1;
}
#endif
