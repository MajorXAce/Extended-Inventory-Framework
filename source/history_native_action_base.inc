/* PRIVATE single native5 handoff experiment. No automatic restoration.
 * Retains controlled draw/HUD/pickup; exact request caller only; stop after completion. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <limits.h>
#include "native_action_capture.h"
#include "late_apply_observer.h"
#include "pending_snapshot_taps.h"
#line 7
#include "native_action_call_boundary.h"
#ifdef NAH_RETURN_RESTORE
#include "native_temporary_return_call_boundary.h"
#endif
static void nah_state(void*,uint32_t,uint32_t);
static void nah_apply(void*,uint32_t,uint32_t);
static void nah_tick(HfMod*,float,void*);
#define RO_STATE_ENTRY nah_state
#define RO_APPLY_ENTRY nah_apply
#define RO_TICK_ENTRY hic_tick
#include "request_origin_candidate.c"
#include "late_apply_emit.h"
#line 18
typedef struct NativeActionHandoff {
 NativeActionAdapter adapter;NativeActionCallBoundary boundary;
 NacDiagnostic capture_diagnostic;NasIdentity identity;unsigned attempted,reason,first_failure,captures,reads,bytes,logged;
 uint64_t apply_now;uint32_t owner_capacity_before,owner_capacity_apply;unsigned scope_open_before,scope_apply_open_before,scope_finished_before,scope_failed_before,owner_lifetime_equal,owner_strict_equal;const char* apply_stage;uint32_t apply_selected,apply_held,apply_mode,apply_pending,apply_phase,apply_row_selector,apply_incoming;
 uint64_t last_capture;uint32_t final_held,final_selected;
} NativeActionHandoff;
static NativeActionHandoff nah;
/* R338: a paired Resupply claim names the departing member's own slot/presentation/selection/handle. All-zero (default) keeps the single-slot behaviour byte for byte. */
typedef struct NahMemberContext {ExtraSlotState* slot;MemberPresentation* presentation;NativeOwnedSelection* selection;const InventorySlotHandle* handle;} NahMemberContext;
static NahMemberContext nah_member;
#if defined(EIF_UPSTREAM_READOUT) && EIF_UPSTREAM_READOUT
static UprMark upr_prepare_mark,upr_apply_mark;   /* saved at capture time beside hic_prepare_capture/hic_apply_capture; seq 0 = association unavailable */
#endif
/* R340 F1: result of the history writer for THE SAME claimed arm. Filled once, synchronously, at the end of the claimed state scope. valid=1 only for a completed
 * helper callback (stores + readback/commit + scope close) whose request serial equals this arm's lifetime serial. Never written by later work; never replayed. */
typedef struct NahArmReceipt {
 unsigned valid;       /* 1 = this arm's own helper result is a confirmed success */
 unsigned reason;      /* 0 ok; otherwise why not (see pair_arm_receipt_close) */
 uint64_t serial;      /* history request serial of THIS arm */
 uint64_t session;     /* epoch at claim */
 uint32_t requested;uintptr_t record;uint32_t owner;
 InventorySlotHandle handle;uint32_t registered_selector;
} NahArmReceipt;
static NahArmReceipt nah_receipt;
#ifdef EIF_163_PAIR_PICKUP
static void nah_member_publish(void);
#else
static void nah_member_publish(void){}
#endif
static struct {uint64_t token,registration;unsigned commits,valid;} nah_return_stamp;   /* R350: by-value stamp of the claimed return; the later ordinary transition must be strictly newer */
static unsigned nah_stock_cleanups,nah_stock_cleanup_reason;
#ifdef EIF_163_PAIR_PICKUP
static int nah_member_stock_cleanup(void); /* defined with the paired owner */
#else
static int nah_member_stock_cleanup(void){return 0;}
#endif
static unsigned nah_member_cycles;
static uint64_t nah_return_session; /* R342: epoch pinned when a paired return is claimed (0 = single-slot behaviour, unchanged) */
static int nah_receipt_current(void); /* defined after the history state (correction_candidate.c) */
#define NAH_SLOT (nah_member.slot?nah_member.slot:&CAND_SLOT)
#define NAH_PRESENTATION (nah_member.presentation?nah_member.presentation:&cand_presentation)
#define NAH_SELECTION (nah_member.selection?nah_member.selection:&cand_nsc)
#define NAH_HANDLE (nah_member.handle?nah_member.handle:&cand_presentation.handle)
#ifdef NAH_TEST
static int (*nah_capture_test)(unsigned,NativeActionCapture*);
#endif
static uint64_t nah_now(void* user){(void)user;return CAND_NOW();}
static int nah_capture(unsigned incoming,NativeActionCapture* output)
{
 int ok;++nah.captures;
#ifdef NAH_TEST
 if(nah_capture_test)return nah_capture_test(incoming,output);
#endif
 ok=nac_capture_registered(&cand_session.runtime.platform,NAH_SLOT,&nah.identity,incoming,output,&nah.capture_diagnostic);
 if(ok){nah.reads+=output->reads;nah.bytes+=output->bytes;}return ok;
}

