/* Internal owner/host interface; not a mod API or an arming interface. */
#ifndef EIF_REMOVAL_OWNER_DISPATCH_H
#define EIF_REMOVAL_OWNER_DISPATCH_H
#include "removal_native_adapter.h"
enum {EIF_OWNER_NATIVE=0,EIF_OWNER_REFUSED=1,EIF_OWNER_APPLIED=2};
unsigned eif_owner_removal_event(ErnRuntime*,uint32_t,uint32_t,uint32_t);
/* 165: one-time effect-thread binding (internal glue, no production caller). Distinct from the installer identity ErnRuntime.owner_thread. */
enum {EIF_BIND_BOUND=0,EIF_BIND_CONTEXT=1,EIF_BIND_ALREADY=2,EIF_BIND_BUSY=3,EIF_BIND_NOT_OWNED=4,EIF_BIND_IDENTITY=5,EIF_BIND_HOST=6};
unsigned eif_owner_removal_bind_effect_thread(ErnRuntime*);
typedef struct EifRemovalEntryObservation {
 uint32_t thread,session_thread,registered_owner,owner_thread;
 uint32_t callbacks,request_depth,hud_depth,history_active,history_open,history_busy;
 uint32_t entry_active,slot_phase,slot_active,retarget,action_pending,return_pending;
 uint64_t registration,epoch;
} EifRemovalEntryObservation;
int eif_owner_removal_observe(uint32_t,uint32_t,uint32_t,EifRemovalEntryObservation*);
enum {EIF_ARM_WAIT=0,EIF_ARM_READY=1,EIF_ARM_REFUSE=2,EIF_OWNER_MATCH=3};
unsigned eif_owner_removal_arm_ready(unsigned*);
unsigned eif_owner_removal_route(uint32_t,uint32_t,uint32_t);
typedef struct EifRemovalAttemptObservation {unsigned phase,capture_result,capture_reason,route_result,closure_result,departure_result,departure_reason,departure_kind,edo_stage,edo_sub,edo_asr_reason,edo_phase_calls,edo_phase_bytes,edo_total_calls,edo_total_bytes,edo_complete,pending_reason,history,row,exit_replay,presenter,active;uint32_t member;uint64_t registration;} EifRemovalAttemptObservation;
int eif_owner_removal_attempt_observe(EifRemovalAttemptObservation*);
#endif
