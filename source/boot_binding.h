#pragma once

#ifndef EIF_PROVIDER_BUILD
#define EIF_PROVIDER_BUILD 1
#endif
#include "eif.h"

typedef struct EifBootBinding {
    UssInitOrigin owner;
    EifRegisterFn register_slots;
    EifDrawFn draw;
} EifBootBinding;

typedef int (*EifBootResolve)(const HfApi*, HfMod*, EifBootBinding*);
#define EIF_BOOT_RESOLVE "eif_private_boot_v1_resolve"

/* Called synchronously from the admitted participant's boot GAME_LOADED
 * callback. This finds the decision producer, independently of who wins. */
static int eif_boot_rendezvous(const HfApi* api,HfMod* caller,EifBootBinding* binding)
{
    HfModInfo admitted[2] = {0};
    unsigned seen[2] = {0};
    if(!api || api->version!=20 || !caller || !binding ||
       !api->mods || !api->load_phase || api->load_phase(caller)!=HF_LOAD_BOOT)
        return 0;
    for(uint32_t i=0;;++i){
        HfModInfo row={.size=sizeof row};
        if(!api->mods(caller,i,&row))break;
        for(unsigned role=0;role<2;++role){
            if(strcmp(row.id,ids[role]))continue;
            if(seen[role]++)return 0;
            if(row.loaded && row.kind==HF_MOD_CODE)admitted[role]=row;
        }
    }
    unsigned role=admitted[0].loaded?0:1;
    wchar_t path[MAX_PATH];
    HMODULE image=NULL;
    if(!admitted[role].loaded || !derive_path(admitted[role].folder,role,path) ||
       !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,path,&image))
        return 0;
    FARPROC resolve=GetProcAddress(image,EIF_BOOT_RESOLVE);
    if(!in_image(image,resolve))return 0;
    return ((EifBootResolve)(void*)resolve)(api,caller,binding);
}