#ifdef NAH_MENU_TRACE
/* Input-edge snapshots, not inferred menu states. No hook/native effects. */
typedef struct NativeMenuEntryTrace {unsigned events,started,last_down,valid;uint32_t selected,held,mode,recent,previous,support;unsigned extra_active,publisher_ready;} NativeMenuEntryTrace;
static NativeMenuEntryTrace nme;
#ifdef NAH_TEST
static unsigned nme_test_down;
#endif
static void nme_tick(void)
{
 ExtraPlatformCapture cap={0};unsigned down;
 if(nme.events>=8||cand.stopped||!ro_owner_thread()||!cand.activation_ok||CAND_SLOT.phase!=EXTRA_BOUND)return;
#ifdef NAH_TEST
 down=nme_test_down;
#else
 down=CAND_KEY(VK_CONTROL);
#endif
 if(!nme.started&&(!CAND_SLOT.active||CAND_ENTRY.active||nsc_outstanding(&cand_nsc)))return;
 if(nme.started&&down==nme.last_down)return;
 nme.last_down=down;nme.started=1;++nme.events;
 nme.valid=(unsigned)dis_capture_bound(&cand_session,&cap);
 nme.selected=nme.valid?cap.inventory.active_selector:0;nme.held=nme.valid?cap.inventory.held:0;
 nme.mode=nme.valid?binding_u32(cap.action.row+4):0;nme.recent=nme.valid?binding_u32(cap.action.row+8):0;nme.previous=nme.valid?binding_u32(cap.action.row+12):0;
 nme.support=nme.valid?binding_u32(cap.inventory.row+8):0;nme.extra_active=CAND_SLOT.active;nme.publisher_ready=atomic_load(&cand_presentation.ready);
 cand_log("MENU-ENTRY SNAPSHOT event=%u ctrl_down=%u valid=%u selected=%u held=%u mode=%u history=%u/%u ordinary=%u extra_active=%u publisher_ready=%u publisher_blocked=%u read_calls=%u read_bytes=%u input_edge_only=1 ui_state_uninferred=1",nme.events,down,nme.valid,nme.selected,nme.held,nme.mode,nme.recent,nme.previous,nme.support,nme.extra_active,nme.publisher_ready,atomic_load(&cand_presentation.blocked),cap.read_calls,cap.read_bytes);
}
#endif
#ifdef NAH_RETURN_OBSERVER
typedef struct NativeReturnObservation {unsigned waiting,requests,applies,before_seen,before_valid,recorder_logged,hold_logged;uint32_t before_selected,before_held;uint64_t deadline,first_request,last_capture;uint32_t selected,held;const char* terminal;} NativeReturnObservation;
static NativeReturnObservation nar;
#ifdef NAH_RETURN_RESTORE
typedef struct NativeRestoreWork {NativeTemporaryReturn adapter;NativeReturnCallBoundary boundary;const char* stage;unsigned rewritten,completed_logged;uint64_t hold_deadline;} NativeRestoreWork;
static NativeRestoreWork nrr;
/* R355: the existing managed return-window terminal predicate, centralised. WAIT_TIMEOUT = observation window (nar.deadline); RETURN_TIMEOUT = 10 s after the first return request.
 * nar_tick applies it on ticks; fresh claim / pre-original-entry checks apply it at the instant of a hook so a callback before the next tick is not admitted into an already-terminal window.
 * This is managed lifecycle consistency, not an expired native token or caller provenance. */
/* R357: by-value stamp of ONE existing return token whose state AND apply originals both returned normally while the managed window was still open (taken at the moment ntr_wait made the return "waiting").
 * It lets the existing settlement check (ntr_complete, its own fresh exact checks and unchanged transaction deadline) run after the observation cutoff. It grants no permit, extends no clock, calls nothing native,
 * and is never used to classify native late selector5 work. */
