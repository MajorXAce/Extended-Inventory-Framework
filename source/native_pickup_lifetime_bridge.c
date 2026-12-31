#include <windows.h>
#include "native_pickup_lifetime_bridge.h"
#include "pickup_callback_admission.h"
/* Implemented by the actual owning pickup candidate; both are nonthrowing
 * bookkeeping only. Immutable native configuration is never changed here. */
extern int npl_frame_enter(const NpiFrame*,NpaTicket*);
extern void npl_frame_leave(const NpiFrame*,NpaTicket*,unsigned);
void npl_dispatch(NpiFrame* frame,NplOutputs* outputs)
{
 NpaTicket ticket={0};volatile unsigned admitted=0,completed=0;
 __try {
  admitted=(unsigned)npl_frame_enter(frame,&ticket);
  if(admitted)frame->scope=npi_before(frame);
  npl_call_original(frame,outputs); /* exactly once even when admission is closed */
  if(admitted)npi_after(frame,outputs->rax);
  completed=1;
 } __finally {
  if(admitted){
   __try {if(!completed)npl_abandoned(frame);}
   __finally {npl_frame_leave(frame,&ticket,completed);}
  }
 }
}
