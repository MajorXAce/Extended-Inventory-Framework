/* PRIVATE owner-tick caller of the 179 release-only operation (180). Included right after release_only_owner_candidate.inc. Called ONCE per owner tick from cand_tick,
 * AFTER the host's lab tick and AFTER hic_auto_pickup, only in the explicitly compiled lab build (EIF_LAB_REMOVAL_ONCE). It is NOT called from the native funnel,
 * the application callback or any hook: those frames have not returned, and the only qualified "funnel returned" boundary is a LATER game-thread tick.
 *
 * What this adds (and nothing else):
 *  - a cheap, read-only pre-gate that cannot consume anything: the actual owner work record must be COMMITTED with a committed DETACHED/DESTROYED departure, the mission must be running,
 *    this must be the registration's owner thread, and the host's own read-only boundary eif_removal_return_state must report RETURNED for the host's resident runtime instance
 *    (TLS null, inflight 0, forwarding 0, scope returned, effect thread here). INSIDE keeps waiting; UNBOUND/UNCERTAIN end the caller terminally without an attempt.
 *  - one ADMISSION latch (compare-exchange). The first tick that passes the gate calls eif_release_departed_only exactly once with the work record's identity/prepared/runtime;
 *    that function captures its OWN fresh observation. No cached observation, boolean or authorization is passed. A nested tick sees ADMITTED and returns.
 *  - one terminal outcome, kept in a resident record; later ticks return after one atomic load and perform no read, SDK call, log or capture.
 * No retry, polling loop, busy wait, native call, new control/transport, reset, rebind or reopen. Host control/permission state is neither read for authority nor written.
 * Lifetime: the work record eif_owner_removal is a process-long static of this unit; its runtime pointer is the host's resident instance, proven by the host's own identity check
 * (expected==&binding plus api/mod/game/size) BEFORE any runtime field is read. */
#ifndef EIF_OWNER_POST_RETURN_RELEASE_CALLER_INC
#define EIF_OWNER_POST_RETURN_RELEASE_CALLER_INC
enum {EIF_PRC_IDLE=0,EIF_PRC_ADMITTED=1,EIF_PRC_DONE=2};
/* what one tick call reported (diagnostic, not an authority) */
enum {EIF_PRT_DONE_BEFORE=0,EIF_PRT_NOT_COMMITTED,EIF_PRT_NO_MISSION,EIF_PRT_WRONG_THREAD,EIF_PRT_INSIDE,EIF_PRT_HOST_TERMINAL,EIF_PRT_NESTED,EIF_PRT_ATTEMPTED};
typedef struct EifPostReturnCaller {
 volatile LONG state;unsigned outcome,reason,steps,host_state,host_match,api_chain;
 unsigned long long inside_waits,committed_waits,calls;
 EifReleaseOnlyReport report;
} EifPostReturnCaller;
static EifPostReturnCaller eif_initial_post_return;
static EifPostReturnCaller* eif_operation_post(void);
#define eif_post_return (*eif_operation_post())
static unsigned eif_owner_post_return_release(unsigned mission)
{
 if(!ro_owner_thread())return EIF_PRT_WRONG_THREAD;
 EifReleaseOnlyAttempt* release=&eif_release_only_attempt;
 EifPostReturnCaller* caller=&eif_post_return;const EifOwnerRemoval* work=&eif_owner_removal;unsigned host,result,chain=0;EifReleaseOnlyReport report;
 /* terminal or in progress: one atomic read, nothing else */
 if(InterlockedCompareExchange(&caller->state,0,0)==EIF_PRC_DONE)return EIF_PRT_DONE_BEFORE;
 if(InterlockedCompareExchange(&caller->state,0,0)==EIF_PRC_ADMITTED)return EIF_PRT_NESTED;
 /* the exact committed departure of the actual owner work record; nothing is read from the host or SDK yet */
 if(work->phase!=EOW_COMMITTED||work->departure.result!=EIF_DC_COMMITTED||!work->runtime||!work->bound){++caller->committed_waits;return EIF_PRT_NOT_COMMITTED;}
 if(!mission)return EIF_PRT_NO_MISSION;
 if(!ro_owner_thread()||work->identity.thread!=GetCurrentThreadId()||work->bound_identity.thread!=GetCurrentThreadId())return EIF_PRT_WRONG_THREAD;
 /* the host's read-only identity + return boundary, over its own resident instance; this is not permission and consumes nothing */
 host=eif_removal_return_state(work->runtime,eif_framework_root_api(work->before.source.api,&chain),work->before.source.mod,work->before.source.game,work->before.source.game_size);
 if(host==EIF_RETURN_INSIDE){++caller->inside_waits;return EIF_PRT_INSIDE;}
 if(host!=EIF_RETURN_RETURNED){
  /* unbound/uncertain after a recorded commit does not change by waiting: end the caller visibly, no release attempt was made */
  if(InterlockedCompareExchange(&caller->state,EIF_PRC_ADMITTED,EIF_PRC_IDLE)==EIF_PRC_IDLE){
   caller->outcome=EIF_RO_REFUSED;caller->reason=EIF_ROR_FUNNEL;caller->host_state=host;caller->api_chain=chain;
   caller->host_match=eif_removal_return_match(work->runtime,eif_framework_root_api(work->before.source.api,NULL),work->before.source.mod,work->before.source.game,work->before.source.game_size);
   cand_log("INVENTORY-CAND RELEASE_ONLY NOT_ATTEMPTED host_return_state=%u api_chain_verified=%u host_match_mask=%x committed_registration=%llu",host,chain,caller->host_match,(unsigned long long)work->identity.registration);
   InterlockedExchange(&caller->state,EIF_PRC_DONE);}
  return EIF_PRT_HOST_TERMINAL;
 }
 /* ADMIT exactly once. A nested tick (an SDK read inside the attempt re-entering the tick) sees ADMITTED and returns above. */
 if(InterlockedCompareExchange(&caller->state,EIF_PRC_ADMITTED,EIF_PRC_IDLE)!=EIF_PRC_IDLE)return EIF_PRT_NESTED;
 ++caller->calls;caller->host_state=host;
 cand_log("INVENTORY-CAND RELEASE_ONLY ADMITTED committed_registration=%llu member=%u handle_index=%u after_funnel_return=1 one_attempt=1",
  (unsigned long long)work->identity.registration,work->identity.member,work->identity.handle.index);
 memset(&report,0,sizeof report);
 {const EifPreflightIdentity* key=&work->identity;const EifOwnerCaptureContext* prepared=&work->before;const ErnRuntime* host_runtime=work->runtime;
  result=eif_release_departed_for(release,key,prepared,host_runtime,&report);}
 caller->report=report;caller->outcome=result;caller->reason=report.reason;caller->steps=report.steps;
 cand_log("INVENTORY-CAND RELEASE_ONLY RESULT=%u reason=%u steps=%u fresh=%u fresh_reason=%u kind=%u reads=%u bytes=%u actions=%u borrowers=%u deactivation=%u release=%u retire=%u previous=%u",
  result,report.reason,report.steps,report.fresh.result,report.fresh.reason,report.fresh.kind,report.fresh.reads,report.fresh.bytes,report.fresh.counts.actions,report.fresh.counts.borrowers,
  report.deactivation.result,report.release_result,report.retire_result,report.previous);
 /* DONE is published only after the final callback-capable log returned. */
 InterlockedExchange(&caller->state,EIF_PRC_DONE);
 return EIF_PRT_ATTEMPTED;
}
#endif