static struct {OtaToken token;uint64_t entry_token,registration;unsigned valid;} nrr_timely;
static unsigned nrr_timely_settlements;
static const char* nar_window_terminal_ex(uint64_t now,int excuse_wait)
{
 if(!excuse_wait&&now>=nar.deadline)return "WAIT_TIMEOUT";
 if(nar.first_request&&now>=nar.first_request&&now-nar.first_request>=10000)return "RETURN_TIMEOUT";
 return NULL;
}
static const char* nar_window_terminal(uint64_t now)
{
 if(now>=nar.deadline)return "WAIT_TIMEOUT";
 if(nar.first_request&&now>=nar.first_request&&now-nar.first_request>=10000)return "RETURN_TIMEOUT";
 return NULL;
}
static void nrr_note_timely(void)
{
 if(nrr.adapter.prepared&&!nrr.adapter.failed&&!nrr.adapter.completed&&nrr.adapter.waiting&&!nrr.adapter.apply_open&&nrr.adapter.state_returned&&nrr.adapter.apply_finished&&
    !cand.stopped&&!nar.terminal&&nar_window_terminal(CAND_NOW())==NULL){
  nrr_timely.token=nrr.adapter.token;nrr_timely.entry_token=nrr.adapter.entry_token;nrr_timely.registration=nrr.adapter.registration;nrr_timely.valid=1;
 }
}
static int nrr_timely_current(void)
{
 return nrr_timely.valid&&nrr.adapter.prepared&&!nrr.adapter.failed&&!nrr.adapter.completed&&nrr.adapter.waiting&&!nrr.adapter.apply_open&&nrr.adapter.state_returned&&nrr.adapter.apply_finished&&
  nrr.adapter.token.session==nrr_timely.token.session&&nrr.adapter.token.incarnation==nrr_timely.token.incarnation&&nrr.adapter.token.serial==nrr_timely.token.serial&&nrr.adapter.token.owner==nrr_timely.token.owner&&
  nrr.adapter.entry_token==nrr_timely.entry_token&&nrr.adapter.registration==nrr_timely.registration&&!cand.stopped;
}
static void nrr_fail(const char* stage)
{
 if(!nar.terminal)nrr.stage=stage;
 if(nrr.adapter.prepared&&!nrr.adapter.completed)(void)ntr_fail(&nrr.adapter,GetCurrentThreadId());
 nar.terminal="EXTRA_RETURN_REFUSED";
}
/* Action-owned bounded read of the 32-byte request record; words[2] is an admission input. Deliberately NOT the recorder's sampler:
   exhausting the recorder's 64-read budget must not make a valid action unprepareable. Same null and fault containment, no budget;
   the count is a statistic. */
