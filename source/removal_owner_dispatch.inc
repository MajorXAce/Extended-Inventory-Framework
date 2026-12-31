/* One retained owner work record for this prototype registration. It is never
 * reset or reused. Later pool integration owns repeated registration lifetimes.
 * This composes existing owner operations; it does not grant native authority. */
#include "removal_owner_dispatch.h"
enum {EOW_FRESH=0,EOW_PREPARED,EOW_CLOSING,EOW_READY,EOW_COMMITTED,EOW_UNCERTAIN};
typedef struct EifOwnerRemoval {
 unsigned phase,capture_result,capture_reason,route_result,closure_result;ErnRuntime* runtime;EifPreflightIdentity identity;
 EifOwnerCaptureContext before;EraScope scope;EifPreflightReport pending;
 ErcConsumers consumers;EifDepartureCommitReport departure;
 /* 165: the registration the effect thread was bound for. Never rewritten; a different current registration or epoch refuses before any effect. */
 unsigned bound;EifPreflightIdentity bound_identity;uint64_t bound_epoch;
} EifOwnerRemoval;
static EifOwnerRemoval eif_initial_owner_removal;
static EifOwnerRemoval* eif_operation_work(void);
#define eif_owner_removal (*eif_operation_work())
static int eif_owner_removal_capture(void* user,ExtraSlotEvidence* evidence,uint32_t* held){
 EifOwnerRemoval* work=(EifOwnerRemoval*)user;ExtraPlatformCapture cap={0};
 if(!work||work->phase!=EOW_READY||!ro_owner_thread()||
 !dis_capture_bound(&cand_session,&cap)||CAND_SLOT.registration!=work->identity.registration||
 cap.evidence.member.entity!=work->identity.member||!imr_handle_equal(cand_presentation.handle,work->identity.handle))return 0;
 *evidence=cap.evidence;*held=cap.inventory.held;return 1;
}
static int eif_owner_removal_returned(void* user,ErnRuntime* runtime){
 EifOwnerRemoval* work=(EifOwnerRemoval*)user;unsigned result;
 if(!work||work->runtime!=runtime||runtime->scope!=&work->scope||work->phase!=EOW_READY)return 0;
 result=eif_commit_departure(&work->identity,&work->before,runtime,&work->departure);
 if(result!=EIF_DC_COMMITTED){work->phase=EOW_UNCERTAIN;return 0;}
 work->phase=EOW_COMMITTED;return 1;
}
/* 165: bind the gameplay effect thread ONCE, from the ACTUAL current registration, on its qualified owner thread, before any effect.
 * The protecting interval is the shared adapter state, not a thread-local counter: no effect interval can start until effect_thread equals the
 * calling thread (ern_event5 requires it), so with scope/capture unset, inflight 0, not uncertain and effect_thread 0 nothing can be running or borrowed.
 * It never touches the installer identity, the original pointers, uncertainty, scopes or pending work, and it cannot rebind an entered runtime. */
