#include "radial_completion_contract.h"
/* Frame memory belongs to this adapter, never to a retired engine object.
 * No first-chance notification is completion: only unwind flags release scope. */
EXCEPTION_DISPOSITION rlc_abandon_handler(EXCEPTION_RECORD* e,void* frame,CONTEXT* context,DISPATCHER_CONTEXT* dispatcher){
 unsigned char* p=(unsigned char*)frame;
 (void)context;(void)dispatcher;
 if(e->ExceptionFlags&(EXCEPTION_UNWINDING|EXCEPTION_EXIT_UNWIND)){
  volatile uint64_t* phase=(volatile uint64_t*)(p+RLC_PHASE_OFFSET);
  uint64_t token=*(uint64_t*)(p+RLC_SCOPE_OFFSET);
  if(*phase&&token){
   *phase=0; /* Commit discharge before a potentially failing observer callback. */
   __try{rlc_unwind_abandon(token);}__except(EXCEPTION_EXECUTE_HANDLER){}
  }
 }
 return ExceptionContinueSearch;
}