static unsigned nrr_record_reads;
static unsigned nrr_read_record(uint64_t record,uint32_t words[8])
{
 int result=1;memset(words,0,32);
 if(!record||!cand_api||!cand_api->read)return 0;
 if(nrr_record_reads<UINT_MAX)++nrr_record_reads;
 __try {result=cand_api->read((uintptr_t)record,words,32);}
 __except((GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_IN_PAGE_ERROR)?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){result=1;}
 if(result){memset(words,0,32);return 0;}return 1;
}
static int nrr_state(void* record,uint32_t selection,uint32_t flags,uint64_t caller)
{
 NativeActionCapture cap={0};uint32_t words[8];NtrRequest req;unsigned normal=0;
 if(!ro_owner_thread()||(uint64_t)(uintptr_t)record!=nah.identity.record)return 0;
 if(nrr.adapter.prepared){
  if(selection!=nrr.adapter.target.selector){nrr_fail("CONFLICTING_STATE");return 0;}
  /* Native reconciliation may repeat target9; it is not a second ticket claim. */
  ro_state_with_caller(record,selection,flags,caller);return 1;
 }
 if(caller!=cand_session.runtime.platform.game+0xa8fea2&&caller!=cand_session.runtime.platform.game+0xa980ce)return 0;
 ++nar.requests;nar.first_request=CAND_NOW();nrr.stage="PREPARE_CAPTURE";
 if(!nrr_read_record((uint64_t)(uintptr_t)record,words)||!hic_capture_return(caller,&cap)){nrr_fail("PREPARE_CAPTURE");return 0;}
 hic_prepare_capture=cap;hic_prepare_caller=caller;hic_prepare_seen=1;UPR_MARK(UPR_PREP_CAPTURE,upr_prepare_mark);
 nar.before_seen=nar.before_valid=1;nar.before_selected=cap.observation.selected;nar.before_held=cap.observation.held;
 req=(NtrRequest){nah.identity,caller,selection,words[2],flags};
 if(!hic_return_admit(&nrr.adapter,&nah.adapter,&req,&cap,CAND_NOW())){nrr_fail("PREPARE_ADMISSION");return 0;}
 {const char* closed=nar_window_terminal(CAND_NOW());if(closed){nar.terminal=closed;nrr_fail("WINDOW_CLOSED_BEFORE_STATE");nar.terminal=closed;return 0;}}   /* R355: a slow capture may have crossed the managed window; ticket failed, state original NOT entered */
 nrr.boundary=(NativeReturnCallBoundary){&nrr.adapter,GetCurrentThreadId(),0,0};nrr.rewritten=0;nrr.stage="STATE_CALL";
 __try {
  if(!nrw_state(&nrr.boundary,&ro_original_state,record,selection,flags,nah_now,NULL)){nrr_fail("STATE_RETURN");normal=1;__leave;}
  nrr.stage="WAITING_NATIVE_APPLY";normal=1;nrr_note_timely();
 } __finally {if(!normal)nrr_fail("STATE_EXCEPTION");}
 return 1;
}
static unsigned nrr_post_commit_applies;
static int nrr_apply(void* manager,uint32_t owner,uint32_t selection,uint64_t caller)
{
 NativeActionCapture cap={0};NasIdentity actual=nah.identity;unsigned normal=0;
 if(!nrr.adapter.prepared||!ro_owner_thread()||owner!=nah.identity.owner)return 0;
 if(nrr.adapter.completed&&nah_member.slot){
  if((uint64_t)(uintptr_t)manager==nah.identity.manager&&selection==nrr.adapter.target.selector&&caller==nah.identity.apply_caller){++nrr_post_commit_applies;return 1;}
  return 0;   /* not the committed restore tuple: ordinary forwarding, no failure, no terminal */
 }   /* R344: committed paired return is immutable; the late restore apply is consumed, not forwarded, never a failure */
 if(nah_return_session&&nah_return_session!=cand_session.epoch_cell){nrr_fail("SESSION_DRIFT");return 0;}
 actual.apply_caller=caller;
 if((uint64_t)(uintptr_t)manager!=nah.identity.manager||selection!=nrr.adapter.target.selector){nrr_fail("APPLY_IDENTITY");return 0;}
 __try {
  nrr.stage="APPLY_CAPTURE";
  if(!nah_capture(0,&cap)){nrr_fail("APPLY_CAPTURE");normal=1;__leave;}
  hic_apply_capture=cap;hic_apply_caller=caller;hic_apply_seen=1;UPR_MARK(UPR_APPLY_CAPTURE,upr_apply_mark);
  {const char* closed=nar_window_terminal(CAND_NOW());if(closed){nrr_fail("WINDOW_CLOSED_BEFORE_APPLY");nar.terminal=closed;normal=1;__leave;}}   /* R355: closed managed window: no restore original; failure closure, no replay */
  nrr.stage="APPLY_ADMISSION";
  if(!ncr_apply_begin(&nrr.adapter,&actual,&cap.observation,CAND_NOW())){nrr_fail("APPLY_ADMISSION");normal=1;__leave;}
  nrr.stage="APPLY_CALL";
  if(!nrw_apply(&nrr.boundary,&extra_select_original,manager,owner,selection,nah_now,NULL)){nrr_fail("APPLY_RETURN");normal=1;__leave;}
  nrr.stage="WAITING_SETTLED";normal=1;nrr_note_timely();
 } __finally {if(!normal)nrr_fail("APPLY_EXCEPTION");}
 return 1;
}
#endif

