/* OFFLINE RESEARCH coordinator. No concrete reader, allocator, patcher or enable API.
 * Early empty roots are admission evidence, NOT execution exclusion. The installation
 * provider must independently establish its reviewed synchronization/ownership contract. */
#ifndef USS_STARTUP_PATCH_COORDINATOR_H
#define USS_STARTUP_PATCH_COORDINATOR_H
#include "call_retarget_research.h"
#ifdef USS_ACTIVE_CALLER_ASSIGNMENT
#include "assignment_patch_transaction.h"
enum { STARTUP_PATCH_RVA=0x128649a,STARTUP_PATCH_BYTES=7 };
#else
enum { STARTUP_PATCH_RVA=0x128649c,STARTUP_PATCH_BYTES=5 };
#endif
enum StartupPhase {STARTUP_NEW,STARTUP_REFUSED,STARTUP_PREPARATION_UNCERTAIN,
 STARTUP_PREPARED_REFUSED,STARTUP_NOT_APPLIED,STARTUP_APPLIED_DORMANT,STARTUP_PATCH_UNCERTAIN,
 STARTUP_BAD_ARGUMENTS,STARTUP_ALREADY_ATTEMPTED};
typedef struct StartupWitness {
 uintptr_t game;size_t size;uint64_t roots[3];
 unsigned root_mask,coherent,build_matches,pins_match,game_loaded_event,state_none;
} StartupWitness;
typedef struct StartupPlan {
 uintptr_t site,native_target,wrapper,relay;unsigned resolver_disabled;
} StartupPlan;
typedef struct StartupSetup {
 volatile LONG claimed;enum StartupPhase phase;
 unsigned resources_may_exist,patch_may_exist;
} StartupSetup;
typedef struct StartupOps {
 void* user;
 int (*observe)(void*,StartupWitness*);
 /* Prepare target/relay/unwind and keep resolver disabled. Failure/exception may
  * still leave resources published; retain them, never infer safe automatic free. */
 int (*prepare)(void*,const StartupWitness*,StartupPlan*);
 /* Use the concrete binding readiness query, not the plan's resolver flag alone. */
 int (*ready)(void*,const StartupWitness*,const StartupPlan*);
 /* Must re-observe startup identity/roots/state AND readiness inside exclusion,
  * before mutation; also revalidate full CALL/target and ownership.
  * HFCR_NOT_APPLIED promises zero patch mutation. No enabling inside this callback. */
 int (*install)(void*,const StartupWitness*,const StartupPlan*);
} StartupOps;
static int startup_witness_valid(const StartupWitness* w)
{
 return w->game&&w->size>0x346d567&&w->size<=UINTPTR_MAX-w->game&&
  w->root_mask==7&&w->coherent&&w->build_matches&&w->pins_match&&
  w->game_loaded_event&&w->state_none&&!w->roots[0]&&!w->roots[1]&&!w->roots[2];
}
static enum StartupPhase startup_setup(StartupSetup* s,const StartupOps* ops)
{
 StartupWitness before={0},again={0};StartupPlan plan={0};uint8_t encoded[5];int status;
 if(!s||!ops||!ops->observe||!ops->prepare||!ops->ready||!ops->install)return STARTUP_BAD_ARGUMENTS;
 if(InterlockedCompareExchange(&s->claimed,1,0))return STARTUP_ALREADY_ATTEMPTED;
 /* Safe pre-entry default if observation itself raises. No automatic retry. */
 s->phase=STARTUP_REFUSED;
 if(!ops->observe(ops->user,&before)||!startup_witness_valid(&before))return s->phase;
 s->resources_may_exist=1;s->phase=STARTUP_PREPARATION_UNCERTAIN;
 if(!ops->prepare(ops->user,&before,&plan))return s->phase;
 s->phase=STARTUP_PREPARED_REFUSED;
 if(plan.site!=before.game+STARTUP_PATCH_RVA||plan.native_target!=before.game+0xfd9d40||
  !plan.wrapper||!plan.resolver_disabled||
  !hfcr_encode(plan.site,plan.relay?plan.relay:plan.wrapper,encoded))return s->phase;
 if(!ops->observe(ops->user,&again)||!startup_witness_valid(&again)||
  before.game!=again.game||before.size!=again.size||!ops->ready(ops->user,&again,&plan))return s->phase;
 /* Before the first potentially mutating call, publish an uncertain terminal state.
  * An exception after a partial write may not turn this back into NOT_APPLIED. */
 s->patch_may_exist=1;s->phase=STARTUP_PATCH_UNCERTAIN;
 status=ops->install(ops->user,&again,&plan);
 if(status==HFCR_NOT_APPLIED){s->patch_may_exist=0;s->phase=STARTUP_NOT_APPLIED;}
 else if(status==HFCR_APPLIED)s->phase=STARTUP_APPLIED_DORMANT;
 return s->phase;
}
#endif
