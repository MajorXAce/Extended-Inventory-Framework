#ifndef EIF_SPLIT_COLD_LOOKUP_H
#define EIF_SPLIT_COLD_LOOKUP_H
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>
#include <string.h>
#include <stddef.h>
#include "hellforge_mod.h"

/* The private plan uses DLL-only mods. Mods supplies the folder, so the
 * expected image is exactly <absolute folder>\<declared basename>. */
static inline FARPROC eif_split_export(const HfApi* api,HfMod* caller,
    const char* mod_id,const wchar_t* basename,const char* symbol)
{
    if(!api||api->size<offsetof(HfApi,mods)+sizeof api->mods||!api->mods||
       !caller||!mod_id||!basename||!symbol)return NULL;
    HfModInfo info={.size=sizeof(HfModInfo)};
    wchar_t folder[MAX_PATH],path[MAX_PATH],actual[MAX_PATH];
    int found=0;
    for(uint32_t i=0;api->mods(caller,i,&info);++i){
        if(!info.id||strcmp(info.id,mod_id))continue;
        if(found||!info.loaded||info.kind!=HF_MOD_CODE||!info.folder||
           !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,info.folder,-1,folder,MAX_PATH))return NULL;
        const size_t length=wcslen(folder);
        if(length<3||folder[1]!=L':'||(folder[2]!=L'\\'&&folder[2]!=L'/')||
           wcschr(basename,L'\\')||wcschr(basename,L'/'))return NULL;
        int written=swprintf(path,MAX_PATH,L"%ls%ls%ls",folder,
            folder[length-1]==L'\\'||folder[length-1]==L'/'?L"":L"\\",basename);
        if(written<0||written>=MAX_PATH)return NULL;
        found=1;
    }
    if(!found)return NULL;
    wchar_t full[MAX_PATH];
    DWORD length=GetFullPathNameW(path,MAX_PATH,full,NULL);
    if(!length||length>=MAX_PATH)return NULL;
    HMODULE image=GetModuleHandleW(full);
    if(!image)return NULL;
    length=GetModuleFileNameW(image,actual,MAX_PATH);
    if(!length||length>=MAX_PATH||CompareStringOrdinal(full,-1,actual,-1,TRUE)!=CSTR_EQUAL)return NULL;
    FARPROC address=GetProcAddress(image,symbol);
    HMODULE export_image=NULL;
    /* A forwarded or foreign export does not belong to this roster image. */
    if(!address||!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|
       GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)address,&export_image)||export_image!=image)return NULL;
    return address;
}
#endif

