/* Native interaction invocation observation; no routing, SDK or game addresses.
 * Seven integer/pointer argument slots, preserved as raw x64 values.
 * callee_entry_stack predicts the immediate target entry; a downstream calling
 * detour can add frames before the actual native entry. Do not equate them. */
#ifndef EIF_NATIVE_PICKUP_INVOCATION_BRIDGE_H
#define EIF_NATIVE_PICKUP_INVOCATION_BRIDGE_H
#include <stdint.h>
#include <stddef.h>
typedef struct NpiFrame {
 uint64_t args[7],caller_return,caller_stack,callee_entry_stack,scope;
} NpiFrame;
_Static_assert(sizeof(NpiFrame)==88,"invocation frame size");
_Static_assert(offsetof(NpiFrame,caller_return)==56,"return offset");
_Static_assert(offsetof(NpiFrame,caller_stack)==64,"caller stack offset");
_Static_assert(offsetof(NpiFrame,callee_entry_stack)==72,"native entry offset");
_Static_assert(offsetof(NpiFrame,scope)==80,"scope offset");
uint64_t npi_before(const NpiFrame*);
void npi_after(const NpiFrame*,uint64_t native_rax);
extern void* npi_native_target;
uint64_t npi_bridge(uint64_t,uint64_t,uint64_t,uint64_t,uint64_t,uint64_t,uint64_t);
#endif
