/* Genuine native output preservation with explicit abnormal-exit observation.
 * No game addresses, SDK hooks, ownership policy or exception swallowing. */
#ifndef EIF_NATIVE_PICKUP_LIFETIME_BRIDGE_H
#define EIF_NATIVE_PICKUP_LIFETIME_BRIDGE_H
#include "native_pickup_invocation_bridge.h"
typedef struct NplOutputs {uint64_t rax,rdx,xmm0[2],xmm1[2];} NplOutputs;
_Static_assert(sizeof(NplOutputs)==48,"native output snapshot");
void npl_dispatch(NpiFrame*,NplOutputs*);
void npl_call_original(const NpiFrame*,NplOutputs*);
/* Must not throw or call gameplay functions. Original exception must propagate.
 * scope can be0 when before allocated a record then exited abnormally. */
void npl_abandoned(const NpiFrame*);
uint64_t npl_bridge(uint64_t,uint64_t,uint64_t,uint64_t,uint64_t,uint64_t,uint64_t);
void npl_after_dispatch(void);
extern void* npl_native_target;
#endif
