/* Private 012 generated-frame contract, not an SDK hook installer. */
#ifndef RADIAL_COMPLETION_CONTRACT_H
#define RADIAL_COMPLETION_CONTRACT_H
#include <windows.h>
#include <stdint.h>
#include <excpt.h>
#define RLC_SCOPE_OFFSET 0xC0u
#define RLC_PHASE_OFFSET 0xC8u
#define RLC_ENTRY_DELTA 0xFC8u
/* Invoked only on actual unwind through an armed adapter frame. It must abandon
 * the resident scope, without normalPOST or any native object dereference. */
void rlc_unwind_abandon(uint64_t token);
EXCEPTION_DISPOSITION rlc_abandon_handler(EXCEPTION_RECORD*,void*,CONTEXT*,DISPATCHER_CONTEXT*);
#endif
