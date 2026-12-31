/* R464 (HOST/source stage only): default-OFF tap for ONE read-only phase/pending/timer snapshot of the owner's action record, taken after the native state original has returned NORMALLY
 * and before the existing naa_state_return / naa_fail can retire the registration. Nothing is defined unless EIF_PENDING_SNAPSHOT is 1, and then OFF expands to the R460 return line unchanged.
 * R464 corrections to R463: (1) the caller's clock is evaluated ONCE, FIRST, at the same logical boundary as the R460 expression (right after the original and its __finally), BEFORE the sampler's
 * SDK calls, and that one value is what naa_state_return receives; (2) the sampler receives the adapter pointer as a callback-stack parameter (never stored) and computes the live mask itself,
 * freshly, at the last safe point after its final SDK call. The sample is not a request id, not a join with the member lifetime and not evidence that anything progresses. */
#ifndef EIF_PENDING_SNAPSHOT_TAPS_H
#define EIF_PENDING_SNAPSHOT_TAPS_H
#if defined(EIF_PENDING_SNAPSHOT) && EIF_PENDING_SNAPSHOT
static void psn_state_return(const void* adapter,unsigned thread,uint32_t owner,uint64_t session,uint64_t record,uint64_t manager,uint64_t actual_record,uint32_t selection);
static void psn_tick(void);
/* Reached only on a normal return of the original (the __finally of an abnormal return propagates before this block). Argument names are upper case so they never replace member names in the body. */
#define PSN_RETURN_STATE(A,REC,SEL,TID,STAMP) {const uint64_t psn_stamp=(STAMP);psn_state_return((A),(A)->scope.identity.thread,(A)->scope.identity.owner,(A)->scope.identity.session,(A)->scope.identity.record,(A)->scope.identity.manager,(uint64_t)(uintptr_t)(REC),(SEL));return naa_state_return((A),(TID),psn_stamp);}
#define PSN_TICK() psn_tick();
#else
#define PSN_RETURN_STATE(A,REC,SEL,TID,STAMP) return naa_state_return(A,TID,STAMP);
#define PSN_TICK()
#endif
#endif
