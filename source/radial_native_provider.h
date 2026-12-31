#ifndef RADIAL_NATIVE_PROVIDER_H
#define RADIAL_NATIVE_PROVIDER_H
#include "radial_completion_component.h"
typedef struct RnpStats {unsigned setup_reads,setup_bytes,module_queries,build_queries,hook_calls,installed_mask;LONG observation_reads,observation_bytes,observation_modules,field_reads,field_bytes,ready,withdrawn,faults,matched_callers,unmatched_callers;uintptr_t last_caller;DWORD last_native_thread;DWORD owner_thread;uint64_t epoch,tick;int reason;} RnpStats;
enum {RNP_DISABLED=0,RNP_BAD_INIT=-10,RNP_NOT_ON_OWNER=-11,RNP_ALREADY_ATTEMPTED=-12,RNP_IDENTITY=-13,RNP_PARTIAL=-14,RNP_HELD_PHASE=-15,RNP_UNRESOLVED=-16};
/* Init stores original SDK/mod only. Prepare is an explicitly invoked trusted
 * post-load SDK-thread envelope; it installs pass-through hooks, never capture. */
int radial_lifecycle_native_component_init(const HfApi*,HfMod*);
int radial_native_provider_prepare(uint64_t epoch,uint64_t run_nonce);
int radial_native_provider_tick(uint64_t epoch,uint64_t tick);
int radial_native_provider_enable(void); /* Always HELD_PHASE. */
void radial_native_provider_stats(RnpStats*);
/* Explicit trusted owner command: finite raw UNQUALIFIED metadata only. */
int radial_native_provider_check_identity(void);
void radial_native_provider_withdraw(void);
int radial_native_provider_arm_metadata(uint64_t epoch,uint64_t nonce);
#endif