static unsigned eif_owner_removal_bind(EifOwnerRemoval* work,ErnRuntime* runtime){
 EifPreflightIdentity identity;EifOwnerCaptureContext context;unsigned reason=0;
 if(!work||!runtime||!ro_owner_thread())return EIF_BIND_CONTEXT;
 if(work->bound||work->phase!=EOW_FRESH||InterlockedCompareExchange(&runtime->effect_thread,0,0))return EIF_BIND_ALREADY;
 if(!runtime->owner_thread||runtime->scope||runtime->capture||runtime->user||runtime->application_returned||ern_active||
 InterlockedCompareExchange(&runtime->inflight,0,0)||InterlockedCompareExchange(&runtime->uncertain,0,0)||!runtime->release||
 !InterlockedCompareExchangePointer((PVOID volatile*)&runtime->funnel_original,NULL,NULL)||
 !InterlockedCompareExchangePointer((PVOID volatile*)&runtime->application_original,NULL,NULL))return EIF_BIND_BUSY;
 if(CAND_SLOT.phase==EXTRA_EMPTY||!CAND_SLOT.active||eif_state_retired(cand_registry(),&CAND_SLOT))return EIF_BIND_NOT_OWNED;
 identity=(EifPreflightIdentity){cand_registry(),&CAND_SLOT,cand_presentation.handle,CAND_SLOT.registration,CAND_SLOT.evidence.member.entity,GetCurrentThreadId()};
 memset(&context,0,sizeof context);
 if(eif_capture_removal_owner_context(&identity,&context,&reason)!=EIF_OC_CAPTURED)return EIF_BIND_IDENTITY;
 if(InterlockedCompareExchange(&runtime->effect_thread,(LONG)GetCurrentThreadId(),0)!=0)return EIF_BIND_ALREADY;   /* published last */
 work->bound_identity=identity;work->bound_epoch=context.source.epoch;work->bound=1;return EIF_BIND_BOUND;
}
/* The caller supplies an already qualified original chain and native ABI.
 * No effect starts before the actual capture, route and local closures pass.
 * A partial closure is retained; refusal never retries or reopens consumers. */
static unsigned eif_owner_removal_dispatch(EifOwnerRemoval* work,ErnRuntime* runtime,uint32_t owner,uint32_t requested,uint32_t publish){
 ExtraRemovalRequest request;unsigned reason=0,result;ExtraRemovalPlan plan={0}; uint32_t registered;
 /* 164 classification order. The host consumes every result except NATIVE, so a refusal here DROPS the game's event.
 * 1) Stateless exclusions: no state is read, any thread, even without work/runtime. */
 if(requested!=3||publish!=1)return EIF_OWNER_NATIVE;
 /* 2) One atomic hint, used ONLY to exclude a definitely different or absent registered owner. The same id is NOT proof of
 *    ownership; no CAND_SLOT, registry or retirement state is read before the foreign-thread decision below. */
 registered=(uint32_t)InterlockedCompareExchange(&cand.registered_owner,0,0);
 if(!registered||owner!=registered)return EIF_OWNER_NATIVE;
 /* 3) Same owner id but no usable work/runtime, or a thread that is not the session thread: laboratory REFUSAL (consumed, zero release).
 *    Not native-forwarded through unqualified extra-slot state, and not a safe or release-ready decision. */
 if(!work||!runtime||!ro_owner_thread())return EIF_OWNER_REFUSED;
 /* 4) Owner thread: full current not-ours classification before any work-state refusal. */
 if(CAND_SLOT.phase==EXTRA_EMPTY||owner!=CAND_SLOT.evidence.owner.binding.owner||!CAND_SLOT.active||
 eif_state_retired(cand_registry(),&CAND_SLOT))return EIF_OWNER_NATIVE;
 if(work->phase!=EOW_FRESH||!work->bound||runtime->scope||ern_active||InterlockedCompareExchange(&runtime->inflight,0,0)||
 InterlockedCompareExchange(&runtime->uncertain,0,0)||!ern_effect_thread_current(runtime)||!runtime->release||
 !InterlockedCompareExchangePointer((PVOID volatile*)&runtime->funnel_original,NULL,NULL)||
 !InterlockedCompareExchangePointer((PVOID volatile*)&runtime->application_original,NULL,NULL))return EIF_OWNER_REFUSED;
 work->identity=(EifPreflightIdentity){cand_registry(),&CAND_SLOT,cand_presentation.handle,CAND_SLOT.registration,CAND_SLOT.evidence.member.entity,GetCurrentThreadId()};
 if(work->identity.registry!=work->bound_identity.registry||work->identity.state!=work->bound_identity.state||work->identity.registration!=work->bound_identity.registration||
 work->identity.member!=work->bound_identity.member||!imr_handle_equal(work->identity.handle,work->bound_identity.handle))return EIF_OWNER_REFUSED;   /* 165: not the registration the thread was bound for */
 work->capture_result=eif_capture_removal_owner_context(&work->identity,&work->before,&reason);work->capture_reason=reason;
 if(work->capture_result!=EIF_OC_CAPTURED||work->before.source.epoch!=work->bound_epoch)return EIF_OWNER_REFUSED;
 request=(ExtraRemovalRequest){0x10a269c,owner,requested,publish,work->before.held,GetCurrentThreadId(),1,work->before.source.epoch};
 work->route_result=extra_removal_plan(cand_registry(),&request,&work->identity.handle,&work->before.evidence,&plan);
 if(work->route_result!=ERR_EXTRA)return EIF_OWNER_REFUSED;
 if(era_prepare(&work->scope,cand_registry(),&request,&work->identity.handle,&work->before.evidence)!=ERR_EXTRA)return EIF_OWNER_REFUSED;
 work->runtime=runtime;work->phase=EOW_PREPARED;
 result=erc_before_member_removal(&work->identity,&work->before.evidence,EIF_ENCLOSE_NONE,&work->pending,&work->consumers);
 work->phase=EOW_CLOSING;work->closure_result=result;
 if(result!=ERC_CLOSED)return EIF_OWNER_REFUSED;
 work->phase=EOW_READY;runtime->scope=&work->scope;runtime->user=work;
 runtime->capture=eif_owner_removal_capture;runtime->application_returned=eif_owner_removal_returned;
 result=ern_event5(runtime,owner,requested,publish);
 if(result!=ERA_APPLIED||work->phase!=EOW_COMMITTED){work->phase=EOW_UNCERTAIN;InterlockedExchange(&runtime->uncertain,1);return EIF_OWNER_REFUSED;}
 return EIF_OWNER_APPLIED;
}
unsigned eif_owner_removal_bind_effect_thread(ErnRuntime* runtime){return eif_owner_removal_bind(&eif_owner_removal,runtime);}
unsigned eif_owner_removal_event(ErnRuntime* runtime,uint32_t owner,uint32_t requested,uint32_t publish){
 return eif_owner_removal_dispatch(&eif_owner_removal,runtime,owner,requested,publish);
}