static void nar_tick(uint64_t now)
{
 NativeActionCapture cap={0};unsigned i;
 ro_drain();
 if(!nar.waiting||cand.stopped)return;
 /* Native uncertainty: independent of recorder capacity. The latch is set by the wrappers; recorded rows are only a second witness. */
 if(InterlockedCompareExchange(&ro_native_exception,0,0))nar.terminal="NATIVE_EXCEPTION";
 for(i=0;i<ro_written;++i)if(ro_events[i].kind==RO_STATE_EXCEPTION||ro_events[i].kind==RO_APPLY_EXCEPTION){nar.terminal="NATIVE_EXCEPTION";break;}
 /* Recording exhaustion ends recording only. Event/native completion below keeps running and no action is failed or retired. */
 if(!nar.recorder_logged&&(ro_dropped||ro_reads>=RO_READS||ro_requests>=RO_REQUESTS)){nar.recorder_logged=1;cand_log("NATIVE-RETURN RECORDER_CLOSED events=%u dropped=%u requests=%u reads=%u limits=64/16/64 gameplay_continues=1 no_row_reuse=1",ro_written,ro_dropped,ro_requests,ro_reads);}
 if(!nar.terminal)nar.terminal=nar_window_terminal_ex(now,nrr_timely_current());   /* R357: observation cutoff does not preempt settlement of the already-timely stamped token */
#ifdef NAH_RETURN_RESTORE
 if(nrr.adapter.prepared&&!nrr.adapter.failed&&!nar.terminal){
  if(nrr.adapter.completed){
   if(!nah_member.slot)(void)cand_presentation_refresh(0);else nah_member_publish();
   if(!nrr.completed_logged&&(nah_member.slot?atomic_load(&nah_member.presentation->ready):atomic_load(&cand_presentation.ready))){nrr.completed_logged=1;nar.selected=nrr.adapter.target.selector;nar.held=nrr.adapter.target.member.entity;nrr.hold_deadline=now+120000;cand_log("EXTRA-RETURN READY selected=%u held=%u publisher_ready=1 cycle_rearm_pending=1 cycle_budget=none",nar.selected,nar.held);}
   if(nrr.hold_deadline&&now>=nrr.hold_deadline&&!nar.hold_logged){nar.hold_logged=1;cand_log("EXTRA-RETURN OBSERVATION_HOLD_ENDED recording_only=1 gameplay_continues=1");}
  }else if(!nar.last_capture||now-nar.last_capture>=100){
   nar.last_capture=now;
   if(!nah_capture(0,&cap))nrr_fail("COMPLETE_CAPTURE");
   else if(nah_return_session&&nah_return_session!=cand_session.epoch_cell)nrr_fail("SESSION_DRIFT");
   else if(cap.observation.evidence.settled&&cap.observation.selected==nrr.adapter.target.selector){
    if(!ntr_complete(&nrr.adapter,GetCurrentThreadId(),&cap.observation,CAND_NOW()))nrr_fail("COMPLETE_ADMISSION");   /* R359: fresh clock at the completion boundary; the tick start time may predate a slow settlement capture and must not commit an expired return token */
    else {if(nrr_timely.valid&&now>=nar.deadline)++nrr_timely_settlements;nrr.stage="COMMITTED";nar.deadline=now+120000;nar.first_request=0;if(!nah_member.slot)(void)cand_presentation_refresh(1);}
   }
  }
 }
 if(!nrr.adapter.prepared)
#endif
 if(!nar.terminal&&nar.requests&&(!nar.last_capture||now-nar.last_capture>=100)){
  nar.last_capture=now;
  if(!nah_capture(0,&cap))nar.terminal="RETURN_CAPTURE_REFUSED";
  else if(cap.observation.evidence.settled&&cap.observation.selected!=5){nar.selected=cap.observation.selected;nar.held=cap.observation.held;nar.terminal="NATIVE_RETURN_SETTLED";}
 }
 if(nar.terminal){
  cand_log("NATIVE-RETURN result=%s requests=%u applies=%u selected=%u held=%u before_valid=%u before_selected=%u before_held=%u restore_policy=BUILD_DEFINED",nar.terminal,nar.requests,nar.applies,nar.selected,nar.held,nar.before_valid,nar.before_selected,nar.before_held);
#ifdef NAH_RETURN_RESTORE
  if(nrr.adapter.prepared&&!nrr.adapter.completed)(void)ntr_fail(&nrr.adapter,GetCurrentThreadId());
  cand_log("EXTRA-RETURN stage=%s rewritten=%u state_calls=%u apply_calls=%u completed=%u",nrr.stage?nrr.stage:"NOT_ENTERED",nrr.rewritten,nrr.boundary.state_calls,nrr.boundary.apply_calls,nrr.adapter.completed);
  cand_log("EXTRA-RETURN CAPTURE stage=%s platform_failure=%s completed_snapshot_reads=%u completed_snapshot_bytes=%u failed_read_totals=UNAVAILABLE",nah.capture_diagnostic.stage?nah.capture_diagnostic.stage:"NOT_CAPTURED",nah.capture_diagnostic.platform_failure?nah.capture_diagnostic.platform_failure:"NONE",nah.capture_diagnostic.completed_reads,nah.capture_diagnostic.completed_bytes);
  cand_log("EXTRA-RETURN FIRST_SNAPSHOT owner_verified=%u selected=%u held=%u mode=%u pending=%u phase=%u timer=%08x temporary=%u diagnostic_only=1",nah.capture_diagnostic.first_owner_verified,nah.capture_diagnostic.first_selected,nah.capture_diagnostic.first_held,nah.capture_diagnostic.first_mode,nah.capture_diagnostic.first_pending,nah.capture_diagnostic.first_phase,nah.capture_diagnostic.first_timer,nah.capture_diagnostic.first_temporary);
  {const EntityInstanceProbe* p=&nah.capture_diagnostic.incoming;
   cand_log("EXTRA-RETURN INSTANCE reason=%s entity=%u index=%u capacity=%u generations=%llx expected_generation=%u first_generation=%u last_generation=%u header_seen=%u first_seen=%u last_seen=%u reads=%u diagnostic_only=1",p->reason?p->reason:"NOT_PROBED",p->entity,p->index,p->capacity,p->generations,p->expected_generation,p->first_generation,p->last_generation,p->header_seen,p->first_seen,p->last_seen,p->reads);
  }
#endif
  nar.waiting=0;cand_stop("NATIVE_RETURN_OBSERVATION_COMPLETE");
 }
}
#endif
static void nah_abort(unsigned reason)
{
 if(!nah.first_failure)nah.first_failure=reason;
 if(nah.adapter.prepared)(void)naa_fail(&nah.adapter,GetCurrentThreadId());
 nah.reason=reason; /* no hook-side logging; tick performs terminal candidate retirement */
}
static void nah_state_with_caller(void* record,uint32_t selection,uint32_t flags,uint64_t caller)
{
 NativeActionCapture cap={0};OtaEndpoint outgoing={0};unsigned normal=0;
#ifdef NAH_RETURN_OBSERVER
 if(nar.waiting&&!cand.stopped){
#ifdef NAH_RETURN_RESTORE
  if(nrr_state(record,selection,flags,caller))return;
#endif
  unsigned before=ro_requests;
  if(ro_owner_thread()&&(uint64_t)(uintptr_t)record==nah.identity.record&&!nar.before_seen){
   nar.before_seen=1;nar.before_valid=(unsigned)nah_capture(0,&cap);
   if(nar.before_valid){nar.before_selected=cap.observation.selected;nar.before_held=cap.observation.held;}
  }
  ro_state_with_caller(record,selection,flags,caller);
  if(ro_owner_thread()&&(uint64_t)(uintptr_t)record==nah.identity.record&&(ro_requests>before||ro_requests>=RO_REQUESTS)){++nar.requests;if(!nar.first_request)nar.first_request=CAND_NOW();}
  return;
 }
#endif
 if(cand.stopped||!ro_owner_thread()||selection!=5||caller!=cand_session.runtime.platform.game+0xa8f89f||!NAH_SLOT->active||eif_state_retired(cand_registry(),NAH_SLOT)){ro_state_with_caller(record,selection,flags,caller);return;}   /* 161: a retired registration no longer owns the handoff */
 if(nah.attempted){nah_abort(2);return;}
 nah.attempted=1;nah.identity=(NasIdentity){GetCurrentThreadId(),cand.registered_owner,cand_session.epoch_cell,(uint64_t)(uintptr_t)record,cand.registered_manager,caller,cand_session.runtime.platform.game+0xb7d7e5};
 __try {
  if(flags||!nah_capture(0,&cap)||!ota_extra_endpoint(cand_registry(),GetCurrentThreadId(),EIF163_EXTRA_SELECTOR,NAH_HANDLE,&cap.observation.evidence,&outgoing)||
   !hic_action_owner_begin(&outgoing,GetCurrentThreadId())||
   !naa_begin(&nah.adapter,&hic_action_owner.authority,NAH_PRESENTATION,NAH_SELECTION,&nah.identity,&nah.identity,&cap.observation,CAND_NOW(),3000)){
   nah_abort(3);normal=1;__leave;
  }
  nah.boundary=(NativeActionCallBoundary){&nah.adapter,GetCurrentThreadId(),0,0}; LAP_RECEIVER(cand.hooks_ok&&InterlockedCompareExchange(&ro_install_status,0,0)==4)
  if(!naw_state(&nah.boundary,&ro_original_state,record,selection,flags,nah_now,NULL)){nah_abort(4);normal=1;__leave;}
  nah.reason=1;normal=1; /* wait for independently fresh, settled completion */
 } __finally {if(!normal)nah_abort(5);}
}
static void hic_apply_inner(void* manager,uint32_t owner,uint32_t selection,uint64_t caller)
{
 NativeActionCapture cap={0};unsigned normal=0;
#ifdef NAH_RETURN_OBSERVER
 if(nar.waiting&&!cand.stopped){
#ifdef NAH_RETURN_RESTORE
  if(LAP_NOTE_IF(nrr_apply(manager,owner,selection,caller),LAP_D_RETURN_DELEGATE))return;
#endif
  if(ro_owner_thread()&&owner==nah.identity.owner&&(uint64_t)(uintptr_t)manager==nah.identity.manager)++nar.applies;
  LAP_NOTE(LAP_D_RETURN_DELEGATE) ro_apply_with_caller(manager,owner,selection,caller);return;
 }
#endif
 if(!nah.attempted||cand.stopped||!ro_owner_thread()||owner!=nah.identity.owner){LAP_NOTE(LAP_D_BASE_DELEGATE) ro_apply_with_caller(manager,owner,selection,caller);return;}
 if(!nah.adapter.prepared||nah.adapter.failed||!nah.adapter.scope.open||selection!=5||caller!=nah.identity.apply_caller||
  (uint64_t)(uintptr_t)manager!=nah.identity.manager){LAP_NOTE(LAP_D_EARLY_REFUSAL) nah_abort(6);return;}
 __try {
  nah.apply_stage="CAPTURE";
  if(!nah_capture(1,&cap)||!cap.has_incoming){LAP_NOTE(LAP_D_CAPTURE_REFUSAL) nah_abort(7);normal=1;__leave;}
  nah.apply_selected=cap.observation.selected;nah.apply_held=cap.observation.held;nah.apply_mode=cap.observation.mode;nah.apply_pending=cap.observation.pending;nah.apply_phase=cap.observation.phase;nah.apply_row_selector=binding_u32(cap.observation.evidence.owner.row+28);nah.apply_incoming=cap.incoming.entity;
  nah.apply_now=CAND_NOW();nah.owner_capacity_before=hic_action_owner.authority.requested.owner.capacity;nah.owner_capacity_apply=cap.observation.evidence.owner.instance.capacity;
  nah.scope_open_before=nah.adapter.scope.open;nah.scope_apply_open_before=nah.adapter.scope.apply_open;nah.scope_finished_before=nah.adapter.scope.apply_finished;nah.scope_failed_before=nah.adapter.scope.failed;
  nah.owner_lifetime_equal=(unsigned)entity_instance_same_lifetime(&hic_action_owner.authority.requested.owner,&cap.observation.evidence.owner.instance);nah.owner_strict_equal=(unsigned)entity_instance_equal(&hic_action_owner.authority.requested.owner,&cap.observation.evidence.owner.instance);
  if(!naa_apply_begin_diagnostic(&nah.adapter,&nah.identity,&cap.observation,&cap.incoming,nah.apply_now,&nah.apply_stage)){LAP_NOTE(LAP_D_ADMISSION_REFUSAL) nah_abort(7);normal=1;__leave;}
  nah.apply_stage="CALL_BOUNDARY";
  if(!naw_apply(&nah.boundary,&extra_select_original,manager,owner,selection)){LAP_NOTE(LAP_D_BOUNDARY_REFUSAL) nah_abort(7);normal=1;__leave;}
  LAP_NOTE(LAP_D_FORWARDED) nah.apply_stage="APPLY_RETURNED";
  normal=1;
 } __finally {if(!normal)nah_abort(8);}
}
static void nah_tick(HfMod* mod,float dt,void* user)
{
 NativeActionCapture cap={0};uint64_t now=CAND_NOW();unsigned normal=0; LAP_TICK(now) PSN_TICK()
#ifdef NAH_MENU_TRACE
 nme_tick();
#endif
 if(!nah.attempted){ro_tick(mod,dt,user);return;}
 /* Once claimed, do not let F12/old NSC start another transition. Native hooks
  * remain installed. No extra native effect is issued by this finite poll. */
 if(GetCurrentThreadId()!=cand_session.thread)return;
#ifdef NAH_RETURN_OBSERVER
 if(nar.waiting){if(nah_member.slot&&nah_member_stock_cleanup())return;nar_tick(now);return;}
#endif
 if(!cand.stopped&&nah.reason==1){
  if(now>=hic_action_owner.authority.deadline){nah_abort(9);}
  else if(!nah.last_capture||now-nah.last_capture>=100){
   nah.last_capture=now;
   __try {
    if(!nah_capture(1,&cap)){nah_abort(10);normal=1;__leave;}
    if(cap.observation.selected!=5||cap.observation.held!=hic_action_owner.authority.incoming.member.entity){nah_abort(11);normal=1;__leave;}
    if(cap.observation.evidence.settled){
     /* R340 F1: a member-claimed (paired) arm may not complete, publish or grant return authority without its own confirmed history result. No undo/replay of entered effects. */
     if(nah_member.slot&&!nah_receipt_current()){nah_abort(15);normal=1;__leave;}
     if(!naa_complete(&nah.adapter,GetCurrentThreadId(),&cap.observation,&cap.incoming,now)){nah_abort(12);normal=1;__leave;}
     nah.final_selected=cap.observation.selected;nah.final_held=cap.observation.held;nah.reason=13;
    }
    normal=1;
   } __finally {if(!normal)nah_abort(14);}
  }
 }
 if(!nah.logged&&(nah.reason!=1||cand.stopped)){
  nah.logged=1;cand_log("NATIVE-ACTION HANDOFF reason=%u owner=%u request_caller=%llx apply_caller=%llx state_calls=%u apply_calls=%u completed=%u extra_active=%u selected=%u held=%u captures=%u successful_reads=%u successful_bytes=%u restore=BUILD_DEFINED one_shot=1",nah.reason,nah.identity.owner,nah.identity.request_caller,nah.identity.apply_caller,nah.boundary.state_calls,nah.boundary.apply_calls,nah.adapter.completed,CAND_SLOT.active,nah.final_selected,nah.final_held,nah.captures,nah.reads,nah.bytes);
  cand_log("NATIVE-ACTION CAPTURE stage=%s platform_failure=%s completed_snapshot_reads=%u completed_snapshot_bytes=%u failed_read_totals=UNAVAILABLE",nah.capture_diagnostic.stage?nah.capture_diagnostic.stage:"NOT_CAPTURED",nah.capture_diagnostic.platform_failure?nah.capture_diagnostic.platform_failure:"NONE",nah.capture_diagnostic.completed_reads,nah.capture_diagnostic.completed_bytes);
  cand_log("NATIVE-ACTION APPLY first_failure=%u stage=%s selected=%u held=%u mode=%u pending=%u phase=%u row_selector=%u incoming=%u",nah.first_failure,nah.apply_stage?nah.apply_stage:"NOT_REACHED",nah.apply_selected,nah.apply_held,nah.apply_mode,nah.apply_pending,nah.apply_phase,nah.apply_row_selector,nah.apply_incoming);
  cand_log("NATIVE-ACTION SCOPE open=%u apply_open=%u finished=%u failed=%u owner_capacity=%u/%u owner_lifetime_equal=%u owner_strict_equal=%u now=%llu deadline=%llu last_tick=%llu authority_phase=%u",nah.scope_open_before,nah.scope_apply_open_before,nah.scope_finished_before,nah.scope_failed_before,nah.owner_capacity_before,nah.owner_capacity_apply,nah.owner_lifetime_equal,nah.owner_strict_equal,nah.apply_now,hic_action_owner.authority.deadline,hic_action_owner.authority.last_tick,(unsigned)hic_action_owner.authority.phase);
#ifdef NAH_RETURN_OBSERVER
  if(nah.reason==13&&!cand.stopped){nar.waiting=1;nar.deadline=now+900000;cand_log("NATIVE-RETURN READY window_ms=900000 cancel_only=0 native_forwarding=1 return_policy=BUILD_DEFINED throw_test=1");return;}
#endif
  if(!cand.stopped)cand_stop(nah.reason==13?"NATIVE_ACTION_HANDOFF_COMPLETE":"NATIVE_ACTION_HANDOFF_REFUSED");
 }
}
