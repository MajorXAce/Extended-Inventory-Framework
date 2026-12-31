/* R459: sink and clock, included AFTER the owning code's clock and log exist. Same OFF rule: nothing is defined unless the observer is enabled. */
#ifndef EIF_LATE_APPLY_EMIT_H
#define EIF_LATE_APPLY_EMIT_H
#include "late_apply_observer.h"
#if defined(EIF_LATE_APPLY_OBSERVER) && EIF_LATE_APPLY_OBSERVER
static uint64_t lap_now(void){return CAND_NOW();}
/* Drain: owner thread, after closure only, at most LAP_DRAIN_PER_TICK rows per tick, then one END line. The sink is the existing owner log; a sink fault
 * is contained here (this function holds no native original and no cleanup) and leaves the footer unwritten, which a reader treats as UNKNOWN. */
static unsigned lap_drained,lap_footer,lap_log_failed,lap_sink_lines;
#define LAP_SINK(...) (cand_log(__VA_ARGS__),++lap_sink_lines)
static void lap_emit(void)
{
 if(lap_footer||lap_log_failed)return;
 LapReport copy={0};
 if(!lap_snapshot(&copy)||!copy.closed||GetCurrentThreadId()!=copy.context.thread)return;
 __try {
  for(unsigned n=0;n<LAP_DRAIN_PER_TICK&&lap_drained<copy.count;++n){
   const LapEvent* e=&copy.events[lap_drained];
   LAP_SINK("LATE-APPLY ROW seq=%u kind=%u ticket=%u relation=%u code=%u thread=%u owner=%u selection=%u flags=%u at=%llu manager=%llx caller=%llx record=%llx session=%llx local_correlation_only=1",
            e->sequence,e->kind,e->ticket,e->relation,e->code,e->thread,e->owner,e->selection,e->flags,e->at,e->manager,e->caller,e->record,e->session);++lap_drained;
  }
  if(lap_drained==copy.count){
   LAP_SINK("LATE-APPLY END verdict=%s rows=%u complete=%u overflow=%u missing=%u lost=%u clock_bad=%u exception=%u receiver_ok=%u arrivals=%u matching=%u late=%u beyond_window=%u foreign=%u orig_enter=%u orig_normal=%u orig_abnormal=%u second_state=%u state_record=%llx state_session=%llx state_thread=%u state_owner=%u state_manager=%llx expected_apply=%llx returned_at=%llu ended_at=%llu window_ms=%u session_ref_valid=%u session_drift=%u session_unavailable=%u session_close_ok=%u session_samples=%u session_ref_role=%u session_ref_version=%u native5_is_temporary_entry_not_named_acceptance=1 no_identity_claim=1",
            lap_verdict(&copy),copy.count,copy.complete,copy.overflow,copy.missing,copy.contended,copy.clock_bad,copy.exception,copy.receiver_ok,copy.arrivals,copy.matching,copy.late,copy.beyond_window,copy.foreign,
            copy.orig_enter,copy.orig_normal,copy.orig_abnormal,copy.second_state,copy.context.record,copy.context.session,copy.context.thread,copy.context.owner,copy.context.manager,copy.context.apply_caller,
            copy.return_tick,copy.end_tick,(unsigned)LAP_WINDOW_MS,
            copy.session_ref_valid,copy.session_drift,copy.session_unavailable,copy.session_close_ok,copy.session_samples,copy.session_ref.role,copy.session_ref.version);
   lap_footer=1;
  }
 } __except(EXCEPTION_EXECUTE_HANDLER) {
  lap_log_failed=1;
  if(lap_lock()){lap_recorder.report.missing=1;lap_recorder.report.complete=0;lap_unlock();}
 }
}
#endif
#endif