/* Dormant-source observation only. Arguments/atomic owner hint precede thread
 * qualification; foreign callbacks never inspect owner-only state. No game
 * memory reads, effects, consumer closure or native calls. */
int eif_owner_removal_observe(uint32_t owner,uint32_t requested,uint32_t publish,EifRemovalEntryObservation* output){
 EifRemovalEntryObservation o={0};uint32_t registered;
 if(!output||requested!=3||publish!=1)return 0;
 registered=(uint32_t)InterlockedCompareExchange(&cand.registered_owner,0,0);
 if(!registered||owner!=registered)return 0;
 o.thread=GetCurrentThreadId();o.registered_owner=registered;o.owner_thread=(uint32_t)ro_owner_thread();
 o.session_thread=(uint32_t)InterlockedCompareExchange((volatile LONG*)&cand_session.thread,0,0);
 if(o.owner_thread){
  o.callbacks=hic_action_owner.callbacks;o.request_depth=ro_depth;o.hud_depth=hic_hud_depth;
  o.history_active=hic.lifetime.active;o.history_open=hic.lifetime.scope.open;o.history_busy=hic.lifetime.scope.busy;
  o.entry_active=CAND_ENTRY.active;o.slot_phase=CAND_SLOT.phase;o.slot_active=CAND_SLOT.active;
  o.retarget=hic_retarget.active;o.action_pending=nah.adapter.prepared&&!nah.adapter.completed;
  o.return_pending=nrr.adapter.waiting||nar.waiting;o.registration=CAND_SLOT.registration;o.epoch=cand_session.epoch_cell;
 }
 *output=o;return 1;
}

/* Readiness excludes known pending work; only the subsequent typed bind and
 * effect-boundary checks can admit the operation. No game reads or effects. */
