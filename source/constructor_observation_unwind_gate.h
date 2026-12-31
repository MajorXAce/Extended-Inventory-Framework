/* Call once before hook installation, never in a native callback.
 * OS-loaded owned module only; this does not validate a dynamic SDK trampoline. */
#ifndef USS_CONSTRUCTOR_OBSERVATION_UNWIND_GATE_H
#define USS_CONSTRUCTOR_OBSERVATION_UNWIND_GATE_H
#include <windows.h>
#include <stdint.h>
static inline int constructor_unwind_registered(uintptr_t image,const uintptr_t functions[3])
{
    unsigned i;HMODULE module=NULL;
    if(!image || !functions)return 0;
    for(i=0;i<3;++i){
        DWORD64 base=0;PRUNTIME_FUNCTION entry;
        if(!functions[i] || !GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                (LPCSTR)functions[i],&module) || (uintptr_t)module!=image)return 0;
        entry=RtlLookupFunctionEntry((DWORD64)functions[i],&base,NULL);
        if(!entry || base!=image || functions[i]-image!=entry->BeginAddress || entry->EndAddress<=entry->BeginAddress)return 0;
    }
    return 1;
}
#endif
