/* Platform-capture converter and observer glue for the direct pickup adapter (USS-RESEARCH-DEPUTY-055). OFFLINE, pure state:
 * it reads nothing itself. Every game read happens inside the injected capture callback (in production that is extra_platform_capture);
 * this header only maps one ExtraPlatformCapture onto the adapter inputs and calls direct_pickup_adapter.h from the two bridge observers.
 *
 * What it does:
 *   dpo_sample_from_capture  one coherent capture -> DpaSample (DpEvidence + BoundSnapshot owner + interaction admissibility)
 *   dpo_before               the bridge's pre-observer: returns 1 ONLY after dpa_enter routed (reserve + enter consumed once); every other
 *                            outcome returns 0 so the bridge forwards the ORIGINAL role. A conflict/terminal/failed capture is NOT a safe
 *                            native early exit and does not solve D1 (forwarding role 3 can displace the ordinary support).
 *   dpo_after                the post-observer: acts only for frames with route == 1; ordinary forwarded calls are left alone.
 *   dpo_tick                 poll/bind (PENDING_SETTLE) and the ENTERED no-return timeout, from a caller that actually resumes.
 *   dpo_current              consumer visibility: fresh capture + dpa_current (bound state alone is never authority).
 *
 * Thread contract (deputy 057): the adapter's owner thread is fixed at dpa_init and never inferred from the first pickup. EVERY entry point
 * (before, after, tick, current) asks ops.thread first and, on any other thread, returns immediately: no capture, no clock call, no counter,
 * no reason, no sample, no adapter/transaction/sidecar change. A foreign call therefore never retires or times out the owner's state.
 * Establishing the owner thread from the real SDK callback remains an INTEGRATION GATE: one pickup thread seen in a live run is not that proof.
 *
 * Fail-closed visibility (dpo_current): on the owner thread, a bound sidecar whose fresh capture or conversion fails, or whose observer is
 * disabled, is retired through the adapter's own ownership rules (invalidate only this adapter's bound registration; never clear a foreign
 * or unrelated one). A TEMPORARY capture failure BEFORE bind is different: it waits, bounded by the settle deadline (dpo_tick).
 *
 * What it does NOT do: choose a thread (the callback and the adapter assert it), call native code, enable itself (enabled starts 0 = dormant),
 * observe the handler's auto-select flag ([rsp+0x54], absent from the bridge frame: DpCandidate.observed_flag stays 0 = "not observed"),
 * or know the interaction type directly: on this call site the role slot value 3 is the type-3 weapon branch (instruction-level, deputy 046),
 * so interaction_type is derived as 3 only when original_role == 3. */
#ifndef USS_DIRECT_PICKUP_OBSERVER_H
#define USS_DIRECT_PICKUP_OBSERVER_H
#include "direct_pickup_adapter.h"
#include "extra_platform_reader.h"

typedef enum DpoReason {DPO_OK=0,DPO_DISABLED,DPO_NO_OPS,DPO_CAPTURE,DPO_MAP,DPO_INELIGIBLE,DPO_NOT_ROUTED,DPO_IGNORED_FRAME,DPO_WAITING} DpoReason;
typedef struct DpObserverOps {
    void* user;
    int (*capture)(void* user,uint32_t member,ExtraPlatformCapture* out);          /* one coherent capture OF THIS MEMBER entity (the platform reader is preset to it); 0 on any read failure */
    int (*eligible)(void* user,const ExtraPlatformCapture* capture);              /* explicit utility policy for THIS member */
    uint64_t (*now)(void* user);                                                   /* sampled immediately before each adapter call */
    unsigned (*thread)(void* user);                                                /* current thread id, compared with the adapter's */
} DpObserverOps;
typedef struct DpObserver {
    DpPickupAdapter* adapter;DpObserverOps ops;
    unsigned enabled;uint64_t handle;                                              /* enabled starts 0: dormant, every call forwards */
    DpoReason reason;DpaSample last;
    unsigned before_calls,after_calls,routed,forwarded,ticks;
} DpObserver;

