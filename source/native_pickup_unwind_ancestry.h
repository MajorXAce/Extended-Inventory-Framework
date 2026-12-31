/* Windows-only read-only ancestry evidence. No native calls, stack scanning,
 * fallback leaf guesses, allocation, hooks or ownership mutation. */
#ifndef EIF_NATIVE_PICKUP_UNWIND_ANCESTRY_H
#define EIF_NATIVE_PICKUP_UNWIND_ANCESTRY_H
#include <windows.h>
#include <stdint.h>
#include <string.h>
typedef enum NuaResult {
 NUA_INVALID=0,NUA_MATCH,NUA_METADATA_MISSING,NUA_BUDGET,NUA_STACK,NUA_FAULT
} NuaResult;
typedef struct NuaWitness {uint64_t wrapper_stack,frame_address;unsigned steps;} NuaWitness;
/* Find the NEAREST exact owned return PC. Match its actual frame address against
 * the active invocation afterward; never skip an inner wrapper to match an outer.
 * Caller supplies current-thread stack limits and a captured context. This uses
 * only registered metadata; missing metadata is refusal, not a guessed RET. */
static __declspec(noinline) NuaResult nua_nearest(const CONTEXT* captured,
 uint64_t return_pc,uint64_t frame_offset,uint64_t frame_size,
 uint64_t stack_low,uint64_t stack_high,unsigned budget,NuaWitness* output)
{
 CONTEXT c;unsigned step;
 if(!captured||!return_pc||!frame_size||!output||!budget||budget>64||
    stack_low>=stack_high||frame_offset>UINT64_MAX-frame_size)return NUA_INVALID;
 c=*captured;
 __try {
  for(step=0;step<budget;++step){
   DWORD64 base=0,establisher=0,old_stack=c.Rsp;PVOID handler=NULL;
   PRUNTIME_FUNCTION function;
   if(!c.Rip||c.Rsp<stack_low||c.Rsp>=stack_high||(c.Rsp&7))return NUA_STACK;
   if(c.Rip==return_pc){
    NuaWitness found;
    if(frame_offset+frame_size>stack_high-c.Rsp)return NUA_STACK;
    found=(NuaWitness){c.Rsp,c.Rsp+frame_offset,step};*output=found;return NUA_MATCH;
   }
   function=RtlLookupFunctionEntry(c.Rip,&base,NULL);
   if(!function)return NUA_METADATA_MISSING;
   if(c.Rip<base+function->BeginAddress||c.Rip>=base+function->EndAddress)return NUA_INVALID;
   RtlVirtualUnwind(UNW_FLAG_NHANDLER,base,c.Rip,function,&c,&handler,&establisher,NULL);
   if(c.Rsp<=old_stack||c.Rsp>stack_high)return NUA_STACK;
  }
 } __except(EXCEPTION_EXECUTE_HANDLER){return NUA_FAULT;}
 return NUA_BUDGET;
}
#endif
