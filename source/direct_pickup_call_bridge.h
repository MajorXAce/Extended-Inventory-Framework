/* Five-argument assignment seam. Original arguments are immutable observations.
 * No game lookup, routing policy or patch installation is implemented here. */
#ifndef USS_DIRECT_PICKUP_CALL_BRIDGE_H
#define USS_DIRECT_PICKUP_CALL_BRIDGE_H
#include <stdint.h>
#include <stddef.h>
typedef struct DpPickupCallFrame {
    uint64_t manager,actor,member,original_role;
    uint64_t fifth_byte,caller_return,route;
} DpPickupCallFrame;
_Static_assert(sizeof(DpPickupCallFrame)==56,"pickup frame size");
_Static_assert(offsetof(DpPickupCallFrame,fifth_byte)==32,"pickup fifth offset");
_Static_assert(offsetof(DpPickupCallFrame,route)==48,"pickup route offset");
/* Return exactly 1 only after the routing adapter consumed a valid reservation.
 * Every other result forwards the original role; this does NOT solve D1 conflicts. */
unsigned dp_pickup_before(const DpPickupCallFrame* frame);
void dp_pickup_after(const DpPickupCallFrame* frame,uint64_t native_rax);
extern void* dp_pickup_native_target;
uint64_t dp_pickup_bridge(uint64_t manager,uint64_t actor,uint64_t member,uint64_t role,unsigned char fifth);
#endif