static inline void dpo_init(DpObserver* o,DpPickupAdapter* adapter,const DpObserverOps* ops,uint64_t handle)
{memset(o,0,sizeof(*o));o->adapter=adapter;if(ops)o->ops=*ops;o->handle=handle;}
static inline int dpo_ops_ok(const DpObserver* o){return o && o->adapter && o->ops.capture && o->ops.eligible && o->ops.now && o->ops.thread;}
/* Pure mapping. The capture must be one coherent observation: valid, complete, owner row identical to the inventory row, avatar == owner. */
static inline int dpo_sample_from_capture(const ExtraPlatformCapture* c,DpaSample* s)
{
    static const unsigned offsets[DP_STOCK_FIELDS]={0,4,8,12,16,24};unsigned i;
    if(!c || !s || !c->valid || !c->evidence.complete)return 0;
    if(c->evidence.owner.instance.entity!=c->inventory.avatar || c->evidence.owner.binding.row!=c->inventory.row_address ||
       memcmp(c->evidence.owner.row,c->inventory.row,sizeof(c->inventory.row)))return 0;
    memset(s,0,sizeof(*s));
    s->owner=c->evidence.owner;
    s->pickup.actor=c->evidence.owner.instance;s->pickup.member=c->evidence.member;
    memcpy(s->pickup.descriptor,c->evidence.descriptor,24);s->pickup.resource=binding_u64(c->evidence.descriptor);
    s->pickup.parent=c->evidence.parent;
    for(i=0;i<DP_STOCK_FIELDS;++i)s->pickup.stock[i]=binding_u32(c->evidence.owner.row+offsets[i]);
    s->pickup.ordinary_member=s->pickup.stock[DP_ORDINARY_STOCK_INDEX];
    s->pickup.held=c->inventory.held;s->pickup.active_selector=c->inventory.active_selector;
    s->pickup.complete=c->evidence.complete;s->pickup.settled=c->evidence.settled;
    s->interaction_admissible=c->interaction_admissible;
    return 1;
}
static inline int dpo_read_sample(DpObserver* o,uint32_t member,ExtraPlatformCapture* cap,DpaSample* s)
{
    memset(cap,0,sizeof(*cap));
    if(!o->ops.capture(o->ops.user,member,cap)){o->reason=DPO_CAPTURE;return 0;}
    if(!dpo_sample_from_capture(cap,s)){o->reason=DPO_MAP;return 0;}
    return 1;
}
/* The owner thread is the adapter's immutable one. Returns 0 (and touches NOTHING) when the thread callback is missing or reports another thread. */
static inline int dpo_on_owner_thread(const DpObserver* o)
{return o && o->adapter && o->ops.thread && o->ops.thread(o->ops.user)==o->adapter->thread;}
/* Bridge pre-observer. Exactly 1 only for a routed reservation; the bridge then forwards role 0. */
static inline unsigned dpo_before(DpObserver* o,const DpPickupCallFrame* frame)
{
    ExtraPlatformCapture cap;DpaSample sample;DpCandidate candidate;unsigned decision;
    if(!o||!frame||!dpo_on_owner_thread(o))return 0;                              /* foreign thread or unknown thread: no mutation at all */
    ++o->before_calls;o->reason=DPO_OK;
    if(!o->enabled){o->reason=DPO_DISABLED;++o->forwarded;return 0;}
    if(!dpo_ops_ok(o)){o->reason=DPO_NO_OPS;++o->forwarded;return 0;}
    if(!dpo_read_sample(o,(uint32_t)frame->member,&cap,&sample)){++o->forwarded;return 0;}
    memset(&candidate,0,sizeof(candidate));
    candidate.evidence=sample.pickup;candidate.owned_pickup_frame=cap.owned_pickup_frame;candidate.game_thread=1;                     /* already proved on the owner thread above */
    candidate.utility_eligible=o->ops.eligible(o->ops.user,&cap)?1:0;
    candidate.interaction_type=frame->original_role==3?3:0;                      /* derived, see header comment */
    candidate.observed_role=(uint32_t)frame->original_role;candidate.observed_flag=0;
    if(!candidate.utility_eligible){o->reason=DPO_INELIGIBLE;++o->forwarded;return 0;}
    decision=dpa_enter(o->adapter,frame,&candidate,&sample.owner,o->adapter->thread,o->handle,o->ops.now(o->ops.user));
    if(decision!=DPA_ROUTED){o->reason=DPO_NOT_ROUTED;++o->forwarded;return 0;}
    o->last=sample;++o->routed;return 1;
}
/* Bridge post-observer: only routed frames. A failed post capture on the owner thread is a terminal stop (the native call already happened).
 * A foreign-thread post call does nothing: the owner's ENTERED state is left to the owner's own tick timeout. */
