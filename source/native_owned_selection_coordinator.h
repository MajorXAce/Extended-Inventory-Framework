/* NATIVE-OWNED SELECTION COORDINATOR (USS-RESEARCH-DEPUTY-074). OFFLINE, authored model of ONE outstanding extra-selection request whose weapon entry is owned by the
 * NATIVE selection code. It is NOT wired into any candidate and implements no admission policy for the real game:
 *   - it composes the REAL, unchanged ExtraSlotState and ExtraSelectionEntry helpers (extra_entry_begin / extra_entry_finish / extra_slot_current / extra_slot_invalidate);
 *   - it calls NO native function and writes NO game or inventory memory (there is no native pointer and no write path in this file); the platform supplies a fresh
 *     capture callback and, for a native weapon-entry call that arrives while a request is outstanding, an explicit PRE-ENTRY BOUNDARY callback. With no such callback
 *     the coordinator returns BOUNDARY_UNKNOWN: it never invents an admission from record values;
 *   - request and commit stay separate: slot.active changes ONLY inside the real extra_entry_finish, reached ONLY after a fresh capture shows the committed shape.
 * Strong claims are limited to what its own offline fixture exercises; real platform behaviour (record values at the native entry, timing) is a live unknown. */
#ifndef USS_NATIVE_OWNED_SELECTION_COORDINATOR_H
#define USS_NATIVE_OWNED_SELECTION_COORDINATOR_H
#include "extra_selection_entry.h"
typedef enum NscState {NSC_IDLE=0,NSC_REQUESTING,NSC_WAITING_NATIVE,NSC_IN_NATIVE_ENTRY,NSC_COMMITTED,NSC_FAILED,NSC_RETIRED} NscState;
typedef enum NscReason {
    NSC_OK=0,NSC_BAD_ARGUMENT,NSC_WRONG_THREAD,NSC_BUSY,NSC_NOT_BOUND,NSC_CAPTURE_FAILED,NSC_EPOCH,NSC_REGISTRATION,NSC_IDENTITY,NSC_BEGIN_REFUSED,NSC_CANCELLED,NSC_EXPIRED,
    NSC_UNEXPECTED_SHAPE,NSC_COMMIT_REFUSED,NSC_RETIRED_BY_CALLER,NSC_ENTRY_NOT_OURS,NSC_ENTRY_NOT_OUTSTANDING,NSC_ENTRY_DUPLICATE,NSC_ENTRY_REENTRANT,NSC_ENTRY_SELECTION,
    NSC_BOUNDARY_UNKNOWN,NSC_BOUNDARY_REFUSED
} NscReason;
typedef enum NscDisposition {NSC_DISP_NOT_OURS=0,NSC_DISP_NOT_OUTSTANDING,NSC_DISP_ADMITTED_CONTEXT,NSC_DISP_REFUSED} NscDisposition;
/* One fresh observation from the platform. selected is the inventory row selector word, held the held entity; the record words are optional (record_known). */
typedef struct NscCapture {
    ExtraSlotEvidence evidence;uint32_t selected,held;
    unsigned record_known;uint32_t mode,phase,pending,timer_bits;unsigned flag47;   /* action-record words: informational, NEVER an admission rule here */
} NscCapture;
typedef struct NscEntryCall {uint64_t manager;uint32_t owner,selection;uint64_t caller;} NscEntryCall;
typedef struct NscOps {
    void* user;
    int (*capture)(void* user,NscCapture* out);                                  /* fresh, coherent; 0 on any failure */
    uint64_t (*now)(void* user);
    unsigned (*thread)(void* user);
    /* PLATFORM BOUNDARY for a native weapon-entry call while a request is outstanding: 1 approve, 0 refuse. NULL = unknown (never approved by default). */
    int (*pre_entry_boundary)(void* user,const NscCapture* capture,const NscEntryCall* call);
} NscOps;
typedef struct NativeOwnedSelection {
    ExtraSlotState* slot;ExtraSelectionEntry* entry;NscOps ops;
    unsigned thread;uint64_t epoch,timeout;                                       /* immutable after init */
    NscState state,before_entry;NscReason reason;
    uint32_t requested,outgoing,owner,member;uint64_t token,registration,manager,row,request_tick,deadline;   /* session-owned storage: nothing here is a stack object */
    unsigned entries_sync,entries_deferred,entries_refused,commits,requests,finish_calls;
} NativeOwnedSelection;
static inline int nsc_init(NativeOwnedSelection* c,ExtraSlotState* slot,ExtraSelectionEntry* entry,const NscOps* ops,unsigned thread,uint64_t epoch,uint64_t timeout)
{
    if(!c||!slot||!entry||!ops||!ops->capture||!ops->now||!ops->thread||!thread||!epoch||!timeout)return 0;
    memset(c,0,sizeof(*c));c->slot=slot;c->entry=entry;c->ops=*ops;c->thread=thread;c->epoch=epoch;c->timeout=timeout;c->state=NSC_IDLE;return 1;
}
static inline int nsc_outstanding(const NativeOwnedSelection* c){return c&&(c->state==NSC_REQUESTING||c->state==NSC_WAITING_NATIVE||c->state==NSC_IN_NATIVE_ENTRY);}
/* Software stop only: deactivate OUR entry and invalidate OUR registration. It claims NOTHING about native effects (they are not reversed). */
static inline void nsc_retire(NativeOwnedSelection* c,NscState to,NscReason why)
{
    if(!c)return;
    if(c->entry->active&&c->entry->token==c->token)c->entry->active=0;
    if(c->slot->phase==EXTRA_BOUND&&c->slot->registration==c->registration)extra_slot_invalidate(c->slot,EXTRA_MANUAL_RESET);
    c->state=to;c->reason=why;
}
/* Identity checks common to every step; false means the caller must retire. */
static inline NscReason nsc_identity(const NativeOwnedSelection* c,const NscCapture* cap)
{
    if(cap->evidence.owner.instance.session!=c->epoch)return NSC_EPOCH;
    if(c->slot->phase!=EXTRA_BOUND||c->slot->registration!=c->registration||c->entry->registration!=c->registration)return NSC_REGISTRATION;
    if(!extra_slot_current(c->slot,&cap->evidence)||cap->evidence.owner.binding.manager!=c->manager||cap->evidence.owner.binding.owner!=c->owner||
       cap->evidence.owner.binding.row!=c->row||cap->evidence.member.entity!=c->member||!c->entry->active||c->entry->token!=c->token)return NSC_IDENTITY;
    return NSC_OK;
}
/* Expected held entity for the committed shape: the registered member for 9, the stock field for 1..6 (same mapping the real finish uses). */
static inline uint32_t nsc_expected_held(const NativeOwnedSelection* c,const NscCapture* cap)
{
    static const unsigned fields[6]={0,4,8,16,16,12};
    if(c->requested==extra_slot_selector(c->slot))return c->member;
    return c->requested>=1&&c->requested<=6?binding_u32(cap->evidence.owner.row+fields[c->requested-1]):0;
}
static inline int nsc_committed_shape(const NativeOwnedSelection* c,const NscCapture* cap)
{
    uint32_t held=nsc_expected_held(c,cap);
    return held&&held!=UINT32_MAX&&cap->selected==c->requested&&binding_u32(cap->evidence.owner.row+28)==c->requested&&cap->held==held;   /* deliberately NOT gated on phase, timer or settled */
}
static inline int nsc_outstanding_shape(const NativeOwnedSelection* c,const NscCapture* cap)
{
    if(cap->selected!=c->outgoing||binding_u32(cap->evidence.owner.row+28)!=c->outgoing)return 0;
    return !cap->record_known||cap->pending==c->requested;                         /* without record words the shape is weaker: only "selector unchanged" */
}
static inline int nsc_cancelled_shape(const NativeOwnedSelection* c,const NscCapture* cap)
{return cap->record_known&&cap->selected==c->outgoing&&cap->mode==c->outgoing&&cap->pending!=c->requested;}
/* The ONLY place the real finish is invoked, and only after the committed shape was observed in the SAME capture. */
static inline NscReason nsc_commit(NativeOwnedSelection* c,const NscCapture* cap)
{
    NscReason id;
    if(!c||!cap)return NSC_BAD_ARGUMENT;
    if(c->ops.thread(c->ops.user)!=c->thread)return NSC_WRONG_THREAD;
    if(c->ops.now(c->ops.user)>c->deadline){nsc_retire(c,NSC_FAILED,NSC_EXPIRED);return NSC_EXPIRED;}
    id=nsc_identity(c,cap);
    if(id!=NSC_OK){nsc_retire(c,NSC_FAILED,id);return id;}
    if(!nsc_committed_shape(c,cap))return NSC_COMMIT_REFUSED;                          /* premature: finish NOT invoked */
    ++c->finish_calls;
    if(!extra_entry_finish(c->entry,c->slot,&cap->evidence,c->thread,c->token,cap->selected,cap->held)){nsc_retire(c,NSC_FAILED,NSC_COMMIT_REFUSED);return NSC_COMMIT_REFUSED;}
    ++c->commits;c->state=NSC_COMMITTED;c->reason=NSC_OK;return NSC_OK;
}
/* Arm the request from a fresh, settled capture. A native-forwarded begin (not an extra request) or any refusal leaves the coordinator unchanged. */
static inline NscReason nsc_request(NativeOwnedSelection* c,uint32_t requested)
{
    NscCapture cap;uint64_t token=0;unsigned decision;
    if(!c)return NSC_BAD_ARGUMENT;
    if(c->ops.thread(c->ops.user)!=c->thread)return NSC_WRONG_THREAD;
    if(c->state!=NSC_IDLE&&c->state!=NSC_COMMITTED)return NSC_BUSY;
    if(c->slot->phase!=EXTRA_BOUND)return NSC_NOT_BOUND;
    if(!c->ops.capture(c->ops.user,&cap))return NSC_CAPTURE_FAILED;
    if(cap.evidence.owner.instance.session!=c->epoch)return NSC_EPOCH;
    decision=extra_entry_begin(c->entry,c->slot,&cap.evidence,c->thread,cap.evidence.owner.binding.manager,cap.evidence.owner.binding.owner,requested,&token);
    if(decision!=EXTRA_ENTRY_ARMED)return NSC_BEGIN_REFUSED;
    c->requested=requested;c->outgoing=c->entry->outgoing;c->owner=cap.evidence.owner.binding.owner;c->member=c->entry->member;c->manager=c->entry->manager;c->row=c->entry->row;
    c->token=token;c->registration=c->slot->registration;c->request_tick=c->ops.now(c->ops.user);c->deadline=c->request_tick+c->timeout;
    c->entries_sync=c->entries_deferred=c->entries_refused=0;++c->requests;c->state=NSC_REQUESTING;c->reason=NSC_OK;return NSC_OK;
}
/* Call after the native state entry returned (the fixture/platform performs it; this file never does). */
static inline NscReason nsc_state_returned(NativeOwnedSelection* c)
{
    NscCapture cap;NscReason id;
    if(!c||c->state!=NSC_REQUESTING)return NSC_BUSY;
    if(c->ops.thread(c->ops.user)!=c->thread)return NSC_WRONG_THREAD;
    if(c->ops.now(c->ops.user)>c->deadline){nsc_retire(c,NSC_FAILED,NSC_EXPIRED);return NSC_EXPIRED;}
    if(!c->ops.capture(c->ops.user,&cap)){nsc_retire(c,NSC_FAILED,NSC_CAPTURE_FAILED);return NSC_CAPTURE_FAILED;}
    id=nsc_identity(c,&cap);if(id!=NSC_OK){nsc_retire(c,NSC_FAILED,id);return id;}
    if(nsc_committed_shape(c,&cap))return nsc_commit(c,&cap);                            /* synchronous native entry already applied it */
    if(nsc_cancelled_shape(c,&cap)){if(c->entry->token==c->token)c->entry->active=0;c->state=NSC_IDLE;c->reason=NSC_CANCELLED;return NSC_CANCELLED;}   /* native cancelled: no effect to commit, slot intact */
    if(nsc_outstanding_shape(c,&cap)){c->state=NSC_WAITING_NATIVE;return NSC_OK;}
    nsc_retire(c,NSC_FAILED,NSC_UNEXPECTED_SHAPE);return NSC_UNEXPECTED_SHAPE;
}
/* Admission interface for a native weapon-entry call. It returns a DISPOSITION and reason for the caller to review; it never forwards, swallows or calls anything. */
typedef struct NscAdmission {NscDisposition disposition;NscReason reason;unsigned boundary;} NscAdmission;   /* boundary: 0 unknown, 1 approved, 2 refused */
static inline NscAdmission nsc_entry_begin(NativeOwnedSelection* c,const NscEntryCall* call)
{
    NscAdmission a={NSC_DISP_NOT_OUTSTANDING,NSC_ENTRY_NOT_OUTSTANDING,0};NscCapture cap;NscReason id;
    if(!c||!call){a.disposition=NSC_DISP_REFUSED;a.reason=NSC_BAD_ARGUMENT;return a;}
    if(c->ops.thread(c->ops.user)!=c->thread){a.disposition=NSC_DISP_REFUSED;a.reason=NSC_WRONG_THREAD;return a;}
    if(!nsc_outstanding(c)&&c->state!=NSC_COMMITTED)return a;                           /* nothing outstanding (idle/failed/retired): ordinary native call */
    if(call->manager!=c->manager||call->owner!=c->owner){a.disposition=NSC_DISP_NOT_OURS;a.reason=NSC_ENTRY_NOT_OURS;return a;}   /* foreign owner/manager: never an extra request */
    if(c->state==NSC_COMMITTED)return a;
    if(c->state==NSC_IN_NATIVE_ENTRY){a.disposition=NSC_DISP_REFUSED;a.reason=NSC_ENTRY_REENTRANT;++c->entries_refused;return a;}
    if(c->entries_sync+c->entries_deferred>=1){a.disposition=NSC_DISP_REFUSED;a.reason=NSC_ENTRY_DUPLICATE;++c->entries_refused;return a;}
    if(call->selection!=c->requested){a.disposition=NSC_DISP_REFUSED;a.reason=NSC_ENTRY_SELECTION;++c->entries_refused;return a;}
    if(c->ops.now(c->ops.user)>c->deadline){nsc_retire(c,NSC_FAILED,NSC_EXPIRED);a.disposition=NSC_DISP_REFUSED;a.reason=NSC_EXPIRED;return a;}
    if(!c->ops.capture(c->ops.user,&cap)){nsc_retire(c,NSC_FAILED,NSC_CAPTURE_FAILED);a.disposition=NSC_DISP_REFUSED;a.reason=NSC_CAPTURE_FAILED;return a;}
    id=nsc_identity(c,&cap);if(id!=NSC_OK){nsc_retire(c,NSC_FAILED,id);a.disposition=NSC_DISP_REFUSED;a.reason=id;return a;}
    if(!c->ops.pre_entry_boundary){a.disposition=NSC_DISP_REFUSED;a.reason=NSC_BOUNDARY_UNKNOWN;a.boundary=0;++c->entries_refused;return a;}   /* the platform boundary is UNPROVEN: never approved by default */
    if(!c->ops.pre_entry_boundary(c->ops.user,&cap,call)){a.disposition=NSC_DISP_REFUSED;a.reason=NSC_BOUNDARY_REFUSED;a.boundary=2;++c->entries_refused;return a;}
    a.boundary=1;a.disposition=NSC_DISP_ADMITTED_CONTEXT;a.reason=NSC_OK;
    if(c->state==NSC_REQUESTING)++c->entries_sync;else ++c->entries_deferred;
    c->before_entry=c->state;c->state=NSC_IN_NATIVE_ENTRY;return a;
}
/* The native entry returned (whatever it did). The coordinator only returns to waiting; commit is decided from a FRESH capture, never from this call. */
static inline void nsc_entry_end(NativeOwnedSelection* c)
{
    if(c&&c->state==NSC_IN_NATIVE_ENTRY&&c->ops.thread(c->ops.user)==c->thread)c->state=c->before_entry;   /* back to REQUESTING (sync entry: the state entry has not returned yet) or WAITING_NATIVE (deferred) */
}
/* Tick: expire, and while waiting try to commit from a fresh capture. A transient capture failure fails closed. */
static inline NscReason nsc_tick_policy(NativeOwnedSelection* c,unsigned cancel_unentered_stock_draw)
{
    NscCapture cap;
    if(!c||!nsc_outstanding(c))return NSC_OK;
    if(c->ops.thread(c->ops.user)!=c->thread)return NSC_WRONG_THREAD;
    if(c->ops.now(c->ops.user)>c->deadline){nsc_retire(c,NSC_FAILED,NSC_EXPIRED);return NSC_EXPIRED;}
    if(c->state!=NSC_WAITING_NATIVE)return NSC_OK;
    if(!c->ops.capture(c->ops.user,&cap)){nsc_retire(c,NSC_FAILED,NSC_CAPTURE_FAILED);return NSC_CAPTURE_FAILED;}
    if(nsc_committed_shape(c,&cap)||nsc_identity(c,&cap)!=NSC_OK)return nsc_commit(c,&cap);
    /* Pair-only opt-in: the same cancellation shape accepted at state return,
     * with unchanged stock identity and no admitted apply entry. A completed
     * state call is not itself proof that native work entered an apply. */
    if(cancel_unentered_stock_draw&&!c->entries_sync&&!c->entries_deferred&&
       c->outgoing==3&&c->requested==extra_slot_selector(c->slot)&&nsc_cancelled_shape(c,&cap)&&
       binding_u32(cap.evidence.owner.row+28)==3&&
       binding_u32(cap.evidence.owner.row+8)&&
       cap.held==binding_u32(cap.evidence.owner.row+8)){
        if(c->ops.now(c->ops.user)>c->deadline){nsc_retire(c,NSC_FAILED,NSC_EXPIRED);return NSC_EXPIRED;}
        if(c->entry->token==c->token)c->entry->active=0;
        c->state=NSC_IDLE;c->reason=NSC_CANCELLED;return NSC_CANCELLED;
    }
    return NSC_OK;                                                                      /* still outstanding: slot.active stays 0, entry stays armed */
}
/* Existing callers retain their exact waiting policy. */
static inline NscReason nsc_tick(NativeOwnedSelection* c)
{return nsc_tick_policy(c,0);}
static inline NscReason nsc_tick_cancel_unentered_stock_draw(NativeOwnedSelection* c)
{return nsc_tick_policy(c,1);}
#endif