unsigned eif_owner_removal_arm_ready(unsigned* reason){
 EifPreflightIdentity id;EifPreflightReport pf;unsigned result;
 if(reason)*reason=0;
 if(!ro_owner_thread()||!cand.activation_ok||!cand.nsc_ready||CAND_SLOT.phase!=EXTRA_BOUND||!CAND_SLOT.active||
 eif_state_retired(cand_registry(),&CAND_SLOT))return EIF_ARM_WAIT;
 id=(EifPreflightIdentity){cand_registry(),&CAND_SLOT,cand_presentation.handle,CAND_SLOT.registration,CAND_SLOT.evidence.member.entity,GetCurrentThreadId()};
 result=eif_removal_preflight(&id,&CAND_SLOT.evidence,EIF_ENCLOSE_NONE,&pf);if(reason)*reason=pf.reason;
 return result==EIF_PF_LOCAL_READY?EIF_ARM_READY:(result==EIF_PF_BUSY?EIF_ARM_WAIT:EIF_ARM_REFUSE);
}
/* Conservative classification for a terminal laboratory refusal. It can deny
 * matching traffic, never authorize an effect, and never reads owner state on
 * a foreign thread. Original dispatch keeps its existing complete validation. */
unsigned eif_owner_removal_route(uint32_t owner,uint32_t requested,uint32_t publish){
 uint32_t registered;
 if(requested!=3||publish!=1)return EIF_OWNER_NATIVE;
 registered=(uint32_t)InterlockedCompareExchange(&cand.registered_owner,0,0);
 if(!registered||owner!=registered)return EIF_OWNER_NATIVE;
 if(!ro_owner_thread())return EIF_OWNER_REFUSED;
 if(CAND_SLOT.phase==EXTRA_EMPTY||owner!=CAND_SLOT.evidence.owner.binding.owner||!CAND_SLOT.active||eif_state_retired(cand_registry(),&CAND_SLOT))return EIF_OWNER_NATIVE;
 return EIF_OWNER_MATCH;
}
int eif_owner_removal_attempt_observe(EifRemovalAttemptObservation* output){
 EifRemovalAttemptObservation o={0};if(!output||!ro_owner_thread())return 0;
 o.phase=eif_owner_removal.phase;o.capture_result=eif_owner_removal.capture_result;o.capture_reason=eif_owner_removal.capture_reason;
 o.route_result=eif_owner_removal.route_result;o.closure_result=eif_owner_removal.closure_result;o.pending_reason=eif_owner_removal.pending.reason;
 o.history=eif_owner_removal.consumers.history;o.row=eif_owner_removal.consumers.row;o.exit_replay=eif_owner_removal.consumers.exit_replay;
 o.presenter=eif_owner_removal.consumers.presenter;o.active=eif_owner_removal.consumers.active;o.departure_result=eif_owner_removal.departure.result;o.departure_reason=eif_owner_removal.departure.reason;
 o.departure_kind=eif_owner_removal.departure.kind;o.edo_stage=eif_owner_removal.departure.edo_stage;o.edo_sub=eif_owner_removal.departure.edo_sub;o.edo_asr_reason=eif_owner_removal.departure.edo_asr_reason;o.edo_phase_calls=eif_owner_removal.departure.edo_phase_calls;o.edo_phase_bytes=eif_owner_removal.departure.edo_phase_bytes;o.edo_total_calls=eif_owner_removal.departure.edo_total_calls;o.edo_total_bytes=eif_owner_removal.departure.edo_total_bytes;o.edo_complete=eif_owner_removal.departure.edo_complete;o.member=eif_owner_removal.bound?eif_owner_removal.bound_identity.member:eif_owner_removal.identity.member;o.registration=eif_owner_removal.bound?eif_owner_removal.bound_identity.registration:eif_owner_removal.identity.registration;*output=o;return 1;
}