static inline void dpo_after(DpObserver* o,const DpPickupCallFrame* frame,uint64_t native_rax)
{
    ExtraPlatformCapture cap;DpaSample sample;int ok;(void)native_rax;
    if(!o||!frame||!dpo_on_owner_thread(o))return;
    ++o->after_calls;
    if(frame->route!=1){o->reason=DPO_IGNORED_FRAME;return;}
    if(!dpo_ops_ok(o)||!o->enabled){(void)dpa_returned(o->adapter,frame,NULL,o->adapter->thread,o->ops.now?o->ops.now(o->ops.user):0);return;}
    ok=dpo_read_sample(o,(uint32_t)frame->member,&cap,&sample);
    (void)dpa_returned(o->adapter,frame,ok?&sample:NULL,o->adapter->thread,o->ops.now(o->ops.user));
}
/* Periodic driver. ENTERED: only the no-return timeout (a poll cannot interrupt a native call that never returns on its own thread).
 * PENDING_SETTLE: capture -> poll -> authorize -> real bind from that SAME capture (dpa_poll_bind); an unavailable or incoherent capture WAITS,
 * bounded by the settle deadline (temporary pre-bind failure); a slow capture that crosses the deadline is late. */
static inline unsigned dpo_tick(DpObserver* o)
{
    ExtraPlatformCapture cap;DpaSample sample;unsigned ok;uint64_t now;DpReason r;
    if(!o||!dpo_on_owner_thread(o))return DPA_FORWARD;                            /* a foreign tick cannot time out or bind anything */
    if(!dpo_ops_ok(o)||!o->enabled)return DPA_FORWARD;
    ++o->ticks;now=o->ops.now(o->ops.user);
    if(o->adapter->transaction.phase==DP_ENTERED){
        r=dp_poll(&o->adapter->transaction,NULL,now);
        if(r==DP_WAITING){o->reason=DPO_WAITING;return DPA_WAIT;}
        return dpa_stop(o->adapter,DPA_TRANSACTION,now);
    }
    if(o->adapter->transaction.phase!=DP_PENDING_SETTLE)return o->adapter->transaction.phase==DP_BOUND?DPA_BOUND:DPA_FORWARD;
    ok=dpo_read_sample(o,o->adapter->transaction.current.member_entity,&cap,&sample);now=o->ops.now(o->ops.user);   /* time sampled AFTER the capture */
    return dpa_poll_bind(o->adapter,ok?&sample:NULL,o->adapter->thread,now);
}
/* Consumer gate: fresh capture every time, owner thread only. FAIL CLOSED for an already-bound sidecar: if the observer is disabled or the fresh
 * capture/conversion fails, retire this adapter's own bound registration (invalidate, terminal transaction) so no consumer keeps a stale underlying
 * binding. Not bound yet: nothing to retire (pending waits in dpo_tick). A foreign or unrelated registration is never touched (dpa_stop checks ownership). */
static inline int dpo_current(DpObserver* o)
{
    ExtraPlatformCapture cap;DpaSample sample;int bound;
    if(!o||!dpo_on_owner_thread(o))return 0;
    bound=dp_extra_visible(&o->adapter->transaction);
    if(!o->enabled){if(bound&&o->ops.now){o->reason=DPO_DISABLED;(void)dpa_stop(o->adapter,DPA_TRANSACTION,o->ops.now(o->ops.user));}return 0;}
    if(!dpo_ops_ok(o))return 0;
    if(!dpo_read_sample(o,o->adapter->transaction.current.member_entity,&cap,&sample)){
        if(bound)(void)dpa_stop(o->adapter,DPA_EVIDENCE,o->ops.now(o->ops.user));
        return 0;
    }
    return dpa_current(o->adapter,&sample,o->adapter->thread,o->ops.now(o->ops.user));
}
#endif
